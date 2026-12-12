#ifndef STATS_H
#define STATS_H

#include "model/gameState.h"
#include "raylib.h"
#include <stdbool.h>

void drawStatsPanel(GameState *gameState, float boardStartX, const char *header, bool showValues, Font font);
void drawGameTimer(GameState *gameState);

#endif
