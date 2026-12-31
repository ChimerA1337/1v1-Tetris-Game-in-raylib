#include "model/gameState.h"
#include "view/theme.h"
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include "model/tetorisuLogic.h"
#include "view/block.h"
#include "model/minos.h"
#include "shared/settings.h"
#include "view/preview.h"
#include "view/hold.h"
#include "shared/definitions.h"
#include "model/lineSends.h"
#include "model/abilities.h"
#include "model/combat.h"
#include "model/surge.h"
#include "model/garbageClear.h"
#include "model/replay.h"
#include "model/cheats.h"
#include "model/fuse.h"
#include "model/finale.h"
#include "net/network.h"
#include "shared/characters.h"
#include "shared/audio.h"
#include "shared/spells.h"
#include "view/particles.h"
#include <math.h>
void spawnMinoNoDelete(GameState *gameState) {
    gameState->mino = NULL;   // callers free the old piece first: never read it again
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
        case REFRESH_BAG:   // the bag ran out (Clean Stacking, Undo...): refill, then spawn
            refreshBags(gameState->bags);
            spawnMinoNoDelete(gameState);
            return;
        default:
            printf("\nbag gave a mino out of scope. ");
    }
    if (gameState->mino != NULL)
        gameState->mino->color = getMinoColor(gameState->mino->minoType);
    beginMinoTracking(gameState);
    fuseNewPiece(gameState);   // W-360: every new piece, a fresh incense fuse
}
void setActionText(GameState *gameState, const char *text) {
    snprintf(gameState->actionText, sizeof(gameState->actionText), "%s", text);
    gameState->actionTextAge = 0;
    gameState->actionTextRarity = 0;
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
    if (gameState->mino != NULL)
        gameState->mino->color = getMinoColor(gameState->mino->minoType);
    updatePreviewCol(gameState->previewCol, gameState->bags);
    spawnGhostMino(gameState);
    fuseNewPiece(gameState);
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
    clearMino(gameState->ghostMino, THEME_WELL);
    freeMino(gameState->ghostMino);
    ghostMino->color = ColorAlpha(ghostMino->color,gameState->settings->GhostMinoAlpha);
    gameState->ghostMino = ghostMino;
    softDropGhost(gameState);
}
void hardDrop(GameState *gameState) {
    if (gameState->mino == NULL) return;
    int clearedBefore = gameState->linesCleared;
    undoBeforeLock(gameState);   // W-350: the step an undo puts back
    softDrop(gameState);
    commitMinoToBoard(gameState);
    clearLines(gameState);
    shakeScreen(6.0f);
    if (gameState->linesCleared == clearedBefore) {
        if (comboBreakGong(gameState->combo, gameState->comboSent)) {
            playSfx(SFX_THUNDER);
            playSfx(SFX_BIG_ATTACK);   // the gong closes a combo that sent 10+
        }
        gameState->combo = 0;
        gameState->comboSent = 0;
    }
    undoAfterLock(gameState);
}
void softDrop(GameState *gameState) {
    dropMino(gameState);
    correctMinoPos(gameState);
}
void softDropOne(GameState *gameState) {
    if (gameState->mino == NULL) return;
    int y0 = gameState->mino->anchor->y;
    moveMinoY(gameState->mino, 1);
    if (!isDownLegal(gameState)) moveMinoY(gameState->mino, -1);
    correctMinoPos(gameState);
    // W-366: a bead per row, lower as the piece falls; one soft pat when it
    // comes to rest (re-armed once it can fall again)
    Mino *m = gameState->mino;
    if (m->anchor->y != y0) {
        int top = m->anchor->y;
        if (m->block1->y < top) top = m->block1->y;
        if (m->block2->y < top) top = m->block2->y;
        if (m->block3->y < top) top = m->block3->y;
        int rows = gameState->boards->leftBoard->yBlocks - BUFFER_ROWS;
        playSlowDropSfx(slowDropStep(top - BUFFER_ROWS, rows));
        gameState->slowDropRested = false;
    } else if (!gameState->slowDropRested) {
        playSfx(SFX_SLOW_LAND);
        gameState->slowDropRested = true;
    }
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
    gameState->lastPlacedType = mino->minoType;
    gameState->lastPlacedCells[0][0] = mino->anchor->x;  gameState->lastPlacedCells[0][1] = mino->anchor->y;
    gameState->lastPlacedCells[1][0] = mino->block1->x;  gameState->lastPlacedCells[1][1] = mino->block1->y;
    gameState->lastPlacedCells[2][0] = mino->block2->x;  gameState->lastPlacedCells[2][1] = mino->block2->y;
    gameState->lastPlacedCells[3][0] = mino->block3->x;  gameState->lastPlacedCells[3][1] = mino->block3->y;
    gameState->lockFxActive = true;
    gameState->lockFxTimer = 0.15f;
    for (int c = 0; c < 4; c++) {
        gameState->lockFxCells[c][0] = gameState->lastPlacedCells[c][0];
        gameState->lockFxCells[c][1] = gameState->lastPlacedCells[c][1];
    }
    evaluateFinesse(gameState);
    gameState->stamina -= STAMINA_COST;
    if (gameState->stamina < 0) gameState->stamina = 0;
    if (mino->anchor->y < BUFFER_ROWS || mino->block1->y < BUFFER_ROWS ||
        mino->block2->y < BUFFER_ROWS || mino->block3->y < BUFFER_ROWS) {
        gameState->dead = true;
    }
    playSfx(SFX_PLACE);
    evaluateSpin(gameState);
    if (gameState->pendingSpinType >= 0) playSfx(SFX_SPIN);
    gameState->lastActionWasRotation = false;
}
void tickGarbageTimer(GameState *gameState, float dt) {
    if (gameState->linesToRecieve > 0) {
        gameState->garbageTimer -= dt;
        if (gameState->garbageTimer < 0) gameState->garbageTimer = 0;
    } else {
        gameState->garbageTimer += dt * (gameState->garbageInterval / gameState->garbageDrainInterval);
        if (gameState->garbageTimer > gameState->garbageInterval)
            gameState->garbageTimer = gameState->garbageInterval;
    }
    bool finalSecond = gameState->linesToRecieve > 0 && gameState->garbageTimer <= 1.0f;
    if (finalSecond && !gameState->garbageSiren) playSfx(SFX_GARBAGE_SIREN);
    gameState->garbageSiren = finalSecond;
    gameState->garbageEdgeGlow = finalSecond;
}
float garbageBarFraction(GameState *gameState) {
    if (gameState->garbageInterval <= 0) return 0;
    float frac = 1.0f - gameState->garbageTimer / gameState->garbageInterval;
    if (frac < 0) frac = 0;
    if (frac > 1) frac = 1;
    return frac;
}
// A match runs while nobody is out: once the player or the bot dies, both
// clocks, stamina, garbage timers and abilities stop.
bool matchLive(const GameState *gameState) {
    return !gameState->dead && (gameState->botState == NULL || !gameState->botState->dead);
}
void resetGame(GameState *gameState) {
    resetGameSeeded(gameState, (unsigned int)time(NULL));
}
void resetGameSeeded(GameState *gameState, unsigned seed) {
    Board *board = gameState->boards->leftBoard;
    Settings *settings = gameState->settings;
    for (int x = 0; x < board->xBlocks; x++) {
        for (int y = 0; y < board->yBlocks; y++) {
            Block *block = getBlock(board, x, y);
            block->occupied = false;
            block->color = (y < BUFFER_ROWS) ? THEME_WELL_FADE : THEME_WELL;
        }
    }
    srand(seed);
    replayReset(gameState, seed);
    if (gameState->bags != NULL) freeBags(gameState->bags);
    gameState->bags = createBagsDoubleT(gameState->doubleTBag);
    if (gameState->mino != NULL) freeMino(gameState->mino);
    if (gameState->ghostMino != NULL) freeMino(gameState->ghostMino);
    gameState->linesToRecieve = 0;
    gameState->combo = 0;
    gameState->comboSent = 0;
    gameState->dead = false;
    gameState->forfeited = false;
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
    gameState->garbageEdgeGlow = false;
    gameState->remoteIncoming = 0;
    gameState->remoteGarbageFrac = 0;
    gameState->remoteStamina = 1.0f;
    gameState->remoteFinalSecond = false;
    gameState->garbageSiren = false;
    gameState->boards->leftBoard->pushAnim = 0;
    gameState->combatTickerCount = 0;
    gameState->abilityCharge = 0;
    gameState->cooldownA = gameState->cooldownS = gameState->cooldownD = 0;
    cheatResetGame(gameState);  // W-322: cheats last one game
    undoReset(gameState);   // W-350: an empty history, every charge back
    gameState->undoFxActive = false;
    gameState->undoFxTimer = 0;
    gameState->zoneActive = false;
    gameState->zoneTimer = 0;
    gameState->zoneLines = 0;
    gameState->remoteZenKnown = gameState->remoteZenActive = false;
    gameState->remoteZenLines = 0;
    gameState->remoteZenFrac = 0;
    gameState->zenFlashTimer = 0;
    gameState->zenTimer = 0;
    gameState->theoryFxActive = false;
    gameState->theoryFxTimer = 0;
    gameState->theoryFxCount = 0;
    gameState->theoryFxLanded = 0;
    gameState->theoryStallTimer = 0;
    gameState->spikeTimer = 0;
    gameState->foresightActive = false;
    gameState->foresightCellCount = 0;
    gameState->foresightLines = 0;
    gameState->lastTSpinAnchorX = -1;
    gameState->actionText[0] = '\0';
    gameState->actionTextAge = 0;
    gameState->calloutPrefix[0] = gameState->calloutMain[0] = '\0';
    gameState->calloutTier = gameState->calloutKind = gameState->calloutCombo = 0;
    gameState->calloutAge = 99.0f;
    gameState->maxCombo = gameState->attackTotal = gameState->bestClearRank = 0;
    gameState->lastClearGarbageRows = gameState->garbageClears = gameState->garbageClearAttack = 0;
    gameState->bestClearText[0] = '\0';
    gameState->bestClearKind = 0;
    gameState->resultsAge = 0;
    gameState->pendingSpinType = -1;
    gameState->lastActionWasRotation = false;
    gameState->lastKickTest = -1;
    gameState->spinTier = 0;
    surgeReset(gameState);
    finaleReset(gameState);   // W-361: the finale is per round
    gameState->fuse.locks = 0;
    gameState->fuse.remoteKnown = false;
    gameState->fuse.remoteFrac = -1.0f;
    gameState->hold->hasMino = false;
    gameState->rightHold->hasMino = false;
    spawnMinoNoDelete(gameState);
    spawnGhostMinoNoDelete(gameState);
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
    if (settings->Arr <= 0) return DAS_EDGE;
    if (gameState->DAStimer >= settings->Arr) {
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
    int gridHeight = gameState->boards->leftBoard->yBlocks;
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
    int gridHeight = gameState->boards->leftBoard->yBlocks;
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
    int gridWidth = gameState->boards->leftBoard->xBlocks;
    if(!isLocationLegal(gameState)) return false;
    if(
        mino->anchor->x >= gridWidth ||
        mino->block1->x >= gridWidth ||
        mino->block2->x >= gridWidth ||
        mino->block3->x >= gridWidth
    ) return false;
    return true;
}
// TETR.IO base table: single 0, double 1, triple 2, tetorisu 4; a full spin
// sends 2 per line (TSS 2, TSD 4, TST 6); a mini spin sends what the plain
// clear sends (mini single 0, mini double 1).
// A perfect clear sends a flat PC_ATTACK below displayed combo PC_BLOWUP_COMBO;
// from there it uses the old steep curve, PC_ATTACK * (1 + PC_BLOWUP_STEP * (combo - 1)).
// TETR.IO "multiplier" combo (tetrio.wiki.gg/wiki/Mechanics): x = combo count with
// 0 on the first clear of a chain, attack = base * (1 + 0.25x), at least ln(1 + 1.25x)
// from x = 2 up (the only way a 0-base clear sends), rounded DOWN.
int attackLines(int lineCount, int spinKind, bool perfectClear, int combo, double dmgMult) {
    static const int PLAIN[5] = { 0, 0, 1, 2, 4 };
    if (lineCount <= 0) return 0;
    if (perfectClear) {
        double pc = PC_ATTACK;
        if (combo >= PC_BLOWUP_COMBO) pc *= 1.0 + PC_BLOWUP_STEP * (combo - 1);
        return (int)floor(pc * dmgMult + 1e-9);
    }
    int base = spinKind == SPIN_FULL ? 2 * lineCount : PLAIN[lineCount > 4 ? 4 : lineCount];
    int x = combo > 0 ? combo - 1 : 0;
    double attack = base * (1.0 + 0.25 * x);
    if (x >= 2 && log1p(1.25 * x) > attack) attack = log1p(1.25 * x);
    return (int)floor(attack * dmgMult + 1e-9);
}
// W-271: the callout and the effects-ladder tier for one clear. Fireworks
// play from tier 1: a full T-spin single (1), T-spin double or tetorisu (2),
// T-spin triple or a perfect clear (3). Minis, other spins and plain
// singles/doubles/triples are tier 0 (callout only).
ClearCallout clearCallout(int lineCount, int spinType, int spinTier, bool perfectClear) {
    ClearCallout c = { "", "", 0, CALLOUT_PLAIN };
    static const char *const names[5] = { "", "SINGLE", "DOUBLE", "TRIPLE", "TAMAYA!" };
    int n = lineCount < 0 ? 0 : (lineCount > 4 ? 4 : lineCount);
    if (perfectClear) {
        snprintf(c.prefix, sizeof(c.prefix), "PERFECT");
        snprintf(c.main, sizeof(c.main), "CLEAR");
        c.tier = 3;
        c.kind = CALLOUT_PC;
        return c;
    }
    snprintf(c.main, sizeof(c.main), "%s", names[n]);
    if (spinType >= 0 && spinType < 7) {
        char letter = "IOTLJSZ"[spinType];
        bool mini = spinTier == 1;
        snprintf(c.prefix, sizeof(c.prefix), mini ? "%c-SPIN MINI" : "%c-SPIN", letter);
        if (spinType == MinoT && !mini) {
            c.kind = CALLOUT_TSPIN;
            c.tier = n >= 3 ? 3 : n;
        }
        return c;
    }
    if (n == 4) {
        c.tier = 2;
        c.kind = CALLOUT_TETORISU;
    }
    return c;
}
// W-273: "T-SPIN DOUBLE", "PERFECT CLEAR", "TAMAYA!".
void clearCalloutName(ClearCallout c, char *out, size_t outSize) {
    if (c.prefix[0]) snprintf(out, outSize, "%s %s", c.prefix, c.main);
    else snprintf(out, outSize, "%s", c.main);
}
// Orders clears for "best clear": attack first, then the ladder tier, then lines.
int clearRank(ClearCallout c, int lineCount, int attack) {
    if (attack < 0) attack = 0;
    return 1 + attack * 100 + c.tier * 10 + (lineCount < 0 ? 0 : (lineCount > 9 ? 9 : lineCount));
}
// W-300 Zen: every full row of the field above the zen lines leaves the
// stack. The first `cancel` of them (one per pending garbage line) vanish like
// a normal clear; the rest sink to the bottom and join the zen lines. Rows
// above a cleared row stay where they are (minus the cancelled ones), rows
// below it move up, so the field shrinks from below. Returns the rows taken
// and sets *cancelOut. The banked rows and their colours go to the zenBank*
// fields for the view.
static int zenBankFullRows(GameState *gs, int *cancelOut) {
    Board *board = gs->boards->leftBoard;
    int w = board->xBlocks, h = board->yBlocks;
    int fieldBottom = h - gs->zoneLines;   // first zen row
    bool full[64] = { false };
    int n = 0;
    for (int y = BUFFER_ROWS; y < fieldBottom && y < 64; y++)
        if (isLineFull(board, w, y)) { full[y] = true; n++; }
    *cancelOut = 0;
    if (n == 0) return 0;
    int cancel = n < gs->linesToRecieve ? n : gs->linesToRecieve;
    if (cancel < 0) cancel = 0;
    int bank = n - cancel;
    // past the cap a row just clears (it neither cancels nor banks)
    if (gs->zoneLines + bank > ZONE_MAX_LINES) bank = ZONE_MAX_LINES - gs->zoneLines;
    if (bank < 0) bank = 0;
    // the throw: the lowest `bank` full rows, as they looked before the move
    gs->zenBankCount = 0;
    for (int y = fieldBottom - 1; y >= 0 && gs->zenBankCount < bank; y--) {
        if (y >= 64 || !full[y]) continue;
        int i = gs->zenBankCount;
        if (i < ZEN_FX_ROWS) {
            gs->zenBankRows[i] = y;
            for (int x = 0; x < w && x < ZEN_FX_COLS; x++) gs->zenBankColors[i][x] = getBlock(board, x, y)->color;
        }
        gs->zenBankCount++;
    }
    if (gs->zenBankCount > ZEN_FX_ROWS) gs->zenBankCount = ZEN_FX_ROWS;
    if (bank > 0) gs->zenBankSerial++;
    // compact the field: keep the non-full rows, bottom-aligned on the new zen top
    int newBottom = fieldBottom - bank;
    int dst = newBottom - 1;
    for (int y = fieldBottom - 1; y >= 0; y--) {
        if (y < 64 && full[y]) continue;
        if (dst != y)
            for (int x = 0; x < w; x++) {
                Block *to = getBlock(board, x, dst), *from = getBlock(board, x, y);
                to->occupied = from->occupied;
                to->color = from->color;
            }
        dst--;
    }
    for (; dst >= 0; dst--)
        for (int x = 0; x < w; x++) {
            getBlock(board, x, dst)->occupied = false;
            getBlock(board, x, dst)->color = dst < BUFFER_ROWS ? THEME_WELL_FADE : THEME_WELL;
        }
    for (int y = newBottom; y < fieldBottom; y++)
        for (int x = 0; x < w; x++) {
            getBlock(board, x, y)->occupied = true;
            getBlock(board, x, y)->color = THEME_ZEN_ROW;
        }
    gs->zoneLines += bank;
    // a banked lock cannot be undone: its cells have moved
    if (bank > 0) undoClear(gs);
    *cancelOut = cancel;
    return n;
}
// The sound a clear plays (W-293): a tetorisu (an I-spin one too), full
// T-spins by lines, any other spin clear (T minis, S/Z/L/J/I spins), or a
// plain single, double or triple (W-331). The gong (SFX_BIG_ATTACK) is not a
// clear sound: it plays when a combo that sent 10+ breaks (comboBreakGong).
int clearSfx(int lineCount, int spinType, int spinTier) {
    if (lineCount >= 4) return SFX_TETORISU;
    if (spinType == MinoT && spinTier != 1) {
        if (lineCount >= 3) return SFX_TSPIN_TRIPLE;
        if (lineCount == 2) return SFX_TSPIN_DOUBLE;
        if (lineCount == 1) return SFX_TSPIN_SINGLE;
    }
    if (spinType >= 0 && lineCount > 0) return SFX_TSPIN;
    if (lineCount == 3) return SFX_LINE_TRIPLE;
    if (lineCount == 2) return SFX_LINE_DOUBLE;
    return SFX_LINE;
}
int clearLines(GameState *gameState) {
    int lineCount = 0;
    Board *board = gameState->boards->leftBoard;
    int width = board->xBlocks;
    Color boardColor = THEME_WELL;
    int zenCancel = 0, zenBefore = gameState->zoneLines;
    int garbageRows = 0;   // W-331: the garbage rows among the cleared ones
    if (gameState->zoneActive) {
        garbageRows = fullGarbageRows(board, BUFFER_ROWS, board->yBlocks - gameState->zoneLines);
        lineCount = zenBankFullRows(gameState, &zenCancel);
    } else {
        for(int i = BUFFER_ROWS; i < board->yBlocks; i++) {
            if(!isLineFull(board, width, i)) continue;
            if (rowIsGarbage(board, i)) garbageRows++;
            clearLine(board, width, i, boardColor);
            if (gameState->clearFxCount >= 0 && gameState->clearFxCount < 10)
                gameState->clearFxRows[gameState->clearFxCount++] = i;
            gameState->clearFxTimer = 0.25f;
            lineCount++;
        }
    }
    if(lineCount > 0) {
        printf("\ncleared %d lines.", lineCount);
        gameState->foresightActive = false;
        gameState->foresightCellCount = 0;
        gameState->foresightLines = 0;
        bool anyOccupied = false;
        for (int x = 0; x < board->xBlocks && !anyOccupied; x++)
            for (int y = 0; y < board->yBlocks; y++)
                if (getBlock(board, x, y)->occupied) { anyOccupied = true; break; }
        bool perfectClear = !anyOccupied && gameState->piecesPlaced > 0;
        if (gameState->zoneActive) playZenBankSfx(zenBefore, gameState->zoneLines);   // W-300: the zen notes
        else playSfx((SfxId)clearSfx(lineCount, gameState->pendingSpinType, gameState->spinTier));
        if (perfectClear) playSfx(SFX_PERFECT_CLEAR);
        // W-330 back-to-back: Zen leaves the streak alone (its clears bank)
        int b2bBefore = gameState->b2b;
        bool b2bBroke = false;
        if (!gameState->zoneActive)
            gameState->b2b = b2bAfterClear(b2bBefore, lineCount, gameState->pendingSpinType >= 0,
                                           perfectClear, &b2bBroke);
        int surgeBase = b2bBroke ? surgePower(b2bBefore) : 0;
        gameState->combo++;
        if (gameState->combo > gameState->maxCombo) gameState->maxCombo = gameState->combo;
        if (gameState->combo >= 2 && !gameState->zoneActive) playComboSfx(gameState->combo);
        gameState->linesCleared += lineCount;
        gameState->lastClearGarbageRows = garbageRows;
        // 1:1 cancel: the attack first offsets pending garbage, only the rest is
        // sent. In Zen the cleared rows do the cancelling instead, one raw line
        // each: those rows vanish, the rest sink to the bottom as zen lines
        // (zenBankFullRows), sent later by the release.
        int cancel;
        int clearAttack = 0;
        int clearSent = 0;   // W-491: big_attack voice
        if (gameState->zoneActive) {
            cancel = zenCancel;
        } else {
            // W-361: the finale's multiplier is one more factor of the same product
            double finaleMult = finaleAttackMult(gameState);
            double dmgMult = gameState->damageMultiplier * finaleMult;
            if (gameState->spikeTimer > 0 && gameState->pendingSpinType == MinoT)
                dmgMult *= SPIKE_MULT;
            // All-mini: only a full T-spin is a spin for damage; S/Z/L/J/I spins
            // (and T minis) send what the plain clear sends.
            int spinKind = gameState->pendingSpinType < 0 ? SPIN_NONE
                         : gameState->pendingSpinType == MinoT && gameState->spinTier != 1 ? SPIN_FULL
                         : SPIN_MINI;
            // W-331 garbage-clear penalty: a clear that takes a garbage row
            // sends half, one more factor in the same product (base x combo or
            // the PC value, x character, x spike, x 0.5), rounded down once
            double garbageMult = garbageClearMult(garbageRows);
            int attack = attackLines(lineCount, spinKind, perfectClear, gameState->combo, dmgMult * garbageMult);
            // W-330 Surge: a broken streak of 4+ sends its surge with this clear,
            // in three segments, through the character's damage multiplier and
            // the same 1:1 cancelling (the clear's own attack cancels first)
            int surge = surgeBase > 0 ? (int)floor(surgeBase * gameState->damageMultiplier * finaleMult + 1e-9) : 0;
            int seg[SURGE_SEGMENTS], segLeft[SURGE_SEGMENTS], attackLeft = 0;
            surgeSplit(surge, seg);
            cancel = surgeCancel(attack, seg, gameState->linesToRecieve, &attackLeft, segLeft);
            int raw = attack + surge;
            int sent = raw - cancel;
            if (surgeBase > 0) {
                for (int i = 0; i < SURGE_SEGMENTS; i++) {
                    gameState->surgeRawSeg[i] = seg[i];
                    gameState->surgeSentSeg[i] = segLeft[i];
                }
                gameState->surgeClearSent = attackLeft;
                gameState->surgeSerial++;   // view/surgeFx.c launches the comets (and their sounds)
            }
            gameState->linesSent += sent;
            gameState->comboSent += raw;
            gameState->abilityCharge += raw;
            gameState->attackTotal += raw;
            clearAttack = raw;
            clearSent = sent;
            if (garbageRows > 0) {
                gameState->garbageClears++;
                gameState->garbageClearAttack += attack;
            }
            if (raw > 0) {
                gameState->attackSeq++;
                gameState->lastAttackRaw = raw;
                gameState->lastAttackSent = sent;
            }
            if (b2bBroke && surgeBase == 0 && b2bBefore >= 1) playSfx(SFX_SURGE_FIZZLE);
            else if (!b2bBroke) playSurgeChargeSfx(b2bBefore, gameState->b2b);
        }
        bool fullCancel = cancel > 0 && cancel == gameState->linesToRecieve;
        if (fullCancel) playSfx(SFX_CANCEL);
        gameState->linesToRecieve -= cancel;
        applyBufferTint(board, gameState->settings);
        const char *clearName = lineCount == 1 ? "single" : lineCount == 2 ? "double" :
                                lineCount == 3 ? "triple" : "tamaya";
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
        if (gameState->combo >= 2) {
            int len = strlen(text);
            snprintf(text + len, sizeof(text) - len, " combo x%d", gameState->combo);
        }
        if (surgeBase > 0) {
            int len = strlen(text);
            snprintf(text + len, sizeof(text) - len, " surge %d", surgeBase);
        }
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
        if (characterHasAbilities(gameState->characterId)) {
            bool tspin = gameState->pendingSpinType >= 0;
            const char *event = spellEventForClear(lineCount, tspin, gameState->spinTier == 1, perfectClear);
            // W-491: a clear sending 5+ lines swaps in the big_attack voice (the
            // callout stays); TAMAYA and perfect clear keep their own lines.
            bool ownLine = strcmp(event, "tetorisu") == 0 || strcmp(event, "perfect_clear") == 0;
            const char *voice = clearSent > BIG_ATTACK_LINES && !ownLine ? "big_attack" : NULL;
            spellYellVoice(gameState, event, voice);   // minis fall back to the tspin row
            if (fullCancel) spellYell(gameState, "full_cancel");
        }
        spawnClearBurst(gameState, lineCount, perfectClear);
        {
            ClearCallout c = clearCallout(lineCount, gameState->pendingSpinType, gameState->spinTier,
                                          perfectClear && !anyOccupied);
            snprintf(gameState->calloutPrefix, sizeof(gameState->calloutPrefix), "%s", c.prefix);
            snprintf(gameState->calloutMain, sizeof(gameState->calloutMain), "%s", c.main);
            gameState->calloutTier = c.tier;
            gameState->calloutKind = c.kind;
            gameState->calloutCombo = gameState->combo;
            gameState->calloutAge = 0.0f;
            if (c.tier > 0) spawnClearFireworks(gameState, c.tier, c.kind);
            // W-273: the best clear of the match, by what it sends
            int rank = clearRank(c, lineCount, clearAttack);
            if (rank > gameState->bestClearRank) {
                gameState->bestClearRank = rank;
                gameState->bestClearKind = c.kind;
                clearCalloutName(c, gameState->bestClearText, sizeof(gameState->bestClearText));
            }
        }
        gameState->pendingSpinType = -1;
        // the zen lines fill the field: Zen releases at once
        if (gameState->zoneActive && gameState->zoneLines >= ZONE_MAX_LINES) detonateZone(gameState);
    } else if (gameState->characterId == CHARACTER_LISA) {
        gameState->lastTSpinAnchorX = -1;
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
void logInput(GameState *gameState, FinesseInput input, bool effective, int delta) {
    if (gameState->inputLogLen >= 64) return;
    gameState->inputLog[gameState->inputLogLen] = input;
    gameState->inputLogEffective[gameState->inputLogLen] = effective ? 1 : 0;
    gameState->inputLogDelta[gameState->inputLogLen] = delta;
    gameState->inputLogLen++;
}
#define MOVE_SFX_MIN_GAP 0.04f
static bool isRotateInput(FinesseInput input) {
    return input == FINESSE_ROTATE_LEFT || input == FINESSE_ROTATE_RIGHT ||
           input == FINESSE_ROTATE_180;
}
void applyAndLogInput(GameState *gameState, void (*action)(GameState *),
                      FinesseInput input, bool logIneffective) {
    MinoSnapshot before = snapshotMino(gameState);
    action(gameState);
    bool effective = !minoUnchanged(gameState, before);
    if (effective && before.valid) {
        bool repeat = input == FINESSE_DAS_LEFT || input == FINESSE_DAS_RIGHT;
        if (isRotateInput(input)) playSfx(SFX_ROTATE);
        else if (!repeat || gameState->moveSfxGap >= MOVE_SFX_MIN_GAP) {
            playSfx(SFX_MOVE);
            gameState->moveSfxGap = 0;
        }
    }
    if (!effective && !logIneffective) return;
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
