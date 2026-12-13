#ifndef TETRISLOGIC_H
#define TETRISLOGIC_H

#include "model/gameState.h"
#include "raylib.h"

void spawnMinoNoDelete(GameState *gameState);
void spawnMino(GameState *gameState);
void spawnGhostMinoNoDelete(GameState *gameState);
void spawnGhostMino(GameState *gameState);

bool isLocationLegal(GameState *gameState);
bool isLocationLegalGhost(GameState *gameState);
bool isLeftLegal(GameState *gameState);
bool isRightLegal(GameState *gameState);
bool isDownLegal(GameState *gameState);
bool isDownLegalGhost(GameState *gameState);

void moveMinoY(Mino *mino, int y);
void moveMinoX(Mino *mino, int x);

void moveLeft(GameState *gameState);
void moveRight(GameState *gameState);
// DAS to the edge (iterative slide used when Arr == 0)
void dasLeftToEdge(GameState *gameState);
void dasRightToEdge(GameState *gameState);

// DAS timing: DAS_NONE / DAS_STEP (one cell, Arr > 0) / DAS_EDGE (Arr == 0)
typedef enum DasAction { DAS_NONE = 0, DAS_STEP, DAS_EDGE } DasAction;
DasAction updateDas(GameState *gameState, float dt);
void resetDas(GameState *gameState);

void hardDrop(GameState *gameState);
void softDrop(GameState *gameState);
void softDropOne(GameState *gameState); // one-cell soft drop (shift+soft drop)
void dropMino(GameState *gameState);
void softDropGhost(GameState *gameState);
void dropMinoGhost(GameState *gameState);
void commitMinoToBoard(GameState *gameState);

int clearLines(GameState *gameState);
void resetGame(GameState *gameState);
// Advances the garbage timer by dt seconds. With garbage queued it counts
// down at 1x (lands after GARBAGE_INTERVAL); with nothing queued the bar
// drains slowly (full -> zero in GARBAGE_DRAIN_INTERVAL). Never goes below 0.
void tickGarbageTimer(GameState *gameState, float dt);
float garbageBarFraction(GameState *gameState);
void setActionText(GameState *gameState, const char *text);
void clearLine(Board *board, int width, int row, Color boardColor);
bool isLineFull(Board *board, int width, int row);

// Finesse (four.lol): inputs are logged per mino and judged only when the
// mino is placed — a no-op input is an error, and so is every effective
// input beyond the optimal count for the final position/rotation.
typedef enum FinesseInput {
    FINESSE_LEFT = 0,
    FINESSE_RIGHT,
    FINESSE_ROTATE_LEFT,
    FINESSE_ROTATE_RIGHT,
    FINESSE_ROTATE_180,
    FINESSE_DAS_LEFT,
    FINESSE_DAS_RIGHT,
} FinesseInput;

typedef struct MinoSnapshot {
    bool valid;
    int rotation;
    int cells[4][2]; // anchor, block1..3 (x,y)
} MinoSnapshot;
MinoSnapshot snapshotMino(GameState *gameState);
bool minoUnchanged(GameState *gameState, MinoSnapshot snap);
void logInput(GameState *gameState, FinesseInput input, bool effective, int delta);
// Runs one input action (as handleInput does) and logs it with the actual
// displacement/rotation delta it produced, for the placement-time check.
void applyAndLogInput(GameState *gameState, void (*action)(GameState *),
                      FinesseInput input, bool logIneffective);
void beginMinoTracking(GameState *gameState); // call whenever a new mino spawns
void evaluateFinesse(GameState *gameState);   // call when a mino is placed

#endif