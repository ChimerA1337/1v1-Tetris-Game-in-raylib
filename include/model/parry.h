#ifndef MODEL_PARRY_H
#define MODEL_PARRY_H
#include "model/gameState.h"
#include <stdbool.h>
bool tryParry(GameState *gameState);
int stackTopRow(GameState *gameState);
bool lastStandTrigger(GameState *gameState);
void lastStandEnd(GameState *gameState);
float lastStandRegenMult(GameState *gameState);
void tickCombat(GameState *gameState, float dt);
#endif
