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
    block.color = (j < BUFFER_ROWS) ? THEME_WELL_FADE : THEME_WELL;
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
    block.color = (j < BUFFER_ROWS) ? THEME_WELL_FADE : THEME_WELL;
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
// Garbage is any cell in the theme's garbage slate, or a colourless one
// (the old white default, e.g. from an older opponent build).
bool isGarbageColor(Color c) {
    if (c.r == THEME_GARBAGE.r && c.g == THEME_GARBAGE.g && c.b == THEME_GARBAGE.b) return true;
    int hi = c.r > c.g ? (c.r > c.b ? c.r : c.b) : (c.g > c.b ? c.g : c.b);
    int lo = c.r < c.g ? (c.r < c.b ? c.r : c.b) : (c.g < c.b ? c.g : c.b);
    return hi - lo < 14;
}
int pieceSymbolType(Color color, const Settings *settings, float cellSize, bool garbage) {
    if (settings == NULL || !settings->PieceSymbols || garbage || color.a < 255) return -1;
    if (cellSize < PIECE_SYMBOL_MIN_CELL) return -1;
    for (int t = MinoI; t <= MinoZ; t++) {
        Color p = getMinoColor((MinoType)t);
        if (p.r == color.r && p.g == color.g && p.b == color.b) return t;
    }
    return -1;
}
// One simple shape per type in faint ink: I bar, O dot, T triangle, L/J mirrored
// corners, S/Z mirrored diagonals.
static void drawPieceSymbol(Rectangle face, int type) {
    Color ink = ColorAlpha(THEME_INK, 0.30f);
    float cx = face.x + face.width / 2.0f, cy = face.y + face.height / 2.0f;
    float s = face.width * 0.52f;
    float t = face.width * 0.13f > 1.5f ? face.width * 0.13f : 1.5f;
    float h = s / 2.0f;
    switch (type) {
        case MinoI:
            DrawRectangleRounded((Rectangle){ cx - h, cy - t / 2, s, t }, 1.0f, 4, ink);
            break;
        case MinoO:
            DrawCircleV((Vector2){ cx, cy }, s * 0.30f, ink);
            break;
        case MinoT:
            DrawTriangle((Vector2){ cx, cy - s * 0.42f }, (Vector2){ cx - s * 0.48f, cy + s * 0.36f },
                         (Vector2){ cx + s * 0.48f, cy + s * 0.36f }, ink);
            break;
        case MinoL:
            DrawRectangleRec((Rectangle){ cx - h, cy - h, t, s }, ink);
            DrawRectangleRec((Rectangle){ cx - h + t, cy + h - t, s - t, t }, ink);
            break;
        case MinoJ:
            DrawRectangleRec((Rectangle){ cx + h - t, cy - h, t, s }, ink);
            DrawRectangleRec((Rectangle){ cx - h, cy + h - t, s - t, t }, ink);
            break;
        case MinoS:
            DrawLineEx((Vector2){ cx - h * 0.8f, cy + h * 0.8f }, (Vector2){ cx + h * 0.8f, cy - h * 0.8f }, t, ink);
            break;
        case MinoZ:
            DrawLineEx((Vector2){ cx - h * 0.8f, cy - h * 0.8f }, (Vector2){ cx + h * 0.8f, cy + h * 0.8f }, t, ink);
            break;
        default:
            break;
    }
}
// The ghost reads by its outline: a lifted, near-opaque rim over a faint fill.
// GhostMinoAlpha still scales both (0 hides the ghost), the rim just reaches
// full strength sooner, so the default 0.5 stands out on the dark well.
Color ghostOutlineColor(Color c) {
    float a = c.a / 255.0f * 1.7f;
    if (a > 1.0f) a = 1.0f;
    return ColorAlpha(themeLighten((Color){ c.r, c.g, c.b, 255 }, 0.25f), a);
}
Color ghostFillColor(Color c) {
    return ColorAlpha((Color){ c.r, c.g, c.b, 255 }, c.a / 255.0f * 0.40f);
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
        DrawRectangleRounded(g, uiRoundness(g, radius), 6, ghostFillColor(color));
        DrawRectangleRoundedLinesEx(g, uiRoundness(g, radius), 6, c.width >= 16.0f ? 2.0f : 1.5f, ghostOutlineColor(color));
        return;
    }
    float rimT = OUTLINE_THICKNESS;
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
        // With piece symbols on, every live piece carries a mark, so garbage stays
        // plain: its diagonal notch would read as an S mark.
        if (settings != NULL && settings->PieceSymbols) return;
        float t = c.width * 0.09f > 1.5f ? c.width * 0.09f : 1.5f;
        DrawLineEx((Vector2){ face.x + face.width * 0.18f, face.y + face.height * 0.82f },
                   (Vector2){ face.x + face.width * 0.82f, face.y + face.height * 0.18f },
                   t, themeScale(color, 0.70f));
        return;
    }
    int symbol = pieceSymbolType(color, settings, r.width, false);
    if (symbol >= 0) drawPieceSymbol(face, symbol);
}
void drawCellFx(Rectangle r, Color color, Settings *settings) {
    drawMinoCell(r, color, settings, false);
}
void drawBlock(Block *block, Settings *settings) {
    drawMinoCell(block->rect, block->color, settings, block->occupied && isGarbageColor(block->color));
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
        Color base = getMinoColor((MinoType)type);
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
