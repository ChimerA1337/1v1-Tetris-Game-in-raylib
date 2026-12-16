#include "model/abilities.h"
#include "model/foresight.h"
#include "model/tetorisuLogic.h"
#include "model/minos.h"
#include "model/board.h"
#include "view/block.h"
#include "shared/characters.h"
#include "shared/definitions.h"
#include "shared/audio.h"
#include "shared/spells.h"
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
static Mino *spawnMinoOfType(Board *board, int type) {
    switch (type) {
        case MinoI: return spawnI(board);
        case MinoO: return spawnO(board);
        case MinoT: return spawnT(board);
        case MinoL: return spawnL(board);
        case MinoJ: return spawnJ(board);
        case MinoS: return spawnS(board);
        case MinoZ: return spawnZ(board);
        default:    return spawnT(board);
    }
}
static void commitTheoryFx(GameState *gameState) {
    gameState->theoryFxActive = false;
    int lastType = -1;
    int lastCells[4][2] = {{0}};
    for (int i = 0; i < gameState->theoryFxCount; i++) {
        Board *board = gameState->theoryFxBoard[i] == 0 ? gameState->boards->leftBoard
                                                         : gameState->boards->rightBoard;
        Color color = getMinoColor(gameState->settings, gameState->theoryFxType[i]);
        int cells[4][2];
        for (int c = 0; c < 4; c++) {
            cells[c][0] = gameState->theoryFxAnchorX[i] + gameState->theoryFxOffs[i][c][0];
            cells[c][1] = gameState->theoryFxRestY[i] + gameState->theoryFxOffs[i][c][1];
            if (cells[c][0] < 0 || cells[c][0] >= board->xBlocks ||
                cells[c][1] < 0 || cells[c][1] >= board->yBlocks) continue;
            Block *b = getBlock(board, cells[c][0], cells[c][1]);
            b->occupied = true;
            b->color = color;
        }
        if (gameState->theoryFxBoard[i] == 0) {
            lastType = gameState->theoryFxType[i];
            for (int c = 0; c < 4; c++) {
                lastCells[c][0] = cells[c][0];
                lastCells[c][1] = cells[c][1];
            }
        }
    }
    gameState->theoryFxCount = 0;
    if (lastType >= 0) {
        gameState->hasLastPlaced = true;
        gameState->lastPlacedType = lastType;
        for (int c = 0; c < 4; c++) {
            gameState->lastPlacedCells[c][0] = lastCells[c][0];
            gameState->lastPlacedCells[c][1] = lastCells[c][1];
        }
    }
}
void tickCharacterAbilities(GameState *gameState, float dt) {
    if (gameState->lockFxActive) {
        gameState->lockFxTimer -= dt;
        if (gameState->lockFxTimer <= 0) gameState->lockFxActive = false;
    }
    if (gameState->clearFxTimer > 0) {
        gameState->clearFxTimer -= dt;
        if (gameState->clearFxTimer <= 0) { gameState->clearFxTimer = 0; gameState->clearFxCount = 0; }
    }
    if (gameState->holdFxTimer > 0) {
        gameState->holdFxTimer -= dt;
        if (gameState->holdFxTimer < 0) gameState->holdFxTimer = 0;
    }
    if (gameState->theoryFxActive) {
        gameState->theoryFxTimer -= dt;
        if (gameState->theoryFxTimer <= 0) commitTheoryFx(gameState);
    }
    if (gameState->undoFxActive) {
        gameState->undoFxTimer -= dt;
        if (gameState->undoFxTimer <= 0) gameState->undoFxActive = false;
    }
    if (gameState->zenFlashTimer > 0) {
        gameState->zenFlashTimer -= dt;
        if (gameState->zenFlashTimer < 0) gameState->zenFlashTimer = 0;
    }
    if (gameState->characterId == CHARACTER_LISA) {
        if (gameState->cooldownA > 0) { gameState->cooldownA -= dt; if (gameState->cooldownA < 0) gameState->cooldownA = 0; }
        if (gameState->cooldownS > 0) { gameState->cooldownS -= dt; if (gameState->cooldownS < 0) gameState->cooldownS = 0; }
        if (gameState->cooldownD > 0) { gameState->cooldownD -= dt; if (gameState->cooldownD < 0) gameState->cooldownD = 0; }
        if (gameState->spikeTimer > 0) { gameState->spikeTimer -= dt; if (gameState->spikeTimer < 0) gameState->spikeTimer = 0; }
        return;
    }
    if (gameState->characterId != CHARACTER_JIAWEI) return;
    gameState->zenTimer += dt;
    while (gameState->zenTimer >= ZEN_PASSIVE_INTERVAL) {
        gameState->zenTimer -= ZEN_PASSIVE_INTERVAL;
        gameState->damageMultiplier += ZEN_PASSIVE_BONUS;
        gameState->defenceMultiplier += ZEN_PASSIVE_BONUS;
    }
    if (gameState->undoCooldown > 0) {
        gameState->undoCooldown -= dt;
        if (gameState->undoCooldown < 0) gameState->undoCooldown = 0;
    }
    if (gameState->zoneActive) {
        gameState->zoneTimer -= dt;
        if (gameState->zoneTimer <= 0) detonateZone(gameState);
    }
}
bool tryUndo(GameState *gameState) {
    if (gameState->characterId != CHARACTER_JIAWEI) return false;
    if (!gameState->hasLastPlaced || gameState->undoCooldown > 0) return false;
    Board *board = gameState->boards->leftBoard;
    for (int i = 0; i < 4; i++) {
        int x = gameState->lastPlacedCells[i][0];
        int y = gameState->lastPlacedCells[i][1];
        if (x >= 0 && x < board->xBlocks && y >= 0 && y < board->yBlocks) {
            Block *b = getBlock(board, x, y);
            b->occupied = false;
            b->color = (y < BUFFER_ROWS) ? gameState->settings->TopRowsColor
                                         : gameState->settings->BoardColor;
        }
    }
    gameState->undoFxActive = true;
    gameState->undoFxTimer = UNDO_FX_DURATION;
    for (int i = 0; i < 4; i++) {
        gameState->undoFxCells[i][0] = gameState->lastPlacedCells[i][0];
        gameState->undoFxCells[i][1] = gameState->lastPlacedCells[i][1];
    }
    if (gameState->mino != NULL) freeMino(gameState->mino);
    gameState->mino = spawnMinoOfType(board, gameState->lastPlacedType);
    gameState->mino->color = getMinoColor(gameState->settings, gameState->mino->minoType);
    if (gameState->ghostMino != NULL) {
        copyMinoPosition(gameState->mino, gameState->ghostMino);
        softDropGhost(gameState);
    }
    gameState->undoCooldown = UNDO_COOLDOWN;
    gameState->hasLastPlaced = false;
    beginMinoTracking(gameState);
    setActionText(gameState, "undo");
    playSfx(SFX_UNDO);
    return true;
}
void detonateZone(GameState *gameState) {
    if (!gameState->zoneActive) return;
    gameState->zoneActive = false;
    int lines = gameState->zoneLines;
    gameState->zoneLines = 0;
    gameState->zoneTimer = 0;
    Board *board = gameState->boards->leftBoard;
    int width = gameState->settings->GridWidth;
    Color boardColor = gameState->settings->BoardColor;
    for (int r = 0; r < gameState->zoneRestRowCount; r++)
        clearLine(board, width, gameState->zoneRestRows[r], boardColor);
    gameState->zoneRestRowCount = 0;
    if (lines <= 0) return;
    int sent = (int)lround(lines * gameState->damageMultiplier);
    gameState->linesSent += sent;
    gameState->abilityCharge += sent;
    const char *clearName = lines == 1 ? "single" : lines == 2 ? "double" :
                            lines == 3 ? "triple" : lines == 4 ? "tetorisu" : "zen burst";
    char text[48];
    if (lines > 4) snprintf(text, sizeof(text), "%s x%d", clearName, lines);
    else snprintf(text, sizeof(text), "zen %s", clearName);
    setActionText(gameState, text);
    playSfx(SFX_ZEN_SHATTER);
    spellYell(gameState, "ult");
}
bool tryZen(GameState *gameState) {
    if (gameState->characterId != CHARACTER_JIAWEI) return false;
    if (gameState->zoneActive) {
        detonateZone(gameState);
        return true;
    }
    if (gameState->abilityCharge < ZEN_COST) return false;
    gameState->abilityCharge -= ZEN_COST;
    gameState->zoneActive = true;
    gameState->zoneTimer = ZONE_DURATION;
    gameState->zoneLines = 0;
    gameState->zoneRestRowCount = 0;
    gameState->zenFlashTimer = ZEN_FLASH_DURATION;
    setActionText(gameState, "zen");
    playSfx(SFX_ZEN_START);
    return true;
}
static void computeRandomPiece(Board *board, int *typeOut, int *anchorXOut,
                               int *restYOut, int offsOut[4][2]) {
    int type = rand() % 7;
    Mino *mino = spawnMinoOfType(board, type);
    int width = board->xBlocks;
    int range = width - 3;
    moveMinoX(mino, (range > 0 ? rand() % range : 0) - mino->anchor->x);
    while (mino->anchor->x < 0 || mino->block1->x < 0 || mino->block2->x < 0 || mino->block3->x < 0)
        moveMinoX(mino, 1);
    while (mino->anchor->x >= width || mino->block1->x >= width ||
           mino->block2->x >= width || mino->block3->x >= width)
        moveMinoX(mino, -1);
    for (;;) {
        moveMinoY(mino, 1);
        Block *cells[4] = { mino->anchor, mino->block1, mino->block2, mino->block3 };
        bool bad = false;
        for (int i = 0; i < 4; i++)
            if (cells[i]->y >= board->yBlocks || getBlock(board, cells[i]->x, cells[i]->y)->occupied)
                bad = true;
        if (bad) { moveMinoY(mino, -1); break; }
    }
    Block *cells[4] = { mino->anchor, mino->block1, mino->block2, mino->block3 };
    *typeOut = type;
    *anchorXOut = mino->anchor->x;
    *restYOut = mino->anchor->y;
    for (int i = 0; i < 4; i++) {
        offsOut[i][0] = cells[i]->x - mino->anchor->x;
        offsOut[i][1] = cells[i]->y - mino->anchor->y;
    }
    freeMino(mino);
}
static void setupTheoryPiece(GameState *gameState, int boardIdx) {
    if (gameState->theoryFxCount >= 6) return;
    Board *board = boardIdx == 0 ? gameState->boards->leftBoard : gameState->boards->rightBoard;
    for (int p = 0; p < gameState->theoryFxCount; p++) {
        if (gameState->theoryFxBoard[p] != boardIdx) continue;
        for (int c = 0; c < 4; c++) {
            int x = gameState->theoryFxAnchorX[p] + gameState->theoryFxOffs[p][c][0];
            int y = gameState->theoryFxRestY[p] + gameState->theoryFxOffs[p][c][1];
            if (x >= 0 && x < board->xBlocks && y >= 0 && y < board->yBlocks)
                getBlock(board, x, y)->occupied = true;
        }
    }
    int i = gameState->theoryFxCount++;
    gameState->theoryFxBoard[i] = boardIdx;
    computeRandomPiece(board, &gameState->theoryFxType[i], &gameState->theoryFxAnchorX[i],
                       &gameState->theoryFxRestY[i], gameState->theoryFxOffs[i]);
    for (int p = 0; p < i; p++) {
        if (gameState->theoryFxBoard[p] != boardIdx) continue;
        for (int c = 0; c < 4; c++) {
            int x = gameState->theoryFxAnchorX[p] + gameState->theoryFxOffs[p][c][0];
            int y = gameState->theoryFxRestY[p] + gameState->theoryFxOffs[p][c][1];
            if (x >= 0 && x < board->xBlocks && y >= 0 && y < board->yBlocks)
                getBlock(board, x, y)->occupied = false;
        }
    }
    gameState->theoryFxActive = true;
    gameState->theoryFxTimer = THEORY_FX_DURATION;
}
void applyForgetTheTheory(GameState *gameState) {
    if (gameState->characterId != CHARACTER_JIAWEI) return;
    for (int i = 0; i < FORGET_THEORY_PIECES; i++)
        setupTheoryPiece(gameState, 0);
}
static void storeForesightOutline(GameState *gameState, const ForesightSolution *sol) {
    bool seen[10][24];
    int count = 0;
    memset(seen, 0, sizeof(seen));
    for (int p = 0; p < sol->depth; p++)
        for (int c = 0; c < 4; c++) {
            int x = sol->cells[p][c][0];
            int y = sol->cells[p][c][1];
            if (x < 0 || x >= gameState->boards->leftBoard->xBlocks) continue;
            if (y < 0 || y >= gameState->boards->leftBoard->yBlocks) continue;
            if (!seen[x][y]) {
                seen[x][y] = true;
                gameState->foresightCells[count][0] = x;
                gameState->foresightCells[count][1] = y;
                gameState->foresightCells[count][2] = sol->types[p];
                count++;
            }
        }
    for (int i = 0; i < count; i++)
        for (int j = i + 1; j < count; j++) {
            int ai = gameState->foresightCells[i][1] * 10 + gameState->foresightCells[i][0];
            int aj = gameState->foresightCells[j][1] * 10 + gameState->foresightCells[j][0];
            if (aj < ai) {
                int tx = gameState->foresightCells[i][0], ty = gameState->foresightCells[i][1];
                int tt = gameState->foresightCells[i][2];
                gameState->foresightCells[i][0] = gameState->foresightCells[j][0];
                gameState->foresightCells[i][1] = gameState->foresightCells[j][1];
                gameState->foresightCells[i][2] = gameState->foresightCells[j][2];
                gameState->foresightCells[j][0] = tx;
                gameState->foresightCells[j][1] = ty;
                gameState->foresightCells[j][2] = tt;
            }
        }
    gameState->foresightCellCount = count;
    gameState->foresightLines = sol->lines;
    gameState->foresightActive = true;
}
static bool tryForesight(GameState *gameState) {
    if (gameState->cooldownA > 0 || gameState->abilityCharge < FORESIGHT_COST) return false;
    ForesightSolution sol;
    if (!foresightSearch(gameState, &sol)) {
        setActionText(gameState, "no t-spin in sight");
        playSfx(SFX_PARRY_WHIFF);
        return false;
    }
    gameState->abilityCharge -= FORESIGHT_COST;
    gameState->cooldownA = FORESIGHT_COOLDOWN;
    storeForesightOutline(gameState, &sol);
    setActionText(gameState, "foresight");
    playSfx(SFX_TSPIN);
    return true;
}
static bool trySpike(GameState *gameState) {
    if (gameState->cooldownS > 0 || gameState->abilityCharge < SPIKE_COST) return false;
    gameState->spikeTimer = SPIKE_DURATION;
    gameState->abilityCharge -= SPIKE_COST;
    gameState->cooldownS = SPIKE_COOLDOWN;
    setActionText(gameState, "spike");
    return true;
}
static bool tryCleanStack(GameState *gameState) {
    if (gameState->cooldownD > 0 || gameState->abilityCharge < CLEANSTACK_COST) return false;
    Board *board = gameState->boards->leftBoard;
    for (int x = 0; x < board->xBlocks; x++)
        for (int y = 0; y < board->yBlocks; y++) {
            Block *b = getBlock(board, x, y);
            b->occupied = false;
            b->color = (y < BUFFER_ROWS) ? gameState->settings->TopRowsColor
                                         : gameState->settings->BoardColor;
        }
    freeBags(gameState->bags);
    gameState->bags = createBagsDoubleT(gameState->doubleTBag);
    forceFirstMino(gameState->bags, I_MINO);
    if (gameState->mino != NULL) freeMino(gameState->mino);
    gameState->hasLastPlaced = false;
    spawnMinoNoDelete(gameState);
    if (gameState->ghostMino != NULL) {
        copyMinoPosition(gameState->mino, gameState->ghostMino);
        softDropGhost(gameState);
    }
    gameState->abilityCharge -= CLEANSTACK_COST;
    gameState->cooldownD = CLEANSTACK_COOLDOWN;
    setActionText(gameState, "clean stacking");
    playSfx(SFX_TETORISU);
    spellYell(gameState, "ult");
    return true;
}
bool tryAbility(GameState *gameState, int slot) {
    bool ok = false;
    if (gameState->characterId == CHARACTER_JIAWEI) {
        if (slot == 0) ok = tryUndo(gameState);
        else if (slot == 2) ok = tryZen(gameState);
    } else if (gameState->characterId == CHARACTER_LISA) {
        if (slot == 0) ok = tryForesight(gameState);
        else if (slot == 1) ok = trySpike(gameState);
        else if (slot == 2) ok = tryCleanStack(gameState);
    }
    if (ok && slot != 2) spellYell(gameState, "ability");
    return ok;
}
