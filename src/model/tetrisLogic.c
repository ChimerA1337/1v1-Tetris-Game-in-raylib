#include "model/gameState.h"
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include "model/tetrisLogic.h"
#include "view/block.h"
#include "model/minos.h"
#include "shared/settings.h"
#include "view/preview.h"
#include "view/hold.h"
#include "shared/definitions.h"
#include "model/lineSends.h"
#include "model/abilities.h"
#include "shared/characters.h"
#include "shared/audio.h"
#include "view/particles.h"
#include <math.h>

void spawnMinoNoDelete(GameState *gameState) {
    if (gameState->pendingStoredType >= 0) {
        // Lisa's T-swap: the switched-out piece comes back
        int stored = gameState->pendingStoredType;
        gameState->pendingStoredType = -1;
        switch (stored) {
            case MinoI: gameState->mino = spawnI(gameState->boards->leftBoard); break;
            case MinoO: gameState->mino = spawnO(gameState->boards->leftBoard); break;
            case MinoT: gameState->mino = spawnT(gameState->boards->leftBoard); break;
            case MinoL: gameState->mino = spawnL(gameState->boards->leftBoard); break;
            case MinoJ: gameState->mino = spawnJ(gameState->boards->leftBoard); break;
            case MinoS: gameState->mino = spawnS(gameState->boards->leftBoard); break;
            case MinoZ: gameState->mino = spawnZ(gameState->boards->leftBoard); break;
            default: gameState->mino = spawnT(gameState->boards->leftBoard); break;
        }
    } else switch(getNextMino(gameState->bags->bag1, gameState->bags->size)) {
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
    if (gameState->mino != NULL)
        gameState->mino->color = getMinoColor(gameState->settings, gameState->mino->minoType);
    beginMinoTracking(gameState);
}

void setActionText(GameState *gameState, const char *text) {
    snprintf(gameState->actionText, sizeof(gameState->actionText), "%s", text);
    gameState->actionTextAge = 0;
}

void spawnMino(GameState *gameState) {
    hardDrop(gameState);
    freeMino(gameState->mino);
    gameState->pendingSpinType = -1;
    switch(getNextMino(gameState->bags->bag1, gameState->bags->size)) {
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
    if (gameState->mino == NULL) return;
    if (gameState->ghostMino == NULL) {
        spawnGhostMinoNoDelete(gameState);
        return;
    }
    Mino *ghostMino = copyMino(gameState->mino);
    clearMino(gameState->ghostMino, gameState->settings->BoardColor);
    freeMino(gameState->ghostMino);

    ghostMino->color = ColorAlpha(ghostMino->color,gameState->settings->GhostMinoAlpha);

    gameState->ghostMino = ghostMino;
    softDropGhost(gameState);
}

void hardDrop(GameState *gameState) {
    if (gameState->mino == NULL) return;
    int clearedBefore = gameState->linesCleared;
    softDrop(gameState);
    commitMinoToBoard(gameState);
    clearLines(gameState);
    shakeScreen(6.0f); // hard drop: short, stronger shake
    // combo resets when a piece locks without clearing (tetr.io style);
    // if the broken combo sent more than 10 attack, thunder warns of the danger
    if (gameState->linesCleared == clearedBefore) {
        if (gameState->combo >= 2 && gameState->comboSent > 10) playSfx(SFX_THUNDER);
        gameState->combo = 0;
        gameState->comboSent = 0;
    }
}

void softDrop(GameState *gameState) {
    dropMino(gameState);
    correctMinoPos(gameState);
}

// One-cell soft drop, used by the shift+soft drop slow descent.
void softDropOne(GameState *gameState) {
    if (gameState->mino == NULL) return;
    moveMinoY(gameState->mino, 1);
    if (!isDownLegal(gameState)) moveMinoY(gameState->mino, -1);
    correctMinoPos(gameState);
    if (gameState->ghostMino != NULL) {
        copyMinoPosition(gameState->mino, gameState->ghostMino);
        softDropGhost(gameState);
    }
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
    if (mino == NULL) return;

    getBlock(board, mino->anchor->x, mino->anchor->y)->color = mino->color;
    getBlock(board, mino->block1->x, mino->block1->y)->color = mino->color;
    getBlock(board, mino->block2->x, mino->block2->y)->color = mino->color;
    getBlock(board, mino->block3->x, mino->block3->y)->color = mino->color;

    getBlock(board, mino->anchor->x, mino->anchor->y)->occupied = true;
    getBlock(board, mino->block1->x, mino->block1->y)->occupied = true;
    getBlock(board, mino->block2->x, mino->block2->y)->occupied = true;
    getBlock(board, mino->block3->x, mino->block3->y)->occupied = true;

    gameState->piecesPlaced++;
    // Lisa T-swap: placing the swapped-in T brings the stored piece back
    if (gameState->tSwapActive && mino->minoType == MinoT) {
        gameState->pendingStoredType = gameState->tSwapStoredType;
        gameState->tSwapActive = false;
    }
    // remember the placed mino so Undo (Jiawei ability) can revert it
    gameState->hasLastPlaced = true;
    gameState->lastPlacedType = mino->minoType;
    gameState->lastPlacedCells[0][0] = mino->anchor->x;  gameState->lastPlacedCells[0][1] = mino->anchor->y;
    gameState->lastPlacedCells[1][0] = mino->block1->x;  gameState->lastPlacedCells[1][1] = mino->block1->y;
    gameState->lastPlacedCells[2][0] = mino->block2->x;  gameState->lastPlacedCells[2][1] = mino->block2->y;
    gameState->lastPlacedCells[3][0] = mino->block3->x;  gameState->lastPlacedCells[3][1] = mino->block3->y;
    // lock squash fx on the placed mino
    gameState->lockFxActive = true;
    gameState->lockFxTimer = 0.15f;
    for (int c = 0; c < 4; c++) {
        gameState->lockFxCells[c][0] = gameState->lastPlacedCells[c][0];
        gameState->lockFxCells[c][1] = gameState->lastPlacedCells[c][1];
    }
    evaluateFinesse(gameState); // judge this mino's inputs now that it is placed
    gameState->stamina -= STAMINA_COST; // placing a mino drains stamina
    if (gameState->stamina < 0) gameState->stamina = 0;
    if (mino->anchor->y < BUFFER_ROWS || mino->block1->y < BUFFER_ROWS ||
        mino->block2->y < BUFFER_ROWS || mino->block3->y < BUFFER_ROWS) {
        gameState->dead = true;
    }
    playSfx(SFX_PLACE);
    evaluateSpin(gameState);
    if (gameState->pendingSpinType >= 0) playSfx(SFX_SPIN); // guideline spin on lock
    gameState->lastActionWasRotation = false;
}

void tickGarbageTimer(GameState *gameState, float dt) {
    if (gameState->linesToRecieve > 0) {
        // garbage queued: full-speed countdown, lands when it hits 0
        gameState->garbageTimer -= dt;
        if (gameState->garbageTimer < 0) gameState->garbageTimer = 0;
    } else {
        // nothing queued (e.g. just canceled): the bar drains back to empty
        // (timer recovers toward garbageInterval) over garbageDrainInterval
        gameState->garbageTimer += dt * (gameState->garbageInterval / gameState->garbageDrainInterval);
        if (gameState->garbageTimer > gameState->garbageInterval)
            gameState->garbageTimer = gameState->garbageInterval;
    }
}

// 0 = bar empty (full garbageInterval left), 1 = bar full (garbage lands now)
float garbageBarFraction(GameState *gameState) {
    if (gameState->garbageInterval <= 0) return 0;
    float frac = 1.0f - gameState->garbageTimer / gameState->garbageInterval;
    if (frac < 0) frac = 0;
    if (frac > 1) frac = 1;
    return frac;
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
    gameState->bags = createBagsDoubleT(gameState->doubleTBag); // Lisa gets an 8-bag
    if (gameState->mino != NULL) freeMino(gameState->mino);
    if (gameState->ghostMino != NULL) freeMino(gameState->ghostMino);
    gameState->linesToRecieve = 0;
    gameState->combo = 0;
    gameState->comboSent = 0;
    gameState->dead = false;
    gameState->countdown = 0;
    gameState->countdownStage = 0;
    gameState->garbageTimer = gameState->garbageInterval;
    gameState->garbageAlarmStage = 0;
    gameState->stamina = gameState->staminaMax;
    gameState->paused = false;
    gameState->DAStimer = 0;
    gameState->elapsedTime = 0;
    gameState->piecesPlaced = 0;
    gameState->linesCleared = 0;
    gameState->linesSent = 0;
    gameState->finesseErrors = 0;
    gameState->inputLogLen = 0;
    gameState->spawnAnchorX = 0;
    gameState->spawnRotation = 0;
    gameState->dasFired = false;
    gameState->slowDropTimer = 0;
    gameState->abilityCharge = 0;
    gameState->undoCooldown = 0;
    gameState->undoFxActive = false;
    gameState->undoFxTimer = 0;
    gameState->hasLastPlaced = false;
    gameState->zoneActive = false;
    gameState->zoneTimer = 0;
    gameState->zoneLines = 0;
    gameState->zoneRestRowCount = 0;
    gameState->zenFlashTimer = 0;
    gameState->zenTimer = 0;
    gameState->theoryFxActive = false;
    gameState->theoryFxTimer = 0;
    gameState->theoryFxCount = 0;
    gameState->cooldownA = gameState->cooldownS = gameState->cooldownD = 0;
    gameState->spikeTimer = 0;
    gameState->tSwapActive = false;
    gameState->pendingStoredType = -1;
    gameState->lastTSpinAnchorX = -1;
    gameState->actionText[0] = '\0';
    gameState->actionTextAge = 0;
    gameState->pendingSpinType = -1;
    gameState->lastActionWasRotation = false;
    gameState->lastKickTest = -1;
    gameState->spinTier = 0;
    // full reset of the hold boxes too (rematch starts with empty holds)
    gameState->hold->hasMino = false;
    gameState->rightHold->hasMino = false;
    spawnMinoNoDelete(gameState);
    spawnGhostMinoNoDelete(gameState);
    // Jiawei passive (S): Forget the Theory — random pieces at game start
    if (gameState->characterId == 1) applyForgetTheTheory(gameState);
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

// DAS to the edge: iterative (not recursive) slide until the move is blocked.
void dasLeftToEdge(GameState *gameState) {
    if (gameState->mino == NULL) return;
    gameState->lastActionWasRotation = false;
    for (;;) {
        moveMinoX(gameState->mino, -1);
        if (!isLeftLegal(gameState)) { moveMinoX(gameState->mino, 1); break; }
    }
    correctMinoPos(gameState);
    if (gameState->ghostMino != NULL) {
        copyMinoPosition(gameState->mino, gameState->ghostMino);
        softDropGhost(gameState);
    }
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

void dasRightToEdge(GameState *gameState) {
    if (gameState->mino == NULL) return;
    gameState->lastActionWasRotation = false;
    for (;;) {
        moveMinoX(gameState->mino, 1);
        if (!isRightLegal(gameState)) { moveMinoX(gameState->mino, -1); break; }
    }
    correctMinoPos(gameState);
    if (gameState->ghostMino != NULL) {
        copyMinoPosition(gameState->mino, gameState->ghostMino);
        softDropGhost(gameState);
    }
}

// DAS timing, factored out of handleInput so it is unit-testable.
// Advances the DAS timer by dt seconds for the held direction and returns
// what should happen this tick: DAS_NONE, DAS_STEP (move one cell — used
// when Arr > 0) or DAS_EDGE (fly to the edge — used when Arr == 0).
DasAction updateDas(GameState *gameState, float dt) {
    Settings *settings = gameState->settings;
    gameState->DAStimer += dt;
    if (!gameState->dasFired) {
        if (gameState->DAStimer >= settings->Das) {
            gameState->dasFired = true;
            gameState->DAStimer = 0;
            return settings->Arr <= 0 ? DAS_EDGE : DAS_STEP;
        }
        return DAS_NONE;
    }
    if (settings->Arr > 0 && gameState->DAStimer >= settings->Arr) {
        gameState->DAStimer = 0;
        return DAS_STEP;
    }
    return DAS_NONE;
}

void resetDas(GameState *gameState) {
    gameState->DAStimer = 0;
    gameState->dasFired = false;
}

static bool blockInBounds(Board *board, int x, int y) {
    return x >= 0 && x < board->xBlocks && y >= 0 && y < board->yBlocks;
}

bool isLocationLegal(GameState *gameState) {
    Board *board = gameState->boards->leftBoard;
    Mino *mino = gameState->mino;
    if (mino == NULL) return false;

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
        if(!isLineFull(board, width, i)) continue;
        if (gameState->zoneActive) {
            // zen zone: the row does not disappear — it rests on the board
            // until the zone detonates (and is not counted twice)
            bool resting = false;
            for (int r = 0; r < gameState->zoneRestRowCount; r++)
                if (gameState->zoneRestRows[r] == i) { resting = true; break; }
            if (resting) continue;
            if (gameState->zoneRestRowCount < 64)
                gameState->zoneRestRows[gameState->zoneRestRowCount++] = i;
            if (gameState->zoneLines < ZONE_MAX_LINES) gameState->zoneLines++;
            lineCount++;
        } else {
            clearLine(board, width, i, boardColor);
            if (gameState->clearFxCount >= 0 && gameState->clearFxCount < 10)
                gameState->clearFxRows[gameState->clearFxCount++] = i;
            gameState->clearFxTimer = 0.25f;
            lineCount++;
        }
    }
    if(lineCount > 0) {
        printf("\ncleared %d lines.", lineCount);
        // perfect clear = cleared lines with an empty board, but only once
        // something has actually been placed this game (never at game start)
        bool anyOccupied = false;
        for (int x = 0; x < board->xBlocks && !anyOccupied; x++)
            for (int y = 0; y < board->yBlocks; y++)
                if (getBlock(board, x, y)->occupied) { anyOccupied = true; break; }
        bool perfectClear = !anyOccupied && gameState->piecesPlaced > 0;
        if (gameState->pendingSpinType >= 0) playSfx(SFX_TSPIN);
        else if (lineCount == 4) playSfx(SFX_TETRIS);
        else playSfx(SFX_LINE);
        if (perfectClear) playSfx(SFX_PERFECT_CLEAR);
        gameState->combo++;
        if (gameState->combo >= 2) playComboSfx(gameState->combo); // C major scale up the combo
        gameState->linesCleared += lineCount;
        // Lines sent: perfect clears send 8, t-spin clears send 2x, then the
        // tetr.io combo multiplier (1x on the first clear of a streak, +0.5x
        // per combo) and the side's damage multiplier; rounded to whole lines.
        if (gameState->zoneActive) {
            // zen zone: rows rested on the board (counted in the loop above,
            // max ZONE_MAX_LINES); nothing is sent until the zone detonates
            if (gameState->zoneLines > ZONE_MAX_LINES) gameState->zoneLines = ZONE_MAX_LINES;
        } else {
            int base = perfectClear ? 8 : (gameState->pendingSpinType >= 0) ? 2 * lineCount : lineCount;
            double comboMult = gameState->combo <= 1 ? 1.0 : 1.0 + 0.5 * (gameState->combo - 1);
            double dmgMult = gameState->damageMultiplier;
            // Lisa Spike: 1.5x attack on t-spin clears while the spike is active
            if (gameState->spikeTimer > 0 && gameState->pendingSpinType == MinoT)
                dmgMult *= SPIKE_MULT;
            int sent = (int)lround(base * comboMult * dmgMult);
            gameState->linesSent += sent;
            gameState->comboSent += sent; // tracks attack built up in this combo
            gameState->abilityCharge += sent; // charge = attack actually sent
        }
        // Clearing lines cancels incoming garbage: a tetris or a t-spin of 2+
        // lines cancels all of it, a t-spin single cancels 2, any other clear
        // cancels as many lines as it cleared.
        {
            int cancel;
            if (gameState->pendingSpinType >= 0)
                cancel = lineCount >= 2 ? gameState->linesToRecieve : 2;
            else if (lineCount == 4)
                cancel = gameState->linesToRecieve;
            else
                cancel = lineCount;
            if (cancel > gameState->linesToRecieve) cancel = gameState->linesToRecieve;
            if (cancel == gameState->linesToRecieve && cancel > 0) playSfx(SFX_CANCEL);
            gameState->linesToRecieve -= cancel;
        }
        applyBufferTint(board, gameState->settings);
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
            snprintf(text, sizeof(text), "%s", (anyOccupied || !perfectClear) ? clearName : "perfect clear");
        }
        if (gameState->combo >= 2) { // show the combo count, tetr.io style
            int len = strlen(text);
            snprintf(text + len, sizeof(text) - len, " combo x%d", gameState->combo);
        }
        // Lisa clean-stacking passive: consecutive t-spin clears with the
        // anchor in the same column grant charge
        if (gameState->characterId == CHARACTER_LISA) {
            if (gameState->pendingSpinType == MinoT && gameState->mino != NULL) {
                int ax = gameState->mino->anchor->x;
                if (gameState->lastTSpinAnchorX == ax)
                    gameState->abilityCharge += TSPIN_STREAK_CHARGE;
                gameState->lastTSpinAnchorX = ax;
            } else {
                gameState->lastTSpinAnchorX = -1;
            }
        }
        setActionText(gameState, text);
        spawnClearBurst(gameState, lineCount, perfectClear); // particles + shake
        gameState->pendingSpinType = -1;
    } else if (gameState->characterId == CHARACTER_LISA) {
        gameState->lastTSpinAnchorX = -1; // non-clearing lock breaks the streak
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

// --- Finesse (four.lol): an input that leaves the active mino exactly where
// it was — same cells, same rotation — is a finesse error. ---

MinoSnapshot snapshotMino(GameState *gameState) {
    MinoSnapshot snap;
    Mino *mino = gameState->mino;
    if (mino == NULL) {
        snap.valid = false;
        return snap;
    }
    snap.valid = true;
    snap.rotation = mino->rotation;
    snap.cells[0][0] = mino->anchor->x;  snap.cells[0][1] = mino->anchor->y;
    snap.cells[1][0] = mino->block1->x;  snap.cells[1][1] = mino->block1->y;
    snap.cells[2][0] = mino->block2->x;  snap.cells[2][1] = mino->block2->y;
    snap.cells[3][0] = mino->block3->x;  snap.cells[3][1] = mino->block3->y;
    return snap;
}

bool minoUnchanged(GameState *gameState, MinoSnapshot snap) {
    if (!snap.valid) return false;
    Mino *mino = gameState->mino;
    if (mino == NULL) return false;
    if (mino->rotation != snap.rotation) return false;
    if (mino->anchor->x != snap.cells[0][0] || mino->anchor->y != snap.cells[0][1]) return false;
    if (mino->block1->x != snap.cells[1][0] || mino->block1->y != snap.cells[1][1]) return false;
    if (mino->block2->x != snap.cells[2][0] || mino->block2->y != snap.cells[2][1]) return false;
    if (mino->block3->x != snap.cells[3][0] || mino->block3->y != snap.cells[3][1]) return false;
    return true;
}

// --- Finesse input log: entries accumulate while a mino is active and are
// judged in evaluateFinesse() when the mino is placed. ---

void logInput(GameState *gameState, FinesseInput input, bool effective, int delta) {
    if (gameState->inputLogLen >= 64) return; // log full: ignore extra inputs
    gameState->inputLog[gameState->inputLogLen] = input;
    gameState->inputLogEffective[gameState->inputLogLen] = effective ? 1 : 0;
    gameState->inputLogDelta[gameState->inputLogLen] = delta;
    gameState->inputLogLen++;
}

static bool isRotateInput(FinesseInput input) {
    return input == FINESSE_ROTATE_LEFT || input == FINESSE_ROTATE_RIGHT ||
           input == FINESSE_ROTATE_180;
}

void applyAndLogInput(GameState *gameState, void (*action)(GameState *),
                      FinesseInput input, bool logIneffective) {
    MinoSnapshot before = snapshotMino(gameState);
    action(gameState);
    bool effective = !minoUnchanged(gameState, before);
    if (!effective && !logIneffective) return; // DAS repeat that moved nothing: not an error
    int delta = 0;
    if (effective && before.valid && gameState->mino != NULL) {
        if (isRotateInput(input))
            delta = ((gameState->mino->rotation - before.rotation) % 4 + 4) % 4;
        else
            delta = gameState->mino->anchor->x - before.cells[0][0];
    }
    logInput(gameState, input, effective, delta);
}

void beginMinoTracking(GameState *gameState) {
    if (gameState->mino != NULL) {
        gameState->spawnAnchorX = gameState->mino->anchor->x;
        gameState->spawnRotation = gameState->mino->rotation;
    }
    gameState->inputLogLen = 0;
}

// Judges the logged inputs for the mino being placed: a no-op input is one
// error; effective move inputs beyond the net displacement are one error
// each, and effective rotations beyond the cheapest rotation for the net
// rotation are one error each (180 counts as one input). Plays the whistle
// if any errors were found.
void evaluateFinesse(GameState *gameState) {
    int errors = 0;
    if (gameState->mino != NULL && gameState->inputLogLen > 0) {
        int netMoveDx = 0, effectiveMoves = 0, ineffective = 0;
        int netRot = 0, effectiveRots = 0;
        for (int i = 0; i < gameState->inputLogLen; i++) {
            if (!gameState->inputLogEffective[i]) { ineffective++; continue; }
            if (isRotateInput(gameState->inputLog[i])) {
                netRot = (netRot + gameState->inputLogDelta[i]) % 4;
                effectiveRots++;
            } else {
                netMoveDx += gameState->inputLogDelta[i];
                effectiveMoves++;
            }
        }
        int rotCost = netRot == 2 ? 1 : (netRot < 4 - netRot ? netRot : 4 - netRot);
        int moveCost = netMoveDx < 0 ? -netMoveDx : netMoveDx;
        errors = ineffective;
        if (effectiveMoves > moveCost) errors += effectiveMoves - moveCost;
        if (effectiveRots > rotCost) errors += effectiveRots - rotCost;
    }
    gameState->inputLogLen = 0;
    if (errors > 0) {
        gameState->finesseErrors += errors;
        if (gameState->settings == NULL || gameState->settings->FinesseSound)
            playSfx(SFX_FINESSE);
    }
}