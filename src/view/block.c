#include "raylib.h"
#include "view/block.h"
#include "model/board.h"
#include "model/gameState.h"
#include "model/minos.h"
#include <stdlib.h>
#include <math.h>
#include "shared/settings.h"
#include "shared/definitions.h"
#include "view/theme.h"
#include "view/ui.h"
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
// Garbage is any cell in the configured garbage colour, or a colourless one
// (an opponent on another garbage colour, or the old white default).
bool isGarbageColor(Color c, const Settings *settings) {
    if (settings != NULL && c.r == settings->GarbageColor.r && c.g == settings->GarbageColor.g &&
        c.b == settings->GarbageColor.b) return true;
    int hi = c.r > c.g ? (c.r > c.b ? c.r : c.b) : (c.g > c.b ? c.g : c.b);
    int lo = c.r < c.g ? (c.r < c.b ? c.r : c.b) : (c.g < c.b ? c.g : c.b);
    return hi - lo < 14;
}
// Soft-bevel mino: darker rim, bottom-right shade, top-left highlight, flat face.
// Translucent colours (the ghost) get an outline with a light fill instead.
void drawMinoCell(Rectangle r, Color color, Settings *settings, bool garbage) {
    float gap = r.width >= 12.0f ? 1.0f : 0.0f;
    Rectangle c = uiInset(r, gap, gap);
    if (c.width <= 0.0f || c.height <= 0.0f) return;
    float radius = c.width * 0.18f;
    if (color.a < 255) {
        Rectangle g = uiInset(c, 1.0f, 1.0f);
        DrawRectangleRounded(g, uiRoundness(g, radius), 6, ColorAlpha(color, color.a / 255.0f * 0.45f));
        DrawRectangleRoundedLinesEx(g, uiRoundness(g, radius), 6, 1.5f, color);
        return;
    }
    float rimT = settings != NULL && settings->OutlineThickness > 1.0f ? settings->OutlineThickness : 1.0f;
    if (rimT > c.width / 4.0f) rimT = c.width / 4.0f;
    DrawRectangleRounded(c, uiRoundness(c, radius), 6, themeScale(color, 0.62f));
    Rectangle in = uiInset(c, rimT, rimT);
    float inR = radius - rimT > 1.0f ? radius - rimT : 1.0f;
    DrawRectangleRounded(in, uiRoundness(in, inR), 6, themeScale(color, 0.85f));
    float bevel = c.width * 0.10f > 1.5f ? c.width * 0.10f : 1.5f;
    Rectangle hi = { in.x, in.y, in.width - bevel, in.height - bevel };
    DrawRectangleRounded(hi, uiRoundness(hi, inR), 6, themeLighten(color, 0.22f));
    Rectangle face = { in.x + bevel * 0.6f, in.y + bevel * 0.6f, in.width - bevel * 1.6f, in.height - bevel * 1.6f };
    DrawRectangleRounded(face, uiRoundness(face, inR), 6, color);
    if (garbage) {
        float t = c.width * 0.09f > 1.5f ? c.width * 0.09f : 1.5f;
        DrawLineEx((Vector2){ face.x + face.width * 0.18f, face.y + face.height * 0.82f },
                   (Vector2){ face.x + face.width * 0.82f, face.y + face.height * 0.18f },
                   t, themeScale(color, 0.70f));
    }
}
void drawCellFx(Rectangle r, Color color, Settings *settings) {
    drawMinoCell(r, color, settings, false);
}
void drawBlock(Block *block, Settings *settings) {
    drawMinoCell(block->rect, block->color, settings, block->occupied && isGarbageColor(block->color, settings));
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
