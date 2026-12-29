#ifndef TETORISULOGIC_H
#define TETORISULOGIC_H
#include "model/gameState.h"
#include "raylib.h"
#include <stddef.h>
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
void dasLeftToEdge(GameState *gameState);
void dasRightToEdge(GameState *gameState);
typedef enum DasAction { DAS_NONE = 0, DAS_STEP, DAS_EDGE } DasAction;
DasAction updateDas(GameState *gameState, float dt);
void resetDas(GameState *gameState);
void hardDrop(GameState *gameState);
void softDrop(GameState *gameState);
void softDropOne(GameState *gameState);
void dropMino(GameState *gameState);
void softDropGhost(GameState *gameState);
void dropMinoGhost(GameState *gameState);
void commitMinoToBoard(GameState *gameState);
int clearLines(GameState *gameState);
// The SfxId a clear plays: tetorisu (any 4 lines), full T-spin
// single/double/triple, another spin clear (T mini, S/Z/L/J/I spin) or a
// plain single / double / triple.
int clearSfx(int lineCount, int spinType, int spinTier);
#define CALLOUT_PLAIN 0
#define CALLOUT_TSPIN 1
#define CALLOUT_TETORISU 2
#define CALLOUT_PC 3
typedef struct ClearCallout {
    char prefix[16];
    char main[16];
    int tier;
    int kind;
} ClearCallout;
ClearCallout clearCallout(int lineCount, int spinType, int spinTier, bool perfectClear);
void clearCalloutName(ClearCallout c, char *out, size_t outSize);
int clearRank(ClearCallout c, int lineCount, int attack);
#define SPIN_NONE 0
#define SPIN_MINI 1
#define SPIN_FULL 2
int attackLines(int lineCount, int spinKind, bool perfectClear, int combo, double dmgMult);
void resetGame(GameState *gameState);
// resetGame with a given bag seed (online rounds: both sides share the seed).
void resetGameSeeded(GameState *gameState, unsigned seed);
bool matchLive(const GameState *gameState);
void tickGarbageTimer(GameState *gameState, float dt);
float garbageBarFraction(GameState *gameState);
void setActionText(GameState *gameState, const char *text);
void clearLine(Board *board, int width, int row, Color boardColor);
bool isLineFull(Board *board, int width, int row);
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
    int cells[4][2];
} MinoSnapshot;
MinoSnapshot snapshotMino(GameState *gameState);
bool minoUnchanged(GameState *gameState, MinoSnapshot snap);
void logInput(GameState *gameState, FinesseInput input, bool effective, int delta);
void applyAndLogInput(GameState *gameState, void (*action)(GameState *),
                      FinesseInput input, bool logIneffective);
void beginMinoTracking(GameState *gameState);
void evaluateFinesse(GameState *gameState);
#endif
