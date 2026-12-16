#include "shared/debug.h"
#include "model/replay.h"
#include "raylib.h"
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <time.h>
#ifdef WEB_BUILD
#include <emscripten.h>
#else
#include <sys/stat.h>
#endif

#define DBG_RING_LINES 200
#define DBG_OVERLAY_LINES 12
#define DBG_LINE_LEN 192
#define DBG_DUMP_CAP 32768

static char dbgRing[DBG_RING_LINES][DBG_LINE_LEN];
static int dbgHead = 0;
static bool dbgOverlay = false;
static GameState *dbgGs = NULL;
static char dbgDumpBuf[DBG_DUMP_CAP];

void dbgLog(const char *fmt, ...) {
    char msg[DBG_LINE_LEN];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(msg, sizeof(msg), fmt, ap);
    va_end(ap);
    double t = IsWindowReady() ? GetTime() : 0.0;
    snprintf(dbgRing[dbgHead], DBG_LINE_LEN, "[%8.3f] %.160s", t, msg);
    fprintf(stderr, "%s\n", dbgRing[dbgHead]);
    fflush(stderr);
    dbgHead = (dbgHead + 1) % DBG_RING_LINES;
}

int dbgLogDump(char *out, size_t cap) {
    size_t used = 0;
    for (int i = 0; i < DBG_RING_LINES && used < cap; i++) {
        int idx = (dbgHead + i) % DBG_RING_LINES;
        int n = snprintf(out + used, cap - used, "%s\n", dbgRing[idx]);
        if (n < 0) break;
        used += (size_t)n < cap - used ? (size_t)n : cap - used;
    }
    return (int)used;
}

void dbgToggleOverlay(void) { dbgOverlay = !dbgOverlay; }
bool dbgOverlayEnabled(void) { return dbgOverlay; }

void drawDebugOverlay(const char *info) {
    if (!dbgOverlay) return;
    int w = 560, h = 20 + 18 * (DBG_OVERLAY_LINES + 4);
    DrawRectangle(8, 8, w, h, (Color){ 0, 0, 0, 190 });
    DrawRectangleLines(8, 8, w, h, (Color){ 80, 255, 120, 255 });
    DrawText("DEBUG (F3)", 16, 14, 16, (Color){ 80, 255, 120, 255 });
    DrawText(info, 16, 34, 14, (Color){ 200, 255, 200, 255 });
    int y = 56;
    for (int i = 0; i < DBG_OVERLAY_LINES; i++) {
        int idx = (dbgHead + DBG_RING_LINES - DBG_OVERLAY_LINES + i) % DBG_RING_LINES;
        DrawText(dbgRing[idx], 16, y, 12, (Color){ 160, 220, 160, 255 });
        y += 16;
    }
}

void debugBindGameState(GameState *gs) { dbgGs = gs; }

const char *debugCrashDumpString(void) {
    size_t used = 0;
    int n = snprintf(dbgDumpBuf, DBG_DUMP_CAP, "tetorisu crash dump\n");
    if (n > 0) used = (size_t)n < DBG_DUMP_CAP ? (size_t)n : DBG_DUMP_CAP;
    if (dbgGs != NULL) {
        n = replayDump(dbgGs, dbgDumpBuf + used, DBG_DUMP_CAP - used);
        if (n > 0) used += (size_t)n;
    }
    n = snprintf(dbgDumpBuf + used, DBG_DUMP_CAP - used, "--- dbgLog (last 100) ---\n");
    if (n > 0) used += (size_t)n < DBG_DUMP_CAP - used ? (size_t)n : DBG_DUMP_CAP - used;
    int start = DBG_RING_LINES - 100;
    for (int i = start; i < DBG_RING_LINES && used < DBG_DUMP_CAP; i++) {
        int idx = (dbgHead + i) % DBG_RING_LINES;
        n = snprintf(dbgDumpBuf + used, DBG_DUMP_CAP - used, "%s\n", dbgRing[idx]);
        if (n < 0) break;
        used += (size_t)n < DBG_DUMP_CAP - used ? (size_t)n : DBG_DUMP_CAP - used;
    }
    return dbgDumpBuf;
}

#ifdef WEB_BUILD
EM_JS(void, webCrashOverlayShow, (const char *text), {
    var d = document.getElementById('tetorisu-crash');
    if (!d) {
        d = document.createElement('div');
        d.id = 'tetorisu-crash';
        d.style.cssText = 'position:fixed;left:0;top:0;right:0;max-height:100vh;overflow:auto;background:rgba(30,0,0,0.94);color:#ffb0b0;font:12px monospace;padding:8px;z-index:99999;white-space:pre-wrap;word-break:break-all;';
        document.body.appendChild(d);
    }
    d.textContent = UTF8ToString(text);
    d.style.display = 'block';
});
EM_JS(void, webInstallDebugHooks, (void), {
    if (location.search.indexOf('debug=1') < 0) return;
    window.onerror = function(msg, src, line, col) {
        try { Module.ccall('debugWebError', 'void', ['string'], [String(msg) + ' @ ' + String(src) + ':' + line + ':' + col]); } catch (e) {}
        return false;
    };
    window.addEventListener('unhandledrejection', function(ev) {
        try { Module.ccall('debugWebError', 'void', ['string'], ['unhandledrejection: ' + String(ev.reason)]); } catch (e) {}
    });
    window.__tetorisuCrashDump = function() {
        try { return Module.ccall('debugCrashDumpString', 'string', []); } catch (e) { return String(e); }
    };
});
void debugWebError(const char *msg) { debugCrashReport(msg); }
#endif

void debugCrashReport(const char *reason) {
    const char *dump = debugCrashDumpString();
    fprintf(stderr, "=== tetorisu crash: %s ===\n%s\n", reason, dump);
    fflush(stderr);
#ifdef WEB_BUILD
    webCrashOverlayShow(dump);
#else
    time_t t = time(NULL);
    char dir[64], path[96];
    snprintf(dir, sizeof(dir), "runs/crash_%lld", (long long)t);
    mkdir("runs", 0755);
    mkdir(dir, 0755);
    snprintf(path, sizeof(path), "%s/replay.txt", dir);
    FILE *f = fopen(path, "w");
    if (f) {
        fprintf(f, "crash: %s\n%s", reason, dump);
        fclose(f);
        fprintf(stderr, "replay dump written to %s\n", path);
    }
#endif
}

void debugWebInstall(void) {
#ifdef WEB_BUILD
    webInstallDebugHooks();
#endif
}
