#include "view/fonts.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#define ATLAS_COUNT 3
#define GLYPH_PADDING 4
// raylib sizes a font by its full line (ascent + descent = 1.448 em for both
// families); the public API takes em sizes so the type scale reads like CSS px.
#define LINE_RATIO 1.448f
#define ASCENT_EM 1.16f
// Positions passed to the draw calls are the top of the capitals (as with the
// old pixel font), so the drawn line starts ASCENT - capHeight above them.
static const float CAP_EM[FACE_COUNT] = { 0.726f, 0.700f, 0.700f };
typedef struct FaceDef {
    const char *path;
    int sizes[ATLAS_COUNT];
} FaceDef;
static const FaceDef FACES[FACE_COUNT] = {
    [FACE_DISPLAY] = { "data/fonts/DelaGothicOne-Regular.ttf", { 28, 48, 96 } },
    [FACE_UI]      = { "data/fonts/ZenMaruGothic-Medium.ttf", { 14, 18, 28 } },
    [FACE_UI_BOLD] = { "data/fonts/ZenMaruGothic-Bold.ttf",   { 18, 28, 48 } },
};
static const int CODEPOINT_RANGES[][2] = {
    { 0x0020, 0x007E }, { 0x00A0, 0x00FF }, { 0x2013, 0x2014 }, { 0x2018, 0x201D },
    { 0x2022, 0x2022 }, { 0x2026, 0x2026 }, { 0x2190, 0x2193 }, { 0x2605, 0x2605 },
    { 0x5146, 0x5146 }, { 0x9759, 0x9759 }
};
static Font g_fonts[FACE_COUNT][ATLAS_COUNT];
static bool g_faceOk[FACE_COUNT];
static bool g_metrics = false;
static bool g_metricsTried = false;
static bool g_atlases = false;
static int buildCodepoints(int *out, int max) {
    int n = 0;
    for (size_t r = 0; r < sizeof(CODEPOINT_RANGES) / sizeof(CODEPOINT_RANGES[0]); r++)
        for (int cp = CODEPOINT_RANGES[r][0]; cp <= CODEPOINT_RANGES[r][1] && n < max; cp++)
            out[n++] = cp;
    return n;
}
bool fontsLoadMetrics(void) {
    if (g_metrics) return true;
    if (g_metricsTried) return false;
    g_metricsTried = true;
    int codepoints[256];
    int count = buildCodepoints(codepoints, 256);
    for (int face = 0; face < FACE_COUNT; face++) {
        g_faceOk[face] = false;
        if (!FileExists(FACES[face].path)) continue;
        int dataSize = 0;
        unsigned char *data = LoadFileData(FACES[face].path, &dataSize);
        if (data == NULL) continue;
        bool ok = true;
        for (int k = 0; k < ATLAS_COUNT; k++) {
            Font f = { 0 };
            f.baseSize = (int)roundf(FACES[face].sizes[k] * LINE_RATIO);
            f.glyphPadding = GLYPH_PADDING;
            f.glyphs = LoadFontData(data, dataSize, f.baseSize, codepoints, count, FONT_DEFAULT, &f.glyphCount);
            if (f.glyphs == NULL || f.glyphCount == 0) ok = false;
            g_fonts[face][k] = f;
        }
        UnloadFileData(data);
        g_faceOk[face] = ok;
        if (ok) g_metrics = true;
    }
    return g_metrics;
}
void fontsLoad(void) {
    fontsLoadMetrics();
    if (g_atlases || !IsWindowReady()) return;
    for (int face = 0; face < FACE_COUNT; face++) {
        if (!g_faceOk[face]) continue;
        for (int k = 0; k < ATLAS_COUNT; k++) {
            Font *f = &g_fonts[face][k];
            Image atlas = GenImageFontAtlas(f->glyphs, &f->recs, f->glyphCount, f->baseSize, f->glyphPadding, 0);
            f->texture = LoadTextureFromImage(atlas);
            UnloadImage(atlas);
            if (f->texture.id == 0) g_faceOk[face] = false;
            else SetTextureFilter(f->texture, TEXTURE_FILTER_BILINEAR);
        }
    }
    g_atlases = true;
    TraceLog(LOG_INFO, "FONTS: display %s, ui %s, ui bold %s",
             g_faceOk[FACE_DISPLAY] ? "ok" : "fallback", g_faceOk[FACE_UI] ? "ok" : "fallback",
             g_faceOk[FACE_UI_BOLD] ? "ok" : "fallback");
}
void fontsFree(void) {
    for (int face = 0; face < FACE_COUNT; face++) {
        for (int k = 0; k < ATLAS_COUNT; k++) {
            Font *f = &g_fonts[face][k];
            if (f->texture.id != 0) UnloadTexture(f->texture);
            if (f->glyphs != NULL) UnloadFontData(f->glyphs, f->glyphCount);
            free(f->recs);
            *f = (Font){ 0 };
        }
        g_faceOk[face] = false;
    }
    g_metrics = false;
    g_metricsTried = false;
    g_atlases = false;
}
bool fontsHaveMetrics(void) { return g_metrics; }
bool fontsHaveAtlases(void) { return g_atlases; }
// GetGlyphIndex rejects fonts without atlas recs, so headless metrics look glyphs up here.
static int glyphIndex(const Font *f, int codepoint) {
    int fallback = 0;
    for (int i = 0; i < f->glyphCount; i++) {
        if (f->glyphs[i].value == codepoint) return i;
        if (f->glyphs[i].value == '?') fallback = i;
    }
    return fallback;
}
static int atlasIndex(FontFace face, float size) {
    for (int k = 0; k < ATLAS_COUNT; k++)
        if ((float)FACES[face].sizes[k] >= size - 0.5f) return k;
    return ATLAS_COUNT - 1;
}
static bool faceUsable(FontFace face) {
    if (face < 0 || face >= FACE_COUNT) return false;
    fontsLoadMetrics();
    return g_faceOk[face];
}
static bool faceDrawable(FontFace face) {
    return faceUsable(face) && g_atlases;
}
bool uiHasGlyph(FontFace face, int codepoint) {
    if (!faceUsable(face)) return false;
    const Font *f = &g_fonts[face][0];
    const GlyphInfo *g = &f->glyphs[glyphIndex(f, codepoint)];
    return g->value == codepoint && (g->image.width > 0 || codepoint == ' ');
}
Image uiGlyphImage(FontFace face, int codepoint) {
    if (!uiHasGlyph(face, codepoint)) return (Image){ 0 };
    const Font *f = &g_fonts[face][ATLAS_COUNT - 1];
    const GlyphInfo *g = &f->glyphs[glyphIndex(f, codepoint)];
    if (g->value != codepoint || g->image.data == NULL) return (Image){ 0 };
    return ImageCopy(g->image);
}
float uiCapHeight(FontFace face, float size) {
    return faceUsable(face) ? CAP_EM[face] * size : size * 0.7f;
}
Font uiFont(FontFace face, float size) {
    if (!faceDrawable(face)) return GetFontDefault();
    return g_fonts[face][atlasIndex(face, size)];
}
static float fallbackSpacing(float size) {
    return size / 10.0f < 1.0f ? 1.0f : size / 10.0f;
}
static float fallbackWidth(const char *text, float size) {
    if (IsWindowReady()) return MeasureTextEx(GetFontDefault(), text, size, fallbackSpacing(size)).x;
    return 0.65f * size * (float)strlen(text);
}
static float glyphAdvance(const Font *f, int codepoint, float scale) {
    const GlyphInfo *g = &f->glyphs[glyphIndex(f, codepoint)];
    float adv = g->advanceX != 0 ? (float)g->advanceX : (float)(g->image.width + g->offsetX);
    return adv * scale;
}
float uiTextWidth(FontFace face, const char *text, float size) {
    if (text == NULL || text[0] == '\0') return 0.0f;
    if (!faceUsable(face)) return fallbackWidth(text, size);
    const Font *f = &g_fonts[face][atlasIndex(face, size)];
    float scale = size * LINE_RATIO / (float)f->baseSize;
    float widest = 0.0f, line = 0.0f;
    for (int i = 0; text[i] != '\0'; ) {
        int bytes = 0;
        int cp = GetCodepointNext(&text[i], &bytes);
        i += bytes > 0 ? bytes : 1;
        if (cp == '\n') {
            if (line > widest) widest = line;
            line = 0.0f;
            continue;
        }
        line += glyphAdvance(f, cp, scale);
    }
    return line > widest ? line : widest;
}
int uiWrapText(FontFace face, const char *text, float size, float maxWidth, UiLine *out, int max) {
    if (text == NULL) return 0;
    int count = 0, n = (int)strlen(text), i = 0;
    char buf[256];
    while (i < n) {
        int start = i, end = i, best = -1;
        while (end <= n) {
            bool stop = end == n || text[end] == ' ' || text[end] == '\n';
            if (stop) {
                int len = end - start;
                if (len > (int)sizeof(buf) - 1) len = (int)sizeof(buf) - 1;
                memcpy(buf, text + start, len);
                buf[len] = '\0';
                if (best >= 0 && uiTextWidth(face, buf, size) > maxWidth) break;
                best = end;
                if (end == n || text[end] == '\n') break;
            }
            end++;
        }
        if (count < max) { out[count].start = start; out[count].len = best - start; }
        count++;
        i = best;
        if (i < n && (text[i] == ' ' || text[i] == '\n')) i++;
        while (i < n && text[i] == ' ') i++;
    }
    return count;
}
void uiDrawText(FontFace face, const char *text, Vector2 pos, float size, Color color) {
    if (text == NULL || text[0] == '\0') return;
    if (!faceDrawable(face)) {
        if (!IsWindowReady()) return;  // headless / before InitWindow: no GL context to draw with
        Vector2 p = { roundf(pos.x), roundf(pos.y) };
        DrawTextEx(GetFontDefault(), text, p, size, fallbackSpacing(size), color);
        return;
    }
    Vector2 p = { roundf(pos.x), roundf(pos.y - (ASCENT_EM - CAP_EM[face]) * size) };
    DrawTextEx(g_fonts[face][atlasIndex(face, size)], text, p, size * LINE_RATIO, 0.0f, color);
}
void uiDrawTextCentered(FontFace face, const char *text, Rectangle box, float size, Color color) {
    float w = uiTextWidth(face, text, size);
    uiDrawText(face, text, (Vector2){ box.x + (box.width - w) / 2.0f, uiCenteredY(face, box, size) }, size, color);
}
float uiCenteredY(FontFace face, Rectangle box, float size) {
    float capH = faceUsable(face) ? CAP_EM[face] * size : size * 0.7f;
    return box.y + box.height / 2.0f - capH / 2.0f;
}
float uiFitSize(FontFace face, const char *text, float maxWidth, float size, float minSize) {
    while (size > minSize && uiTextWidth(face, text, size) > maxWidth) size -= 1.0f;
    return size;
}
static float digitCell(const Font *f, float scale) {
    float cell = 0.0f;
    for (int d = '0'; d <= '9'; d++) {
        float a = glyphAdvance(f, d, scale);
        if (a > cell) cell = a;
    }
    return cell;
}
float uiTabularWidth(FontFace face, const char *text, float size) {
    if (text == NULL || text[0] == '\0') return 0.0f;
    if (!faceUsable(face)) return fallbackWidth(text, size);
    const Font *f = &g_fonts[face][atlasIndex(face, size)];
    float scale = size * LINE_RATIO / (float)f->baseSize;
    float cell = digitCell(f, scale);
    float w = 0.0f;
    for (int i = 0; text[i] != '\0'; ) {
        int bytes = 0;
        int cp = GetCodepointNext(&text[i], &bytes);
        i += bytes > 0 ? bytes : 1;
        w += (cp >= '0' && cp <= '9') ? cell : glyphAdvance(f, cp, scale);
    }
    return w;
}
void uiDrawTabular(FontFace face, const char *text, Vector2 pos, float size, Color color) {
    if (text == NULL || text[0] == '\0') return;
    if (!faceDrawable(face)) {
        uiDrawText(face, text, pos, size, color);
        return;
    }
    const Font *f = &g_fonts[face][atlasIndex(face, size)];
    float scale = size * LINE_RATIO / (float)f->baseSize;
    float cell = digitCell(f, scale);
    float x = pos.x;
    float top = pos.y - (ASCENT_EM - CAP_EM[face]) * size;
    for (int i = 0; text[i] != '\0'; ) {
        int bytes = 0;
        int cp = GetCodepointNext(&text[i], &bytes);
        i += bytes > 0 ? bytes : 1;
        float adv = glyphAdvance(f, cp, scale);
        bool digit = cp >= '0' && cp <= '9';
        float gx = digit ? x + (cell - adv) / 2.0f : x;
        if (cp != ' ') DrawTextCodepoint(*f, cp, (Vector2){ roundf(gx), roundf(top) }, size * LINE_RATIO, color);
        x += digit ? cell : adv;
    }
}
void uiDrawTabularRight(FontFace face, const char *text, float rightX, float y, float size, Color color) {
    uiDrawTabular(face, text, (Vector2){ rightX - uiTabularWidth(face, text, size), y }, size, color);
}
