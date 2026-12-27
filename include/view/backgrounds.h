#ifndef BACKGROUNDS_H
#define BACKGROUNDS_H
#include "raylib.h"
#include <stdbool.h>
#include "shared/settings.h"
#define MAX_BACKGROUNDS 32
void backgroundsLoad(void);
void backgroundsFree(void);
int backgroundsCount(void);
void backgroundsAdvance(void);
#define FESTIVAL_MAX_STRINGS 3
#define FESTIVAL_MAX_LANTERNS 24
typedef struct FestivalLantern {
    Vector2 hang;
    Vector2 center;
    float rx, ry;
    int tone;
} FestivalLantern;
// 0 = Minimal ... 3 = High; Custom follows the glow toggle.
int backgroundDetail(const Settings *settings);
int festivalLanterns(int w, int h, float t, FestivalLantern *out, int max);
void drawFestivalSky(int w, int h);
// Lanterns are skipped on screens whose titles sit in the top strip.
void drawFestivalBackground(const Settings *settings, int w, int h, float t, bool lanterns);
// Sky always; festival scene (or a custom PNG) when BackgroundsEnabled.
void drawBackgroundIfEnabled(Settings *settings, int screenW, int screenH, bool lanterns);
#endif
