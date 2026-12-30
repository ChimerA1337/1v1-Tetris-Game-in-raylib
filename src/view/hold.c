#include "model/gameState.h"
#include "shared/definitions.h"
#include "view/hold.h"
#include "view/block.h"
#include "model/minos.h"
#include <stdlib.h>
#include <math.h>
#include "shared/settings.h"
#include "model/tetorisuLogic.h"
#include "shared/audio.h"
#include "view/preview.h"
#include <stdio.h>
#include "view/theme.h"
#include "view/ui.h"
#include "model/fuse.h"
Hold *createHold(Settings *settings) {
    Hold *hold = malloc(sizeof(Hold));
    int blockSize = settings->BlockSize;
    float outline = OUTLINE_THICKNESS;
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
    float outline = OUTLINE_THICKNESS;
    hold->rect.x = settings->StartX - 3*blockSize - 2*outline;
    hold->rect.y = settings->StartY - 2*outline;
    hold->rect.width = 3*blockSize;
    hold->rect.height = 3*blockSize;
}
// One rounded "hold" panel; it pops briefly when a piece is swapped in.
Rectangle holdPanelRect(Rectangle holdRect) {
    return (Rectangle){ holdRect.x, holdRect.y, holdRect.width - PANEL_GAP, holdRect.height };
}
static void drawHoldPanel(Hold *hold, Rectangle rect, Settings *settings, float pop) {
    Rectangle box = holdPanelRect(rect);
    Vector2 c = { box.x + box.width / 2, box.y + box.height / 2 };
    Rectangle pr = { c.x - box.width * pop / 2, c.y - box.height * pop / 2, box.width * pop, box.height * pop };
    uiPanel(pr, 12.0f, ColorAlpha(THEME_PANEL, 0.85f), THEME_PANEL_LINE, 1.5f);
    if (!hold->hasMino) return;
    float cell = settings->BlockSize * 0.62f * pop;
    if (cell * 4 > pr.width - 6) cell = (pr.width - 6) / 4.0f;
    drawPieceInBox(pr, hold->minoType, cell, settings);
}
void drawHold(GameState *gameState) {
    float pop = 1.0f;
    if (gameState->holdFxTimer > 0) {
        float p = gameState->holdFxTimer / 0.2f;
        pop = 1.0f + 0.15f * sinf(p * 3.14159f);
    }
    drawHoldPanel(gameState->hold, gameState->hold->rect, gameState->settings, pop);
}
void drawRightHold(GameState *gameState) {
    Rectangle r = gameState->rightHold->rect;
    r.x += 800;
    drawHoldPanel(gameState->rightHold, r, gameState->settings, 1.0f);
}
void hold(GameState *gameState) {
    gameState->lastActionWasRotation = false;
    Hold *hold = gameState->hold;
    if (gameState->mino == NULL || gameState->bags == NULL) return;
    gameState->holdFxTimer = 0.2f;
    fuseOnHold(gameState);   // W-360: the first hold since the lock refreshes the fuse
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
        gameState->mino->color = getMinoColor(gameState->mino->minoType);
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
        gameState->mino->color = getMinoColor(gameState->mino->minoType);
    updatePreviewCol(gameState->previewCol, gameState->bags);
    spawnGhostMino(gameState);
    beginMinoTracking(gameState);
    playSfx(SFX_HOLD);
}
