#ifndef ABILITIES_H
#define ABILITIES_H
#include "model/gameState.h"
#include <stdbool.h>
void tickCharacterAbilities(GameState *gameState, float dt);
bool tryUndo(GameState *gameState);
bool tryZen(GameState *gameState);
bool tryAbility(GameState *gameState, int slot);
void detonateZone(GameState *gameState);
void applyForgetTheTheory(GameState *gameState);
#endif
