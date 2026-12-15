#ifndef CONTROLLER_AUTOPILOT_H
#define CONTROLLER_AUTOPILOT_H
#include <stdbool.h>
#include "model/gameState.h"
bool apActive(void);
void apInit(void);
void apShutdown(void);
void apPoll(GameState *gameState);
void uiNewFrame(void);
bool apHeld(int key);
int uiMouseX(void);
int uiMouseY(void);
bool uiMousePressed(void);
bool uiMouseDown(void);
int uiCharPressed(void);
bool uiKeyDown(int key);
bool uiKeyPressed(int key);
int uiKeyPressedAny(void);
#endif
