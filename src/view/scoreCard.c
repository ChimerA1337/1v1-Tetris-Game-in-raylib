#include "view/scoreCard.h"
#include "view/fonts.h"
#include "view/theme.h"
#include "view/ui.h"
#include "view/stats.h"
#include "view/menu.h"
#include "net/series.h"
#include <math.h>
#include <stdio.h>
Rectangle scoreCardRect(void) {
    return (Rectangle){ (1600 - SCORE_CARD_W) / 2, (900 - SCORE_CARD_H) / 2, SCORE_CARD_W, SCORE_CARD_H };
}
bool scoreCardVisible(const GameState *gameState) {
    if (gameState->menuState->whichMenu != multiplayerMenu) return false;
    MatchPhase p = gameState->networkState->series.phase;
    return p == MATCH_ROUND_OVER || p == MATCH_SERIES_OVER;
}
void scoreCardScore(const NetworkState *network, char *out, size_t outSize) {
    snprintf(out, outSize, "%d \u2013 %d", netWinsSelf(network), netWinsPeer(network));
}
void scoreCardTitle(const NetworkState *network, char *out, size_t outSize) {
    const Series *s = &network->series;
    if (s->phase == MATCH_SERIES_OVER) {
        snprintf(out, outSize, "%s", netWinsSelf(network) > netWinsPeer(network) ? "VICTORY" : "DEFEAT");
        return;
    }
    if (s->format <= 1) snprintf(out, outSize, "ROUND %d", (int)s->round);
    else snprintf(out, outSize, "ROUND %d \u00B7 BEST OF %d", (int)s->round, (int)s->format);
}
const char *scoreCardForfeitNote(const NetworkState *network) {
    if (network->lastRoundReason != ROUND_REASON_FORFEIT || network->series.lastWinner < 0) return NULL;
    return network->series.lastWinner == netSelfSide(network) ? "opponent forfeited" : "you forfeited";
}
void scoreCardFooter(const NetworkState *network, char *out, size_t outSize) {
    const Series *s = &network->series;
    const char *note = scoreCardForfeitNote(network);
    char sep[32];
    snprintf(sep, sizeof(sep), "%s%s", note ? note : "", note ? "  \u00B7  " : "");
    if (s->phase == MATCH_SERIES_OVER) {
        int left = (int)ceilf(SERIES_FINAL_HOLD - s->phaseTime);
        snprintf(out, outSize, "%sback to the lobby in %d", sep, left < 1 ? 1 : left);
    } else {
        int left = (int)ceilf(SERIES_SCORE_HOLD - s->phaseTime);
        snprintf(out, outSize, "%snext round in %d", sep, left < 1 ? 1 : left);
    }
}
Color scoreCardDigitColor(const NetworkState *network, bool self) {
    int mine = netWinsSelf(network), theirs = netWinsPeer(network);
    if (mine == theirs) return THEME_CREAM;
    bool ahead = self ? mine > theirs : theirs > mine;
    return ahead ? THEME_GOLD : THEME_CREAM_DIM;
}
static const char *sideName(const NetworkState *n, bool self) {
    bool hostSide = (n->player == server) == self;
    const char *name = hostSide ? n->hostUsername : n->clientUsername;
    return name != NULL && name[0] ? name : (self ? "you" : "opponent");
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
void drawSeriesScoreCard(GameState *gameState) {
    if (!scoreCardVisible(gameState) || !IsWindowReady()) return;
    const NetworkState *n = gameState->networkState;
    const Series *s = &n->series;
    float in = fminf(1.0f, s->phaseTime / 0.25f);
    float ease = in * in * (3.0f - 2.0f * in);
    DrawRectangle(0, 0, 1600, 900, ColorAlpha(THEME_SKY_LOW, 0.55f * ease));
    Rectangle r = scoreCardRect();
    r.y += (1.0f - ease) * 24.0f;
    bool final = s->phase == MATCH_SERIES_OVER;
    bool won = netWinsSelf(n) > netWinsPeer(n);
    Color edge = final ? (won ? THEME_GOLD : THEME_VERMILION) : THEME_PANEL_LINE;
    uiPanel(r, 22, ColorAlpha(THEME_PANEL, 0.97f * ease), ColorAlpha(edge, ease), final ? 3.0f : 2.0f);
    char title[48], footer[64];
    scoreCardTitle(n, title, sizeof(title));
    scoreCardFooter(n, footer, sizeof(footer));
    Color titleCol = final ? (won ? THEME_GOLD : THEME_VERMILION) : THEME_MUTED;
    float titleSize = final ? TYPE_HEADING : TYPE_CAPTION;
    FontFace titleFace = final ? FACE_DISPLAY : FACE_UI_BOLD;
    uiDrawTextCentered(titleFace, title, (Rectangle){ r.x, r.y + 26, r.width, uiCapHeight(titleFace, titleSize) },
                       titleSize, ColorAlpha(titleCol, ease));
    // "1 – 0": each number in its own colour, the dash between
    char mine[8], theirs[8];
    snprintf(mine, sizeof(mine), "%d", netWinsSelf(n));
    snprintf(theirs, sizeof(theirs), "%d", netWinsPeer(n));
    float size = TYPE_COUNTDOWN;
    float cy = r.y + 92;
    float dashW = uiTextWidth(FACE_DISPLAY, "\u2013", size);
    float cx = r.x + r.width / 2;
    uiDrawText(FACE_DISPLAY, "\u2013", (Vector2){ cx - dashW / 2, cy }, size, ColorAlpha(THEME_MUTED, ease));
    float mw = uiTextWidth(FACE_DISPLAY, mine, size);
    uiDrawText(FACE_DISPLAY, mine, (Vector2){ cx - dashW / 2 - 28 - mw, cy }, size,
               ColorAlpha(scoreCardDigitColor(n, true), ease));
    uiDrawText(FACE_DISPLAY, theirs, (Vector2){ cx + dashW / 2 + 28, cy }, size,
               ColorAlpha(scoreCardDigitColor(n, false), ease));
    // names under each side, pips under the names
    float nameY = r.y + 214;
    float halfW = r.width / 2 - 60;
    const char *me = sideName(n, true), *them = sideName(n, false);
    float meSize = uiFitSize(FACE_UI_BOLD, me, halfW - 20, TYPE_HEADING, 14.0f);
    float themSize = uiFitSize(FACE_UI_BOLD, them, halfW - 20, TYPE_HEADING, 14.0f);
    uiDrawText(FACE_UI_BOLD, me, (Vector2){ cx - 40 - uiTextWidth(FACE_UI_BOLD, me, meSize), nameY }, meSize,
               ColorAlpha(scoreCardDigitColor(n, true), ease));
    uiDrawText(FACE_UI_BOLD, them, (Vector2){ cx + 40, nameY }, themSize,
               ColorAlpha(scoreCardDigitColor(n, false), ease));
    int need = seriesWinsNeeded(s->format);
    drawPips(cx - 40 - 7, nameY + 44, netWinsSelf(n), need, true);
    drawPips(cx + 40 + 7, nameY + 44, netWinsPeer(n), need, false);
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
