#ifndef INPUT_H
#define INPUT_H
#include "model/board.h"
#include "model/randomizer.h"
#include "model/gameState.h"
void pollInputEvents(GameState *gameState);
void processInputsFixed(GameState *gameState, float dt);
#endif
