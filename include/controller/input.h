#ifndef INPUT_H
#define INPUT_H
#include "model/board.h"
#include "model/randomizer.h"
#include "model/gameState.h"
#include "net/network.h"
void pollInputEvents(GameState *gameState);
// W-460: is the slow-drop bind held? keyDown reads one key (uiKeyDown in play).
bool slowDropBindHeld(Settings *settings, bool (*keyDown)(int key));
void queuePress(GameState *gameState, InputAction action);
void applyInputAction(GameState *gameState, InputAction action);
void processInputsFixed(GameState *gameState, float dt);
// W-260 hold-to-restart / forfeit. holdActionEnabled: the timer may run now
// (solo: any time but paused; vs bot: a live, unpaused match; online: a live
// round this side has not lost yet). holdActionApply advances it with the key
// state `down` and real seconds `dt`, plays the ticks and, at 2 s, restarts
// (solo) or forfeits (vs bot / online). holdActionStep reads the bound key.
bool holdActionEnabled(GameState *gameState);
HoldOutcome holdActionCurrentOutcome(GameState *gameState);
HoldActionEvent holdActionApply(GameState *gameState, bool down, float dt);
void holdActionStep(GameState *gameState, float dt);
#endif
