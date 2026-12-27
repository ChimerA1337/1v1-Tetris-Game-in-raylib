#ifndef PCSOLVER_H
#define PCSOLVER_H
#include <stdbool.h>
#include <stdint.h>

/* Perfect-clear solver for the bots (W-170).
 *
 * Finds a sequence of piece placements, using the next pieces and the hold
 * slot, that leaves the field completely empty. It is exact: the pruning it
 * uses is sound (it never discards a solution), so "false" means no perfect
 * clear exists for the given pieces - unless pcLastTruncated() says the search
 * hit its node budget.
 *
 * ---- Coordinates (the same as the game and the opener data) ----
 *
 * The field is the game's 10x24 board: column x = 0..9 (0 = left wall), row y =
 * 0..23 where y = 0 is the TOP buffer row and y = 23 is the floor row (the
 * game's y grows downward). Rows 0..3 are the hidden buffer (BUFFER_ROWS).
 *
 * Output moves use exactly what a placed mino has in the game:
 *   type  MinoType (MinoI..MinoZ)
 *   rot   Rotation at lock: ROT_0 / ROT_R / ROT_2 / ROT_L (0..3)
 *   x, y  the mino's ANCHOR block at lock: gameState->mino->anchor->x / ->y
 *         after the piece locks (x = column, y = row, 23 = floor)
 *
 * Relation to design-refs/openers/FORMAT.md: that file's placement x y is the
 * same anchor cell (the anchor is one of the piece's four cells: I = second
 * from the left in spawn state, O = bottom-left, T/L/J = the middle cell of
 * the row of three, S = right of the bottom pair, Z = left of the bottom pair)
 * and x is identical; its y grows UPWARD from the floor, so
 *
 *       y_engine = 23 - y_fumen        (and  y_fumen = 23 - y_engine)
 *
 * and rotations map 0->ROT_0, R->ROT_R (clockwise), 2->ROT_2, L->ROT_L. The
 * opener letters I O T L J S Z map to MinoI MinoO MinoT MinoL MinoJ MinoS MinoZ.
 *
 * ---- Board input ----
 *
 * `rows` is the bottom `height` rows of the field as 10-bit masks (bit x set =
 * column x occupied). rows[0] is the BOTTOM row (engine y = 23), rows[1] is
 * engine y = 22, and so on; everything above the window is empty. height is
 * clamped to 0..24; 2..6 is the intended range (4 for a 4-line PC). A row that
 * is already full is ignored (the game removes it at the next lock), rows must
 * otherwise describe a real stack: no check is made that blocks are supported.
 *
 * ---- Pieces ----
 *
 * `current` is the piece in hand. `queue[0..queueLen-1]` are the NEXT pieces
 * after it (the preview), in order; `current` is not repeated in the queue.
 * `hold` is the held piece (MinoI..MinoZ) or -1 for an empty hold. `canHold`
 * says whether the first piece may be swapped with hold; after every placement
 * holding is allowed again (one hold per piece, the game's rule). Swapping
 * with an empty hold stashes `current` and draws queue[next], like the game.
 * `maxPieces` (1..16) caps how many pieces are placed; the solver finds a
 * clear with the FEWEST pieces, trying counts k = 1, 2, ... in order (only
 * k with 4k + cells = 0 mod 10 can work, so that is at most three or four
 * counts). The held piece and the queue only need to supply those k pieces:
 * unused pieces are fine, so a longer queue never hurts.
 *
 * ---- Rules modelled ----
 *
 * Per piece, every position reachable from the game's spawn cell by moving
 * left/right, soft dropping, and rotating 90 CW / 90 CCW / 180 with the game's
 * own SRS and 180 kick tables (rotation.c KICKS_*, first legal kick wins) and
 * then locking is considered, so tucks, slides under overhangs and spins are
 * all legal. Full rows are cleared after each placement exactly like
 * clearLines() (rows above shift down), in the middle of the sequence too.
 * Soft-drop-only play (no gravity/lock-delay timing) is assumed.
 *
 * Search: DFS over placements and hold swaps, with a memo of failed states and
 * pruning on: piece count / cell parity (4k + cells must be 10 * rows), stack
 * height (the stack cannot be taller than the rows still to be cleared), hold
 * and queue availability in both hold directions (swap with held / stash into
 * empty hold), and sealed empty regions whose size is not a multiple of 4
 * (sound version: a region only counts as sealed if the line clears needed to
 * join it to another region cost more cells than the remaining pieces have).
 */

#define PC_NODE_BUDGET 3000000L /* search nodes before giving up (see pcLastTruncated) */

typedef struct PcMove {
    int type;     /* MinoType (MinoI..MinoZ) */
    int rot;      /* Rotation at lock: ROT_0..ROT_L (0..3) */
    int x;        /* anchor column at lock, 0..9 */
    int y;        /* anchor row at lock, 0..23 (23 = floor) */
    bool useHold; /* press hold before playing this piece (swaps hand and hold) */
} PcMove;

typedef struct PcSolution {
    PcMove moves[16];
    int count;        /* number of moves used */
    int linesCleared; /* total lines cleared by the sequence */
} PcSolution;

/* Returns true and fills `out` (may be NULL) when a perfect clear exists. The
 * moves are in play order; a move with useHold = true is preceded by a hold
 * press. On false `out` is zeroed. Invalid arguments (bad piece ids, NULL
 * rows with height > 0, NULL queue with queueLen > 0) return false. */
bool pcSolve(const uint16_t *rows, int height, int current, const int *queue, int queueLen,
             int hold, bool canHold, int maxPieces, PcSolution *out);
/* The same search, without building the move list. */
bool pcPossible(const uint16_t *rows, int height, int current, const int *queue, int queueLen,
                int hold, bool canHold, int maxPieces);

/* Every lock position of piece `type` on this board (same conventions, useHold
 * = false). Writes up to maxOut entries into `out` (may be NULL to just count)
 * and returns the total count. Positions that cover the same four cells in two
 * rotations (I, S, Z) are listed once. Exposed for tests and for bots that
 * want legal placements with the exact SRS reachability rules. */
int pcPlacements(const uint16_t *rows, int height, int type, PcMove *out, int maxOut);

/* Diagnostics and test hooks. */
#define PC_PRUNE_HEIGHT 1u            /* stack height vs rows left to clear (sound) */
#define PC_PRUNE_REGIONS 2u           /* sealed regions, budget-checked (sound) */
#define PC_PRUNE_REGIONS_HEURISTIC 4u /* every closed region must be a multiple of 4: faster, NOT sound */
#define PC_PRUNE_DEFAULT (PC_PRUNE_HEIGHT | PC_PRUNE_REGIONS)
/* Sets the pruning mask (0 = none, the exhaustive search); returns the old mask. */
unsigned pcSetPruning(unsigned mask);
/* After pcSolve: true when the search stopped on PC_NODE_BUDGET, so a false
 * result only means "not found". */
bool pcLastTruncated(void);
/* Nodes visited by the last pcSolve (all piece counts). */
long pcLastNodes(void);

#endif
