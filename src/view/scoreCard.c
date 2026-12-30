#include "view/scoreCard.h"
#include "view/fonts.h"
#include "view/theme.h"
#include "view/ui.h"
#include "view/stats.h"
#include "view/menu.h"
#include "net/series.h"
#include "model/botSeries.h"
#include "view/roundEnd.h"
#include <math.h>
#include <stdio.h>
Rectangle scoreCardRectIn(float sw, float sh) {
    return (Rectangle){ (sw - SCORE_CARD_W) / 2, (sh - SCORE_CARD_H) / 2, SCORE_CARD_W, SCORE_CARD_H };
}
Rectangle scoreCardRect(void) {
    return scoreCardRectIn(1600, 900);
}
static const char *onlineName(const NetworkState *n, bool self) {
    bool hostSide = (n->player == server) == self;
    const char *name = hostSide ? n->hostUsername : n->clientUsername;
    return name != NULL && name[0] ? name : (self ? "you" : "opponent");
}
SeriesView seriesViewOnline(const NetworkState *network) {
    SeriesView v = { &network->series, netSelfSide(network), onlineName(network, true), onlineName(network, false),
                     network->lastRoundReason == ROUND_REASON_FORFEIT, false };
    return v;
}
SeriesView seriesViewBot(const GameState *gameState) {
    SeriesView v = { &gameState->botSeries.series, BOT_SERIES_PLAYER, "you", "bot",
                     gameState->botSeries.lastForfeit, true };
    return v;
}
bool scoreCardVisible(const GameState *gameState) {
    if (gameState->menuState->whichMenu != multiplayerMenu) return false;
    MatchPhase p = gameState->networkState->series.phase;
    return p == MATCH_ROUND_OVER || p == MATCH_SERIES_OVER;
}
static int winsSelf(const SeriesView *v) { return v->series->wins[v->selfSide]; }
static int winsPeer(const SeriesView *v) { return v->series->wins[1 - v->selfSide]; }
void seriesViewScore(const SeriesView *v, char *out, size_t outSize) {
    snprintf(out, outSize, "%d \u2013 %d", winsSelf(v), winsPeer(v));
}
void scoreCardScore(const NetworkState *network, char *out, size_t outSize) {
    SeriesView v = seriesViewOnline(network);
    seriesViewScore(&v, out, outSize);
}
void seriesViewTitle(const SeriesView *v, char *out, size_t outSize) {
    const Series *s = v->series;
    if (s->phase == MATCH_SERIES_OVER) {
        snprintf(out, outSize, "%s", winsSelf(v) > winsPeer(v) ? "VICTORY" : "DEFEAT");
        return;
    }
    if (s->format <= 1) snprintf(out, outSize, "ROUND %d", (int)s->round);
    else snprintf(out, outSize, "ROUND %d \u00B7 BEST OF %d", (int)s->round, (int)s->format);
}
void scoreCardTitle(const NetworkState *network, char *out, size_t outSize) {
    SeriesView v = seriesViewOnline(network);
    seriesViewTitle(&v, out, outSize);
}
const char *seriesViewForfeitNote(const SeriesView *v) {
    if (!v->lastForfeit || v->series->lastWinner < 0) return NULL;
    return v->series->lastWinner == v->selfSide ? "opponent forfeited" : "you forfeited";
}
const char *scoreCardForfeitNote(const NetworkState *network) {
    SeriesView v = seriesViewOnline(network);
    return seriesViewForfeitNote(&v);
}
void seriesViewFooter(const SeriesView *v, char *out, size_t outSize) {
    const Series *s = v->series;
    const char *note = seriesViewForfeitNote(v);
    char sep[32];
    snprintf(sep, sizeof(sep), "%s%s", note ? note : "", note ? "  \u00B7  " : "");
    if (s->phase == MATCH_SERIES_OVER && v->local) {
        snprintf(out, outSize, "%s\u2190 \u2192  choose  \u00B7  Enter  confirm  \u00B7  Esc  menu", sep);
    } else if (s->phase == MATCH_SERIES_OVER) {
        int left = (int)ceilf(SERIES_FINAL_HOLD - s->phaseTime);
        snprintf(out, outSize, "%sback to the lobby in %d", sep, left < 1 ? 1 : left);
    } else {
        int left = (int)ceilf(SERIES_SCORE_HOLD - s->phaseTime);
        snprintf(out, outSize, "%snext round in %d", sep, left < 1 ? 1 : left);
    }
}
void scoreCardFooter(const NetworkState *network, char *out, size_t outSize) {
    SeriesView v = seriesViewOnline(network);
    seriesViewFooter(&v, out, outSize);
}
Color seriesViewDigitColor(const SeriesView *v, bool self) {
    int mine = winsSelf(v), theirs = winsPeer(v);
    if (mine == theirs) return THEME_CREAM;
    bool ahead = self ? mine > theirs : theirs > mine;
    return ahead ? THEME_GOLD : THEME_CREAM_DIM;
}
Color scoreCardDigitColor(const NetworkState *network, bool self) {
    SeriesView v = seriesViewOnline(network);
    return seriesViewDigitColor(&v, self);
}
// One row of win pips under a name: filled gold per round won.
static void drawPips(float cx, float y, int won, int need, bool rightAlign) {
    float r = 7, gap = 22, total = (need - 1) * gap;
    float x0 = rightAlign ? cx - total : cx;
    for (int i = 0; i < need; i++) {
        Vector2 c = { x0 + i * gap, y };
        if (i < won) DrawCircleV(c, r, THEME_GOLD);
        else DrawRing(c, r - 2, r, 0, 360, 24, THEME_PANEL_LINE);
    }
}
// W-391: online the card is the final round's only (between rounds the round
// chip shows); it grows out of the chip at ROUND_END_FINAL_CARD_AT.
void drawSeriesScoreCard(GameState *gameState) {
    if (!scoreCardVisible(gameState) || !IsWindowReady()) return;
    const Series *s = &gameState->networkState->series;
    if (s->phase != MATCH_SERIES_OVER || s->phaseTime < ROUND_END_FINAL_CARD_AT) return;
    SeriesView v = seriesViewOnline(gameState->networkState);
    drawSeriesViewCardGrow(&v, roundEndChipRect(gameState), scoreCardRect(), 1600, 900,
                           roundEndFinalCardGrow(s->phaseTime));
}
void drawSeriesViewCard(const SeriesView *v, Rectangle r, float sw, float sh) {
    drawSeriesViewCardGrow(v, r, r, sw, sh, 1.0f);
}
void drawSeriesViewCardGrow(const SeriesView *v, Rectangle from, Rectangle r, float sw, float sh, float grow) {
    if (!IsWindowReady()) return;
    const Series *s = v->series;
    grow = grow < 0 ? 0 : (grow > 1 ? 1 : grow);
    // the sky dims with the final card only, as it grows
    DrawRectangle(0, 0, (int)sw, (int)sh, ColorAlpha(THEME_SKY_LOW, 0.55f * grow));
    if (from.width > 0 && grow < 1.0f) {
        r = (Rectangle){ from.x + (r.x - from.x) * grow, from.y + (r.y - from.y) * grow,
                         from.width + (r.width - from.width) * grow, from.height + (r.height - from.height) * grow };
    }
    // the panel grows; what is written in it comes in over the last 40 %
    float ease = grow < 0.6f ? 0.0f : (grow - 0.6f) / 0.4f;
    float panel = from.width > 0 ? 1.0f : grow;
    bool final = s->phase == MATCH_SERIES_OVER;
    bool won = winsSelf(v) > winsPeer(v);
    Color edge = final ? (won ? THEME_GOLD : THEME_VERMILION) : THEME_PANEL_LINE;
    uiPanel(r, 22, ColorAlpha(THEME_PANEL, 0.97f * panel), ColorAlpha(edge, panel), final ? 3.0f : 2.0f);
    if (ease <= 0.0f) return;
    char title[48], footer[128];
    seriesViewTitle(v, title, sizeof(title));
    seriesViewFooter(v, footer, sizeof(footer));
    Color titleCol = final ? (won ? THEME_GOLD : THEME_VERMILION) : THEME_MUTED;
    float titleSize = final ? TYPE_HEADING : TYPE_CAPTION;
    FontFace titleFace = final ? FACE_DISPLAY : FACE_UI_BOLD;
    uiDrawTextCentered(titleFace, title, (Rectangle){ r.x, r.y + 26, r.width, uiCapHeight(titleFace, titleSize) },
                       titleSize, ColorAlpha(titleCol, ease));
    // "1 – 0": each number in its own colour, the dash between
    char mine[8], theirs[8];
    snprintf(mine, sizeof(mine), "%d", winsSelf(v));
    snprintf(theirs, sizeof(theirs), "%d", winsPeer(v));
    float size = TYPE_COUNTDOWN;
    float cy = r.y + 92;
    float dashW = uiTextWidth(FACE_DISPLAY, "\u2013", size);
    float cx = r.x + r.width / 2;
    uiDrawText(FACE_DISPLAY, "\u2013", (Vector2){ cx - dashW / 2, cy }, size, ColorAlpha(THEME_MUTED, ease));
    float mw = uiTextWidth(FACE_DISPLAY, mine, size);
    uiDrawText(FACE_DISPLAY, mine, (Vector2){ cx - dashW / 2 - 28 - mw, cy }, size,
               ColorAlpha(seriesViewDigitColor(v, true), ease));
    uiDrawText(FACE_DISPLAY, theirs, (Vector2){ cx + dashW / 2 + 28, cy }, size,
               ColorAlpha(seriesViewDigitColor(v, false), ease));
    // names under each side, pips under the names
    float nameY = r.y + 214;
    float halfW = r.width / 2 - 60;
    const char *me = v->selfName, *them = v->peerName;
    float meSize = uiFitSize(FACE_UI_BOLD, me, halfW - 20, TYPE_HEADING, 14.0f);
    float themSize = uiFitSize(FACE_UI_BOLD, them, halfW - 20, TYPE_HEADING, 14.0f);
    uiDrawText(FACE_UI_BOLD, me, (Vector2){ cx - 40 - uiTextWidth(FACE_UI_BOLD, me, meSize), nameY }, meSize,
               ColorAlpha(seriesViewDigitColor(v, true), ease));
    uiDrawText(FACE_UI_BOLD, them, (Vector2){ cx + 40, nameY }, themSize,
               ColorAlpha(seriesViewDigitColor(v, false), ease));
    int need = seriesWinsNeeded(s->format);
    drawPips(cx - 40 - 7, nameY + 44, winsSelf(v), need, true);
    drawPips(cx + 40 + 7, nameY + 44, winsPeer(v), need, false);
    uiDrawTextCentered(FACE_UI, footer, (Rectangle){ r.x, r.y + r.height - 34, r.width, 14 }, TYPE_CAPTION,
                       ColorAlpha(THEME_CREAM_DIM, ease));
}
void drawSeriesRecord(GameState *gameState) {
    if (!IsWindowReady()) return;
    const NetworkState *n = gameState->networkState;
    Rectangle dr = duelRecordRect();
    uiPanel(dr, 10.0f, THEME_PANEL, THEME_GOLD, 2.0f);
    char rec[24];
    snprintf(rec, sizeof(rec), "%d - %d  Bo%d", netWinsSelf(n), netWinsPeer(n), (int)n->series.format);
    float rw = uiTabularWidth(FACE_UI_BOLD, rec, TYPE_BODY);
    uiDrawTabular(FACE_UI_BOLD, rec, (Vector2){ dr.x + (dr.width - rw) / 2, uiCenteredY(FACE_UI_BOLD, dr, TYPE_BODY) },
                  TYPE_BODY, THEME_CREAM);
}
Rectangle botSeriesRecordRect(const Settings *settings) {
    // at 1600 wide this is exactly the online duelRecordRect
    return (Rectangle){ settings->ScreenWidth / 2.0f + 84.0f, 8, 160, 50 };
}
void drawBotSeriesRecord(GameState *gameState) {
    if (!IsWindowReady() || !botSeriesActive(gameState)) return;
    SeriesView v = seriesViewBot(gameState);
    Rectangle dr = botSeriesRecordRect(gameState->settings);
    uiPanel(dr, 10.0f, THEME_PANEL, THEME_GOLD, 2.0f);
    char rec[24];
    snprintf(rec, sizeof(rec), "%d - %d  Bo%d", winsSelf(&v), winsPeer(&v), (int)v.series->format);
    float rw = uiTabularWidth(FACE_UI_BOLD, rec, TYPE_BODY);
    uiDrawTabular(FACE_UI_BOLD, rec, (Vector2){ dr.x + (dr.width - rw) / 2, uiCenteredY(FACE_UI_BOLD, dr, TYPE_BODY) },
                  TYPE_BODY, THEME_CREAM);
}
