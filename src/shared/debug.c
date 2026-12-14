#include "shared/debug.h"
#include "raylib.h"
#include <stdio.h>
#include <stdarg.h>
#include <string.h>

#define DBG_LINES 12
#define DBG_LINE_LEN 192

static char dbgRing[DBG_LINES][DBG_LINE_LEN];
static double dbgTime[DBG_LINES];
static int dbgHead = 0;
static bool dbgOverlay = false;

void dbgLog(const char *fmt, ...) {
    char msg[DBG_LINE_LEN];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(msg, sizeof(msg), fmt, ap);
    va_end(ap);
    double t = IsWindowReady() ? GetTime() : 0.0;
    snprintf(dbgRing[dbgHead], DBG_LINE_LEN, "[%8.3f] %.160s", t, msg);
    dbgTime[dbgHead] = t;
    fprintf(stderr, "%s\n", dbgRing[dbgHead]);
    fflush(stderr);
    dbgHead = (dbgHead + 1) % DBG_LINES;
}

void dbgToggleOverlay(void) { dbgOverlay = !dbgOverlay; }
bool dbgOverlayEnabled(void) { return dbgOverlay; }

void drawDebugOverlay(const char *info) {
    if (!dbgOverlay) return;
    int w = 560, h = 20 + 18 * (DBG_LINES + 4);
    DrawRectangle(8, 8, w, h, (Color){ 0, 0, 0, 190 });
    DrawRectangleLines(8, 8, w, h, (Color){ 80, 255, 120, 255 });
    DrawText("DEBUG (F3)", 16, 14, 16, (Color){ 80, 255, 120, 255 });
    DrawText(info, 16, 34, 14, (Color){ 200, 255, 200, 255 });
    int y = 56;
    for (int i = 0; i < DBG_LINES; i++) {
        int idx = (dbgHead + i) % DBG_LINES;
        DrawText(dbgRing[idx], 16, y, 12, (Color){ 160, 220, 160, 255 });
        y += 16;
    }
}
