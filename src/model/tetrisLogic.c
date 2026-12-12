#include "model/gameState.h"
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include "model/tetrisLogic.h"
#include "view/block.h"
#include "model/minos.h"
#include "shared/settings.h"
#include "view/preview.h"
#include "shared/definitions.h"
#include "model/lineSends.h"

void spawnMinoNoDelete(GameState *gameState) {
    switch(getNextMino(gameState->bags->bag1)) {
        case I_MINO:
            gameState->mino = spawnI(gameState->boards->leftBoard);
            break;
        case O_MINO:
            gameState->mino = spawnO(gameState->boards->leftBoard);
            break;
        case T_MINO:
            gameState->mino = spawnT(gameState->boards->leftBoard);
            break;
        case L_MINO:
            gameState->mino = spawnL(gameState->boards->leftBoard);
            break;
        case J_MINO:
            gameState->mino = spawnJ(gameState->boards->leftBoard);
            break;
        case S_MINO:
            gameState->mino = spawnS(gameState->boards->leftBoard);
            break;
        case Z_MINO:
            gameState->mino = spawnZ(gameState->boards->leftBoard);
            break;
        default:
            printf("\nbag gave a mino out of scope. ");
    }
}

void setActionText(GameState *gameState, const char *text) {
    snprintf(gameState->actionText, sizeof(gameState->actionText), "%s", text);
    gameState->actionTextAge = 0;
}

void spawnMino(GameState *gameState) {
    hardDrop(gameState);
    freeMino(gameState->mino);
    gameState->pendingSpinType = -1;
    switch(getNextMino(gameState->bags->bag1)) {
        case I_MINO:
            gameState->mino = spawnI(gameState->boards->leftBoard);
            break;
        case O_MINO:
            gameState->mino = spawnO(gameState->boards->leftBoard);
            break;
        case T_MINO:
            gameState->mino = spawnT(gameState->boards->leftBoard);
            break;
        case L_MINO:
            gameState->mino = spawnL(gameState->boards->leftBoard);
            break;
        case J_MINO:
            gameState->mino = spawnJ(gameState->boards->leftBoard);
            break;
        case S_MINO:
            gameState->mino = spawnS(gameState->boards->leftBoard);
            break;
        case Z_MINO:
            gameState->mino = spawnZ(gameState->boards->leftBoard);
            break;
        case REFRESH_BAG:
            refreshBags(gameState->bags);
            spawnMinoNoDelete(gameState);
            break;
        default:
            printf("\nbag gave a mino out of scope. ");
    }
    updatePreviewCol(gameState->previewCol, gameState->bags);
    spawnGhostMino(gameState);
}

void spawnGhostMinoNoDelete(GameState *gameState) {
    Mino *ghostMino = copyMino(gameState->mino);

    ghostMino->color = ColorAlpha(ghostMino->color, gameState->settings->GhostMinoAlpha);

    gameState->ghostMino = ghostMino;
    softDropGhost(gameState);
}

void spawnGhostMino(GameState *gameState) {
    Mino *ghostMino = copyMino(gameState->mino);
    clearMino(gameState->ghostMino, gameState->settings->BoardColor);
    freeMino(gameState->ghostMino);

    ghostMino->color = ColorAlpha(ghostMino->color,gameState->settings->GhostMinoAlpha);

    gameState->ghostMino = ghostMino;
    softDropGhost(gameState);
}

void hardDrop(GameState *gameState) {
    softDrop(gameState);
    commitMinoToBoard(gameState);
    clearLines(gameState);
}

void softDrop(GameState *gameState) {
    dropMino(gameState);
    correctMinoPos(gameState);
}

void dropMino(GameState *gameState) {
    if(!isDownLegal(gameState)) {
        moveMinoY(gameState->mino, -1);
        return;
    }
    moveMinoY(gameState->mino, 1);
    dropMino(gameState);
}

void softDropGhost(GameState *gameState) {
    dropMinoGhost(gameState);
    correctMinoPosGhost(gameState);
}

void dropMinoGhost(GameState *gameState) {
    if(!isDownLegalGhost(gameState)) {
        moveMinoY(gameState->ghostMino, -1);
        return;
    }
    moveMinoY(gameState->ghostMino, 1);
    dropMinoGhost(gameState);
}

static void evaluateSpin(GameState *gameState) {
    gameState->pendingSpinType = -1;
    gameState->spinTier = 0;
    if (!gameState->lastActionWasRotation) return;
    Mino *mino = gameState->mino;
    if (mino == NULL || mino->minoType == MinoO) return;

    Board *board = gameState->boards->leftBoard;
    int ax = mino->anchor->x, ay = mino->anchor->y;
    int dx[4] = {-1, 1, -1, 1};
    int dy[4] = {-1, -1, 1, 1};
    bool cornerOccupied[4];
    int count = 0;
    for (int i = 0; i < 4; i++) {
        int cx = ax + dx[i], cy = ay + dy[i];
        cornerOccupied[i] = (cx < 0 || cx >= board->xBlocks || cy < 0 || cy >= board->yBlocks) ||
                            getBlock(board, cx, cy)->occupied;
        if (cornerOccupied[i]) count++;
    }
    if (count < 3) return;

    int frontA, frontB, backA, backB;
    switch (mino->rotation) {
        case ROT_0: frontA = 0; frontB = 1; backA = 2; backB = 3; break;
        case ROT_R: frontA = 1; frontB = 3; backA = 0; backB = 2; break;
        case ROT_2: frontA = 2; frontB = 3; backA = 0; backB = 1; break;
        default:    frontA = 0; frontB = 2; backA = 1; backB = 3; break;
    }
    int front = cornerOccupied[frontA] + cornerOccupied[frontB];
    int back = cornerOccupied[backA] + cornerOccupied[backB];
    int tier;
    if (gameState->lastKickTest == 4) tier = 2;
    else if (front == 2 && back >= 1) tier = 2;
    else if (front == 1 && back == 2) tier = 1;
    else tier = 2;

    gameState->pendingSpinType = mino->minoType;
    gameState->spinTier = tier;
    char letter = "iotljsz"[mino->minoType];
    char text[24];
    if (tier == 1) snprintf(text, sizeof(text), "%c-spin mini", letter);
    else snprintf(text, sizeof(text), "%c-spin", letter);
    setActionText(gameState, text);
}

void commitMinoToBoard(GameState *gameState) {
    Board *board = gameState->boards->leftBoard;
    Mino *mino = gameState->mino;

    getBlock(board, mino->anchor->x, mino->anchor->y)->color = mino->color;
    getBlock(board, mino->block1->x, mino->block1->y)->color = mino->color;
    getBlock(board, mino->block2->x, mino->block2->y)->color = mino->color;
    getBlock(board, mino->block3->x, mino->block3->y)->color = mino->color;

    getBlock(board, mino->anchor->x, mino->anchor->y)->occupied = true;
    getBlock(board, mino->block1->x, mino->block1->y)->occupied = true;
    getBlock(board, mino->block2->x, mino->block2->y)->occupied = true;
    getBlock(board, mino->block3->x, mino->block3->y)->occupied = true;

    gameState->piecesPlaced++;
    if (mino->anchor->y < BUFFER_ROWS || mino->block1->y < BUFFER_ROWS ||
        mino->block2->y < BUFFER_ROWS || mino->block3->y < BUFFER_ROWS) {
        gameState->dead = true;
    }
    evaluateSpin(gameState);
    gameState->lastActionWasRotation = false;
}

void resetGame(GameState *gameState) {
    Board *board = gameState->boards->leftBoard;
    Settings *settings = gameState->settings;
    for (int x = 0; x < board->xBlocks; x++) {
        for (int y = 0; y < board->yBlocks; y++) {
            Block *block = getBlock(board, x, y);
            block->occupied = false;
            block->color = (y < BUFFER_ROWS) ? settings->TopRowsColor : settings->BoardColor;
        }
    }
    srand((unsigned int)time(NULL));
    if (gameState->bags != NULL) freeBags(gameState->bags);
    gameState->bags = createBags();
    if (gameState->mino != NULL) freeMino(gameState->mino);
    if (gameState->ghostMino != NULL) freeMino(gameState->ghostMino);
    gameState->linesToRecieve = 0;
    gameState->combo = 0;
    gameState->dead = false;
    gameState->elapsedTime = 0;
    gameState->piecesPlaced = 0;
    gameState->linesCleared = 0;
    gameState->linesSent = 0;
    spawnMinoNoDelete(gameState);
    spawnGhostMinoNoDelete(gameState);
    updatePreviewCol(gameState->previewCol, gameState->bags);
}

void moveMinoY(Mino *mino, int y) {
    mino->anchor->y+=y;
    mino->block1->y+=y;
    mino->block2->y+=y;
    mino->block3->y+=y;
}

void moveMinoX(Mino *mino, int x) {
    mino->anchor->x+=x;
    mino->block1->x+=x;
    mino->block2->x+=x;
    mino->block3->x+=x;
}

void moveLeft(GameState *gameState) {
    gameState->lastActionWasRotation = false;
    moveMinoX(gameState->mino, -1);
    if(!isLeftLegal(gameState))
        moveMinoX(gameState->mino, 1);
    correctMinoPos(gameState);

    copyMinoPosition(gameState->mino, gameState->ghostMino);
    softDropGhost(gameState);
}

void moveLeftDAS(GameState *gameState) {
    gameState->lastActionWasRotation = false;
    if(!isLeftLegal(gameState)) {
        moveMinoX(gameState->mino, 1);
        correctMinoPos(gameState);
        copyMinoPosition(gameState->mino, gameState->ghostMino);
        softDropGhost(gameState);
        return;
    }
    moveMinoX(gameState->mino, -1);
    moveLeftDAS(gameState);
}

void moveRight(GameState *gameState) {
    gameState->lastActionWasRotation = false;
    moveMinoX(gameState->mino, 1);
    if(!isRightLegal(gameState)) 
        moveMinoX(gameState->mino, -1);
    correctMinoPos(gameState);

    copyMinoPosition(gameState->mino, gameState->ghostMino);
    softDropGhost(gameState);
}

void moveRightDAS(GameState *gameState) {
    gameState->lastActionWasRotation = false;
    if(!isRightLegal(gameState)) {
        moveMinoX(gameState->mino, -1);
        correctMinoPos(gameState);
        copyMinoPosition(gameState->mino, gameState->ghostMino);
        softDropGhost(gameState);
        return;
    }
    moveMinoX(gameState->mino, 1);
    moveRightDAS(gameState);
}

static bool blockInBounds(Board *board, int x, int y) {
    return x >= 0 && x < board->xBlocks && y >= 0 && y < board->yBlocks;
}

bool isLocationLegal(GameState *gameState) {
    Board *board = gameState->boards->leftBoard;
    Mino *mino = gameState->mino;

    if(!blockInBounds(board, mino->anchor->x, mino->anchor->y) ||
       !blockInBounds(board, mino->block1->x, mino->block1->y) ||
       !blockInBounds(board, mino->block2->x, mino->block2->y) ||
       !blockInBounds(board, mino->block3->x, mino->block3->y)) return false;
    if(
        getBlock(board, mino->anchor->x, mino->anchor->y)->occupied ||
        getBlock(board, mino->block1->x, mino->block1->y)->occupied ||
        getBlock(board, mino->block2->x, mino->block2->y)->occupied ||
        getBlock(board, mino->block3->x, mino->block3->y)->occupied
    ) return false;
    return true;
}

bool isLocationLegalGhost(GameState *gameState) {
    Board *board = gameState->boards->leftBoard;
    Mino *mino = gameState->ghostMino;

    if(!blockInBounds(board, mino->anchor->x, mino->anchor->y) ||
       !blockInBounds(board, mino->block1->x, mino->block1->y) ||
       !blockInBounds(board, mino->block2->x, mino->block2->y) ||
       !blockInBounds(board, mino->block3->x, mino->block3->y)) return false;
    if(
        getBlock(board, mino->anchor->x, mino->anchor->y)->occupied ||
        getBlock(board, mino->block1->x, mino->block1->y)->occupied ||
        getBlock(board, mino->block2->x, mino->block2->y)->occupied ||
        getBlock(board, mino->block3->x, mino->block3->y)->occupied
    ) return false;
    return true;
}

bool isDownLegal(GameState *gameState) {
    Mino *mino = gameState->mino;
    int gridHeight = gameState->settings->GridHeight;

    if(!isLocationLegal(gameState)) return false;
    if(
        mino->anchor->y >= gridHeight ||
        mino->block1->y >= gridHeight ||
        mino->block2->y >= gridHeight ||
        mino->block3->y >= gridHeight
    ) return false;
    return true;
}

bool isDownLegalGhost(GameState *gameState) {
    Mino *mino = gameState->ghostMino;
    int gridHeight = gameState->settings->GridHeight;

    if(!isLocationLegalGhost(gameState)) return false;
    if(
        mino->anchor->y >= gridHeight ||
        mino->block1->y >= gridHeight ||
        mino->block2->y >= gridHeight ||
        mino->block3->y >= gridHeight
    ) return false;
    return true;
}

bool isLeftLegal(GameState *gameState) {
    Mino *mino = gameState->mino;

    if(!isLocationLegal(gameState)) return false;
    if(
        mino->anchor->x < 0 ||
        mino->block1->x < 0 ||
        mino->block2->x < 0 ||
        mino->block3->x < 0
    ) return false;
    return true;
}

bool isRightLegal(GameState *gameState) {
    Mino *mino = gameState->mino;
    int gridWidth = gameState->settings->GridWidth;

    if(!isLocationLegal(gameState)) return false;
    if(
        mino->anchor->x >= gridWidth ||
        mino->block1->x >= gridWidth ||
        mino->block2->x >= gridWidth ||
        mino->block3->x >= gridWidth
    ) return false;
    return true;
}

int clearLines(GameState *gameState) {
    int lineCount = 0;
    Board *board = gameState->boards->leftBoard;
    int width = gameState->settings->GridWidth;
    Color boardColor = gameState->settings->BoardColor;
    for(int i = BUFFER_ROWS; i < gameState->settings->GridHeight; i++) {
        if(isLineFull(board, width, i)) {
            clearLine(board, width, i, boardColor);
            lineCount++;
        }
    }
    if(lineCount > 0) {
        printf("\ncleared %d lines.", lineCount);
        gameState->combo++;
        gameState->linesCleared += lineCount;
        // T-spin clears send twice as many garbage lines.
        gameState->linesSent += (gameState->pendingSpinType >= 0) ? 2 * lineCount : lineCount;
        applyBufferTint(board, gameState->settings);
        bool anyOccupied = false;
        for (int x = 0; x < board->xBlocks && !anyOccupied; x++)
            for (int y = BUFFER_ROWS; y < board->yBlocks; y++)
                if (getBlock(board, x, y)->occupied) { anyOccupied = true; break; }
        const char *clearName = lineCount == 1 ? "single" : lineCount == 2 ? "double" :
                                lineCount == 3 ? "triple" : "tetorisu";
        char text[48];
        if (gameState->pendingSpinType >= 0) {
            char letter = "iotljsz"[gameState->pendingSpinType];
            if (anyOccupied) {
                if (gameState->spinTier == 1) snprintf(text, sizeof(text), "%c-spin mini %s", letter, clearName);
                else snprintf(text, sizeof(text), "%c-spin %s", letter, clearName);
            } else {
                if (gameState->spinTier == 1) snprintf(text, sizeof(text), "%c-spin mini perfect clear", letter);
                else snprintf(text, sizeof(text), "%c-spin perfect clear", letter);
            }
        } else {
            snprintf(text, sizeof(text), "%s", anyOccupied ? clearName : "perfect clear");
        }
        setActionText(gameState, text);
        gameState->pendingSpinType = -1;
    }
    return lineCount;
}

void clearLine(Board *board, int width, int row, Color boardColor) {
    for(int i = 0; i < width; i++) {
        getBlock(board, i, row)->occupied = false;
        getBlock(board, i, row)->color = boardColor;
    }
    for(int i = row; i > 0; i--) {
        for(int j = 0; j < width; j++) {
            replaceBlockDown(board, j, i);
        }
    }
    for(int i = 0; i < width; i++) {
        getBlock(board, i, 0)->occupied = false;
        getBlock(board, i, 0)->color = boardColor;
    }
}

bool isLineFull(Board *board, int width, int row) {
    bool occupied = false;
    for(int i = 0; i < width; i++) {
        if(getBlock(board, i, row)->occupied) occupied = true;
        else return false;
    }
    return occupied;
}