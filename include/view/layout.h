#ifndef LAYOUT_H
#define LAYOUT_H

#include "raylib.h"
#include "model/gameState.h"

typedef struct LayoutElement {
    Rectangle rect;
    const char *name;
} LayoutElement;

// Collects every UI element rect of the current game screen (boards, hold,
// preview boxes, stats panels, timer, back button).
int collectLayoutElements(GameState *gameState, LayoutElement *out, int maxElements);

// Logs every overlapping pair to stdout; returns the number of overlaps found.
int checkLayoutOverlaps(GameState *gameState);

// Draws an outline around every element (debug overlay).
void drawLayoutOutlines(GameState *gameState);

#endif
