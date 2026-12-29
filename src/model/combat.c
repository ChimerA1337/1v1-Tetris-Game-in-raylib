// Combat helpers (W-180): stack height and the per-frame combat timers.
#include "model/combat.h"
#include "model/board.h"
#include "view/block.h"
int stackTopRow(GameState *gameState) {
    Board *board = gameState->boards->leftBoard;
    for (int y = 0; y < board->yBlocks; y++)
        for (int x = 0; x < board->xBlocks; x++)
            if (getBlock(board, x, y)->occupied) return y;
    return board->yBlocks;
}
void tickCombat(GameState *gameState, float dt) {
    for (int i = 0; i < gameState->combatTickerCount; i++) gameState->combatTickerAge[i] += dt;
}
