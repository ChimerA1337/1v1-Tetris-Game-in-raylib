#ifndef MODEL_BOTPLAN_H
#define MODEL_BOTPLAN_H
#include "model/gameState.h"
#include <stdbool.h>
// W-182..W-188: scripted bot play on top of the beam search in bot.c:
// opener books driven piece by piece, perfect clears from pcSolve, and the
// per-playstyle state machines (LST Stacker's TKI, Perfectionist's PCO and PC
// hunt, Opener Kid's SDPC/MS2 -> DPC cycle).

// Called at the start of every heuristic bot tick. Returns true when the
// plan placed the current piece itself (the beam search is then skipped).
bool botPlanTick(GameState *gs);
// Called after every bot tick (planned or not): tracks the board for
// garbage, perfect clears and stage changes.
void botPlanAfterTick(GameState *gs);
void botPlanFree(GameState *gs);
// The plan's state for the F3 overlay ("" for a plain beam-search bot).
const char *botPlanStateName(GameState *gs);
// Scripted phases keep the bot's abilities from disturbing the board/queue.
bool botPlanAbilitiesAllowed(GameState *gs);
// How many preview pieces the opener and PC logic look at (W-189): the
// full 5-piece preview from Duelist up, the difficulty's own lookahead below.
int botPlanPreviewCount(const BotWeights *w);
// The visible queue (preview + the last piece of the current bag when it is
// known by elimination). Returns the count.
int botPlanVisibleQueue(GameState *gs, int *queue, int max);
typedef struct BotPlanStats {
    int openersStarted;   // opener programs entered
    int openersDone;      // opener programs completed as written (TKI, PCO, SDPC, SDPC-Spin, MS2)
    int dpcDone;          // DPC loops completed (TSD + PC)
    int plannedPieces;    // pieces placed by the plan (book or PC solver)
    int pcSolved;         // PCs reached through the plan
    int fallbacks;        // steps abandoned for the beam search
    int restarts;         // Opener Kid cycles restarted after SDPC/MS2 + DPC PCs
} BotPlanStats;
BotPlanStats botPlanStats(GameState *gs);

// --- building blocks, exposed for the tests -------------------------------
// Moves: 0 left, 1 right, 2 rotate cw, 3 rotate ccw, 4 rotate 180, 5 soft drop.
#define PLAN_MAX_PATH 64
// Shortest input path for `type` from (rot, x, y) to a resting position
// whose four cells (engine coordinates) are `cells`.
bool botPlanFindPath(GameState *gs, const bool occ[10][24], int type, int rot, int x, int y,
                     const int cells[4][2], int *moves, int *count);
// Drives the current piece to `cells` with the game's own move functions and
// locks it. False (and nothing locked) when no path exists.
bool botPlanPlaceCells(GameState *gs, const int cells[4][2]);
// The engine cells of `type` at rotation `rot` with its anchor at (x, y).
void botPlanCells(GameState *gs, int type, int rot, int x, int y, int cells[4][2]);
// True when the cached rotation geometry matches the game's rotate functions.
bool botPlanGeometryOk(GameState *gs);
// Replays an opener step (a list of book blocks) from an empty board with
// pieces in the book order, checking every placement is legal, resting and
// reachable; returns the lines cleared, or -1 on failure.
int botPlanReplayBlocks(GameState *gs, const int *blocks, int count, bool mirror);
#endif
