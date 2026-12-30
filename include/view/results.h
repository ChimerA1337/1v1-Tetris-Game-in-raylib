#ifndef VIEW_RESULTS_H
#define VIEW_RESULTS_H
#include "raylib.h"
#include <stdbool.h>
#include <stddef.h>
#include "model/gameState.h"
// W-273: the results card. Vs bot and solo it sits on the player's board with
// Rematch / Menu (vs bot after the W-391 round-end beat, at roundEndCardDelay); online it is a compact strip under
// the series score card (no buttons: the next round starts by itself).
#define RESULTS_CARD_W 340.0f
#define RESULTS_CARD_H 262.0f
#define RESULTS_DELAY 0.45f      // solo: the KO stamp lands first (vs bot: roundEndCardDelay)
#define RESULTS_STRIP_H 66.0f
typedef struct ResultsStats {
    float pps;
    float apm;          // attack per minute (cancelled lines included)
    int sent;
    int maxCombo;
    char best[32];      // "T-SPIN DOUBLE", "-" when nothing was cleared
    int bestKind;       // CALLOUT_*
    float time;
} ResultsStats;
void resultsStats(const GameState *gs, ResultsStats *out);
// Formats one cell value ("1.85", "42.0", "23", "4").
void resultsValue(const ResultsStats *r, int cell, char *out, size_t outSize);
const char *resultsLabel(int cell);    // PPS, APM, SENT, MAX COMBO, BEST CLEAR
#define RESULTS_CELLS 5
Rectangle resultsCardRect(const GameState *gs);
Rectangle resultsButtonRect(const GameState *gs, int i);   // 0 Rematch, 1 Menu
Rectangle resultsStripRect(void);
// W-370: vs bot series, the score card and strip centred on the screen; the
// results buttons (resultsButtonRect) sit under the strip while a series runs.
Rectangle botSeriesCardRect(const GameState *gs);
Rectangle botSeriesStripRect(const GameState *gs);
bool resultsCardVisible(const GameState *gs);
void drawResultsCard(GameState *gs, int focus);
void drawResultsStrip(GameState *gs);
#endif
