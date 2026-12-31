// The menu background's clocks (include/view/menuScene.h).
#include "view/menuScene.h"
#include "shared/music.h"
#include "raylib.h"
#include <math.h>

float menuSceneWrap(double t) {
    if (!isfinite(t)) return 0.0f;
    double r = fmod(t, (double)MENU_SCENE_PERIOD);
    if (r < 0.0) r += MENU_SCENE_PERIOD;
    float f = (float)r;
    return f >= MENU_SCENE_PERIOD ? 0.0f : f;
}
float menuSceneClockStep(MenuSceneClock *c, float musicPos, double now) {
    if (!isfinite(now)) now = 0.0;
    bool music = musicPos >= 0.0f && isfinite(musicPos);
    if (!c->started) c->offset = 0.0;
    float t;
    if (music) {
        t = menuSceneWrap(musicPos);
        c->offset = (double)t - now;   // a later fallback carries on from here
    } else {
        t = menuSceneWrap(now + c->offset);
    }
    if (!c->started) {
        c->started = true;
        double l = music ? 0.0 : floor(now / MENU_SCENE_PERIOD);
        c->loops = l > 0.0 && l < 4e9 ? (unsigned)l : 0u;
    } else if (t < c->last - MENU_SCENE_PERIOD * 0.5f) {
        c->loops++;
    }
    c->last = t;
    c->music = music;
    return t;
}

static float g_pin = -1.0f;
static MenuSceneClock g_clock;
void menuScenePin(float t) { g_pin = t; }
void menuSceneTimes(float *ambient, float *sceneT, unsigned *loop) {
    if (g_pin >= 0.0f) {
        *ambient = g_pin;
        *sceneT = menuSceneWrap(g_pin);
        *loop = (unsigned)(g_pin / MENU_SCENE_PERIOD);
        return;
    }
    double now = GetTime();
    *sceneT = menuSceneClockStep(&g_clock, musicPositionSeconds(), now);
    *loop = g_clock.loops;
    *ambient = (float)now;
}
