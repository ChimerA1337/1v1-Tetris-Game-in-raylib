// W-332: the B2B lantern and the surge release (design-refs/SURGE_HUD.md).
#include "view/surgeFx.h"
#include "model/gameState.h"
#include "model/surge.h"
#include "view/duelFx.h"
#include "view/meters.h"
#include "view/preview.h"
#include "view/stats.h"
#include "view/menu.h"
#include "view/theme.h"
#include "view/ui.h"
#include "view/fonts.h"
#include "view/particles.h"
#include "view/zenFx.h"
#include "shared/settings.h"
#include "shared/characters.h"
#include "shared/audio.h"
#include "net/network.h"
#include "net/series.h"
#include "rlgl.h"
#include "raymath.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// ---- look (SURGE_HUD.md section 3), sizes at BlockSize 30 -------------------------
static const float BODY_W[5] = { 48, 56, 62, 70, 78 };
static const float BODY_H[5] = { 58, 68, 78, 88, 100 };
static const float NUM_PX[5] = { 20, 24, 28, 32, 36 };
static const float HALO_PX[5] = { 0, 4, 4, 5, 5 };
#define CAP_H 10.0f
#define TASSEL_H 22.0f
#define TIP_GAP 4.0f
#define SLOT_TOP_GAP 6.0f
#define FIT_MIN 0.6f
#define CORD_MIN 8.0f
static const Color PAPER[4] = {
    { 0xD9, 0xCF, 0xBF, 0xFF }, { 0xFB, 0xD9, 0x8A, 0xFF }, { 0xFA, 0xB0, 0x62, 0xFF }, { 0xF5, 0x7A, 0x5C, 0xFF } };
static const Color HALO[4] = {
    { 0, 0, 0, 0 }, { 0xF4, 0xB9, 0x42, 0xFF }, { 0xF2, 0x8A, 0x3A, 0xFF }, { 0xE8, 0x50, 0x3A, 0xFF } };
#define LIGHT_WARM (Color){ 0xFF, 0xFA, 0xEB, 0xFF }
#define SEAL_RED (Color){ 0xC8, 0x38, 0x2E, 0xFF }

static float clamp01(float x) { return x < 0 ? 0 : (x > 1 ? 1 : x); }
static Color mixc(Color a, Color b, float t) {
    t = clamp01(t);
    return (Color){ (unsigned char)(a.r + (b.r - a.r) * t), (unsigned char)(a.g + (b.g - a.g) * t),
                    (unsigned char)(a.b + (b.b - a.b) * t), (unsigned char)(a.a + (b.a - a.a) * t) };
}
static float easeOutCubic(float x) { x = clamp01(x); return 1 - powf(1 - x, 3); }
static float easeOutBack(float x, float over) {
    x = clamp01(x);
    float c1 = over * 10.0f, c3 = c1 + 1;
    return 1 + c3 * powf(x - 1, 3) + c1 * powf(x - 1, 2);
}
static float easeInOut(float x) { x = clamp01(x); return x < 0.5f ? 2 * x * x : 1 - powf(-2 * x + 2, 2) / 2; }
static float frand(float lo, float hi) { return lo + (hi - lo) * (float)rand() / (float)RAND_MAX; }

static Color tierPaper(int tier, int character) {
    if (tier < 4) return PAPER[tier < 0 ? 0 : tier];
    if (character == CHARACTER_LISA) return (Color){ 0xD6, 0xA6, 0xF2, 0xFF };
    if (character == CHARACTER_JIAWEI) return (Color){ 0x92, 0xE3, 0xD6, 0xFF };
    return (Color){ 0xFF, 0xF4, 0xD6, 0xFF };
}
static Color tierHalo(int tier, int character) {
    if (tier < 4) return HALO[tier < 0 ? 0 : tier];
    if (character == CHARACTER_LISA) return THEME_LISA;
    if (character == CHARACTER_JIAWEI) return THEME_JADE;
    return THEME_GOLD;
}

// ---- state --------------------------------------------------------------------------
#define MAX_SPARKS 160
enum { SPARK_STREAK, SPARK_EMBER, SPARK_SHARD, SPARK_DOT };
typedef struct Spark {
    bool on;
    int side;          // clipped to this side's slot (-1: free, the arrival rings)
    int kind;
    Vector2 p, v;
    float t, life, size, rot, spin, gravity;
    Color c;
} Spark;
#define MAX_COMETS 12
#define COMET_PATH_MAX 64
#define COMET_FLIGHT 0.56f
typedef struct Comet {
    bool on, launched;
    int from, to, lines, index;
    float delay, t;
    Color halo;
    float cruise;
    int n;
    Vector2 pts[COMET_PATH_MAX];
    float cum[COMET_PATH_MAX];
} Comet;
typedef struct Lantern {
    int shown;          // the count drawn (-1 hidden)
    int rollFrom;       // the count rolling out
    int tier, fromTier; // current tier, and the one it grows from
    int character;
    bool visible;
    float alpha;
    float tAppear, tTick, tTier, tRelease, tFizzle, tFade;
    bool releasing, fizzling, fading;
    float swingA, swingT;   // the last swing impulse (degrees) and its age
    float idle;
    float emberAcc, crackleT, shakeT, stampT;
    int lastSerial;
    int lastB2b;
    int lastPieces;
    // geometry, per frame
    bool slotValid, fits;
    Rectangle slot, chip;
    float scale, k;
    Vector2 pivot;       // the cord's top (the next panel's bottom centre)
} Lantern;
static Lantern g_lan[SURGEFX_SIDES];
static Spark g_spark[MAX_SPARKS];
static Comet g_comet[MAX_COMETS];
static bool g_synced;
static bool g_particles = true, g_shake = true, g_glow = true;
static float g_particleScale = 1.0f;
static float g_prevCountdown, g_prevElapsed;
static int g_prevMenu = -1;
static bool g_prevDead;

static int particleCount(int n) {
    if (!g_particles) return 0;
    int c = (int)lroundf(n * g_particleScale);
    return c < 1 ? 1 : c;
}
static Spark *newSpark(void) {
    for (int i = 0; i < MAX_SPARKS; i++)
        if (!g_spark[i].on) { memset(&g_spark[i], 0, sizeof(Spark)); g_spark[i].on = true; return &g_spark[i]; }
    return NULL;
}
void surgeFxReset(void) {
    for (int i = 0; i < SURGEFX_SIDES; i++) {
        Lantern *l = &g_lan[i];
        int serial = l->lastSerial;
        memset(l, 0, sizeof(*l));
        l->shown = l->rollFrom = -1;
        l->lastB2b = B2B_NONE;
        l->lastSerial = serial;
        l->tAppear = l->tTick = l->tTier = l->tRelease = l->tFizzle = l->tFade = 99.0f;
        l->swingT = 99.0f;
        l->stampT = 99.0f;
    }
    memset(g_spark, 0, sizeof(g_spark));
    memset(g_comet, 0, sizeof(g_comet));
    g_synced = false;
}

// ---- geometry -------------------------------------------------------------------------
static const GameState *sideState(const GameState *gs, int side) {
    if (side == 0) return gs;
    if (gs->menuState->whichMenu == gamingMenu) return gs->botState;
    return NULL;   // online: the opponent lives in gs->remote*
}
static const PreviewCol *sidePreview(const GameState *gs, int side) {
    if (side == 0) return gs->previewCol;
    if (gs->menuState->whichMenu == gamingMenu) return gs->botState != NULL ? gs->botState->previewCol : NULL;
    if (gs->menuState->whichMenu == multiplayerMenu) return gs->rightPreviewCol;
    return NULL;
}
bool surgeSlotRect(const GameState *gs, int side, Rectangle *out) {
    *out = (Rectangle){ 0 };
    if (gs == NULL || gs->menuState == NULL || side < 0 || side >= SURGEFX_SIDES) return false;
    DuelGeom g;
    if (!duelGeom(gs, side, &g)) return false;
    const PreviewCol *pc = sidePreview(gs, side);
    float bottom = g.well.y + g.well.height;
    Rectangle panel;
    if (pc != NULL && pc->size > 0) {
        panel = previewPanelRect((PreviewCol *)pc);
    } else {
        // no next queue: the column it would have, from the top of the well
        float bs = (float)gs->settings->BlockSize;
        panel = (Rectangle){ g.board.x + g.board.width + OUTLINE_THICKNESS + PANEL_GAP, g.well.y - SLOT_TOP_GAP,
                             3 * bs - PANEL_GAP, 0 };
    }
    Rectangle r = { panel.x, panel.y + panel.height + SLOT_TOP_GAP, panel.width + 8.0f, 0 };
    r.height = bottom - r.y;
    if (r.height <= 0 || r.width <= 0) return false;
    if (r.x + r.width > gs->settings->ScreenWidth || bottom > gs->settings->ScreenHeight) return false;
    *out = r;
    return true;
}
static float lanternHeight(int tier, float k) {
    return (CAP_H + BODY_H[tier] + CAP_H + TASSEL_H + TIP_GAP + CORD_MIN) * k;
}
bool surgeLanternFits(const GameState *gs, int side, float *scaleOut, Rectangle *chipOut) {
    float k = gs->settings->BlockSize / 30.0f;
    Rectangle slot;
    bool have = surgeSlotRect(gs, side, &slot);
    float scale = 0.0f;
    if (have) {
        float sh = slot.height / lanternHeight(4, k);
        float sw = slot.width / ((BODY_W[4] + 2 * HALO_PX[4]) * k);
        scale = fminf(1.0f, fminf(sh, sw));
    }
    if (scaleOut) *scaleOut = scale;
    if (chipOut) {
        // the compact chip: right-aligned on the stats panel's header row
        float bx;
        if (side == 0) bx = (float)gs->settings->StartX;
        else if (gs->menuState->whichMenu == gamingMenu && gs->botState != NULL) bx = (float)gs->botState->settings->StartX;
        else bx = (float)gs->boards->rightBoard->startX;
        Rectangle st = statsPanelRect(bx, gs->settings);
        float w = 64.0f, h = 18.0f;
        *chipOut = (Rectangle){ st.x + st.width - w, st.y - 2.0f - h, w, h };
    }
    return have && scale >= FIT_MIN;
}

// ---- the comet route ---------------------------------------------------------------------
int surgeCometPath(const GameState *gs, int from, int to, Vector2 start, Vector2 land, Vector2 *out, int maxOut) {
    DuelGeom gf, gt, g0, g1;
    if (!duelGeom(gs, from, &gf) || !duelGeom(gs, to, &gt)) return 0;
    duelGeom(gs, 0, &g0);
    duelGeom(gs, 1, &g1);
    Rectangle slot;
    if (!surgeSlotRect(gs, from, &slot)) return 0;
    float cruise = volleyCruiseY(&g0, g1.valid ? &g1 : &g0);
    // rise up the slot's outer edge (right of the next panel), then the
    // volley's own route from the lane down: the sender's "gutter" is that edge
    DuelGeom rise = gf;
    rise.gutterX = slot.x + slot.width - 3.0f;
    DuelGeom target = gt;   // a copy: blocked still takes the long way round, never over the well
    return volleyPath(&rise, &target, start, land, cruise, out, maxOut);
}

// ---- events ----------------------------------------------------------------------------
static void ringOfSparks(int side, Vector2 c, int n, float radius, float life, Color head, Color tail) {
    for (int i = 0; i < n; i++) {
        Spark *s = newSpark();
        if (s == NULL) return;
        float a = (float)i / n * 2 * PI + frand(-0.15f, 0.15f);
        s->side = side;
        s->kind = SPARK_STREAK;
        s->p = c;
        s->v = (Vector2){ cosf(a) * radius / life * 1.6f, sinf(a) * radius / life * 1.6f };
        s->life = life;
        s->size = 2.0f;
        s->c = mixc(tail, head, 0.4f);
        s->spin = 0;
        (void)head;
    }
}
static void burstShards(int side, Vector2 c, float w, float h, Color paper, Color tierCol) {
    Color cols[10] = { paper, paper, paper, paper, THEME_CREAM, THEME_CREAM, THEME_CREAM, THEME_SUMI, THEME_SUMI, tierCol };
    int n = particleCount(10);
    for (int i = 0; i < n; i++) {
        Spark *s = newSpark();
        if (s == NULL) return;
        float a = frand(0, 2 * PI), sp = frand(60, 140);
        s->side = side;
        s->kind = SPARK_SHARD;
        s->p = (Vector2){ c.x + frand(-w / 3, w / 3), c.y + frand(-h / 3, h / 3) };
        s->v = (Vector2){ cosf(a) * sp, sinf(a) * sp - 40.0f };
        s->gravity = 900.0f;
        s->life = 0.6f;
        s->size = frand(6, 11);
        s->rot = frand(0, 360);
        s->spin = frand(-540, 540);
        s->c = cols[i % 10];
    }
}
static void launchComets(GameState *gs, int side, const int seg[SURGE_SEGMENTS], int clearLeft) {
    Lantern *l = &g_lan[side];
    DuelGeom gf, gt;
    if (!duelGeom(gs, side, &gf) || !duelGeom(gs, 1 - side, &gt)) return;   // solo: nowhere to fly
    Color halo = tierHalo(l->tier, l->character);
    int incoming[2] = { gs->linesToRecieve, 0 };
    const GameState *bot = sideState(gs, 1);
    if (bot != NULL) incoming[1] = bot->linesToRecieve;
    else if (gs->remoteMeterKnown) incoming[1] = gs->remoteIncoming;
    float bs = (float)gs->settings->BlockSize;
    for (int i = 0; i < SURGE_SEGMENTS; i++) {
        Comet *c = NULL;
        for (int j = 0; j < MAX_COMETS; j++) if (!g_comet[j].on) { c = &g_comet[j]; break; }
        if (c == NULL) return;
        memset(c, 0, sizeof(*c));
        int lines = seg[i] + (i == 0 ? clearLeft : 0);
        c->on = true;
        c->from = side;
        c->to = seg[i] > 0 ? 1 - side : side;     // a cancelled segment hops home
        c->lines = lines;
        c->index = i;
        c->delay = 0.10f * (i + 1);
        c->halo = halo;
        c->t = 0;
        Vector2 start = { l->pivot.x, l->slot.y + l->slot.height * 0.5f };
        {
            // the body's centre at rest
            float s = l->scale;
            float bodyTop = l->slot.y + l->slot.height - (TIP_GAP + TASSEL_H + CAP_H + BODY_H[l->tier]) * l->k * s;
            start.y = bodyTop + BODY_H[l->tier] * l->k * s * 0.5f;
        }
        const DuelGeom *tg = c->to == side ? &gf : &gt;
        Vector2 land = garbageMeterImpact(tg->meter, incoming[c->to], bs);
        DuelGeom g0, g1;
        duelGeom(gs, 0, &g0);
        duelGeom(gs, 1, &g1);
        c->cruise = volleyCruiseY(&g0, &g1);
        c->n = surgeCometPath(gs, side, c->to, start, land, c->pts, COMET_PATH_MAX);
        if (c->n < 2) { c->on = false; continue; }
        c->cum[0] = 0;
        for (int p = 1; p < c->n; p++)
            c->cum[p] = c->cum[p - 1] + Vector2Distance(c->pts[p - 1], c->pts[p]);
    }
}
static int sideB2b(const GameState *gs, int side) {
    const GameState *s = sideState(gs, side);
    if (s != NULL) return s->b2b;
    if (side == 1 && gs->menuState->whichMenu == multiplayerMenu && gs->remoteB2bKnown) return gs->remoteB2b;
    return B2B_NONE;
}
static int sideSerial(const GameState *gs, int side) {
    const GameState *s = sideState(gs, side);
    if (s != NULL) return s->surgeSerial;
    if (side == 1 && gs->menuState->whichMenu == multiplayerMenu) return gs->remoteSurgeSerial;
    return 0;
}
static int sideCharacter(const GameState *gs, int side) {
    if (side == 0) return gs->characterId;
    if (gs->menuState->whichMenu == gamingMenu && gs->botState != NULL) return gs->botState->characterId;
    if (gs->menuState->mpCharMenu != NULL) return gs->menuState->mpCharMenu->peerChar;
    return 0;
}
static void updateGeometry(const GameState *gs, int side) {
    Lantern *l = &g_lan[side];
    l->k = gs->settings->BlockSize / 30.0f;
    l->slotValid = surgeSlotRect(gs, side, &l->slot);
    l->fits = surgeLanternFits(gs, side, &l->scale, &l->chip);
    if (l->scale > 1.0f) l->scale = 1.0f;
    l->pivot = (Vector2){ l->slot.x + (l->slot.width - 8.0f) / 2.0f, l->slot.y - SLOT_TOP_GAP };
}
int surgeFxPoll(GameState *gs) {
    if (gs == NULL || gs->menuState == NULL) return 0;
    WhichMenu m = gs->menuState->whichMenu;
    if (m != gamingMenu && m != multiplayerMenu) return 0;
    int released = 0;
    for (int side = 0; side < SURGEFX_SIDES; side++) {
        Lantern *l = &g_lan[side];
        updateGeometry(gs, side);
        l->character = sideCharacter(gs, side);
        int b2b = sideB2b(gs, side), serial = sideSerial(gs, side);
        const GameState *st = sideState(gs, side);
        if (!g_synced) {
            l->lastSerial = serial;
            l->lastB2b = b2b;
            l->shown = b2b >= 1 ? b2b : -1;
            l->tier = l->fromTier = surgeTier(b2b);
            l->visible = l->shown >= 1;
            l->alpha = l->visible ? 1.0f : 0.0f;
            if (st != NULL) l->lastPieces = st->piecesPlaced;
            continue;
        }
        bool release = serial != l->lastSerial;
        if (release) {
            l->lastSerial = serial;
            released |= 1 << side;
            duelFxSurgeRelease(side);
            int seg[SURGE_SEGMENTS], clearLeft = 0;
            for (int i = 0; i < SURGE_SEGMENTS; i++)
                seg[i] = st != NULL ? st->surgeSentSeg[i] : gs->remoteSurgeSeg[i];
            if (st != NULL) clearLeft = st->surgeClearSent;
            // pop, then the comets
            l->releasing = true;
            l->tRelease = 0;
            l->fizzling = false;
            launchComets(gs, side, seg, clearLeft);
        }
        bool reset = st != NULL && st->piecesPlaced < l->lastPieces;
        if (st != NULL) l->lastPieces = st->piecesPlaced;
        if (b2b != l->lastB2b) {
            int before = l->lastB2b;
            l->lastB2b = b2b;
            if (reset) {
                l->shown = -1; l->visible = false; l->alpha = 0; l->releasing = l->fizzling = l->fading = false;
            } else if (b2b >= 1 && b2b > before) {
                int tier = surgeTier(b2b);
                if (!l->visible || l->shown < 1 || l->releasing || l->fizzling || l->fading) {
                    l->tAppear = 0;
                    l->visible = true;
                    l->releasing = l->fizzling = l->fading = false;
                    l->alpha = 0;
                    l->rollFrom = -1;
                    l->fromTier = l->tier = tier;
                    l->swingA = 8.0f; l->swingT = 0;
                } else if (tier > l->tier) {
                    l->fromTier = l->tier;
                    l->tier = tier;
                    l->tTier = 0;
                    l->rollFrom = l->shown;
                    l->tTick = 0;
                    if (tier >= 3) l->shakeT = 0.12f;
                    if (tier == 4) l->stampT = 0;
                    Vector2 c = { l->pivot.x, l->slot.y + l->slot.height * 0.6f };
                    static const int RING[5] = { 0, 8, 10, 12, 16 };
                    ringOfSparks(side, c, particleCount(RING[tier]), 0.7f * BODY_W[tier] * l->k, 0.35f,
                                 THEME_CREAM, THEME_GOLD);
                } else {
                    l->rollFrom = l->shown;
                    l->tTick = 0;
                    l->swingA = 5.0f; l->swingT = 0;
                }
                l->shown = b2b;
            } else if (b2b < before && l->visible && !l->releasing) {
                if (!release) {
                    l->fizzling = true;
                    l->tFizzle = 0;
                }
            } else if (b2b < 1 && !l->releasing && !l->fizzling) {
                l->shown = -1;
                l->visible = false;
            }
        }
    }
    g_synced = true;
    return released;
}

// ---- animation -----------------------------------------------------------------------------
static float lanternCenterY(const Lantern *l, int tier, float s) {
    float bottom = l->slot.y + l->slot.height;
    return bottom - (TIP_GAP + TASSEL_H + CAP_H + BODY_H[tier] * 0.5f) * l->k * s;
}
void surgeFxAdvance(float dt) {
    for (int side = 0; side < SURGEFX_SIDES; side++) {
        Lantern *l = &g_lan[side];
        l->tAppear += dt; l->tTick += dt; l->tTier += dt; l->tRelease += dt; l->tFizzle += dt; l->tFade += dt;
        l->swingT += dt;
        l->idle += dt;
        l->stampT += dt;
        if (l->shakeT > 0) l->shakeT -= dt;
        if (l->visible && !l->releasing && !l->fizzling) l->alpha = fminf(1.0f, l->alpha + dt / 0.22f);
        if (l->releasing && l->tRelease >= 0.09f && l->visible) {
            // the pop
            Color paper = tierPaper(l->tier, l->character);
            float w = BODY_W[l->tier] * l->k * l->scale, h = BODY_H[l->tier] * l->k * l->scale;
            Vector2 c = { l->pivot.x, lanternCenterY(l, l->tier, l->scale) };
            burstShards(side, c, w, h, paper, tierHalo(l->tier, l->character));
            l->visible = false;
            l->shown = -1;
        }
        if (l->releasing && l->tRelease > 0.3f) l->releasing = false;
        if (l->fizzling && l->tFizzle > 0.45f) { l->fizzling = false; l->visible = false; l->shown = -1; }
        if (l->fading) {
            l->alpha = fmaxf(0.0f, 1.0f - l->tFade / 0.3f);
            if (l->alpha <= 0) { l->fading = false; l->visible = false; l->shown = -1; }
        }
        // idle embers and the T4 crackle (Particles)
        if (l->visible && !l->releasing && !l->fizzling && l->fits && g_particles) {
            static const float EMBERS[5] = { 0, 0, 1, 3, 4 };
            l->emberAcc += dt * EMBERS[l->tier] * g_particleScale;
            float s = l->scale;
            float w = BODY_W[l->tier] * l->k * s, h = BODY_H[l->tier] * l->k * s;
            Vector2 c = { l->pivot.x, lanternCenterY(l, l->tier, s) };
            while (l->emberAcc >= 1.0f) {
                l->emberAcc -= 1.0f;
                Spark *e = newSpark();
                if (e == NULL) break;
                e->side = side;
                e->kind = SPARK_EMBER;
                e->p = (Vector2){ c.x + frand(-w / 3, w / 3), c.y + frand(-h / 4, h / 4) };
                e->v = (Vector2){ frand(-4, 4), -frand(20, 35) };
                e->life = 0.8f;
                e->size = frand(1, 2);
                e->c = mixc(tierHalo(l->tier, l->character), THEME_CREAM, 0.4f);
            }
            if (l->tier == 4) {
                l->crackleT += dt;
                if (l->crackleT >= 2.5f) {
                    l->crackleT = 0;
                    Vector2 p = { c.x + (rand() % 2 ? 1 : -1) * w * 0.45f, c.y + frand(-h / 3, h / 3) };
                    ringOfSparks(side, p, particleCount(6), 14.0f * l->k, 0.3f, THEME_CREAM, tierHalo(4, l->character));
                }
            }
        }
    }
    for (int i = 0; i < MAX_SPARKS; i++) {
        Spark *s = &g_spark[i];
        if (!s->on) continue;
        s->t += dt;
        if (s->t >= s->life) { s->on = false; continue; }
        s->v.y += s->gravity * dt;
        if (s->kind == SPARK_STREAK) { s->v.x *= 1 - 3.0f * dt; s->v.y *= 1 - 3.0f * dt; }
        s->p.x += s->v.x * dt;
        s->p.y += s->v.y * dt;
        s->rot += s->spin * dt;
    }
    for (int i = 0; i < MAX_COMETS; i++) {
        Comet *c = &g_comet[i];
        if (!c->on) continue;
        if (!c->launched) {
            c->delay -= dt;
            if (c->delay > 0) continue;
            c->launched = true;
            c->t = -c->delay;
            static const float PITCH[3] = { 1.0f, 1.12246f, 1.25992f };   // +2, +4 semitones
            playSurgeVoice(SFX_SURGE_LAUNCH, c->index, PITCH[c->index % 3]);
            continue;
        }
        c->t += dt;
        if (c->t >= COMET_FLIGHT) {
            c->on = false;
            Vector2 at = c->pts[c->n - 1];
            if (c->to != c->from) {
                playSurgeVoice(SFX_SURGE_BURST, c->index, 1.0f);
                ringOfSparks(-1, at, particleCount(12), 22.0f, 0.3f, THEME_CREAM, c->halo);
                duelFxSurgeLanded(c->to);
            } else {
                playSfx(SFX_CANCEL);
                ringOfSparks(-1, at, particleCount(5), 10.0f, 0.25f, THEME_CREAM, c->halo);
            }
        }
    }
}
void surgeFxFrame(GameState *gs, float dt) {
    if (gs == NULL || gs->menuState == NULL) return;
    WhichMenu m = gs->menuState->whichMenu;
    if ((int)m != g_prevMenu || gs->countdown > g_prevCountdown + 0.25f || (g_prevDead && !gs->dead) ||
        gs->elapsedTime < g_prevElapsed - 0.5f)
        surgeFxReset();
    g_prevMenu = (int)m;
    g_prevCountdown = gs->countdown;
    g_prevDead = gs->dead;
    g_prevElapsed = gs->elapsedTime;
    if (m != gamingMenu && m != multiplayerMenu) return;
    const Settings *st = gs->settings;
    g_particles = st->ParticlesEnabled != 0 && st->ParticleScale > 0.0f;
    g_particleScale = st->ParticleScale > 0 ? st->ParticleScale : 0.0f;
    g_shake = st->ShakeEnabled != 0 && st->ShakeScale > 0.0f;
    g_glow = st->GlowEnabled != 0 && st->BloomScale > 0.0f;
    // KO or the round decided: the lanterns fade
    bool over = gs->dead;
    if (m == gamingMenu && gs->botState != NULL && gs->botState->dead) over = true;
    if (m == multiplayerMenu && gs->networkState != NULL) {
        int ph = gs->networkState->series.phase;
        if (ph == MATCH_ROUND_OVER || ph == MATCH_SERIES_OVER) over = true;
    }
    for (int i = 0; i < SURGEFX_SIDES; i++) {
        Lantern *l = &g_lan[i];
        if (over && l->visible && !l->fading) { l->fading = true; l->tFade = 0; }
    }
    if (!particlesFrozen()) surgeFxAdvance(dt);
}

// ---- drawing ---------------------------------------------------------------------------------
static void drawTassel(Vector2 top, float k, int character, float alpha) {
    if (character == CHARACTER_LISA) {
        DrawLineEx(top, (Vector2){ top.x, top.y + 8 * k }, 2 * k, ColorAlpha(THEME_GOLD, alpha));
        float c = 4 * k, y = top.y + 8 * k;
        Color t = ColorAlpha(THEME_LISA, alpha);
        DrawRectangleRec((Rectangle){ top.x - 1.5f * c, y, c, c }, t);
        DrawRectangleRec((Rectangle){ top.x - 0.5f * c, y, c, c }, t);
        DrawRectangleRec((Rectangle){ top.x + 0.5f * c, y, c, c }, t);
        DrawRectangleRec((Rectangle){ top.x - 0.5f * c, y + c, c, c }, t);
    } else if (character == CHARACTER_JIAWEI) {
        Color j = ColorAlpha(THEME_JADE, alpha);
        DrawLineEx(top, (Vector2){ top.x, top.y + 7 * k }, 2 * k, j);
        DrawCircleV((Vector2){ top.x, top.y + 10 * k }, 3.5f * k, j);
        for (int i = -2; i <= 2; i++)
            DrawLineEx((Vector2){ top.x + i * 1.2f * k, top.y + 13 * k }, (Vector2){ top.x + i * 1.8f * k, top.y + 22 * k },
                       1.2f * k, j);
    } else {
        Color v = ColorAlpha(THEME_VERMILION, alpha);
        DrawLineEx(top, (Vector2){ top.x, top.y + 6 * k }, 2 * k, v);
        for (int i = -3; i <= 3; i++)
            DrawLineEx((Vector2){ top.x + i * 0.8f * k, top.y + 6 * k }, (Vector2){ top.x + i * 1.6f * k, top.y + 22 * k },
                       1.2f * k, v);
    }
}
static void drawNumber(int n, Rectangle body, float px, Color ink, float alpha, float dy) {
    char num[12];
    snprintf(num, sizeof(num), "%d", n);
    float maxW = body.width - 14.0f;
    float size = px;
    float xs = size * 0.45f;
    float w = uiTextWidth(FACE_UI_BOLD, "\xc3\x97", xs) + uiTextWidth(FACE_DISPLAY, num, size);
    if (w > maxW && w > 0) { size *= maxW / w; xs = size * 0.45f; w = maxW; }
    float x = body.x + (body.width - w) / 2.0f;
    float cy = body.y + body.height / 2.0f + dy;
    Color c = ColorAlpha(ink, alpha);
    float capN = uiCapHeight(FACE_DISPLAY, size), capX = uiCapHeight(FACE_UI_BOLD, xs);
    uiDrawText(FACE_UI_BOLD, "\xc3\x97", (Vector2){ x, cy - capX / 2.0f }, xs, c);
    x += uiTextWidth(FACE_UI_BOLD, "\xc3\x97", xs);
    uiDrawText(FACE_DISPLAY, num, (Vector2){ x, cy - capN / 2.0f }, size, c);
}
static void drawLantern(const GameState *gs, int side) {
    Lantern *l = &g_lan[side];
    if (!l->visible || l->alpha <= 0.0f) return;
    float k = l->k, s = l->scale;
    float a = l->alpha;
    // the body's size: grows into a new tier with an 8% overshoot
    float grow = l->tTier < 0.24f ? easeOutBack(l->tTier / 0.24f, 0.08f) : 1.0f;
    float bw = (BODY_W[l->fromTier] + (BODY_W[l->tier] - BODY_W[l->fromTier]) * grow) * k * s;
    float bh = (BODY_H[l->fromTier] + (BODY_H[l->tier] - BODY_H[l->fromTier]) * grow) * k * s;
    float pop = 1.0f;
    if (l->tTick < 0.18f) pop = 1.0f + 0.10f * sinf(PI * l->tTick / 0.18f);
    if (l->releasing) pop = 1.0f + 0.06f * clamp01(l->tRelease / 0.09f);
    bw *= pop; bh *= pop;
    // where it hangs: anchored at the bottom of the slot; appear drops it in
    float bottom = l->slot.y + l->slot.height;
    float bodyCy = bottom - (TIP_GAP + TASSEL_H + CAP_H) * k * s - bh / 2.0f;
    if (l->tAppear < 0.22f) bodyCy -= 14.0f * k * (1 - easeOutCubic(l->tAppear / 0.22f));
    if (l->fizzling && l->tFizzle > 0.2f) {
        float f = clamp01((l->tFizzle - 0.2f) / 0.25f);
        bodyCy += 8.0f * k * f;
        a *= 1 - f;
    }
    if (l->tAppear < 0.22f) a *= easeOutCubic(l->tAppear / 0.22f);
    // swing: idle sway plus the last impulse
    float ang = 1.5f * sinf(2 * PI * 0.35f * l->idle);
    if (l->swingT < 0.8f) ang += l->swingA * sinf(2 * PI * 1.1f * l->swingT) * expf(-l->swingT / 0.22f);
    Vector2 pivot = l->pivot;
    float shakeX = 0;
    if (l->shakeT > 0 && g_shake) shakeX = frand(-2, 2) * gs->settings->ShakeScale;
    // colours
    int tier = l->tier;
    float cross = l->tTier < 0.2f ? l->tTier / 0.2f : 1.0f;
    Color paper = mixc(tierPaper(l->fromTier, l->character), tierPaper(tier, l->character), cross);
    Color halo = tierHalo(tier, l->character);
    bool lit = tier >= 1;
    float light = lit ? 1.0f + 0.06f * sinf(l->idle * 8.0f * 2 * PI * 0.37f) * sinf(l->idle * 5.3f) : 0.0f;
    if (l->tTick < 0.15f && lit) light += 0.3f * (1 - l->tTick / 0.15f);
    if (l->fizzling) {
        float f = clamp01(l->tFizzle / 0.2f);
        paper = mixc(paper, PAPER[0], f);
        light *= 1 - f;
        lit = lit && f < 1;
    }
    float flash = 0;
    if (l->tTier < 0.16f) flash = 0.6f * (1 - l->tTier / 0.16f);
    if (l->releasing) flash = 0.7f * clamp01(l->tRelease / 0.09f);
    BeginScissorMode((int)l->slot.x, (int)(l->slot.y - SLOT_TOP_GAP), (int)ceilf(l->slot.width),
                     (int)ceilf(l->slot.height + SLOT_TOP_GAP));
    // the cord, from the next panel down to the top cap
    float capTop = bodyCy - bh / 2.0f - CAP_H * k * s;
    // the cord hangs straight; the lantern swings from where it is tied on
    float cordLen = capTop + 2.0f - pivot.y;
    if (cordLen > 0)
        DrawLineEx(pivot, (Vector2){ pivot.x + shakeX, pivot.y + cordLen }, 2.0f, ColorAlpha(THEME_FRAME, a));
    rlDrawRenderBatchActive();
    rlPushMatrix();
    rlTranslatef(pivot.x + shakeX, capTop, 0);
    rlRotatef(ang, 0, 0, 1);
    rlTranslatef(-pivot.x, -capTop, 0);
    {
        Rectangle body = { pivot.x - bw / 2, bodyCy - bh / 2, bw, bh };
        // halo (Glow): a few soft rings in the tier colour, pulsing at T2+
        if (g_glow && lit && HALO_PX[tier] > 0) {
            float hp = HALO_PX[tier] * k * s * (l->releasing ? 1.5f : 1.0f);
            float pulse = tier >= 2 ? 0.85f + 0.15f * sinf(2 * PI * 0.8f * l->idle) : 1.0f;
            float paperK = 1.0f - 0.5f * zenFxPaper();
            for (int r = 3; r >= 1; r--) {
                float e = hp * r / 3.0f;
                Rectangle hr = { body.x - e, body.y - e, body.width + 2 * e, body.height + 2 * e };
                DrawRectangleRounded(hr, 0.84f, 16, ColorAlpha(halo, a * pulse * paperK * 0.22f));
            }
        }
        // caps
        float capW = bw * 0.62f / pop, capH = CAP_H * k * s;
        Rectangle top = { pivot.x - capW / 2, body.y - capH + 2, capW, capH };
        Rectangle bot = { pivot.x - capW / 2, body.y + body.height - 2, capW, capH };
        DrawRectangleRounded(top, 0.3f, 4, ColorAlpha(THEME_SUMI, a));
        DrawRectangleRounded(bot, 0.3f, 4, ColorAlpha(THEME_SUMI, a));
        float capPx = 9.0f * k * s;
        if (capPx >= 6.0f) uiDrawTextCentered(FACE_UI_BOLD, "B2B", top, capPx, ColorAlpha(THEME_CREAM, a * 0.92f));
        // body: paper, the light, ribs, outline
        DrawRectangleRounded(body, 0.84f, 20, ColorAlpha(paper, a));
        if (lit && light > 0) {
            Vector2 c = { body.x + body.width / 2, body.y + body.height / 2 };
            DrawCircleGradient(c, body.width * 0.30f * fminf(1.4f, light),
                               ColorAlpha(LIGHT_WARM, a * 0.65f * fminf(1.0f, light)), ColorAlpha(LIGHT_WARM, 0));
        }
        Color rib = ColorAlpha(mixc(paper, THEME_SUMI, 0.22f), a * 150.0f / 255.0f);
        for (int i = 1; i <= 5; i++) {
            float y = body.y + body.height * i / 6.0f;
            float inset = body.width * 0.5f * (1 - sqrtf(fmaxf(0, 1 - powf((y - body.y - body.height / 2) / (body.height / 2), 2)))) * 0.6f + 3;
            DrawLineEx((Vector2){ body.x + inset, y }, (Vector2){ body.x + body.width - inset, y }, 1.0f, rib);
        }
        DrawRectangleRoundedLinesEx(body, 0.84f, 20, 1.5f, ColorAlpha(mixc(paper, THEME_SUMI, 0.55f), a));
        // the number, rolling on a tick
        Color ink = tier == 4 ? mixc(tierHalo(4, l->character), THEME_SUMI, 0.75f) : THEME_INK;
        float px = (NUM_PX[l->fromTier] + (NUM_PX[tier] - NUM_PX[l->fromTier]) * grow) * k * s;
        int shown = l->shown >= 1 ? l->shown : l->lastB2b;
        if (shown >= 1) {
            if (l->tTick < 0.12f && l->rollFrom >= 1) {
                float f = l->tTick / 0.12f;
                drawNumber(l->rollFrom, body, px, ink, a * (1 - f), -6.0f * k * f);
                drawNumber(shown, body, px, ink, a * f, 6.0f * k * (1 - f));
            } else {
                drawNumber(shown, body, px, ink, a, 0);
            }
        }
        // T4: the character's seal stamps on
        if (tier == 4 && (l->character == CHARACTER_LISA || l->character == CHARACTER_JIAWEI)) {
            float st = clamp01((l->stampT - 0.06f) / 0.15f);
            if (l->stampT >= 0.06f) {
                float sc = 1.4f - 0.4f * easeOutCubic(st), rot = -8.0f + 4.0f * easeOutCubic(st);
                float side13 = 13.0f * k * s * sc;
                Vector2 c = { body.x + body.width * (0.5f + 0.16f), body.y + body.height * 0.80f };   // under the number
                rlPushMatrix();
                rlTranslatef(c.x, c.y, 0);
                rlRotatef(rot, 0, 0, 1);
                DrawRectangleRounded((Rectangle){ -side13 / 2, -side13 / 2, side13, side13 }, 0.2f, 4, ColorAlpha(SEAL_RED, a));
                const char *glyph = l->character == CHARACTER_LISA ? "\u5146" : "\u9759";
                uiDrawTextCentered(FACE_DISPLAY, glyph, (Rectangle){ -side13 / 2, -side13 / 2, side13, side13 },
                                   9.5f * k * s * sc, ColorAlpha(THEME_CREAM, a));
                rlPopMatrix();
            }
        }
        // the white flash (tier-up, release flare)
        if (flash > 0) DrawRectangleRounded(body, 0.84f, 20, ColorAlpha(WHITE, flash * a));
        drawTassel((Vector2){ pivot.x, bot.y + bot.height }, k * s, l->character, a);
    }
    rlDrawRenderBatchActive();
    rlPopMatrix();
    EndScissorMode();
}
static void drawChip(const GameState *gs, int side) {
    Lantern *l = &g_lan[side];
    (void)gs;
    if (!l->visible || l->shown < 1) return;
    char text[24];
    snprintf(text, sizeof(text), "B2B \xc3\x97%d", l->shown);
    float w = uiTextWidth(FACE_UI_BOLD, text, 11.0f) + 14.0f;
    Rectangle r = l->chip;
    r.x = r.x + r.width - w;
    r.width = w;
    Color border = l->tier >= 1 ? tierHalo(l->tier, l->character) : THEME_PANEL_LINE;
    DrawRectangleRounded(r, 1.0f, 8, ColorAlpha(THEME_PANEL, l->alpha));
    DrawRectangleRoundedLinesEx(r, 1.0f, 8, 1.5f, ColorAlpha(border, l->alpha));
    uiDrawTextCentered(FACE_UI_BOLD, text, r, 11.0f, ColorAlpha(THEME_CREAM, l->alpha));
}
static void drawSparks(int side) {
    for (int i = 0; i < MAX_SPARKS; i++) {
        Spark *s = &g_spark[i];
        if (!s->on || s->side != side) continue;
        float f = 1 - s->t / s->life;
        if (s->kind == SPARK_SHARD) {
            float r = s->size / 2;
            float a0 = s->rot * DEG2RAD;
            Vector2 p1 = { s->p.x + cosf(a0) * r, s->p.y + sinf(a0) * r };
            Vector2 p2 = { s->p.x + cosf(a0 + 2.3f) * r, s->p.y + sinf(a0 + 2.3f) * r };
            Vector2 p3 = { s->p.x + cosf(a0 + 4.1f) * r * 0.8f, s->p.y + sinf(a0 + 4.1f) * r * 0.8f };
            DrawTriangle(p1, p3, p2, ColorAlpha(s->c, f));
            DrawTriangle(p1, p2, p3, ColorAlpha(s->c, f));
        } else if (s->kind == SPARK_EMBER) {
            DrawCircleV(s->p, s->size, ColorAlpha(s->c, f * 0.9f));
        } else {
            Vector2 tail = { s->p.x - s->v.x * 0.03f, s->p.y - s->v.y * 0.03f };
            DrawLineEx(tail, s->p, 1.5f, ColorAlpha(s->c, f));
            DrawCircleV(s->p, 1.4f, ColorAlpha(THEME_CREAM, f));
        }
    }
}
void surgeFxDrawLanterns(const GameState *gs) {
    if (gs == NULL || gs->menuState == NULL) return;
    WhichMenu m = gs->menuState->whichMenu;
    if (m != gamingMenu && m != multiplayerMenu) return;
    for (int side = 0; side < SURGEFX_SIDES; side++) {
        Lantern *l = &g_lan[side];
        if (l->fits && l->slotValid) {
            drawLantern(gs, side);
            BeginScissorMode((int)l->slot.x, (int)(l->slot.y - SLOT_TOP_GAP), (int)ceilf(l->slot.width),
                             (int)ceilf(l->slot.height + SLOT_TOP_GAP));
            drawSparks(side);
            EndScissorMode();
        } else if (side == 0 || sideState(gs, side) != NULL || m == multiplayerMenu) {
            drawChip(gs, side);
        }
    }
}
static Vector2 cometAt(const Comet *c, float frac) {
    float len = c->cum[c->n - 1], d = clamp01(frac) * len;
    int i = 1;
    while (i < c->n - 1 && c->cum[i] < d) i++;
    float seg = c->cum[i] - c->cum[i - 1];
    float u = seg > 0 ? (d - c->cum[i - 1]) / seg : 0.0f;
    return (Vector2){ c->pts[i - 1].x + (c->pts[i].x - c->pts[i - 1].x) * u,
                      c->pts[i - 1].y + (c->pts[i].y - c->pts[i - 1].y) * u };
}
void surgeFxDrawComets(void) {
    for (int i = 0; i < MAX_COMETS; i++) {
        Comet *c = &g_comet[i];
        if (!c->on || !c->launched) continue;
        float flight = c->to == c->from ? 0.4f : COMET_FLIGHT;
        float e = easeInOut(c->t / flight);
        float r = fminf(12.0f, 4.0f + 0.75f * (c->lines > 0 ? c->lines : 1));
        int trail = g_particles ? 10 : 3;
        for (int k = trail; k >= 1; k--) {
            float fe = easeInOut((c->t - k * 0.018f) / flight);
            if (fe <= 0) continue;
            Vector2 p = cometAt(c, fe);
            float sc = volleyPieceScale(p.y, c->cruise, 2 * r);
            DrawCircleV(p, r * sc * (1 - k / (float)(trail + 2)), ColorAlpha(c->halo, 0.5f * (1 - k / (float)(trail + 1))));
        }
        Vector2 h = cometAt(c, e);
        float sc = volleyPieceScale(h.y, c->cruise, 2 * r);
        if (g_glow) DrawCircleV(h, r * sc * 1.7f, ColorAlpha(c->halo, 0.35f));
        DrawCircleV(h, r * sc, ColorAlpha(c->halo, 0.9f));
        DrawCircleV(h, r * sc * 0.6f, THEME_CREAM);
    }
    drawSparks(-1);
}

// ---- tests -------------------------------------------------------------------------------
int surgeFxShown(int side) { return side >= 0 && side < SURGEFX_SIDES && g_lan[side].visible ? g_lan[side].shown : -1; }
int surgeFxTier(int side) { return side >= 0 && side < SURGEFX_SIDES ? g_lan[side].tier : 0; }
int surgeFxComets(void) {
    int n = 0;
    for (int i = 0; i < MAX_COMETS; i++) n += g_comet[i].on;
    return n;
}
static Comet *liveComet(int i) {
    for (int j = 0; j < MAX_COMETS; j++)
        if (g_comet[j].on && i-- == 0) return &g_comet[j];
    return NULL;
}
int surgeFxCometPath(int i, Vector2 *out, int maxOut) {
    Comet *c = liveComet(i);
    if (c == NULL) return 0;
    int n = c->n < maxOut ? c->n : maxOut;
    memcpy(out, c->pts, sizeof(Vector2) * n);
    return n;
}
int surgeFxCometTarget(int i) {
    Comet *c = liveComet(i);
    return c == NULL ? -1 : c->to;
}
int surgeFxSparks(void) {
    int n = 0;
    for (int i = 0; i < MAX_SPARKS; i++) n += g_spark[i].on;
    return n;
}
