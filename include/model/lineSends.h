#ifndef LINESENDS_H
#define LINESENDS_H
#include "model/gameState.h"
void recieveLines(GameState *gameState);
void recieveLine(GameState *gameState, int ignoredColumn);
// Rows of garbage pushed the stack up: the falling piece (soft-dropped or
// not) rides up with it by the same number of rows, stopping at the top.
void liftActiveMino(GameState *gameState, int rows);
#endif
