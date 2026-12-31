#ifndef MENU_SCENE_H
#define MENU_SCENE_H
#include <stdbool.h>
// The menu background's clocks. The background itself is the painted plate
// with code overlays (W-450, W-470: include/view/menuFx.h); this keeps the
// clock they share with the menu theme (W-420).

// One loop of data/music/menu.ogg: 4 passes of 21.943 s, 32 beats each.
#define MENU_SCENE_PERIOD 87.771f
#define MENU_SCENE_PASS 21.943f
#define MENU_SCENE_BEAT (MENU_SCENE_PASS / 32.0f)
// t wrapped into [0, MENU_SCENE_PERIOD); 0 for NaN or infinity.
float menuSceneWrap(double t);

// The clock: the music's position while the menu theme plays, else GetTime
// with the same period. Switching music -> fallback carries on from where the
// music was; fallback -> music jumps to the music (the track restarts from 0).
// loops counts the wraps.
typedef struct MenuSceneClock {
    bool started;
    double offset;    // fallback: t = wrap(now + offset)
    float last;
    unsigned loops;
    bool music;       // the last step followed the music
} MenuSceneClock;
float menuSceneClockStep(MenuSceneClock *c, float musicPos, double now);

// This frame's clocks: ambient (GetTime, for drift and twinkle), the scene
// time in the loop and the loop count (the music clock). Steps the clock, so
// call it once a frame. A pin overrides both.
void menuSceneTimes(float *ambient, float *sceneT, unsigned *loop);
// Screenshot harness: pins both clocks to t seconds (t < 0 lets them run).
void menuScenePin(float t);
#endif
