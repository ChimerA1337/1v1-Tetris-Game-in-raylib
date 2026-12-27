#ifndef BLOCK_H
#define BLOCK_H
#include "raylib.h"
typedef struct Block {
    Rectangle rect;
    Color color;
    int x;
    int y;
    bool occupied;
    void (*draw) (struct Block *self);
} Block;
typedef struct Board Board;
typedef struct Settings Settings;
typedef struct GameState GameState;
Block *getBlock(Board *board, int x, int y);
Block *copyBlock(Board *board, int x, int y);
void replaceBlockDown(Board *board, int x, int y);
void replaceBlockUp(Board *board, int x, int y);
Block *copyBlockFromBlock(Block *block);
void freeBlock(Block *block);
Block createBlock(Settings *settings, int i, int j);
void drawBlock(Block *block, Settings *settings);
void drawCellFx(Rectangle r, Color color, Settings *settings);
void drawMinoCell(Rectangle r, Color color, Settings *settings, bool garbage);
bool isGarbageColor(Color c);
// Piece symbols (Settings.PieceSymbols): the piece type whose mark a cell gets,
// or -1 (off, garbage, ghost, unknown colour, or a cell under PIECE_SYMBOL_MIN_CELL).
#define PIECE_SYMBOL_MIN_CELL 14.0f
int pieceSymbolType(Color color, const Settings *settings, float cellSize, bool garbage);
void drawZoneOverlay(Board *board, Settings *settings);
void drawForesightOutline(GameState *gameState);
void correctBlockPos(Board *board, Block *block, int blockSize);
Block createBlockRight(Settings *settings, int i, int j);
Color ghostOutlineColor(Color c);
Color ghostFillColor(Color c);
#endif
