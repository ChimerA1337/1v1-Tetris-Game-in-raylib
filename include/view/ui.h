#ifndef UI_H
#define UI_H
#include "raylib.h"
// Shared chrome primitives: one rounded panel used for every box on screen.
float uiRoundness(Rectangle r, float radius);
Rectangle uiInset(Rectangle r, float dx, float dy);
void uiPanel(Rectangle r, float radius, Color fill, Color line, float lineThick);
// Identity colour: Jiawei jade, Lisa plum, `neutral` for no character.
Color uiCharacterColor(int characterId, Color neutral);
#endif
