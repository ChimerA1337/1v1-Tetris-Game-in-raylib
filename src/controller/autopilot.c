#include "controller/autopilot.h"
#include "shared/settings.h"
#include "controller/input.h"
#include "raylib.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define AP_MAX_EVENTS 4096
#define AP_MAX_LINE 256

typedef struct {
    double t;
    char kind[12];
    char arg[AP_MAX_LINE];
} ApEvent;

static bool active = false;
static ApEvent events[AP_MAX_EVENTS];
static int eventCount = 0;
static int nextEvent = 0;
static double startTime = 0.0;
static int vMouseX = 0, vMouseY = 0;
static bool vMouseDown = false, vMousePressed = false;
static int vHeld[16];
static int vHeldCount = 0;
static int vChars[128];
static int vCharHead = 0, vCharCount = 0;
static int vPressed[32];
static int vPressedCount = 0;

static int keyFromName(const char *name) {
    if (!strcmp(name, "SPACE")) return KEY_SPACE;
    if (!strcmp(name, "ENTER")) return KEY_ENTER;
    if (!strcmp(name, "ESC")) return KEY_ESCAPE;
    if (!strcmp(name, "BACKSPACE")) return KEY_BACKSPACE;
    if (!strcmp(name, "TAB")) return KEY_TAB;
    if (!strcmp(name, "UP")) return KEY_UP;
    if (!strcmp(name, "DOWN")) return KEY_DOWN;
    if (!strcmp(name, "LEFT")) return KEY_LEFT;
    if (!strcmp(name, "RIGHT")) return KEY_RIGHT;
    if (!strcmp(name, "LSHIFT")) return KEY_LEFT_SHIFT;
    if (!strcmp(name, "RSHIFT")) return KEY_RIGHT_SHIFT;
    if (!strcmp(name, "F3")) return KEY_F3;
    if (!strcmp(name, "SLASH")) return KEY_SLASH;
    if (!strcmp(name, "LCTRL")) return KEY_LEFT_CONTROL;
    if (name[0] >= 'A' && name[0] <= 'Z' && name[1] == '\0') return KEY_A + (name[0] - 'A');
    return -1;
}

bool apActive(void) { return active; }

void apInit(void) {
    const char *path = getenv("TETORISU_SCENARIO");
    if (!path) return;
    FILE *f = fopen(path, "r");
    if (!f) { fprintf(stderr, "autopilot: cannot open %s\n", path); return; }
    char line[AP_MAX_LINE];
    while (fgets(line, sizeof(line), f) && eventCount < AP_MAX_EVENTS) {
        char *p = line;
        while (*p == ' ' || *p == '\t') p++;
        if (*p == '#' || *p == '\n' || *p == '\0') continue;
        ApEvent *e = &events[eventCount];
        char kind[12] = {0}, arg[AP_MAX_LINE] = {0};
        if (sscanf(p, "%lf %11s %255[^\n]", &e->t, kind, arg) >= 2) {
            strcpy(e->kind, kind);
            strcpy(e->arg, arg);
            eventCount++;
        }
    }
    fclose(f);
    active = true;
    startTime = GetTime();
    fprintf(stderr, "autopilot: %d events from %s\n", eventCount, path);
}

void apShutdown(void) { active = false; }

static void pressKey(int key) {
    if (vPressedCount < 32) vPressed[vPressedCount++] = key;
}

void apPoll(GameState *gs) {
    double now = GetTime() - startTime;
    vMousePressed = false;
    vPressedCount = 0;
    while (nextEvent < eventCount && events[nextEvent].t <= now) {
        ApEvent *e = &events[nextEvent++];
        if (!strcmp(e->kind, "key")) {
            int k = keyFromName(e->arg);
            if (k >= 0) pressKey(k);
        } else if (!strcmp(e->kind, "type")) {
            for (const char *p = e->arg; *p && vCharCount < 128; p++)
                vChars[vCharCount++] = (unsigned char)*p;
        } else if (!strcmp(e->kind, "keydown")) {
            int k = keyFromName(e->arg);
            if (k >= 0 && vHeldCount < 16) vHeld[vHeldCount++] = k;
        } else if (!strcmp(e->kind, "keyup")) {
            int k = keyFromName(e->arg);
            for (int i = 0; i < vHeldCount; i++)
                if (vHeld[i] == k) { vHeld[i] = vHeld[--vHeldCount]; break; }
        } else if (!strcmp(e->kind, "mouse")) {
            sscanf(e->arg, "%d %d", &vMouseX, &vMouseY);
        } else if (!strcmp(e->kind, "mdown")) {
            vMouseDown = true;
            vMousePressed = true;
        } else if (!strcmp(e->kind, "mup")) {
            vMouseDown = false;
        } else if (!strcmp(e->kind, "click")) {
            sscanf(e->arg, "%d %d", &vMouseX, &vMouseY);
            vMouseDown = true;
            vMousePressed = true;
        } else if (!strcmp(e->kind, "drag")) {
            int x1, y1, x2, y2;
            double dur = 0.3;
            if (sscanf(e->arg, "%d,%d %d,%d %lf", &x1, &y1, &x2, &y2, &dur) >= 4) {
                vMouseDown = true;
                int steps = (int)(dur / 0.016);
                if (steps < 1) steps = 1;
                for (int s = 0; s <= steps; s++) {
                    vMouseX = x1 + (x2 - x1) * s / steps;
                    vMouseY = y1 + (y2 - y1) * s / steps;
                }
                vMouseDown = false;
            }
        }
    }
    Settings *s = gs->settings;
    gs->leftHeld = false;
    gs->rightHeld = false;
    gs->softHeld = false;
    gs->shiftHeld = false;
    for (int i = 0; i < vHeldCount; i++) {
        int k = vHeld[i];
        if (k == s->MoveLeft) gs->leftHeld = true;
        if (k == s->MoveRight) gs->rightHeld = true;
        if (k == s->SoftDrop) gs->softHeld = true;
    }
    gs->shiftHeld = slowDropBindHeld(s, apHeld);
}

bool apHeld(int key) {
    for (int i = 0; i < vHeldCount; i++) if (vHeld[i] == key) return true;
    return false;
}
int uiCharPressed(void) {
    if (!active) return GetCharPressed();
    if (vCharHead < vCharCount) return vChars[vCharHead++];
    return 0;
}
// W-321: while the chat input has the keyboard every key query below reads as
// "not pressed", so no game, menu or Esc-back key fires; the chat reads the
// keys through the *Raw versions. The capture is set once per frame by
// chatFrame, before anything else reads keys.
static bool keyCapture = false;
void uiSetKeyCapture(bool on) { keyCapture = on; }
bool uiKeyCaptured(void) { return keyCapture; }
bool uiKeyDownRaw(int key) {
    return active ? apHeld(key) : IsKeyDown(key);
}
bool uiKeyDown(int key) {
    return keyCapture ? false : uiKeyDownRaw(key);
}
static bool frameDrained = false;
static int frameKeys[32];
static int frameKeyCount = 0;
void uiNewFrame(void) { frameDrained = false; }
static void drainFrameKeys(void) {
    if (frameDrained) return;
    frameDrained = true;
    frameKeyCount = 0;
    int k;
    while ((k = GetKeyPressed()) != 0 && frameKeyCount < 32)
        frameKeys[frameKeyCount++] = k;
}
int uiKeyPressedAny(void) {
    if (keyCapture) return 0;
    if (active) return vPressedCount > 0 ? vPressed[0] : 0;
    drainFrameKeys();
    return frameKeyCount > 0 ? frameKeys[0] : 0;
}
bool uiKeyPressed(int key) {
    return keyCapture ? false : uiKeyPressedRaw(key);
}
bool uiKeyPressedRaw(int key) {
    if (!active) {
        drainFrameKeys();
        if (IsKeyPressed(key)) return true;
        for (int i = 0; i < frameKeyCount; i++)
            if (frameKeys[i] == key) return true;
        return false;
    }
    for (int i = 0; i < vPressedCount; i++)
        if (vPressed[i] == key) return true;
    return false;
}

int uiMouseX(void) { return active ? vMouseX : GetMouseX(); }
int uiMouseY(void) { return active ? vMouseY : GetMouseY(); }
bool uiMousePressed(void) { return active ? vMousePressed : IsMouseButtonPressed(MOUSE_BUTTON_LEFT); }
bool uiMouseDown(void) { return active ? vMouseDown : IsMouseButtonDown(MOUSE_BUTTON_LEFT); }
