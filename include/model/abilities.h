#ifndef ABILITIES_H
#define ABILITIES_H
#include "model/gameState.h"
#include <stdbool.h>
void tickCharacterAbilities(GameState *gameState, float dt);
bool tryUndo(GameState *gameState);
bool tryZen(GameState *gameState);
bool tryAbility(GameState *gameState, int slot);
void detonateZone(GameState *gameState);
// W-300 Zen helpers: the 8-line tier, the time left (1..0) and the line check
// run at Zen's start and end so no full row is left waiting.
bool zenIntensified(const GameState *gameState);
float zenTimeFraction(const GameState *gameState);
void zenSettleFullRows(GameState *gameState);
void applyForgetTheTheory(GameState *gameState);
// W-317: true while Forget the Theory's stall holds placement (hard and soft
// drops, the bots' moves).
bool placementStalled(const GameState *gameState);
#endif
