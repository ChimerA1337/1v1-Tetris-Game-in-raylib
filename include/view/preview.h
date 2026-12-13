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

void drawPreviewCol(PreviewCol *previewCol, Settings *settings);
void drawPreview(Settings *settings, Preview *preview);
void drawRightPreviewCol(PreviewCol *previewCol, Settings *settings);
void drawRightPreview(Settings *settings, Preview *preview);

void updatePreviewCol(PreviewCol *previewCol, Bags *bags);
void layoutPreviewCol(PreviewCol *previewCol, Settings *settings);
void layoutPreviewColAt(PreviewCol *previewCol, Settings *settings, float x, float topY);
PreviewCol *copyPreviewCol(PreviewCol *previewCol);

#endif