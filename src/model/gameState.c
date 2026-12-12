#include "model/gameState.h"
#include "model/randomizer.h"
#include <string.h>
#include "model/board.h"
#include <stdlib.h>
#include "model/minos.h"
#include "shared/settings.h"
#include "view/preview.h"
#include "view/hold.h"
#include "view/menu.h"

GameState *createGameState() {
    GameState *gameState = malloc(sizeof(GameState));
    gameState->botState = NULL;
    gameState->botMode = 0;
    gameState->settings = createSettingsStruct();
    Settings *settings = gameState->settings;
    loadSettings(settings, "data/settings.txt");
    gameState->baseStartX = settings->StartX;

    gameState->boards = createBoards(settings);
    gameState->bags = NULL;
    gameState->mino = NULL;
    gameState->ghostMino = NULL;
    gameState->paused = false;
    gameState->DAStimer = 0;
    gameState->previewCol = createPreviewCol(settings);
    gameState->rightPreviewCol = createRightPreviewCol(settings);
    gameState->hold = createHold(settings);
    gameState->rightHold = createHold(settings);
    gameState->menuState = createMenuState(gameState);
    gameState->networkState = createNetworkState();

    gameState->linesToRecieve = 0;
    gameState->combo = 0;
    gameState->dead = false;
    gameState->elapsedTime = 0;
    gameState->piecesPlaced = 0;
    gameState->linesCleared = 0;
    gameState->linesSent = 0;
    gameState->actionText[0] = '\0';
    gameState->actionTextAge = 0;
    gameState->pendingSpinType = -1;
    gameState->lastActionWasRotation = false;
    gameState->lastKickTest = -1;
    gameState->spinTier = 0;
    gameState->hasRemoteMino = false;
    gameState->remoteMinoType = 0;
    memset(gameState->remoteMinoCells, 0, sizeof(gameState->remoteMinoCells));
    memset(gameState->remoteGhostCells, 0, sizeof(gameState->remoteGhostCells));

    return gameState;
}

void freeGameState(GameState *gameState) {
    if (gameState->botState != NULL) freeGameState(gameState->botState);
    freeBoards(gameState->boards);
    freeBags(gameState->bags);
    freeMino(gameState->mino);
    freeMino(gameState->ghostMino);
    freePreviewCol(gameState->previewCol);
    freePreviewCol(gameState->rightPreviewCol);
    free(gameState->hold);
    free(gameState->rightHold);
    freeMenuState(gameState->menuState);
    freeNetworkState(gameState->networkState);
    freeSettings(gameState->settings);
    free(gameState);
}