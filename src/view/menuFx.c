// W-470: motion over the painted menu plate (include/view/menuFx.h).
// Every element is a pure function of the view, the ambient clock t and the
// scene clock (the menu theme's position), emitted as primitives to one
// visitor: menuFxDraw draws them, menuFxAnimatedRects records them for the
// tests, so the two can never disagree.
#include "view/menuFx.h"
#include "view/menuScene.h"
#include "view/backgrounds.h"
#include "view/theme.h"
#include "rlgl.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

// ---------------------------------------------------------------- tunables
// water
#define STREAKS 40              // drifting shimmer streaks on the lake
#define STREAK_ALPHA 0.30f
#define GLITTER 34              // sparkles on the moon's glitter path
#define GLITTER_ALPHA 0.75f
// fireworks
#define REFLECT_SQUASH 0.33f    // a burst at y mirrors to H + (H - y) * this (the painting's own)
#define REFLECT_ALPHA 0.30f
#define BURST_GRAVITY 26.0f     // plate px/s^2 at radius 80 (scales with the burst)
#define KATAMONO_CHANCE 0.28f   // about 1 in 4.5 bursts carries a glowing piece (never two in a row)
#define DOUBLE_CHANCE 0.17f     // a quick second burst half a beat later
#define SKY_FLASH_ALPHA 0.07f   // a burst lights the sky and clouds round it
// the painted fireworks
#define PAINTED_PULSE 0.035f    // slow brightness pulse, additive
#define PAINTED_SPARKLE 0.8f
// clouds and mist
#define CLOUDS 4
#define MISTS 3
// the shade behind the button column (W-450)
#define SHADE_W 620.0f
#define SHADE_ALPHA 0.55f

static float H(unsigned i) { return festivalHash01(i); }
static unsigned mix(unsigned a, unsigned b) { return (a * 0x9E3779B1u) ^ (b * 0x85EBCA77u + 0x7F4A7C15u); }
static float clamp01(float v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }
static float smooth(float e0, float e1, float x) { float u = clamp01((x - e0) / (e1 - e0)); return u * u * (3.0f - 2.0f * u); }
static Color hex(unsigned v) { return (Color){ (unsigned char)(v >> 16), (unsigned char)(v >> 8), (unsigned char)v, 255 }; }
static Color lighten(Color c, float k) {
    return (Color){ (unsigned char)(c.r + (255 - c.r) * k), (unsigned char)(c.g + (255 - c.g) * k),
                    (unsigned char)(c.b + (255 - c.b) * k), c.a };
}

// ---------------------------------------------------------------- view
MenuFxView menuFxView(int w, int h) {
    if (w < 1) w = 1;
    if (h < 1) h = 1;
    MenuFxView v = { w, h, 0, 0, 0, 0 };
    v.s = fmaxf(w / MENUFX_PLATE_W, h / MENUFX_PLATE_H);
    v.ox = (w - MENUFX_PLATE_W * v.s) / 2.0f;
    v.oy = (h - MENUFX_PLATE_H * v.s) / 2.0f;
    v.calmX = 560.0f * fmaxf(1.0f, fminf(h / 900.0f, w / 1600.0f));
    return v;
}
Vector2 menuFxScreen(const MenuFxView *v, Vector2 p) { return (Vector2){ v->ox + p.x * v->s, v->oy + p.y * v->s }; }
Rectangle menuFxScreenRect(const MenuFxView *v, Rectangle r) {
    return (Rectangle){ v->ox + r.x * v->s, v->oy + r.y * v->s, r.width * v->s, r.height * v->s };
}
float menuFxPlateX(const MenuFxView *v, float x) { return (x - v->ox) / v->s; }
static bool rightOfCalm(const MenuFxView *v, Rectangle plate) { return v->ox + plate.x * v->s >= v->calmX; }

MenuFxFeatures menuFxFeatures(int detail) {
    MenuFxFeatures f = { 0 };
    f.animate = f.water = f.lanterns = f.mist = detail >= 1;
    f.sparkles = f.fireworks = f.painted = f.clouds = detail >= 2;
    return f;
}

// ---------------------------------------------------------------- regions
// The water, measured on the plate: the far shore (~y 700) to the railing's
// foot, the inn's stilts on the left, the bushes on the right. The cut-out
// keeps the railing bars, the dock and the bushes inside it.
static const Vector2 LAKE[] = {
    { 690, 702 }, { 1010, 697 }, { 1100, 692 }, { 1300, 696 }, { 1460, 700 }, { 1740, 708 },
    { 1750, 760 }, { 1600, 800 }, { 1480, 840 }, { 1420, 880 }, { 1300, 905 }, { 1100, 905 },
    { 900, 900 }, { 640, 885 }, { 625, 790 }, { 665, 775 },
};
#define LAKE_N ((int)(sizeof(LAKE) / sizeof(LAKE[0])))
bool menuFxInLake(Vector2 p) {
    bool in = false;
    for (int i = 0, j = LAKE_N - 1; i < LAKE_N; j = i++)
        if ((LAKE[i].y > p.y) != (LAKE[j].y > p.y) &&
            p.x < (LAKE[j].x - LAKE[i].x) * (p.y - LAKE[i].y) / (LAKE[j].y - LAKE[i].y) + LAKE[i].x)
            in = !in;
    return in;
}
Rectangle menuFxLakeBounds(void) { return (Rectangle){ 625, 692, 1125, 213 }; }
Rectangle menuFxSkyBounds(void) { return (Rectangle){ 160, 100, 1700, 600 }; }
// The moon's glitter path on the water: a trapezoid under the moon.
static bool inGlitter(Vector2 p) {
    if (p.y < 712.0f || p.y > 895.0f) return false;
    float u = (p.y - 712.0f) / 183.0f;
    return p.x >= 1165.0f - 60.0f * u && p.x <= 1215.0f + 60.0f * u;
}

// The floating lanterns: on the water (x, y, half height), in the sky.
typedef struct Lantern { float x, y, r; } Lantern;
static const Lantern LAKE_LANTERNS[] = {
    { 944, 701, 6 }, { 872, 704, 7 }, { 782, 705, 7 }, { 859, 744, 8 }, { 778, 750, 8 }, { 993, 760, 10 }, { 1302, 783, 10 },
};
static const Lantern SKY_LANTERNS[] = {
    { 1008, 213, 6 }, { 1309, 276, 4 }, { 1076, 460, 5 }, { 942, 529, 4 }, { 722, 532, 5 }, { 631, 532, 4 },
    { 679, 493, 4 }, { 1308, 561, 4 }, { 888, 572, 4 }, { 1006, 628, 4 }, { 1435, 631, 4 }, { 737, 653, 4 },
};
#define NLAKE_LANTERNS ((int)(sizeof(LAKE_LANTERNS) / sizeof(LAKE_LANTERNS[0])))
#define NSKY_LANTERNS ((int)(sizeof(SKY_LANTERNS) / sizeof(SKY_LANTERNS[0])))

// ---------------------------------------------------------------- painted fireworks
// The four baked into the plate: centre, radius, colour, and their painted
// rising trail (x0,y0 at the burst, x1,y1 lower down). Delete the rows for a
// plate without them.
static const MenuFxPainted PAINTED[] = {
    { 858, 250, 112, { 0xC0, 0x7B, 0xFF, 255 }, 862, 290, 862, 465 },   // purple T
    { 680, 368, 76, { 0x6B, 0xE3, 0x8A, 255 }, 702, 388, 752, 470 },    // green S
    { 970, 383, 80, { 0x4F, 0xD8, 0xF0, 255 }, 952, 412, 895, 515 },    // cyan I
    { 1296, 416, 66, { 0xFF, 0xD2, 0x7A, 255 }, 1282, 440, 1250, 500 }, // gold, right of the shrine
};
#define NPAINTED ((int)(sizeof(PAINTED) / sizeof(PAINTED[0])))
int menuFxPaintedCount(void) { return NPAINTED; }
const MenuFxPainted *menuFxPainted(void) { return PAINTED; }

// ---------------------------------------------------------------- code fireworks
// Open sky, in launch order: consecutive bursts sit far apart. Clear of the
// eaves' lanterns, the fūrin, the shoji and (mostly) the painted bursts.
static const MenuFxSpot SPOTS[MENUFX_SPOTS] = {
    { 1470, 232, 98 },   // high, between the moon and the fūrin
    { 1035, 505, 50 },   // low, over the ridge left of the shrine
    { 1650, 312, 94 },   // right, over the painted clouds
    { 1082, 182, 54 },   // left of the moon's top
    { 1605, 440, 80 },   // over the right mountain
    { 1230, 180, 44 },   // on the moon's top edge
    { 1768, 462, 60 },   // far right, low
    { 1392, 332, 58 },   // right of the moon
};
const MenuFxSpot *menuFxSpots(void) { return SPOTS; }
static const Color PALETTE[6] = {
    { 0xFF, 0xD2, 0x7A, 255 },   // gold
    { 0xFF, 0x5E, 0x4E, 255 },   // red
    { 0x6B, 0xE3, 0x8A, 255 },   // green
    { 0x62, 0x92, 0xFF, 255 },   // blue
    { 0xFF, 0xF4, 0xE2, 255 },   // white
    { 0xC0, 0x7B, 0xFF, 255 },   // purple
};
static Color pieceColor(int p) {
    static const Color C[7] = { THEME_PIECE_I, THEME_PIECE_O, THEME_PIECE_T, THEME_PIECE_S,
                                THEME_PIECE_Z, THEME_PIECE_J, THEME_PIECE_L };
    return C[p >= 0 && p < 7 ? p : 2];
}
// cells (col, row) of I O T S Z J L in a 4 x 2 box
static const signed char PIECE[7][4][2] = {
    { { 0, 0 }, { 1, 0 }, { 2, 0 }, { 3, 0 } }, { { 0, 0 }, { 1, 0 }, { 0, 1 }, { 1, 1 } },
    { { 1, 0 }, { 0, 1 }, { 1, 1 }, { 2, 1 } }, { { 1, 0 }, { 2, 0 }, { 0, 1 }, { 1, 1 } },
    { { 0, 0 }, { 1, 0 }, { 1, 1 }, { 2, 1 } }, { { 0, 0 }, { 0, 1 }, { 1, 1 }, { 2, 1 } },
    { { 2, 0 }, { 0, 1 }, { 1, 1 }, { 2, 1 } },
};
static const signed char PIECE_W[7] = { 4, 2, 3, 3, 3, 3, 3 }, PIECE_H[7] = { 1, 2, 2, 2, 2, 2, 2 };

Rectangle menuFxBurstReach(Vector2 c, float r) {
    float droop = 0.5f * BURST_GRAVITY * (r / 80.0f) * MENUFX_BLOOM_S * MENUFX_BLOOM_S;
    float e = r * 1.1f + 6.0f;
    return (Rectangle){ c.x - e, c.y - e, 2.0f * e, 2.0f * e + droop };
}

static float g_when[MENUFX_SCHEDULE_MAX];
static int g_whenN = -1;
// Bursts every 2 or 3 beats (1.4-2.1 s), a quick double now and then, and a
// short lull every ten or so: never a constant wall. Beats 1..126 of the 128.
static void buildSchedule(void) {
    if (g_whenN >= 0) return;
    int n = 0, sinceLull = 0;
    float b = 1.0f;
    while (b <= 126.0f && n < MENUFX_SCHEDULE_MAX) {
        g_when[n++] = b * MENU_SCENE_BEAT;
        if (n < MENUFX_SCHEDULE_MAX && H(n * 31u + 7u) < DOUBLE_CHANCE) g_when[n++] = (b + 0.5f) * MENU_SCENE_BEAT;
        float step = H(n * 17u + 3u) < 0.5f ? 2.0f : 3.0f;
        if (++sinceLull >= 9 && H(n * 13u + 5u) < 0.5f) {
            step = 5.0f;
            sinceLull = 0;
        }
        b += step;
    }
    g_whenN = n;
}
int menuFxScheduleCount(void) { buildSchedule(); return g_whenN; }
float menuFxScheduleTime(int i) { buildSchedule(); return i >= 0 && i < g_whenN ? g_when[i] : -1.0f; }

static unsigned burstSeed(int i, unsigned loop) { return mix((unsigned)i * 2654435761u + 11u, loop); }
// katamono stay sparing: never two in a row
static bool isKatamono(int i, unsigned loop) {
    if (H(burstSeed(i, loop) + 3u) >= KATAMONO_CHANCE) return false;
    return i == 0 || H(burstSeed(i - 1, loop) + 3u) >= KATAMONO_CHANCE;
}
static bool burstFor(const MenuFxView *v, int i, unsigned loop, float age, MenuFxBurst *out) {
    unsigned seed = burstSeed(i, loop);
    float scale = 0.85f + 0.15f * H(seed + 1u);
    int base = (int)(((unsigned)i + loop * 3u) % MENUFX_SPOTS);
    Rectangle plate = { 0, 0, MENUFX_PLATE_W, MENUFX_PLATE_H };
    // first a spot wholly on screen (narrow screens crop the plate's sides), then any right of the calm line
    for (int k = 0; k < 2 * MENUFX_SPOTS; k++) {
        const MenuFxSpot *sp = &SPOTS[(base + k) % MENUFX_SPOTS];
        Vector2 c = { sp->x, sp->y };
        Rectangle reach = menuFxBurstReach(c, sp->r * scale);
        if (!rightOfCalm(v, reach) || reach.x < plate.x || reach.x + reach.width > plate.width || reach.y < 0) continue;
        if (k < MENUFX_SPOTS && v->ox + (reach.x + reach.width) * v->s > v->w) continue;
        out->entry = i;
        out->loop = loop;
        out->age = age;
        out->centre = c;
        out->radius = sp->r * scale;
        out->seed = seed;
        out->style = isKatamono(i, loop) ? MENUFX_KATAMONO : (H(seed + 4u) < 0.6f ? MENUFX_CHRYSANTHEMUM : MENUFX_PEONY);
        out->piece = out->style == MENUFX_KATAMONO ? (int)(H(mix(seed, 0x5EEDu)) * 7.0f) % 7 : -1;
        out->color = out->piece >= 0 ? pieceColor(out->piece) : PALETTE[(int)(H(seed + 2u) * 6.0f) % 6];
        return true;
    }
    return false;
}
int menuFxActiveBursts(const MenuFxView *v, float sceneT, unsigned loop, MenuFxBurst *out, int max) {
    buildSchedule();
    sceneT = menuSceneWrap(sceneT);
    int total = 0;
    for (int i = 0; i < g_whenN; i++) {
        float age = sceneT - (g_when[i] - MENUFX_RISE_S);
        unsigned L = loop;
        if (age < 0.0f) { age += MENU_SCENE_PERIOD; L = loop - 1u; }          // launched before the seam
        else if (age >= MENU_SCENE_PERIOD) { age -= MENU_SCENE_PERIOD; L = loop + 1u; }   // the next loop's first
        if (age >= MENUFX_LIFE_S) continue;
        MenuFxBurst b;
        if (!burstFor(v, i, L, age, &b)) continue;
        if (total < max) out[total] = b;
        total++;
    }
    return total;
}

// A ray's dot at bloom time tau: out fast and easing, then drooping.
static Vector2 rayAt(const MenuFxBurst *b, float ang, float speed, float tau) {
    float ex = 1.0f - expf(-4.2f * tau);
    float g = BURST_GRAVITY * (b->radius / 80.0f);
    return (Vector2){ b->centre.x + cosf(ang) * b->radius * speed * ex,
                      b->centre.y + sinf(ang) * b->radius * speed * ex + 0.5f * g * tau * tau };
}
static float bloomAlpha(float tau) {
    if (tau < 0.06f) return tau / 0.06f;
    return 1.0f - smooth(0.55f, MENUFX_BLOOM_S, tau);
}
int menuFxBurstDots(const MenuFxBurst *b, MenuFxDot *out, int max) {
    int n = 0;
    if (b->age < MENUFX_RISE_S) {
        // the shell climbs from behind the hills, slowing, a faint trail under it
        float u = b->age / MENUFX_RISE_S;
        Vector2 from = { b->centre.x + (H(b->seed + 9u) - 0.5f) * 30.0f, fminf(b->centre.y + 300.0f, 660.0f) };
        Color c = hex(0xFFE6B0);
        float fade = 0.4f + 0.6f * u;
        Vector2 at[8];
        int m = 0;
        for (int j = 0; j < 8; j++) {
            float uj = u - j * 0.04f;
            if (uj < 0.0f) break;
            float e = 1.0f - (1.0f - uj) * (1.0f - uj);
            at[m++] = (Vector2){ from.x + (b->centre.x - from.x) * e, from.y + (b->centre.y - from.y) * e };
        }
        if (m > 1 && n < max) out[n++] = (MenuFxDot){ at[0], at[m - 1], 4.5f, 0.6f * fade, c, false, true };
        for (int j = 0; j < m && n < max; j += 2)
            out[n++] = (MenuFxDot){ at[j], at[j], j == 0 ? 12.0f : 7.0f - j * 0.5f, (j == 0 ? 1.0f : 0.5f * (1.0f - j / 8.0f)) * fade,
                                    c, j == 0, false };
        return n;
    }
    float tau = b->age - MENUFX_RISE_S;
    float a = bloomAlpha(tau);
    if (a <= 0.0f) return 0;
    int style = b->style;
    int rays = style == MENUFX_PEONY ? 40 + (int)(H(b->seed + 6u) * 8) : style == MENUFX_CHRYSANTHEMUM ? 58 + (int)(H(b->seed + 6u) * 14) : 44;
    // chrysanthemum: long streaking rays with a dotted tail; peony: fat round
    // stars, short streaks; katamono: a crisp ring round its piece
    float streakS = style == MENUFX_CHRYSANTHEMUM ? 0.8f : style == MENUFX_PEONY ? 0.14f : 0.35f;
    int tailDots = style == MENUFX_CHRYSANTHEMUM ? 3 : 0;
    float k = 0.75f + 0.25f * b->radius / 80.0f;
    float headSize = (style == MENUFX_PEONY ? 16.0f : 11.0f) * k;
    Color head = lighten(b->color, tau < 0.35f ? 0.6f : 0.3f);
    for (int r = 0; r < rays && n < max; r++) {
        unsigned rs = mix(b->seed, (unsigned)r);
        float ang = 2.0f * PI * r / rays + (H(rs) - 0.5f) * 0.12f;
        float speed = 0.86f + 0.14f * H(rs + 1u);
        // late on, the stars glitter: each flickers on its own phase, whiter
        float glit = tau > 0.9f ? 0.35f + 0.65f * fabsf(sinf(tau * (17.0f + 9.0f * H(rs + 2u)) + r * 1.7f)) : 1.0f;
        Vector2 p = rayAt(b, ang, speed, tau);
        Vector2 tail = rayAt(b, ang, speed, fmaxf(0.0f, tau - streakS));
        out[n++] = (MenuFxDot){ p, tail, 5.0f * k, a * (style == MENUFX_CHRYSANTHEMUM ? 1.0f : 0.8f), lighten(b->color, 0.15f), false, true };
        if (n < max) out[n++] = (MenuFxDot){ p, p, headSize, a * glit, glit < 1.0f ? lighten(head, 0.35f * (1.0f - glit)) : head, true, false };
        for (int j = 1; j <= tailDots && n < max; j++) {
            float tj = tau - streakS * (0.25f + 0.25f * j) * (0.75f + 0.5f * H(rs + 4u));   // dashes, never a ring
            if (tj <= 0.0f) break;
            out[n++] = (MenuFxDot){ rayAt(b, ang, speed, tj), p, 8.0f * k, a * 0.7f * (1.0f - j / 4.0f), b->color, false, false };
        }
    }
    return n;
}
bool menuFxReflect(Vector2 p, float t, Vector2 *out) {
    float y = MENUFX_HORIZON_Y + (MENUFX_HORIZON_Y - p.y) * REFLECT_SQUASH;
    Vector2 q = { p.x + 3.0f * sinf(y * 0.21f + t * 2.6f) + 1.5f * sinf(y * 0.57f - t * 3.7f), y };
    if (!menuFxInLake(q)) return false;
    *out = q;
    return true;
}

// ---------------------------------------------------------------- primitives
typedef enum PrimKind {
    PRIM_DOT = 0,     // the soft dot, additive (stretched for water streaks)
    PRIM_STREAK,      // a soft line, tail dim to head bright, additive
    PRIM_CELL,        // a katamono cell: additive fill and outline
    PRIM_CLOUD,       // a cloud wisp, alpha blended
    PRIM_MIST,        // a scrolling mist band, alpha blended, faded at both ends
    PRIM_MOON,        // the moon's glow, alpha blended
    PRIM_LAKE_BEGIN,  // water effects follow, clipped to the lake
    PRIM_LAKE_END,    // ...then the foreground cut-out goes over them
} PrimKind;
typedef struct Prim {
    int kind, region;
    bool animated;
    Rectangle dest;   // screen
    Vector2 plate;    // the element's anchor, plate px
    Color color;
    float alpha;
    int variant;      // cloud: which wisp
    float u0;         // mist: scroll, texels
    float fadeL, fadeR;   // mist: fade widths, screen px
    Vector2 c;        // streak: centre, length, width (screen), angle (degrees)
    float len, wid, rot;
} Prim;
typedef struct Visitor { void (*emit)(struct Visitor *self, const Prim *p); } Visitor;
static MenuFxDot g_dots[MENUFX_MAX_DOTS];   // one burst's sparks at a time (kept off the wasm stack)

static void dot(Visitor *vis, const MenuFxView *v, int region, Vector2 plate, float w, float h, Color c, float a) {
    if (a <= 0.003f) return;
    Vector2 s = menuFxScreen(v, plate);
    float sw = fmaxf(w * v->s, 1.5f), sh = fmaxf(h * v->s, 1.5f);
    Prim p = { PRIM_DOT, region, true, { s.x - sw / 2, s.y - sh / 2, sw, sh }, plate, c, clamp01(a), 0, 0, 0, 0 };
    if (p.dest.x < v->calmX) return;   // the button column stays still
    vis->emit(vis, &p);
}

// a ray's motion streak from tail to head (plate px)
static void streak(Visitor *vis, const MenuFxView *v, int region, Vector2 from, Vector2 to, float w, Color c, float a) {
    if (a <= 0.003f) return;
    Vector2 s0 = menuFxScreen(v, from), s1 = menuFxScreen(v, to);
    float dx = s1.x - s0.x, dy = s1.y - s0.y, len = sqrtf(dx * dx + dy * dy), sw = fmaxf(w * v->s, 1.5f);
    if (len < sw) {
        dot(vis, v, region, to, w, w, c, a * 0.6f);
        return;
    }
    float ca = dx / len, sa = dy / len;
    len += sw * 0.5f;
    Vector2 mid = { (s0.x + s1.x) / 2, (s0.y + s1.y) / 2 };
    float hx = fabsf(ca) * len / 2 + fabsf(sa) * sw / 2, hy = fabsf(sa) * len / 2 + fabsf(ca) * sw / 2;
    Prim p = { PRIM_STREAK, region, true, { mid.x - hx, mid.y - hy, 2 * hx, 2 * hy }, { (from.x + to.x) / 2, (from.y + to.y) / 2 },
               c, clamp01(a), 0, 0, 0, 0, mid, len, sw, atan2f(dy, dx) * RAD2DEG };
    if (p.dest.x < v->calmX) return;
    vis->emit(vis, &p);
}

static void emitMoon(Visitor *vis, const MenuFxView *v, MenuFxFeatures f, float t) {
    Vector2 moon = { 1155.0f, 315.0f };
    float r = 190.0f;
    Rectangle reach = { moon.x - r, moon.y - r, 2 * r, 2 * r };
    bool breathe = f.animate && rightOfCalm(v, reach);
    float b = breathe ? 0.5f + 0.5f * sinf(t * 0.8f) : 0.5f;
    Prim p = { PRIM_MOON, MENUFX_REGION_SKY, breathe, menuFxScreenRect(v, reach), moon, THEME_GOLD, 0.05f + 0.05f * b, 0, 0, 0, 0 };
    vis->emit(vis, &p);
}

static void emitWater(Visitor *vis, const MenuFxView *v, MenuFxFeatures f, float t, const MenuFxBurst *bursts, int nb) {
    Rectangle lb = menuFxLakeBounds();
    if (f.water) {
        for (int i = 0; i < STREAKS; i++) {
            float period = 4.5f + 3.0f * H(i * 7u + 1u);
            float local = t + H(i * 3u + 2u) * period;
            unsigned cyc = (unsigned)floorf(local / period);
            float u = local / period - cyc;
            // a spot for this cycle whose whole drift stays on the water
            unsigned s = mix((unsigned)i, cyc);
            float drift = (8.0f + 10.0f * H(s + 5u)) * (H(s + 6u) < 0.5f ? -1.0f : 1.0f);
            Vector2 p = { 0, 0 };
            bool ok = false;
            for (unsigned k = 0; k < 6 && !ok; k++) {
                unsigned sk = mix((unsigned)i * 97u + k, cyc);
                p = (Vector2){ lb.x + H(sk) * lb.width, lb.y + 8.0f + powf(H(sk + 1u), 0.8f) * (lb.height - 8.0f) };
                Vector2 a = { p.x - drift / 2, p.y }, b = { p.x + drift / 2, p.y };
                ok = menuFxInLake(a) && menuFxInLake(b) && !inGlitter(a) && !inGlitter(b);
            }
            if (!ok) continue;
            float depth = clamp01((p.y - MENUFX_HORIZON_Y) / 200.0f);
            p.x += (u - 0.5f) * drift;
            float len = 16.0f + 64.0f * depth * (0.6f + 0.4f * H(s + 7u));
            float th = (1.4f + 2.0f * depth) * 2.2f;
            float a = STREAK_ALPHA * (0.6f + 0.6f * H(s + 8u)) * sinf(PI * u);
            dot(vis, v, MENUFX_REGION_LAKE, p, len, th, hex(0xC8DCFF), a);
        }
    }
    if (f.lanterns) {
        // the floating lanterns' light shivers on the water under them
        for (int i = 0; i < NLAKE_LANTERNS; i++) {
            const Lantern *l = &LAKE_LANTERNS[i];
            float fl = 0.5f + 0.3f * sinf(t * 3.1f + i * 2.3f) + 0.2f * sinf(t * 7.7f + i * 1.1f);
            dot(vis, v, MENUFX_REGION_LAKE, (Vector2){ l->x + 1.5f * sinf(t * 2.2f + i), l->y + l->r * 2.6f },
                l->r * 2.0f, l->r * 4.5f, hex(0xFFC870), 0.10f + 0.10f * fl);
        }
    }
    if (f.sparkles) {
        // the moon's path glitters: short bright twinkles, a few longer glints
        for (int i = 0; i < GLITTER; i++) {
            float period = 0.6f + 0.9f * H(i * 5u + 3u);
            float local = t + H(i * 11u + 4u) * period;
            unsigned cyc = (unsigned)floorf(local / period);
            float u = local / period - cyc;
            unsigned s = mix((unsigned)i * 131u + 5u, cyc);
            float y = 714.0f + powf(H(s + 1u), 0.7f) * 178.0f;
            float w = (y - 712.0f) / 183.0f;
            Vector2 p = { 1190.0f + (H(s) - 0.5f) * (50.0f + 120.0f * w), y };
            if (!menuFxInLake(p)) continue;
            float tw = sinf(PI * u);
            tw = tw * tw * tw;
            float size = 4.0f + 5.0f * H(s + 2u) * (0.5f + w);
            Color c = hex(0xFFF0C8);
            if (i < 10) {
                dot(vis, v, MENUFX_REGION_LAKE, p, size * 5.0f, size * 0.7f, hex(0xFFE2A0), 0.35f * tw);
            } else {
                dot(vis, v, MENUFX_REGION_LAKE, p, size, size, c, GLITTER_ALPHA * tw);
                if (H(s + 3u) < 0.35f) {   // the brightest throw a little cross
                    dot(vis, v, MENUFX_REGION_LAKE, p, size * 3.2f, size * 0.35f, c, 0.6f * tw);
                    dot(vis, v, MENUFX_REGION_LAKE, p, size * 0.35f, size * 2.4f, c, 0.45f * tw);
                }
            }
        }
    }
    if (f.fireworks) {
        // every burst mirrors in the lake: squashed, faint, rippling
        MenuFxDot *dots = g_dots;
        for (int b = 0; b < nb; b++) {
            int n = menuFxBurstDots(&bursts[b], dots, MENUFX_MAX_DOTS);
            for (int k = 0; k < n; k++) {
                if (!dots[k].head) continue;
                Vector2 q;
                if (!menuFxReflect(dots[k].p, t, &q)) continue;
                dot(vis, v, MENUFX_REGION_LAKE, q, dots[k].size * 2.2f, dots[k].size * 0.7f, dots[k].color,
                    REFLECT_ALPHA * dots[k].alpha);
            }
            float tau = bursts[b].age - MENUFX_RISE_S;
            Vector2 q;
            if (tau >= 0.0f && tau < 0.5f && menuFxReflect(bursts[b].centre, t, &q))
                dot(vis, v, MENUFX_REGION_LAKE, q, bursts[b].radius * 1.6f, bursts[b].radius * 0.5f,
                    lighten(bursts[b].color, 0.4f), 0.35f * (1.0f - tau / 0.5f));
        }
    }
}

static void emitCloudsAndPainted(Visitor *vis, const MenuFxView *v, MenuFxFeatures f, float t) {
    if (f.clouds) {
        // slow wisps drifting left over the sky band; they fade in clear of the
        // buttons and out before the right shoji, and may cross the moon
        static const float CY[CLOUDS] = { 250, 345, 190, 450 }, CW[CLOUDS] = { 430, 360, 300, 400 },
                           CH[CLOUDS] = { 110, 90, 78, 100 }, CV[CLOUDS] = { 5.0f, 3.6f, 6.4f, 4.2f },
                           CA[CLOUDS] = { 0.45f, 0.40f, 0.18f, 0.35f };
        // they keep to the right of the painted T, S and I, and thin out to
        // a veil where they cross the moon or the gold burst
        static const Rectangle KEEP[] = { { 1033, 193, 244, 244 }, { 1230, 350, 132, 132 } };
        float lx = fmaxf(1000.0f, menuFxPlateX(v, v->calmX) + 4.0f), rx = 1855.0f;
        for (int i = 0; i < CLOUDS; i++) {
            float span = rx - lx + CW[i];
            if (span <= CW[i]) continue;
            float x = rx - fmodf(t * CV[i] + H(i * 19u + 2u) * span, span);   // right edge
            float left = x - CW[i];
            float a = CA[i] * smooth(lx, lx + 160.0f, left) * smooth(rx, rx - 160.0f, x);
            Rectangle body = { left + CW[i] * 0.15f, CY[i] - CH[i] * 0.3f, CW[i] * 0.7f, CH[i] * 0.6f };
            float cover = 0.0f;
            for (int k = 0; k < (int)(sizeof(KEEP) / sizeof(KEEP[0])); k++) {
                Rectangle o = GetCollisionRec(body, KEEP[k]);
                cover += o.width * o.height / (KEEP[k].width * KEEP[k].height < body.width * body.height ? KEEP[k].width * KEEP[k].height : body.width * body.height);
            }
            a *= 1.0f - 0.88f * clamp01(cover);
            if (a <= 0.003f || left < lx) continue;
            Rectangle r = { left, CY[i] - CH[i] / 2, CW[i], CH[i] };
            Prim p = { PRIM_CLOUD, MENUFX_REGION_SKY, true, menuFxScreenRect(v, r), { left + CW[i] / 2, CY[i] },
                       WHITE, a, i % 2, 0, 0, 0 };
            if (p.dest.x < v->calmX) continue;
            vis->emit(vis, &p);
        }
    }
    if (f.painted) {
        for (int i = 0; i < NPAINTED; i++) {
            const MenuFxPainted *pf = &PAINTED[i];
            Rectangle reach = { pf->x - pf->r * 1.15f, pf->y - pf->r * 1.15f, pf->r * 2.3f, pf->r * 2.3f };
            if (rightOfCalm(v, reach))   // a slow breath of light over the whole burst
                dot(vis, v, MENUFX_REGION_SKY, (Vector2){ pf->x, pf->y }, pf->r * 2.3f, pf->r * 2.3f, pf->color,
                    PAINTED_PULSE * (1.0f + sinf(t * 0.7f + i * 1.9f)));
            int count = (int)(pf->r / 6.0f) + 3;
            for (int k = 0; k < count; k++) {
                float period = 1.6f + 1.4f * H(i * 37u + k * 5u);
                float local = t + H(i * 41u + k * 7u + 1u) * period;
                unsigned cyc = (unsigned)floorf(local / period);
                float u = local / period - cyc;
                if (u > 0.3f) continue;
                float tw = sinf(PI * u / 0.3f);
                tw *= tw;
                unsigned s = mix((unsigned)(i * 64 + k), cyc);
                Vector2 p;
                if (k < 2) {   // along the painted rising trail
                    float w = H(s);
                    p = (Vector2){ pf->tx0 + (pf->tx1 - pf->tx0) * w, pf->ty0 + (pf->ty1 - pf->ty0) * w };
                } else {       // out along the rays
                    float ang = H(s) * 2.0f * PI, rr = pf->r * (0.45f + 0.55f * H(s + 1u));
                    p = (Vector2){ pf->x + cosf(ang) * rr, pf->y + sinf(ang) * rr };
                }
                float size = 5.0f + 4.0f * H(s + 2u);
                Color c = lighten(pf->color, 0.55f);
                dot(vis, v, MENUFX_REGION_SKY, p, size, size, c, PAINTED_SPARKLE * tw);
                if (H(s + 3u) < 0.4f) {
                    dot(vis, v, MENUFX_REGION_SKY, p, size * 2.8f, size * 0.32f, c, 0.55f * tw);
                    dot(vis, v, MENUFX_REGION_SKY, p, size * 0.32f, size * 2.8f, c, 0.55f * tw);
                }
            }
        }
    }
}

static void emitSkyLanterns(Visitor *vis, const MenuFxView *v, MenuFxFeatures f, float t) {
    if (!f.lanterns) return;
    for (int i = 0; i < NSKY_LANTERNS; i++) {
        const Lantern *l = &SKY_LANTERNS[i];
        float fl = 0.5f + 0.3f * sinf(t * 2.7f + i * 1.9f) + 0.2f * sinf(t * 6.3f + i * 0.7f);
        dot(vis, v, MENUFX_REGION_SKY, (Vector2){ l->x, l->y }, l->r * 7.0f, l->r * 7.0f, hex(0xFFC060), 0.10f + 0.10f * fl);
    }
    for (int i = 0; i < NLAKE_LANTERNS; i++) {
        const Lantern *l = &LAKE_LANTERNS[i];
        float fl = 0.5f + 0.3f * sinf(t * 3.1f + i * 2.3f) + 0.2f * sinf(t * 7.7f + i * 1.1f);
        dot(vis, v, MENUFX_REGION_LAKE, (Vector2){ l->x, l->y }, l->r * 6.0f, l->r * 6.0f, hex(0xFFC060), 0.12f + 0.12f * fl);
    }
}

static void emitBursts(Visitor *vis, const MenuFxView *v, const MenuFxBurst *bursts, int nb) {
    MenuFxDot *dots = g_dots;
    for (int b = 0; b < nb; b++) {
        const MenuFxBurst *B = &bursts[b];
        float tau = B->age - MENUFX_RISE_S;
        if (tau >= 0.0f && tau < 0.9f) {
            // the sky lights round it, never reaching the buttons
            float d = B->radius * 4.4f;
            Vector2 c = menuFxScreen(v, B->centre);
            d = fminf(d, 2.0f * (c.x - v->calmX) / v->s);
            if (d > 0.0f) dot(vis, v, MENUFX_REGION_SKY, B->centre, d, d, B->color, SKY_FLASH_ALPHA * (1.0f - tau / 0.9f));
        }
        int n = menuFxBurstDots(B, dots, MENUFX_MAX_DOTS);
        for (int k = 0; k < n; k++)
            if (dots[k].streak) streak(vis, v, MENUFX_REGION_SKY, dots[k].tail, dots[k].p, dots[k].size, dots[k].color, dots[k].alpha);
            else dot(vis, v, MENUFX_REGION_SKY, dots[k].p, dots[k].size, dots[k].size, dots[k].color, dots[k].alpha);
        if (tau >= 0.0f && tau < 0.35f) {   // the core flash
            float k = 1.0f - tau / 0.35f;
            dot(vis, v, MENUFX_REGION_SKY, B->centre, B->radius * 0.9f, B->radius * 0.9f, lighten(B->color, 0.7f), 0.9f * k * k);
        }
        if (B->piece >= 0 && tau >= 0.04f) {
            // katamono: the piece glows in the middle, as in the painted ones
            float a = smooth(0.04f, 0.2f, tau) * (1.0f - smooth(0.9f, 2.0f, tau));
            if (a <= 0.003f) continue;
            float cell = B->radius * 0.2f;
            int p = B->piece;
            float g = 0.25f * BURST_GRAVITY * (B->radius / 80.0f) * tau * tau;
            Vector2 o = { B->centre.x - PIECE_W[p] * cell / 2, B->centre.y - PIECE_H[p] * cell / 2 + g };
            dot(vis, v, MENUFX_REGION_SKY, (Vector2){ B->centre.x, B->centre.y + g }, PIECE_W[p] * cell * 1.8f,
                PIECE_W[p] * cell * 1.8f, B->color, 0.22f * a);
            for (int c = 0; c < 4; c++) {
                Rectangle r = { o.x + PIECE[p][c][0] * cell, o.y + PIECE[p][c][1] * cell, cell, cell };
                Prim pr = { PRIM_CELL, MENUFX_REGION_SKY, true, menuFxScreenRect(v, r),
                            { r.x + cell / 2, r.y + cell / 2 }, lighten(B->color, 0.1f), a, 0, 0, 0, 0 };
                if (pr.dest.x >= v->calmX) vis->emit(vis, &pr);
            }
        }
    }
}

static void emitMist(Visitor *vis, const MenuFxView *v, MenuFxFeatures f, float t) {
    if (!f.mist) return;
    // low bands over the mountains' foot and the far shore, all above the
    // railing; the left end may brush the button column, but only very faint
    static const float MY[MISTS] = { 600, 652, 700 }, MH[MISTS] = { 70, 80, 56 }, MV[MISTS] = { 3.0f, 6.0f, -4.0f },
                       MA[MISTS] = { 0.10f, 0.15f, 0.12f }, MX0[MISTS] = { 880, 690, 700 }, MX1[MISTS] = { 1855, 1855, 1760 };
    float calmPlate = menuFxPlateX(v, v->calmX);
    for (int i = 0; i < MISTS; i++) {
        float x0 = fmaxf(MX0[i], calmPlate - 40.0f), x1 = MX1[i];
        if (x1 - x0 < 200.0f) continue;
        Rectangle r = { x0, MY[i] - MH[i] / 2, x1 - x0, MH[i] };
        Prim p = { PRIM_MIST, MENUFX_REGION_MIST, true, menuFxScreenRect(v, r), { (x0 + x1) / 2, MY[i] },
                   hex(0xC4CCE8), MA[i], i, t * MV[i] + i * 137.0f, 220.0f * v->s, 160.0f * v->s };
        vis->emit(vis, &p);
    }
}

// The whole frame, back to front.
static void visitFrame(Visitor *vis, const MenuFxView *v, MenuFxFeatures f, float t, float sceneT, unsigned loop) {
    MenuFxBurst bursts[MENUFX_MAX_BURSTS];
    int nb = 0;
    if (f.fireworks) {
        nb = menuFxActiveBursts(v, sceneT, loop, bursts, MENUFX_MAX_BURSTS);
        if (nb > MENUFX_MAX_BURSTS) nb = MENUFX_MAX_BURSTS;
    }
    if (!f.animate) t = 0.0f;
    emitMoon(vis, v, f, t);
    if (f.water || f.lanterns || f.sparkles || f.fireworks) {   // Minimal: no lake pass, no cut-out
        Prim begin = { PRIM_LAKE_BEGIN, MENUFX_REGION_LAKE, false, menuFxScreenRect(v, menuFxLakeBounds()), { 0, 0 }, WHITE, 1, 0, 0, 0, 0 };
        vis->emit(vis, &begin);
        emitWater(vis, v, f, t, bursts, nb);
        Prim end = begin;
        end.kind = PRIM_LAKE_END;
        vis->emit(vis, &end);
    }
    emitCloudsAndPainted(vis, v, f, t);
    emitSkyLanterns(vis, v, f, t);
    emitBursts(vis, v, bursts, nb);
    emitMist(vis, v, f, t);
}

// ---------------------------------------------------------------- rects (tests)
typedef struct RectVisitor { Visitor base; MenuFxRect *out; int max, n; } RectVisitor;
static void recordRect(Visitor *self, const Prim *p) {
    RectVisitor *rv = (RectVisitor *)self;
    if (!p->animated || p->kind == PRIM_LAKE_BEGIN || p->kind == PRIM_LAKE_END) return;
    if (rv->n < rv->max) rv->out[rv->n] = (MenuFxRect){ p->dest, p->plate, p->region, p->alpha };
    rv->n++;
}
int menuFxAnimatedRects(const MenuFxView *v, MenuFxFeatures f, float t, float sceneT, unsigned loop,
                        MenuFxRect *out, int max) {
    RectVisitor rv = { { recordRect }, out, max, 0 };
    visitFrame(&rv.base, v, f, t, sceneT, loop);
    return rv.n;
}

// ---------------------------------------------------------------- cut-out
// Wood (the railing, the dock, the inn's stilts), near-black and foliage are
// foreground; the rest inside the lake outline is water.
static bool isForeground(const unsigned char *px) {
    int r = px[0], g = px[1], b = px[2];
    bool wood = r - g > 18 && g - b < 35 && r - b > 25;
    bool dark = r + g + b < 75;
    bool leaf = g >= b - 5 && g > r + 15 && r + g + b < 240;
    return wood || dark || leaf;
}
bool menuFxBuildCutout(const Image *plate, Image *out, Rectangle *plateRect) {
    *out = (Image){ 0 };
    if (plate == NULL || plate->data == NULL || plate->width < 64 || plate->height < 36) return false;
    Rectangle lb = menuFxLakeBounds();
    int x0 = (int)lb.x - 4, y0 = (int)lb.y - 4, x1 = (int)(lb.x + lb.width) + 4, y1 = (int)(lb.y + lb.height) + 4;
    int w = x1 - x0, h = y1 - y0, n = w * h;
    float kx = plate->width / MENUFX_PLATE_W, ky = plate->height / MENUFX_PLATE_H;
    Image src = ImageCopy(*plate);
    if (src.data == NULL) return false;
    ImageFormat(&src, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    if (kx != 1.0f || ky != 1.0f) ImageResize(&src, (int)MENUFX_PLATE_W, (int)MENUFX_PLATE_H);
    unsigned char *water = calloc((size_t)n, 3);
    unsigned char *pix = malloc((size_t)n * 4);
    if (water == NULL || pix == NULL || src.data == NULL || src.width != (int)MENUFX_PLATE_W) {
        free(water);
        free(pix);
        UnloadImage(src);
        return false;
    }
    unsigned char *eroded = water + n, *tmp = water + 2 * n;
    const unsigned char *sp = src.data;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            const unsigned char *px = sp + ((size_t)(y0 + y) * src.width + (x0 + x)) * 4;
            memcpy(pix + (size_t)(y * w + x) * 4, px, 4);
            water[y * w + x] = menuFxInLake((Vector2){ x0 + x + 0.5f, y0 + y + 0.5f }) && !isForeground(px);
        }
    // shrink the water by a pixel (anti-aliased rail edges stay covered),
    // then soften: a 5 x 5 box blur, so the overlays fade in at the edges
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            unsigned char m = water[y * w + x];
            for (int dy = -1; dy <= 1 && m; dy++)
                for (int dx = -1; dx <= 1 && m; dx++) {
                    int xx = x + dx, yy = y + dy;
                    if (xx < 0 || yy < 0 || xx >= w || yy >= h || !water[yy * w + xx]) m = 0;
                }
            eroded[y * w + x] = m;
        }
    for (int y = 0; y < h; y++)   // horizontal pass: sums 0..5
        for (int x = 0; x < w; x++) {
            int s = 0;
            for (int dx = -2; dx <= 2; dx++) {
                int xx = x + dx;
                if (xx >= 0 && xx < w) s += eroded[y * w + xx];
            }
            tmp[y * w + x] = (unsigned char)s;
        }
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            int s = 0;
            for (int dy = -2; dy <= 2; dy++) {
                int yy = y + dy;
                if (yy >= 0 && yy < h) s += tmp[yy * w + x];
            }
            pix[(size_t)(y * w + x) * 4 + 3] = (unsigned char)(255 - s * 255 / 25);
        }
    free(water);
    UnloadImage(src);
    *out = (Image){ pix, w, h, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 };
    *plateRect = (Rectangle){ (float)x0, (float)y0, (float)w, (float)h };
    return true;
}

// ---------------------------------------------------------------- textures
static Texture2D g_dot = { 0 }, g_cloud = { 0 }, g_mist = { 0 }, g_cut = { 0 };
static Rectangle g_cutRect;
static bool g_loaded = false;

// smooth value noise on a grid of `cells` (wrapping horizontally)
static float vnoise(float x, float y, int cells, unsigned seed) {
    int xi = (int)floorf(x), yi = (int)floorf(y);
    float fx = x - xi, fy = y - yi;
    fx = fx * fx * (3 - 2 * fx);
    fy = fy * fy * (3 - 2 * fy);
    unsigned x0 = (unsigned)(((xi % cells) + cells) % cells), x1 = (x0 + 1u) % (unsigned)cells;
    unsigned ya = (unsigned)yi * 7919u, yb = (unsigned)(yi + 1) * 7919u;
    float a = H(mix(x0 + ya, seed)), b = H(mix(x1 + ya, seed)), c = H(mix(x0 + yb, seed)), d = H(mix(x1 + yb, seed));
    return (a + (b - a) * fx) + ((c + (d - c) * fx) - (a + (b - a) * fx)) * fy;
}
static float fbm(float x, float y, int cells, unsigned seed) {
    return 0.55f * vnoise(x, y, cells, seed) + 0.3f * vnoise(x * 2, y * 2, cells * 2, seed + 1u) +
           0.15f * vnoise(x * 4, y * 4, cells * 4, seed + 2u);
}
static Texture2D texFrom(Image img, bool repeat) {
    Texture2D t = LoadTextureFromImage(img);
    UnloadImage(img);
    if (t.id != 0) {
        SetTextureFilter(t, TEXTURE_FILTER_BILINEAR);
        if (repeat) SetTextureWrap(t, TEXTURE_WRAP_REPEAT);
    }
    return t;
}
static Image blankImage(int w, int h) {
    Image img = { calloc((size_t)w * h, 4), w, h, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 };
    return img;
}
Image menuFxMakeImage(int which) {
    if (which == MENUFX_IMAGE_DOT) {
        // the soft dot: white, a gaussian falloff
        Image d = blankImage(64, 64);
        if (d.data) {
            unsigned char *p = d.data;
            for (int y = 0; y < 64; y++)
                for (int x = 0; x < 64; x++) {
                    float dx = (x + 0.5f - 32) / 32, dy = (y + 0.5f - 32) / 32, r2 = dx * dx + dy * dy;
                    float a = r2 >= 1.0f ? 0.0f : (0.7f * expf(-r2 * 18.0f) + 0.3f * expf(-r2 * 4.0f)) * (1.0f - r2);
                    unsigned char *q = p + (y * 64 + x) * 4;
                    q[0] = q[1] = q[2] = 255;
                    q[3] = (unsigned char)(255 * a);
                }
        }
        return d;
    }
    if (which == MENUFX_IMAGE_CLOUDS) {
        // two cloud wisps, 256 x 128 each, stacked, coloured like the painted
        // ones: slate bellies, tops lit by the moon. A density field of lumps
        // along a flat base, roughened by noise; the lit rim is where the density
        // climbs downward (the cloud's upper surface).
        Image c = blankImage(256, 256);
        float *dens = malloc(sizeof(float) * 256 * 128);
        if (c.data && dens) {
            unsigned char *p = c.data;
            Color belly = hex(0x46558A), rim = hex(0xA8B2E0);
            for (int v = 0; v < 2; v++) {
                // round puffs (drawn ~3.6:1, so twice as tall as wide here),
                // biggest in the middle, sitting on a flat base at y 96
                float px[12], py[12], prx[12], pry[12];
                for (int b = 0; b < 12; b++) {
                    unsigned s = mix((unsigned)(v * 32 + b), 91u);
                    float u = (b + 0.2f + 0.6f * H(s)) / 12.0f;
                    float hump = sinf(PI * u);
                    float r = (8.0f + 12.0f * hump) * (0.75f + 0.5f * H(s + 1u));
                    px[b] = 56.0f + 144.0f * u;
                    prx[b] = r * 1.15f;
                    pry[b] = r * 2.0f;
                    py[b] = 96.0f - pry[b] * (0.35f + 0.4f * H(s + 2u));
                }
                for (int y = 0; y < 128; y++)
                    for (int x = 0; x < 256; x++) {
                        float d = 0.0f;
                        for (int b = 0; b < 12; b++) {
                            float ex = (x - px[b]) / prx[b], ey = (y - py[b]) / pry[b];
                            d += expf(-(ex * ex + ey * ey) * 1.6f);
                        }
                        if (y > 96) d *= expf(-(y - 96) * (y - 96) / 90.0f);   // the flat belly
                        for (int k = 0; k < 4; k++) {   // wispy tails trailing off both ends
                            unsigned s = mix((unsigned)(v * 8 + k), 57u);
                            float cx = 40.0f + 176.0f * (k + H(s)) / 4.0f, cy = 90.0f - 10.0f * H(s + 1u);
                            float ex = (x - cx) / (34.0f + 26.0f * H(s + 2u)), ey = (y - cy) / (5.0f + 4.0f * H(s + 3u));
                            d += 0.7f * expf(-(ex * ex + ey * ey));
                        }
                        d *= 0.65f + 0.6f * fbm(x / 32.0f, y / 10.0f + v * 9.0f, 8, 300u + v);
                        dens[y * 256 + x] = d;
                    }
            for (int y = 0; y < 128; y++)
                    for (int x = 0; x < 256; x++) {
                        float d = dens[y * 256 + x];
                        float below = smooth(0.25f, 0.9f, dens[(y + 4 < 128 ? y + 4 : 127) * 256 + x]);
                        float above = smooth(0.25f, 0.9f, dens[(y >= 4 ? y - 4 : 0) * 256 + x]);
                        float lit = clamp01((below - above) * 1.2f);   // only the upper edges
                        float a = smooth(0.25f, 0.9f, d) * smooth(0.0f, 0.06f, y / 128.0f) * smooth(1.0f, 0.94f, y / 128.0f) *
                                  smooth(0.0f, 0.06f, x / 256.0f) * smooth(1.0f, 0.94f, x / 256.0f);
                        Color col = ColorLerp(belly, rim, clamp01(lit * 0.9f));
                        col = ColorLerp(col, hex(0x2C3666), 0.35f * fbm(x / 20.0f, y / 12.0f, 13, 700u + v));
                        unsigned char *q = p + ((v * 128 + y) * 256 + x) * 4;
                        q[0] = col.r;
                        q[1] = col.g;
                        q[2] = col.b;
                        q[3] = (unsigned char)(255 * clamp01(a));
                    }
            }
            free(dens);
            return c;
        }
        free(dens);
        if (c.data) UnloadImage(c);
        return (Image){ 0 };
    }
    if (which == MENUFX_IMAGE_MIST) {
        // mist: 512 x 64, seamless left to right, soft top and bottom
        Image m = blankImage(512, 64);
        if (m.data) {
            unsigned char *p = m.data;
            for (int y = 0; y < 64; y++)
                for (int x = 0; x < 512; x++) {
                    float w = (y + 0.5f - 32) / 22.0f;
                    float n = fbm(x / 64.0f, y / 24.0f, 8, 900u);
                    float a = expf(-w * w * 1.6f) * smooth(0.25f, 0.85f, n);
                    unsigned char *q = p + (y * 512 + x) * 4;
                    q[0] = q[1] = q[2] = 255;
                    q[3] = (unsigned char)(255 * clamp01(a));
                }
        }
        return m;
    }
    return (Image){ 0 };
}
void menuFxLoad(const Image *plate) {
    if (g_loaded || !IsWindowReady()) return;
    g_loaded = true;
    Image d = menuFxMakeImage(MENUFX_IMAGE_DOT), c = menuFxMakeImage(MENUFX_IMAGE_CLOUDS), m = menuFxMakeImage(MENUFX_IMAGE_MIST);
    if (d.data) g_dot = texFrom(d, false);
    if (c.data) g_cloud = texFrom(c, false);
    if (m.data) g_mist = texFrom(m, true);
    Image cut;
    if (plate != NULL && menuFxBuildCutout(plate, &cut, &g_cutRect)) g_cut = texFrom(cut, false);
}
void menuFxFree(void) {
    Texture2D *all[4] = { &g_dot, &g_cloud, &g_mist, &g_cut };
    for (int i = 0; i < 4; i++) {
        if (all[i]->id != 0) UnloadTexture(*all[i]);
        *all[i] = (Texture2D){ 0 };
    }
    g_loaded = false;
}

// ---------------------------------------------------------------- drawing
typedef struct DrawVisitor { Visitor base; const MenuFxView *v; int blend; } DrawVisitor;
static void setBlend(DrawVisitor *dv, int mode) {
    if (dv->blend == mode) return;
    if (dv->blend >= 0) EndBlendMode();
    dv->blend = mode;
    if (mode >= 0) BeginBlendMode(mode);
}
// a textured quad whose alpha ramps in over fadeL and out over fadeR
static void mistQuad(Texture2D t, const Prim *p) {
    float x[4] = { p->dest.x, p->dest.x + p->fadeL, p->dest.x + p->dest.width - p->fadeR, p->dest.x + p->dest.width };
    float k[4] = { 0, 1, 1, 0 };
    float texPerPx = t.width / (2.5f * p->dest.height * (float)t.width / t.height);   // keep the texture's aspect, stretched 2.5x wide
    float y0 = p->dest.y, y1 = p->dest.y + p->dest.height;
    rlSetTexture(t.id);
    rlBegin(RL_QUADS);
    for (int s = 0; s < 3; s++) {
        float u0 = (p->u0 + (x[s] - p->dest.x) * texPerPx) / t.width, u1 = (p->u0 + (x[s + 1] - p->dest.x) * texPerPx) / t.width;
        unsigned char a0 = (unsigned char)(255 * p->alpha * k[s]), a1 = (unsigned char)(255 * p->alpha * k[s + 1]);
        rlColor4ub(p->color.r, p->color.g, p->color.b, a0);
        rlTexCoord2f(u0, 0);
        rlVertex2f(x[s], y0);
        rlTexCoord2f(u0, 1);
        rlVertex2f(x[s], y1);
        rlColor4ub(p->color.r, p->color.g, p->color.b, a1);
        rlTexCoord2f(u1, 1);
        rlVertex2f(x[s + 1], y1);
        rlTexCoord2f(u1, 0);
        rlVertex2f(x[s + 1], y0);
    }
    rlEnd();
    rlSetTexture(0);
}
static void drawPrim(Visitor *self, const Prim *p) {
    DrawVisitor *dv = (DrawVisitor *)self;
    const MenuFxView *v = dv->v;
    switch (p->kind) {
        case PRIM_MOON: {
            setBlend(dv, -1);
            Vector2 c = { p->dest.x + p->dest.width / 2, p->dest.y + p->dest.height / 2 };
            DrawCircleGradient(c, p->dest.width / 2, ColorAlpha(p->color, p->alpha), ColorAlpha(p->color, 0.0f));
        } break;
        case PRIM_LAKE_BEGIN: {
            setBlend(dv, -1);
            float x0 = fmaxf(p->dest.x, v->calmX);
            if (x0 < p->dest.x + p->dest.width)
                BeginScissorMode((int)x0, (int)p->dest.y, (int)ceilf(p->dest.x + p->dest.width - x0), (int)ceilf(p->dest.height));
        } break;
        case PRIM_LAKE_END:
            setBlend(dv, -1);
            EndScissorMode();
            if (g_cut.id != 0)
                DrawTexturePro(g_cut, (Rectangle){ 0, 0, (float)g_cut.width, (float)g_cut.height }, menuFxScreenRect(v, g_cutRect),
                               (Vector2){ 0, 0 }, 0.0f, WHITE);
            break;
        case PRIM_DOT:
            if (g_dot.id == 0) break;
            setBlend(dv, BLEND_ADDITIVE);
            DrawTexturePro(g_dot, (Rectangle){ 0, 0, 64, 64 }, p->dest, (Vector2){ 0, 0 }, 0.0f, ColorAlpha(p->color, p->alpha));
            break;
        case PRIM_STREAK: {
            if (g_dot.id == 0) break;
            // the dot's middle column across, faint at the tail to full at the head
            setBlend(dv, BLEND_ADDITIVE);
            float ca = cosf(p->rot * DEG2RAD), sa = sinf(p->rot * DEG2RAD), hw = p->wid / 2;
            Vector2 t = { p->c.x - ca * p->len / 2, p->c.y - sa * p->len / 2 }, h = { p->c.x + ca * p->len / 2, p->c.y + sa * p->len / 2 };
            unsigned char a0 = (unsigned char)(255 * p->alpha * 0.08f), a1 = (unsigned char)(255 * p->alpha);
            rlSetTexture(g_dot.id);
            rlBegin(RL_QUADS);
            rlColor4ub(p->color.r, p->color.g, p->color.b, a0);
            rlTexCoord2f(0.5f, 0.0f);
            rlVertex2f(t.x + sa * hw, t.y - ca * hw);
            rlTexCoord2f(0.5f, 1.0f);
            rlVertex2f(t.x - sa * hw, t.y + ca * hw);
            rlColor4ub(p->color.r, p->color.g, p->color.b, a1);
            rlTexCoord2f(0.5f, 1.0f);
            rlVertex2f(h.x - sa * hw, h.y + ca * hw);
            rlTexCoord2f(0.5f, 0.0f);
            rlVertex2f(h.x + sa * hw, h.y - ca * hw);
            rlEnd();
            rlSetTexture(0);
        } break;
        case PRIM_CELL: {
            setBlend(dv, BLEND_ADDITIVE);
            DrawRectangleRec(p->dest, ColorAlpha(p->color, 0.14f * p->alpha));
            float th = fmaxf(1.5f, p->dest.width * 0.16f);
            DrawRectangleLinesEx(p->dest, th, ColorAlpha(p->color, 0.85f * p->alpha));
        } break;
        case PRIM_CLOUD:
            if (g_cloud.id == 0) break;
            setBlend(dv, -1);
            DrawTexturePro(g_cloud, (Rectangle){ 0, p->variant * 128.0f, 256, 128 }, p->dest, (Vector2){ 0, 0 }, 0.0f,
                           ColorAlpha(p->color, p->alpha));
            break;
        case PRIM_MIST:
            if (g_mist.id == 0) break;
            setBlend(dv, -1);
            mistQuad(g_mist, p);
            break;
        default: break;
    }
}
void menuFxDraw(int detail, const MenuFxView *v) {
    float t, sceneT;
    unsigned loop;
    menuSceneTimes(&t, &sceneT, &loop);
    DrawVisitor dv = { { drawPrim }, v, -1 };
    visitFrame(&dv.base, v, menuFxFeatures(detail), t, sceneT, loop);
    setBlend(&dv, -1);
    // keep the button column readable over everything (W-450)
    int colW = (int)(SHADE_W * fmaxf(1.0f, fminf(v->h / 900.0f, v->w / 1600.0f)));
    DrawRectangleGradientH(0, 0, colW, v->h, ColorAlpha(BLACK, SHADE_ALPHA), ColorAlpha(BLACK, 0.0f));
}
