#include "model/gameState.h"
#include "view/hold.h"
#include "view/block.h"
#include "model/minos.h"
#include <stdlib.h>
#include <math.h>
#include "shared/settings.h"
#include "model/tetrisLogic.h"
#include "shared/audio.h"
#include "view/preview.h"
#include <stdio.h>
static int MINO_SHAPES[7][4][2] = {
    [MinoI] = {{-1,0},{0,0},{1,0},{2,0}},
    [MinoO] = {{0,0},{1,0},{0,1},{1,1}},
    [MinoT] = {{-1,0},{0,0},{1,0},{0,-1}},
    [MinoL] = {{-1,0},{0,0},{1,0},{1,-1}},
    [MinoJ] = {{-1,-1},{-1,0},{0,0},{1,0}},
    [MinoS] = {{-1,0},{0,0},{0,-1},{1,-1}},
    [MinoZ] = {{-1,-1},{0,-1},{0,0},{1,0}}
};
Hold *createHold(Settings *settings) {
    Hold *hold = malloc(sizeof(Hold));
    int blockSize = settings->BlockSize;
    float outline = settings->OutlineThickness;
    hold->rect.x = settings->StartX - 3*blockSize - 2*outline;
    hold->rect.y = settings->StartY - 2*outline;
    hold->rect.width = 3*blockSize;
    hold->rect.height = 3*blockSize;
    hold->hasMino = false;
    hold->minoType = MinoT;
    return hold;
}
void layoutHold(Hold *hold, Settings *settings) {
    int blockSize = settings->BlockSize;
    float outline = settings->OutlineThickness;
    hold->rect.x = settings->StartX - 3*blockSize - 2*outline;
    hold->rect.y = settings->StartY - 2*outline;
    hold->rect.width = 3*blockSize;
    hold->rect.height = 3*blockSize;
}
void drawHold(GameState *gameState) {
    Settings *settings = gameState->settings;
    Hold *hold = gameState->hold;
    float pop = 1.0f;
    if (gameState->holdFxTimer > 0) {
        float p = gameState->holdFxTimer / 0.2f;
        pop = 1.0f + 0.15f * sinf(p * 3.14159f);
    }
    Rectangle box = hold->rect;
    Vector2 c = { box.x + box.width / 2, box.y + box.height / 2 };
    Rectangle pr = { c.x - box.width * pop / 2, c.y - box.height * pop / 2,
                     box.width * pop, box.height * pop };
    DrawRectangleLinesEx(pr, settings->OutlineThickness, settings->BoardEdgeColor);
    int holdBlockSize = settings->BlockSize / 2;
    Color color = getMinoColor(settings, hold->minoType);
    int centerX = hold->rect.x + hold->rect.width / 2;
    int centerY = hold->rect.y + hold->rect.height / 2;
    if(hold->hasMino) {
        for (int i = 0; i < 4; i++) {
        int ox = MINO_SHAPES[hold->minoType][i][0];
        int oy = MINO_SHAPES[hold->minoType][i][1];
        Rectangle cell = {
            centerX + ox * holdBlockSize - holdBlockSize / 2,
            centerY + oy * holdBlockSize - holdBlockSize / 2,
            holdBlockSize,
            holdBlockSize
        };
        drawCellFx(cell, color, settings);
        }
    }
}
void drawRightHold(GameState *gameState) {
    Settings *settings = gameState->settings;
    Hold *hold = gameState->rightHold;
    Rectangle rightHoldRect = hold->rect;
    rightHoldRect.x += 800;
    DrawRectangleLinesEx(rightHoldRect, settings->OutlineThickness, settings->BoardEdgeColor);
    int holdBlockSize = settings->BlockSize / 2;
    Color color = getMinoColor(settings, hold->minoType);
    int centerX = rightHoldRect.x + rightHoldRect.width / 2;
    int centerY = rightHoldRect.y + rightHoldRect.height / 2;
    if(hold->hasMino) {
        for (int i = 0; i < 4; i++) {
        int ox = MINO_SHAPES[hold->minoType][i][0];
        int oy = MINO_SHAPES[hold->minoType][i][1];
        Rectangle cell = {
            centerX + ox * holdBlockSize - holdBlockSize / 2,
            centerY + oy * holdBlockSize - holdBlockSize / 2,
            holdBlockSize,
            holdBlockSize
        };
        drawCellFx(cell, color, settings);
        }
    }
}
void hold(GameState *gameState) {
    gameState->lastActionWasRotation = false;
    Hold *hold = gameState->hold;
    if (gameState->mino == NULL || gameState->bags == NULL) return;
    if (gameState->tSwapActive) return;
    gameState->holdFxTimer = 0.2f;
    if(!hold->hasMino) {
        holdNoMino(gameState);
        return;
    }
    MinoType newMino = hold->minoType;
    hold->minoType = gameState->mino->minoType;
    freeMino(gameState->mino);
    gameState->mino = NULL;
    switch(newMino) {
        case MinoI:
            gameState->mino = spawnI(gameState->boards->leftBoard);
            break;
        case MinoO:
            gameState->mino = spawnO(gameState->boards->leftBoard);
            break;
        case MinoT:
            gameState->mino = spawnT(gameState->boards->leftBoard);
            break;
        case MinoL:
            gameState->mino = spawnL(gameState->boards->leftBoard);
            break;
        case MinoJ:
            gameState->mino = spawnJ(gameState->boards->leftBoard);
            break;
        case MinoS:
            gameState->mino = spawnS(gameState->boards->leftBoard);
            break;
        case MinoZ:
            gameState->mino = spawnZ(gameState->boards->leftBoard);
            break;
        default:
            gameState->mino = spawnT(gameState->boards->leftBoard);
    }
    if (gameState->mino != NULL)
        gameState->mino->color = getMinoColor(gameState->settings, gameState->mino->minoType);
    updatePreviewCol(gameState->previewCol, gameState->bags);
    spawnGhostMino(gameState);
    beginMinoTracking(gameState);
    playSfx(SFX_HOLD);
}
void holdNoMino(GameState *gameState) {
    gameState->lastActionWasRotation = false;
    if (gameState->mino == NULL || gameState->bags == NULL) return;
    gameState->hold->minoType = gameState->mino->minoType;
    gameState->hold->hasMino = true;
    freeMino(gameState->mino);
    gameState->mino = NULL;
    int next = getNextMino(gameState->bags->bag1, gameState->bags->size);
    if (next == 0) {
        refreshBags(gameState->bags);
        next = getNextMino(gameState->bags->bag1, gameState->bags->size);
    }
    switch(next) {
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
            gameState->mino = spawnT(gameState->boards->leftBoard);
    }
    if (gameState->mino != NULL)
        gameState->mino->color = getMinoColor(gameState->settings, gameState->mino->minoType);
    updatePreviewCol(gameState->previewCol, gameState->bags);
    spawnGhostMino(gameState);
    beginMinoTracking(gameState);
    playSfx(SFX_HOLD);
}
