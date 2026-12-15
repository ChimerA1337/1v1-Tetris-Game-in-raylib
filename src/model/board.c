#include "raylib.h"
#include "view/block.h"
#include "model/board.h"
#include <stdlib.h>
#include "shared/settings.h"
#include "shared/definitions.h"
Board *createBoard(Settings *settings) {
    Block *blocks = malloc(sizeof(Block) * settings->GridWidth * settings->GridHeight);
    Board *board = malloc(sizeof(Board));
    board->xBlocks = settings->GridWidth;
    board->yBlocks = settings->GridHeight;
    board->startX = settings->StartX;
    board->startY = settings->StartY;
    board->pushAnim = 0;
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
            block->color = (y < BUFFER_ROWS) ? settings->TopRowsColor : settings->BoardColor;
        }
    }
}
void drawBoard(Board *board, Settings *settings) {
    float push = 0.0f;
    if (board->pushAnim > 0) {
        float t = board->pushAnim / GARBAGE_PUSH_DURATION;
        if (t > 1.0f) t = 1.0f;
        push = t * t * settings->BlockSize;
        board->pushAnim -= GetFrameTime();
        if (board->pushAnim < 0) board->pushAnim = 0;
    }
    for(int i = 0; i < board->xBlocks; i++)
        for (int j = 0; j < board->yBlocks; j++) {
            Block *b = getBlock(board, i, j);
            float oldY = b->rect.y;
            b->rect.y += push;
            drawBlock(b, settings);
            b->rect.y = oldY;
        }
    Rectangle boardOutline = {
        board->startX - settings->BoardlineThickness,
        board->startY - settings->BoardlineThickness + push,
        settings->BlockSize * board->xBlocks + 2*settings->BoardlineThickness,
        settings->BlockSize * board->yBlocks + 2*settings->BoardlineThickness
    };
    DrawRectangleLinesEx(boardOutline, settings->BoardlineThickness, settings->BoardEdgeColor);
    float barY = board->startY + BUFFER_ROWS * settings->BlockSize + push;
    DrawLineEx(
        (Vector2){ board->startX, barY },
        (Vector2){ board->startX + settings->BlockSize * board->xBlocks, barY },
        settings->BoardlineThickness, settings->BoardEdgeColor
    );
}
void drawBoards(Boards *boards, Settings *settings) {
    drawBoard(boards->leftBoard, settings);
    drawBoard(boards->rightBoard, settings);
}
void setBoardStartX(Board *board, int startX, int blockSize) {
    board->startX = startX;
    for (int i = 0; i < board->xBlocks * board->yBlocks; i++)
        correctBlockPos(board, &board->blocks[i], blockSize);
}
