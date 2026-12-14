#ifndef INPUT_H
#define INPUT_H

#include "model/board.h"
#include "model/randomizer.h"
#include "model/gameState.h"

// Poll raylib input once per render frame into the event queue (call exactly
// once per frame). Held-key state is latched here for the fixed-step consumer.
void pollInputEvents(GameState *gameState);
// Consume queued presses + run held-key DAS/soft-drop for one fixed step (FIXED_DT).
void processInputsFixed(GameState *gameState, float dt);

#endif