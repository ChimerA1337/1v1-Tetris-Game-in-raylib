#ifndef FONTS_H
#define FONTS_H
#include "raylib.h"
#include <stdbool.h>
// Bundled OFL fonts (data/fonts, subset by tools/subset_fonts.sh).
// FACE_DISPLAY = Dela Gothic One: logo, headings, countdown, callouts.
// FACE_UI / FACE_UI_BOLD = Zen Maru Gothic Medium / Bold: UI, body, stats.
typedef enum FontFace {
    FACE_DISPLAY,
    FACE_UI,
    FACE_UI_BOLD,
    FACE_COUNT
} FontFace;
#define TYPE_LOGO 48.0f
#define TYPE_HEADING 28.0f
#define TYPE_BODY 18.0f
#define TYPE_CAPTION 14.0f
#define TYPE_COUNTDOWN 96.0f
// CPU-side glyph metrics only; safe before InitWindow and in headless tests.
bool fontsLoadMetrics(void);
// Metrics plus GPU atlases. Call after InitWindow; missing files fall back to GetFontDefault().
void fontsLoad(void);
void fontsFree(void);
bool fontsHaveMetrics(void);
bool fontsHaveAtlases(void);
bool uiHasGlyph(FontFace face, int codepoint);
// W-312: a copy of one glyph's coverage (grayscale, the largest atlas size),
// for baking it into a texture; an empty image (data NULL) when it is missing.
Image uiGlyphImage(FontFace face, int codepoint);
// Sizes are em sizes in px. Draw positions give the top of the capitals.
float uiCapHeight(FontFace face, float size);
// Top y that centres the cap height of a line inside box.
float uiCenteredY(FontFace face, Rectangle box, float size);
Font uiFont(FontFace face, float size);
float uiTextWidth(FontFace face, const char *text, float size);
// Greedy word wrap at spaces and newlines. Fills up to `max` lines and returns how
// many lines the text needs; a single word wider than maxWidth gets a line of its own.
typedef struct UiLine { int start; int len; } UiLine;
int uiWrapText(FontFace face, const char *text, float size, float maxWidth, UiLine *out, int max);
void uiDrawText(FontFace face, const char *text, Vector2 pos, float size, Color color);
void uiDrawTextCentered(FontFace face, const char *text, Rectangle box, float size, Color color);
float uiFitSize(FontFace face, const char *text, float maxWidth, float size, float minSize);
// Digits drawn into equal-width cells so timers and counters do not jitter.
float uiTabularWidth(FontFace face, const char *text, float size);
void uiDrawTabular(FontFace face, const char *text, Vector2 pos, float size, Color color);
void uiDrawTabularRight(FontFace face, const char *text, float rightX, float y, float size, Color color);
#endif
