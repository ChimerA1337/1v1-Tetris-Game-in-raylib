#include "raylib.h"
#include "view/block.h"
#include "model/board.h"
#include "model/gameState.h"
#include "model/minos.h"
#include <stdlib.h>
#include <math.h>
#include "shared/settings.h"
#include "shared/definitions.h"
Block createBlock(Settings *settings, int i, int j) {
    Block block;
    block.x = i;
    block.y = j;
    block.rect.x = settings->BlockSize * block.x + settings->StartX;
    block.rect.y = settings->BlockSize * block.y + settings->StartY;
    block.rect.width = settings->BlockSize;
    block.rect.height = settings->BlockSize;
    block.color = (j < BUFFER_ROWS) ? settings->TopRowsColor : settings->BoardColor;
    block.occupied = false;
    return block;
}
Block createBlockRight(Settings *settings, int i, int j) {
    Block block;
    block.x = i;
    block.y = j;
    block.rect.x = settings->BlockSize * block.x + settings->StartX+800;
    block.rect.y = settings->BlockSize * block.y + settings->StartY;
    block.rect.width = settings->BlockSize;
    block.rect.height = settings->BlockSize;
    block.color = (j < BUFFER_ROWS) ? settings->TopRowsColor : settings->BoardColor;
    block.occupied = false;
    return block;
}
Block *getBlock(Board *board, int x, int y) {
    return &board->blocks[x + y * board->xBlocks];
}
Block *copyBlock(Board *board, int x, int y) {
    Block block = board->blocks[x + y * board->xBlocks];
    Block *returnBlock = malloc(sizeof(Block));
    *returnBlock = block;
    return returnBlock;
}
void replaceBlockDown(Board *board, int x, int y) {
    Block *block = &board->blocks[x + y * board->xBlocks];
    block->color = board->blocks[x + (y-1) * board->xBlocks].color;
    block->occupied = board->blocks[x + (y-1) * board->xBlocks].occupied;
}
void replaceBlockUp(Board *board, int x, int y) {
    Block *block = &board->blocks[x + y * board->xBlocks];
    block->color = board->blocks[x + (y+1) * board->xBlocks].color;
    block->occupied = board->blocks[x + (y+1) * board->xBlocks].occupied;
}
Block *copyBlockFromBlock(Block *block) {
    Block *returnBlock = malloc(sizeof(Block));
    *returnBlock = *block;
    return returnBlock;
}
void freeBlock(Block *block) {
    free(block);
}
void drawZoneOverlay(Board *board, Settings *settings) {
    Color zen = (Color){ 245, 242, 230, 255 };
    for (int i = 0; i < board->xBlocks; i++)
        for (int j = 0; j < board->yBlocks; j++) {
            Block *b = getBlock(board, i, j);
            if (b->occupied) {
                DrawRectangleRec(b->rect, zen);
                DrawRectangleLinesEx(b->rect, 2, BLACK);
            }
        }
    (void)settings;
}
void drawCellFx(Rectangle r, Color color, Settings *settings) {
    float t = settings->OutlineThickness;
    DrawRectangleRounded(r, 0.15f, 4, color);
    DrawRectangleRoundedLinesEx(r, 0.15f, 4, t, settings->OutlineColor);
    Color hi = { 255, 255, 255, 45 };
    Color lo = { 0, 0, 0, 70 };
    float i = t + 1.0f;
    DrawLineEx((Vector2){ r.x + i, r.y + i }, (Vector2){ r.x + r.width - i, r.y + i }, 1.5f, hi);
    DrawLineEx((Vector2){ r.x + i, r.y + i }, (Vector2){ r.x + i, r.y + r.height - i }, 1.5f, hi);
    DrawLineEx((Vector2){ r.x + i, r.y + r.height - i }, (Vector2){ r.x + r.width - i, r.y + r.height - i }, 1.5f, lo);
    DrawLineEx((Vector2){ r.x + r.width - i, r.y + i }, (Vector2){ r.x + r.width - i, r.y + r.height - i }, 1.5f, lo);
}
void drawBlock(Block *block, Settings *settings) {
    drawCellFx(block->rect, block->color, settings);
}
void drawForesightOutline(GameState *gameState) {
    if (!gameState->foresightActive || gameState->foresightCellCount <= 0) return;
    Board *board = gameState->boards->leftBoard;
    Settings *settings = gameState->settings;
    float pulse = 0.6f + 0.4f * sinf((float)GetTime() * 6.0f);
    Color rim = { 235, 210, 255, (unsigned char)(200 * pulse + 55) };
    for (int i = 0; i < gameState->foresightCellCount; i++) {
        int x = gameState->foresightCells[i][0];
        int y = gameState->foresightCells[i][1];
        int type = gameState->foresightCells[i][2];
        if (x < 0 || x >= board->xBlocks || y < 0 || y >= board->yBlocks) continue;
        if (type < MinoI || type > MinoZ) type = MinoT;
        Color base = getMinoColor(settings, (MinoType)type);
        Color fill = { base.r, base.g, base.b, (unsigned char)(110 * pulse + 60) };
        Rectangle r = getBlock(board, x, y)->rect;
        float inset = 2.0f + 1.5f * pulse;
        Rectangle inner = { r.x + inset, r.y + inset, r.width - 2 * inset, r.height - 2 * inset };
        DrawRectangleRounded(inner, 0.2f, 4, fill);
        DrawRectangleRoundedLinesEx(inner, 0.2f, 4, 2.0f, rim);
    }
}
void correctBlockPos(Board *board, Block *block, int blockSize) {
    block->rect.x = blockSize * block->x + board->startX;
    block->rect.y = blockSize * block->y + board->startY;
}
