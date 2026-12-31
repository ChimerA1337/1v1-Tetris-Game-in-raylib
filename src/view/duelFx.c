// PPT-style cut-in bands, their volley and the results figure (see
// include/view/duelFx.h, design-refs/CUTIN_SPEC.md).
#include "model/botSeries.h"
#include "view/duelFx.h"
#include "view/meters.h"
#include "view/preview.h"
#include "view/stats.h"
#include "view/menu.h"
#include "view/results.h"
#include "view/theme.h"
#include "view/ui.h"
#include "view/particles.h"
#include "view/zenFx.h"
#include "shared/definitions.h"
#include "shared/settings.h"
#include "net/network.h"
#include "rlgl.h"
#include <math.h>
#include <string.h>
// --- cut-in rules -------------------------------------------------------------
bool cutinAttackTriggered(int characterId, int rawAttack) {
    return charArtHasCutins(characterId) && rawAttack >= CUTIN_ATTACK_LINES;
}
bool cutinHurtTriggered(int characterId, int linesHit) {
    return charArtHasCutins(characterId) && linesHit >= CUTIN_HURT_LINES;
}
bool cutinUltTriggered(int characterId) {
    return charArtHasUltCutin(characterId);
}
int cutinUltFrame(float t, int frames) {
    if (t < 0.0f || t >= CUTIN_ULT_LEN || frames <= 0) return -1;
    int f = t < CUTIN_ULT_FRAME2 ? 0 : (t < CUTIN_ULT_FRAME3 ? 1 : 2);
    return f < frames ? f : frames - 1;
}
int cutinUltStageFrame(float t, int frames, bool hasBust) {
    int f = cutinUltFrame(t, frames);
    if (f >= 0 && hasBust && t >= CUTIN_ULT_EYES) return CUTIN_ULT_FRAME_BUST;
    return f;
}
int cutinZenBandFrame(float t, int frames, bool hasBust) {
    if (t < 0.0f || frames <= 0) return -1;
    // the centre cut-in's frame while it plays, then its last one, held
    return cutinUltStageFrame(fminf(t, CUTIN_ULT_LEN - 0.001f), frames, hasBust);
}
float cutinZenBob(float t, bool effects) {
    if (!effects || t < CUTIN_ULT_LEN) return 0.0f;
    // starts at rest when the centre cut-in has gone, so it never jumps
    return CUTIN_ZEN_BOB_PX * 0.5f * (1.0f - cosf((t - CUTIN_ULT_LEN) * 2.0f * (float)M_PI / CUTIN_ZEN_BOB_PERIOD));
}
float cutinUltFlash(float t, bool effects) {
    if (!effects || t < CUTIN_ULT_FRAME3 || t >= CUTIN_ULT_FRAME3 + CUTIN_ULT_FLASH) return 0.0f;
    return CUTIN_ULT_FLASH_ALPHA * (1.0f - (t - CUTIN_ULT_FRAME3) / CUTIN_ULT_FLASH);
}
// --- geometry -----------------------------------------------------------------
static const Board *sideBoard(const GameState *gs, int side) {
    if (gs == NULL || gs->menuState == NULL || gs->boards == NULL) return NULL;
    WhichMenu m = gs->menuState->whichMenu;
    if (side == 0) return (m == gamingMenu || m == multiplayerMenu) ? gs->boards->leftBoard : NULL;
    if (m == gamingMenu && gs->botState != NULL) return gs->botState->boards->leftBoard;
    if (m == multiplayerMenu) return gs->boards->rightBoard;
    return NULL;
}
static Rectangle boardRect(const Board *b, float bs) {
    return (Rectangle){ (float)b->startX, (float)b->startY, b->xBlocks * bs, b->yBlocks * bs };
}
static Rectangle wellRect(const Board *b, float bs) {
    int buf = b->yBlocks > BUFFER_ROWS ? BUFFER_ROWS : 0;
    return (Rectangle){ (float)b->startX, b->startY + buf * bs, b->xBlocks * bs, (b->yBlocks - buf) * bs };
}
bool duelGeom(const GameState *gs, int side, DuelGeom *out) {
    memset(out, 0, sizeof(*out));
    const Board *b = sideBoard(gs, side);
    if (b == NULL) return false;
    const Settings *s = gs->settings;
    float bs = (float)s->BlockSize;
    out->board = boardRect(b, bs);
    out->well = wellRect(b, bs);
    out->meter = garbageMeterRect(out->board.x, out->board.y, b->yBlocks, s);
    // the column: from the screen edge (side 0) or the left side's next panel,
    // to the stamina candle, with a little air either way
    float colR = out->board.x - METER_COLUMN_W - 6.0f;
    float outer = 0.0f;
    if (side == 1) {
        Rectangle lb = boardRect(sideBoard(gs, 0), bs);
        outer = lb.x + lb.width;
        const PreviewCol *pc = gs->previewCol;
        for (int i = 0; pc != NULL && i < pc->size; i++) {
            Rectangle r = pc->previews[i].rect;
            if (r.x + r.width > outer) outer = r.x + r.width;
        }
    }
    Rectangle callout = calloutRect(out->board.x, s);
    Rectangle stats = statsPanelRect(out->board.x, s);
    // the volley's lane: outside the stats and the callout, hugging them
    float inner = fminf(stats.x, callout.x);
    out->gutterX = fmaxf(outer + (inner - outer) / 2.0f, inner - 48.0f);
    float colL = side == 1 ? outer + 8.0f : 0.0f;
    float top = fmaxf(callout.y + callout.height, stats.y + stats.height) + 8.0f;
    float bottom = out->well.y + out->well.height;
    // a small window puts the board's bottom above the callout: use the rest of the column
    if (bottom - top < 120.0f) bottom = s->ScreenHeight - 8.0f;
    float h = bottom - top;
    // keep a band's proportions on a wide screen: at most 3:1, hugging the board
    float maxW = fminf(640.0f, 3.0f * h);
    if (colR - colL > maxW) colL = colR - maxW;
    if (h < 60.0f || colR - colL < 80.0f) return false;
    // a board past the window's edge (online at 1080 px wide): no column for it
    if (colR > s->ScreenWidth || bottom > s->ScreenHeight) return false;
    out->slot = (Rectangle){ colL, top, colR - colL, h };
    out->outerLeft = side == 0;
    out->valid = true;
    return true;
}
Rectangle resultsFigureBox(const GameState *gs) {
    DuelGeom g;
    if (!duelGeom(gs, 0, &g)) return (Rectangle){ 0 };
    Rectangle stats = statsPanelRect(g.board.x, gs->settings);
    float bottom = g.slot.y + g.slot.height;
    float h = fminf(RESULTS_FIGURE_MAX, bottom - (stats.y + stats.height + 12.0f));
    if (h < 60.0f) return (Rectangle){ 0 };
    return (Rectangle){ g.slot.x, bottom - h, g.slot.width, h };
}
#define BAND_SLANT 0.38f   // CUTIN_SPEC preview: 80 px of slant on a 210 px band
void cutinBandShape(Rectangle band, bool outerLeft, float open, Vector2 out[4]) {
    if (open < 0.0f) open = 0.0f;
    if (open > 1.0f) open = 1.0f;
    float slant = fminf(band.height * BAND_SLANT, band.width * 0.5f);
    float w = band.width * open;
    float top = band.y, bot = band.y + band.height;
    if (outerLeft) {
        // "/" inner edge on the right: the bottom is the short side
        float tr = band.x + w, br = band.x + w - slant;
        if (br < band.x) br = band.x;
        out[0] = (Vector2){ band.x, top };
        out[1] = (Vector2){ tr, top };
        out[2] = (Vector2){ br, bot };
        out[3] = (Vector2){ band.x, bot };
    } else {
        // mirrored side, same "/" slant: the top is the short side
        float right = band.x + band.width;
        float bl = right - w, tl = right - w + slant;
        if (tl > right) tl = right;
        out[0] = (Vector2){ tl, top };
        out[1] = (Vector2){ right, top };
        out[2] = (Vector2){ right, bot };
        out[3] = (Vector2){ bl, bot };
    }
}
float volleyCruiseY(const DuelGeom *a, const DuelGeom *b) {
    // the hold and next panels sit a few px above the boards' top edge
    float top = a->board.y;
    if (b != NULL && b->board.height > 0 && b->board.y < top) top = b->board.y;
    float half = VOLLEY_CRUISE_PX / 2.0f;
    float y = top - 3.0f - half - 2.0f;
    return fmaxf(y, half + 2.0f);
}
static float clamp01(float x) { return x < 0 ? 0 : (x > 1 ? 1 : x); }
static float easeOutCubic(float x) { x = clamp01(x); return 1 - powf(1 - x, 3); }
static float easeInCubic(float x) { x = clamp01(x); return x * x * x; }
#define BAND_POSE_SCALE 1.38f   // a pose is drawn this many band heights tall
static float smooth01(float x) { x = clamp01(x); return x * x * (3.0f - 2.0f * x); }
float cutinUltStageAlpha(float t) {
    if (t < 0.0f || t >= CUTIN_ULT_LEN) return 0.0f;
    return clamp01(t / CUTIN_ULT_OPEN) * (1.0f - cutinUltSettle(t));
}
float cutinUltSettle(float t) {
    if (t < CUTIN_ULT_CLOSE) return t < 0.0f ? 1.0f : 0.0f;
    return smooth01((t - CUTIN_ULT_CLOSE) / (CUTIN_ULT_LEN - CUTIN_ULT_CLOSE));
}
void cutinUltEnso(Rectangle stage, Vector2 *centre, float *radius) {
    // round the head, a little above the face spot; the stroke stays inside the stage
    *centre = (Vector2){ stage.x + ULT_STAGE_FACE_X * stage.width, stage.y + (ULT_STAGE_FACE_Y - 0.03f) * stage.height };
    *radius = stage.width * 0.355f;
}
float volleyPieceScale(float y, float cruiseY, float pieceSize) {
    float lo = pieceSize > VOLLEY_CRUISE_PX ? VOLLEY_CRUISE_PX / pieceSize : 1.0f;
    return lo + (1.0f - lo) * clamp01((y - cruiseY) / 48.0f);
}
static float dist(Vector2 a, Vector2 b) { return sqrtf((b.x - a.x) * (b.x - a.x) + (b.y - a.y) * (b.y - a.y)); }
// Resamples a polyline to n points evenly spaced along it.
static int resample(const Vector2 *pts, int count, Vector2 *out, int n) {
    if (count < 2 || n < 2) return 0;
    float total = 0.0f;
    for (int i = 1; i < count; i++) total += dist(pts[i - 1], pts[i]);
    int seg = 1;
    float acc = 0.0f;
    for (int k = 0; k < n; k++) {
        float d = total * k / (n - 1);
        while (seg < count - 1 && acc + dist(pts[seg - 1], pts[seg]) < d) {
            acc += dist(pts[seg - 1], pts[seg]);
            seg++;
        }
        float len = dist(pts[seg - 1], pts[seg]);
        float u = len > 0.0f ? (d - acc) / len : 0.0f;
        if (u > 1.0f) u = 1.0f;
        out[k] = (Vector2){ pts[seg - 1].x + (pts[seg].x - pts[seg - 1].x) * u,
                            pts[seg - 1].y + (pts[seg].y - pts[seg - 1].y) * u };
    }
    return n;
}
#define VOLLEY_CORNER_R 36.0f
int volleyPath(const DuelGeom *from, const DuelGeom *to, Vector2 book, Vector2 land, float cruiseY,
               Vector2 *out, int maxOut) {
    if (maxOut < 2) return 0;
    Vector2 way[8];
    int nw = 0;
    way[nw++] = book;
    if (from == to) {
        // blocked: a short hop over the stamina candle onto its own lantern
        float peak = fminf(book.y, land.y) - 40.0f;
        way[nw++] = (Vector2){ (book.x + land.x) / 2.0f, peak };
    } else {
        // out to the gutter, up, over both boards, down the target's gutter, in
        // along its band row (under its callout) and onto the lantern
        float landY = land.y;
        float lo = to->slot.y + 12.0f, hi = to->slot.y + to->slot.height - 12.0f;
        if (landY < lo) landY = lo;
        if (landY > hi) landY = hi;
        way[nw++] = (Vector2){ from->gutterX, book.y };
        way[nw++] = (Vector2){ from->gutterX, cruiseY };
        way[nw++] = (Vector2){ to->gutterX, cruiseY };
        way[nw++] = (Vector2){ to->gutterX, landY };
        way[nw++] = (Vector2){ land.x, landY };
    }
    if (dist(way[nw - 1], land) > 0.5f) way[nw++] = land;
    // drop repeated points, then round every corner with a quadratic fillet
    Vector2 w[8];
    int n = 0;
    for (int i = 0; i < nw; i++)
        if (n == 0 || dist(w[n - 1], way[i]) > 0.5f) w[n++] = way[i];
    if (n < 2) {
        out[0] = book;
        out[1] = land;
        return 2;
    }
    Vector2 dense[8 * 10];
    int nd = 0;
    dense[nd++] = w[0];
    for (int i = 1; i < n - 1; i++) {
        float r = fminf(VOLLEY_CORNER_R, fminf(dist(w[i - 1], w[i]), dist(w[i], w[i + 1])) / 2.0f);
        if (from == to) r = fminf(dist(w[i - 1], w[i]), dist(w[i], w[i + 1]));  // the hop is one curve
        float la = dist(w[i - 1], w[i]), lb = dist(w[i], w[i + 1]);
        Vector2 a = { w[i].x + (w[i - 1].x - w[i].x) * r / la, w[i].y + (w[i - 1].y - w[i].y) * r / la };
        Vector2 b = { w[i].x + (w[i + 1].x - w[i].x) * r / lb, w[i].y + (w[i + 1].y - w[i].y) * r / lb };
        for (int k = 0; k <= 8; k++) {
            float t = k / 8.0f, u = 1.0f - t;
            dense[nd++] = (Vector2){ u * u * a.x + 2 * u * t * w[i].x + t * t * b.x,
                                     u * u * a.y + 2 * u * t * w[i].y + t * t * b.y };
        }
    }
    dense[nd++] = w[n - 1];
    return resample(dense, nd, out, maxOut);
}
// --- runtime state --------------------------------------------------------------
typedef struct Band {
    int kind;
    float t;
    bool skipWipe;     // re-triggered while open: no new wipe
} Band;
#define VOLLEY_PATH_MAX 64
typedef struct Projectile {
    bool active;
    int from, to, character;
    float t, flight;
    float size;
    float cruise;
    int n;
    Vector2 pts[VOLLEY_PATH_MAX];
    float cum[VOLLEY_PATH_MAX];
} Projectile;
typedef struct Impact {
    bool active;
    int character;
    Vector2 pos;
    float t, size;
} Impact;
typedef struct Side {
    bool present;
    int character;
    int face;          // EXPR_NEUTRAL, or EXPR_WIN / EXPR_KO once the match is decided
    Band band;
    int launched;
    int volleyTarget;  // the side this band's volley flies to (itself when blocked)
    bool hurtPending;
    float hurtWait;
    float noVolley;    // W-332: a surge release carries this side's attack: no volley for this long
    bool zenSynced;    // W-400: zenActive holds this side's Zen
    bool zenActive;
    int ultStarts;
    int ultShown;      // W-400: the ultimate's frame last drawn (-1: none yet)
    bool zenBand;      // W-480: the side band holds the Zen pose (from Zen's start to the end of its close)
    float zenT;        // since Zen began (the centre cut-in's t while it plays)
    float zenOut;      // since Zen ended (the band closing), or -1 while it holds
    int zenShown;      // the bust last drawn in the band (-1: none yet; a swap squashes)
    bool zenBack;      // the held pose has just come back from an attack or hurt band
    float surgeHold;   // W-332: surge comets are on their way here: a hurt band waits for them
    int lastSeq;
    bool landSynced;   // W-390: lastLand holds this side's landing serial
    int lastLand;
    DuelGeom geom;
    Vector2 land;      // where a piece lands on this side's lantern: the top of its lit stack
    RenderTexture2D rt;
} Side;
#define MAX_PROJECTILES 20
#define MAX_IMPACTS 12
#define IMPACT_LIFE 0.32f
static Side g_side[DUEL_SIDES];
static Projectile g_proj[MAX_PROJECTILES];
static Impact g_impact[MAX_IMPACTS];
static bool g_synced;            // attack counters read since the last reset
static bool g_cutins = true;
static bool g_fancy = true;      // speed lines and thread trails (off with particles off)
static bool g_shake = true;
static bool g_ended;             // W-400: the round is over: no ultimate cut-in starts
static float g_clock;            // W-430: the eye glow's pulse
static float g_prevCountdown, g_prevElapsed;
static bool g_prevDead;
static int g_prevMenu = -1;
void duelFxReset(void) {
    for (int i = 0; i < DUEL_SIDES; i++) {
        Side *s = &g_side[i];
        s->face = EXPR_NEUTRAL;
        s->band = (Band){ 0 };
        s->launched = 0;
        s->volleyTarget = -1;
        s->hurtPending = false;
        s->hurtWait = 0.0f;
        s->noVolley = 0.0f;
        s->surgeHold = 0.0f;
        s->landSynced = false;
        s->zenSynced = false;
        s->ultStarts = 0;
        s->zenBand = false;
    }
    for (int i = 0; i < MAX_PROJECTILES; i++) g_proj[i].active = false;
    for (int i = 0; i < MAX_IMPACTS; i++) g_impact[i].active = false;
    g_synced = false;
    g_ended = false;
}
static float bandLength(int kind) {
    return kind == CUTIN_ATTACK ? CUTIN_ATTACK_LEN : (kind == CUTIN_ULT ? CUTIN_ULT_LEN : CUTIN_HURT_LEN);
}
static float bandOpenTime(int kind) { return kind == CUTIN_ATTACK ? 0.12f : (kind == CUTIN_ULT ? CUTIN_ULT_OPEN : 0.10f); }
static float bandCloseStart(int kind) {
    return kind == CUTIN_ATTACK ? CUTIN_ATTACK_CLOSE : (kind == CUTIN_ULT ? CUTIN_ULT_CLOSE : CUTIN_HURT_CLOSE);
}
// W-400: the ultimate cut-in is up on this side: it has the slot to itself.
static bool ultHolds(const Side *s) { return s->band.kind == CUTIN_ULT && s->band.t < CUTIN_ULT_LEN; }
// W-480: the side band holds the Zen pose (not closing).
static bool zenHeld(const Side *s) { return s->zenBand && s->zenOut < 0.0f; }
static bool otherBandUp(const Side *s) {
    return (s->band.kind == CUTIN_ATTACK || s->band.kind == CUTIN_HURT) && s->band.t < bandLength(s->band.kind);
}
// Zen ended (or the round did): the held band closes, or an attack or hurt
// band that has the slot now closes as usual and takes the band out with it.
static void zenBandEnd(Side *s) {
    if (!s->zenBand) return;
    if (otherBandUp(s)) s->zenBand = false;
    else if (s->zenOut < 0.0f) s->zenOut = 0.0f;
}
static void launchPiece(int from, float delay);
static void bandStart(int side, int kind) {
    Side *s = &g_side[side];
    Band *b = &s->band;
    bool open = b->kind != CUTIN_NONE && b->t < bandLength(b->kind);
    if (kind != CUTIN_ULT && ultHolds(s)) {
        // W-400: the ultimate wins; a hurt band plays once it has gone
        if (kind == CUTIN_HURT) {
            s->hurtPending = true;
            s->hurtWait = CUTIN_ULT_LEN - b->t + 0.001f;
        }
        return;
    }
    if (kind != CUTIN_ULT && s->zenBand) {
        // W-480: the Zen band is open: an attack or hurt band swaps in place.
        // Zen has just ended (its release's attack band): that band takes the
        // slot from here and closes as usual.
        open = true;
        if (!zenHeld(s)) s->zenBand = false;
    }
    if (kind == CUTIN_ULT) {
        // an attack band it replaces still sends its volley (it may carry the
        // attack in place of the comet): the pieces not yet out leave now
        if (open && b->kind == CUTIN_ATTACK && s->noVolley <= 0.0f && b->t < CUTIN_ATTACK_CLOSE)
            for (int k = 0; s->launched < CUTIN_VOLLEY_COUNT; k++, s->launched++)
                launchPiece(side, k * CUTIN_VOLLEY_GAP);
        b->kind = CUTIN_ULT;
        b->t = 0.0f;
        b->skipWipe = open;   // a band already up stays open; the bust still slides in
        s->launched = CUTIN_VOLLEY_COUNT;
        s->ultShown = -1;
        return;
    }
    if (open && b->kind == kind) {
        // already playing: restart the hold, never replay the wipe
        if (b->t >= bandOpenTime(kind)) {
            b->t = kind == CUTIN_ATTACK ? 0.30f : 0.08f;
            b->skipWipe = true;
            if (kind == CUTIN_ATTACK) s->launched = 0;
        }
    } else if (open) {
        // the other band is up: swap the pose in place
        b->kind = kind;
        b->t = 0.08f;
        b->skipWipe = true;
        s->launched = 0;
    } else {
        b->kind = kind;
        b->t = 0.0f;
        b->skipWipe = false;
        s->launched = 0;
    }
}
static bool canCutin(int side) {
    return g_cutins && g_side[side].present && g_side[1 - side].present;
}
bool duelFxAttack(int side, int rawAttack, int sent) {
    if (side < 0 || side >= DUEL_SIDES) return false;
    Side *s = &g_side[side];
    if (!canCutin(side) || !cutinAttackTriggered(s->character, rawAttack)) return false;
    if (ultHolds(s)) return false;   // W-400: the ultimate has the slot; the comet carries this attack
    s->volleyTarget = sent > 0 ? 1 - side : side;
    bandStart(side, CUTIN_ATTACK);
    return s->geom.valid && g_side[s->volleyTarget].geom.valid;
}
int duelFxPollAttacks(const GameState *gs) {
    int carried = 0;
    if (gs == NULL || gs->menuState == NULL) return 0;
    const GameState *src[DUEL_SIDES] = {
        gs, gs->menuState->whichMenu == gamingMenu ? gs->botState : NULL };
    for (int i = 0; i < DUEL_SIDES; i++) {
        if (src[i] == NULL) continue;
        if (g_synced && src[i]->attackSeq != g_side[i].lastSeq &&
            duelFxAttack(i, src[i]->lastAttackRaw, src[i]->lastAttackSent))
            carried |= 1 << i;
        g_side[i].lastSeq = src[i]->attackSeq;
    }
    g_synced = true;
    return carried;
}
void duelFxSend(int from, int lines, bool carried, const Board *fromBoard, const Board *toBoard, int toIncoming,
                int character, const Settings *s) {
    if (from < 0 || from >= DUEL_SIDES || lines <= 0) return;
    // W-390: no hurt band here: these lines are only queued, and may still be
    // cancelled. duelFxPollLandings fires it when they land.
    if (!carried) spawnAttackComet(fromBoard, toBoard, toIncoming, lines, character, s);
}
void duelFxHit(int side, int lines) {
    if (side < 0 || side >= DUEL_SIDES) return;
    Side *s = &g_side[side];
    if (!canCutin(side) || !cutinHurtTriggered(s->character, lines)) return;
    // the attacker's volley is on its way: the hurt band waits for the first piece
    const Side *a = &g_side[1 - side];
    bool volleyComing = a->band.kind == CUTIN_ATTACK && a->volleyTarget == side && a->noVolley <= 0.0f &&
                        a->band.t < CUTIN_VOLLEY_START + CUTIN_VOLLEY_FLIGHT && a->geom.valid && s->geom.valid;
    for (int i = 0; i < MAX_PROJECTILES && !volleyComing; i++)   // W-400: a volley flushed by an ultimate
        volleyComing = g_proj[i].active && g_proj[i].to == side && g_proj[i].from != side;
    if (s->surgeHold > 0.0f) {
        s->hurtPending = true;
        s->hurtWait = s->surgeHold;   // fallback if no comet ever lands
    } else if (volleyComing) {
        s->hurtPending = true;
        s->hurtWait = 1.2f;   // fallback if no piece ever lands
    } else {
        bandStart(side, CUTIN_HURT);
    }
}
void duelFxEndBands(void) {
    g_ended = true;
    for (int i = 0; i < DUEL_SIDES; i++) {
        Side *s = &g_side[i];
        Band *b = &s->band;
        zenBandEnd(s);   // W-480: before the bands move into their close
        if (b->kind != CUTIN_NONE && b->t < bandCloseStart(b->kind)) b->t = bandCloseStart(b->kind);
        if (b->kind == CUTIN_ATTACK) s->launched = CUTIN_VOLLEY_COUNT;
        s->hurtPending = false;
    }
}
bool duelFxLanding(int side, bool known, int serial, int lines) {
    if (side < 0 || side >= DUEL_SIDES) return false;
    Side *s = &g_side[side];
    if (!known) {
        s->landSynced = false;
        return false;
    }
    bool landed = s->landSynced && serial != s->lastLand;
    s->lastLand = serial;
    s->landSynced = true;
    if (landed) duelFxHit(side, lines);
    return landed;
}
int duelFxPollLandings(const GameState *gs) {
    if (gs == NULL || gs->menuState == NULL) return 0;
    WhichMenu m = gs->menuState->whichMenu;
    int landed = 0;
    if (duelFxLanding(0, m == gamingMenu || m == multiplayerMenu, gs->garbageLandSerial, gs->garbageLandLines))
        landed |= 1;
    const GameState *bot = m == gamingMenu ? gs->botState : NULL;
    bool ok;
    if (bot != NULL)
        ok = duelFxLanding(1, true, bot->garbageLandSerial, bot->garbageLandLines);
    else  // online: the peer's own landing, from its state packets (never its queue)
        ok = duelFxLanding(1, m == multiplayerMenu && gs->remoteLandKnown, gs->remoteLandSerial, gs->remoteLandLines);
    if (ok) landed |= 2;
    return landed;
}
bool duelFxUlt(int side) {
    if (side < 0 || side >= DUEL_SIDES) return false;
    Side *s = &g_side[side];
    // W-430: it plays on the well, so it needs the board, not the band's slot
    if (g_ended || !canCutin(side) || s->geom.well.width <= 0.0f || !cutinUltTriggered(s->character)) return false;
    bandStart(side, CUTIN_ULT);
    s->ultStarts++;
    // W-480: and in the side band, which then holds the pose for the whole Zen
    if (s->geom.valid) {
        s->zenBand = true;
        s->zenT = 0.0f;
        s->zenOut = -1.0f;
        s->zenShown = -1;
        s->zenBack = false;
    }
    return true;
}
bool duelFxZen(int side, bool known, bool active) {
    if (side < 0 || side >= DUEL_SIDES) return false;
    Side *s = &g_side[side];
    if (!known) {
        s->zenSynced = false;
        zenBandEnd(s);   // W-480: never a band held on a Zen nobody can see
        return false;
    }
    bool began = s->zenSynced && active && !s->zenActive;
    if (!active) zenBandEnd(s);
    s->zenActive = active;
    s->zenSynced = true;
    if (began) duelFxUlt(side);
    return began;
}
float duelFxUltSealIn(int side) {
    if (side < 0 || side >= DUEL_SIDES || g_side[side].band.kind != CUTIN_ULT) return -1.0f;
    return CUTIN_ULT_SEAL_HIT - g_side[side].band.t;
}
float duelFxUltSettle(int side) {
    if (side < 0 || side >= DUEL_SIDES || g_side[side].band.kind != CUTIN_ULT) return 1.0f;
    return cutinUltSettle(g_side[side].band.t);
}
float duelFxUltGlow(int side) {
    if (side < 0 || side >= DUEL_SIDES || !g_fancy) return 0.0f;
    return 0.40f + 0.15f * sinf(g_clock * 2.0f * (float)M_PI / 2.4f);   // a slow breath
}
static bool sideMasked(const Side *s) { return s->zenSynced && s->zenActive && charArtHasUltBust(s->character); }
bool duelFxMasked(int side) { return side >= 0 && side < DUEL_SIDES && sideMasked(&g_side[side]); }
void duelFxSurgeRelease(int side) {
    if (side < 0 || side >= DUEL_SIDES) return;
    g_side[side].noVolley = CUTIN_VOLLEY_START + CUTIN_VOLLEY_COUNT * CUTIN_VOLLEY_GAP + 0.2f;
    g_side[1 - side].surgeHold = 1.2f;
}
void duelFxSurgeLanded(int side) {
    if (side < 0 || side >= DUEL_SIDES) return;
    Side *s = &g_side[side];
    s->surgeHold = 0.0f;
    if (s->hurtPending) {
        s->hurtPending = false;
        bandStart(side, CUTIN_HURT);
    }
}
// --- poses ----------------------------------------------------------------------
static float easeOutBack(float x) {
    x = clamp01(x);
    const float c1 = 1.20f, c3 = c1 + 1;   // about 10% overshoot
    return 1 + c3 * powf(x - 1, 3) + c1 * powf(x - 1, 2);
}
typedef struct Pose {
    Rectangle dest;   // the pose image, band-local
    float rotation;   // degrees, about the image centre
    float flash;      // white flash alpha over the band
} Pose;
static float bandOpenFrac(const Band *b) {
    if (b->kind == CUTIN_NONE) return 0.0f;
    float close = bandCloseStart(b->kind), len = bandLength(b->kind);
    float open = b->skipWipe ? 1.0f : easeOutCubic(b->t / bandOpenTime(b->kind));
    if (b->t > close) open = fminf(open, 1.0f - easeInCubic((b->t - close) / (len - close)));
    return open;
}
static Pose bandPose(const Band *b, float w, float h, bool outerLeft) {
    Pose p = { 0 };
    float size = h * BAND_POSE_SCALE;
    float restCx = outerLeft ? w * 0.40f : w * 0.60f;
    float out = outerLeft ? -1.0f : 1.0f;            // towards the outer edge
    float travel = w * 0.42f + size * 0.5f + 8.0f;   // fully off the band
    float t = b->t, dx = 0.0f, dy = 0.0f;
    if (b->kind == CUTIN_ATTACK) {
        float in = b->skipWipe ? 1.0f : easeOutBack((t - 0.08f) / 0.22f);
        dx = out * (1.0f - in) * travel;
        if (t >= 0.30f && t < 0.42f && g_shake) dx += 4.0f * sinf((t - 0.30f) * 2.0f * (float)M_PI * 25.0f);
        if (t >= 0.30f) dy = 2.0f * sinf((t - 0.30f) * 2.0f * (float)M_PI * 1.4f);
        if (t > CUTIN_ATTACK_CLOSE)
            dx += out * easeInCubic((t - CUTIN_ATTACK_CLOSE) / (CUTIN_ATTACK_LEN - CUTIN_ATTACK_CLOSE)) * travel;
    } else if (b->kind == CUTIN_HURT) {
        // knocked back away from the board (both bands sit left of their board)
        float k = easeOutCubic((t - 0.08f) / 0.25f);
        dx = -30.0f * k;
        p.rotation = -10.0f * k;
        if (t >= 0.08f && t < 0.33f && g_shake) {
            float decay = 1.0f - (t - 0.08f) / 0.25f;
            dx += 6.0f * decay * sinf((t - 0.08f) * 2.0f * (float)M_PI * 22.0f);
        }
        if (t >= 0.33f) p.rotation += 1.5f * sinf((t - 0.33f) * 2.0f * (float)M_PI * 2.2f);
        if (t > CUTIN_HURT_CLOSE)
            dx += out * easeInCubic((t - CUTIN_HURT_CLOSE) / (CUTIN_HURT_LEN - CUTIN_HURT_CLOSE)) * travel;
        if (t >= 0.08f && t < 0.14f) p.flash = 0.45f * (1.0f - (t - 0.08f) / 0.06f);
    }
    p.dest = (Rectangle){ restCx - size / 2 + dx, -h * 0.02f + dy, size, size };
    return p;
}
static Color bandColor(int character, bool top) {
    const CharArtInfo *a = charArtInfo(character);
    if (a != NULL && a->hasBandColors) return top ? a->bandTop : a->bandBottom;
    Color c = uiCharacterColor(character, THEME_GOLD);
    return top ? themeScale(c, 0.52f) : themeScale(c, 0.22f);
}
// The book in a side's attack pose, where the volley leaves.
static Vector2 bookPoint(int side) {
    Side *s = &g_side[side];
    const DuelGeom *g = &s->geom;
    const CharArtInfo *a = charArtInfo(s->character);
    Pose p = bandPose(&s->band, g->slot.width, g->slot.height, g->outerLeft);
    Vector2 l = a != NULL ? a->launch : (Vector2){ 0.8f, 0.55f };
    Vector2 v = { g->slot.x + p.dest.x + l.x * p.dest.width, g->slot.y + p.dest.y + l.y * p.dest.height };
    // the book can sit past the band's slanted edge: keep the start inside the slot
    v.x = fminf(fmaxf(v.x, g->slot.x + 8.0f), g->slot.x + g->slot.width - 8.0f);
    v.y = fminf(fmaxf(v.y, g->slot.y + 8.0f), g->slot.y + g->slot.height - 8.0f);
    return v;
}
static float pieceSize(const DuelGeom *g) { return fminf(34.0f, fmaxf(22.0f, g->slot.height * 0.16f)); }
static void launchPiece(int from, float delay) {
    Side *a = &g_side[from];
    int to = a->volleyTarget;
    if (to < 0 || to >= DUEL_SIDES) return;
    Side *b = &g_side[to];
    if (!a->geom.valid || !b->geom.valid) return;
    Projectile *p = NULL;
    for (int i = 0; i < MAX_PROJECTILES; i++)
        if (!g_proj[i].active) { p = &g_proj[i]; break; }
    if (p == NULL) return;
    memset(p, 0, sizeof(*p));
    p->active = true;
    p->from = from;
    p->to = to;
    p->character = a->character;
    p->size = pieceSize(&a->geom);
    p->cruise = volleyCruiseY(&a->geom, &g_side[1 - from].geom);
    p->n = volleyPath(&a->geom, &b->geom, bookPoint(from), b->land, p->cruise, p->pts, VOLLEY_PATH_MAX);
    p->cum[0] = 0.0f;
    for (int i = 1; i < p->n; i++) p->cum[i] = p->cum[i - 1] + dist(p->pts[i - 1], p->pts[i]);
    p->flight = to == from ? 0.30f : CUTIN_VOLLEY_FLIGHT;
    p->t = -delay;   // W-400: a flushed volley still leaves one piece at a time
}
static Vector2 pieceAt(const Projectile *p, float frac, float *angle) {
    float len = p->cum[p->n - 1], d = clamp01(frac) * len;
    int i = 1;
    while (i < p->n - 1 && p->cum[i] < d) i++;
    float seg = p->cum[i] - p->cum[i - 1];
    float u = seg > 0 ? (d - p->cum[i - 1]) / seg : 0.0f;
    Vector2 a = p->pts[i - 1], b = p->pts[i];
    if (angle) *angle = atan2f(b.y - a.y, b.x - a.x);
    return (Vector2){ a.x + (b.x - a.x) * u, a.y + (b.y - a.y) * u };
}
static void spawnImpact(int character, Vector2 pos, float size) {
    for (int i = 0; i < MAX_IMPACTS; i++)
        if (!g_impact[i].active) {
            g_impact[i] = (Impact){ true, character, pos, 0.0f, size };
            return;
        }
}
void duelFxAdvance(float dt) {
    g_clock = fmodf(g_clock + dt, 240.0f);
    for (int i = 0; i < DUEL_SIDES; i++) {
        Side *s = &g_side[i];
        Band *b = &s->band;
        if (b->kind != CUTIN_NONE) {
            b->t += dt;
            if (b->kind == CUTIN_ATTACK && s->noVolley > 0.0f) s->launched = CUTIN_VOLLEY_COUNT;
            if (b->kind == CUTIN_ATTACK) {
                while (s->launched < CUTIN_VOLLEY_COUNT &&
                       b->t >= CUTIN_VOLLEY_START + s->launched * CUTIN_VOLLEY_GAP && b->t < CUTIN_ATTACK_CLOSE) {
                    launchPiece(i, 0.0f);
                    s->launched++;
                }
            }
            // W-480: an attack or hurt band over the held Zen pose gives it back
            // at the start of its close instead of closing the band
            if ((b->kind == CUTIN_ATTACK || b->kind == CUTIN_HURT) && zenHeld(s) && b->t >= bandCloseStart(b->kind)) {
                *b = (Band){ 0 };
                s->zenBack = true;
            }
            if (b->t >= bandLength(b->kind)) *b = (Band){ 0 };
        }
        if (s->zenBand) {
            s->zenT += dt;
            if (s->zenOut >= 0.0f) {
                s->zenOut += dt;
                if (s->zenOut >= CUTIN_ZEN_OUT) s->zenBand = false;
            }
        }
        if (s->noVolley > 0.0f) s->noVolley -= dt;
        if (s->surgeHold > 0.0f) s->surgeHold -= dt;
        if (s->hurtPending) {
            s->hurtWait -= dt;
            if (s->hurtWait <= 0.0f) {
                s->hurtPending = false;
                bandStart(i, CUTIN_HURT);
            }
        }
    }
    for (int i = 0; i < MAX_PROJECTILES; i++) {
        Projectile *p = &g_proj[i];
        if (!p->active) continue;
        p->t += dt;
        if (p->t >= p->flight) {
            p->active = false;
            spawnImpact(p->character, p->pts[p->n - 1], p->size * 1.5f);
            Side *target = &g_side[p->to];
            if (p->to != p->from && target->hurtPending) {
                target->hurtPending = false;
                bandStart(p->to, CUTIN_HURT);
            }
        }
    }
    for (int i = 0; i < MAX_IMPACTS; i++) {
        if (!g_impact[i].active) continue;
        g_impact[i].t += dt;
        if (g_impact[i].t >= IMPACT_LIFE) g_impact[i].active = false;
    }
}
// --- per-frame observation ---------------------------------------------------------
static int sideCharacter(const GameState *gs, int side, bool *present) {
    WhichMenu m = gs->menuState->whichMenu;
    *present = false;
    if (side == 0) {
        *present = m == gamingMenu || m == multiplayerMenu;
        return gs->characterId;
    }
    if (m == gamingMenu && gs->botState != NULL) {
        *present = true;
        return gs->botState->characterId;
    }
    if (m == multiplayerMenu && gs->menuState->mpCharMenu != NULL) {
        *present = true;
        return gs->menuState->mpCharMenu->peerChar;
    }
    return 0;
}
static void decide(int winner) {
    g_side[winner].face = EXPR_WIN;
    g_side[1 - winner].face = EXPR_KO;
}
void duelFxFrame(GameState *gs, float dt) {
    if (gs == NULL || gs->menuState == NULL) return;
    WhichMenu m = gs->menuState->whichMenu;
    bool match = m == gamingMenu || m == multiplayerMenu;
    // a new match, round or restart: no bands
    if ((int)m != g_prevMenu || gs->countdown > g_prevCountdown + 0.25f || (g_prevDead && !gs->dead) ||
        gs->elapsedTime < g_prevElapsed - 0.5f)
        duelFxReset();
    g_prevMenu = (int)m;
    g_prevCountdown = gs->countdown;
    g_prevDead = gs->dead;
    g_prevElapsed = gs->elapsedTime;
    if (!match) return;
    const Settings *st = gs->settings;
    g_cutins = st->CutinsEnabled != 0;
    g_fancy = st->ParticlesEnabled != 0 && st->ParticleScale > 0.0f;
    g_shake = st->ShakeEnabled != 0 && st->ShakeScale > 0.0f;
    GameState *bot = m == gamingMenu ? gs->botState : NULL;
    int incoming[DUEL_SIDES] = { gs->linesToRecieve, 0 };
    if (bot != NULL) incoming[1] = bot->linesToRecieve;
    else if (m == multiplayerMenu && gs->remoteMeterKnown) incoming[1] = gs->remoteIncoming;
    for (int i = 0; i < DUEL_SIDES; i++) {
        Side *s = &g_side[i];
        bool present;
        int c = sideCharacter(gs, i, &present);
        if (c != s->character) {
            s->band = (Band){ 0 };
            s->hurtPending = false;
            s->zenBand = false;
        }
        s->character = c;
        s->present = present;
        duelGeom(gs, i, &s->geom);
        if (s->geom.valid) s->land = garbageMeterImpact(s->geom.meter, incoming[i], (float)st->BlockSize);
    }
    duelFxPollLandings(gs);   // W-390: the hurt bands, when garbage really lands
    // W-400: the ultimate cut-ins, when a side's Zen begins (online: the peer's Zen bytes)
    duelFxZen(0, true, gs->zoneActive);
    if (bot != NULL) duelFxZen(1, true, bot->zoneActive);
    else duelFxZen(1, m == multiplayerMenu && gs->remoteZenKnown, gs->remoteZenActive);
    // results: KO and WIN stick until the next match or round
    if (m == gamingMenu) {
        if (gs->dead) {
            g_side[0].face = EXPR_KO;
            if (bot != NULL) g_side[1].face = EXPR_WIN;
        } else if (bot != NULL && bot->dead) {
            decide(0);
        }
    } else if (gs->networkState != NULL) {
        const Series *se = &gs->networkState->series;
        if ((se->phase == MATCH_ROUND_OVER || se->phase == MATCH_SERIES_OVER) && se->lastWinner >= 0)
            decide(se->lastWinner == netSelfSide(gs->networkState) ? 0 : 1);
        else if (gs->dead)
            g_side[0].face = EXPR_KO;
    }
    if (!particlesFrozen()) duelFxAdvance(dt);
}
// --- drawing -----------------------------------------------------------------------
static void drawSpeedLines(int character, float w, float h, float t, bool outerLeft) {
    Color tint = themeLighten(uiCharacterColor(character, THEME_GOLD), 0.55f);
    for (int i = 0; i < 25; i++) {
        unsigned hsh = (unsigned)(i * 2654435761u);
        float y = h * (0.04f + 0.92f * ((hsh >> 8) % 1000) / 1000.0f);
        float len = 40.0f + (float)((hsh >> 4) % 120);
        float speed = 900.0f + (float)((hsh >> 12) % 700);
        float span = w + len;
        float pos = fmodf(((hsh >> 16) % 1000) / 1000.0f * span + speed * t, span);
        // scroll towards the outer edge
        float x = outerLeft ? w - pos : pos - len;
        unsigned char alpha = (unsigned char)(40 + (hsh >> 20) % 71);
        DrawRectangleRec((Rectangle){ x, y, len, (hsh & 1) ? 2.0f : 1.0f }, (Color){ tint.r, tint.g, tint.b, alpha });
    }
}
static void ensureTarget(Side *s, int w, int h) {
    if (s->rt.id != 0 && s->rt.texture.width == w && s->rt.texture.height == h) return;
    if (s->rt.id != 0) UnloadRenderTexture(s->rt);
    s->rt = LoadRenderTexture(w, h);
    SetTextureFilter(s->rt.texture, TEXTURE_FILTER_BILINEAR);
}
// W-400: the ensō, brushed clockwise round the head from the lower left as
// one textured stroke along the arc: heavy and bright where the brush lands,
// thinning to a dry tail, with a gap at the end. `drawn` (0..1) is how far
// the brush has gone.
static void ensoVertex(Vector2 c, float r, float k, bool outer, float alpha) {
    const float start = 2.35f, sweep = 2.0f * (float)M_PI * 0.90f;
    float a = start + sweep * k;
    float half = r * (0.13f - 0.085f * k);
    float rr = outer ? r + half : r - half;
    rlColor4ub(255, 255, 255, (unsigned char)(255.0f * alpha * (1.0f - 0.55f * k)));
    rlTexCoord2f(1.0f - 0.6f * k, outer ? 0.0f : 1.0f);   // the brush's streaks run along the arc
    rlVertex2f(c.x + rr * cosf(a), c.y + rr * sinf(a));
}
static void drawEnso(Texture2D trail, Vector2 c, float r, float drawn, float alpha) {
    if (trail.id == 0 || r <= 4.0f || drawn <= 0.0f) return;
    const int n = 72;
    int upTo = (int)(n * clamp01(drawn) + 0.5f);
    rlSetTexture(trail.id);
    rlBegin(RL_QUADS);
    for (int i = 0; i < upTo; i++) {
        float k0 = (float)i / n, k1 = (float)(i + 1) / n;
        // raylib's quad order: top-left, bottom-left, bottom-right, top-right
        ensoVertex(c, r, k0, true, alpha);
        ensoVertex(c, r, k0, false, alpha);
        ensoVertex(c, r, k1, false, alpha);
        ensoVertex(c, r, k1, true, alpha);
    }
    rlEnd();
    rlSetTexture(0);
}
void duelFxDrawUltStage(int side, Rectangle well) {
    if (side < 0 || side >= DUEL_SIDES || !IsWindowReady()) return;
    Side *s = &g_side[side];
    const Band *b = &s->band;
    if (b->kind != CUTIN_ULT) return;
    float t = b->t, alpha = cutinUltStageAlpha(t);
    const CharArtTextures *tex = charArtTextures(s->character);
    const CharArtInfo *art = charArtInfo(s->character);
    if (alpha <= 0.003f || tex == NULL || art == NULL) return;
    Rectangle st = charArtUltStage(well);
    if (st.width <= 0.0f) return;
    int f = cutinUltStageFrame(t, art->ultFrames, tex->ultBust.id != 0);
    // a swap squashes the first frame drawn with it, whatever the frame rate
    bool squash = (f == 1 && s->ultShown == 0) || (f == CUTIN_ULT_FRAME_BUST && s->ultShown >= 0 && s->ultShown < f);
    s->ultShown = f;
    Vector2 c = { st.x + ULT_STAGE_FACE_X * st.width, st.y + ULT_STAGE_FACE_Y * st.height };
    // a wash of the well's paper behind him: the stack quiets behind the moment
    Color paper = zenFxWellPaper();
    DrawCircleGradient(c, st.width * 0.62f, ColorAlpha(paper, 0.92f * alpha), ColorAlpha(paper, 0.0f));
    if (g_fancy && t >= CUTIN_ULT_FRAME3) {
        Vector2 ec;
        float er;
        cutinUltEnso(st, &ec, &er);
        drawEnso(tex->trail, ec, er, (t - CUTIN_ULT_FRAME3) / CUTIN_ULT_ENSO_DRAW, 0.9f * alpha);
    }
    bool bust = f == CUTIN_ULT_FRAME_BUST;
    Texture2D pose = bust ? tex->ultBust : (f >= 0 ? tex->cutinUlt[f] : (Texture2D){ 0 });
    // inks in a touch small and grows into place round the face
    float grow = ULT_STAGE_ART_SCALE * (0.92f + 0.08f * easeOutCubic(t / CUTIN_ULT_SLIDE));
    Rectangle d = charArtUltImage(st, bust ? art->ultBustFace : art->ultFace, grow);
    if (squash) {   // standing on the image's bottom edge
        d.y += d.height * 0.03f;
        d.height *= 0.97f;
    }
    // the frames' swirls run past the well's sides: clip them to it
    BeginScissorMode((int)well.x, (int)well.y, (int)ceilf(well.width), (int)ceilf(well.height));
    charArtDrawFadedBust(pose, d, ColorAlpha(WHITE, alpha));
    EndScissorMode();
    if (bust && g_fancy) {   // the eyes light up, then breathe
        float lit = 0.55f + 0.45f * expf(-(t - CUTIN_ULT_EYES) * 7.0f);
        charArtDrawEyeGlow(s->character, d, lit * alpha);
    }
    float flash = cutinUltFlash(t, g_fancy);
    if (flash > 0.0f) DrawCircleGradient(c, st.width * 0.62f, ColorAlpha(WHITE, flash), ColorAlpha(WHITE, 0.0f));
}
static int slotKind(const Side *s) {
    if (otherBandUp(s)) return s->band.kind;
    return s->zenBand ? CUTIN_ZEN : CUTIN_NONE;
}
// W-480 (W-400's band bust): the Zen bust in a w x h band, the face 42 % down
// so the hat fits above it, sliding in from the outer edge and, once Zen has
// ended, out again; the bust's cut edge never shows above the band's bottom.
static Rectangle zenBandBust(const Side *s, Vector2 face, float w, float h, bool squash) {
    bool outerLeft = s->geom.outerLeft;
    // a tall, narrow band (a big screen with small blocks) fits the bust to its width
    float size = fminf(h * BAND_POSE_SCALE, w * 1.30f);
    float restCx = outerLeft ? w * 0.40f : w * 0.60f;
    float out = outerLeft ? -1.0f : 1.0f;            // towards the outer edge
    float travel = w * 0.42f + size * 0.5f + 8.0f;   // fully off the band
    float dx = out * (1.0f - easeOutCubic(s->zenT / CUTIN_ULT_SLIDE)) * travel;
    if (s->zenOut >= 0.0f) dx += out * easeInCubic(s->zenOut / CUTIN_ZEN_OUT) * travel;
    float y = fmaxf(h * 0.42f - face.y * size, h - size) + cutinZenBob(s->zenT, g_fancy);
    Rectangle r = { restCx - face.x * size + dx, y, size, size };
    if (squash) {   // a swap's one-frame squash, standing on the image's bottom edge
        r.y += size * 0.03f;
        r.height = size * 0.97f;
    }
    return r;
}
static void drawZenBand(Side *s, const CharArtTextures *tex, const CharArtInfo *art, float w, float h) {
    float t = s->zenT;
    bool hasBust = tex->ultBust.id != 0;
    int f = cutinZenBandFrame(t, art->ultFrames, hasBust);
    // the same squashes as the centre's, and one when the held pose comes back
    bool squash = (f == 1 && s->zenShown == 0) ||
                  (f == CUTIN_ULT_FRAME_BUST && s->zenShown >= 0 && s->zenShown < f) || s->zenBack;
    s->zenShown = f;
    s->zenBack = false;
    bool bust = f == CUTIN_ULT_FRAME_BUST;
    Vector2 face = bust ? art->ultBustFace : art->ultFace;
    if (g_fancy && t >= CUTIN_ULT_FRAME3) {
        // brushed on frame 3 with the centre's; it fades as the centre settles,
        // to a faint ring behind the held pose. Sized from the bust at rest, so
        // it slides out whole.
        Rectangle rest = zenBandBust(&(Side){ .geom = s->geom, .zenT = CUTIN_ULT_SLIDE, .zenOut = -1.0f },
                                     art->ultFace, w, h, false);
        Rectangle now = zenBandBust(s, art->ultFace, w, h, false);
        Vector2 c = { rest.x + art->ultFace.x * rest.width, rest.y + (art->ultFace.y - 0.03f) * rest.height };
        float r = fminf(h * 0.40f, fminf(fminf(c.y, h - c.y), fminf(c.x, w - c.x)) - 3.0f);
        c.x += now.x - rest.x;
        c.y += now.y - rest.y;
        float a = 0.9f - 0.6f * cutinUltSettle(fminf(t, CUTIN_ULT_LEN));
        drawEnso(tex->trail, c, fmaxf(r, 0.0f), (t - CUTIN_ULT_FRAME3) / CUTIN_ULT_ENSO_DRAW, a);
    }
    Texture2D pose = bust ? tex->ultBust : (f >= 0 ? tex->cutinUlt[f] : (Texture2D){ 0 });
    Rectangle d = zenBandBust(s, face, w, h, squash);
    if (pose.id != 0)
        DrawTexturePro(pose, (Rectangle){ 0, 0, (float)pose.width, (float)pose.height }, d, (Vector2){ 0, 0 }, 0.0f, WHITE);
    if (bust && g_fancy) {   // the eyes light up with the centre's, then breathe
        float flare = t < CUTIN_ULT_LEN ? 0.45f * expf(-(t - CUTIN_ULT_EYES) * 7.0f) : 0.0f;
        float breath = 0.15f * sinf(g_clock * 2.0f * (float)M_PI / 2.4f);   // in step with the well's eyes
        charArtDrawEyeGlow(s->character, d, fminf(1.0f, 0.55f + flare + breath));
    }
    float flash = cutinUltFlash(t, g_fancy);
    if (flash > 0.0f) DrawRectangle(0, 0, (int)w, (int)h, ColorAlpha(WHITE, flash));
}
void duelFxPrerender(const GameState *gs) {
    (void)gs;
    if (!IsWindowReady()) return;
    for (int i = 0; i < DUEL_SIDES; i++) {
        Side *s = &g_side[i];
        const Band *b = &s->band;
        // W-430: the ultimate plays on the well (duelFxDrawUltStage); W-480: and
        // in the side band, which holds it (drawZenBand)
        int kind = slotKind(s);
        if (kind == CUTIN_NONE || !s->geom.valid) continue;
        const CharArtTextures *tex = charArtTextures(s->character);
        const CharArtInfo *art = charArtInfo(s->character);
        if (tex == NULL || art == NULL) continue;
        int w = (int)s->geom.slot.width, h = (int)s->geom.slot.height;
        if (w <= 0 || h <= 0) continue;
        ensureTarget(s, w, h);
        if (s->rt.id == 0) continue;
        BeginTextureMode(s->rt);
        ClearBackground(BLANK);
        DrawRectangleGradientV(0, 0, w, h, bandColor(s->character, true), bandColor(s->character, false));
        if (kind == CUTIN_ZEN) {
            // the speed lines rush in with the activation, then still to the held pose
            if (g_fancy && s->zenT < CUTIN_ULT_LEN) drawSpeedLines(s->character, (float)w, (float)h, s->zenT, s->geom.outerLeft);
            drawZenBand(s, tex, art, (float)w, (float)h);
            EndTextureMode();
            continue;
        }
        if (g_fancy) drawSpeedLines(s->character, (float)w, (float)h, b->t, s->geom.outerLeft);
        Pose p = bandPose(b, (float)w, (float)h, s->geom.outerLeft);
        // W-430: while its ultimate lasts, a band shows the ultimate's face
        bool masked = sideMasked(s) && tex->ultBust.id != 0;
        Texture2D pose = masked ? tex->ultBust : (b->kind == CUTIN_ATTACK ? tex->cutinAttack : tex->cutinHurt);
        Vector2 faceAt = masked ? art->ultBustFace : art->face;
        if (pose.id != 0) {
            Rectangle dst = { p.dest.x + p.dest.width / 2, p.dest.y + p.dest.height / 2, p.dest.width, p.dest.height };
            DrawTexturePro(pose, (Rectangle){ 0, 0, (float)pose.width, (float)pose.height }, dst,
                           (Vector2){ p.dest.width / 2, p.dest.height / 2 }, p.rotation, WHITE);
        }
        // a glint on the book while the volley leaves
        if (b->kind == CUTIN_ATTACK && !masked && g_fancy && tex->sparkle.id != 0 && b->t > 0.30f && b->t < CUTIN_ATTACK_CLOSE) {
            float tw = 0.5f + 0.5f * sinf(b->t * 18.0f);
            float sz = h * 0.16f * (0.7f + 0.3f * tw);
            Vector2 c = { p.dest.x + art->launch.x * p.dest.width, p.dest.y + (art->launch.y - 0.08f) * p.dest.height };
            DrawTexturePro(tex->sparkle, (Rectangle){ 0, 0, (float)tex->sparkle.width, (float)tex->sparkle.height },
                           (Rectangle){ c.x, c.y, sz, sz }, (Vector2){ sz / 2, sz / 2 }, b->t * 90.0f, ColorAlpha(WHITE, 0.6f + 0.4f * tw));
        }
        if (b->kind == CUTIN_HURT && tex->impact.id != 0) {
            // three stars over the face, 50 ms apart: 0.3 -> 1.0, +60 degrees, fading out
            static const float off[3][2] = { { -0.17f, -0.13f }, { 0.10f, -0.03f }, { -0.30f, 0.13f } };
            Vector2 face = { p.dest.x + faceAt.x * p.dest.width, p.dest.y + faceAt.y * p.dest.height };
            for (int k = 0; k < 3; k++) {
                float st = b->t - (0.08f + 0.05f * k);
                const float life = 0.30f;
                if (st < 0.0f || st > life) continue;
                float u = st / life;
                float sc = 0.3f + 0.7f * easeOutCubic(u * 2.0f);
                float sz = h * 0.30f * sc * (k == 2 ? 0.75f : 1.0f);
                float a = u < 0.5f ? 1.0f : 1.0f - (u - 0.5f) / 0.5f;
                Vector2 c = { face.x + off[k][0] * p.dest.width, face.y + off[k][1] * p.dest.height };
                DrawTexturePro(tex->impact, (Rectangle){ 0, 0, (float)tex->impact.width, (float)tex->impact.height },
                               (Rectangle){ c.x, c.y, sz, sz }, (Vector2){ sz / 2, sz / 2 }, 60.0f * u, ColorAlpha(WHITE, a));
            }
        }
        if (p.flash > 0.0f) DrawRectangle(0, 0, w, h, ColorAlpha(WHITE, p.flash));
        EndTextureMode();
    }
}
// Draws the band texture through the band's parallelogram (UVs follow the
// positions, so the wipe reveals the band instead of squeezing it).
static void drawBandQuad(const Side *s, const Vector2 c[4]) {
    Rectangle r = s->geom.slot;
    rlSetTexture(s->rt.texture.id);
    rlBegin(RL_QUADS);
    rlColor4ub(255, 255, 255, 255);
    // raylib's quad order: top-left, bottom-left, bottom-right, top-right
    const int order[4] = { 0, 3, 2, 1 };
    for (int k = 0; k < 4; k++) {
        Vector2 v = c[order[k]];
        // a render texture is stored bottom-up
        rlTexCoord2f((v.x - r.x) / r.width, 1.0f - (v.y - r.y) / r.height);
        rlVertex2f(v.x, v.y);
    }
    rlEnd();
    rlSetTexture(0);
}
static void drawProjectiles(void) {
    for (int i = 0; i < MAX_PROJECTILES; i++) {
        const Projectile *p = &g_proj[i];
        if (!p->active || p->n < 2 || p->t < 0.0f) continue;
        const CharArtTextures *tex = charArtTextures(p->character);
        if (tex == NULL || tex->projectile.id == 0) continue;
        float u = p->t / p->flight, angle;
        Vector2 pos = pieceAt(p, u, &angle);
        float size = p->size * volleyPieceScale(pos.y, p->cruise, p->size);
        if (g_fancy && tex->trail.id != 0) {
            float len = size * 2.6f, th = size * 0.42f;
            DrawTexturePro(tex->trail, (Rectangle){ 0, 0, (float)tex->trail.width, (float)tex->trail.height },
                           (Rectangle){ pos.x, pos.y, len, th }, (Vector2){ len, th / 2 }, angle * RAD2DEG,
                           ColorAlpha(WHITE, 0.85f * (1.0f - 0.6f * u)));
        }
        // it shrinks into the lantern over the last fifth of its flight
        float sc = u > 0.8f ? 1.0f - 0.45f * (u - 0.8f) / 0.2f : 1.0f;
        float w = size * sc, h = w * tex->projectile.height / (float)tex->projectile.width;
        DrawTexturePro(tex->projectile, (Rectangle){ 0, 0, (float)tex->projectile.width, (float)tex->projectile.height },
                       (Rectangle){ pos.x, pos.y, w, h }, (Vector2){ w / 2, h / 2 }, 540.0f * u, WHITE);
    }
}
static void drawImpacts(void) {
    for (int i = 0; i < MAX_IMPACTS; i++) {
        const Impact *m = &g_impact[i];
        if (!m->active) continue;
        const CharArtTextures *tex = charArtTextures(m->character);
        if (tex == NULL || tex->sparkle.id == 0) continue;
        float u = m->t / IMPACT_LIFE;
        float sz = m->size * (0.4f + 0.8f * easeOutCubic(u * 1.6f));
        float a = u < 0.4f ? 1.0f : 1.0f - (u - 0.4f) / 0.6f;
        DrawTexturePro(tex->sparkle, (Rectangle){ 0, 0, (float)tex->sparkle.width, (float)tex->sparkle.height },
                       (Rectangle){ m->pos.x, m->pos.y, sz, sz }, (Vector2){ sz / 2, sz / 2 }, 45.0f * u,
                       ColorAlpha(WHITE, a));
    }
}
void duelFxDrawBands(const GameState *gs) {
    (void)gs;
    if (!IsWindowReady()) return;
    for (int i = 0; i < DUEL_SIDES; i++) {
        const Side *s = &g_side[i];
        int kind = slotKind(s);
        if (kind == CUTIN_NONE || !s->geom.valid || s->rt.id == 0) continue;
        if (charArtTextures(s->character) == NULL) continue;
        float open;
        if (kind == CUTIN_ZEN) {   // W-480: wipes open with the activation, shut when Zen ends
            open = easeOutCubic(s->zenT / CUTIN_ULT_OPEN);
            if (s->zenOut >= 0.0f) open = fminf(open, 1.0f - easeInCubic(s->zenOut / CUTIN_ZEN_OUT));
        } else {
            // over the held Zen band the slot stays open; the held pose cuts back at its close
            open = zenHeld(s) ? 1.0f : bandOpenFrac(&s->band);
        }
        if (open <= 0.001f) continue;
        Vector2 c[4];
        cutinBandShape(s->geom.slot, s->geom.outerLeft, open, c);
        drawBandQuad(s, c);
        for (int k = 0; k < 4; k++) DrawLineEx(c[k], c[(k + 1) % 4], 3.0f, WHITE);
    }
    drawProjectiles();
    drawImpacts();
}
void duelFxDrawResults(const GameState *gs) {
    if (!IsWindowReady() || gs == NULL || gs->menuState == NULL) return;
    const Side *s = &g_side[0];
    if (gs->menuState->whichMenu != gamingMenu || !resultsCardVisible(gs) || !charArtHasSprites(s->character)) return;
    if (gs->botState != NULL) return;   // W-391 (D3): vs bot the pose stands in the well instead
    Rectangle box = resultsFigureBox(gs);
    if (box.height <= 0) return;
    if (botSeriesActive(gs)) {  // W-370: never under the centred series card, strip or buttons
        Rectangle card = botSeriesCardRect(gs), btn = resultsButtonRect(gs, 1);
        Rectangle all = { card.x, card.y, card.width, btn.y + btn.height - card.y };
        if (CheckCollisionRecs(box, all)) return;
    }
    float in = fminf(1.0f, (gs->resultsAge - RESULTS_DELAY) / 0.18f);
    float ease = 1.0f - (1.0f - in) * (1.0f - in);
    box.y += (1.0f - ease) * 16.0f;
    charArtDrawFull(s->character, s->face, box, ColorAlpha(WHITE, ease));
}
void duelFxUnload(void) {
    for (int i = 0; i < DUEL_SIDES; i++) {
        if (g_side[i].rt.id != 0) UnloadRenderTexture(g_side[i].rt);
        g_side[i].rt = (RenderTexture2D){ 0 };
    }
    charArtUnloadAll();
}
int duelFxFace(int side) { return side >= 0 && side < DUEL_SIDES ? g_side[side].face : EXPR_NEUTRAL; }
int duelFxBandKind(int side) { return side >= 0 && side < DUEL_SIDES ? g_side[side].band.kind : CUTIN_NONE; }
float duelFxBandTime(int side) { return side >= 0 && side < DUEL_SIDES ? g_side[side].band.t : 0.0f; }
int duelFxCharacter(int side) { return side >= 0 && side < DUEL_SIDES ? g_side[side].character : 0; }
bool duelFxHurtPending(int side) { return side >= 0 && side < DUEL_SIDES && g_side[side].hurtPending; }
int duelFxVolleyTarget(int side) { return side >= 0 && side < DUEL_SIDES ? g_side[side].volleyTarget : -1; }
int duelFxUltStarts(int side) { return side >= 0 && side < DUEL_SIDES ? g_side[side].ultStarts : 0; }
bool duelFxZenBand(int side) { return side >= 0 && side < DUEL_SIDES && g_side[side].zenBand; }
float duelFxZenBandTime(int side) { return duelFxZenBand(side) ? g_side[side].zenT : 0.0f; }
int duelFxZenBandFrame(int side) {
    if (!duelFxZenBand(side)) return -1;
    const Side *s = &g_side[side];
    const CharArtInfo *a = charArtInfo(s->character);
    return a != NULL ? cutinZenBandFrame(s->zenT, a->ultFrames, charArtHasUltBust(s->character)) : -1;
}
int duelFxSlotKind(int side) { return side >= 0 && side < DUEL_SIDES ? slotKind(&g_side[side]) : CUTIN_NONE; }
int duelFxProjectiles(void) {
    int n = 0;
    for (int i = 0; i < MAX_PROJECTILES; i++) n += g_proj[i].active;
    return n;
}
int duelFxImpacts(void) {
    int n = 0;
    for (int i = 0; i < MAX_IMPACTS; i++) n += g_impact[i].active;
    return n;
}
int duelFxProjectilePath(Vector2 *out, int maxOut) {
    for (int i = 0; i < MAX_PROJECTILES; i++) {
        const Projectile *p = &g_proj[i];
        if (!p->active) continue;
        int n = p->n < maxOut ? p->n : maxOut;
        memcpy(out, p->pts, sizeof(Vector2) * (size_t)n);
        return n;
    }
    return 0;
}
