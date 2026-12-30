#ifndef MODEL_UNDO_H
#define MODEL_UNDO_H
#include "raylib.h"
#include <stdbool.h>
// W-350: Jiawei's Undo. Every lock pushes what it is about to change onto a
// bounded history (UNDO_HISTORY_MAX steps); each undo pops one step and puts
// the board, the piece, hold, bag, combo, B2B, stats and pending garbage back
// exactly as they were before that lock. A round has UNDO_CHARGES undos.
//
// Some events cannot be rewound cleanly, so they empty the history (a
// "barrier"): a lock that sent lines to the opponent, a lock or settle that
// banked a zen line, the Zen release, garbage landing, a top-out, Forget the
// Theory's pieces and the board cheats (/clear, /piece, a godmode wipe).
#define UNDO_CHARGES 10
#define UNDO_HISTORY_MAX 10
#define UNDO_MAX_CELLS (40 * 40)
#define UNDO_BAG_MAX 16
#define UNDO_PACKETS_MAX 8
typedef struct GameState GameState;
typedef struct UndoCell {
    bool occupied;
    Color color;
} UndoCell;
typedef struct UndoStep {
    int w, h;
    UndoCell cells[UNDO_MAX_CELLS];
    int pieceType;              // the locked piece, handed back as the current one
    int placedCells[4][2];      // where it locked (the undo flash)
    bool holdHasMino;
    int holdType;
    int bag1[UNDO_BAG_MAX], bag2[UNDO_BAG_MAX];
    int bagSize, bagsUsed;
    bool lisaBag;
    int combo, maxCombo, b2b;
    float comboSent;
    int piecesPlaced, linesCleared, finesseErrors, attackTotal;
    int bestClearRank, bestClearKind;
    char bestClearText[32];
    int lastClearGarbageRows, garbageClears, garbageClearAttack;
    int lastTSpinAnchorX;
    // pending garbage before the lock, and what the lock cancelled of it
    int linesToRecieve;
    int packet[UNDO_PACKETS_MAX];
    bool packetSurge[UNDO_PACKETS_MAX];
    int packetCount;
    float garbageTimer;
    float elapsed;
    int cancelled;
    float chargeGained;         // ability charge the lock earned (taken back)
} UndoStep;
typedef struct UndoHistory {
    UndoStep steps[UNDO_HISTORY_MAX];   // a ring: the newest is at top - 1
    int top;
    int count;
    UndoStep pending;                   // filled before a lock, pushed after it
    bool pendingValid;
    int linesSentBefore, zenLinesBefore;
    float chargeBefore;
    int charges;                        // undos left this round
} UndoHistory;
// A new round or game: an empty history and every charge back.
void undoReset(GameState *gs);
// A barrier: nothing before this point can be undone any more.
void undoClear(GameState *gs);
// The lock hooks (hardDrop): the snapshot before, the push or barrier after.
void undoBeforeLock(GameState *gs);
void undoAfterLock(GameState *gs);
int undoDepth(const GameState *gs);
int undoCharges(const GameState *gs);
// Pops one step and restores it. False (and nothing changes, no charge used)
// when the history is empty or no charge is left.
bool undoStep(GameState *gs);
#endif
