#include "raylib.h"
#include "view/theme.h"
#include "model/lineSends.h"
#include "model/tetorisuLogic.h"
#include "model/minos.h"
#include "model/combat.h"
#include "model/surge.h"
#include "view/particles.h"
#include "shared/definitions.h"
#include "model/gameState.h"
#include "shared/settings.h"
#include "view/block.h"
#include "shared/audio.h"
#include "shared/spells.h"
#include <stdlib.h>
#include <stdio.h>
#include <math.h>
void recieveLines(GameState *gameState) {
    if (gameState->linesToRecieve <= 0) return;
    float def = gameState->defenceMultiplier;
    if (def < 0.01f) def = 0.01f;
    // W-330: one hole column per packet, oldest first (normal attacks share
    // a packet; each surge segment is its own)
    garbageSyncPackets(gameState);
    int total = 0;
    for (int p = 0; p < gameState->garbagePacketCount; p++) {
        int count = (int)lround(gameState->garbagePacket[p] / def);
        if (count < 0) count = 0;
        if (count > 512 - total) count = 512 - total;
        int ignoredColumn = rand() % gameState->boards->leftBoard->xBlocks;
        for(int i = 0; i < count; i++) {
            recieveLine(gameState, ignoredColumn);
        }
        total += count;
    }
    gameState->garbagePacketCount = 0;
    if (total > 0) {   // W-390: the hurt cut-in fires on this, not on the queueing
        gameState->garbageLandSerial++;
        gameState->garbageLandLines = total;
        // W-491: voice-only hurt line, at most one per HURT_VOICE_COOLDOWN
        if (gameState->hurtVoiceTimer <= 0 && spellVoiceLine(gameState, "hurt"))
            gameState->hurtVoiceTimer = HURT_VOICE_COOLDOWN;
    }
    liftActiveMino(gameState, total);
    playSfx(SFX_GARBAGE);
    spawnGarbagePuff(gameState);
    gameState->boards->leftBoard->pushAnim = GARBAGE_PUSH_DURATION;
    gameState->linesToRecieve = 0;
    undoClear(gameState);   // W-350: landed garbage cannot be undone
    Board *board = gameState->boards->leftBoard;
    for (int x = 0; x < board->xBlocks && !gameState->dead; x++)
        for (int y = 0; y < BUFFER_ROWS; y++)
            if (getBlock(board, x, y)->occupied) { gameState->dead = true; break; }
}
void liftActiveMino(GameState *gameState, int rows) {
    Mino *m = gameState->mino;
    if (m == NULL || rows <= 0) return;
    int top = m->anchor->y;
    if (m->block1->y < top) top = m->block1->y;
    if (m->block2->y < top) top = m->block2->y;
    if (m->block3->y < top) top = m->block3->y;
    if (rows > top) rows = top;   // never above row 0
    if (rows > 0) moveMinoY(m, -rows);
    if (gameState->ghostMino != NULL) {
        copyMinoPosition(m, gameState->ghostMino);
        softDropGhost(gameState);
    }
}
void recieveLine(GameState *gameState, int ignoredColumn) {
    Board *board = gameState->boards->leftBoard;
    Settings *settings = gameState->settings;
    int w = board->xBlocks, h = board->yBlocks;
    // W-300: during Zen the garbage rises from above the zen lines, which stay
    // at the bottom
    int row = h - 1 - (gameState->zoneActive ? gameState->zoneLines : 0);
    if (row < 0) row = 0;
    for(int j = 0; j < w; j++) {
        for(int i = 0; i < row; i++) {
            replaceBlockUp(board, j, i);
        }
        if(j == ignoredColumn) {
            getBlock(board, j, row)->color = THEME_WELL;
            getBlock(board, j, row)->occupied = false;
        }
        else {
            getBlock(board, j, row)->color = THEME_GARBAGE;
            getBlock(board, j, row)->occupied = true;
        }
    }
    applyBufferTint(board, settings);
}
