#ifndef MODEL_COMBAT_H
#define MODEL_COMBAT_H
#include "model/gameState.h"
#include <stdbool.h>
int stackTopRow(GameState *gameState);
bool lastStandTrigger(GameState *gameState);
void lastStandEnd(GameState *gameState);
float lastStandRegenMult(GameState *gameState);
void tickCombat(GameState *gameState, float dt);
#endif
