#ifndef BACKGROUNDS_H
#define BACKGROUNDS_H
#include "raylib.h"
#include "shared/settings.h"
#define MAX_BACKGROUNDS 32
void backgroundsLoad(void);
void backgroundsFree(void);
int backgroundsCount(void);
void backgroundsAdvance(void);
void drawBackgroundIfEnabled(Settings *settings, int screenW, int screenH);
#endif
