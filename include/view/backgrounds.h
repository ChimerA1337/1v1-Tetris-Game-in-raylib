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
// Lanterns whose swing could touch any `avoid` rect (HUD bars, panels,
// titles) are left out; the rest keep their place on the string.
int festivalLanterns(int w, int h, float t, const Rectangle *avoid, int nAvoid, FestivalLantern *out, int max);
Rectangle festivalLanternReach(const FestivalLantern *rest);
// W-146: lit-lantern colours (pure, testable without a window).
Color festivalLanternBody(int tone);  // cream paper; vermilion keeps its red
Color festivalLanternGlow(int tone);  // gold glow; vermilion for red lanterns
// W-361: the finale's heat (0..1): the lanterns' flames and glow grow with it.
void festivalSetHeat(float heat);
float festivalHeat(void);
#define FESTIVAL_MAX_AVOID 16
void festivalAvoidReset(void);
void festivalAvoid(Rectangle r);
void drawFestivalSky(int w, int h);
// The menu screens draw the painted plate and its overlays (W-450, W-470:
// view/menuFx.h) in place of the match screens' stars and roofline; main.c
// sets it each frame.
void festivalSetMenuScene(bool on);
bool festivalMenuScene(void);
// Shared with the menu overlays.
float festivalHash01(unsigned i);
void festivalDrawStars(int w, int h, float t, int detail);
void festivalDrawLantern(const FestivalLantern *l, int detail, float t, int seed, float alpha);
// Lanterns are skipped on screens whose titles sit in the top strip.
void drawFestivalBackground(const Settings *settings, int w, int h, float t, bool lanterns);
// Sky always; festival scene (or a custom PNG) when BackgroundsEnabled.
void drawBackgroundIfEnabled(Settings *settings, int screenW, int screenH, bool lanterns);
#endif
