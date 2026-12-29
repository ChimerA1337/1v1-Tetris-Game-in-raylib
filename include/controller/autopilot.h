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
// W-321 chat keyboard capture: while on, uiKeyDown / uiKeyPressed /
// uiKeyPressedAny report nothing; the *Raw versions always read the keys.
void uiSetKeyCapture(bool on);
bool uiKeyCaptured(void);
bool uiKeyDownRaw(int key);
bool uiKeyPressedRaw(int key);
#endif
