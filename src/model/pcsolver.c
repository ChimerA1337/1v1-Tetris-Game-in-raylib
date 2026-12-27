// Stub of the W-170 perfect-clear solver (branch lead/pcsolver). It finds
// nothing; the merge of lead/pcsolver replaces this file with the solver.
#include "model/pcsolver.h"
#include <stddef.h>
bool pcSolve(const uint16_t *rows, int height, int current, const int *queue, int queueLen,
             int hold, bool canHold, int maxPieces, PcSolution *out) {
    (void)rows; (void)height; (void)current; (void)queue; (void)queueLen;
    (void)hold; (void)canHold; (void)maxPieces;
    if (out != NULL) { out->count = 0; out->linesCleared = 0; }
    return false;
}
bool pcPossible(const uint16_t *rows, int height, int current, const int *queue, int queueLen,
                int hold, bool canHold, int maxPieces) {
    return pcSolve(rows, height, current, queue, queueLen, hold, canHold, maxPieces, NULL);
}
