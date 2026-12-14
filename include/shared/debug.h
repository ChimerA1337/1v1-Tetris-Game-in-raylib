#ifndef SHARED_DEBUG_H
#define SHARED_DEBUG_H
#include <stdbool.h>
void dbgLog(const char *fmt, ...);
void dbgToggleOverlay(void);
bool dbgOverlayEnabled(void);
void drawDebugOverlay(const char *info);
#endif
