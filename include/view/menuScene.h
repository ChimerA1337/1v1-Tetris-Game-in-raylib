#ifndef MENU_SCENE_H
#define MENU_SCENE_H
#include "raylib.h"
#include <stdbool.h>
// W-420: the menu background, "Summer night over the river"
// (design-refs/MENU_SCENE_SPEC.md). Drawn in code behind every menu screen by
// drawFestivalBackground; match backgrounds keep the plain festival scene.
//
// Coordinates are designed at 1600x900. Heights scale by s = h/900 (the
// roofline's rule). The scene's right part (design x 600..1600) is anchored to
// the right edge and scaled by k = min(s, (w - calmX) / 1040), so on narrow
// screens it shrinks to stay right of the button column, and at 16:9 k == s.
// Nothing animated ever sits left of calmX (the logo and buttons), except the
// star twinkle and the river drift.

// The schedule: one loop of data/music/menu.ogg (4 passes of 21.943 s).
#define MENU_SCENE_PERIOD 87.771f
#define MENU_SCENE_PASS 21.943f
typedef enum MenuMomentKind {
    MOMENT_SHOOTING_STAR = 0,
    MOMENT_FIREWORK,         // one round firework (gold)
    MOMENT_FORMATION,        // 4 sky lanterns rise as a tetromino
    MOMENT_FIREWORK_PAIR,    // vermilion, jade, 0.35 s apart
    MOMENT_LINE_CLEAR,       // a row of rooftop windows fills, flashes, clears
    MOMENT_TETROMINO,        // a firework shaped like a piece
    MOMENT_FINALE,           // gold, vermilion, jade, 0.3 s apart
    MOMENT_KIND_COUNT
} MenuMomentKind;
typedef struct MenuMoment {
    float start;      // scene seconds into the loop
    float duration;   // the longest it can last (line clears end sooner)
    MenuMomentKind kind;
    int variant;      // which shooting star / which window row
} MenuMoment;
#define MENU_MOMENT_COUNT 9
const MenuMoment *menuSceneMoments(void);
// t wrapped into [0, MENU_SCENE_PERIOD); 0 for NaN or infinity.
float menuSceneWrap(double t);
// The moment playing at scene time t (wrapped), its local time in *local;
// -1 between moments.
int menuSceneMomentAt(float t, float *local);

// The clock: the music's position while the menu theme plays, else GetTime
// with the same period. Switching music -> fallback carries on from where the
// music was; fallback -> music jumps to the music (the track restarts from 0).
// loops counts the wraps (the tetromino firework's piece follows it).
typedef struct MenuSceneClock {
    bool started;
    double offset;    // fallback: t = wrap(now + offset)
    float last;
    unsigned loops;
    bool music;       // the last step followed the music
} MenuSceneClock;
float menuSceneClockStep(MenuSceneClock *c, float musicPos, double now);

// Settings -> Graphics preset (backgroundDetail): 0 static, 1 ambience, 2+ all.
typedef struct MenuSceneFeatures {
    bool animate;     // anything moves at all (twinkle, river, sway)
    bool ambience;    // sky and floating lanterns, fireflies, clouds
    bool moments;     // the scheduled moments
} MenuSceneFeatures;
MenuSceneFeatures menuSceneFeatures(int detail);

#define MENU_SCENE_MAX_HOUSES 64
#define MENU_SCENE_MAX_CAST 3
#define MENU_SCENE_ROW_MAX 14
typedef struct MenuSceneHouse { float x, w, h; int slots; } MenuSceneHouse;
typedef struct MenuSceneLayout {
    int w, h;
    float s, k;          // height scale, scene-object scale
    float calmX;         // left of this nothing moves (button column)
    float bandL;         // design x 600: every event is right of it
    float baseY;         // the town's base (design y 770)
    int houses;
    MenuSceneHouse house[MENU_SCENE_MAX_HOUSES];
    // the line-clear rows: houses [runFirst, runFirst + runCount), both rows
    // share their slots (row 0 the ground floor, row 1 the floor above)
    int runFirst, runCount, runSlots;
    int cast[MENU_SCENE_MAX_CAST];   // character ids with art, left to right
    int castCount;
} MenuSceneLayout;
void menuSceneLayout(int w, int h, MenuSceneLayout *out);
float menuSceneX(const MenuSceneLayout *L, float designX);   // right-anchored, by k
float menuSceneY(const MenuSceneLayout *L, float designY);   // by s
// Window slot j of the line-clear run (row 0 or 1), screen rect.
Rectangle menuSceneRowSlot(const MenuSceneLayout *L, int row, int j);
// The line clear at local time tau: each slot's light (0..1) and the flash.
// Returns the moment's real length (fill + flash + dark + return).
float menuSceneRowState(const MenuSceneLayout *L, int row, float tau, unsigned loop, float maxFill,
                        float *lit, float *flash);
// Cast figure i: where its feet stand and its height.
void menuSceneCastSlot(const MenuSceneLayout *L, int i, Vector2 *feet, float *height);

// Every animated element at ambient time t and scene time sceneT (the
// tests check them against calmX). Returns how many rects were written.
int menuSceneAnimatedRects(const MenuSceneLayout *L, MenuSceneFeatures f, float t, float sceneT, unsigned loop,
                           Rectangle *out, int max);

// Draws the scene (sky gradient excluded; drawFestivalSky does it). t is the
// ambient clock (GetTime); the moments follow the music.
void menuSceneDraw(int detail, int w, int h, float t);
// Screenshot harness: pins both clocks to t seconds (t < 0 lets them run).
void menuScenePin(float t);
#endif
