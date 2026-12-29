#ifndef GARBAGECLEAR_H
#define GARBAGECLEAR_H
#include <stdbool.h>
#include "raylib.h"
typedef struct Board Board;
// W-331 garbage-clear penalty: a line clear that takes at least one garbage
// row sends GARBAGE_CLEAR_MULT of its attack (base x combo, or the PC value),
// times the character's multipliers, rounded down once. A Surge release is
// stored charge and is never reduced. Override at build time (tools/botduel
// measures the old rule with -DGARBAGE_CLEAR_MULT=1.0).
#ifndef GARBAGE_CLEAR_MULT
#define GARBAGE_CLEAR_MULT 0.5
#endif
// A garbage cell is one in the garbage slate (THEME_GARBAGE), exactly: the
// colour travels with the cell through every row shift, undo, Zen move and
// replay, and no piece shares it.
bool isGarbageCell(Color c);
// A row is a garbage row if any of its cells is garbage (rows move as wholes,
// so a garbage row with its hole filled by a piece is still one).
bool rowIsGarbage(const Board *board, int y);
// The garbage rows among the full rows of rows [from, to).
int fullGarbageRows(const Board *board, int from, int to);
// The multiplier a clear with `garbageRows` garbage rows applies to its attack.
double garbageClearMult(int garbageRows);
#endif
