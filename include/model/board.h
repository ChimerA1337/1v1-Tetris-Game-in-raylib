#ifndef BOARD_H
#define BOARD_H
#include "raylib.h"
typedef struct Block Block;
typedef struct Tetrimino Mino;
typedef struct Settings Settings;
typedef struct Bags Bags;
typedef struct Board {
    int xBlocks;
    int yBlocks;
    int startX;
    int startY;
    float pushAnim;
    int character;   // whose well this is: its tint and watermark (0: none)
    Block *blocks;
} Board;
typedef struct Boards {
    Board *leftBoard;
    Board *rightBoard;
} Boards;
void applyBufferTint(Board *board, Settings *settings);
Board *createBoard(Settings *settings);
Board *createRightBoard(Settings *settings);
void freeBoard(Board *board);
Boards *createBoards(Settings *settings);
void freeBoards(Boards *boards);
void drawBoard(Board *board, Settings *settings);
void drawBoardFramed(Board *board, Settings *settings, Color frame);
void drawBoards(Boards *boards, Settings *settings);
void drawBoardsFramed(Boards *boards, Settings *settings, Color left, Color right);
void setBoardStartX(Board *board, int startX, int blockSize);
#endif
