#include "model/abilities.h"
#include "model/tetrisLogic.h"
#include "model/minos.h"
#include "model/board.h"
#include "view/block.h"
#include "shared/characters.h"
#include "shared/definitions.h"
#include "shared/audio.h"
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

// Commits the theory pieces to their boards once the drop-in animation ends,
// and makes the last one undoable (so Undo can remove it at game start).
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
        if (gameState->theoryFxBoard[i] == 0) { // player's board: last piece is undoable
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
    // render-side graphics fx timers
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
    // Zen State (passive): every 30 s, attack and defence +0.05
    gameState->zenTimer += dt;
    while (gameState->zenTimer >= ZEN_PASSIVE_INTERVAL) {
        gameState->zenTimer -= ZEN_PASSIVE_INTERVAL;
        gameState->damageMultiplier += ZEN_PASSIVE_BONUS;
        gameState->defenceMultiplier += ZEN_PASSIVE_BONUS;
    }
    // Undo cooldown ticks down
    if (gameState->undoCooldown > 0) {
        gameState->undoCooldown -= dt;
        if (gameState->undoCooldown < 0) gameState->undoCooldown = 0;
    }
    // Zen zone (ultimate): counts down; detonates when it ends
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
    // fanfare: the removed cells blink white and ease out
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
    gameState->undoCooldown = UNDO_COOLDOWN; // free, but on a cooldown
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
    // the resting rows finally clear (top-down, like a normal multi-clear)
    Board *board = gameState->boards->leftBoard;
    int width = gameState->settings->GridWidth;
    Color boardColor = gameState->settings->BoardColor;
    for (int r = 0; r < gameState->zoneRestRowCount; r++)
        clearLine(board, width, gameState->zoneRestRows[r], boardColor);
    gameState->zoneRestRowCount = 0;
    if (lines <= 0) return;
    // all stored lines go out at once, scaled by the damage multiplier
    int sent = (int)lround(lines * gameState->damageMultiplier);
    gameState->linesSent += sent;
    gameState->abilityCharge += sent; // charge = attack actually sent
    const char *clearName = lines == 1 ? "single" : lines == 2 ? "double" :
                            lines == 3 ? "triple" : lines == 4 ? "tetorisu" : "zen burst";
    char text[48];
    if (lines > 4) snprintf(text, sizeof(text), "%s x%d", clearName, lines);
    else snprintf(text, sizeof(text), "zen %s", clearName);
    setActionText(gameState, text);
    playSfx(SFX_ZEN_SHATTER); // glass shattering on detonation
}

bool tryZen(GameState *gameState) {
    if (gameState->characterId != CHARACTER_JIAWEI) return false;
    if (gameState->zoneActive) { // reactivation detonates the zone
        detonateZone(gameState);
        return true;
    }
    if (gameState->abilityCharge < ZEN_COST) return false;
    gameState->abilityCharge -= ZEN_COST;
    gameState->zoneActive = true;
    gameState->zoneTimer = ZONE_DURATION;
    gameState->zoneLines = 0;
    gameState->zoneRestRowCount = 0;
    gameState->zenFlashTimer = ZEN_FLASH_DURATION; // all pieces flash white briefly
    setActionText(gameState, "zen");
    playSfx(SFX_ZEN_START);
    return true;
}

// Compute one random mino's rest position (random type, random column,
// dropped to the floor) without committing it to the board yet.
static void computeRandomPiece(Board *board, int *typeOut, int *anchorXOut,
                               int *restYOut, int offsOut[4][2]) {
    int type = rand() % 7;
    Mino *mino = spawnMinoOfType(board, type);
    int width = board->xBlocks;
    moveMinoX(mino, (rand() % (width - 3)) - mino->anchor->x); // random column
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
    // temporarily mark already-queued pieces as occupied so the new piece
    // stacks on top of them instead of overlapping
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
    // the opponent's three pieces drop in too (bot board, or right board in MP)
    GameState *opponent = gameState->botState;
    if (opponent != NULL) {
        for (int i = 0; i < FORGET_THEORY_PIECES; i++)
            setupTheoryPiece(opponent, 0);
    } else {
        for (int i = 0; i < FORGET_THEORY_PIECES; i++)
            setupTheoryPiece(gameState, 1);
    }
}

// --- Lisa ---

// Ability 1 (A): swap the active piece for a T. When that T is placed, the
// stored piece comes back as the next spawn. The swapped T cannot be held.
static bool tryTPiece(GameState *gameState) {
    if (gameState->cooldownA > 0 || gameState->abilityCharge < TPIECE_COST) return false;
    if (gameState->mino == NULL || gameState->tSwapActive) return false;
    gameState->tSwapStoredType = gameState->mino->minoType;
    freeMino(gameState->mino);
    gameState->mino = spawnT(gameState->boards->leftBoard);
    gameState->mino->color = getMinoColor(gameState->settings, MinoT);
    if (gameState->ghostMino != NULL) {
        copyMinoPosition(gameState->mino, gameState->ghostMino);
        softDropGhost(gameState);
    }
    gameState->tSwapActive = true;
    gameState->abilityCharge -= TPIECE_COST;
    gameState->cooldownA = TPIECE_COOLDOWN;
    beginMinoTracking(gameState);
    setActionText(gameState, "t-piece");
    return true;
}

// Ability 2 (S): 1.5x attack on t-spin clears for SPIKE_DURATION seconds.
static bool trySpike(GameState *gameState) {
    if (gameState->cooldownS > 0 || gameState->abilityCharge < SPIKE_COST) return false;
    gameState->spikeTimer = SPIKE_DURATION;
    gameState->abilityCharge -= SPIKE_COST;
    gameState->cooldownS = SPIKE_COOLDOWN;
    setActionText(gameState, "spike");
    return true;
}

// Ultimate (D): reset board and randomizer completely; the new bag's first
// piece is an I.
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
    gameState->tSwapActive = false;
    gameState->pendingStoredType = -1;
    gameState->hasLastPlaced = false;
    spawnMinoNoDelete(gameState);
    if (gameState->ghostMino != NULL) {
        copyMinoPosition(gameState->mino, gameState->ghostMino);
        softDropGhost(gameState);
    }
    gameState->abilityCharge -= CLEANSTACK_COST;
    gameState->cooldownD = CLEANSTACK_COOLDOWN;
    setActionText(gameState, "clean stacking");
    playSfx(SFX_TETRIS);
    return true;
}

// Ability dispatch: slot 0 = A, 1 = S, 2 = D (ultimate).
bool tryAbility(GameState *gameState, int slot) {
    if (gameState->characterId == CHARACTER_JIAWEI) {
        if (slot == 0) return tryUndo(gameState);
        if (slot == 2) return tryZen(gameState);
        return false; // slot 1 is Jiawei's passive
    }
    if (gameState->characterId == CHARACTER_LISA) {
        if (slot == 0) return tryTPiece(gameState);
        if (slot == 1) return trySpike(gameState);
        if (slot == 2) return tryCleanStack(gameState);
    }
    return false;
}
