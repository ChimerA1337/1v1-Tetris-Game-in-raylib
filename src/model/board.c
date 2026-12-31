#include "raylib.h"
#include "view/theme.h"
#include "view/block.h"
#include "model/board.h"
#include "view/roundEnd.h"
#include <stdlib.h>
#include "shared/settings.h"
#include "shared/definitions.h"
#include "view/ui.h"
#include "view/zenFx.h"
#include "view/charArt.h"
#include <math.h>
Board *createBoard(Settings *settings) {
    Block *blocks = malloc(sizeof(Block) * settings->GridWidth * settings->GridHeight);
    Board *board = malloc(sizeof(Board));
    board->xBlocks = settings->GridWidth;
    board->yBlocks = settings->GridHeight;
    board->startX = settings->StartX;
    board->startY = settings->StartY;
    board->pushAnim = 0;
    board->character = 0;
    board->blocks = blocks;
    Block *block;
    for(int i = 0; i < settings->GridWidth; i++) {
        for (int j = 0; j < settings->GridHeight; j++) {
            block = getBlock(board, i, j);
            *block = createBlock(settings, i, j);
        }
    }
    return board;
}
Board *createRightBoard(Settings *settings) {
    Block *blocks = malloc(sizeof(Block) * settings->GridWidth * settings->GridHeight);
    Board *board = malloc(sizeof(Board));
    board->xBlocks = settings->GridWidth;
    board->yBlocks = settings->GridHeight;
    board->startX = settings->StartX+800;
    board->startY = settings->StartY;
    board->pushAnim = 0;
    board->character = 0;
    board->blocks = blocks;
    Block *block;
    for(int i = 0; i < settings->GridWidth; i++) {
        for (int j = 0; j < settings->GridHeight; j++) {
            block = getBlock(board, i, j);
            *block = createBlockRight(settings, i, j);
        }
    }
    return board;
}
Boards *createBoards(Settings *settings) {
    Boards *boards = malloc(sizeof(Boards));
    boards->leftBoard = createBoard(settings);
    boards->rightBoard = createRightBoard(settings);
    return boards;
}
void freeBoard(Board *board) {
    free(board->blocks);
    free(board);
}
void freeBoards(Boards *boards) {
    freeBoard(boards->leftBoard);
    freeBoard(boards->rightBoard);
    free(boards);
}
void applyBufferTint(Board *board, Settings *settings) {
    for (int x = 0; x < board->xBlocks; x++) {
        for (int y = 0; y < board->yBlocks; y++) {
            Block *block = getBlock(board, x, y);
            if (block->occupied) continue;
            block->color = (y < BUFFER_ROWS) ? THEME_WELL_FADE : THEME_WELL;
        }
    }
}
// Quiet well: one fill, a faint grid, buffer rows faded in from the background
// and no per-cell outlines, so the pieces are the loudest thing on the board.
static void drawBoardFramedInner(Board *board, Settings *settings, Color frame, float ink, Color grid);
void drawBoardFramed(Board *board, Settings *settings, Color frame) {
    Color grid = THEME_GRID;
    float ink = zenFxBeginBoard(board, NULL, &grid, &frame);   // W-300: Zen inks the board and pops it
    drawBoardFramedInner(board, settings, frame, ink, grid);
    zenFxEndBoard();
}
static void drawBoardFramedInner(Board *board, Settings *settings, Color frame, float ink, Color grid) {
    float push = 0.0f;
    if (board->pushAnim > 0) {
        float t = board->pushAnim / GARBAGE_PUSH_DURATION;
        if (t > 1.0f) t = 1.0f;
        push = t * t * settings->BlockSize;
        board->pushAnim -= GetFrameTime();
        if (board->pushAnim < 0) board->pushAnim = 0;
    }
    float bs = (float)settings->BlockSize;
    float x = (float)board->startX;
    float top = board->startY + push;
    float w = bs * board->xBlocks;
    int bufferRows = board->yBlocks > BUFFER_ROWS ? BUFFER_ROWS : 0;
    float bufH = bs * bufferRows;
    Rectangle well = { x, top + bufH, w, bs * board->yBlocks - bufH };
    if (bufH > 0)
        DrawRectangleGradientV((int)x, (int)top, (int)w, (int)bufH,
                               ColorAlpha(THEME_WELL_FADE, 0.0f), THEME_WELL_FADE);
    DrawRectangleRec(well, THEME_WELL);
    drawWellCharacter(well, board->character, settings);  // under the grid and the pieces
    // Zen's inked board: paper covers the well, its tint and watermark as it inks in
    if (ink > 0.0f) DrawRectangleRec(well, ColorAlpha(zenFxWellPaper(), ink));
    if (ink > 0.0f) {   // W-400/W-430: his Zen face, settling in as the centre cut-in leaves
        float glow, mark = zenFxUltMark(board, &glow);
        drawWellUltFigure(well, board->character, settings, ink * mark, glow);
    }
    if (ink > 0.0f) zenFxDrawWellUnder(board, well);   // W-312 ink: the 静 seal's watermark
    for (int i = 1; i < board->xBlocks; i++)
        DrawRectangleRec((Rectangle){ x + i * bs, well.y, 1, well.height }, grid);
    for (int j = bufferRows + 1; j < board->yBlocks; j++)
        DrawRectangleRec((Rectangle){ x, top + j * bs, w, 1 }, grid);
    bool cells = !roundEndHidesCells(board);   // W-391: the round-end beat draws them from its copy
    for (int i = 0; i < board->xBlocks && cells; i++)
        for (int j = 0; j < board->yBlocks; j++) {
            Block *b = getBlock(board, i, j);
            if (!b->occupied) continue;
            float oldY = b->rect.y;
            b->rect.y += push;
            drawBlock(b, settings);
            b->rect.y = oldY;
        }
    zenFxDrawWellOver(board, well);   // W-430: the centre ultimate cut-in, over the stack
    float t = BOARD_OUTLINE_THICKNESS;
    if (t <= 0.0f) return;
    Rectangle edge = { well.x - t, well.y - t, well.width + 2 * t, well.height + 2 * t };
    Rectangle halo = uiInset(edge, -2.0f, -2.0f);
    DrawRectangleRoundedLinesEx(halo, uiRoundness(halo, 8.0f), 6, 2.0f, ColorAlpha(frame, 0.22f));
    DrawRectangleRoundedLinesEx(edge, uiRoundness(edge, 6.0f), 6, t, frame);
    if (bufH > 0) {
        Color clear = ColorAlpha(frame, 0.0f);
        DrawRectangleGradientV((int)(well.x - 2 * t), (int)top, (int)ceilf(t), (int)bufH, clear, frame);
        DrawRectangleGradientV((int)(well.x + well.width + t), (int)top, (int)ceilf(t), (int)bufH, clear, frame);
    }
}
void drawBoard(Board *board, Settings *settings) {
    drawBoardFramed(board, settings, THEME_FRAME);
}
void drawBoards(Boards *boards, Settings *settings) {
    drawBoard(boards->leftBoard, settings);
    drawBoard(boards->rightBoard, settings);
}
void drawBoardsFramed(Boards *boards, Settings *settings, Color left, Color right) {
    drawBoardFramed(boards->leftBoard, settings, left);
    drawBoardFramed(boards->rightBoard, settings, right);
}
void setBoardStartX(Board *board, int startX, int blockSize) {
    board->startX = startX;
    for (int i = 0; i < board->xBlocks * board->yBlocks; i++)
        correctBlockPos(board, &board->blocks[i], blockSize);
}
