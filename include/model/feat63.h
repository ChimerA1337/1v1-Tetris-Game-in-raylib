#ifndef MODEL_FEAT63_H
#define MODEL_FEAT63_H
#include <stdbool.h>
// W-250: feature-based evaluation for the "6-3 Learned" bot (tetris-only 6-3
// stacking). A board after a placement, plus a little context (the queue, the
// hold, the lines the placement cleared), becomes a vector of numbers; the
// bot's score for that board is the dot product of that vector with a weight
// vector. The weights are learned by tools/tune63.c (CMA-ES), not hand-set.
//
// Board layout is the bot's usual one: occ[x][y], x = 0..9 left to right,
// y = 0..23 top to bottom, rows 0..3 are the buffer. Column index 6 (the 7th
// column) is the well; indices 0-5 are the left block, 7-9 the right block.
// Pure functions only (no globals besides the active-weight vector below).
#define F63_W 10
#define F63_H 24
#define F63_WELL 6

enum {
    F63_HOLES,          // empty cells in regions with no 4-connected path to the top row
    F63_OVERHANGS,      // other empty cells with a filled cell above them in the same column
    F63_BUMP_LEFT,      // sum |h[x]-h[x+1]| over columns 1-6 (indices 0-5)
    F63_BUMP_RIGHT,     // same over columns 8-10 (indices 7-9); the well edges are excluded
    F63_I_DEPS,         // non-well columns >= 3 below both neighbours (walls and the well count as tall)
    F63_JLI_DEPS,       // same, exactly 2 below
    F63_STAIRS,         // adjacent non-well column pairs with a height difference of exactly 1
    F63_FILLABLE,       // piece types (0-7) that fit somewhere on the surface with no hole, off the well
    F63_MAX_HEIGHT,     // tallest column (rows from the floor)
    F63_DANGER,         // max(0, max_height - 12)^2
    F63_ROW_TRANS,      // Dellacherie row transitions (walls filled), rows at or below the stack top
    F63_COL_TRANS,      // Dellacherie column transitions (sky empty, floor filled); every column adds >= 1
    F63_TETRIS_READY,   // rows full except the well column
    F63_WELL_BLOCKED,   // 1 if a filled well cell sits above the lowest empty well cell
    F63_I_VISIBLE,      // I pieces still in the hold + the rest of the visible queue
    F63_BOX_BONUS,      // 1 if this piece starts a listed 3-piece 3x4 box on the right block
    F63_CLEAR_TETRIS,   // 1 if this placement cleared 4 lines
    F63_CLEAR_NONTETRIS,// lines cleared by this placement when it cleared 1-3
    F63_COUNT
};

typedef struct Feat63Ctx {
    // The board before the piece landed (for the box bonus); NULL = no box bonus.
    const bool (*before)[F63_H];
    int placed[4][2];      // the piece's cells (x, y) on `before`, before any line clear
    int placedType;        // MinoI..MinoZ (0..6), -1 = unknown
    int linesCleared;
    const int *queue;      // the pieces that come after this one (may be NULL)
    int queueLen;
    int holdType;          // -1 = empty
} Feat63Ctx;

const char *feat63Name(int i);
// Fills out[F63_COUNT] for the board `occ` (after the placement and its clears).
void feat63Compute(const bool occ[F63_W][F63_H], const Feat63Ctx *ctx, double out[F63_COUNT]);
double feat63Dot(const double *w, const double *f);
// The part of feat63Dot that rewards the placement itself (clears, box bonus),
// as opposed to the board it leaves; the search adds these up along a path.
double feat63RewardDot(const double *w, const double *f);
bool feat63IsReward(int i);

// Hard rule: the only piece allowed to touch the well is a vertical I inside it.
bool feat63PlacementLegal(const int cells[4][2], int type);

// Box bonus helpers. True when the triple (in queue order) is on the user's list.
bool feat63BoxListed(int a, int b, int c);
// True when `a` then `b` then `c`, each hard-dropped straight down inside a
// 3-wide, 4-deep box on a flat floor, can fill it exactly.
bool feat63BoxStraightDrop(int a, int b, int c);

// Weights: "name value" per line, '#' starts a comment. Missing names keep the
// value already in w; unknown names are reported in *unknown (may be NULL).
// Returns the number of weights read.
int feat63ParseWeights(const char *text, double w[F63_COUNT], int *unknown);
int feat63LoadWeights(const char *path, double w[F63_COUNT]);   // -1 if the file is missing
bool feat63SaveWeights(const char *path, const double w[F63_COUNT], const char *header);
void feat63DefaultWeights(double w[F63_COUNT]);                 // the built-in hand-set fallback
#define F63_WEIGHTS_PATH "data/weights/sixthree.txt"
// The weights the bot plays with: data/weights/sixthree.txt on first use (the
// built-in defaults if it is missing), unless feat63SetActiveWeights set them.
const double *feat63ActiveWeights(void);
void feat63SetActiveWeights(const double w[F63_COUNT]);
#endif
