#include "raylib.h"
#include "model/lineSends.h"
#include "view/particles.h"
#include "shared/definitions.h"
#include "model/gameState.h"
#include "shared/settings.h"
#include "view/block.h"
#include "shared/audio.h"
#include <stdlib.h>
#include <stdio.h>
#include <math.h>


void recieveLines(GameState *gameState) {
    if (gameState->linesToRecieve <= 0) return;
    // defence multiplier divides incoming garbage; round to whole lines
    int count = (int)lround(gameState->linesToRecieve / gameState->defenceMultiplier);
    if (count < 0) count = 0;
    int ignoredColumn = rand() % (gameState->settings->GridWidth);
    for(int i = 0; i < count; i++) {
        recieveLine(gameState, ignoredColumn);
    }
    printf("The ignored col: %d\n", ignoredColumn);
    playSfx(SFX_GARBAGE);
    spawnGarbagePuff(gameState); // dust where the garbage rose
    gameState->linesToRecieve = 0;
    // autolose if the garbage pushed anything into the top BUFFER_ROWS lines
    Board *board = gameState->boards->leftBoard;
    for (int x = 0; x < board->xBlocks && !gameState->dead; x++)
        for (int y = 0; y < BUFFER_ROWS; y++)
            if (getBlock(board, x, y)->occupied) { gameState->dead = true; break; }
}

void recieveLine(GameState *gameState, int ignoredColumn) {
    Board *board = gameState->boards->leftBoard;
    Settings *settings = gameState->settings;
    for(int j = 0; j < settings->GridWidth; j++) {
        for(int i = 0; i < settings->GridHeight-1; i++) {
            replaceBlockUp(board, j, i);
        }

        if(j == ignoredColumn) {
            getBlock(board, j, settings->GridHeight-1)->color = settings->BoardColor;
            getBlock(board, j, settings->GridHeight-1)->occupied = false;
        }
        else {
            getBlock(board, j, settings->GridHeight-1)->color = settings->GarbageColor;
            getBlock(board, j, settings->GridHeight-1)->occupied = true;
        }
    }
    applyBufferTint(board, settings);
}

int lineSendCalculation(GameState *gameState) {

}