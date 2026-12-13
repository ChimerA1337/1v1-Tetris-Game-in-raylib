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

void tickCharacterAbilities(GameState *gameState, float dt) {
    if (gameState->undoFxActive) {
        gameState->undoFxTimer -= dt;
        if (gameState->undoFxTimer <= 0) gameState->undoFxActive = false;
    }
    if (gameState->zenFlashTimer > 0) {
        gameState->zenFlashTimer -= dt;
        if (gameState->zenFlashTimer < 0) gameState->zenFlashTimer = 0;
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

// Drop one random mino at a random column (used by Forget the Theory).
static void placeRandomMino(Board *board, Settings *settings) {
    int type = rand() % 7;
    Mino *mino = spawnMinoOfType(board, type);
    mino->color = getMinoColor(settings, mino->minoType);
    int width = board->xBlocks;
    moveMinoX(mino, (rand() % (width - 3)) - mino->anchor->x + 3 - 3); // random column
    // settle: move left/right into a fully in-bounds spot, then drop to the floor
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
    for (int i = 0; i < 4; i++) {
        Block *b = getBlock(board, cells[i]->x, cells[i]->y);
        b->occupied = true;
        b->color = mino->color;
    }
    freeMino(mino);
}

void applyForgetTheTheory(GameState *gameState) {
    if (gameState->characterId != CHARACTER_JIAWEI) return;
    for (int i = 0; i < FORGET_THEORY_PIECES; i++)
        placeRandomMino(gameState->boards->leftBoard, gameState->settings);
    // the opponent places three as well
    GameState *opponent = gameState->botState != NULL ? gameState->botState : NULL;
    Board *right = opponent != NULL ? opponent->boards->leftBoard : gameState->boards->rightBoard;
    Settings *s = opponent != NULL ? opponent->settings : gameState->settings;
    for (int i = 0; i < FORGET_THEORY_PIECES; i++)
        placeRandomMino(right, s);
}
