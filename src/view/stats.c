#include "view/roundEnd.h"
#include "model/botSeries.h"
#include "view/scoreCard.h"
#include "raylib.h"
#include "view/stats.h"
#include "view/finaleFx.h"
#include "view/results.h"
#include "view/charSelect.h"
#include "model/board.h"
#include "view/preview.h"
#include "view/hold.h"
#include "view/theme.h"
#include "view/ui.h"
#include "view/menu.h"
#include "view/block.h"
#include "view/fonts.h"
#include "shared/settings.h"
#include "shared/definitions.h"
#include "model/tetorisuLogic.h"
#include "model/minos.h"
#include "shared/characters.h"
#include "net/network.h"
#include "view/meters.h"
#include "view/chatView.h"
#include <stdio.h>
#include <math.h>
static void formatTime(float seconds, char *out, size_t outSize) {
    int total = (int)seconds;
    if (total < 0) total = 0;
    snprintf(out, outSize, "%02d:%02d", total / 60, total % 60);
}
// W-149: only PPS, SENT and COMBO stay in the match HUD, big (Zen Maru Bold 28)
// and 16-24 px from the board. TIME (top centre), PIECES, LINES, FINESSE and
// CHARGE moved to the F3 debug overlay (main.c), which shows them live.
static const char *const STATS_LABELS[3] = { "PPS", "SENT", "COMBO" };
int statsPanelFieldCount(void) { return 3; }
const char *statsPanelFieldLabel(int i) {
    return i >= 0 && i < 3 ? STATS_LABELS[i] : "";
}
Rectangle statsPanelRect(float boardStartX, const Settings *s) {
    float h = 30.0f + 3 * 40.0f;
    return (Rectangle){ boardStartX - STATS_PANEL_GAP - STATS_PANEL_W, s->StartY + 200.0f, STATS_PANEL_W, h };
}
void drawStatsPanel(GameState *gameState, float boardStartX, const char *header, bool showValues) {
    Settings *settings = gameState->settings;
    Rectangle r = statsPanelRect(boardStartX, settings);
    char ppsText[16];
    char sentText[16];
    char comboText[16];
    snprintf(ppsText, sizeof(ppsText), "%.2f",
        gameState->elapsedTime > 0 ? gameState->piecesPlaced / gameState->elapsedTime : 0.0f);
    snprintf(sentText, sizeof(sentText), "%d", gameState->linesSent);
    snprintf(comboText, sizeof(comboText), "%d", gameState->combo);
    const char *values[3] = { ppsText, sentText, comboText };
    uiDrawText(FACE_UI_BOLD, header, (Vector2){ r.x, r.y }, TYPE_CAPTION, THEME_CREAM);
    DrawRectangle((int)r.x, (int)(r.y + 20), 60, 1, THEME_PANEL_LINE);
    if (gameState->cheats.used) drawCheatsTag(r.x + uiTextWidth(FACE_UI_BOLD, header, TYPE_CAPTION) + 10, r.y - 3, 1.0f);
    float y = r.y + 30.0f;
    for (int i = 0; i < 3; i++) {
        uiDrawText(FACE_UI, STATS_LABELS[i], (Vector2){ r.x, y + 10 }, TYPE_CAPTION, ColorAlpha(THEME_CREAM, 0.6f));
        uiDrawTabularRight(FACE_UI_BOLD, showValues ? values[i] : "-", r.x + r.width, y, TYPE_HEADING, THEME_CREAM);
        y += 40.0f;
    }
}
// W-271: the clear callout under the stats column, beside the board: an
// optional prefix ("T-SPIN", "PERFECT"), the clear in Dela sized by tier, the
// combo, and the character's spell name when it yelled one. Slides in from
// the left over 150 ms, pops, holds longer for bigger clears, fades out.
// W-322: a game where a cheat command ran says so on its stats and results.
void drawCheatsTag(float x, float y, float alpha) {
    float w = uiTextWidth(FACE_UI_BOLD, "CHEATS", 11.0f) + 12;
    Rectangle t = { x, y, w, 18 };
    uiPanel(t, 9.0f, ColorAlpha(THEME_VERMILION, 0.9f * alpha), ColorAlpha(THEME_VERMILION, alpha), 1.0f);
    uiDrawTextCentered(FACE_UI_BOLD, "CHEATS", t, 11.0f, ColorAlpha(THEME_CREAM, alpha));
}
Color calloutColor(int kind) {
    if (kind == CALLOUT_PC) return THEME_GOLD;
    if (kind == CALLOUT_TSPIN) return themeLighten(THEME_PIECE_T, 0.25f);
    if (kind == CALLOUT_TETORISU) return THEME_PIECE_I;
    return THEME_CREAM;
}
float calloutLifetime(int tier) { return 1.2f + 0.3f * (float)tier; }
Rectangle calloutRect(float boardStartX, const Settings *s) {
    Rectangle sp = statsPanelRect(boardStartX, s);
    return (Rectangle){ sp.x - 40, sp.y + sp.height + 24, sp.width + 40, 132 };
}
void drawClearCallout(GameState *gameState, float boardStartX) {
    if (gameState->calloutMain[0] == '\0') return;
    // the results card's full-body figure takes the column once the match is over
    if (resultsCardVisible(gameState)) return;
    float age = gameState->calloutAge;
    float life = calloutLifetime(gameState->calloutTier);
    if (age >= life) return;
    // a newer ability/spell text (cast after this clear) takes over the spot
    if (gameState->actionTextAge < age - 0.001f) return;
    float alpha = age > life - 0.3f ? (life - age) / 0.3f : 1.0f;
    float in = fminf(1.0f, age / 0.15f);
    float ease = 1.0f - (1.0f - in) * (1.0f - in);
    alpha *= ease;
    Rectangle r = calloutRect(boardStartX, gameState->settings);
    float right = r.x + r.width - (1.0f - ease) * 24.0f;
    static const float mainSize[4] = { 30.0f, 36.0f, 42.0f, 48.0f };
    int tier = gameState->calloutTier < 0 ? 0 : (gameState->calloutTier > 3 ? 3 : gameState->calloutTier);
    float pop = 1.0f + 0.3f * expf(-age * 9.0f);
    Color col = calloutColor(gameState->calloutKind);
    float y = r.y;
    if (gameState->calloutPrefix[0]) {
        float ps = uiFitSize(FACE_DISPLAY, gameState->calloutPrefix, r.width, TYPE_BODY, 10.0f);
        float pw = uiTextWidth(FACE_DISPLAY, gameState->calloutPrefix, ps);
        uiDrawText(FACE_DISPLAY, gameState->calloutPrefix, (Vector2){ right - pw + 2, y + 2 }, ps, ColorAlpha(THEME_INK, 0.7f * alpha));
        uiDrawText(FACE_DISPLAY, gameState->calloutPrefix, (Vector2){ right - pw, y }, ps, ColorAlpha(col, alpha));
        y += uiCapHeight(FACE_DISPLAY, ps) + 10;
    }
    float ms = uiFitSize(FACE_DISPLAY, gameState->calloutMain, r.width, mainSize[tier], 14.0f) * pop;
    float mw = uiTextWidth(FACE_DISPLAY, gameState->calloutMain, ms);
    uiDrawText(FACE_DISPLAY, gameState->calloutMain, (Vector2){ right - mw + 3, y + 3 }, ms, ColorAlpha(THEME_INK, 0.75f * alpha));
    uiDrawText(FACE_DISPLAY, gameState->calloutMain, (Vector2){ right - mw, y }, ms, ColorAlpha(col, alpha));
    y += uiCapHeight(FACE_DISPLAY, ms / pop) + 12;
    if (gameState->calloutCombo >= 2) {
        char combo[24];
        snprintf(combo, sizeof(combo), "%d COMBO", gameState->calloutCombo);
        float cw = uiTextWidth(FACE_UI_BOLD, combo, TYPE_BODY);
        uiDrawText(FACE_UI_BOLD, combo, (Vector2){ right - cw, y }, TYPE_BODY, ColorAlpha(THEME_GOLD, alpha));
        y += uiCapHeight(FACE_UI_BOLD, TYPE_BODY) + 10;
    }
    // the spell the character yelled for this clear, in its colour
    if (characterHasAbilities(gameState->characterId) && gameState->actionText[0] &&
        fabsf(gameState->actionTextAge - age) < 0.001f) {
        float ss = uiFitSize(FACE_UI_BOLD, gameState->actionText, r.width, TYPE_CAPTION, 10.0f);
        float sw = uiTextWidth(FACE_UI_BOLD, gameState->actionText, ss);
        uiDrawText(FACE_UI_BOLD, gameState->actionText, (Vector2){ right - sw, y }, ss,
                   ColorAlpha(uiCharacterColor(gameState->characterId, THEME_CREAM), alpha));
    }
}
// The A/S/D icon for one ability, centred on c. rad = 15.6 is the size the match
// HUD uses (a 52 px box); everything scales from it.
void drawAbilityIcon(int characterId, int slot, Vector2 c, float rad) {
    float k = rad / 15.6f;
    if (characterId == CHARACTER_JIAWEI) {
        if (slot == 0) {
            DrawRing(c, rad - 3 * k, rad, 40, 300, 24, (Color){ 150, 220, 255, 255 });
            DrawTriangle((Vector2){ c.x + rad * 0.87f, c.y - rad * 0.5f },
                         (Vector2){ c.x + rad * 0.45f, c.y - rad * 0.95f },
                         (Vector2){ c.x + rad * 1.05f, c.y - rad * 0.95f },
                         (Color){ 150, 220, 255, 255 });
        } else if (slot == 1) {
            uiDrawTextCentered(FACE_DISPLAY, "?", (Rectangle){ c.x - rad, c.y - rad, 2 * rad, 2 * rad },
                               TYPE_HEADING * k, (Color){ 255, 220, 120, 255 });
        } else {
            DrawCircleV(c, 4 * k, (Color){ 200, 160, 255, 255 });
            for (int p = 0; p < 6; p++) {
                float a = p * 60.0f * DEG2RAD;
                DrawCircleV((Vector2){ c.x + cosf(a) * rad * 0.8f, c.y + sinf(a) * rad * 0.8f },
                            5 * k, (Color){ 200, 160, 255, 200 });
            }
        }
    } else if (characterId == CHARACTER_LISA) {
        float mini = 9 * k;
        if (slot == 0) {
            Color col = (Color){ 200, 130, 255, 255 };
            int ox[4] = { -1, 0, 1, 0 }, oy[4] = { 0, 0, 0, 1 };
            for (int q = 0; q < 4; q++)
                DrawRectangleRec((Rectangle){ c.x + ox[q] * mini - mini / 2, c.y + oy[q] * mini - mini / 2, mini, mini }, col);
        } else if (slot == 1) {
            DrawTriangle((Vector2){ c.x, c.y - rad }, (Vector2){ c.x - rad, c.y + rad * 0.7f },
                         (Vector2){ c.x + rad, c.y + rad * 0.7f }, (Color){ 255, 120, 90, 255 });
        } else {
            for (int q = 0; q < 3; q++)
                DrawRectangleRec((Rectangle){ c.x - rad, c.y - rad * 0.6f + q * 9 * k, rad * 2, 6 * k },
                                 (Color){ 140, 230, 160, 255 });
        }
    } else if (characterId == CHARACTER_BLANK) {
        // an empty slot: a short slate dash
        DrawRectangleRec((Rectangle){ c.x - rad * 0.55f, c.y - 1.5f * k, rad * 1.1f, 3 * k }, ColorAlpha(THEME_MUTED, 0.7f));
    }
}
// W-350: Jiawei's undo charges inside his A box, where the cooldown shade was:
// the count in the top-right corner (clear of the key letter and the icon's
// arrow) and one pip per charge along the bottom edge, under the icon's ring.
#define UNDO_LABEL_SIZE 12.0f
void undoCounterLayout(Rectangle box, int charges, Rectangle *label, Rectangle pips[UNDO_CHARGES]) {
    char text[8];
    snprintf(text, sizeof(text), "%d", charges);
    float w = uiTextWidth(FACE_UI_BOLD, text, UNDO_LABEL_SIZE);
    float h = uiCapHeight(FACE_UI_BOLD, UNDO_LABEL_SIZE);
    *label = (Rectangle){ box.x + box.width - 6 - w, box.y + 5, w, h };
    float inset = 5, pipW = 3, pipH = 3;
    float gap = (box.width - 2 * inset - UNDO_CHARGES * pipW) / (float)(UNDO_CHARGES - 1);
    for (int i = 0; i < UNDO_CHARGES; i++)
        pips[i] = (Rectangle){ box.x + inset + i * (pipW + gap), box.y + box.height - 3 - pipH, pipW, pipH };
}
// The A icon's extent in a box (drawAbilityIcon's ring and arrow head).
Rectangle abilityIconBounds(Rectangle box) {
    float rad = box.width * 0.30f;
    Vector2 c = { box.x + box.width / 2, box.y + box.height / 2 + 4 };
    return (Rectangle){ c.x - rad, c.y - rad * 0.95f, rad * 2.05f, rad * 1.95f };
}
static void drawUndoCounter(Rectangle box, int charges, Color identity) {
    Rectangle label, pips[UNDO_CHARGES];
    undoCounterLayout(box, charges, &label, pips);
    char text[8];
    snprintf(text, sizeof(text), "%d", charges);
    uiDrawText(FACE_UI_BOLD, text, (Vector2){ label.x, label.y }, UNDO_LABEL_SIZE,
               charges > 0 ? THEME_CREAM : THEME_VERMILION);
    for (int i = 0; i < UNDO_CHARGES; i++) {
        bool left = i < charges;
        DrawRectangleRounded(pips[i], 0.5f, 4, left ? identity : ColorAlpha(THEME_MUTED, 0.45f));
    }
}
const char *abilityKeyLabel(const Settings *settings, int slot) {
    static const char *DEFAULTS[3] = { "A", "S", "D" };
    if (slot < 0 || slot > 2) return "";
    if (settings == NULL) return DEFAULTS[slot];
    // the few names too long for the box corner even at the smallest size
    switch (abilityKey(settings, slot)) {
        case KEY_BACKSPACE: return "Bksp";
        case KEY_KP_ENTER: return "N Ent";
        case KEY_LEFT_SUPER: return "Sup";
        case KEY_RIGHT_SUPER: return "R Sup";
        default: return keyDisplayName(abilityKey(settings, slot));
    }
}
float abilityKeyLabelSize(const char *label, float maxW) {
    return uiFitSize(FACE_UI_BOLD, label, maxW, TYPE_CAPTION, ABILITY_KEY_MIN_SIZE);
}
Rectangle abilityKeyLabelRect(Rectangle box, const char *label, Vector2 inset, float rightLimit, float *sizeOut) {
    float room = (rightLimit > 0 ? rightLimit - 3 : box.width - inset.x) - inset.x;
    float size = abilityKeyLabelSize(label, room);
    float x = box.x + inset.x, y = box.y + inset.y + (TYPE_CAPTION - size) / 2;
    float w = uiTextWidth(FACE_UI_BOLD, label, size);
    if (x + w > box.x + box.width / 2 - 6) {
        // a name wider than a letter reaches over the icon's top: it sits
        // higher, small enough to stay clear of the icon
        y = box.y + fminf(inset.y, 4.0f);
        float iconTop = abilityIconBounds(box).y;
        while (size > ABILITY_KEY_MIN_SIZE && y + uiCapHeight(FACE_UI_BOLD, size) > iconTop - 1) size -= 0.5f;
        w = uiTextWidth(FACE_UI_BOLD, label, size);
    }
    if (sizeOut != NULL) *sizeOut = size;
    return (Rectangle){ x, y, w, uiCapHeight(FACE_UI_BOLD, size) };
}
void drawAbilityBar(GameState *gameState) {
    if (!characterHasAbilities(gameState->characterId)) return;
    Settings *settings = gameState->settings;
    Board *board = gameState->boards->leftBoard;
    float boardW = board->xBlocks * settings->BlockSize;
    float box = 52, gap = 12;
    float totalW = 3 * box + 2 * gap;
    float x0 = board->startX + boardW / 2 - totalW / 2;
    float y0 = board->startY + board->yBlocks * settings->BlockSize + 10;
    float fracs[3] = { 0, 0, 0 };
    bool idle[3] = { false, false, false };   // nothing to do yet, but no shade
    bool jiawei = gameState->characterId == CHARACTER_JIAWEI;
    if (jiawei) {
        // W-350: charges, no cooldown; shaded only once they run out
        if (undoCharges(gameState) <= 0) fracs[0] = 1.0f;
        else if (undoDepth(gameState) <= 0) idle[0] = true;
        float ready = gameState->abilityCharge / ZEN_COST;
        if (ready > 1) ready = 1;
        fracs[2] = 1.0f - ready;
    } else if (gameState->characterId == CHARACTER_LISA) {
        if (gameState->cooldownA > 0) fracs[0] = gameState->cooldownA / FORESIGHT_COOLDOWN;
        else { float r = gameState->abilityCharge / FORESIGHT_COST; if (r > 1) r = 1; fracs[0] = 1.0f - r; }
        if (gameState->cooldownS > 0) fracs[1] = gameState->cooldownS / SPIKE_COOLDOWN;
        else { float r = gameState->abilityCharge / SPIKE_COST; if (r > 1) r = 1; fracs[1] = 1.0f - r; }
        if (gameState->cooldownD > 0) fracs[2] = gameState->cooldownD / CLEANSTACK_COOLDOWN;
        else { float r = gameState->abilityCharge / CLEANSTACK_COST; if (r > 1) r = 1; fracs[2] = 1.0f - r; }
    }
    float t = (float)GetTime();
    // Ready abilities wear the character's colour; charging ones sit in the frame colour
    // with the remaining fraction shaded from the top.
    Color identity = uiCharacterColor(gameState->characterId, THEME_GOLD);
    for (int i = 0; i < 3; i++) {
        bool ready = fracs[i] <= 0.0f && !idle[i];
        float bob = ready ? sinf(t * 2.5f + (float)i * 1.7f) * 2.0f : 0.0f;
        Rectangle r = { x0 + i * (box + gap), y0 + bob, box, box };
        uiPanel(r, 10.0f, THEME_WELL, ready ? identity : THEME_FRAME, 2.0f);
        if (ready) {
            float ga = 0.10f + 0.07f * sinf(t * 3.0f + (float)i);
            uiPanel(uiInset(r, 2, 2), 8.0f, ColorAlpha(identity, ga), BLANK, 0.0f);
        }
        const char *key = abilityKeyLabel(settings, i);
        float limit = 0;
        if (jiawei && i == 0) {   // clear of the undo count in the top-right corner
            Rectangle label, pips[UNDO_CHARGES];
            undoCounterLayout(r, undoCharges(gameState), &label, pips);
            limit = label.x - r.x;
        }
        float ks;
        Rectangle kr = abilityKeyLabelRect(r, key, ABILITY_KEY_INSET_BAR, limit, &ks);
        uiDrawText(FACE_UI_BOLD, key, (Vector2){ kr.x, kr.y }, ks, ready ? THEME_CREAM : THEME_MUTED);
        drawAbilityIcon(gameState->characterId, i, (Vector2){ r.x + box / 2, r.y + box / 2 + 4 }, box * 0.30f);
        if (!ready) {
            Rectangle shade = uiInset(r, 2, 2);
            shade.height *= fracs[i];
            if (shade.height > 0.5f)
                DrawRectangleRounded(shade, uiRoundness(shade, 8.0f), 6, ColorAlpha(THEME_SKY_LOW, 0.72f));
        }
        if (jiawei && i == 0) drawUndoCounter(r, undoCharges(gameState), identity);
    }
}
void drawClearFx(GameState *gameState) {
    if (gameState->clearFxTimer <= 0 || gameState->clearFxCount == 0) return;
    Settings *settings = gameState->settings;
    Board *board = gameState->boards->leftBoard;
    float p = 1.0f - gameState->clearFxTimer / 0.25f;
    if (p < 0) p = 0;
    if (p > 1) p = 1;
    float bs = settings->BlockSize;
    for (int r = 0; r < gameState->clearFxCount; r++) {
        int y = gameState->clearFxRows[r];
        float h = bs * (1.0f - p * 0.85f);
        Rectangle rect = { board->startX, board->startY + y * bs + (bs - h) / 2,
                           board->xBlocks * bs, h };
        DrawRectangleRec(rect, (Color){ 255, 255, 255, (unsigned char)((1.0f - p) * 220) });
    }
}
void drawLockFx(GameState *gameState) {
    if (roundEndHidesPiece(0)) return;   // W-391: the round-end beat owns the boards
    if (!gameState->lockFxActive) return;
    Settings *settings = gameState->settings;
    Board *board = gameState->boards->leftBoard;
    float p = gameState->lockFxTimer / 0.15f;
    if (p < 0) p = 0;
    if (p > 1) p = 1;
    float grow = 1.0f + 0.14f * sinf(p * 3.14159f);
    float bs = settings->BlockSize;
    for (int c = 0; c < 4; c++) {
        float cx = board->startX + (gameState->lockFxCells[c][0] + 0.5f) * bs;
        float cy = board->startY + (gameState->lockFxCells[c][1] + 0.5f) * bs;
        float sz = bs * grow;
        DrawRectangleRec((Rectangle){ cx - sz / 2, cy - sz / 2, sz, sz },
                         (Color){ 255, 255, 255, (unsigned char)(p * 140) });
    }
}
// W-317: the pieces crash one after another, speeding up as they fall; each
// joins the board as it lands (landTheoryPiece), all inside the stall.
void drawTheoryFx(GameState *gameState) {
    if (!gameState->theoryFxActive || gameState->countdown > 0) return;
    Settings *settings = gameState->settings;
    float age = THEORY_FX_DURATION - gameState->theoryFxTimer;
    int bs = settings->BlockSize;
    for (int i = gameState->theoryFxLanded; i < gameState->theoryFxCount; i++) {
        float k = (age - THEORY_FX_STAGGER * (float)i) / THEORY_FX_FALL;
        if (k <= 0) continue;
        if (k > 1) k = 1;
        Board *board = gameState->theoryFxBoard[i] == 0 ? gameState->boards->leftBoard
                                                         : gameState->boards->rightBoard;
        float anchorY = -2.0f + (gameState->theoryFxRestY[i] + 2.0f) * k * k;
        Color color = getMinoColor(gameState->theoryFxType[i]);
        for (int c = 0; c < 4; c++) {
            float bx = (float)(gameState->theoryFxAnchorX[i] + gameState->theoryFxOffs[i][c][0]);
            float by = anchorY + (float)gameState->theoryFxOffs[i][c][1];
            if (by < 0) continue;
            Rectangle r = { board->startX + bx * bs, board->startY + by * bs, (float)bs, (float)bs };
            float trail = fminf(r.y - board->startY, (float)bs * 6.0f * k);   // the streak behind it
            if (trail > 0)
                DrawRectangleRec((Rectangle){ r.x, r.y - trail, (float)bs, trail },
                                 (Color){ 255, 255, 255, (unsigned char)(40 + 60 * k) });
            DrawRectangleRec(r, color);
            DrawRectangleLinesEx(r, 2, WHITE);
        }
    }
}
void drawUndoFx(GameState *gameState) {
    if (!gameState->undoFxActive) return;
    Settings *settings = gameState->settings;
    Board *board = gameState->boards->leftBoard;
    float t = gameState->undoFxTimer / UNDO_FX_DURATION;
    if (t < 0) t = 0;
    float a = (t > 0.65f) ? (1.0f - t) / 0.35f : t / 0.65f;
    if (a < 0) a = 0;
    if (a > 1) a = 1;
    Color white = { 255, 255, 255, (unsigned char)(255 * a) };
    for (int i = 0; i < 4; i++) {
        int x = gameState->undoFxCells[i][0];
        int y = gameState->undoFxCells[i][1];
        if (x < 0 || x >= board->xBlocks || y < 0 || y >= board->yBlocks) continue;
        Rectangle r = { board->startX + x * settings->BlockSize,
                        board->startY + y * settings->BlockSize,
                        settings->BlockSize, settings->BlockSize };
        DrawRectangleRec(r, white);
        DrawRectangleLinesEx(r, 2, white);
    }
}
// W-300: the activation flash is drawn by view/zenFx.c, in the inked cells.
void drawZenFlash(GameState *gameState) {
    (void)gameState;
}
void drawGameTimer(GameState *gameState) {
    Settings *settings = gameState->settings;
    char text[16];
    formatTime(gameState->elapsedTime, text, sizeof(text));
    float w = uiTabularWidth(FACE_DISPLAY, text, TYPE_HEADING);
    uiDrawTabular(FACE_DISPLAY, text, (Vector2){ settings->ScreenWidth / 2.0f - w / 2.0f, 18 }, TYPE_HEADING, WHITE);
}
void drawCountdown(GameState *gameState) {
    if (gameState->countdown <= 0) return;
    Settings *settings = gameState->settings;
    Board *board = gameState->boards->leftBoard;
    char num[8];
    snprintf(num, sizeof(num), "%d", (int)ceilf(gameState->countdown));
    float boardW = board->xBlocks * settings->BlockSize;
    float w = uiTabularWidth(FACE_DISPLAY, num, TYPE_COUNTDOWN);
    Vector2 at = { board->startX + boardW / 2 - w / 2, settings->StartY + 280 };
    uiDrawTabular(FACE_DISPLAY, num, (Vector2){ at.x + 3, at.y + 4 }, TYPE_COUNTDOWN, ColorAlpha(THEME_INK, 0.8f));
    uiDrawTabular(FACE_DISPLAY, num, at, TYPE_COUNTDOWN, THEME_GOLD);
}
// A HUD meter: a recessed well with a rounded fill and a thin frame.
void drawHudBar(Rectangle r, float frac, Color fill) {
    if (frac < 0) frac = 0;
    if (frac > 1) frac = 1;
    float rad = r.height / 2.0f;
    uiPanel(r, rad, THEME_WELL, BLANK, 0.0f);
    Rectangle f = uiInset(r, 2, 2);
    f.width *= frac;
    if (f.width >= 1.0f) DrawRectangleRounded(f, uiRoundness(f, rad - 2), 6, fill);
    uiPanel(r, rad, BLANK, THEME_FRAME, 1.0f);
}
Rectangle holdActionBarRect(const GameState *gameState) {
    const Board *board = gameState->boards->leftBoard;
    float bs = (float)gameState->settings->BlockSize;
    float bw = board->xBlocks * bs;
    float w = bw - 16.0f < 240.0f ? bw - 16.0f : 240.0f;
    if (w < 80.0f) w = bw;
    // one line in the top buffer row, above where pieces spawn (rows 1-2)
    float h = bs - 4.0f < 26.0f ? bs - 4.0f : 26.0f;
    if (h < 18.0f) h = 18.0f;
    return (Rectangle){ board->startX + (bw - w) / 2.0f, board->startY + 2.0f, w, h };
}
void drawHoldActionBar(GameState *gameState) {
    if (!holdActionVisible(&gameState->holdAction)) return;
    bool online = gameState->menuState->whichMenu == multiplayerMenu;
    HoldOutcome outcome = holdActionOutcome(online, gameState->botState != NULL);
    Color accent = outcome == HOLD_OUTCOME_RESTART ? THEME_GOLD : THEME_VERMILION;
    Rectangle r = holdActionBarRect(gameState);
    uiPanel(r, r.height / 2.0f, ColorAlpha(THEME_PANEL, 0.94f), accent, 1.5f);
    const char *label = holdActionLabel(outcome);
    float lw = uiTextWidth(FACE_UI_BOLD, label, TYPE_CAPTION);
    uiDrawText(FACE_UI_BOLD, label, (Vector2){ r.x + 12, uiCenteredY(FACE_UI_BOLD, r, TYPE_CAPTION) }, TYPE_CAPTION,
               THEME_CREAM);
    float bx = r.x + 12 + lw + 10;
    drawHudBar((Rectangle){ bx, r.y + r.height / 2.0f - 4.0f, r.x + r.width - 12 - bx, 8 },
               holdActionProgress(&gameState->holdAction), accent);
}
void drawGarbageWarning(GameState *gameState) {
    if (roundEndHidesPiece(0)) return;   // W-391
    if (gameState->linesToRecieve <= 0) return;
    Board *board = gameState->boards->leftBoard;
    Settings *settings = gameState->settings;
    int top = -1;
    int bottom = -1;
    for (int x = 0; x < board->xBlocks; x++)
        for (int y = 0; y < board->yBlocks; y++)
            if (getBlock(board, x, y)->occupied) {
                if (top < 0 || y < top) top = y;
                if (y > bottom) bottom = y;
            }
    float boardRight = board->startX + board->xBlocks * settings->BlockSize;
    if (gameState->garbageEdgeGlow) {
        float pulse = 0.5f + 0.5f * sinf((float)GetTime() * 8.0f);
        // danger pulses the well's frame in vermilion (never tints the cells)
        float bs = (float)settings->BlockSize;
        int buf = board->yBlocks > BUFFER_ROWS ? BUFFER_ROWS : 0;
        float pad = BOARD_OUTLINE_THICKNESS + 3.0f;
        Rectangle edge = { board->startX - pad, board->startY + buf * bs - pad,
                           board->xBlocks * bs + 2 * pad, (board->yBlocks - buf) * bs + 2 * pad };
        DrawRectangleRoundedLinesEx(edge, uiRoundness(edge, 9.0f), 6, 2.0f + 2.0f * pulse,
                                    ColorAlpha(THEME_VERMILION, (140 + 100 * pulse) / 255.0f));
    }
    if (bottom >= 0) {
        int row = bottom - gameState->linesToRecieve;
        if (row < 0) row = 0;
        if (row < board->yBlocks) {
            float ly = board->startY + row * settings->BlockSize;
            DrawLineEx((Vector2){ board->startX, ly }, (Vector2){ boardRight, ly },
                       2.5f, (Color){ 255, 60, 60, 140 });
        }
    }
    for (int x = 0; x < board->xBlocks; x++)
        for (int y = 0; y < board->yBlocks; y++) {
            Block *b = getBlock(board, x, y);
            if (b->occupied) continue;
            if (bottom >= 0) {
                int row = bottom - gameState->linesToRecieve;
                if (row < 0) row = 0;
                if (y > row) DrawRectangleRec(b->rect, (Color){ 255, 60, 60, GARBAGE_WASH_ALPHA });
            }
        }
    if (!settings->GarbageWarning) return;
    float pulse = 0.5f + 0.5f * sinf((float)GetTime() * 4.0f);
    pulse = pulse * pulse * (3.0f - 2.0f * pulse);
    Color red = { 255, 50, 50, (unsigned char)(18 + 22 * pulse) };
    Color white = { 255, 255, 255, (unsigned char)(28 * pulse) };
    for (int x = 0; x < board->xBlocks; x++) {
        int surface = -1;
        for (int y = 0; y < board->yBlocks; y++)
            if (getBlock(board, x, y)->occupied) { surface = y; break; }
        if (surface < 0) continue;
        for (int k = 1; k <= gameState->linesToRecieve; k++) {
            int y = surface - k;
            if (y < 0) break;
            Block *b = getBlock(board, x, y);
            if (b->occupied) continue;
            DrawRectangleRec(b->rect, red);
            DrawRectangleRec(b->rect, white);
        }
    }
}
Rectangle combatTickerRect(void) {
    return (Rectangle){ 750, 64, 300, 92 };
}
Rectangle duelRecordRect(void) {
    return (Rectangle){ 884, 8, 160, 50 };
}
void tickerPush(GameState *gameState, uint8_t event, const char *text) {
    char clipped[72];
    snprintf(clipped, sizeof(clipped), "%s", text);
    if (strlen(clipped) > 24) clipped[24] = '\0';
    if (gameState->combatTickerCount < 0 || gameState->combatTickerCount > 4)
        gameState->combatTickerCount = 0;
    if (gameState->combatTickerCount < 4) {
        int i = gameState->combatTickerCount++;
        snprintf(gameState->combatTicker[i], 72, "%s", clipped);
        gameState->combatTickerAge[i] = 0.0f;
        gameState->combatTickerEvent[i] = event;
    } else {
        for (int i = 0; i < 3; i++) {
            memcpy(gameState->combatTicker[i], gameState->combatTicker[i + 1], 72);
            gameState->combatTickerAge[i] = gameState->combatTickerAge[i + 1];
            gameState->combatTickerEvent[i] = gameState->combatTickerEvent[i + 1];
        }
        snprintf(gameState->combatTicker[3], 72, "%s", clipped);
        gameState->combatTickerAge[3] = 0.0f;
        gameState->combatTickerEvent[3] = event;
    }
}
void drawCombatTicker(GameState *gameState) {
    Rectangle r = combatTickerRect();
    for (int i = 0; i < gameState->combatTickerCount; i++) {
        float age = gameState->combatTickerAge[i];
        float alpha = age < 0.2f ? age / 0.2f : (age > 3.4f ? (4.0f - age) / 0.6f : 1.0f);
        if (alpha <= 0) continue;
        Color c = THEME_CREAM;
        float y = r.y + 4 + i * 23;
        uiDrawText(FACE_UI_BOLD, gameState->combatTicker[i], (Vector2){ r.x + 6 + 2, y + 2 }, TYPE_CAPTION, ColorAlpha(THEME_INK, alpha * 0.7f));
        uiDrawText(FACE_UI_BOLD, gameState->combatTicker[i], (Vector2){ r.x + 6, y }, TYPE_CAPTION, ColorAlpha(c, alpha));
    }
}
// One board's column: the lantern meters left of it (W-272), the board, and
// its hold and next panels.
static int boardColumn(Board *b, float blockSize, Hold *hold, PreviewCol *next, Rectangle *out, int n, int max) {
    if (b == NULL || n >= max) return n;
    float bw = b->xBlocks * blockSize, bh = b->yBlocks * blockSize;
    float x0 = b->startX - METER_COLUMN_W, x1 = b->startX + bw, y0 = (float)b->startY, y1 = b->startY + bh;
    if (hold != NULL) {
        Rectangle h = holdPanelRect(hold->rect);
        if (h.x < x0) x0 = h.x;
        if (h.y < y0) y0 = h.y;
    }
    if (next != NULL) {
        Rectangle p = previewPanelRect(next);
        if (p.x + p.width > x1) x1 = p.x + p.width;
        if (p.y < y0) y0 = p.y;
    }
    out[n++] = (Rectangle){ x0, y0, x1 - x0, y1 - y0 };
    return n;
}
int lanternKeepOut(GameState *gs, Rectangle *out, int max) {
    int n = 0;
    MenuState *m = gs->menuState;
    Settings *s = gs->settings;
    if (n < max) out[n++] = (Rectangle){ 20, 18, 168, 40 };  // Back / Quit (top-left on every screen)
    WhichMenu w = m->whichMenu;
    if (w == gamingMenu || w == multiplayerMenu) {
        float tw = 140.0f;  // the match timer, centred on the screen
        if (n < max) out[n++] = (Rectangle){ s->ScreenWidth / 2.0f - tw / 2, 18, tw, uiCapHeight(FACE_DISPLAY, TYPE_HEADING) };
        // W-361: the finale chip's place stays clear all match, so no lantern pops out when it appears
        if (n < max) out[n++] = finaleChipRect(s);
        n = boardColumn(gs->boards->leftBoard, s->BlockSize, gs->hold, gs->previewCol, out, n, max);
        if (w == gamingMenu && gs->botState != NULL) {
            GameState *bot = gs->botState;
            n = boardColumn(bot->boards->leftBoard, bot->settings->BlockSize, bot->hold, bot->previewCol, out, n, max);
            if (botSeriesActive(gs) && n < max) out[n++] = botSeriesRecordRect(s);  // W-370
        }
        if (w == multiplayerMenu) {
            n = boardColumn(gs->boards->rightBoard, s->BlockSize, gs->rightHold, gs->rightPreviewCol, out, n, max);
            if (n < max) out[n++] = combatTickerRect();
            if (n < max) out[n++] = duelRecordRect();
        }
    } else if (w == charMenu) {
        if (n < max) out[n++] = (Rectangle){ 600, CHAR_TITLE_Y, 400, uiCapHeight(FACE_DISPLAY, TYPE_HEADING) };
    } else if (w == onlineMenu) {  // W-148: account strip + leaderboard panel
        if (n < max) out[n++] = onlineAccountRect();
        if (n < max) out[n++] = onlineLeaderboardRect();
    } else if (w == lobbyMenu) {  // W-148: title, seat cards, Start
        if (n < max) out[n++] = (Rectangle){ 100, 82, 120, 30 };
        if (n < max) out[n++] = lobbyCardRect(0);
        if (n < max) out[n++] = lobbyCardRect(1);
        if (m->isHosting && n < max) out[n++] = m->lobbyMenu->start->rect;
        if (n < max) out[n++] = chatLobbyPanelRect();
        if (lobbyChipVisible(gs) && n < max) out[n++] = lobbyCodeChipRect();
    }
    if ((w == gamingMenu || w == multiplayerMenu) && chatColumnVisible(gs) && n < max) {
        Rectangle col;
        chatColumnRect(gs, &col);
        out[n++] = col;
    }
    return n;
}
