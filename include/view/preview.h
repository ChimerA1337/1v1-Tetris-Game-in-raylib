#ifndef PREVIEWANDHOLD_H
#define PREVIEWANDHOLD_H
#include "raylib.h"
#include "model/minos.h"
typedef struct Preview {
    Rectangle rect;
    MinoType minoType;
} Preview;
typedef struct PreviewColumn {
    int size;
    int startX;
    int startY;
    Preview *previews;
} PreviewCol;
PreviewCol *createPreviewCol(Settings *settings);
PreviewCol *createRightPreviewCol(Settings *settings);
Preview createPreview(Settings *settings, int i);
Preview createRightPreview(Settings *settings, int i);
void freePreviewCol(PreviewCol *previewCol);
void setPreviewColSize(PreviewCol *col, int size);
Preview *getPreview(PreviewCol *previewCol, int i);
// Gap between the board frame and the hold/next panels.
#define PANEL_GAP 8.0f
// W-155: the first next piece is drawn ~1.3x larger than the rest.
#define PREVIEW_FIRST_CELL 0.65f
#define PREVIEW_REST_CELL 0.50f
void drawPreviewCol(PreviewCol *previewCol, Settings *settings);
void drawRightPreviewCol(PreviewCol *previewCol, Settings *settings);
void drawPieceInBox(Rectangle box, MinoType type, float cell, Settings *settings);
Rectangle previewPanelRect(PreviewCol *previewCol);
void updatePreviewCol(PreviewCol *previewCol, Bags *bags);
void layoutPreviewCol(PreviewCol *previewCol, Settings *settings);
void layoutPreviewColAt(PreviewCol *previewCol, Settings *settings, float x, float topY);
#endif
