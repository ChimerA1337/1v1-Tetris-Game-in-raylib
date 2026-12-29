#include "model/garbageClear.h"
#include "model/board.h"
#include "view/block.h"
#include "view/theme.h"
#include "model/tetorisuLogic.h"
bool isGarbageCell(Color c) {
    return c.r == THEME_GARBAGE.r && c.g == THEME_GARBAGE.g && c.b == THEME_GARBAGE.b;
}
bool rowIsGarbage(const Board *board, int y) {
    if (board == NULL || y < 0 || y >= board->yBlocks) return false;
    for (int x = 0; x < board->xBlocks; x++) {
        Block *b = getBlock((Board *)board, x, y);
        if (b->occupied && isGarbageCell(b->color)) return true;
    }
    return false;
}
int fullGarbageRows(const Board *board, int from, int to) {
    if (board == NULL) return 0;
    if (from < 0) from = 0;
    if (to > board->yBlocks) to = board->yBlocks;
    int n = 0;
    for (int y = from; y < to; y++)
        if (isLineFull((Board *)board, board->xBlocks, y) && rowIsGarbage(board, y)) n++;
    return n;
}
double garbageClearMult(int garbageRows) {
    return garbageRows > 0 ? GARBAGE_CLEAR_MULT : 1.0;
}
