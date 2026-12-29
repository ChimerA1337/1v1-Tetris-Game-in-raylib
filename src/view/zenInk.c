// W-312: the Ink Zen style's pieces. See include/view/zenInk.h.
#include "view/zenInk.h"
#include "view/fonts.h"
#include "view/theme.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

// ---- noise -------------------------------------------------------------------
static float hash2(int x, int y, unsigned seed) {
    unsigned h = (unsigned)x * 374761393u + (unsigned)y * 668265263u + seed * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    h ^= h >> 16;
    return (float)(h & 0xFFFFFF) / 16777216.0f;
}
static float smooth(float t) { return t * t * (3.0f - 2.0f * t); }
// Value noise, 0..1, one feature every `scale` px.
static float vnoise(float x, float y, float scale, unsigned seed) {
    x /= scale;
    y /= scale;
    int ix = (int)floorf(x), iy = (int)floorf(y);
    float fx = smooth(x - ix), fy = smooth(y - iy);
    float a = hash2(ix, iy, seed), b = hash2(ix + 1, iy, seed);
    float c = hash2(ix, iy + 1, seed), d = hash2(ix + 1, iy + 1, seed);
    return (a + (b - a) * fx) + ((c + (d - c) * fx) - (a + (b - a) * fx)) * fy;
}
static float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
// Soft 1 px edge: 1 inside (d < 0), 0 outside.
static float edge(float d) { return clampf(0.5f - d, 0.0f, 1.0f); }
// Ink that did not take everywhere: a slow mottle and a few dry pinholes.
static float inkTake(float x, float y, unsigned seed, float holes) {
    float mott = vnoise(x, y, 13.0f, seed) * 0.6f + vnoise(x, y, 5.0f, seed + 7) * 0.4f;
    float a = 0.80f + 0.20f * mott;
    float pin = vnoise(x, y, 2.3f, seed + 31);
    if (pin > 1.0f - holes) a *= 0.12f;
    else if (pin > 1.0f - holes * 2.2f) a *= 0.6f;
    return a;
}
static void putRed(Color *px, float a, float x, float y, unsigned seed) {
    if (a <= 0.0f) { *px = (Color){ 0 }; return; }
    float tone = 0.92f + 0.12f * vnoise(x, y, 9.0f, seed + 3);   // thicker ink is a touch darker
    Color r = ZEN_SEAL_RED;
    *px = (Color){ (unsigned char)clampf(r.r * tone, 0, 255), (unsigned char)clampf(r.g * tone, 0, 255),
                   (unsigned char)clampf(r.b * tone, 0, 255), (unsigned char)clampf(a * 255.0f, 0, 255) };
}

// ---- the 静 seal -------------------------------------------------------------
Image zenInkBakeSeal(int size, bool *hasGlyph) {
    int S = size < 32 ? 32 : size;
    Image img = GenImageColor(S, S, BLANK);
    Color *px = (Color *)img.data;
    // the glyph, scaled into the square
    Image glyph = uiGlyphImage(FACE_DISPLAY, 0x9759);
    bool ok = glyph.data != NULL && glyph.width > 0 && glyph.height > 0;
    int gx = 0, gy = 0;
    if (ok) {
        ImageFormat(&glyph, PIXELFORMAT_UNCOMPRESSED_GRAYSCALE);
        float box = S * 0.66f;
        float k = box / (float)(glyph.width > glyph.height ? glyph.width : glyph.height);
        int gw = (int)(glyph.width * k), gh = (int)(glyph.height * k);
        if (gw < 1) gw = 1;
        if (gh < 1) gh = 1;
        ImageResize(&glyph, gw, gh);
        gx = (S - gw) / 2;
        gy = (S - gh) / 2;
    }
    if (hasGlyph) *hasGlyph = ok;
    const unsigned seed = 0x5EA1u;
    float c = S / 2.0f;
    float half = S * 0.455f, thick = S * 0.085f;
    for (int y = 0; y < S; y++)
        for (int x = 0; x < S; x++) {
            float fx = x + 0.5f, fy = y + 0.5f;
            // the border: a square ring whose edges wander like a hand-cut seal
            float d = fmaxf(fabsf(fx - c), fabsf(fy - c));
            float outer = half + (vnoise(fx, fy, 7.0f, seed) - 0.5f) * S * 0.035f +
                          (vnoise(fx, fy, 2.0f, seed + 1) - 0.5f) * S * 0.014f;
            float inner = half - thick + (vnoise(fx, fy, 6.0f, seed + 2) - 0.5f) * S * 0.03f;
            float ring = fminf(edge(d - outer), edge(inner - d));
            // chips out of the border's outside edge
            if (vnoise(fx, fy, 4.0f, seed + 9) > 0.86f && d > half - thick * 0.45f) ring *= 0.15f;
            float g = 0.0f;
            if (ok) {
                int lx = x - gx, ly = y - gy;
                if (lx >= 0 && ly >= 0 && lx < glyph.width && ly < glyph.height)
                    g = ((unsigned char *)glyph.data)[ly * glyph.width + lx] / 255.0f;
            }
            float a = fmaxf(ring, g);
            // the stamp was pressed harder at the lower left
            float press = 0.86f + 0.14f * clampf(((S - fx) + fy) / (2.0f * S) * 1.4f, 0.0f, 1.0f);
            putRed(&px[y * S + x], a * press * inkTake(fx, fy, seed, 0.05f), fx, fy, seed);
        }
    if (glyph.data != NULL) UnloadImage(glyph);
    return img;
}

// ---- the hanko box -----------------------------------------------------------
Image zenInkBakeHanko(int w, int h) {
    int W = w < 32 ? 32 : w, H = h < 24 ? 24 : h;
    Image img = GenImageColor(W, H, BLANK);
    Color *px = (Color *)img.data;
    const unsigned seed = 0x4A2Cu;
    float m = 4.0f;                    // room for the edge to wander
    float amp = fminf(W, H) * 0.035f;
    float line = fminf(W, H) * 0.085f; // the knocked-out line's inset
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            float fx = x + 0.5f, fy = y + 0.5f;
            // distance in from each side, each edge wandering on its own
            float l = fx - m - (vnoise(0, fy, 6.0f, seed) - 0.3f) * amp;
            float r = (W - fx) - m - (vnoise(1, fy, 6.0f, seed + 1) - 0.3f) * amp;
            float t = fy - m - (vnoise(fx, 0, 6.0f, seed + 2) - 0.3f) * amp;
            float b = (H - fy) - m - (vnoise(fx, 1, 6.0f, seed + 3) - 0.3f) * amp;
            float in = fminf(fminf(l, r), fminf(t, b));
            float a = edge(-in);
            if (in < 3.0f && vnoise(fx, fy, 3.0f, seed + 5) > 0.8f) a *= 0.2f;   // a frayed rim
            // the thin line knocked out of the ink, a little inside the edge
            float ld = fabsf(in - line);
            float knock = ld < 1.1f ? 0.08f : (ld < 1.9f ? 0.55f : 1.0f);
            if (vnoise(fx, fy, 5.0f, seed + 8) > 0.82f) knock = fmaxf(knock, 0.7f);   // where the line broke
            putRed(&px[y * W + x], a * knock * inkTake(fx, fy, seed, 0.03f), fx, fy, seed);
        }
    return img;
}

// ---- runtime shapes ------------------------------------------------------------
static unsigned g_shapeRng;
static float srnd(void) {
    g_shapeRng = g_shapeRng * 1664525u + 1013904223u;
    return (float)((g_shapeRng >> 8) & 0xFFFFFF) / 16777216.0f;
}
static float srange(float a, float b) { return a + (b - a) * srnd(); }
// raylib wants triangles counter-clockwise on screen; take them either way.
static void tri(Vector2 a, Vector2 b, Vector2 c, Color col) {
    float cross = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
    if (cross > 0) DrawTriangle(a, c, b, col);
    else DrawTriangle(a, b, c, col);
}
static Vector2 polar(Vector2 c, float a, float d) { return (Vector2){ c.x + cosf(a) * d, c.y + sinf(a) * d }; }

void zenInkDrawSplat(Vector2 c, float r, float grow, float run, unsigned seed, float alpha) {
    if (alpha <= 0.0f || r <= 0.0f) return;
    g_shapeRng = seed * 2654435761u + 0x9E37u;
    grow = clampf(grow, 0.0f, 1.0f);
    float spread = 0.45f + 0.55f * grow;
    Color ink = ColorAlpha(THEME_SUMI, 0.94f * alpha);
    // the core: overlapping lobes, never a clean disc
    DrawCircleV(c, r * (0.72f + 0.18f * grow), ink);
    int lobes = 3 + (int)(srnd() * 2.0f);
    for (int i = 0; i < lobes; i++) {
        float a = srange(0, 6.2832f), d = r * srange(0.25f, 0.5f) * spread;
        DrawCircleV(polar(c, a, d), r * srange(0.45f, 0.7f), ink);
    }
    // spikes thrown out of it, each ending in a bead
    int spikes = 5 + (int)(srnd() * 4.0f);
    for (int i = 0; i < spikes; i++) {
        float a = srange(0, 6.2832f);
        float len = r * srange(1.15f, 2.0f) * spread;
        float wid = r * srange(0.16f, 0.32f);
        Vector2 base = polar(c, a, r * 0.45f);
        Vector2 tip = polar(c, a, len);
        Vector2 n = { -sinf(a) * wid, cosf(a) * wid };
        tri((Vector2){ base.x + n.x, base.y + n.y }, (Vector2){ base.x - n.x, base.y - n.y }, tip, ink);
        if (srnd() < 0.6f) DrawCircleV(polar(c, a, len + r * 0.12f), r * srange(0.09f, 0.18f), ink);
    }
    // droplets flung clear of it
    int drops = 4 + (int)(srnd() * 4.0f);
    for (int i = 0; i < drops; i++) {
        float a = srange(0, 6.2832f), d = r * srange(1.5f, 2.45f) * spread;
        DrawCircleV(polar(c, a, d), r * srange(0.06f, 0.16f), ColorAlpha(THEME_SUMI, 0.9f * alpha));
    }
    // ink running down out of the bottom: one or two drips
    int runs = srnd() < 0.55f ? 1 : 2;
    run = clampf(run, 0.0f, 1.0f);
    for (int i = 0; i < runs && run > 0.02f; i++) {
        float x = c.x + r * srange(-0.45f, 0.45f);
        float w = r * srange(0.14f, 0.24f);
        float len = r * srange(0.9f, 1.55f) * run;
        float y0 = c.y + r * 0.45f;
        DrawRectangleRec((Rectangle){ x - w / 2, y0, w, len }, ink);
        DrawCircleV((Vector2){ x, y0 + len }, w * 0.85f, ink);
    }
    // a darker heart where the ink pooled
    DrawCircleV(c, r * 0.42f, ColorAlpha((Color){ 0x05, 0x04, 0x08, 0xFF }, 0.35f * alpha));
}

void zenInkDrawDrip(Vector2 p, Vector2 v, float r, float alpha) {
    if (alpha <= 0.0f || r <= 0.0f) return;
    Color ink = ColorAlpha(THEME_SUMI, 0.92f * alpha);
    float sp = sqrtf(v.x * v.x + v.y * v.y);
    if (sp > 1.0f) {
        float len = clampf(sp * 0.022f, r * 0.8f, r * (ZEN_DRIP_EXTENT - 0.05f));
        Vector2 d = { -v.x / sp, -v.y / sp };
        Vector2 n = { -d.y * r * 0.82f, d.x * r * 0.82f };
        tri((Vector2){ p.x + n.x, p.y + n.y }, (Vector2){ p.x - n.x, p.y - n.y },
            (Vector2){ p.x + d.x * len, p.y + d.y * len }, ink);
    }
    DrawCircleV(p, r, ink);
}

void zenInkDrawScrap(Vector2 c, float r, float rot, float flip, unsigned seed, float alpha) {
    if (alpha <= 0.0f || r <= 0.0f) return;
    g_shapeRng = seed * 2246822519u + 0x51EDu;
    enum { N = 11 };
    Vector2 pts[N];
    float sx = 0.25f + 0.75f * fabsf(cosf(flip));     // turning over in the air
    float aspect = srange(0.55f, 0.9f);
    float cr = cosf(rot * DEG2RAD), sr = sinf(rot * DEG2RAD);
    for (int i = 0; i < N; i++) {
        float a = 6.2832f * i / N + srange(-0.18f, 0.18f);
        // a torn edge: long runs with sharp bites out of them
        float d = r * (i % 2 ? srange(0.62f, 0.86f) : srange(0.85f, 1.15f));
        float lx = cosf(a) * d * sx, ly = sinf(a) * d * aspect;
        pts[i] = (Vector2){ c.x + lx * cr - ly * sr, c.y + lx * sr + ly * cr };
    }
    bool back = cosf(flip) < 0;
    Color fill = back ? (Color){ 0xE2, 0xD9, 0xC4, 0xFF } : (Color){ 0xF6, 0xF0, 0xE2, 0xFF };
    Color rim = (Color){ 0xBF, 0xB3, 0x99, 0xFF };
    // a soft shadow so it reads over paper as well as over the dark well
    Vector2 off = { r * 0.12f, r * 0.16f };
    for (int i = 0; i < N; i++) {
        Vector2 a = pts[i], b = pts[(i + 1) % N];
        tri((Vector2){ c.x + off.x, c.y + off.y }, (Vector2){ a.x + off.x, a.y + off.y }, (Vector2){ b.x + off.x, b.y + off.y },
            ColorAlpha(THEME_SUMI, 0.18f * alpha));
    }
    for (int i = 0; i < N; i++) tri(c, pts[i], pts[(i + 1) % N], ColorAlpha(fill, alpha));
    // the fibrous torn rim
    for (int i = 0; i < N; i++) DrawLineEx(pts[i], pts[(i + 1) % N], fmaxf(1.0f, r * 0.09f), ColorAlpha(rim, 0.85f * alpha));
    // now and then a fleck of ink caught on it
    if (srnd() < 0.35f)
        DrawCircleV((Vector2){ c.x + srange(-0.3f, 0.3f) * r * sx, c.y + srange(-0.25f, 0.25f) * r }, r * 0.14f,
                    ColorAlpha(THEME_SUMI, 0.7f * alpha));
}

void zenInkDrawFleck(Vector2 c, float r, float rot, Color color, float alpha) {
    if (alpha <= 0.0f || r <= 0.0f) return;
    float a = rot * DEG2RAD;
    Vector2 p[4];
    for (int i = 0; i < 4; i++) p[i] = polar(c, a + i * 1.5708f, i % 2 ? r * 0.55f : r * 1.45f);
    Color col = ColorAlpha(color, alpha);
    tri(p[0], p[1], p[2], col);
    tri(p[0], p[2], p[3], col);
    DrawCircleV(c, r * 0.45f, ColorAlpha(WHITE, 0.5f * alpha));
}
