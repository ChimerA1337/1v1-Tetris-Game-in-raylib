#ifndef PCSOLVER_H
#define PCSOLVER_H
#include <stdbool.h>
#include <stdint.h>

/* Perfect-clear solver for the bots (W-170).
 *
 * Finds a sequence of piece placements, using the next pieces and the hold
 * slot, that leaves the field completely empty. "false" means no perfect clear
 * was found: in the default mode that is almost always "none exists" (see the
 * region-rule caveat under Exactness), and pcLastTruncated() reports a search
 * that gave up on its node budget instead.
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
 * Search: DFS over placements and hold swaps (both hold directions: swap with
 * the held piece, or stash into an empty hold and draw the next queue piece),
 * with a memo of failed states, iterated over the exact piece count k. Pruning:
 *   - cell parity / piece count: 4k + cells must be a multiple of 10 (sound)
 *   - stack height vs the rows still to be cleared (sound)
 *   - column-colour balance vs the pieces left (sound)
 *   - closed empty regions whose size is not a multiple of 4 (the standard PC
 *     rule; a heuristic, see below)
 *
 * Not thread-safe (static tables and caches, about 3 MB). The first call builds
 * the shape tables from the game's own spawn/rotate functions (~1 ms).
 *
 * Exactness: everything except the region rule is sound. The region rule can
 * discard a solution that first clears a row above a buried hole to open it
 * (measured: about 1 in 8 random 4-piece queues on the PCO board if it were
 * applied all the way down). So it is only applied while 5 or more pieces
 * remain, which keeps every search of up to 4 pieces (the PCO bag-2 solve,
 * pcPossible on short queues) exact, and it is what makes a 10-piece solve from
 * an empty board fast (about 8x). pcSetPruning(PC_PRUNE_EXACT) turns it off.
 */

#ifndef PC_NODE_BUDGET
#define PC_NODE_BUDGET 1000000L /* default search nodes before giving up (~1 s worst case, see pcSetNodeBudget) */
#endif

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
 * rows with height > 0, NULL queue with queueLen > 0) return false.
 * current = -1 means "nothing in hand": true (count 0) only for an empty field. */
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
#define PC_PRUNE_HEIGHT 1u    /* stack height vs rows left to clear (sound) */
#define PC_PRUNE_COLUMNS 2u   /* column-colour balance vs the remaining pieces (sound) */
#define PC_PRUNE_REGIONS 4u   /* closed empty regions must be a multiple of 4, while >= 5 pieces remain (standard, heuristic) */
#define PC_PRUNE_EXACT (PC_PRUNE_HEIGHT | PC_PRUNE_COLUMNS) /* all sound pruning only: exhaustive but slow */
#define PC_PRUNE_DEFAULT (PC_PRUNE_EXACT | PC_PRUNE_REGIONS)
/* Sets the pruning mask (0 = none, the exhaustive search); returns the old mask. */
unsigned pcSetPruning(unsigned mask);
/* Caps the nodes one pcSolve may visit (a node is ~1 us at -O2); <= 0 restores
 * PC_NODE_BUDGET. Returns the old cap. A bot that must not stall a frame sets it low. */
long pcSetNodeBudget(long nodes);
/* After pcSolve: true when the search stopped on the node budget, so a false
 * result only means "not found". */
bool pcLastTruncated(void);
/* Nodes visited by the last pcSolve (all piece counts). */
long pcLastNodes(void);

#endif
