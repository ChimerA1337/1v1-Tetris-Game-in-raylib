#include "view/backgrounds.h"
#include "view/theme.h"
#include "view/menuScene.h"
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
void menuPlateFree(void);
void backgroundsFree(void) {
    menuPlateFree();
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
float festivalHash01(unsigned i) { return hash01(i); }
// Strings of paper lanterns across the top band of the screen. Positions are
// pure functions of (screen, time) so tests can check where they go.
typedef struct LanternString { float x0, y0, x1, y1, sag; int count; } LanternString;
// The UI is laid out in fixed pixels from the top-left at every resolution
// (Back at x 20..188, boards from StartY 100, menu titles centred on x 800),
// while the match timer is centred on the screen. So the strings use fixed
// pixel sizes too: they start right of Back, leave a gap round x = w/2 and
// x = 800, and hang in the top ~90 px. At 1600x900 this is two strings,
// 208..640 (6 lanterns) and 960..1632 (8).
#define LANTERN_LEFT_X 208.0f
#define LANTERN_GAP_HALF 160.0f
#define LANTERN_MIN_STRING 140.0f
static int lanternStrings(int w, LanternString *out, int max) {
    float c1 = w / 2.0f < 800.0f ? w / 2.0f : 800.0f, c2 = w / 2.0f < 800.0f ? 800.0f : w / 2.0f;
    float gaps[2][2] = { { c1 - LANTERN_GAP_HALF, c1 + LANTERN_GAP_HALF }, { c2 - LANTERN_GAP_HALF, c2 + LANTERN_GAP_HALF } };
    int gapCount = 2;
    if (gaps[1][0] <= gaps[0][1]) { gaps[0][1] = gaps[1][1]; gapCount = 1; }
    float x = LANTERN_LEFT_X, right = w + 32.0f;
    int n = 0;
    for (int g = 0; g <= gapCount && n < max; g++) {
        float end = g < gapCount ? gaps[g][0] : right;
        if (end - x >= LANTERN_MIN_STRING) {
            float spacing = n == 0 ? 72.0f : 84.0f;
            int count = (int)((end - x) / spacing + 0.5f);
            if (count < 2) count = 2;
            out[n] = n % 2 == 0 ? (LanternString){ x, 18.0f, end, 9.0f, 23.4f, count }
                                : (LanternString){ x, 9.0f, end, 23.4f, 27.0f, count };
            n++;
        }
        if (g < gapCount && gaps[g][1] > x) x = gaps[g][1];
    }
    return n;
}
static Vector2 stringPoint(LanternString L, float u, float sway) {
    return (Vector2){ L.x0 + (L.x1 - L.x0) * u,
                      L.y0 + (L.y1 - L.y0) * u + (L.sag + sway) * 4.0f * u * (1.0f - u) };
}
static float stringSway(int i, float t) { return 5.4f * sinf(t * 2.0f * PI / 4.0f + i * 1.3f); }
// HUD rects of the current screen that lanterns must stay off (main.c fills
// these each frame before drawing the background).
static Rectangle g_avoid[FESTIVAL_MAX_AVOID];
static int g_avoidCount = 0;
void festivalAvoidReset(void) { g_avoidCount = 0; }
void festivalAvoid(Rectangle r) {
    if (g_avoidCount < FESTIVAL_MAX_AVOID && r.width > 0 && r.height > 0) g_avoid[g_avoidCount++] = r;
}
// Everything a lantern can cover while it swings. The pendulum moves the body
// ~1.3 px sideways (inside the 4 px pad); the string itself sways vertically by
// up to 5.4 px, so the reach grows by that margin on both ends (W-150: a
// lantern is shown fully or not at all, never half-covered by the HUD).
#define LANTERN_SWING_PX 5.4f
Rectangle festivalLanternReach(const FestivalLantern *rest) {
    float top = rest->hang.y - 6.0f - LANTERN_SWING_PX;
    float bottom = rest->center.y + rest->ry + 6.0f + LANTERN_SWING_PX;
    return (Rectangle){ rest->center.x - rest->rx - 4.0f, top, 2.0f * rest->rx + 8.0f, bottom - top };
}
static bool overlapsAny(Rectangle r, const Rectangle *avoid, int nAvoid, float pad) {
    for (int i = 0; i < nAvoid; i++) {
        Rectangle a = { avoid[i].x - pad, avoid[i].y - pad, avoid[i].width + 2 * pad, avoid[i].height + 2 * pad };
        if (CheckCollisionRecs(r, a)) return true;
    }
    return false;
}
int festivalLanterns(int w, int h, float t, const Rectangle *avoid, int nAvoid, FestivalLantern *out, int max) {
    (void)h;
    int n = 0;
    float scale = 1.0f;
    LanternString strings[FESTIVAL_MAX_STRINGS];
    int ns = lanternStrings(w, strings, FESTIVAL_MAX_STRINGS);
    for (int si = 0; si < ns; si++) {
        LanternString L = strings[si];
        for (int k = 0; k < L.count && n < max; k++) {
            float u = (k + 0.5f) / L.count;
            Vector2 hang = stringPoint(L, u, stringSway(si, t));
            // pendulum sway, period ~4 s, +-3 degrees, a little phase shift per lantern
            float a = 0.052f * sinf(t * 2.0f * PI / 4.0f + si * 1.3f + k * 0.55f);
            float rx = (10.0f + 3.0f * hash01(si * 31u + k)) * scale;
            float ry = rx * 1.3f;
            float cord = 8.0f * scale + ry;
            if (nAvoid > 0) {
                // decide on the rest pose, so a lantern never pops in or out as it swings
                FestivalLantern rest = { stringPoint(L, u, 0.0f), { 0, 0 }, rx, ry, 0 };
                rest.center = (Vector2){ rest.hang.x, rest.hang.y + cord };
                if (overlapsAny(festivalLanternReach(&rest), avoid, nAvoid, 4.0f)) continue;
            }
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
// W-146: the lanterns are lit. Paper body is cream (vermilion lanterns keep
// their red paper); the additive glow is gold, vermilion for the red ones.
Color festivalLanternBody(int tone) {
    return tone == 2 ? THEME_CREAM : lanternTone(tone);
}
Color festivalLanternGlow(int tone) {
    return tone == 0 ? THEME_VERMILION : THEME_GOLD;
}
static float g_heat = 0.0f;
void festivalSetHeat(float heat) { g_heat = heat < 0 ? 0 : (heat > 1 ? 1 : heat); }
float festivalHeat(void) { return g_heat; }
static Color fadeC(Color c, float a) { c.a = (unsigned char)(c.a * a); return c; }
static void drawLantern(const FestivalLantern *l, int detail, float t, int seed, float alpha) {
    Color base = festivalLanternBody(l->tone);
    Color glow = festivalLanternGlow(l->tone);
    float flicker = 0.85f + 0.15f * sinf(t * (1.7f + hash01(seed) * 1.3f) + seed);
    // W-361: in the finale the flames grow, warmer and more restless
    float heat = g_heat;
    if (heat > 0) {
        glow = ColorLerp(glow, THEME_VERMILION, 0.5f * heat);
        flicker *= 1.0f + 0.12f * heat * sinf(t * 7.3f + seed * 1.7f);
    }
    Color ink = (Color){ 0x10, 0x10, 0x22, 0xD0 };
    if (l->hang.y < l->center.y - l->ry - 0.5f)
        DrawLineEx(l->hang, (Vector2){ l->center.x, l->center.y - l->ry }, 1.0f, ColorAlpha(THEME_CREAM_DIM, 0.35f * alpha));
    if (detail >= 1) {
        BeginBlendMode(BLEND_ADDITIVE);
        DrawCircleGradient(l->center, l->ry * (2.0f + 1.2f * heat),
                           ColorAlpha(glow, (0.25f + 0.2f * heat) * flicker * alpha), ColorAlpha(glow, 0.0f));
        EndBlendMode();
    }
    DrawEllipseV(l->center, l->rx, l->ry, fadeC(base, alpha));
    DrawEllipseV((Vector2){ l->center.x, l->center.y + l->ry * 0.08f }, l->rx * (0.6f + 0.15f * heat),
                 l->ry * (0.68f + 0.14f * heat), ColorAlpha(themeLighten(base, 0.35f + 0.2f * heat), 0.85f * flicker * alpha));
    for (int r = -1; r <= 1; r += 2) {
        float yy = l->center.y + r * l->ry * 0.45f;
        float hw = l->rx * 0.89f;
        DrawLineEx((Vector2){ l->center.x - hw, yy }, (Vector2){ l->center.x + hw, yy }, 1.0f,
                   ColorAlpha(themeScale(base, 0.55f), 0.60f * alpha));
    }
    DrawRectangleRec((Rectangle){ l->center.x - l->rx * 0.55f, l->center.y - l->ry - 2.0f, l->rx * 1.1f, 3.0f }, fadeC(ink, alpha));
    DrawRectangleRec((Rectangle){ l->center.x - l->rx * 0.55f, l->center.y + l->ry - 1.0f, l->rx * 1.1f, 3.0f }, fadeC(ink, alpha));
    if (detail >= 1)
        DrawLineEx((Vector2){ l->center.x, l->center.y + l->ry + 2.0f },
                   (Vector2){ l->center.x, l->center.y + l->ry + 8.0f }, 1.5f, ColorAlpha(base, 0.5f * alpha));
}
void festivalDrawLantern(const FestivalLantern *l, int detail, float t, int seed, float alpha) {
    if (alpha > 0.0f) drawLantern(l, detail, t, seed, alpha > 1.0f ? 1.0f : alpha);
}
void drawFestivalSky(int w, int h) {
    if (!IsWindowReady()) return;
    // W-147: the top of the gradient is the spec sky #0E1430, darkening toward the horizon
    DrawRectangleGradientV(0, 0, w, h, THEME_SKY, THEME_SKY_LOW);
}
// stars, denser near the top
void festivalDrawStars(int w, int h, float t, int detail) {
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
}
static bool g_menuScene = false;
void festivalSetMenuScene(bool on) { g_menuScene = on; }
bool festivalMenuScene(void) { return g_menuScene; }
// The match screens: stars, the horizon glows and the academy roofline.
static void drawMatchScene(int detail, int w, int h, float t) {
    float scale = h / 900.0f;
    festivalDrawStars(w, h, t, detail);
    // warm festival glow rising from the horizon
    int gy = (int)(h * 0.62f);
    DrawRectangleGradientV(0, gy, w, h - gy, ColorAlpha(THEME_VERMILION, 0.0f), ColorAlpha(THEME_VERMILION, 0.10f));
    // W-147: faint plum-indigo glow just above the rooftops, as if lantern
    // light were bouncing off the street (the roofline below silhouettes it)
    int py = (int)(h * 0.58f);
    DrawRectangleGradientV(0, py, w, h - py, ColorAlpha(THEME_PLUM_GLOW, 0.0f), ColorAlpha(THEME_PLUM_GLOW, 0.55f));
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
}
// The menu's painted plate (data/menu/menu_plate.png): loaded on first use,
// cover-fitted, with everything (lanterns, moon, fireworks) painted in.
static Texture2D g_menuPlate = { 0 };
static bool g_menuPlateTried = false;
static bool drawMenuPlate(int w, int h, float t) {
    if (!g_menuPlateTried) {
        g_menuPlateTried = true;
        if (FileExists("data/menu/menu_plate.png")) g_menuPlate = LoadTexture("data/menu/menu_plate.png");
        if (g_menuPlate.id != 0) SetTextureFilter(g_menuPlate, TEXTURE_FILTER_BILINEAR);
    }
    if (g_menuPlate.id == 0) return false;
    float pw = (float)g_menuPlate.width, ph = (float)g_menuPlate.height;
    float s = fmaxf((float)w / pw, (float)h / ph);
    Rectangle dest = { (w - pw * s) / 2.0f, (h - ph * s) / 2.0f, pw * s, ph * s };
    DrawTexturePro(g_menuPlate, (Rectangle){ 0, 0, pw, ph }, dest, (Vector2){ 0, 0 }, 0.0f, WHITE);
    // keep the button column readable over the painting
    int colW = (int)(620.0f * fmaxf(1.0f, fminf(h / 900.0f, w / 1600.0f)));
    DrawRectangleGradientH(0, 0, colW, h, ColorAlpha(BLACK, 0.55f), ColorAlpha(BLACK, 0.0f));
    // the moon (plate 1155,315) breathes a little
    Vector2 moon = { dest.x + 1155.0f * s, dest.y + 315.0f * s };
    float breathe = 0.5f + 0.5f * sinf(t * 0.8f);
    DrawCircleGradient(moon, 190.0f * s, ColorAlpha(THEME_GOLD, 0.05f + 0.05f * breathe), ColorAlpha(THEME_GOLD, 0.0f));
    return true;
}
void menuPlateFree(void) {
    if (g_menuPlate.id != 0) UnloadTexture(g_menuPlate);
    g_menuPlate = (Texture2D){ 0 };
    g_menuPlateTried = false;
}
void drawFestivalBackground(const Settings *settings, int w, int h, float t, bool lanterns) {
    if (!IsWindowReady()) return;
    int detail = backgroundDetail(settings);
    if (g_menuScene && drawMenuPlate(w, h, t)) return;
    // W-420: the menu screens get the summer night over the river
    if (g_menuScene) menuSceneDraw(detail, w, h, t);
    else drawMatchScene(detail, w, h, t);
    if (!lanterns) return;
    // lantern strings
    LanternString strings[FESTIVAL_MAX_STRINGS];
    int ns = lanternStrings(w, strings, FESTIVAL_MAX_STRINGS);
    for (int si = 0; si < ns; si++) {
        LanternString L = strings[si];
        float sway = stringSway(si, t);
        Vector2 prev = stringPoint(L, 0.0f, sway);
        for (int k = 1; k <= 24; k++) {
            Vector2 p = stringPoint(L, k / 24.0f, sway);
            DrawLineEx(prev, p, 1.5f, ColorAlpha(THEME_CREAM_DIM, 0.30f));
            prev = p;
        }
    }
    FestivalLantern ls[FESTIVAL_MAX_LANTERNS];
    int n = festivalLanterns(w, h, t, g_avoid, g_avoidCount, ls, FESTIVAL_MAX_LANTERNS);
    for (int i = 0; i < n; i++) drawLantern(&ls[i], detail, t, i, 1.0f);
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
