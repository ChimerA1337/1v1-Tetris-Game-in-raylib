#include "view/backgrounds.h"
#include "view/theme.h"
#include <math.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static Texture2D bgTex[MAX_BACKGROUNDS];
static int bgCount = 0;
static int bgIndex = 0;
static bool bgLoaded = false;
static int cmpName(const void *a, const void *b) {
    return strcmp((const char *)a, (const char *)b);
}
void backgroundsLoad(void) {
    if (bgLoaded) return;
    bgLoaded = true;
    bgCount = 0;
    if (!IsWindowReady()) return;
    DIR *d = opendir("data/backgrounds");
    if (d == NULL) return;
    static char names[MAX_BACKGROUNDS][128];
    struct dirent *e;
    while ((e = readdir(d)) != NULL && bgCount < MAX_BACKGROUNDS) {
        size_t l = strlen(e->d_name);
        if (l < 5 || l >= sizeof(names[0]) || strcmp(e->d_name + l - 4, ".png") != 0) continue;
        memcpy(names[bgCount], e->d_name, l + 1);
        bgCount++;
    }
    closedir(d);
    qsort(names, (size_t)bgCount, sizeof(names[0]), cmpName);
    int valid = 0;
    for (int i = 0; i < bgCount; i++) {
        char path[160];
        snprintf(path, sizeof(path), "data/backgrounds/%s", names[i]);
        Texture2D t = LoadTexture(path);
        if (t.id != 0) {
            bgTex[valid++] = t;
        }
    }
    bgCount = valid;
    bgIndex = 0;
}
void backgroundsFree(void) {
    if (!bgLoaded) return;
    for (int i = 0; i < bgCount; i++)
        if (bgTex[i].id != 0) UnloadTexture(bgTex[i]);
    bgCount = 0;
    bgIndex = 0;
    bgLoaded = false;
}
int backgroundsCount(void) { return bgCount; }
void backgroundsAdvance(void) {
    if (bgCount > 0) bgIndex = (bgIndex + 1) % bgCount;
}
int backgroundDetail(const Settings *settings) {
    if (settings == NULL) return 0;
    if (settings->GraphicsPreset >= 0 && settings->GraphicsPreset <= 3) return settings->GraphicsPreset;
    return settings->GlowEnabled ? 2 : 1;
}
static float hash01(unsigned i) {
    i *= 2654435761u;
    i ^= i >> 15;
    i *= 2246822519u;
    i ^= i >> 13;
    return (float)(i & 0xFFFFFFu) / 16777216.0f;
}
// Two strings of paper lanterns across the top band of the screen. Positions
// are pure functions of (screen, time) so tests can check where they go.
typedef struct LanternString { float x0, y0, x1, y1, sag; int count; } LanternString;
// Strings hang in the top strip above the boards and leave the centre (timer)
// and the top-left Back button clear.
static LanternString lanternString(int i, int w, int h) {
    if (i == 0) return (LanternString){ 0.13f * w, 0.020f * h, 0.40f * w, 0.010f * h, 0.026f * h, 6 };
    return (LanternString){ 0.60f * w, 0.010f * h, 1.02f * w, 0.026f * h, 0.030f * h, 8 };
}
static Vector2 stringPoint(LanternString L, float u, float sway) {
    return (Vector2){ L.x0 + (L.x1 - L.x0) * u,
                      L.y0 + (L.y1 - L.y0) * u + (L.sag + sway) * 4.0f * u * (1.0f - u) };
}
static float stringSway(int i, float t) { return 0.006f * sinf(t * 2.0f * PI / 4.0f + i * 1.3f); }
int festivalLanterns(int w, int h, float t, FestivalLantern *out, int max) {
    int n = 0;
    float scale = h / 900.0f;
    for (int si = 0; si < FESTIVAL_STRINGS; si++) {
        LanternString L = lanternString(si, w, h);
        for (int k = 0; k < L.count && n < max; k++) {
            float u = (k + 0.5f) / L.count;
            Vector2 hang = stringPoint(L, u, stringSway(si, t) * h);
            // pendulum sway, period ~4 s, a little phase shift per lantern
            float a = 0.12f * sinf(t * 2.0f * PI / 4.0f + si * 1.3f + k * 0.55f);
            float rx = (10.0f + 3.0f * hash01(si * 31u + k)) * scale;
            float ry = rx * 1.3f;
            float cord = 8.0f * scale + ry;
            out[n].hang = hang;
            out[n].center = (Vector2){ hang.x + sinf(a) * cord, hang.y + cosf(a) * cord };
            out[n].rx = rx;
            out[n].ry = ry;
            out[n].tone = (si * 5 + k) % 3;
            n++;
        }
    }
    return n;
}
static Color lanternTone(int tone) {
    if (tone == 0) return THEME_VERMILION;
    if (tone == 1) return THEME_GOLD;
    return THEME_CREAM;
}
static void drawLantern(const FestivalLantern *l, int detail, float t, int seed) {
    Color base = lanternTone(l->tone);
    float flicker = 0.85f + 0.15f * sinf(t * (1.7f + hash01(seed) * 1.3f) + seed);
    Color ink = (Color){ 0x10, 0x10, 0x22, 0xD0 };
    DrawLineEx(l->hang, (Vector2){ l->center.x, l->center.y - l->ry }, 1.0f, ColorAlpha(THEME_CREAM_DIM, 0.35f));
    if (detail >= 1)
        DrawCircleGradient(l->center, l->ry * 2.4f,
                           ColorAlpha(base, 0.16f * flicker), ColorAlpha(base, 0.0f));
    DrawEllipseV(l->center, l->rx, l->ry, ColorAlpha(themeScale(base, 0.78f), 0.80f));
    DrawEllipseV((Vector2){ l->center.x, l->center.y + l->ry * 0.08f }, l->rx * 0.6f, l->ry * 0.68f,
                ColorAlpha(themeLighten(base, 0.30f), 0.45f * flicker));
    for (int r = -1; r <= 1; r += 2) {
        float yy = l->center.y + r * l->ry * 0.45f;
        float hw = l->rx * 0.89f;
        DrawLineEx((Vector2){ l->center.x - hw, yy }, (Vector2){ l->center.x + hw, yy }, 1.0f,
                   ColorAlpha(themeScale(base, 0.45f), 0.55f));
    }
    DrawRectangleRec((Rectangle){ l->center.x - l->rx * 0.55f, l->center.y - l->ry - 2.0f, l->rx * 1.1f, 3.0f }, ink);
    DrawRectangleRec((Rectangle){ l->center.x - l->rx * 0.55f, l->center.y + l->ry - 1.0f, l->rx * 1.1f, 3.0f }, ink);
    if (detail >= 1)
        DrawLineEx((Vector2){ l->center.x, l->center.y + l->ry + 2.0f },
                   (Vector2){ l->center.x, l->center.y + l->ry + 8.0f }, 1.5f, ColorAlpha(base, 0.5f));
}
void drawFestivalSky(int w, int h) {
    if (!IsWindowReady()) return;
    DrawRectangleGradientV(0, 0, w, h, THEME_SKY_LOW, THEME_SKY);
}
void drawFestivalBackground(const Settings *settings, int w, int h, float t, bool lanterns) {
    if (!IsWindowReady()) return;
    int detail = backgroundDetail(settings);
    float scale = h / 900.0f;
    // stars, denser near the top
    int stars = 40 + 30 * detail;
    for (int i = 0; i < stars; i++) {
        float sx = hash01(i * 7u + 1u) * w;
        float sy = hash01(i * 13u + 5u);
        sy = sy * sy * h * 0.6f;
        float a = 0.18f + 0.45f * hash01(i * 3u + 9u);
        if (detail >= 1) a *= 0.65f + 0.35f * sinf(t * (0.6f + hash01(i * 5u) * 1.4f) + i);
        float sz = hash01(i * 11u + 2u) > 0.85f ? 2.0f : 1.0f;
        DrawRectangleRec((Rectangle){ sx, sy, sz, sz }, ColorAlpha(THEME_CREAM, a));
    }
    // warm festival glow rising from the horizon
    int gy = (int)(h * 0.62f);
    DrawRectangleGradientV(0, gy, w, h - gy, ColorAlpha(THEME_VERMILION, 0.0f), ColorAlpha(THEME_VERMILION, 0.10f));
    // academy roofline silhouette
    Color roof = (Color){ 0x06, 0x08, 0x16, 0xFF };
    float x = -20.0f * scale;
    for (unsigned i = 0; x < w; i++) {
        float bw = (90.0f + 120.0f * hash01(i * 17u + 3u)) * scale;
        float bh = (36.0f + 70.0f * hash01(i * 19u + 7u)) * scale;
        float top = h - bh;
        DrawRectangleRec((Rectangle){ x, top, bw, bh }, roof);
        float eave = 10.0f * scale;
        DrawTriangle((Vector2){ x - eave, top }, (Vector2){ x + bw + eave, top },
                     (Vector2){ x + bw * 0.5f, top - bh * 0.35f }, roof);
        if (detail >= 2) {
            int wins = (int)(bw / (22.0f * scale));
            for (int k = 0; k < wins; k++)
                if (hash01(i * 23u + k) > 0.55f)
                    DrawRectangleRec((Rectangle){ x + 10.0f * scale + k * 22.0f * scale, top + bh * 0.35f,
                                                  5.0f * scale, 7.0f * scale },
                                     ColorAlpha(THEME_GOLD, 0.35f));
        }
        x += bw + (6.0f + 30.0f * hash01(i * 29u + 1u)) * scale;
    }
    if (!lanterns) return;
    // lantern strings
    for (int si = 0; si < FESTIVAL_STRINGS; si++) {
        LanternString L = lanternString(si, w, h);
        float sway = stringSway(si, t) * h;
        Vector2 prev = stringPoint(L, 0.0f, sway);
        for (int k = 1; k <= 24; k++) {
            Vector2 p = stringPoint(L, k / 24.0f, sway);
            DrawLineEx(prev, p, 1.5f, ColorAlpha(THEME_CREAM_DIM, 0.30f));
            prev = p;
        }
    }
    FestivalLantern ls[FESTIVAL_MAX_LANTERNS];
    int n = festivalLanterns(w, h, t, ls, FESTIVAL_MAX_LANTERNS);
    for (int i = 0; i < n; i++) drawLantern(&ls[i], detail, t, i);
}
// The sky is always drawn; the Backgrounds setting adds the festival scene (or
// a custom data/backgrounds/*.png when one is installed).
void drawBackgroundIfEnabled(Settings *settings, int screenW, int screenH, bool lanterns) {
    drawFestivalSky(screenW, screenH);
    if (settings == NULL || !settings->BackgroundsEnabled) return;
    if (bgCount == 0 || bgIndex < 0 || bgIndex >= bgCount || bgTex[bgIndex].id == 0) {
        drawFestivalBackground(settings, screenW, screenH, (float)GetTime(), lanterns);
        return;
    }
    Texture2D t = bgTex[bgIndex];
    float scale = (float)screenW / (float)t.width;
    if ((float)screenH / (float)t.height > scale) scale = (float)screenH / (float)t.height;
    Rectangle dest = { ((float)screenW - t.width * scale) / 2.0f,
                       ((float)screenH - t.height * scale) / 2.0f,
                       t.width * scale, t.height * scale };
    DrawTexturePro(t, (Rectangle){ 0, 0, (float)t.width, (float)t.height },
                   dest, (Vector2){ 0, 0 }, 0.0f, WHITE);
}
