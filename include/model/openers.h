#ifndef MODEL_OPENERS_H
#define MODEL_OPENERS_H
#include <stdbool.h>
// W-182: the opener book. data/openers/*.txt use the format of
// design-refs/openers/FORMAT.md (x = 0..9 from the left, y = 0 at the BOTTOM,
// y_engine = height - 1 - y). A block is a list of placements in order and/or
// a target grid (rows top first, the last row is y = 0).
#define OPENER_MAX_PLACEMENTS 16
#define OPENER_MAX_GRID_ROWS 12
typedef struct OpenerPlacement {
    int type;   // MinoType
    int rot;    // 0, 1 = R, 2, 3 = L
    int x, y;   // anchor cell, file coordinates (y up)
    bool hold;  // the source retrieved this piece from hold
} OpenerPlacement;
typedef struct OpenerBlock {
    char name[80];
    char family[16];       // file stem: tki, pco, sdpc, dpc, ms2, sdpc_spin
    OpenerPlacement place[OPENER_MAX_PLACEMENTS];
    int nPlace;
    char grid[OPENER_MAX_GRID_ROWS][11];
    int gridRows;
    int clears;            // lines the block's placements clear (0 = not stated)
    char bag2order[8];     // PCO solutions: the first four pieces of bag 2
    char leftover;         // DPC builds: the leftover piece letter, 0 if none
    bool mirrorAllowed;
    bool unverified;       // the data file itself flags the block as failing its check
} OpenerBlock;
// Loads every data/openers/*.txt once (later calls are free). Returns the block count.
int openerBookLoad(void);
// Replaces the book with one parsed from `text` (tests); family is the stem.
int openerBookLoadText(const char *text, const char *family);
void openerBookClear(void);
int openerBookCount(void);
const OpenerBlock *openerBookBlock(int index);
// First block at index >= start whose name begins with prefix, or -1.
int openerBookFind(const char *prefix, int start);
// Piece letter (IOTLJSZ) <-> MinoType; -1 for anything else.
int openerPieceType(char letter);
char openerPieceLetter(int type);
// The four cells of a placement in file coordinates (y up), from FORMAT.md's
// spawn offsets rotated clockwise `rot` times.
void openerPlacementCells(const OpenerPlacement *p, int cells[4][2]);
// Mirror of a placement or a grid row (x -> 9 - x, L<->J, S<->Z).
char openerMirrorLetter(char letter);
#endif
