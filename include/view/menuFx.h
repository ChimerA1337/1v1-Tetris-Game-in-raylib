#ifndef MENU_FX_H
#define MENU_FX_H
#include "raylib.h"
#include <stdbool.h>
// W-470: motion over the painted menu plate (data/menu/menu_plate.png, W-450).
// Code overlays only: the lake shimmers (drifting streaks, the moon's glitter
// path, the floating lanterns flicker, the fireworks reflect), code fireworks
// bloom in the open sky, the painted fireworks twinkle, cloud wisps and mist
// drift. Everything is placed in plate pixels (2000x1125) and mapped through
// the plate's cover-fit, so it stays locked to the painting at every size.
// Pure functions of (view, clocks) over fixed tables and hashed seeds: no
// allocation per frame, no particle state. Textures are made once at load.

#define MENUFX_PLATE_W 2000.0f
#define MENUFX_PLATE_H 1125.0f
// The lake's far shore: the fireworks mirror around it.
#define MENUFX_HORIZON_Y 700.0f

// The plate's cover-fit on a w x h screen.
typedef struct MenuFxView {
    int w, h;
    float s;          // plate px -> screen px
    float ox, oy;     // where plate (0, 0) lands on screen
    float calmX;      // nothing animated left of this (the button column), screen px
} MenuFxView;
MenuFxView menuFxView(int w, int h);
Vector2 menuFxScreen(const MenuFxView *v, Vector2 plate);
Rectangle menuFxScreenRect(const MenuFxView *v, Rectangle plate);
float menuFxPlateX(const MenuFxView *v, float screenX);

// Settings -> Graphics preset (backgroundDetail): 0 the plate alone, 1 water
// shimmer + lantern flicker + mist, 2-3 everything.
typedef struct MenuFxFeatures {
    bool animate;     // anything moves (the moon breathes)
    bool water;       // shimmer streaks
    bool lanterns;    // the lanterns flicker
    bool mist;
    bool sparkles;    // the moon's glitter path
    bool fireworks;   // code fireworks and their reflections
    bool painted;     // the painted fireworks twinkle
    bool clouds;
} MenuFxFeatures;
MenuFxFeatures menuFxFeatures(int detail);

// Regions, plate px.
bool menuFxInLake(Vector2 p);
Rectangle menuFxLakeBounds(void);
Rectangle menuFxSkyBounds(void);   // between the shoji, under the eaves, over the shore

// The code fireworks. Spots are open sky (round the moon, over the
// mountains); each burst takes a spot that fits right of the calm line.
typedef struct MenuFxSpot { float x, y, r; } MenuFxSpot;
#define MENUFX_SPOTS 8
const MenuFxSpot *menuFxSpots(void);
// What a burst can cover round its spot: the rays, the droop, the glitter.
Rectangle menuFxBurstReach(Vector2 centre, float radius);
typedef enum MenuFxStyle { MENUFX_PEONY = 0, MENUFX_CHRYSANTHEMUM, MENUFX_KATAMONO } MenuFxStyle;
typedef struct MenuFxBurst {
    int entry;          // schedule entry
    unsigned loop;      // the loop it belongs to (one before the seam keeps its own)
    float age;          // seconds since the shell launched
    Vector2 centre;     // plate px
    float radius;
    Color color;
    int style;          // MenuFxStyle
    int piece;          // katamono: 0..6 (I O T S Z J L), else -1
    unsigned seed;
} MenuFxBurst;
#define MENUFX_MAX_BURSTS 8
#define MENUFX_RISE_S 0.8f     // the shell climbs, a faint trail behind it
#define MENUFX_BLOOM_S 2.3f    // out, droop, glitter, gone
#define MENUFX_LIFE_S (MENUFX_RISE_S + MENUFX_BLOOM_S)
#define MENUFX_SCHEDULE_MAX 64
// The schedule: one loop of the scene clock, every burst on a beat.
int menuFxScheduleCount(void);
float menuFxScheduleTime(int i);   // when entry i bursts (its shell launched MENUFX_RISE_S before)
// The bursts in the air at sceneT: writes up to max, returns how many there
// are (the schedule never needs more than MENUFX_MAX_BURSTS).
int menuFxActiveBursts(const MenuFxView *v, float sceneT, unsigned loop, MenuFxBurst *out, int max);
// A spark: a soft dot at p, or (streak) a soft line from tail to p.
typedef struct MenuFxDot { Vector2 p, tail; float size, alpha; Color color; bool head, streak; } MenuFxDot;
#define MENUFX_MAX_DOTS 512
int menuFxBurstDots(const MenuFxBurst *b, MenuFxDot *out, int max);
// A sky point's reflection in the lake at ambient time t (false: it falls
// outside the water).
bool menuFxReflect(Vector2 p, float t, Vector2 *out);

// The painted fireworks (baked into the plate): one table in menuFx.c (PAINTED);
// for a plate without them, delete its rows.
typedef struct MenuFxPainted { float x, y, r; Color color; float tx0, ty0, tx1, ty1; } MenuFxPainted;
int menuFxPaintedCount(void);
const MenuFxPainted *menuFxPainted(void);

// Every animated element of a frame, as drawn (tests check them).
typedef enum MenuFxRegion { MENUFX_REGION_SKY = 0, MENUFX_REGION_LAKE, MENUFX_REGION_MIST } MenuFxRegion;
typedef struct MenuFxRect { Rectangle screen; Vector2 plate; int region; float alpha; } MenuFxRect;
int menuFxAnimatedRects(const MenuFxView *v, MenuFxFeatures f, float t, float sceneT, unsigned loop,
                        MenuFxRect *out, int max);

// The lake's foreground cut-out (railing, inn, shore and bushes, redrawn
// over the water effects so nothing lands on them), from the plate image.
// CPU only; out is RGBA, *plateRect where it goes. False if the image is bad.
bool menuFxBuildCutout(const Image *plate, Image *out, Rectangle *plateRect);
// The procedural textures, CPU only (RGBA; data NULL on failure): the soft
// dot (64x64), two cloud wisps stacked (256x256), the seamless mist (512x64).
enum { MENUFX_IMAGE_DOT = 0, MENUFX_IMAGE_CLOUDS, MENUFX_IMAGE_MIST };
Image menuFxMakeImage(int which);
// Textures: made once (the cut-out from the plate image), freed by menuFxFree.
void menuFxLoad(const Image *plate);
void menuFxFree(void);
// Draws the overlays over the plate at this frame's clocks.
void menuFxDraw(int detail, const MenuFxView *v);
#endif
