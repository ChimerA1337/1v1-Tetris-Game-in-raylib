#ifndef GAMESTATE_H
#define GAMESTATE_H

#include "model/board.h"
#include "model/randomizer.h"
#include <stdbool.h>

typedef struct Tetrimino Mino;
typedef struct Settings Settings;
typedef struct MenuState MenuState;
typedef struct NetworkState NetworkState;
typedef struct PreviewColumn PreviewCol;
typedef struct Hold Hold;

// Cold-Clear-style configurable evaluation weights for the heuristic bot.
typedef struct BotWeights {
    double landingHeight;
    double linesCleared;
    double rowTransitions;
    double colTransitions;
    double holes;
    double wellSums;
    double bumpiness;
    double tSpin;
    double tetris;
    double perfectClear;
    double combo;       // locked to 0 for now
    int lookahead;      // 1 or 2 pieces
    float pps;          // bot pieces per second
} BotWeights;

typedef struct GameState {
    struct GameState *botState;
    int botMode;
    BotWeights botWeights;
    int baseStartX;
    Boards *boards;
    Bags *bags;
    Mino *mino;
    Mino *ghostMino;
    bool paused;
    float DAStimer;
    PreviewCol *previewCol;
    PreviewCol *rightPreviewCol;
    Hold *hold;
    Hold *rightHold;
    MenuState *menuState;
    NetworkState *networkState;
    Settings *settings;
    int linesToRecieve;
    int combo;
    bool dead;
    float elapsedTime;
    int piecesPlaced;
    int linesCleared;
    int linesSent;
    char actionText[48];
    float actionTextAge;
    int pendingSpinType;
    bool lastActionWasRotation;
    int lastKickTest;
    int spinTier;
    bool hasRemoteMino;
    int remoteMinoType;
    int remoteMinoCells[4][2];
    int remoteGhostCells[4][2];
} GameState;

GameState *createGameState();
void freeGameState(GameState *gameState);

#endif