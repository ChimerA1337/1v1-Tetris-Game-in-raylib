#include "view/preview.h"
#include "shared/definitions.h"
#include <stdlib.h>
#include "shared/settings.h"
#include "view/block.h"
#include "model/randomizer.h"
#include "view/theme.h"
#include "view/ui.h"
#include <math.h>
static int MINO_SHAPES[7][4][2] = {
    [MinoI] = {{-1,0},{0,0},{1,0},{2,0}},
    [MinoO] = {{0,0},{1,0},{0,1},{1,1}},
    [MinoT] = {{-1,0},{0,0},{1,0},{0,-1}},
    [MinoL] = {{-1,0},{0,0},{1,0},{1,-1}},
    [MinoJ] = {{-1,-1},{-1,0},{0,0},{1,0}},
    [MinoS] = {{-1,0},{0,0},{0,-1},{1,-1}},
    [MinoZ] = {{-1,-1},{0,-1},{0,0},{1,0}}
};
PreviewCol *createPreviewCol(Settings *settings) {
    Preview *previews = malloc(sizeof(Preview) * settings->PreviewMinoCount);
    PreviewCol *previewCol = malloc(sizeof(PreviewCol));
    previewCol->size = settings->PreviewMinoCount;
    previewCol->startX = settings->GridWidth * settings->BlockSize + 2 * OUTLINE_THICKNESS;
    previewCol->startY = settings->StartY;
    previewCol->previews = previews;
    Preview *preview;
    for(int i = 0; i < previewCol->size; i++) {
        preview = getPreview(previewCol, i);
        *preview = createPreview(settings, i);
    }
    return previewCol;
}
PreviewCol *createRightPreviewCol(Settings *settings) {
    Preview *previews = malloc(sizeof(Preview) * settings->PreviewMinoCount);
    PreviewCol *previewCol = malloc(sizeof(PreviewCol));
    previewCol->size = settings->PreviewMinoCount;
    previewCol->startX = settings->GridWidth * settings->BlockSize + 2 * OUTLINE_THICKNESS + 800;
    previewCol->startY = settings->StartY;
    previewCol->previews = previews;
    Preview *preview;
    for(int i = 0; i < previewCol->size; i++) {
        preview = getPreview(previewCol, i);
        *preview = createRightPreview(settings, i);
    }
    return previewCol;
}
Preview createPreview(Settings *settings, int i) {
    Preview preview;
    int blockSize = settings->BlockSize;
    float outline = OUTLINE_THICKNESS;
    preview.rect.x = settings->StartX + settings->GridWidth * blockSize + outline;
    preview.rect.y = settings->StartY - 2*outline + (3*blockSize + outline) * i;
    preview.rect.width = 3*blockSize;
    preview.rect.height = 3*blockSize;
    preview.minoType = MinoT;
    return preview;
}
Preview createRightPreview(Settings *settings, int i) {
    Preview preview;
    int blockSize = settings->BlockSize;
    float outline = OUTLINE_THICKNESS;
    preview.rect.x = settings->StartX + settings->GridWidth * blockSize + outline + 800;
    preview.rect.y = settings->StartY - 2*outline + (3*blockSize + outline) * i;
    preview.rect.width = 3*blockSize;
    preview.rect.height = 3*blockSize;
    return preview;
}
void freePreviewCol(PreviewCol *previewCol) {
    free(previewCol->previews);
    free(previewCol);
}
void setPreviewColSize(PreviewCol *col, int size) {
    if (size < 0) size = 0;
    if (size > 8) size = 8;
    if (size == col->size) return;
    Preview *grown = realloc(col->previews, sizeof(Preview) * (size > 0 ? size : 1));
    if (grown == NULL) return;
    col->previews = grown;
    for (int i = col->size; i < size; i++) {
        col->previews[i].rect = (Rectangle){ 0, 0, 0, 0 };
        col->previews[i].minoType = MinoI;
    }
    col->size = size;
}
Preview *getPreview(PreviewCol *previewCol, int i) {
    return &previewCol->previews[i];
}
// Piece cells centred on the piece's bounding box (not its rotation anchor).
void drawPieceInBox(Rectangle box, MinoType type, float cell, Settings *settings) {
    if (type < MinoI || type > MinoZ) return;
    int minX = 9, maxX = -9, minY = 9, maxY = -9;
    for (int i = 0; i < 4; i++) {
        int ox = MINO_SHAPES[type][i][0], oy = MINO_SHAPES[type][i][1];
        if (ox < minX) minX = ox;
        if (ox > maxX) maxX = ox;
        if (oy < minY) minY = oy;
        if (oy > maxY) maxY = oy;
    }
    cell = floorf(cell);
    float w = (maxX - minX + 1) * cell, h = (maxY - minY + 1) * cell;
    float x0 = floorf(box.x + (box.width - w) / 2.0f), y0 = floorf(box.y + (box.height - h) / 2.0f);
    Color color = getMinoColor(type);
    for (int i = 0; i < 4; i++) {
        Rectangle r = { x0 + (MINO_SHAPES[type][i][0] - minX) * cell,
                        y0 + (MINO_SHAPES[type][i][1] - minY) * cell, cell, cell };
        drawCellFx(r, color, settings);
    }
}
// One rounded "next" panel over the whole column; the first slot's piece is larger.
Rectangle previewPanelRect(PreviewCol *previewCol) {
    if (previewCol->size <= 0) return (Rectangle){ 0, 0, 0, 0 };
    Rectangle first = previewCol->previews[0].rect;
    Rectangle last = previewCol->previews[previewCol->size - 1].rect;
    return (Rectangle){ first.x + PANEL_GAP, first.y, first.width - PANEL_GAP, last.y + last.height - first.y };
}
static void drawPreviewPanel(PreviewCol *previewCol, Settings *settings, float dx) {
    if (previewCol->size <= 0) return;
    Rectangle panel = previewPanelRect(previewCol);
    panel.x += dx;
    uiPanel(panel, 12.0f, ColorAlpha(THEME_PANEL, 0.85f), THEME_PANEL_LINE, 1.5f);
    float bs = (float)settings->BlockSize;
    for (int i = 0; i < previewCol->size; i++) {
        Preview *p = getPreview(previewCol, i);
        Rectangle slot = { panel.x, p->rect.y, panel.width, p->rect.height };
        float cell = i == 0 ? bs * PREVIEW_FIRST_CELL : bs * PREVIEW_REST_CELL;
        if (cell * 4 > slot.width - 6) cell = (slot.width - 6) / 4.0f;
        drawPieceInBox(slot, p->minoType, cell, settings);
    }
}
void drawPreviewCol(PreviewCol *previewCol, Settings *settings) {
    drawPreviewPanel(previewCol, settings, 0.0f);
}
void drawRightPreviewCol(PreviewCol *previewCol, Settings *settings) {
    drawPreviewPanel(previewCol, settings, 0.0f);
}
void layoutPreviewCol(PreviewCol *previewCol, Settings *settings) {
    for (int i = 0; i < previewCol->size; i++) {
        Preview preview = createPreview(settings, i);
        getPreview(previewCol, i)->rect = preview.rect;
    }
}
void layoutPreviewColAt(PreviewCol *previewCol, Settings *settings, float x, float topY) {
    for (int i = 0; i < previewCol->size; i++) {
        Preview *p = getPreview(previewCol, i);
        p->rect.x = x;
        p->rect.y = topY + (3 * settings->BlockSize + OUTLINE_THICKNESS) * i;
        p->rect.width = 3 * settings->BlockSize;
        p->rect.height = 3 * settings->BlockSize;
    }
}
void updatePreviewCol(PreviewCol *previewCol, Bags *bags) {
    for (int i = 0; i < previewCol->size; i++) {
        Preview *preview = getPreview(previewCol, i);
        preview->minoType = (MinoType)peekBag(bags, i);
    }
}
