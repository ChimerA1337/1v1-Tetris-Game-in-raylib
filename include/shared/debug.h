#ifndef SHARED_DEBUG_H
#define SHARED_DEBUG_H
#include <stdbool.h>
#include <stddef.h>
#include "model/gameState.h"
void dbgLog(const char *fmt, ...);
void dbgToggleOverlay(void);
bool dbgOverlayEnabled(void);
void drawDebugOverlay(const char *info);
int dbgLogDump(char *out, size_t cap);
void debugBindGameState(GameState *gs);
void debugCrashReport(const char *reason);
const char *debugCrashDumpString(void);
void debugWebInstall(void);
#ifdef WEB_BUILD
void debugWebError(const char *msg);
#endif
#endif
