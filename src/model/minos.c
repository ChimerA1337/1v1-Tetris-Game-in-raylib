#include "raylib.h"
#include "view/block.h"
#include "model/minos.h"
#include <stdlib.h>
#include <math.h>
#include "model/gameState.h"

Mino *spawnI(Board *board) {
    Mino *mino = malloc(sizeof(Mino));
    mino->block1 = copyBlock(board, 3, 1);
    mino->anchor = copyBlock(board, 4, 1);
    mino->block2 = copyBlock(board, 5, 1);
    mino->block3 = copyBlock(board, 6, 1);
    mino->minoType = MinoI;
    mino->rotation = ROT_0;
    mino->color = SKYBLUE;
    return mino;
}
Mino *spawnO(Board *board) {
    Mino *mino = malloc(sizeof(Mino));
    mino->block1 = copyBlock(board, 4, 1);
    mino->block2 = copyBlock(board, 5, 1);
    mino->anchor = copyBlock(board, 4, 2);
    mino->block3 = copyBlock(board, 5, 2);
    mino->minoType = MinoO;
    mino->rotation = ROT_0;
    mino->color = YELLOW;
    return mino;
}
Mino *spawnT(Board *board) {
    Mino *mino = malloc(sizeof(Mino));
    mino->block1 = copyBlock(board, 3, 2);
    mino->anchor = copyBlock(board, 4, 2);
    mino->block2 = copyBlock(board, 5, 2);
    mino->block3 = copyBlock(board, 4, 1);
    mino->minoType = MinoT;
    mino->rotation = ROT_0;
    mino->color = PURPLE;
    return mino;
}
Mino *spawnL(Board *board) {
    Mino *mino = malloc(sizeof(Mino));
    mino->block1 = copyBlock(board, 3, 2);
    mino->anchor = copyBlock(board, 4, 2);
    mino->block2 = copyBlock(board, 5, 2);
    mino->block3 = copyBlock(board, 5, 1);
    mino->minoType = MinoL;
    mino->rotation = ROT_0;
    mino->color = ORANGE;
    return mino;
}
Mino *spawnJ(Board *board) {
    Mino *mino = malloc(sizeof(Mino));
    mino->block1 = copyBlock(board, 3, 1);
    mino->block2 = copyBlock(board, 3, 2);
    mino->anchor = copyBlock(board, 4, 2);
    mino->block3 = copyBlock(board, 5, 2);
    mino->minoType = MinoJ;
    mino->rotation = ROT_0;
    mino->color = DARKBLUE;
    return mino;
}
Mino *spawnS(Board *board) {
    Mino *mino = malloc(sizeof(Mino));
    mino->block1 = copyBlock(board, 3, 2);
    mino->anchor = copyBlock(board, 4, 2);
    mino->block2 = copyBlock(board, 4, 1);
    mino->block3 = copyBlock(board, 5, 1);
    mino->minoType = MinoS;
    mino->rotation = ROT_0;
    mino->color = GREEN;
    return mino;
}
Mino *spawnZ(Board *board) {
    Mino *mino = malloc(sizeof(Mino));
    mino->block1 = copyBlock(board, 3, 1);
    mino->block2 = copyBlock(board, 4, 1);
    mino->anchor = copyBlock(board, 4, 2);
    mino->block3 = copyBlock(board, 5, 2);
    mino->minoType = MinoZ;
    mino->rotation = ROT_0;
    mino->color = RED;
    return mino;
}

Mino *copyMino(Mino *mino) {
    if (mino == NULL) return NULL;
    Mino *copiedMino = malloc(sizeof(Mino));
    copiedMino->anchor = copyBlockFromBlock(mino->anchor);
    copiedMino->block1 = copyBlockFromBlock(mino->block1);
    copiedMino->block2 = copyBlockFromBlock(mino->block2);
    copiedMino->block3 = copyBlockFromBlock(mino->block3);
    copiedMino->minoType = mino->minoType;
    copiedMino->rotation = mino->rotation;
    copiedMino->color = mino->color;
    return copiedMino;
}

void copyMinoPosition(Mino *from, Mino *to) {
    if (from == NULL || to == NULL) return;
    to->anchor->x = from->anchor->x; to->anchor->y = from->anchor->y;
    to->block1->x = from->block1->x; to->block1->y = from->block1->y;
    to->block2->x = from->block2->x; to->block2->y = from->block2->y;
    to->block3->x = from->block3->x; to->block3->y = from->block3->y;
}

void freeMino(Mino *mino) {
    if (mino == NULL) return;
    freeBlock(mino->anchor);
    freeBlock(mino->block1);
    freeBlock(mino->block2);
    freeBlock(mino->block3);
    free(mino);
}

// Ghost piece with a slow breathing alpha (draw-time only).
void drawGhostMinoPulsing(GameState *gameState) {
    Mino *g = gameState->ghostMino;
    if (g == NULL) return;
    float pulse = 0.75f + 0.25f * sinf((float)GetTime() * 4.0f);
    Color c = g->color;
    unsigned char a = (unsigned char)(gameState->settings->GhostMinoAlpha * 255.0f * pulse);
    g->color = (Color){ c.r, c.g, c.b, a };
    drawMino(g, gameState->settings);
    g->color = c;
}

// Soft diagonal shimmer sweeping across the active mino's cells.
void drawActiveMinoFx(GameState *gameState) {
    Mino *m = gameState->mino;
    if (m == NULL) return;
    float t = (float)GetTime();
    Block *cells[4] = { m->anchor, m->block1, m->block2, m->block3 };
    for (int i = 0; i < 4; i++) {
        Rectangle r = cells[i]->rect;
        float off = fmodf(t * 70.0f + (float)i * 12.0f, r.width + 28.0f) - 14.0f;
        DrawRectangleRec((Rectangle){ r.x + off - 4.0f, r.y + 2.0f, 8.0f, r.height - 4.0f },
                         (Color){ 255, 255, 255, 45 });
    }
}

void drawMino(Mino *mino, Settings *settings) {
    if (mino == NULL) return;
    mino->anchor->color = mino->color;
    mino->block1->color = mino->color;
    mino->block2->color = mino->color;
    mino->block3->color = mino->color;

    drawBlock(mino->anchor, settings);
    drawBlock(mino->block1, settings);
    drawBlock(mino->block2, settings);
    drawBlock(mino->block3, settings);
}

void drawRemoteMino(GameState *gameState, Settings *gameStateSettings) {
    if (!gameState->hasRemoteMino) return;
    int blockSize = gameStateSettings->BlockSize;
    Color color = getMinoColor(gameState->settings, (MinoType)gameState->remoteMinoType);
    for (int i = 0; i < 4; i++) {
        int x = gameState->remoteMinoCells[i][0];
        int y = gameState->remoteMinoCells[i][1];
        if (x < 0 || y < 0) continue;
        Rectangle cell = {
            gameStateSettings->StartX + 800 + x * blockSize,
            gameStateSettings->StartY + y * blockSize,
            blockSize,
            blockSize
        };
        DrawRectangleRec(cell, color);
        DrawRectangleLinesEx(cell, gameStateSettings->OutlineThickness, gameStateSettings->BoardEdgeColor);
    }
    Color ghostColor = ColorAlpha(color, 0.35f);
    for (int i = 0; i < 4; i++) {
        int x = gameState->remoteGhostCells[i][0];
        int y = gameState->remoteGhostCells[i][1];
        if (x < 0 || y < 0) continue;
        Rectangle cell = {
            gameStateSettings->StartX + 800 + x * blockSize,
            gameStateSettings->StartY + y * blockSize,
            blockSize,
            blockSize
        };
        DrawRectangleRec(cell, ghostColor);
        DrawRectangleLinesEx(cell, gameStateSettings->OutlineThickness, gameStateSettings->BoardEdgeColor);
    }
}

void clearMino(Mino *mino, Color boardColor) {
    if (mino == NULL) return;
    mino->anchor->color = boardColor;
    mino->block1->color = boardColor;
    mino->block2->color = boardColor;
    mino->block3->color = boardColor;
}

void correctMinoPos(GameState *gameState) {
    int blockSize = gameState->settings->BlockSize;
    correctBlockPos(gameState->boards->leftBoard, gameState->mino->anchor, blockSize);
    correctBlockPos(gameState->boards->leftBoard, gameState->mino->block1, blockSize);
    correctBlockPos(gameState->boards->leftBoard, gameState->mino->block2, blockSize);
    correctBlockPos(gameState->boards->leftBoard, gameState->mino->block3, blockSize);
}

void correctMinoPosGhost(GameState *gameState) {
    int blockSize = gameState->settings->BlockSize;
    correctBlockPos(gameState->boards->leftBoard, gameState->ghostMino->anchor, blockSize);
    correctBlockPos(gameState->boards->leftBoard, gameState->ghostMino->block1, blockSize);
    correctBlockPos(gameState->boards->leftBoard, gameState->ghostMino->block2, blockSize);
    correctBlockPos(gameState->boards->leftBoard, gameState->ghostMino->block3, blockSize);
}

Color getMinoColor(Settings *settings, MinoType type) {
    if (settings != NULL && type >= 0 && type < 7) return settings->MinoColors[type];
    switch (type) {
        case MinoI: return SKYBLUE;
        case MinoO: return YELLOW;
        case MinoT: return PURPLE;
        case MinoL: return ORANGE;
        case MinoJ: return DARKBLUE;
        case MinoS: return GREEN;
        case MinoZ: return RED;
        default:    return BLACK;
    }
}