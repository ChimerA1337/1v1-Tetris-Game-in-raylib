#include "raylib.h"
#include "view/stats.h"
#include "view/menu.h"
#include "shared/settings.h"
#include <stdio.h>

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
    formatTime(gameState->elapsedTime, timeText, sizeof(timeText));
    snprintf(ppsText, sizeof(ppsText), "%.2f",
        gameState->elapsedTime > 0 ? gameState->piecesPlaced / gameState->elapsedTime : 0.0f);
    snprintf(piecesText, sizeof(piecesText), "%d", gameState->piecesPlaced);
    snprintf(linesText, sizeof(linesText), "%d", gameState->linesCleared);
    snprintf(sentText, sizeof(sentText), "%d", gameState->linesSent);
    snprintf(comboText, sizeof(comboText), "%d", gameState->combo);

    const char *labels[6] = { "TIME", "PPS", "PIECES", "LINES", "SENT", "COMBO" };
    const char *values[6] = { timeText, ppsText, piecesText, linesText, sentText, comboText };

    for (int i = 0; i < 6; i++) {
        DrawTextEx(font, labels[i], (Vector2){ x, y }, 20, 1, GRAY);
        DrawTextEx(font, showValues ? values[i] : "-", (Vector2){ x + 110, y }, 20, 1, LIGHTGRAY);
        y += rowH;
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
