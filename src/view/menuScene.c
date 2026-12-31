// W-420: the menu background, "Summer night over the river"
// (design-refs/MENU_SCENE_SPEC.md, include/view/menuScene.h). Everything is a
// pure function of the layout and two clocks (ambient GetTime, and the scene
// clock that follows the music), drawn from fixed tables and hashed seeds: no
// allocation, no particle state.
#include "view/menuScene.h"
#include "view/backgrounds.h"
#include "view/charArt.h"
#include "view/theme.h"
#include "shared/characters.h"
#include "shared/music.h"
#include <math.h>
#include <stddef.h>

#define H01(i) festivalHash01((unsigned)(i))
static float clamp01(float v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }
static float smooth01(float v) { v = clamp01(v); return v * v * (3.0f - 2.0f * v); }
static Color fade(Color c, float a) { c.a = (unsigned char)(c.a * clamp01(a)); return c; }

// ---------------------------------------------------------------- schedule
#define FILL_TAIL 1.78f   // flash 0.18 + dark 0.6 + windows back over 1.0
static const MenuMoment MOMENTS[MENU_MOMENT_COUNT] = {
    { 5.5f, 1.2f, MOMENT_SHOOTING_STAR, 0 },
    { 10.971f, 2.5f, MOMENT_FIREWORK, 0 },
    { 17.0f, 8.0f, MOMENT_FORMATION, 0 },
    { 32.914f, 2.85f, MOMENT_FIREWORK_PAIR, 0 },
    { 39.0f, 9.2f + FILL_TAIL, MOMENT_LINE_CLEAR, 0 },
    { 54.857f, 2.8f, MOMENT_TETROMINO, 0 },
    { 61.0f, 1.2f, MOMENT_SHOOTING_STAR, 1 },
    { 66.0f, 8.6f + FILL_TAIL, MOMENT_LINE_CLEAR, 1 },
    { 76.80f, 3.1f, MOMENT_FINALE, 0 },
};
const MenuMoment *menuSceneMoments(void) { return MOMENTS; }
float menuSceneWrap(double t) {
    if (!isfinite(t)) return 0.0f;
    double r = fmod(t, (double)MENU_SCENE_PERIOD);
    if (r < 0.0) r += MENU_SCENE_PERIOD;
    float f = (float)r;
    return f >= MENU_SCENE_PERIOD ? 0.0f : f;
}
int menuSceneMomentAt(float t, float *local) {
    t = menuSceneWrap(t);
    for (int i = 0; i < MENU_MOMENT_COUNT; i++)
        if (t >= MOMENTS[i].start && t < MOMENTS[i].start + MOMENTS[i].duration) {
            if (local) *local = t - MOMENTS[i].start;
            return i;
        }
    if (local) *local = 0.0f;
    return -1;
}
float menuSceneClockStep(MenuSceneClock *c, float musicPos, double now) {
    if (!isfinite(now)) now = 0.0;
    bool music = musicPos >= 0.0f && isfinite(musicPos);
    if (!c->started) c->offset = 0.0;
    float t;
    if (music) {
        t = menuSceneWrap(musicPos);
        c->offset = (double)t - now;   // a later fallback carries on from here
    } else {
        t = menuSceneWrap(now + c->offset);
    }
    if (!c->started) {
        c->started = true;
        double l = music ? 0.0 : floor(now / MENU_SCENE_PERIOD);
        c->loops = l > 0.0 && l < 4e9 ? (unsigned)l : 0u;
    } else if (t < c->last - MENU_SCENE_PERIOD * 0.5f) {
        c->loops++;
    }
    c->last = t;
    c->music = music;
    return t;
}
MenuSceneFeatures menuSceneFeatures(int detail) {
    return (MenuSceneFeatures){ detail >= 1, detail >= 1, detail >= 2 };
}

// ---------------------------------------------------------------- layout
float menuSceneX(const MenuSceneLayout *L, float x) { return L->w - (1600.0f - x) * L->k; }
float menuSceneY(const MenuSceneLayout *L, float y) { return y * L->s; }
#define SX(x) menuSceneX(L, (x))
#define SY(y) menuSceneY(L, (y))
#define CAST_X0 1160.0f
#define CAST_PITCH 130.0f
#define CAST_FEET 896.0f
#define CAST_H 210.0f
#define CAST_HALF_W 64.0f   // the widest body (Lisa's coat), from its centre
#define ROW0_DY 16.0f       // window tops above the town's base: ground floor
#define ROW1_DY 42.0f       // and the floor above (the line-clear houses)
#define WIN_PITCH 22.0f
static float castLeftEdge(const MenuSceneLayout *L) {
    return SX(L->castCount > 0 ? CAST_X0 - CAST_HALF_W : 1100.0f);
}
void menuSceneLayout(int w, int h, MenuSceneLayout *L) {
    *L = (MenuSceneLayout){ 0 };
    if (w < 1) w = 1;
    if (h < 1) h = 1;
    L->w = w;
    L->h = h;
    float s = h / 900.0f;
    L->s = s;
    float wide = w / 1600.0f;
    L->calmX = 560.0f * fmaxf(1.0f, fminf(s, wide));
    float k = (w - L->calmX) / 1040.0f;
    if (k > s) k = s;
    if (k < 0.3f * s) k = 0.3f * s;   // portrait: no room right of the buttons; keep it legible
    L->k = k;
    L->bandL = SX(600.0f);
    L->baseY = SY(770.0f);
    // the cast: characters with art, Lisa then Jiawei then the rest by id
    int order[CHAR_ART_MAX_ID], n = 0;
    order[n++] = CHARACTER_LISA;
    order[n++] = CHARACTER_JIAWEI;
    for (int id = 1; id < CHAR_ART_MAX_ID; id++)
        if (id != CHARACTER_LISA && id != CHARACTER_JIAWEI) order[n++] = id;
    for (int i = 0; i < n && L->castCount < MENU_SCENE_MAX_CAST; i++)
        if (charArtHasSprites(order[i])) L->cast[L->castCount++] = order[i];
    // the roofline: the match screens' houses (same hashes, same h/900 scale)
    float x = -20.0f * s;
    for (unsigned i = 0; x < w && L->houses < MENU_SCENE_MAX_HOUSES; i++) {
        MenuSceneHouse *hs = &L->house[L->houses++];
        hs->x = x;
        hs->w = (90.0f + 120.0f * H01(i * 17u + 3u)) * s;
        hs->h = (36.0f + 70.0f * H01(i * 19u + 7u)) * s;
        hs->slots = (int)(hs->w / (WIN_PITCH * s));
        x += hs->w + (6.0f + 30.0f * H01(i * 29u + 1u)) * s;
    }
    // the line-clear houses: the longest run of neighbours tall enough for
    // two rows, wholly between the button column and the cast
    float lo = L->bandL + 6.0f * k, hi = castLeftEdge(L) - 4.0f * k;
    int bestFirst = 0, bestCount = 0, bestSlots = 0, curFirst = 0, curCount = 0, curSlots = 0;
    for (int i = 0; i < L->houses; i++) {
        MenuSceneHouse *hs = &L->house[i];
        float a = hs->x + 10.0f * s, b = a + (hs->slots - 1) * WIN_PITCH * s + 5.0f * s;
        bool ok = hs->slots > 0 && a >= lo && b <= hi && hs->h >= 50.0f * s;
        if (!ok) { curCount = 0; curSlots = 0; continue; }
        if (curCount == 0) curFirst = i;
        curCount++;
        curSlots += hs->slots;
        while (curSlots > MENU_SCENE_ROW_MAX) {   // too long: drop from the left
            curSlots -= L->house[curFirst].slots;
            curFirst++;
            curCount--;
        }
        if (curSlots > bestSlots) { bestFirst = curFirst; bestCount = curCount; bestSlots = curSlots; }
    }
    if (bestSlots >= 6) {
        L->runFirst = bestFirst;
        L->runCount = bestCount;
        L->runSlots = bestSlots;
    }
}
Rectangle menuSceneRowSlot(const MenuSceneLayout *L, int row, int j) {
    float s = L->s;
    for (int i = L->runFirst; i < L->runFirst + L->runCount; i++) {
        const MenuSceneHouse *hs = &L->house[i];
        if (j < hs->slots)
            return (Rectangle){ hs->x + 10.0f * s + j * WIN_PITCH * s, L->baseY - (row ? ROW1_DY : ROW0_DY) * s,
                                5.0f * s, 7.0f * s };
        j -= hs->slots;
    }
    return (Rectangle){ 0 };
}
// The line-clear rows start nearly empty: 2 lit windows (the hashed top 2),
// so about 11 light one by one, some 9 s at 0.5-1.1 s apiece.
static float rowKey(int row, int j) { return row ? H01(j * 59u + 17u) : H01(j * 53u + 11u); }
static bool rowNormalLit(int row, int j, int n) {
    int above = 0;
    for (int i = 0; i < n; i++)
        if (i != j && rowKey(row, i) > rowKey(row, j)) above++;
    return above < 2;
}
float menuSceneRowState(const MenuSceneLayout *L, int row, float tau, unsigned loop, float maxFill,
                        float *lit, float *flash) {
    int n = L->runSlots;
    *flash = 0.0f;
    unsigned seed = loop * 977u + (unsigned)row * 131u + 7u;
    // the unlit slots, in a hashed order
    int order[MENU_SCENE_ROW_MAX], nu = 0;
    for (int j = 0; j < n; j++)
        if (!rowNormalLit(row, j, n)) {
            float key = H01(seed * 31u + (unsigned)j);
            int p = nu++;
            while (p > 0 && H01(seed * 31u + (unsigned)order[p - 1]) > key) { order[p] = order[p - 1]; p--; }
            order[p] = j;
        }
    float when[MENU_SCENE_ROW_MAX] = { 0 }, sum = 0.0f;
    for (int m = 0; m < nu; m++) {
        sum += 0.5f + 0.6f * H01(seed * 17u + (unsigned)m);
        when[order[m]] = sum;
    }
    float fill = nu > 0 ? sum : 0.5f;
    if (maxFill > 0.0f && fill > maxFill) {
        for (int j = 0; j < n; j++) when[j] *= maxFill / fill;
        fill = maxFill;
    }
    for (int j = 0; j < n; j++) {
        float normal = rowNormalLit(row, j, n) ? 1.0f : 0.0f;
        float v;
        if (tau < 0.0f || tau >= fill + FILL_TAIL) v = normal;
        else if (tau < fill) v = normal > 0.0f ? 1.0f : clamp01((tau - when[j]) / 0.12f);
        else if (tau < fill + 0.18f) v = 1.0f;
        else if (tau < fill + 0.78f) v = 0.0f;
        else v = normal * clamp01((tau - fill - 0.78f) / 1.0f);
        lit[j] = v;
    }
    if (tau >= fill && tau < fill + 0.18f) *flash = 1.0f;
    return fill + FILL_TAIL;
}
void menuSceneCastSlot(const MenuSceneLayout *L, int i, Vector2 *feet, float *height) {
    *feet = (Vector2){ SX(CAST_X0 + i * CAST_PITCH), SY(CAST_FEET) };
    *height = CAST_H * L->k;
}

// ---------------------------------------------------------------- pieces
// I O T S Z J L, cells in a 4x2 box
static const signed char PIECES[7][4][2] = {
    { { 0, 0 }, { 1, 0 }, { 2, 0 }, { 3, 0 } },
    { { 1, 0 }, { 2, 0 }, { 1, 1 }, { 2, 1 } },
    { { 1, 0 }, { 0, 1 }, { 1, 1 }, { 2, 1 } },
    { { 1, 0 }, { 2, 0 }, { 0, 1 }, { 1, 1 } },
    { { 0, 0 }, { 1, 0 }, { 1, 1 }, { 2, 1 } },
    { { 0, 0 }, { 0, 1 }, { 1, 1 }, { 2, 1 } },
    { { 2, 0 }, { 0, 1 }, { 1, 1 }, { 2, 1 } },
};
// a piece's cell centres, centred on the origin, in grid units
static Vector2 pieceCell(int piece, int c) {
    float minX = 9, maxX = -9, minY = 9, maxY = -9;
    for (int i = 0; i < 4; i++) {
        minX = fminf(minX, PIECES[piece][i][0]); maxX = fmaxf(maxX, PIECES[piece][i][0]);
        minY = fminf(minY, PIECES[piece][i][1]); maxY = fmaxf(maxY, PIECES[piece][i][1]);
    }
    return (Vector2){ PIECES[piece][c][0] - (minX + maxX) / 2.0f, PIECES[piece][c][1] - (minY + maxY) / 2.0f };
}
// The seven constellations (design top-left of the piece's box, 36 px grid):
// clear of the moon, the burst centres and the lantern strings.
static const float CONSTELLATIONS[7][2] = {
    { 640, 130 }, { 1344, 140 }, { 1470, 380 }, { 660, 364 }, { 1110, 392 }, { 880, 116 }, { 1300, 352 },
};
static Vector2 constellationStar(const MenuSceneLayout *L, int c, int i) {
    return (Vector2){ SX(CONSTELLATIONS[c][0]) + PIECES[c][i][0] * 36.0f * L->k,
                      SY(CONSTELLATIONS[c][1]) + PIECES[c][i][1] * 36.0f * L->k };
}

// ---------------------------------------------------------------- fireworks
typedef struct Burst { float at, x, y; Color color; bool piece; } Burst;
#define BURSTS 7
static const Burst BURST[BURSTS] = {
    { 10.971f, 980, 250, THEME_GOLD, false },
    { 32.914f, 840, 300, THEME_VERMILION, false },
    { 33.264f, 1080, 215, THEME_JADE, false },
    { 54.857f, 900, 250, THEME_GOLD, true },
    { 76.80f, 790, 280, THEME_GOLD, false },
    { 77.10f, 1010, 205, THEME_VERMILION, false },
    { 77.40f, 1450, 320, THEME_JADE, false },
};
#define RISE_S 0.6f
#define ROUND_S 1.9f    // 0.5 s out, 1.4 s falling and fading
#define PIECE_S 2.2f    // 0.3 s out, 0.5 s held, 1.4 s falling
#define MAX_SPARKS 128
static float burstLength(int b) { return RISE_S + (BURST[b].piece ? PIECE_S : ROUND_S); }
static Color burstColor(int b, unsigned loop) {
    if (BURST[b].piece) return loop % 2 ? THEME_JADE : THEME_GOLD;
    return BURST[b].color;
}
static Vector2 burstCentre(const MenuSceneLayout *L, int b) { return (Vector2){ SX(BURST[b].x), SY(BURST[b].y) }; }
// The rising shell at tau (0..RISE_S): head position.
static Vector2 shellAt(const MenuSceneLayout *L, int b, float tau) {
    Vector2 c = burstCentre(L, b);
    Vector2 from = { c.x + 30.0f * L->k * (b % 2 ? 1.0f : -1.0f), SY(700.0f) };
    float u = clamp01(tau / RISE_S);
    u = 1.0f - (1.0f - u) * (1.0f - u);
    return (Vector2){ from.x + (c.x - from.x) * u, from.y + (c.y - from.y) * u };
}
// Spark positions (and alphas) of burst b, tau seconds after it burst.
static int burstSparks(const MenuSceneLayout *L, int b, float tau, unsigned loop, Vector2 *pos, float *alpha) {
    Vector2 c = burstCentre(L, b);
    float k = L->k, g = 40.0f * k;
    int n = 0;
    if (!BURST[b].piece) {
        if (tau < 0.0f || tau > ROUND_S) return 0;
        int count = 40 + (int)(21.0f * H01(b * 13u + loop * 7u));
        if (count > 60) count = 60;
        float out = 1.0f - powf(1.0f - clamp01(tau / 0.5f), 3.0f);
        float a = tau < 0.5f ? 1.0f : 1.0f - (tau - 0.5f) / 1.4f;
        for (int i = 0; i < count; i++) {
            float th = 2.0f * PI * i / count + 0.25f * (H01(b * 101u + i * 7u + loop) - 0.5f);
            float f = 0.78f + 0.22f * H01(b * 211u + i * 3u + loop * 5u);
            float r = 90.0f * k * f * out + (tau > 0.5f ? 10.0f * k * f * (tau - 0.5f) : 0.0f);
            pos[n] = (Vector2){ c.x + cosf(th) * r, c.y + sinf(th) * r + 0.5f * g * tau * tau };
            alpha[n] = a * a;
            n++;
        }
        return n;
    }
    if (tau < 0.0f || tau > PIECE_S) return 0;
    int piece = (int)(loop % 7u);
    float cell = 24.0f * k;
    float a = tau < 0.8f ? 1.0f : 1.0f - (tau - 0.8f) / 1.4f;
    float out = 1.0f - powf(1.0f - clamp01(tau / 0.3f), 3.0f);
    for (int ci = 0; ci < 4; ci++) {
        Vector2 cc = pieceCell(piece, ci);
        float x0 = c.x + (cc.x - 0.5f) * cell, y0 = c.y + (cc.y - 0.5f) * cell;
        for (int e = 0; e < 4; e++)
            for (int m = 0; m < 8; m++) {
                float u = (m + 0.5f) / 8.0f;
                Vector2 t = e == 0 ? (Vector2){ x0 + u * cell, y0 } : e == 1 ? (Vector2){ x0 + cell, y0 + u * cell }
                          : e == 2 ? (Vector2){ x0 + cell - u * cell, y0 + cell } : (Vector2){ x0, y0 + cell - u * cell };
                int id = ci * 32 + e * 8 + m;
                t.x += (H01(id * 7u + loop) - 0.5f) * 1.6f * k;
                t.y += (H01(id * 11u + loop) - 0.5f) * 1.6f * k;
                Vector2 p = { c.x + (t.x - c.x) * out, c.y + (t.y - c.y) * out };
                if (tau > 0.8f) {
                    float d = tau - 0.8f;
                    p.x += (t.x - c.x) * 0.25f * d;
                    p.y += (t.y - c.y) * 0.25f * d + 0.5f * g * d * d;
                }
                pos[n] = p;
                float tw = 0.55f + 0.45f * sinf(tau * (18.0f + 9.0f * H01(id * 13u)) + id * 2.3f);
                alpha[n] = a < 0.0f ? 0.0f : a * tw;
                n++;
            }
    }
    return n;
}
// The most recent burst at scene time t: its colour and how long ago it burst.
static bool lastBurst(float t, int *which, float *age) {
    for (int b = BURSTS - 1; b >= 0; b--)
        if (t >= BURST[b].at + RISE_S) {
            *which = b;
            *age = t - BURST[b].at - RISE_S;
            return true;
        }
    *which = BURSTS - 1;   // the previous loop's finale
    *age = t + MENU_SCENE_PERIOD - BURST[BURSTS - 1].at - RISE_S;
    return true;
}

// ---------------------------------------------------------------- shooting stars
#define STAR_S 1.2f
static bool shootingStar(const MenuSceneLayout *L, int variant, float tau, unsigned loop, Vector2 *head,
                         Vector2 *tail, float *alpha) {
    if (tau < 0.0f || tau > STAR_S) return false;
    int c = (int)((loop * 3u + (variant ? 4u : 0u)) % 7u);
    Vector2 p0 = constellationStar(L, c, (int)(loop % 4u));
    float dir = CONSTELLATIONS[c][0] < 1100.0f ? 1.0f : -1.0f;
    Vector2 d = { 0.94f * dir, 0.34f };
    float u = clamp01(tau / 0.9f);
    float trav = 300.0f * L->k * (1.0f - (1.0f - u) * (1.0f - u));
    float tl = 110.0f * L->k * (tau < 0.9f ? clamp01(tau / 0.25f) : 1.0f - clamp01((tau - 0.9f) / 0.3f));
    *head = (Vector2){ p0.x + d.x * trav, p0.y + d.y * trav };
    float back = fminf(tl, trav);
    *tail = (Vector2){ head->x - d.x * back, head->y - d.y * back };
    *alpha = tau < 0.9f ? clamp01(tau / 0.1f) : 1.0f - clamp01((tau - 0.9f) / 0.3f);
    return true;
}

// ---------------------------------------------------------------- lanterns
#define SKY_LANTERNS 6
#define SKY_Y0 740.0f
#define SKY_FADE_TOP 160.0f
#define SKY_GONE 110.0f
static float skyFade(const MenuSceneLayout *L, float y) {
    return clamp01((y - SY(SKY_GONE)) / (SY(SKY_FADE_TOP) - SY(SKY_GONE)));
}
static bool skyLantern(const MenuSceneLayout *L, int i, float t, Vector2 *p, float *alpha) {
    float v = 12.0f + 6.0f * H01(i * 37u + 5u);
    float life = (SKY_Y0 - SKY_GONE) / v;
    float period = life + 4.0f + 14.0f * H01(i * 41u + 9u);
    float u = t + period * H01(i * 43u + 1u);
    float cyc = floorf(u / period);
    float tau = u - cyc * period;
    if (tau > life || !isfinite(tau)) return false;
    unsigned ci = (unsigned)(int)cyc;
    float x0 = SX(620.0f + 920.0f * H01(i * 7u + ci * 13u + 3u));
    float wob = 2.0f * PI / (9.0f + 4.0f * H01(i * 47u));
    p->x = x0 + 8.0f * L->k * sinf(tau * wob + i * 1.7f);
    p->y = SY(SKY_Y0 - v * tau);
    *alpha = skyFade(L, p->y) * clamp01(tau / 1.0f);
    return *alpha > 0.0f;
}
#define FORMATION_AT 17.0f
#define FORMATION_V 18.0f
static bool formationLantern(const MenuSceneLayout *L, int i, float sceneT, unsigned loop, Vector2 *p, float *alpha) {
    float tau = sceneT - FORMATION_AT;
    if (tau < 0.0f || tau > 40.0f) return false;
    int piece = (int)((loop + 2u) % 7u);
    Vector2 cc = pieceCell(piece, i);
    float k = L->k, s = L->s;
    p->x = SX(860.0f) + cc.x * 60.0f * k;
    p->y = SY(700.0f) + cc.y * 60.0f * k - FORMATION_V * s * tau;
    if (tau > 6.0f) {   // each drifts apart onto its own sine path
        float d = tau - 6.0f;
        float amp = 8.0f * k * clamp01(d / 3.0f);
        p->x += cc.x * 1.5f * k * d + amp * sinf(d * (0.6f + 0.25f * H01(i * 3u + 1u)) + i * 1.9f);
        p->y -= (H01(i * 5u + 2u) - 0.5f) * 4.0f * s * d;
    }
    if (p->x < L->bandL + 10.0f * k) p->x = L->bandL + 10.0f * k;
    *alpha = skyFade(L, p->y) * clamp01(tau / 0.6f);
    return *alpha > 0.0f;
}
#define FLOATERS 5
static bool floatLantern(const MenuSceneLayout *L, int i, float t, Vector2 *p, float *alpha) {
    float k = L->k;
    float v = (8.0f + 6.0f * H01(i * 61u + 3u)) * k;
    float spanL = L->bandL - 16.0f * k, spanR = L->w + 16.0f * k;
    float span = spanR - spanL;
    float u = fmodf(t * v + span * H01(i * 67u + 5u), span);
    if (u < 0.0f) u += span;
    static const float Y[FLOATERS] = { 800, 836, 790, 848, 818 };
    p->x = spanR - u;
    p->y = SY(Y[i]) + 1.5f * L->s * sinf(t * 1.3f + i * 2.1f);
    *alpha = smooth01((p->x - L->bandL) / (90.0f * k));
    return *alpha > 0.0f;
}
#define FIREFLIES 14
static void firefly(const MenuSceneLayout *L, int i, float t, Vector2 *p, float *alpha) {
    float k = L->k, s = L->s;
    float cx = SX(640.0f + 930.0f * H01(i * 71u + 1u)), cy = SY(650.0f + 200.0f * H01(i * 73u + 2u));
    p->x = cx + 30.0f * k * sinf(t * (0.21f + 0.12f * H01(i * 79u)) + i) + 12.0f * k * sinf(t * 0.67f + i * 2.3f);
    p->y = cy + 12.0f * s * sinf(t * (0.29f + 0.1f * H01(i * 83u)) + i * 1.3f) + 5.0f * s * sinf(t * 1.1f + i);
    if (p->x < L->bandL + 6.0f * k) p->x = L->bandL + 6.0f * k;
    if (p->x > L->w - 2.0f) p->x = L->w - 2.0f;
    float hold = 0.6f + 0.9f * H01(i * 89u + 3u), dark = 1.0f + 3.0f * H01(i * 97u + 4u);
    float period = 0.4f + hold + 0.6f + dark;
    float u = fmodf(t + period * H01(i * 101u + 5u), period);
    if (u < 0.0f) u += period;
    if (u < 0.4f) *alpha = u / 0.4f;
    else if (u < 0.4f + hold) *alpha = 1.0f;
    else if (u < 1.0f + hold) *alpha = 1.0f - (u - 0.4f - hold) / 0.6f;
    else *alpha = 0.0f;
}
// ---------------------------------------------------------------- clouds
#define CLOUDS 3
static const float CLOUD_Y[CLOUDS] = { 214, 262, 312 }, CLOUD_LEN[CLOUDS] = { 300, 230, 340 },
                   CLOUD_TH[CLOUDS] = { 15, 11, 17 };
static void cloud(const MenuSceneLayout *L, int i, float t, Rectangle *main, Rectangle *second, float *alpha) {
    float k = L->k;
    float span = L->w + 40.0f * k - L->bandL;
    float u = fmodf(t * 4.0f * k + span * (i / 3.0f + 0.11f), span);
    if (u < 0.0f) u += span;
    float x = L->w + 40.0f * k - u;
    float len = CLOUD_LEN[i] * k, th = CLOUD_TH[i] * k;
    *main = (Rectangle){ x, SY(CLOUD_Y[i]), len, th };
    *second = (Rectangle){ x + len * (0.16f + 0.2f * i), main->y + th + 3.0f * k, len * 0.55f, th * 0.7f };
    *alpha = 0.7f * clamp01((x - L->bandL) / (120.0f * k));
}

// ---------------------------------------------------------------- bounds (tests)
static int pushRect(Rectangle *out, int n, int max, Rectangle r) {
    if (n < max) out[n] = r;
    return n + 1;
}
static Rectangle around(Vector2 p, float r) { return (Rectangle){ p.x - r, p.y - r, 2 * r, 2 * r }; }
int menuSceneAnimatedRects(const MenuSceneLayout *L, MenuSceneFeatures f, float t, float sceneT, unsigned loop,
                           Rectangle *out, int max) {
    int n = 0;
    float k = L->k;
    Vector2 p;
    float a;
    if (!f.animate) return 0;
    for (int j = 0; j < 9; j++)   // the moon's reflection wobbles
        n = pushRect(out, n, max, (Rectangle){ SX(1210.0f) - 18.0f * k, SY(776.0f + j * 9.6f), 36.0f * k, 2.0f * L->s });
    for (int i = 0; i < L->castCount; i++) {   // the cast sways
        Vector2 feet;
        float hgt;
        menuSceneCastSlot(L, i, &feet, &hgt);
        n = pushRect(out, n, max, (Rectangle){ feet.x - CAST_HALF_W * k - 2, feet.y - hgt - 2, 2 * CAST_HALF_W * k + 4, hgt + 4 });
    }
    if (f.ambience) {
        for (int i = 0; i < SKY_LANTERNS; i++)
            if (skyLantern(L, i, t, &p, &a)) n = pushRect(out, n, max, around(p, 16.0f * k));
        for (int i = 0; i < FLOATERS; i++)
            if (floatLantern(L, i, t, &p, &a)) n = pushRect(out, n, max, around(p, 16.0f * k));
        for (int i = 0; i < FIREFLIES; i++) {
            firefly(L, i, t, &p, &a);
            if (a > 0.0f) n = pushRect(out, n, max, around(p, 6.0f * k));
        }
        for (int i = 0; i < CLOUDS; i++) {
            Rectangle r1, r2;
            cloud(L, i, t, &r1, &r2, &a);
            if (a > 0.0f && r1.x < L->w) n = pushRect(out, n, max, r1);   // staged off the right edge: not drawn
            if (a > 0.0f && r2.x < L->w) n = pushRect(out, n, max, r2);
        }
    }
    if (!f.moments) return n;
    float local;
    int m = menuSceneMomentAt(sceneT, &local);
    int lb;
    float age;
    lastBurst(sceneT, &lb, &age);
    if (age < 0.9f) {   // the sky lift around the latest burst
        Vector2 c = burstCentre(L, lb);
        float r = fminf(420.0f * k, c.x - L->calmX - 2.0f);
        if (r > 0.0f) n = pushRect(out, n, max, around(c, r));
    }
    for (int b = 0; b < BURSTS; b++) {
        float tau = sceneT - BURST[b].at;
        if (tau < 0.0f || tau > burstLength(b)) continue;
        if (tau < RISE_S) { n = pushRect(out, n, max, around(shellAt(L, b, tau), 4.0f * k)); continue; }
        n = pushRect(out, n, max, around(burstCentre(L, b), 110.0f * k));   // the glow
        Vector2 pos[MAX_SPARKS];
        float al[MAX_SPARKS];
        int ns = burstSparks(L, b, tau - RISE_S, loop, pos, al);
        for (int i = 0; i < ns; i++) n = pushRect(out, n, max, around(pos[i], 3.0f * k));
    }
    for (int i = 0; i < 4; i++)
        if (formationLantern(L, i, sceneT, loop, &p, &a)) n = pushRect(out, n, max, around(p, 16.0f * k));
    if (m >= 0 && MOMENTS[m].kind == MOMENT_SHOOTING_STAR) {
        Vector2 hd, tl;
        if (shootingStar(L, MOMENTS[m].variant, local, loop, &hd, &tl, &a)) {
            n = pushRect(out, n, max, around(hd, 3.0f * k));
            n = pushRect(out, n, max, around(tl, 3.0f * k));
        }
    }
    if (m >= 0 && MOMENTS[m].kind == MOMENT_LINE_CLEAR)
        for (int j = 0; j < L->runSlots; j++) n = pushRect(out, n, max, menuSceneRowSlot(L, MOMENTS[m].variant, j));
    return n < max ? n : max;
}

// ---------------------------------------------------------------- drawing
static float g_pin = -1.0f;
void menuScenePin(float t) { g_pin = t; }
static MenuSceneClock g_clock;
static MenuSceneLayout g_layout;
static bool g_layoutReady = false;

// two triangles, corners given top-left, bottom-left, bottom-right, top-right
static void quad(Vector2 tl, Vector2 bl, Vector2 br, Vector2 tr, Color c) {
    DrawTriangle(tl, bl, br, c);
    DrawTriangle(tl, br, tr, c);
}
static float hillDesignY(float x) {
    if (x <= 1340.0f) return 770.0f - 210.0f * smooth01((x - 1000.0f) / 340.0f);
    return 560.0f + 80.0f * smooth01((x - 1340.0f) / 260.0f);
}
static void drawMoon(const MenuSceneLayout *L) {
    float k = L->k;
    Vector2 c = { SX(1210.0f), SY(250.0f) };
    DrawCircleV(c, 160.0f * k, ColorAlpha(THEME_GOLD, 0.02f));
    DrawCircleV(c, 120.0f * k, ColorAlpha(THEME_GOLD, 0.04f));
    DrawCircleV(c, 90.0f * k, ColorAlpha(THEME_GOLD, 0.06f));
    DrawCircleV(c, 64.0f * k, THEME_CREAM);
    Color mare = ColorAlpha((Color){ 0x8A, 0x86, 0x90, 0xFF }, 0.10f);
    DrawEllipse((int)(c.x - 20 * k), (int)(c.y - 14 * k), 17 * k, 12 * k, mare);
    DrawEllipse((int)(c.x + 18 * k), (int)(c.y + 6 * k), 13 * k, 16 * k, mare);
    DrawEllipse((int)(c.x - 8 * k), (int)(c.y + 26 * k), 10 * k, 7 * k, mare);
    DrawEllipse((int)(c.x + 26 * k), (int)(c.y - 26 * k), 6 * k, 5 * k, mare);
}
static void drawHill(const MenuSceneLayout *L) {
    Color hill = (Color){ 0x0A, 0x0E, 0x24, 0xFF };
    float base = L->baseY + 2.0f;
    for (float x = 1000.0f; x < 1600.0f; x += 8.0f) {
        float x2 = fminf(x + 8.0f, 1600.0f);
        quad((Vector2){ SX(x), SY(hillDesignY(x)) }, (Vector2){ SX(x), base }, (Vector2){ SX(x2) + 0.5f, base },
             (Vector2){ SX(x2) + 0.5f, SY(hillDesignY(x2)) }, hill);
    }
    // the torii on the peak: vermilion at 85 % over the hill, kept opaque so
    // its overlapping beams stay one flat paper cut
    Color red = ColorLerp(hill, THEME_VERMILION, 0.85f);
    float k = L->k, cx = SX(1340.0f), gy = SY(560.0f) + 2.0f * k;
#define TP(dx, dy) (Vector2){ cx + (dx) * k, gy + (dy) * k }
    for (int side = -1; side <= 1; side += 2) {   // posts, a little splayed
        float top = 23.0f * side, bot = 26.0f * side;
        quad(TP(top - 3, -52), TP(bot - 3.5f, 0), TP(bot + 3.5f, 0), TP(top + 3, -52), red);
    }
    quad(TP(-31, -40), TP(-31, -36), TP(31, -36), TP(31, -40), red);           // nuki
    quad(TP(-2, -50), TP(-2, -40), TP(2, -40), TP(2, -50), red);               // gakuzuka
    quad(TP(-30, -54), TP(-30, -50), TP(30, -50), TP(30, -54), red);           // shimaki
    quad(TP(-30, -60.5f), TP(-30, -54), TP(30, -54), TP(30, -60.5f), red);     // kasagi
    quad(TP(-38, -66), TP(-34, -54), TP(-30, -54), TP(-30, -60.5f), red);      // its upturned ends
    quad(TP(30, -60.5f), TP(30, -54), TP(34, -54), TP(38, -66), red);
#undef TP
    // the stairway: warm dots down to the roofline
    float dot = fmaxf(1.5f, 2.0f * k);
    for (int j = 0; j < 10; j++) {
        float u = j / 9.0f;
        Vector2 p = { SX(1334.0f - 132.0f * u), SY(568.0f + 124.0f * u) };
        DrawRectangleRec((Rectangle){ p.x - dot / 2, p.y - dot / 2, dot, dot }, ColorAlpha(THEME_GOLD, 0.60f));
    }
}
static float townTopAt(const MenuSceneLayout *L, float x) {
    float top = L->baseY;
    for (int i = 0; i < L->houses; i++) {
        const MenuSceneHouse *hs = &L->house[i];
        float eave = 10.0f * L->s;
        if (x < hs->x - eave || x > hs->x + hs->w + eave) continue;
        float roofTop = L->baseY - hs->h;
        float apexH = hs->h * 0.35f, mid = hs->x + hs->w * 0.5f, half = hs->w * 0.5f + eave;
        float y = roofTop - apexH * (1.0f - fabsf(x - mid) / half);
        if (y < top) top = y;
    }
    return top;
}
static void drawStalls(const MenuSceneLayout *L) {
    static const float X[5] = { 1222, 1252, 1386, 1522, 1566 };
    float k = L->k, s = L->s;
    for (int i = 0; i < 5; i++) {
        float x = SX(X[i]);
        float y = fmaxf(townTopAt(L, x) - 5.0f * s, SY(hillDesignY(X[i])) + 6.0f * k);
        Color c = i % 2 ? THEME_VERMILION : THEME_GOLD;
        DrawCircleGradient((Vector2){ x, y }, 13.0f * k, ColorAlpha(c, 0.16f), ColorAlpha(c, 0.0f));
        DrawRectangleRounded((Rectangle){ x - 7 * k, y - 3 * k, 14 * k, 6 * k }, 0.6f, 4, ColorAlpha(c, 0.35f));
    }
}
#define WIN_GOLD ColorAlpha(THEME_GOLD, 0.35f)
static void drawWindowAndReflection(const MenuSceneLayout *L, Rectangle r, Color c, float refl) {
    DrawRectangleRec(r, c);
    if (refl <= 0.0f) return;
    float d = L->baseY - (r.y + r.height);
    DrawRectangleRec((Rectangle){ r.x - 0.5f * L->s, L->baseY + d * 0.8f + 3.0f * L->s, r.width + L->s, 2.0f * L->s },
                     ColorAlpha(THEME_GOLD, 0.20f * refl));
}
// The town (a placeholder: the match roofline's houses, raised to the river,
// with a lit ground floor). Swappable on its own: it reads only the layout's
// houses and the line-clear run (menuSceneLayout picks both).
static void drawMenuTown(const MenuSceneLayout *L, const float *rowLit, int litRow, float flash) {
    Color roof = (Color){ 0x06, 0x08, 0x16, 0xFF };
    float s = L->s;
    for (int i = 0; i < L->houses; i++) {
        const MenuSceneHouse *hs = &L->house[i];
        float top = L->baseY - hs->h, eave = 10.0f * s;
        DrawRectangleRec((Rectangle){ hs->x, top, hs->w, hs->h }, roof);
        DrawTriangle((Vector2){ hs->x - eave, top }, (Vector2){ hs->x + hs->w + eave, top },
                     (Vector2){ hs->x + hs->w * 0.5f, top - hs->h * 0.35f }, roof);
    }
    // windows on top, so a neighbour's eave never hides them
    int slot0 = 0;
    for (int i = 0; i < L->houses; i++) {
        const MenuSceneHouse *hs = &L->house[i];
        float top = L->baseY - hs->h;
        bool inRun = i >= L->runFirst && i < L->runFirst + L->runCount;
        for (int k = 0; k < hs->slots; k++) {
            float wx = hs->x + 10.0f * s + k * WIN_PITCH * s;
            if (!inRun) {
                if (H01(i * 23u + k) > 0.55f)   // the match roofline's windows
                    drawWindowAndReflection(L, (Rectangle){ wx, top + hs->h * 0.35f, 5.0f * s, 7.0f * s }, WIN_GOLD, 1.0f);
                if (H01(i * 41u + k * 7u + 3u) > 0.62f)   // and a lit ground floor
                    drawWindowAndReflection(L, (Rectangle){ wx, L->baseY - ROW0_DY * s, 5.0f * s, 7.0f * s }, WIN_GOLD, 1.0f);
                continue;
            }
            int j = slot0 + k;
            for (int row = 0; row < 2; row++) {
                float v = row == litRow ? rowLit[j] : (rowNormalLit(row, j, L->runSlots) ? 1.0f : 0.0f);
                Rectangle r = menuSceneRowSlot(L, row, j);
                if (row == litRow && flash > 0.0f) {
                    drawWindowAndReflection(L, r, THEME_CREAM, 1.6f);
                } else if (v > 0.0f) {
                    drawWindowAndReflection(L, r, ColorAlpha(THEME_GOLD, 0.35f * v), v);
                }
            }
        }
        if (inRun) slot0 += hs->slots;
    }
    if (flash > 0.0f && L->runSlots > 0) {   // the cleared row's white flash
        BeginBlendMode(BLEND_ADDITIVE);
        for (int j = 0; j < L->runSlots; j++) {
            Rectangle r = menuSceneRowSlot(L, litRow, j);
            DrawCircleGradient((Vector2){ r.x + r.width / 2, r.y + r.height / 2 }, 9.0f * s,
                               ColorAlpha(THEME_CREAM, 0.35f), ColorAlpha(THEME_CREAM, 0.0f));
        }
        EndBlendMode();
    }
}
static void drawRiver(const MenuSceneLayout *L, float at, bool animate) {
    float s = L->s, k = L->k, top = L->baseY, bot = SY(862.0f);
    DrawRectangleRec((Rectangle){ 0, top, (float)L->w, bot - top + 1 }, (Color){ 0x0B, 0x10, 0x30, 0xFF });
    // drifting streaks, 6 px/s to the left
    static const float ROWS[3] = { 788, 812, 840 };
    float pitch = 80.0f * s, wrap = L->w + 140.0f * s;
    int per = (int)(wrap / pitch) + 1;
    for (int r = 0; r < 3; r++)
        for (int j = 0; j < per; j++) {
            float len = (20.0f + 50.0f * H01(r * 131u + j * 7u)) * s;
            float x = fmodf(j * pitch + 40.0f * s * H01(r * 137u + j) - 6.0f * s * at, wrap);
            if (x < 0.0f) x += wrap;
            x -= 70.0f * s;
            DrawRectangleRec((Rectangle){ x, SY(ROWS[r] + 6.0f * (H01(r * 139u + j) - 0.5f)), len, fmaxf(1.0f, 1.5f * s) },
                             ColorAlpha((Color){ 0x1E, 0x27, 0x5C, 0xFF }, 0.55f));
        }
    // the moon's broken column of light, wobbling +-3 px
    for (int j = 0; j < 9; j++) {
        float wdt = (30.0f - 2.4f * j) * k * (0.55f + 0.45f * H01(j * 157u));
        float jit = (H01(j * 151u + 3u) - 0.5f) * 10.0f * k;   // broken, not a ladder
        float off = animate ? 3.0f * k * sinf(at * 1.6f + j * 1.3f) : 0.0f;
        float y = SY(774.0f + j * 9.6f + 3.0f * H01(j * 149u));
        float a = 0.42f - 0.035f * j;
        DrawRectangleRec((Rectangle){ SX(1210.0f) - wdt / 2 + jit + off, y, wdt * 0.6f, 2.0f * s }, ColorAlpha(THEME_CREAM, a));
        DrawRectangleRec((Rectangle){ SX(1210.0f) + wdt * 0.15f + jit + off, y + 1.0f * s, wdt * 0.35f, 1.5f * s },
                         ColorAlpha(THEME_CREAM, a * 0.7f));
    }
}
static void drawFloaters(const MenuSceneLayout *L, float at, int detail) {
    float k = L->k, s = L->s;
    for (int i = 0; i < FLOATERS; i++) {
        Vector2 p;
        float a;
        if (!floatLantern(L, i, at, &p, &a)) continue;
        Color body = i == 0 ? THEME_VERMILION : ColorLerp(THEME_CREAM, THEME_GOLD, 0.22f);
        Color glow = i == 0 ? THEME_VERMILION : THEME_GOLD;
        float flick = 0.85f + 0.15f * sinf(at * (2.1f + i * 0.37f) + i * 1.7f);
        if (detail >= 1) {
            BeginBlendMode(BLEND_ADDITIVE);
            DrawCircleGradient(p, 18.0f * k, ColorAlpha(glow, 0.26f * a * flick), ColorAlpha(glow, 0.0f));
            EndBlendMode();
        }
        // the reflection: broken gold streaks under it
        DrawRectangleRec((Rectangle){ p.x - 6 * k, p.y + 8 * s, 12 * k, 2 * s }, ColorAlpha(glow, 0.30f * a * flick));
        DrawRectangleRec((Rectangle){ p.x - 3 * k, p.y + 12 * s, 7 * k, 1.5f * s }, ColorAlpha(glow, 0.18f * a));
        DrawRectangleRec((Rectangle){ p.x - 1 * k, p.y + 15.5f * s, 4 * k, 1.5f * s }, ColorAlpha(glow, 0.10f * a));
        // paper box on a dark wooden base, lit from inside
        DrawRectangleRec((Rectangle){ p.x - 6 * k, p.y - 5 * k, 12 * k, 10 * k }, fade(body, a));
        DrawRectangleRec((Rectangle){ p.x - 4 * k, p.y - 3 * k, 8 * k, 5 * k },
                         fade(ColorLerp(body, (Color){ 0xFF, 0xF4, 0xC8, 0xFF }, 0.6f), a * flick));
        DrawRectangleRec((Rectangle){ p.x - 0.5f * k, p.y - 5 * k, 1.0f * k, 8 * k }, fade(themeScale(body, 0.7f), 0.6f * a));
        DrawRectangleRec((Rectangle){ p.x - 7 * k, p.y + 3.5f * k, 14 * k, 2.5f * k }, fade(THEME_INK, a));
    }
}
static void drawBank(const MenuSceneLayout *L) {
    Color bank = (Color){ 0x05, 0x07, 0x0F, 0xFF };
    float s = L->s, top = SY(862.0f);
    DrawRectangleRec((Rectangle){ 0, top, (float)L->w, L->h - top + 1 }, bank);
    for (int i = 0; (float)i * 23.0f * s < L->w; i++) {
        if (H01(i * 163u + 7u) < 0.45f) continue;
        float x = i * 23.0f * s + 8.0f * s * H01(i * 167u), hgt = (4.0f + 6.0f * H01(i * 173u)) * s;
        DrawTriangle((Vector2){ x, top + 1 }, (Vector2){ x + 7.0f * s, top + 1 }, (Vector2){ x + 3.0f * s, top - hgt }, bank);
        DrawTriangle((Vector2){ x + 4.0f * s, top + 1 }, (Vector2){ x + 10.0f * s, top + 1 },
                     (Vector2){ x + 8.5f * s, top - hgt * 0.6f }, bank);
    }
}
static void drawCast(const MenuSceneLayout *L, float at, bool animate, Color rim) {
    Color fill = (Color){ 0x05, 0x07, 0x0F, 0xFF };
    for (int i = 0; i < L->castCount; i++) {
        Texture2D tex = charArtSilhouette(L->cast[i]);
        if (tex.id == 0) continue;   // no full.png, or it would not load: that slot stays empty
        Vector2 feet;
        float hgt;
        menuSceneCastSlot(L, i, &feet, &hgt);
        float wdt = hgt * tex.width / (float)tex.height * 0.94f;   // a little turned in
        // a tiny idle sway: the head moves +-1 px over 4 s
        float rot = animate ? RAD2DEG * (1.0f / hgt) * sinf(at * 2.0f * PI / 4.0f + i * 2.4f) : 0.0f;
        Rectangle src = { 0, 0, (float)tex.width, (float)tex.height };
        if (i == L->castCount - 1 && L->castCount > 1) src.width = -src.width;   // the last one faces the others
        Vector2 origin = { wdt / 2, hgt };
        float r = 1.5f * L->k;
        DrawTexturePro(tex, src, (Rectangle){ feet.x - r, feet.y - r, wdt, hgt }, origin, rot, rim);
        DrawTexturePro(tex, src, (Rectangle){ feet.x, feet.y, wdt, hgt }, origin, rot, fill);
    }
}
static void drawLanternAt(Vector2 p, float k, int detail, float at, int seed, float alpha, int tone) {
    FestivalLantern l = { { p.x, p.y - 8.0f * k }, p, 6.0f * k, 8.0f * k, tone };
    festivalDrawLantern(&l, detail, at, seed, alpha);
}
static void drawBurst(const MenuSceneLayout *L, int b, float tau, unsigned loop) {
    float k = L->k;
    Color col = burstColor(b, loop);
    BeginBlendMode(BLEND_ADDITIVE);
    if (tau < RISE_S) {
        for (int d = 0; d < 3; d++) {
            float tt = tau - d * 0.05f;
            if (tt < 0.0f) continue;
            Vector2 p = shellAt(L, b, tt);
            float r = (2.2f - d * 0.5f) * k;
            DrawRectangleRec((Rectangle){ p.x - r, p.y - r, 2 * r, 2 * r }, ColorAlpha(THEME_GOLD, 1.0f - d * 0.35f));
        }
        EndBlendMode();
        return;
    }
    float bt = tau - RISE_S;
    Vector2 c = burstCentre(L, b);
    float flash = clamp01(1.0f - bt / 0.7f);
    if (flash > 0.0f) DrawCircleGradient(c, 120.0f * k, ColorAlpha(col, 0.30f * flash), ColorAlpha(col, 0.0f));
    Vector2 pos[MAX_SPARKS], prev[MAX_SPARKS];
    float al[MAX_SPARKS], alp[MAX_SPARKS];
    int n = burstSparks(L, b, bt, loop, pos, al);
    int np = burstSparks(L, b, fmaxf(0.0f, bt - 0.06f), loop, prev, alp);
    Color hot = ColorLerp(col, THEME_CREAM, 0.45f);
    bool piece = BURST[b].piece;
    float sz = fmaxf(1.5f, (piece ? 1.8f : 2.2f) * k);
    bool trails = !piece || bt < 0.3f || bt > 0.8f;
    for (int i = 0; i < n; i++) {
        if (al[i] <= 0.0f) continue;
        if (trails && i < np) DrawLineEx(prev[i], pos[i], fmaxf(1.0f, 1.4f * k), ColorAlpha(col, 0.55f * al[i]));
        DrawRectangleRec((Rectangle){ pos[i].x - sz / 2, pos[i].y - sz / 2, sz, sz }, ColorAlpha(hot, al[i]));
    }
    EndBlendMode();
}
void menuSceneDraw(int detail, int w, int h, float t) {
    if (!IsWindowReady()) return;
    if (!g_layoutReady || g_layout.w != w || g_layout.h != h) {
        menuSceneLayout(w, h, &g_layout);
        g_layoutReady = true;
    }
    const MenuSceneLayout *L = &g_layout;
    MenuSceneFeatures f = menuSceneFeatures(detail);
    float sceneT;
    unsigned loop;
    if (g_pin >= 0.0f) {
        sceneT = menuSceneWrap(g_pin);
        loop = (unsigned)(g_pin / MENU_SCENE_PERIOD);
        t = g_pin;
    } else {
        sceneT = menuSceneClockStep(&g_clock, musicPositionSeconds(), GetTime());
        loop = g_clock.loops;
    }
    float at = f.animate ? t : 0.0f;
    float s = L->s, k = L->k;
    float local = 0.0f;
    int m = f.moments ? menuSceneMomentAt(sceneT, &local) : -1;
    int lb;
    float age;
    lastBurst(sceneT, &lb, &age);
    Color lbColor = burstColor(lb, age > sceneT ? loop - 1u : loop);
    if (!f.moments) age = 99.0f;

    festivalDrawStars(w, h, at, detail);
    for (int c = 0; c < 7; c++)
        for (int i = 0; i < 4; i++) {
            Vector2 p = constellationStar(L, c, i);
            float sz = k >= 0.8f ? 2.0f : 1.0f;   // on a squeezed scene the grid shrinks: keep them hidden
            DrawRectangleRec((Rectangle){ p.x - sz / 2, p.y - sz / 2, sz, sz }, ColorAlpha(THEME_CREAM, 0.55f));
        }
    // a burst lifts the sky around it by 4 % of its colour (a wide radial
    // glow: a linear ramp bands into stripes), never reaching the buttons
    float lift = f.moments ? clamp01(1.0f - age / 0.9f) : 0.0f;
    if (lift > 0.0f) {
        Vector2 c = burstCentre(L, lb);
        float r = fminf(420.0f * k, c.x - L->calmX - 2.0f);
        Color lc = themeScale(lbColor, 0.04f * lift);
        lc.a = 255;
        if (r > 0.0f) {
            BeginBlendMode(BLEND_ADDITIVE);
            DrawCircleGradient(c, r, lc, BLACK);
            EndBlendMode();
        }
    }
    drawMoon(L);
    if (f.ambience)
        for (int i = 0; i < CLOUDS; i++) {
            Rectangle r1, r2;
            float a;
            cloud(L, i, at, &r1, &r2, &a);
            if (a <= 0.0f) continue;
            // #151B3D at 70 % over the sky behind it, drawn opaque so the
            // overlapping lobes stay one flat paper cut (and hide the moon)
            Color sky = ColorLerp(THEME_SKY, THEME_SKY_LOW, r1.y / h);
            Color ink = ColorLerp(sky, (Color){ 0x15, 0x1B, 0x3D, 0xFF }, a);
            DrawRectangleRounded(r1, 1.0f, 8, ink);
            DrawRectangleRounded(r2, 1.0f, 8, ink);
            float bump = r1.height * 0.9f;   // two soft bumps on the long back
            DrawCircleV((Vector2){ r1.x + r1.width * 0.34f, r1.y + r1.height * 0.35f }, bump, ink);
            DrawCircleV((Vector2){ r1.x + r1.width * 0.52f, r1.y + r1.height * 0.25f }, bump * 1.3f, ink);
        }
    if (f.moments) {
        for (int b = 0; b < BURSTS; b++) {
            float tau = sceneT - BURST[b].at;
            if (tau >= 0.0f && tau <= burstLength(b)) drawBurst(L, b, tau, loop);
        }
        if (m >= 0 && MOMENTS[m].kind == MOMENT_SHOOTING_STAR) {
            Vector2 hd, tl;
            float a;
            if (shootingStar(L, MOMENTS[m].variant, local, loop, &hd, &tl, &a)) {
                BeginBlendMode(BLEND_ADDITIVE);
                for (int seg = 0; seg < 6; seg++) {
                    float u0 = seg / 6.0f, u1 = (seg + 1) / 6.0f;
                    Vector2 p0 = { tl.x + (hd.x - tl.x) * u0, tl.y + (hd.y - tl.y) * u0 };
                    Vector2 p1 = { tl.x + (hd.x - tl.x) * u1, tl.y + (hd.y - tl.y) * u1 };
                    DrawLineEx(p0, p1, fmaxf(1.0f, 1.6f * k), ColorAlpha(THEME_CREAM, a * u1 * 0.8f));
                }
                DrawCircleV(hd, fmaxf(1.2f, 1.8f * k), ColorAlpha(THEME_CREAM, a));
                EndBlendMode();
            }
        }
    }
    // sky lanterns rise from behind the town
    if (f.ambience)
        for (int i = 0; i < SKY_LANTERNS; i++) {
            Vector2 p;
            float a;
            if (skyLantern(L, i, at, &p, &a)) drawLanternAt(p, k, detail, at, 40 + i, a, 2);
        }
    if (f.moments)
        for (int i = 0; i < 4; i++) {
            Vector2 p;
            float a;
            if (formationLantern(L, i, sceneT, loop, &p, &a)) drawLanternAt(p, k, detail, at, 50 + i, a, 2);
        }
    // the festival's warm glow and the plum haze over the rooftops; the hill
    // stands dark against them
    int gy = (int)(h * 0.50f), py = (int)(h * 0.46f), by = (int)L->baseY;
    DrawRectangleGradientV(0, gy, w, by - gy, ColorAlpha(THEME_VERMILION, 0.0f), ColorAlpha(THEME_VERMILION, 0.10f));
    DrawRectangleGradientV(0, py, w, by - py, ColorAlpha(THEME_PLUM_GLOW, 0.0f), ColorAlpha(THEME_PLUM_GLOW, 0.55f));
    drawHill(L);
    drawStalls(L);
    float rowLit[MENU_SCENE_ROW_MAX] = { 0 }, flash = 0.0f;
    int litRow = -1;
    if (m >= 0 && MOMENTS[m].kind == MOMENT_LINE_CLEAR && L->runSlots > 0) {
        litRow = MOMENTS[m].variant;
        menuSceneRowState(L, litRow, local, loop, MOMENTS[m].duration - FILL_TAIL, rowLit, &flash);
    }
    drawMenuTown(L, rowLit, litRow, flash);
    drawRiver(L, at, f.animate);
    if (f.ambience) drawFloaters(L, at, detail);
    drawBank(L);
    // the cast's rim: the last firework's colour, cooling to a faint cream
    float heat = f.moments ? clamp01(1.0f - age / 2.5f) : 0.0f;
    Color rim = ColorLerp(ColorAlpha(THEME_CREAM, 0.10f), ColorAlpha(ColorLerp(lbColor, THEME_CREAM, 0.2f), 0.85f),
                          heat * heat);
    drawCast(L, at, f.animate, rim);
    if (f.ambience)
        for (int i = 0; i < FIREFLIES; i++) {
            Vector2 p;
            float a;
            firefly(L, i, at, &p, &a);
            if (a <= 0.0f) continue;
            Color ff = (Color){ 0xD8, 0xF0, 0x7A, 0xFF };
            BeginBlendMode(BLEND_ADDITIVE);
            DrawCircleGradient(p, 6.0f * k, ColorAlpha(ff, 0.30f * a), ColorAlpha(ff, 0.0f));
            EndBlendMode();
            DrawRectangleRec((Rectangle){ p.x - 1, p.y - 1, 2, 2 }, ColorAlpha(ff, a));
        }
    (void)s;
}
