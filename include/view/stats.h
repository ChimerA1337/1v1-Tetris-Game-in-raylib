#ifndef STATS_H
#define STATS_H

#include "model/gameState.h"
#include "raylib.h"
#include <stdbool.h>

void drawStatsPanel(GameState *gameState, float boardStartX, const char *header, bool showValues, Font font);
void drawAbilityBar(GameState *gameState);
void drawUndoFx(GameState *gameState);
void drawClearFx(GameState *gameState); // cleared rows flash white and shrink
void drawLockFx(GameState *gameState);  // last locked mino squash pulse
void drawZenFlash(GameState *gameState);
void drawTheoryFx(GameState *gameState);
void drawGameTimer(GameState *gameState);
void drawStaminaBar(GameState *gameState);
void drawGarbageTimerBar(GameState *gameState);
void drawGarbageWarning(GameState *gameState);

#endif
