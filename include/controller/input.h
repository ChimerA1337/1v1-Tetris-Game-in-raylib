#ifndef INPUT_H
#define INPUT_H
#include "model/board.h"
#include "model/randomizer.h"
#include "model/gameState.h"
#include "net/network.h"
void pollInputEvents(GameState *gameState);
void queuePress(GameState *gameState, InputAction action);
void applyInputAction(GameState *gameState, InputAction action);
void processInputsFixed(GameState *gameState, float dt);
#endif
