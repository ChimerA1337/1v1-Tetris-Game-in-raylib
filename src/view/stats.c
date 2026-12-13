#include "raylib.h"
#include "view/stats.h"
#include "view/menu.h"
#include "view/block.h"
#include "shared/settings.h"
#include "shared/definitions.h"
#include "model/tetrisLogic.h"
#include <stdio.h>
#include <math.h>

static void formatTime(float seconds, char *out, size_t outSize) {
    int total = (int)seconds;
    if (total < 0) total = 0;
    snprintf(out, outSize, "%02d:%02d", total / 60, total % 60);
}

void drawStatsPanel(GameState *gameState, float boardStartX, const char *header, bool showValues, Font font) {
    Settings *settings = gameState->settings;
    float x = boardStartX - 260;
    float y = settings->StartY + 230;
    const float rowH = 30;

    DrawTextEx(font, header, (Vector2){ x, y }, 24, 1, SKYBLUE);
    y += rowH;

    char timeText[16];
    char ppsText[16];
    char piecesText[16];
    char linesText[16];
    char sentText[16];
    char comboText[16];
    char finesseText[16];
    char chargeText[16];
    formatTime(gameState->elapsedTime, timeText, sizeof(timeText));
    snprintf(ppsText, sizeof(ppsText), "%.2f",
        gameState->elapsedTime > 0 ? gameState->piecesPlaced / gameState->elapsedTime : 0.0f);
    snprintf(piecesText, sizeof(piecesText), "%d", gameState->piecesPlaced);
    snprintf(linesText, sizeof(linesText), "%d", gameState->linesCleared);
    snprintf(sentText, sizeof(sentText), "%d", gameState->linesSent);
    snprintf(comboText, sizeof(comboText), "%d", gameState->combo);
    snprintf(finesseText, sizeof(finesseText), "%d", gameState->finesseErrors);
    snprintf(chargeText, sizeof(chargeText), "%.0f", gameState->abilityCharge);

    const char *labels[8] = { "TIME", "PPS", "PIECES", "LINES", "SENT", "COMBO", "FINESSE", "CHARGE" };
    const char *values[8] = { timeText, ppsText, piecesText, linesText, sentText, comboText, finesseText, chargeText };

    for (int i = 0; i < 8; i++) {
        DrawTextEx(font, labels[i], (Vector2){ x, y }, 20, 1, GRAY);
        DrawTextEx(font, showValues ? values[i] : "-", (Vector2){ x + 110, y }, 20, 1, LIGHTGRAY);
        y += rowH;
    }
}

// Ability bar: three boxes under the board (A, S, D) with little art for each
// ability. Cooldowns/charge show as a grey pie that shrinks as the ability
// becomes ready (undo cooldown runs off over UNDO_COOLDOWN seconds; the zen
// ultimate fills up as charge approaches ZEN_COST).
void drawAbilityBar(GameState *gameState) {
    if (gameState->characterId == 0) return;
    Settings *settings = gameState->settings;
    Font font = gameState->menuState->settingsMenu->smallFont;
    Board *board = gameState->boards->leftBoard;
    float boardW = board->xBlocks * settings->BlockSize;
    float box = 52, gap = 12;
    float totalW = 3 * box + 2 * gap;
    float x0 = board->startX + boardW / 2 - totalW / 2;
    float y0 = board->startY + board->yBlocks * settings->BlockSize + 10;

    const char *keys[3] = { "A", "S", "D" };
    for (int i = 0; i < 3; i++) {
        Rectangle r = { x0 + i * (box + gap), y0, box, box };
        DrawRectangleRec(r, (Color){ 24, 24, 34, 255 });
        DrawRectangleLinesEx(r, 2, SKYBLUE);
        DrawTextEx(font, keys[i], (Vector2){ r.x + 4, r.y + 2 }, 16, 1, LIGHTGRAY);
        Vector2 c = { r.x + box / 2, r.y + box / 2 + 4 };
        float rad = box * 0.30f;
        if (i == 0) {
            // Undo: circular arrow (ring + arrowhead)
            DrawRing(c, rad - 3, rad, 40, 300, 24, (Color){ 150, 220, 255, 255 });
            DrawTriangle((Vector2){ c.x + rad * 0.87f, c.y - rad * 0.5f },
                         (Vector2){ c.x + rad * 0.45f, c.y - rad * 0.95f },
                         (Vector2){ c.x + rad * 1.05f, c.y - rad * 0.95f },
                         (Color){ 150, 220, 255, 255 });
        } else if (i == 1) {
            // Forget the Theory (passive): a "?" glyph
            const char *q = "?";
            Vector2 qs = MeasureTextEx(font, q, 30, 1);
            DrawTextEx(font, q, (Vector2){ c.x - qs.x / 2, c.y - qs.y / 2 }, 30, 1,
                       (Color){ 255, 220, 120, 255 });
        } else {
            // Zen: lotus — center dot + petal ring
            DrawCircleV(c, 4, (Color){ 200, 160, 255, 255 });
            for (int p = 0; p < 6; p++) {
                float a = p * 60.0f * DEG2RAD;
                DrawCircleV((Vector2){ c.x + cosf(a) * rad * 0.8f, c.y + sinf(a) * rad * 0.8f },
                            5, (Color){ 200, 160, 255, 200 });
            }
        }
        // grey pie overlay: fraction of the box still greyed out
        float frac = 0.0f;
        if (i == 0 && gameState->undoCooldown > 0)
            frac = gameState->undoCooldown / UNDO_COOLDOWN;
        if (i == 2) {
            float ready = gameState->abilityCharge / ZEN_COST;
            if (ready > 1) ready = 1;
            frac = 1.0f - ready;
        }
        if (frac > 0.0f) // grey fills the whole box, shrinking as it becomes ready
            DrawRectangleRec((Rectangle){ r.x, r.y, box, box * frac },
                             (Color){ 60, 60, 70, 200 });
    }
}

// Undo fanfare: the removed cells blink white and ease out (alpha fades with
// a quadratic ease over UNDO_FX_DURATION seconds).
void drawUndoFx(GameState *gameState) {
    if (!gameState->undoFxActive) return;
    Settings *settings = gameState->settings;
    Board *board = gameState->boards->leftBoard;
    float t = gameState->undoFxTimer / UNDO_FX_DURATION; // 1 -> 0
    if (t < 0) t = 0;
    // first ~35%: quickly fade TO white; then quickly fade away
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

// Brief white flash over all occupied blocks when the zen zone starts.
void drawZenFlash(GameState *gameState) {
    if (gameState->zenFlashTimer <= 0) return;
    Settings *settings = gameState->settings;
    Board *board = gameState->boards->leftBoard;
    float a = gameState->zenFlashTimer / ZEN_FLASH_DURATION;
    if (a > 1) a = 1;
    Color white = { 255, 255, 255, (unsigned char)(220 * a) };
    for (int i = 0; i < board->xBlocks; i++)
        for (int j = 0; j < board->yBlocks; j++) {
            Block *b = getBlock(board, i, j);
            if (b->occupied) DrawRectangleRec(b->rect, white);
        }
}

void drawGameTimer(GameState *gameState) {
    Settings *settings = gameState->settings;
    Font font = gameState->menuState->settingsMenu->smallFont;
    char text[16];
    formatTime(gameState->elapsedTime, text, sizeof(text));
    Vector2 size = MeasureTextEx(font, text, 40, 1);
    DrawTextEx(font, text, (Vector2){ settings->ScreenWidth / 2.0f - size.x / 2.0f, 15 }, 40, 1, WHITE);
}

// Stamina bar above the player's board: drains when placing minos.
void drawStaminaBar(GameState *gameState) {
    Settings *settings = gameState->settings;
    float w = settings->GridWidth * settings->BlockSize;
    float x = settings->StartX;
    float y = settings->StartY - 36;
    float frac = gameState->stamina / gameState->staminaMax;
    if (frac < 0) frac = 0;
    if (frac > 1) frac = 1;
    DrawRectangleRec((Rectangle){ x, y, w, 12 }, (Color){ 40, 40, 48, 255 });
    DrawRectangleRec((Rectangle){ x, y, w * frac, 12 },
                     frac > 0.25f ? (Color){ 90, 200, 250, 255 } : (Color){ 230, 80, 80, 255 });
    DrawRectangleLinesEx((Rectangle){ x, y, w, 12 }, 1, GRAY);
}

// Red bar just under the stamina bar: fills up as the garbage timer counts
// down — empty means a full GARBAGE_INTERVAL left, full means garbage lands now.
void drawGarbageTimerBar(GameState *gameState) {
    Settings *settings = gameState->settings;
    float w = settings->GridWidth * settings->BlockSize;
    float x = settings->StartX;
    float y = settings->StartY - 22;
    float frac = garbageBarFraction(gameState);
    if (frac < 0) frac = 0;
    if (frac > 1) frac = 1;
    DrawRectangleRec((Rectangle){ x, y, w, 10 }, (Color){ 40, 40, 48, 255 });
    DrawRectangleRec((Rectangle){ x, y, w * frac, 10 }, (Color){ 220, 60, 60, 255 });
    DrawRectangleLinesEx((Rectangle){ x, y, w, 10 }, 1, GRAY);
}

// While garbage is queued, draw a line across the whole board through the row
// where the topmost block of the stack will end up after the garbage lands.
// If the "Garbage blink" setting is on, additionally tint the empty cells
// above each column's surface red with a soft pulsing white ease-in/out.
void drawGarbageWarning(GameState *gameState) {
    if (gameState->linesToRecieve <= 0) return;
    Board *board = gameState->boards->leftBoard;
    Settings *settings = gameState->settings;

    int top = -1;    // highest occupied block on the board (smallest y)
    int bottom = -1; // lowest occupied block (largest y)
    for (int x = 0; x < board->xBlocks; x++)
        for (int y = 0; y < board->yBlocks; y++)
            if (getBlock(board, x, y)->occupied) {
                if (top < 0 || y < top) top = y;
                if (y > bottom) bottom = y;
            }
    float boardRight = board->startX + board->xBlocks * settings->BlockSize;
    if (top >= 0) {
        // light blue line on top of the row the stack top will land on
        int row = top - gameState->linesToRecieve;
        if (row < 0) row = 0;
        if (row < board->yBlocks) {
            float ly = board->startY + row * settings->BlockSize;
            DrawLineEx((Vector2){ board->startX, ly }, (Vector2){ boardRight, ly },
                       2.5f, (Color){ 135, 206, 250, 160 });
        }
    }
    if (bottom >= 0) {
        // red line on top of the row the bottom of the stack will land on
        int row = bottom - gameState->linesToRecieve;
        if (row < 0) row = 0;
        if (row < board->yBlocks) {
            float ly = board->startY + row * settings->BlockSize;
            DrawLineEx((Vector2){ board->startX, ly }, (Vector2){ boardRight, ly },
                       2.5f, (Color){ 255, 60, 60, 140 });
        }
    }

    if (!settings->GarbageWarning) return;
    float pulse = 0.5f + 0.5f * sinf((float)GetTime() * 4.0f);
    pulse = pulse * pulse * (3.0f - 2.0f * pulse); // smoothstep ease in/out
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
