#ifndef LAYOUT_H
#define LAYOUT_H
#include "raylib.h"
#include "model/gameState.h"
typedef struct LayoutElement {
    Rectangle rect;
    const char *name;
} LayoutElement;
int collectLayoutElements(GameState *gameState, LayoutElement *out, int maxElements);
int checkLayoutOverlaps(GameState *gameState);
#endif
