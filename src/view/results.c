// W-273: results card (vs bot / solo) and the compact online strip.
#include "view/results.h"
#include "shared/settings.h"
#include "model/board.h"
#include "view/menu.h"
#include "view/ui.h"
#include "view/fonts.h"
#include "view/theme.h"
#include "view/stats.h"
#include "view/scoreCard.h"
#include "model/tetorisuLogic.h"
#include "net/network.h"
#include "model/botSeries.h"
#include "view/roundEnd.h"
#include <stdio.h>
#include <math.h>
void resultsStats(const GameState *gs, ResultsStats *out) {
    float t = gs->elapsedTime;
    out->time = t;
    out->pps = t > 0 ? gs->piecesPlaced / t : 0.0f;
    out->apm = t > 0 ? gs->attackTotal * 60.0f / t : 0.0f;
    out->sent = gs->linesSent;
    out->maxCombo = gs->maxCombo;
    snprintf(out->best, sizeof(out->best), "%s", gs->bestClearText[0] ? gs->bestClearText : "-");
    out->bestKind = gs->bestClearKind;
}
const char *resultsLabel(int cell) {
    static const char *const labels[RESULTS_CELLS] = { "PPS", "APM", "SENT", "MAX COMBO", "BEST CLEAR" };
    return cell >= 0 && cell < RESULTS_CELLS ? labels[cell] : "";
}
void resultsValue(const ResultsStats *r, int cell, char *out, size_t outSize) {
    switch (cell) {
        case 0: snprintf(out, outSize, "%.2f", r->pps); break;
        case 1: snprintf(out, outSize, "%.1f", r->apm); break;
        case 2: snprintf(out, outSize, "%d", r->sent); break;
        case 3: snprintf(out, outSize, "%d", r->maxCombo); break;
        case 4: snprintf(out, outSize, "%s", r->best); break;
        default: if (outSize) out[0] = '\0'; break;
    }
}
static Rectangle playerBoardRect(const GameState *gs) {
    Board *b = gs->boards->leftBoard;
    float bs = (float)gs->settings->BlockSize;
    return (Rectangle){ (float)b->startX, (float)b->startY, b->xBlocks * bs, b->yBlocks * bs };
}
Rectangle resultsCardRect(const GameState *gs) {
    const Settings *s = gs->settings;
    Rectangle board = playerBoardRect(gs);
    Rectangle seal = endSealRectAt(board.x, board.y, s);
    float w = RESULTS_CARD_W, h = RESULTS_CARD_H;
    float x = board.x + board.width / 2 - w / 2;
    float y = seal.y + seal.height + 14;
    if (y + h > s->ScreenHeight - 12) y = s->ScreenHeight - 12 - h;
    if (x < 12) x = 12;
    if (x + w > s->ScreenWidth - 12) x = s->ScreenWidth - 12 - w;
    return (Rectangle){ x, y, w, h };
}
// W-370: a vs-bot series shows the online score card and strip, centred on
// the screen, with Rematch / Menu under the strip once the series is decided.
Rectangle botSeriesCardRect(const GameState *gs) {
    return scoreCardRectIn((float)gs->settings->ScreenWidth, (float)gs->settings->ScreenHeight);
}
Rectangle botSeriesStripRect(const GameState *gs) {
    Rectangle c = botSeriesCardRect(gs);
    return (Rectangle){ c.x, c.y + c.height + 14, c.width, RESULTS_STRIP_H };
}
static Rectangle botSeriesButtonRect(const GameState *gs, int i) {
    Rectangle strip = botSeriesStripRect(gs);
    float bw = 240, gap = 16, bh = 46;
    float x0 = strip.x + strip.width / 2 - bw - gap / 2;
    return (Rectangle){ x0 + i * (bw + gap), strip.y + strip.height + 14, bw, bh };
}
Rectangle resultsButtonRect(const GameState *gs, int i) {
    if (botSeriesActive(gs)) return botSeriesButtonRect(gs, i);
    Rectangle r = resultsCardRect(gs);
    float pad = 18, gap = 12, bw = (r.width - 2 * pad - gap) / 2, bh = 46;
    return (Rectangle){ r.x + pad + i * (bw + gap), r.y + r.height - pad - bh, bw, bh };
}
Rectangle resultsStripRect(void) {
    Rectangle c = scoreCardRect();
    return (Rectangle){ c.x, c.y + c.height + 14, c.width, RESULTS_STRIP_H };
}
bool resultsCardVisible(const GameState *gs) {
    if (gs->menuState == NULL || gs->menuState->whichMenu != gamingMenu) return false;
    bool over = gs->dead || (gs->botState != NULL && gs->botState->dead);
    // a series round ends on the round chip alone: the next round starts by itself
    if (botSeriesActive(gs) && !botSeriesOver(gs)) return false;
    // W-391: after the round-end beat (solo as before)
    return over && gs->resultsAge >= roundEndCardDelay(gs);
}
static Color bestColor(int kind) { return calloutColor(kind); }
static void drawStripIn(GameState *gs, Rectangle r, float ease);
static void drawResultsButton(Rectangle b, const char *label, bool focused, float ease) {
    float tw = uiTextWidth(FACE_UI_BOLD, label, TYPE_BODY);
    uiButton(b, label, TYPE_BODY, (b.width - tw) / 2, focused ? UI_BTN_PRIMARY : UI_BTN_DEFAULT,
             focused ? 1.0f : 0.0f, false, false, true);
    if (focused)
        DrawRectangleRoundedLinesEx(uiInset(b, -3, -3), uiRoundness(b, 10.0f), 8, 2.0f, ColorAlpha(THEME_GOLD, ease));
}
// W-370: between rounds the score card and that round's strip; at the end the
// final card, the strip, CHEATS when any round used a command, and the buttons.
// W-391: between rounds only the round chip shows (view/roundEnd.c); the
// final card grows out of it at ROUND_END_FINAL_CARD_AT.
static void drawBotSeriesResults(GameState *gs, int focus) {
    const Series *s = &gs->botSeries.series;
    if (s->phase != MATCH_SERIES_OVER || gs->resultsAge < ROUND_END_FINAL_CARD_AT) return;
    SeriesView v = seriesViewBot(gs);
    float sw = (float)gs->settings->ScreenWidth, sh = (float)gs->settings->ScreenHeight;
    Rectangle card = botSeriesCardRect(gs);
    float grow = roundEndFinalCardGrow(gs->resultsAge);
    drawSeriesViewCardGrow(&v, roundEndChipRect(gs), card, sw, sh, grow);
    float ease = fminf(1.0f, fmaxf(0.0f, (grow - 0.6f) / 0.4f));
    if (gs->cheats.used || gs->botSeries.cheated) drawCheatsTag(card.x + 22, card.y + 22 + (1.0f - ease) * 24.0f, ease);
    Rectangle strip = botSeriesStripRect(gs);
    strip.y += (1.0f - ease) * 24.0f;
    drawStripIn(gs, strip, ease);
    if (!resultsCardVisible(gs)) return;
    float bin = fminf(1.0f, (gs->resultsAge - roundEndCardDelay(gs)) / 0.18f);
    float bease = 1.0f - (1.0f - bin) * (1.0f - bin);
    const char *labels[2] = { "Rematch", "Menu" };
    for (int i = 0; i < 2; i++) {
        Rectangle b = botSeriesButtonRect(gs, i);
        b.y += (1.0f - bease) * 16.0f;
        drawResultsButton(b, labels[i], focus == i, bease);
    }
}
void drawResultsCard(GameState *gs, int focus) {
    if (!IsWindowReady()) return;
    if (gs->menuState != NULL && gs->menuState->whichMenu == gamingMenu && botSeriesActive(gs)) {
        drawBotSeriesResults(gs, focus);
        return;
    }
    if (!resultsCardVisible(gs)) return;
    float in = fminf(1.0f, (gs->resultsAge - roundEndCardDelay(gs)) / 0.18f);
    float ease = 1.0f - (1.0f - in) * (1.0f - in);
    Rectangle r = resultsCardRect(gs);
    r.y += (1.0f - ease) * 16.0f;
    uiPanel(r, 14.0f, ColorAlpha(THEME_PANEL, 0.97f * ease), ColorAlpha(THEME_PANEL_LINE, ease), 1.5f);
    ResultsStats st;
    resultsStats(gs, &st);
    char v[32];
    float pad = 18;
    uiDrawText(FACE_UI_BOLD, "RESULTS", (Vector2){ r.x + pad, r.y + 16 }, TYPE_CAPTION, ColorAlpha(THEME_MUTED, ease));
    if (gs->cheats.used)
        drawCheatsTag(r.x + pad + uiTextWidth(FACE_UI_BOLD, "RESULTS", TYPE_CAPTION) + 10, r.y + 13, ease);
    int secs = (int)st.time;
    snprintf(v, sizeof(v), "%02d:%02d", secs / 60, secs % 60);
    uiDrawTabularRight(FACE_UI_BOLD, v, r.x + r.width - pad, r.y + 16, TYPE_CAPTION, ColorAlpha(THEME_MUTED, ease));
    // 2 x 2 grid: PPS APM / SENT MAX COMBO
    float colW = (r.width - 2 * pad) / 2;
    for (int i = 0; i < 4; i++) {
        float x = r.x + pad + (i % 2) * colW, y = r.y + 42 + (i / 2) * 50;
        uiDrawText(FACE_UI, resultsLabel(i), (Vector2){ x, y }, TYPE_CAPTION, ColorAlpha(THEME_CREAM_DIM, ease));
        resultsValue(&st, i, v, sizeof(v));
        uiDrawTabular(FACE_UI_BOLD, v, (Vector2){ x, y + 18 }, TYPE_HEADING * 0.85f, ColorAlpha(THEME_CREAM, ease));
    }
    float by = r.y + 142;
    uiDrawText(FACE_UI, resultsLabel(4), (Vector2){ r.x + pad, by }, TYPE_CAPTION, ColorAlpha(THEME_CREAM_DIM, ease));
    float bsz = uiFitSize(FACE_DISPLAY, st.best, r.width - 2 * pad - 96, TYPE_BODY, 11.0f);
    float bw = uiTextWidth(FACE_DISPLAY, st.best, bsz);
    uiDrawText(FACE_DISPLAY, st.best, (Vector2){ r.x + r.width - pad - bw, by - 1 }, bsz,
               ColorAlpha(gs->bestClearText[0] ? bestColor(st.bestKind) : THEME_MUTED, ease));
    uiDrawTextCentered(FACE_UI, "\u2190 \u2192  choose  \u00B7  Enter  confirm  \u00B7  Esc  menu",
                       (Rectangle){ r.x, r.y + 172, r.width, 14 }, TYPE_CAPTION, ColorAlpha(THEME_MUTED, ease));
    const char *labels[2] = { "Rematch", "Menu" };
    for (int i = 0; i < 2; i++) {
        Rectangle b = resultsButtonRect(gs, i);
        b.y += (1.0f - ease) * 16.0f;
        drawResultsButton(b, labels[i], focus == i, ease);
    }
}
void drawResultsStrip(GameState *gs) {
    if (!scoreCardVisible(gs) || !IsWindowReady()) return;
    const Series *s = &gs->networkState->series;
    // W-391: with the final card only, once it has grown out of the chip
    if (s->phase != MATCH_SERIES_OVER || s->phaseTime < ROUND_END_FINAL_CARD_AT) return;
    float ease = fminf(1.0f, fmaxf(0.0f, (roundEndFinalCardGrow(s->phaseTime) - 0.6f) / 0.4f));
    Rectangle r = resultsStripRect();
    r.y += (1.0f - ease) * 24.0f;
    drawStripIn(gs, r, ease);
}
static void drawStripIn(GameState *gs, Rectangle r, float ease) {
    uiPanel(r, 14.0f, ColorAlpha(THEME_PANEL, 0.95f * ease), ColorAlpha(THEME_PANEL_LINE, ease), 1.5f);
    ResultsStats st;
    resultsStats(gs, &st);
    // four small cells and a wider best-clear cell
    float pad = 22, w = r.width - 2 * pad;
    float cellW[RESULTS_CELLS] = { w * 0.15f, w * 0.15f, w * 0.13f, w * 0.17f, w * 0.40f };
    float x = r.x + pad;
    char v[32];
    for (int i = 0; i < RESULTS_CELLS; i++) {
        uiDrawText(FACE_UI, resultsLabel(i), (Vector2){ x, r.y + 13 }, TYPE_CAPTION, ColorAlpha(THEME_CREAM_DIM, ease));
        resultsValue(&st, i, v, sizeof(v));
        if (i < 4) {
            uiDrawTabular(FACE_UI_BOLD, v, (Vector2){ x, r.y + 33 }, TYPE_BODY, ColorAlpha(THEME_CREAM, ease));
        } else {
            float sz = uiFitSize(FACE_DISPLAY, v, cellW[i], TYPE_BODY, 10.0f);
            uiDrawText(FACE_DISPLAY, v, (Vector2){ x, r.y + 33 }, sz,
                       ColorAlpha(gs->bestClearText[0] ? bestColor(st.bestKind) : THEME_MUTED, ease));
        }
        x += cellW[i];
    }
}
