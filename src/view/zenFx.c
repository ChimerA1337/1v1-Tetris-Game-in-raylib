// W-300: Jiawei's Zen on screen. See include/view/zenFx.h and SPEC section 9.
// Festival Night turns to sumi-e: washi paper for the world, ink for his
// board, jade and lantern gold for the light. Everything here is presentation:
// it reads the model (and the opponent's state packets) and never changes it.
// It keeps its own random stream so it never moves the game's rand().
#include "view/zenFx.h"
#include "rlgl.h"
#include "model/gameState.h"
#include "model/board.h"
#include "model/abilities.h"
#include "model/tetorisuLogic.h"
#include "model/lineSends.h"
#include "model/minos.h"
#include "view/block.h"
#include "view/theme.h"
#include "view/ui.h"
#include "view/fonts.h"
#include "view/stats.h"
#include "view/menu.h"
#include "view/particles.h"
#include "view/meters.h"
#include "view/zenInk.h"
#include "view/duelFx.h"
#include "view/charArt.h"
#include "shared/settings.h"
#include "shared/audio.h"
#include "shared/definitions.h"
#include "shared/characters.h"
#include "net/network.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

#define ZEN_SNAP_W 16
#define ZEN_SNAP_H 32
#define ZEN_MAX_FRAGS 900
#define ZEN_MAX_DROPS 160
#define ZEN_MAX_BLOTS 18
#define THROW_TIME 0.17f       // a banked row's fall to the zen lines
#define THROW_STAGGER 0.035f
#define POP_TIME 0.55f         // the board's pop forward on activation
#define POP_SCALE 0.085f
#define TOTAL_TIME 2.1f        // the release total stays this long
#define PAPER_WELL ((Color){ 0xFB, 0xF8, 0xF1, 0xFF })
#define SEAL_SLAM 0.15f        // W-312 ink: the 静 seal's slam, then it holds
#define SEAL_HOLD 0.70f        // and fades from here
#define SEAL_FADE 0.50f        // to the watermark under the stack
#define SEAL_WATERMARK 0.15f
// W-315 ink, the release's end: the burst, then the 静 seal (a touch bigger,
// turned the other way), then the hanko 0.2 s after the seal lands, then
// both fade out by 1.45 s.
#define END_SEAL_AT 0.12f
#define END_SEAL_SCALE 1.6f
#define END_HANKO_AT (END_SEAL_AT + SEAL_SLAM + 0.2f)
#define HANKO_SLAM 0.12f
#define END_FADE_FROM 1.1f
#define END_FADE_TO 1.45f
#define SEAL_TEX 192
#define HANKO_TEX_W 288
#define HANKO_TEX_H 176
#define FRAG_LIFE_MAX 0.6f     // W-311: every fragment and droplet is gone in 600 ms
#define FRAG_FLOOR_PAD 4.0f    // the splash box ends just under the board
#define FRAG_SIDE_PAD 2.0f     // and 2 px left of the board (the hold sits 3 px off it)

// W-311: where a side's fragments may fly. The board (buffer rows included)
// out to its frame, plus the meters' column beside it (the gutter, from under
// the hold down), clipped at the screen's centre line and the other board.
typedef struct {
    Rectangle box;             // the board, padded
    float gutterX, gutterTop;  // the gutter's left edge and its top
    bool valid;
} ZenBounds;
typedef struct {
    float y0, y1;              // screen y of the row's top, from and to
    float age, delay;
    int cols;
    Color colors[ZEN_FX_COLS];
    bool landed;
} ZenThrow;
typedef struct {
    bool present, remote, active, tier;
    int character;
    Rectangle rect;            // the board, screen space (unpopped)
    float bs;
    int cols, rows;
    float ink;                 // eased 0..1
    float activeAge;           // since this Zen began
    float popAge;              // since the pop began (< 0: none)
    float tierAge;             // since the 8-line tier was reached
    int lines, shown;          // banked / shown on the counter (throws land first)
    float counterPop;          // since the counter last went up
    float frac;                // time left, 1..0
    float timerAlpha;
    int bankSerial, releaseSerial;
    bool seeded;
    ZenThrow throws[ZEN_FX_ROWS];
    int throwCount;
    ZenBounds bounds;
    bool sealed;               // ink: the 静 seal has landed (its watermark shows)
    float sealAt;              // W-400: when its slam starts (activeAge), so it lands on the cut-in's beat
    bool painting;             // W-430: its ultimate's face shows on the well (the seal goes on its corner)
    float releaseAge;          // since the last release (large: none)
    int releaseLines, releaseSent;
    float flash;               // the release's white flash, 1..0
    bool snapValid;
    int snapW, snapH;
    bool snapOcc[ZEN_SNAP_W * ZEN_SNAP_H];
    Color snapCol[ZEN_SNAP_W * ZEN_SNAP_H];
} ZenSide;
// Classic: tumbling cells and round droplets. Ink (W-312): sumi splashes,
// drips, torn washi scraps and jade flecks, blended (W-315) half and half
// with Classic's cells.
typedef enum { FRAG_CELL, FRAG_DROP, FRAG_SPLAT, FRAG_DRIP, FRAG_SCRAP, FRAG_FLECK } ZenFragKind;
typedef struct {
    float x, y, vx, vy, rot, vr, flip, vflip, size, age, life;
    float ext;                 // half the drawn extent, rotation included
    Color color;
    unsigned char kind, side;
    unsigned seed;             // a splash's or a scrap's own shape
} ZenFrag;
typedef struct { float x, y, r, vx, vy, phase; } ZenBlot;

static ZenSide g_side[ZENFX_SIDES];
static ZenFrag g_frags[ZEN_MAX_FRAGS];
static int g_fragCount = 0;
static ZenBlot g_blots[ZEN_MAX_BLOTS];
static bool g_blotsSeeded = false;
static float g_paper = 0.0f, g_paperTier = 0.0f;
static float g_time = 0.0f;
static bool g_particles = true, g_shake = true;
static bool g_ink = false;     // W-312: Settings ZenStyle is Ink
static Texture2D g_sealTex, g_hankoTex;
static bool g_inkTexTried = false, g_sealHasGlyph = false;
static float g_particleScale = 1.0f;
static Settings *g_settings = NULL;
static int g_inBoard = -1;     // side whose pop matrix is pushed
static bool g_reentry = false;
static unsigned g_rng = 0x2F6E2B1u;

static float frand(void) {
    g_rng = g_rng * 1664525u + 1013904223u;
    return (float)((g_rng >> 8) & 0xFFFFFF) / 16777216.0f;
}
static float frange(float a, float b) { return a + (b - a) * frand(); }
static float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
static Color mixc(Color a, Color b, float t) {
    t = clampf(t, 0.0f, 1.0f);
    return (Color){ (unsigned char)(a.r + (b.r - a.r) * t), (unsigned char)(a.g + (b.g - a.g) * t),
                    (unsigned char)(a.b + (b.b - a.b) * t), (unsigned char)(a.a + (b.a - a.a) * t) };
}
static bool sameRgb(Color a, Color b) { return a.r == b.r && a.g == b.g && a.b == b.b; }
static bool isZenRowColor(Color c) { return c.a == 255 && sameRgb(c, THEME_ZEN_ROW); }

void zenFxReset(void) {
    memset(g_side, 0, sizeof(g_side));
    for (int i = 0; i < ZENFX_SIDES; i++) { g_side[i].popAge = -1; g_side[i].releaseAge = 99; g_side[i].tierAge = 99; }
    g_fragCount = 0;
    g_paper = g_paperTier = 0;
}

// ---- what each side is doing --------------------------------------------
typedef struct {
    bool present, remote, active, tier;
    int character, lines, bankSerial, releaseSerial, releaseLines, releaseSent;
    float frac;
    Board *board;
    GameState *gs;             // NULL for the online opponent
} ZenInput;
static bool readSide(GameState *gs, int side, ZenInput *in) {
    memset(in, 0, sizeof(*in));
    if (gs == NULL || gs->boards == NULL) return false;
    if (side == 0) {
        in->gs = gs;
        in->board = gs->boards->leftBoard;
    } else {
        int menu = gs->menuState != NULL ? (int)gs->menuState->whichMenu : -1;
        if (menu == gamingMenu && gs->botState != NULL) {
            in->gs = gs->botState;
            in->board = gs->botState->boards->leftBoard;
        } else if (menu == multiplayerMenu) {
            in->remote = true;
            in->board = gs->boards->rightBoard;
            in->active = gs->remoteZenActive;
            in->lines = gs->remoteZenLines;
            in->frac = gs->remoteZenFrac;
            in->tier = in->active && in->lines >= ZEN_TIER_LINES;
            in->character = gs->menuState->mpCharMenu != NULL ? gs->menuState->mpCharMenu->peerChar : 0;
            in->present = true;
            return true;
        } else {
            return false;
        }
    }
    GameState *g = in->gs;
    in->present = true;
    in->active = g->zoneActive;
    in->lines = g->zoneActive ? g->zoneLines : 0;
    in->frac = zenTimeFraction(g);
    in->tier = zenIntensified(g);
    in->character = g->characterId;
    in->bankSerial = g->zenBankSerial;
    in->releaseSerial = g->zenReleaseSerial;
    in->releaseLines = g->zenReleaseLines;
    in->releaseSent = g->zenReleaseSent;
    return true;
}

// Keeps a fragment in its side's splash box: it glances off the walls and the
// ceiling and comes to rest on the floor (just under the board).
static void containFrag(ZenFrag *f) {
    const ZenBounds *b = &g_side[f->side].bounds;
    if (!b->valid) return;
    float x0 = b->box.x, x1 = b->box.x + b->box.width;
    float y0 = b->box.y, y1 = b->box.y + b->box.height;
    if (f->y - f->ext >= b->gutterTop && b->gutterX < x0) x0 = b->gutterX;
    float e = f->ext;
    float lo = x0 + e, hi = x1 - e;
    if (lo > hi) lo = hi = (x0 + x1) / 2;
    if (f->x < lo) { f->x = lo; f->vx = fabsf(f->vx) * 0.35f; }
    if (f->x > hi) { f->x = hi; f->vx = -fabsf(f->vx) * 0.35f; }
    float top = y0 + e, floor = y1 - e;
    if (top > floor) top = floor = (y0 + y1) / 2;
    if (f->y < top) { f->y = top; f->vy = fabsf(f->vy) * 0.3f; }
    if (f->y > floor) {
        f->y = floor;
        f->vy = -fabsf(f->vy) * 0.2f;
        f->vx *= 0.6f;
        f->vr *= 0.5f;
    }
}
static ZenFrag *newFrag(int side, ZenFragKind kind) {
    if (g_fragCount >= ZEN_MAX_FRAGS) return NULL;
    ZenFrag *f = &g_frags[g_fragCount++];
    memset(f, 0, sizeof(*f));
    f->side = (unsigned char)side;
    f->kind = (unsigned char)kind;
    return f;
}
static void spawnDroplets(int side, float x, float y, float w, int n, float speed) {
    if (!g_particles) return;
    n = (int)(n * g_particleScale);
    for (int i = 0; i < n && g_fragCount < ZEN_MAX_FRAGS; i++) {
        ZenFrag *f = newFrag(side, g_ink ? FRAG_DRIP : FRAG_DROP);
        f->x = x + frand() * w;
        f->y = y;
        float a = frange(-2.9f, -0.25f);
        float v = frange(0.35f, 1.0f) * speed;
        f->vx = cosf(a) * v;
        f->vy = sinf(a) * v;
        f->rot = 0; f->vr = 0; f->flip = 0; f->vflip = 0;
        f->size = frange(1.5f, 4.0f);
        f->ext = f->kind == FRAG_DRIP ? f->size * ZEN_DRIP_EXTENT : f->size;
        f->age = 0;
        f->life = frange(0.35f, FRAG_LIFE_MAX);
        f->color = THEME_SUMI;
        containFrag(f);
    }
}
// The release: every cell of the board bursts outward as a tumbling fragment,
// inside its own board (W-311: never over the next queue or the other side).
// One of Classic's tumbling cubes from cell (x, y), in its true colour (zen
// lines as paper, jade and gold, garbage as slate).
static void initCube(ZenFrag *f, const ZenSide *s, int x, int y, float cx, float cy) {
    f->x = s->rect.x + (x + 0.5f) * s->bs;
    f->y = s->rect.y + (y + 0.5f) * s->bs;
    float dx = f->x - cx, dy = f->y - cy;
    float d = sqrtf(dx * dx + dy * dy) + 1.0f;
    float sp = frange(150.0f, 420.0f) * (s->tier ? 1.15f : 1.0f);
    f->vx = dx / d * sp + frange(-50, 50);
    f->vy = dy / d * sp - frange(80.0f, 260.0f);
    f->rot = frange(0, 360);
    f->vr = frange(-540, 540);
    f->flip = frange(0, 6.28f);
    f->vflip = frange(-9, 9);
    f->size = s->bs * frange(0.7f, 1.05f);
    f->ext = f->size * 0.72f;
    f->age = 0;
    f->life = frange(0.42f, FRAG_LIFE_MAX);
    Color c = s->snapCol[y * ZEN_SNAP_W + x];
    // zen lines burst as paper and jade; pieces show their true colour again
    if (isZenRowColor(c)) c = frand() < 0.5f ? THEME_PAPER : (frand() < 0.5f ? THEME_JADE : THEME_GOLD);
    else if (isGarbageColor(c)) c = THEME_GARBAGE;
    f->color = c;
    containFrag(f);
}
static void spawnShatter(int side) {
    ZenSide *s = &g_side[side];
    if (!s->snapValid || !g_particles) return;
    float cx = s->rect.x + s->rect.width / 2, cy = s->rect.y + s->rect.height * 0.62f;
    float keep = clampf(g_particleScale, 0.15f, 1.5f);
    for (int y = 0; y < s->snapH; y++)
        for (int x = 0; x < s->snapW; x++) {
            int i = y * ZEN_SNAP_W + x;
            if (!s->snapOcc[i]) continue;
            if (frand() > keep) continue;
            ZenFrag *f = newFrag(side, FRAG_CELL);
            if (f == NULL) return;
            initCube(f, s, x, y, cx, cy);
        }
}

// One ink, paper or jade fragment from cell (x, y), of the given kind.
static void initInk(ZenFrag *f, const ZenSide *s, int x, int y, float cx, float cy) {
    float boost = s->tier ? 1.15f : 1.0f;
    float px = s->rect.x + (x + 0.5f) * s->bs, py = s->rect.y + (y + 0.5f) * s->bs;
    float dx = px - cx, dy = py - cy;
    float d = sqrtf(dx * dx + dy * dy) + 1.0f;
    f->x = px + frange(-0.25f, 0.25f) * s->bs;
    f->y = py + frange(-0.25f, 0.25f) * s->bs;
    f->seed = (unsigned)(frand() * 4294967040.0f);
    f->age = 0;
    f->color = THEME_SUMI;
    float sp;
    switch (f->kind) {
    case FRAG_SPLAT:
        sp = frange(70.0f, 220.0f) * boost;
        f->vx = dx / d * sp + frange(-40, 40);
        f->vy = dy / d * sp - frange(60.0f, 200.0f);
        f->size = s->bs * frange(0.34f, 0.5f);
        f->ext = f->size * ZEN_SPLAT_EXTENT;
        f->life = frange(0.45f, FRAG_LIFE_MAX);
        break;
    case FRAG_DRIP:
        sp = frange(140.0f, 360.0f) * boost;
        f->vx = dx / d * sp + frange(-60, 60);
        f->vy = dy / d * sp - frange(100.0f, 280.0f);
        f->size = s->bs * frange(0.09f, 0.15f);
        f->ext = f->size * ZEN_DRIP_EXTENT;
        f->life = frange(0.35f, FRAG_LIFE_MAX);
        break;
    case FRAG_SCRAP:
        sp = frange(90.0f, 260.0f) * boost;
        f->vx = dx / d * sp + frange(-60, 60);
        f->vy = dy / d * sp - frange(160.0f, 320.0f);
        f->rot = frange(0, 360);
        f->vr = frange(-420, 420);
        f->flip = frange(0, 6.28f);
        f->vflip = frange(-13, 13);
        f->size = s->bs * frange(0.34f, 0.52f);
        f->ext = f->size * ZEN_SCRAP_EXTENT;
        f->life = frange(0.48f, FRAG_LIFE_MAX);
        break;
    default:   // FRAG_FLECK
        sp = frange(120.0f, 340.0f) * boost;
        f->vx = dx / d * sp + frange(-70, 70);
        f->vy = dy / d * sp - frange(120.0f, 300.0f);
        f->rot = frange(0, 90);
        f->vr = frange(-500, 500);
        f->size = frange(2.2f, 3.6f) * (s->bs / 30.0f + 0.3f);
        f->ext = f->size * ZEN_FLECK_EXTENT;
        f->life = frange(0.3f, 0.55f);
        f->color = s->tier && frand() < 0.3f ? THEME_GOLD : THEME_JADE;
        break;
    }
    containFrag(f);
}
// W-312 / W-315 ink, blended: exactly half of what flies is Classic's cubes
// in their true colours, the other half ink, washi and jade. The kept cells
// are shuffled and half of them burst as cubes, so the two mix through the
// whole stack. The other cells give one ink fragment each: a piece cell a
// sumi splash or a drip, a zen line's cell mostly torn washi, some ink, a
// few jade flecks. With an odd count the middle cell bursts as both, so the
// split is exact.
static void spawnInkRelease(int side) {
    ZenSide *s = &g_side[side];
    if (!s->snapValid || !g_particles) return;
    float cx = s->rect.x + s->rect.width / 2, cy = s->rect.y + s->rect.height * 0.62f;
    float keep = clampf(g_particleScale, 0.15f, 1.5f);
    static int cells[ZEN_SNAP_W * ZEN_SNAP_H];
    int n = 0;
    for (int y = 0; y < s->snapH; y++)
        for (int x = 0; x < s->snapW; x++) {
            if (!s->snapOcc[y * ZEN_SNAP_W + x]) continue;
            if (frand() > keep) continue;
            cells[n++] = y * ZEN_SNAP_W + x;
        }
    for (int i = n - 1; i > 0; i--) {   // shuffle (the effect stream only)
        int j = (int)(frand() * (i + 1));
        if (j > i) j = i;
        int t = cells[i]; cells[i] = cells[j]; cells[j] = t;
    }
    int room = ZEN_MAX_FRAGS - g_fragCount;
    int inks = n / 2;
    if (2 * inks > room) inks = room / 2;
    int cubes = inks;
    if (n % 2 == 1 && 2 * inks + 2 <= room && inks == n / 2) { inks++; cubes++; }   // the middle cell gives both
    for (int k = 0; k < cubes; k++) {
        int c = cells[k % n];
        ZenFrag *f = newFrag(side, FRAG_CELL);
        if (f == NULL) return;
        initCube(f, s, c % ZEN_SNAP_W, c / ZEN_SNAP_W, cx, cy);
    }
    for (int k = 0; k < inks; k++) {
        int c = cells[n - 1 - k];
        bool zenRow = isZenRowColor(s->snapCol[c]);
        float u = frand();
        ZenFragKind kind;
        if (zenRow) kind = u < 0.68f ? FRAG_SCRAP : (u < 0.86f ? FRAG_SPLAT : FRAG_FLECK);
        else kind = u < 0.6f ? FRAG_SPLAT : (u < 0.85f ? FRAG_DRIP : FRAG_FLECK);
        ZenFrag *f = newFrag(side, kind);
        if (f == NULL) return;
        initInk(f, s, c % ZEN_SNAP_W, c / ZEN_SNAP_W, cx, cy);
    }
}
static void setGeometry(int idx, const ZenInput *in) {
    ZenSide *s = &g_side[idx];
    if (!in->present) return;
    Board *b = in->board;
    float bs = g_settings != NULL ? (float)g_settings->BlockSize : 30.0f;
    s->bs = bs;
    s->cols = b->xBlocks;
    s->rows = b->yBlocks;
    s->rect = (Rectangle){ (float)b->startX, (float)b->startY, b->xBlocks * bs, b->yBlocks * bs };
}
// W-311: the splash box (see ZenBounds). The gutter is the meters' column on
// the board's left, below the hold; the next queue sits on its right, 1 px off.
static void computeBounds(int idx, bool present, const bool *presentAll) {
    ZenSide *s = &g_side[idx];
    if (!present) return;
    Rectangle r = s->rect;
    float x0 = r.x - FRAG_SIDE_PAD, x1 = r.x + r.width;   // the next queue starts 1 px past the board
    float y0 = r.y, y1 = r.y + r.height + FRAG_FLOOR_PAD;
    float gx = r.x - METER_COLUMN_W;
    float gTop = r.y - 2.0f * (float)OUTLINE_THICKNESS + 3.0f * s->bs + 4.0f;   // the hold's bottom
    float W = g_settings != NULL && g_settings->ScreenWidth > 0 ? (float)g_settings->ScreenWidth : 1600.0f;
    float mid = W / 2.0f;
    bool leftHalf = r.x + r.width / 2.0f < mid;
    if (leftHalf) {
        if (x1 > mid) x1 = mid;
    } else {
        if (x0 < mid) x0 = mid;
        if (gx < mid) gx = mid;
    }
    for (int j = 0; j < ZENFX_SIDES; j++) {
        if (j == idx || !presentAll[j]) continue;
        Rectangle o = g_side[j].rect;
        if (o.x >= r.x + r.width / 2.0f) {
            if (x1 > o.x - 1.0f) x1 = o.x - 1.0f;
        } else {
            if (x0 < o.x + o.width + 1.0f) x0 = o.x + o.width + 1.0f;
            if (gx < o.x + o.width + 1.0f) gx = o.x + o.width + 1.0f;
        }
    }
    if (x1 < x0) x1 = x0;
    if (gx < 0) gx = 0;
    s->bounds = (ZenBounds){ { x0, y0, x1 - x0, y1 - y0 }, gx, gTop, true };
}
static bool hasPainting(int idx);
static void onSideFrame(int idx, const ZenInput *in) {
    ZenSide *s = &g_side[idx];
    if (!in->present) {
        s->present = false;
        s->active = false;
        return;
    }
    Board *b = in->board;
    float bs = s->bs;
    s->present = true;
    s->remote = in->remote;
    s->character = in->character;
    if (!s->seeded) {
        s->seeded = true;
        s->bankSerial = in->bankSerial;
        s->releaseSerial = in->releaseSerial;
        s->active = in->active;
        s->lines = s->shown = in->lines;
        s->ink = in->active ? 1.0f : 0.0f;
        s->painting = hasPainting(idx);
        s->popAge = -1;
        s->releaseAge = 99;
        s->tierAge = 99;
    }
    // Zen begins
    if (in->active && !s->active) {
        s->activeAge = 0;
        s->popAge = 0;
        s->lines = s->shown = 0;
        s->throwCount = 0;
        s->tier = false;
        s->tierAge = 99;
        s->releaseAge = 99;
        s->sealed = false;
        // W-400: with his ultimate cut-in up, the seal lands on its frame-3 beat
        // (duelFxFrame runs first, so the band has already started this frame)
        float hitIn = duelFxUltSealIn(idx);
        s->sealAt = hitIn > SEAL_SLAM ? hitIn - SEAL_SLAM : 0.0f;
        s->painting = hasPainting(idx);
        if (g_particles)   // ink flicks off the board as it turns
            for (int k = 0; k < 6; k++)
                spawnDroplets(idx, s->rect.x, s->rect.y + s->rect.height * frange(0.25f, 0.95f), s->rect.width, 4, 300.0f);
    }
    // rows banked (local and bot: the throw knows the rows)
    if (!in->remote && in->bankSerial != s->bankSerial) {
        s->bankSerial = in->bankSerial;
        GameState *g = in->gs;
        int n = g->zenBankCount < ZEN_FX_ROWS ? g->zenBankCount : ZEN_FX_ROWS;
        int L = g->zoneLines;
        for (int i = 0; i < n; i++) {
            if (s->throwCount >= ZEN_FX_ROWS) {   // the oldest lands at once
                memmove(&s->throws[0], &s->throws[1], sizeof(ZenThrow) * (ZEN_FX_ROWS - 1));
                s->throwCount--;
                if (s->shown < s->lines) s->shown++;
            }
            ZenThrow *t = &s->throws[s->throwCount++];
            int dst = s->rows - L + n - 1 - i;
            t->y0 = s->rect.y + g->zenBankRows[i] * bs;
            t->y1 = s->rect.y + dst * bs;
            t->age = 0;
            t->delay = i * THROW_STAGGER;
            t->cols = s->cols < ZEN_FX_COLS ? s->cols : ZEN_FX_COLS;
            for (int x = 0; x < t->cols; x++) t->colors[x] = g->zenBankColors[i][x];
            t->landed = false;
        }
    }
    if (in->active) {
        if (in->remote && in->lines > s->lines) { s->shown = in->lines; s->counterPop = 0; }
        s->lines = in->lines;
        int flying = 0;
        for (int i = 0; i < s->throwCount; i++) if (!s->throws[i].landed) flying++;
        if (s->shown > s->lines) s->shown = s->lines;
        if (s->shown < s->lines - flying) s->shown = s->lines - flying;
        if (in->tier && !s->tier) {
            s->tierAge = 0;
            if (g_particles) spawnDroplets(idx, s->rect.x - 20, s->rect.y + (s->rows - in->lines) * bs, s->rect.width + 40, 40, 520.0f);
        }
        s->tier = in->tier;
        s->frac = in->frac;
        // the board as it stands, for the release's fragments
        s->snapW = s->cols < ZEN_SNAP_W ? s->cols : ZEN_SNAP_W;
        s->snapH = s->rows < ZEN_SNAP_H ? s->rows : ZEN_SNAP_H;
        for (int y = 0; y < s->snapH; y++)
            for (int x = 0; x < s->snapW; x++) {
                Block *blk = getBlock(b, x, y);
                s->snapOcc[y * ZEN_SNAP_W + x] = blk->occupied;
                s->snapCol[y * ZEN_SNAP_W + x] = blk->color;
            }
        s->snapValid = true;
    }
    // the release
    bool released = false;
    if (!in->remote && in->releaseSerial != s->releaseSerial) {
        s->releaseSerial = in->releaseSerial;
        s->releaseLines = in->releaseLines;
        s->releaseSent = in->releaseSent;
        released = true;
    } else if (in->remote && s->active && !in->active) {
        s->releaseLines = s->lines;
        s->releaseSent = -1;
        released = true;
    }
    if (released) {
        s->throwCount = 0;
        if (s->releaseLines > 0) {
            s->releaseAge = 0;
            s->flash = 1.0f;
            if (g_ink) spawnInkRelease(idx);
            else spawnShatter(idx);
        }
        s->lines = s->shown = 0;
        s->snapValid = false;
    }
    s->active = in->active;
}
Rectangle zenSealRect(Rectangle well, bool painting) {
    if (painting) {
        // W-430: the painting's seal, on the lower right of the face
        Rectangle st = charArtUltStage(well);
        float side = st.width * 0.34f;
        float cx = st.x + st.width * 0.80f, cy = st.y + st.height * 0.80f;
        cx = fminf(cx, well.x + well.width - 4.0f - side / 2);
        cy = fminf(cy, well.y + well.height - 4.0f - side / 2);
        return (Rectangle){ cx - side / 2, cy - side / 2, side, side };
    }
    float side = fminf(well.width * 0.62f, well.height * 0.4f);
    float cx = well.x + well.width / 2, cy = well.y + well.height * 0.4f;
    return (Rectangle){ cx - side / 2, cy - side / 2, side, side };
}
static Rectangle wellOf(const ZenSide *s);
// W-430: the character's ultimate face shows on its well: its centre cut-in
// started with this Zen, or the inked well keeps the face (Character in board).
static bool hasPainting(int idx) {
    const ZenSide *s = &g_side[idx];
    return duelFxBandKind(idx) == CUTIN_ULT ||
           (g_settings != NULL && charArtHasUltBust(s->character) && wellHasUltMark(g_settings, s->character));
}
// The 静 seal's square on a side's well (W-312 ink).
static Rectangle sealRect(const ZenSide *s) {
    return zenSealRect(wellOf(s), s->painting);
}
static Rectangle wellOf(const ZenSide *s) {
    return (Rectangle){ s->rect.x, s->rect.y + BUFFER_ROWS * s->bs, s->rect.width, (s->rows - BUFFER_ROWS) * s->bs };
}
// W-315: the release's end on the well, like a painting's signature and seal:
// the hanko with the total in the upper middle, the 静 seal under it to the
// right. Both inside the well.
static void inkEndLayout(const ZenSide *s, Rectangle *hanko, Rectangle *seal) {
    Rectangle w = wellOf(s);
    float hw = fminf(w.width * 0.8f, 320.0f);
    float hh = hw * ((float)HANKO_TEX_H / HANKO_TEX_W);
    float hy = w.y + w.height * 0.3f;
    *hanko = (Rectangle){ w.x + (w.width - hw) / 2, hy, hw, hh };
    float side = fminf(w.width * 0.42f, w.height * 0.25f);
    float sx = w.x + w.width * 0.7f - side / 2;
    if (sx + side > w.x + w.width - 4) sx = w.x + w.width - 4 - side;
    *seal = (Rectangle){ sx, hy + hh + hw * 0.07f, side, side };
}
// The largest scale (up to want) at which a w x h stamp turned rot degrees
// about c still fits inside r.
static float fitStampScale(Vector2 c, float w, float h, float rot, Rectangle r, float want) {
    float a = fabsf(rot) * DEG2RAD;
    float bw = w * cosf(a) + h * sinf(a), bh = w * sinf(a) + h * cosf(a);
    float room = fminf(fminf(c.x - r.x, r.x + r.width - c.x) * 2.0f / bw, fminf(c.y - r.y, r.y + r.height - c.y) * 2.0f / bh);
    return fmaxf(1.0f, fminf(want, room));
}
static void advanceSide(int idx, float dt) {
    ZenSide *s = &g_side[idx];
    if (!s->present) return;
    float target = s->active ? 1.0f : 0.0f;
    float rate = s->active ? 7.0f : 5.0f;
    s->ink += (target - s->ink) * clampf(dt * rate, 0.0f, 1.0f);
    if (fabsf(s->ink - target) < 0.002f) s->ink = target;
    s->timerAlpha += ((s->active ? 1.0f : 0.0f) - s->timerAlpha) * clampf(dt * 8.0f, 0.0f, 1.0f);
    float prevActive = s->activeAge, prevRelease = s->releaseAge;
    s->activeAge += dt;
    if (s->popAge >= 0) { s->popAge += dt; if (s->popAge > POP_TIME) s->popAge = -1; }
    s->tierAge += dt;
    s->counterPop += dt;
    s->releaseAge += dt;
    // W-312 ink: the 静 seal lands on the well, the hanko on the total
    if (g_ink && s->active && prevActive - s->sealAt < SEAL_SLAM && s->activeAge - s->sealAt >= SEAL_SLAM) {
        s->sealed = true;
        playZenStampSfx(0.6f);   // W-316: the seal's thump, softer at the start
        if (g_shake) shakeScreen(2.5f);
        Rectangle sr = sealRect(s);
        for (int k = 0; k < 4; k++)
            spawnDroplets(idx, sr.x, k < 2 ? sr.y + sr.height : sr.y + sr.height * 0.5f, sr.width, 3, 160.0f);
    }
    if (g_ink && s->releaseLines > 0) {   // W-315: the end seal, then the hanko, land
        float sealHit = END_SEAL_AT + SEAL_SLAM, hankoHit = END_HANKO_AT + HANKO_SLAM;
        if (prevRelease < sealHit && s->releaseAge >= sealHit) {
            playZenStampSfx(1.0f);   // W-316: lands on zenrelease's firework boom
            if (g_shake) shakeScreen(2.5f);
            Rectangle sr, hr;
            inkEndLayout(s, &hr, &sr);
            for (int k = 0; k < 4; k++)
                spawnDroplets(idx, sr.x, k < 2 ? sr.y + sr.height : sr.y + sr.height * 0.5f, sr.width, 3, 160.0f);
        }
        if (prevRelease < hankoHit && s->releaseAge >= hankoHit) {
            playZenStampSfx(0.8f);
            if (g_shake) shakeScreen(3.0f);
        }
    }
    if (!s->active && s->ink <= 0.0f) s->sealed = false;
    s->flash -= dt * 6.0f;
    if (s->flash < 0) s->flash = 0;
    for (int i = 0; i < s->throwCount; i++) {
        ZenThrow *t = &s->throws[i];
        t->age += dt;
        if (!t->landed && t->age >= t->delay + THROW_TIME) {
            t->landed = true;
            if (s->shown < s->lines) s->shown++;
            s->counterPop = 0;
            spawnDroplets(idx, s->rect.x, t->y1, s->rect.width, s->tier ? 16 : 9, s->tier ? 420.0f : 300.0f);
            shakeScreen(s->tier ? 3.5f : 2.0f);
        }
    }
    // drop throws whose impact has faded
    int k = 0;
    for (int i = 0; i < s->throwCount; i++)
        if (s->throws[i].age < s->throws[i].delay + THROW_TIME + 0.25f) s->throws[k++] = s->throws[i];
    s->throwCount = k;
}
static void advanceShared(float dt) {
    g_time += dt;
    float paper = 0, tier = 0;
    for (int i = 0; i < ZENFX_SIDES; i++) {
        if (!g_side[i].present) continue;
        if (g_side[i].ink > paper) paper = g_side[i].ink;
        if (g_side[i].tier && g_side[i].active) tier = 1;
    }
    g_paper = paper;
    g_paperTier += (tier - g_paperTier) * clampf(dt * 4.0f, 0.0f, 1.0f);
    if (!g_blotsSeeded) {
        g_blotsSeeded = true;
        for (int i = 0; i < ZEN_MAX_BLOTS; i++) {
            g_blots[i] = (ZenBlot){ frange(0, 1600), frange(0, 900), frange(10, 38), frange(-14, 14), frange(-22, -6), frange(0, 6.28f) };
        }
    }
    float speed = 1.0f + 1.6f * g_paperTier;
    for (int i = 0; i < ZEN_MAX_BLOTS; i++) {
        ZenBlot *b = &g_blots[i];
        b->x += b->vx * dt * speed;
        b->y += b->vy * dt * speed;
        b->phase += dt * (0.6f + 0.8f * g_paperTier);
        if (b->y < -40) { b->y = 940; b->x = frange(0, 1600); }
        if (b->x < -40) b->x = 1640;
        if (b->x > 1640) b->x = -40;
    }
    int k = 0;
    for (int i = 0; i < g_fragCount; i++) {
        ZenFrag *f = &g_frags[i];
        f->age += dt;
        if (f->age >= f->life) continue;
        static const float GRAVITY[] = { 1250.0f, 900.0f, 760.0f, 1400.0f, 520.0f, 680.0f };
        static const float DRAG[] = { 0.6f, 0.6f, 1.6f, 0.4f, 2.6f, 1.0f };
        f->vy += GRAVITY[f->kind] * dt;
        f->vx *= 1.0f - DRAG[f->kind] * dt;
        if (f->kind == FRAG_SCRAP) {   // washi flutters: it drifts sideways as it turns
            f->vy *= 1.0f - 1.2f * dt;
            f->vx += sinf(f->flip) * 90.0f * dt;
        }
        f->x += f->vx * dt;
        f->y += f->vy * dt;
        f->rot += f->vr * dt;
        f->flip += f->vflip * dt;
        containFrag(f);
        g_frags[k++] = *f;
    }
    g_fragCount = k;
}
void zenFxAdvance(GameState *gameState, float dt) {
    (void)gameState;
    for (int i = 0; i < ZENFX_SIDES; i++) advanceSide(i, dt);
    advanceShared(dt);
}
void zenFxFrame(GameState *gameState, float dt) {
    if (gameState == NULL) return;
    g_settings = gameState->settings;
    if (g_settings != NULL) {
        g_particles = g_settings->ParticlesEnabled != 0;
        g_particleScale = g_settings->ParticleScale > 0 ? g_settings->ParticleScale : 1.0f;
        g_shake = g_settings->ShakeEnabled != 0;
        g_ink = g_settings->ZenStyle == ZEN_STYLE_INK;
    }
    int menu = gameState->menuState != NULL ? (int)gameState->menuState->whichMenu : gamingMenu;
    bool match = menu == gamingMenu || menu == multiplayerMenu;
    ZenInput in[ZENFX_SIDES];
    bool present[ZENFX_SIDES];
    for (int i = 0; i < ZENFX_SIDES; i++) {
        if (!match || !readSide(gameState, i, &in[i])) in[i].present = false;
        present[i] = in[i].present;
        setGeometry(i, &in[i]);
    }
    for (int i = 0; i < ZENFX_SIDES; i++) computeBounds(i, present[i], present);
    for (int i = 0; i < ZENFX_SIDES; i++) onSideFrame(i, &in[i]);
    if (!particlesFrozen()) zenFxAdvance(gameState, dt);
}
float zenFxPaper(void) { return g_paper; }
float zenFxInk(int side) { return side >= 0 && side < ZENFX_SIDES && g_side[side].present ? g_side[side].ink : 0.0f; }
int zenFxFragmentCount(void) { return g_fragCount; }
float zenFxFragmentOldest(void) {
    float m = 0.0f;
    for (int i = 0; i < g_fragCount; i++) if (g_frags[i].age > m) m = g_frags[i].age;
    return m;
}
int zenFxFragmentBlocks(void) {
    int n = 0;
    for (int i = 0; i < g_fragCount; i++) n += g_frags[i].kind == FRAG_CELL;
    return n;
}
int zenFxFragmentBoxes(Rectangle *out, int *sideOut, int max) {
    int n = 0;
    for (int i = 0; i < g_fragCount && n < max; i++, n++) {
        const ZenFrag *f = &g_frags[i];
        out[n] = (Rectangle){ f->x - f->ext, f->y - f->ext, 2 * f->ext, 2 * f->ext };
        if (sideOut) sideOut[n] = f->side;
    }
    return n;
}
float zenFxSealLandsAt(int side) { return side >= 0 && side < ZENFX_SIDES ? g_side[side].sealAt + SEAL_SLAM : 0.0f; }
bool zenFxSealed(int side) { return side >= 0 && side < ZENFX_SIDES && g_side[side].sealed; }
int zenFxShownLines(int side) { return side >= 0 && side < ZENFX_SIDES ? g_side[side].shown : 0; }

// ---- the board hooks -----------------------------------------------------
static float popScale(const ZenSide *s) {
    if (!g_shake || s->popAge < 0) return 1.0f;
    float t = s->popAge;
    float up = 0.08f;
    if (t < up) {
        float k = t / up;
        return 1.0f + POP_SCALE * (1.0f - (1.0f - k) * (1.0f - k));
    }
    float u = t - up;
    return 1.0f + POP_SCALE * expf(-u * 7.5f) * cosf(u * 15.0f);
}
static int sideOfBoard(const Board *board) {
    for (int i = 0; i < ZENFX_SIDES; i++) {
        const ZenSide *s = &g_side[i];
        if (!s->present) continue;
        if ((float)board->startX == s->rect.x && (float)board->startY == s->rect.y) return i;
    }
    return -1;
}
static int sideAt(Vector2 p) {
    for (int i = 0; i < ZENFX_SIDES; i++) {
        const ZenSide *s = &g_side[i];
        if (s->present && CheckCollisionPointRec(p, s->rect)) return i;
    }
    return -1;
}
float zenFxBeginBoard(const Board *board, Color *wellOut, Color *gridOut, Color *frameOut) {
    int i = sideOfBoard(board);
    if (i < 0) return 0.0f;
    ZenSide *s = &g_side[i];
    float scale = popScale(s);
    if (scale != 1.0f && IsWindowReady()) {
        float cx = s->rect.x + s->rect.width / 2, cy = s->rect.y + s->rect.height / 2;
        rlDrawRenderBatchActive();
        rlPushMatrix();
        rlTranslatef(cx, cy, 0);
        rlScalef(scale, scale, 1);
        rlTranslatef(-cx, -cy, 0);
        g_inBoard = i;
    }
    float ink = s->ink;
    if (ink > 0.0f) {
        if (wellOut) *wellOut = mixc(*wellOut, PAPER_WELL, ink);
        if (gridOut) *gridOut = mixc(*gridOut, ColorAlpha(THEME_SUMI, 0.07f), ink);
        if (frameOut) *frameOut = mixc(*frameOut, THEME_SUMI, ink * 0.8f);
    }
    return ink;
}
Color zenFxWellPaper(void) { return PAPER_WELL; }
void zenFxEndBoard(void) {
    if (g_inBoard < 0) return;
    rlDrawRenderBatchActive();
    rlPopMatrix();
    g_inBoard = -1;
}
static Rectangle scaledAbout(Rectangle r, const ZenSide *s, float scale) {
    float cx = s->rect.x + s->rect.width / 2, cy = s->rect.y + s->rect.height / 2;
    return (Rectangle){ cx + (r.x - cx) * scale, cy + (r.y - cy) * scale, r.width * scale, r.height * scale };
}
// A banked zen line's cell: deep indigo ink with a lighter seam, warmer and
// brighter from the 8-line tier on.
static void drawZenRowCell(Rectangle r, const ZenSide *s) {
    float tier = s != NULL && s->tier ? 1.0f : 0.0f;
    DrawRectangleRec(r, THEME_ZEN_ROW);
    Rectangle in = uiInset(r, 1.5f, 1.5f);
    Color seam = mixc((Color){ 0x34, 0x2F, 0x5E, 0xFF }, (Color){ 0x2E, 0x6E, 0x6A, 0xFF }, tier * (0.6f + 0.4f * sinf(g_time * 3.0f)));
    DrawRectangleRoundedLinesEx(in, uiRoundness(in, r.width * 0.15f), 4, 1.0f, seam);
}
// An inked piece cell: sumi with a hint of its colour on the rim.
static void drawInkCell(Rectangle r, Color color, bool garbage, const ZenSide *s, float alpha) {
    float gap = r.width >= 12.0f ? 1.0f : 0.0f;
    Rectangle c = uiInset(r, gap, gap);
    if (c.width <= 0 || c.height <= 0) return;
    float radius = c.width * 0.18f;
    float tier = s->tier ? 1.0f : 0.0f;
    if (color.a < 255) {   // the ghost: an ink outline
        float a = clampf(color.a / 255.0f * 1.5f, 0.0f, 0.85f) * alpha;
        Rectangle g = uiInset(c, 1.0f, 1.0f);
        DrawRectangleRounded(g, uiRoundness(g, radius), 6, ColorAlpha(THEME_SUMI, 0.07f * alpha));
        DrawRectangleRoundedLinesEx(g, uiRoundness(g, radius), 6, c.width >= 16.0f ? 2.0f : 1.5f,
                                    ColorAlpha(mixc(THEME_SUMI, (Color){ color.r, color.g, color.b, 255 }, 0.35f), a));
        return;
    }
    if (garbage) {
        DrawRectangleRounded(c, uiRoundness(c, radius), 6, ColorAlpha((Color){ 0x5A, 0x58, 0x66, 0xFF }, alpha));
        float t = c.width * 0.09f > 1.5f ? c.width * 0.09f : 1.5f;
        DrawLineEx((Vector2){ c.x + c.width * 0.2f, c.y + c.height * 0.8f }, (Vector2){ c.x + c.width * 0.8f, c.y + c.height * 0.2f },
                   t, ColorAlpha((Color){ 0x7A, 0x78, 0x86, 0xFF }, alpha));
        return;
    }
    DrawRectangleRounded(c, uiRoundness(c, radius), 6, ColorAlpha(THEME_SUMI, alpha));
    Rectangle rim = uiInset(c, 1.5f, 1.5f);
    float rimA = (0.55f + 0.3f * tier) * alpha;
    DrawRectangleRoundedLinesEx(rim, uiRoundness(rim, radius - 1.5f), 6, 1.5f, ColorAlpha(color, rimA));
    // a brush highlight on the top-left
    DrawRectangleRec((Rectangle){ c.x + c.width * 0.22f, c.y + 2.5f, c.width * 0.45f, 1.5f },
                     ColorAlpha(WHITE, (0.10f + 0.08f * tier) * alpha));
}
bool zenFxDrawCell(Rectangle r, Color color, bool garbage) {
    if (g_reentry) return false;
    bool zenRow = isZenRowColor(color);
    int i = sideAt((Vector2){ r.x + r.width / 2, r.y + r.height / 2 });
    ZenSide *s = i >= 0 ? &g_side[i] : NULL;
    float scale = s != NULL && i != g_inBoard ? popScale(s) : 1.0f;
    bool inked = s != NULL && s->ink > 0.0f;
    if (!zenRow && !inked && scale == 1.0f) return false;
    if (!IsWindowReady()) return true;
    if (scale != 1.0f) r = scaledAbout(r, s, scale);
    if (zenRow) {
        drawZenRowCell(r, s);
        return true;
    }
    // the colour cell under the ink as it fades in or out (the ghost swaps at half way)
    if (!inked || (s->ink < 1.0f && (color.a == 255 || s->ink < 0.5f))) {
        g_reentry = true;
        drawMinoCell(r, color, g_settings, garbage);
        g_reentry = false;
    }
    if (inked) drawInkCell(r, color, garbage, s, s->ink);
    // the activation flash: cells go white, then ink in
    if (s != NULL && s->active && s->activeAge < 0.3f && color.a == 255) {
        float a = (1.0f - s->activeAge / 0.3f) * 0.85f;
        DrawRectangleRounded(uiInset(r, 1, 1), 0.2f, 4, ColorAlpha(WHITE, a));
    }
    return true;
}

// ---- the incense-stick timer -----------------------------------------------
Rectangle zenTimerBarRect(float boardX, float boardY, int cols, float blockSize, bool *outside) {
    float w = cols * blockSize - 8.0f;
    if (w < 40) w = cols * blockSize;
    float h = 18.0f;
    float y = boardY - h - 6.0f;
    bool out = true;
    if (y < 4.0f) { y = boardY + 2.0f; out = false; }
    if (outside) *outside = out;
    return (Rectangle){ boardX + (cols * blockSize - w) / 2.0f, y, w, h };
}
static void drawTimerBar(const ZenSide *s) {
    if (s->timerAlpha < 0.02f) return;
    float a = s->timerAlpha;
    Rectangle r = zenTimerBarRect(s->rect.x, s->rect.y, s->cols, s->bs, NULL);
    uiPanel(r, r.height / 2, ColorAlpha(THEME_SKY_LOW, 0.92f * a), ColorAlpha(s->tier ? THEME_GOLD : THEME_JADE, 0.9f * a), 1.5f);
    const char *label = "ZEN";
    float lw = uiTextWidth(FACE_UI_BOLD, label, TYPE_CAPTION);
    uiDrawText(FACE_UI_BOLD, label, (Vector2){ r.x + 10, uiCenteredY(FACE_UI_BOLD, r, TYPE_CAPTION) }, TYPE_CAPTION,
               ColorAlpha(THEME_CREAM, a));
    char secs[16];
    float left = s->frac * ZONE_DURATION;
    snprintf(secs, sizeof(secs), "%.1f", left < 0 ? 0.0f : left);
    float sw = uiTabularWidth(FACE_UI_BOLD, secs, TYPE_CAPTION);
    uiDrawTabular(FACE_UI_BOLD, secs, (Vector2){ r.x + r.width - 10 - sw, uiCenteredY(FACE_UI_BOLD, r, TYPE_CAPTION) },
                  TYPE_CAPTION, ColorAlpha(left < 4.0f ? THEME_GOLD : THEME_CREAM, a));
    // the stick: burns from the right end toward the label
    float x0 = r.x + 10 + lw + 8, x1 = r.x + r.width - 14 - sw;
    if (x1 - x0 < 10) return;
    float cy = r.y + r.height / 2;
    DrawRectangleRounded((Rectangle){ x0, cy - 2, x1 - x0, 4 }, 1.0f, 4, ColorAlpha(THEME_PANEL_LINE, a));
    float ember = x0 + (x1 - x0) * clampf(s->frac, 0, 1);
    Color stick = s->tier ? THEME_GOLD : THEME_JADE;
    if (ember - x0 > 1)
        DrawRectangleRounded((Rectangle){ x0, cy - 2, ember - x0, 4 }, 1.0f, 4, ColorAlpha(stick, a));
    float pulse = 0.5f + 0.5f * sinf(g_time * 9.0f);
    DrawCircleV((Vector2){ ember, cy }, 5.5f + 1.5f * pulse, ColorAlpha(THEME_VERMILION, 0.30f * a));
    DrawCircleV((Vector2){ ember, cy }, 3.0f, ColorAlpha(THEME_GOLD, a));
    if (g_particles)   // a wisp of smoke above the ember
        for (int k = 0; k < 3; k++) {
            float t = fmodf(g_time * 0.9f + k / 3.0f, 1.0f);
            DrawCircleV((Vector2){ ember + sinf(t * 6.0f + k) * 3.0f, cy - 4 - t * 16.0f }, 1.5f + t * 2.5f,
                        ColorAlpha(THEME_CREAM_DIM, (1.0f - t) * 0.35f * a));
        }
}

// ---- the overlay -------------------------------------------------------------
static void drawCounter(const ZenSide *s, Rectangle slab) {
    if (s->shown <= 0) return;
    char num[12];
    snprintf(num, sizeof(num), "%d", s->shown);
    const char *label = s->shown == 1 ? "LINE" : "LINES";
    float pop = 1.0f + 0.45f * expf(-s->counterPop * 11.0f);
    Color col = s->tier ? THEME_GOLD : THEME_CREAM;
    Color shadow = ColorAlpha(BLACK, 0.55f);
    float cx = slab.x + slab.width / 2;
    if (slab.height >= 2.0f * s->bs) {
        float size = clampf(slab.height * 0.58f, 26.0f, 4.0f * s->bs);
        size = uiFitSize(FACE_DISPLAY, num, slab.width * 0.8f, size, 18.0f) * pop;
        float ls = clampf(size * 0.24f, 12.0f, 22.0f);
        float nh = uiCapHeight(FACE_DISPLAY, size), lh = uiCapHeight(FACE_UI_BOLD, ls);
        float total = nh + 8 + lh;
        float y = slab.y + (slab.height - total) / 2;
        float nw = uiTextWidth(FACE_DISPLAY, num, size);
        if (s->tier) {   // the second tier glows
            float g = 0.25f + 0.15f * sinf(g_time * 5.0f);
            DrawCircleV((Vector2){ cx, y + nh / 2 }, nh * 0.9f, ColorAlpha(THEME_GOLD, g * 0.35f));
        }
        uiDrawText(FACE_DISPLAY, num, (Vector2){ cx - nw / 2 + 3, y + 3 }, size, shadow);
        uiDrawText(FACE_DISPLAY, num, (Vector2){ cx - nw / 2, y }, size, col);
        float lw = uiTextWidth(FACE_UI_BOLD, label, ls);
        uiDrawText(FACE_UI_BOLD, label, (Vector2){ cx - lw / 2, y + nh + 8 }, ls, ColorAlpha(THEME_CREAM, 0.85f));
    } else {
        char text[24];
        snprintf(text, sizeof(text), "%s %s", num, label);
        float size = clampf(slab.height * 0.78f, 14.0f, 30.0f);
        size = uiFitSize(FACE_DISPLAY, text, slab.width * 0.9f, size, 12.0f) * pop;
        float w = uiTextWidth(FACE_DISPLAY, text, size), h = uiCapHeight(FACE_DISPLAY, size);
        Vector2 p = { cx - w / 2, slab.y + (slab.height - h) / 2 };
        uiDrawText(FACE_DISPLAY, text, (Vector2){ p.x + 2, p.y + 2 }, size, shadow);
        uiDrawText(FACE_DISPLAY, text, p, size, col);
    }
}
static void drawThrows(const ZenSide *s) {
    for (int i = 0; i < s->throwCount; i++) {
        const ZenThrow *t = &s->throws[i];
        float k = (t->age - t->delay) / THROW_TIME;
        if (k < 0) {   // waiting its turn: a bright row where it was cleared
            Rectangle row = { s->rect.x, t->y0, s->rect.width, s->bs };
            DrawRectangleRec(row, ColorAlpha(WHITE, 0.75f));
            continue;
        }
        if (k < 1) {
            float e = k * k;   // falls faster and faster: a slam
            float y = t->y0 + (t->y1 - t->y0) * e;
            float trail = (y - t->y0) * 0.8f;
            if (trail > 1)
                DrawRectangleGradientV((int)s->rect.x, (int)(y - trail), (int)s->rect.width, (int)trail,
                                       ColorAlpha(WHITE, 0.0f), ColorAlpha(s->tier ? THEME_GOLD : WHITE, 0.55f));
            for (int x = 0; x < t->cols; x++) {
                Rectangle c = uiInset((Rectangle){ s->rect.x + x * s->bs, y, s->bs, s->bs }, 1, 1);
                DrawRectangleRounded(c, 0.2f, 4, ColorAlpha(THEME_PAPER, 0.95f));
                DrawRectangleRoundedLinesEx(uiInset(c, 1, 1), 0.2f, 4, 1.5f, ColorAlpha(t->colors[x], 0.85f));
            }
            continue;
        }
        // the impact: a flash along the top of the zen lines
        float after = t->age - t->delay - THROW_TIME;
        float a = clampf(1.0f - after / 0.25f, 0, 1);
        float spread = 10.0f + after * 120.0f;
        DrawRectangleRec((Rectangle){ s->rect.x - spread, t->y1 - 2, s->rect.width + 2 * spread, 4 },
                         ColorAlpha(s->tier ? THEME_GOLD : WHITE, a));
        DrawRectangleRec((Rectangle){ s->rect.x, t->y1, s->rect.width, s->bs }, ColorAlpha(WHITE, 0.6f * a));
    }
}
static void drawTotal(const ZenSide *s) {
    if (s->releaseAge >= TOTAL_TIME || s->releaseLines <= 0) return;
    float age = s->releaseAge;
    float alpha = age > TOTAL_TIME - 0.4f ? (TOTAL_TIME - age) / 0.4f : 1.0f;
    float pop = 1.0f + 0.5f * expf(-age * 8.0f);
    float cx = s->rect.x + s->rect.width / 2;
    float cy = s->rect.y + s->rect.height * 0.46f;
    char big[24], sent[24];
    snprintf(big, sizeof(big), "%d LINE%s", s->releaseLines, s->releaseLines == 1 ? "" : "S");
    float bsz = uiFitSize(FACE_DISPLAY, big, s->rect.width * 0.92f, 46.0f, 18.0f) * pop;
    float bw = uiTextWidth(FACE_DISPLAY, big, bsz), bh = uiCapHeight(FACE_DISPLAY, bsz);
    const char *head = "ZEN RELEASE";
    float hw = uiTextWidth(FACE_UI_BOLD, head, TYPE_BODY);
    float y = cy - bh / 2;
    // an ink-wash band behind the words
    DrawRectangleGradientH((int)(s->rect.x - 30), (int)(y - 44), (int)(s->rect.width / 2 + 30), (int)(bh + 96),
                           ColorAlpha(THEME_SUMI, 0.0f), ColorAlpha(THEME_SUMI, 0.78f * alpha));
    DrawRectangleGradientH((int)cx, (int)(y - 44), (int)(s->rect.width / 2 + 30), (int)(bh + 96),
                           ColorAlpha(THEME_SUMI, 0.78f * alpha), ColorAlpha(THEME_SUMI, 0.0f));
    uiDrawText(FACE_UI_BOLD, head, (Vector2){ cx - hw / 2, y - 30 }, TYPE_BODY, ColorAlpha(THEME_JADE, alpha));
    uiDrawText(FACE_DISPLAY, big, (Vector2){ cx - bw / 2 + 3, y + 3 }, bsz, ColorAlpha(BLACK, 0.6f * alpha));
    uiDrawText(FACE_DISPLAY, big, (Vector2){ cx - bw / 2, y }, bsz, ColorAlpha(THEME_CREAM, alpha));
    if (s->releaseSent >= 0) {
        snprintf(sent, sizeof(sent), "+%d SENT", s->releaseSent);
        float sw = uiTextWidth(FACE_UI_BOLD, sent, TYPE_HEADING);
        uiDrawText(FACE_UI_BOLD, sent, (Vector2){ cx - sw / 2, y + bh + 14 }, TYPE_HEADING, ColorAlpha(THEME_GOLD, alpha));
    }
}
// ---- W-312 ink: the 静 seal and the hanko --------------------------------------
static void ensureInkTextures(void) {
    if (g_inkTexTried || !IsWindowReady()) return;
    g_inkTexTried = true;
    Image seal = zenInkBakeSeal(SEAL_TEX, &g_sealHasGlyph);
    g_sealTex = LoadTextureFromImage(seal);
    UnloadImage(seal);
    Image hanko = zenInkBakeHanko(HANKO_TEX_W, HANKO_TEX_H);
    g_hankoTex = LoadTextureFromImage(hanko);
    UnloadImage(hanko);
    if (g_sealTex.id != 0) SetTextureFilter(g_sealTex, TEXTURE_FILTER_BILINEAR);
    if (g_hankoTex.id != 0) SetTextureFilter(g_hankoTex, TEXTURE_FILTER_BILINEAR);
}
// The seal centred on c, side px across, turned rot degrees.
static void drawSeal(Vector2 c, float side, float rot, float alpha) {
    if (alpha <= 0.003f) return;
    ensureInkTextures();
    if (g_sealTex.id != 0) {
        DrawTexturePro(g_sealTex, (Rectangle){ 0, 0, (float)g_sealTex.width, (float)g_sealTex.height },
                       (Rectangle){ c.x, c.y, side, side }, (Vector2){ side / 2, side / 2 }, rot, ColorAlpha(WHITE, alpha));
        if (g_sealHasGlyph) return;
    }
    // no texture or no glyph in the font: a plain drawn seal
    rlPushMatrix();
    rlTranslatef(c.x, c.y, 0);
    rlRotatef(rot, 0, 0, 1);
    Rectangle r = { -side * 0.45f, -side * 0.45f, side * 0.9f, side * 0.9f };
    if (g_sealTex.id == 0) DrawRectangleLinesEx(r, side * 0.08f, ColorAlpha(ZEN_SEAL_RED, alpha));
    uiDrawTextCentered(FACE_DISPLAY, "\u9759", r, side * 0.55f, ColorAlpha(ZEN_SEAL_RED, alpha));
    rlPopMatrix();
}
// The slam: 1.4x to 1x and a quarter turn of rotation in 150 ms, then it
// holds and fades to the watermark (drawn under the stack by zenFxDrawWellUnder).
static void drawSealStamp(const ZenSide *s) {
    if (!g_ink || !s->active) return;
    float t = s->activeAge - s->sealAt;
    if (t < 0.0f || t >= SEAL_HOLD + SEAL_FADE) return;
    Rectangle r = sealRect(s);
    float scale = 1.0f, rot = -6.0f, alpha = 1.0f;
    if (t < SEAL_SLAM) {
        float k = t / SEAL_SLAM, e = k * k;   // speeding up into the paper
        scale = 1.4f - 0.4f * e;
        rot = -15.0f + 9.0f * e;
        alpha = clampf(k * 3.0f, 0.0f, 1.0f);
    } else {
        float u = t - SEAL_SLAM;
        scale = 1.0f - 0.025f * expf(-u * 18.0f) * cosf(u * 40.0f);   // the press settles
        if (t > SEAL_HOLD) alpha = 1.0f - (t - SEAL_HOLD) / SEAL_FADE;
    }
    Vector2 c = { r.x + r.width / 2, r.y + r.height / 2 };
    if (t < SEAL_SLAM) {   // its shadow, closing in as it comes down
        float lift = (1.0f - t / SEAL_SLAM) * r.width * 0.08f;
        DrawRectanglePro((Rectangle){ c.x + lift, c.y + lift * 1.4f, r.width * scale * 0.9f, r.height * scale * 0.9f },
                         (Vector2){ r.width * scale * 0.45f, r.height * scale * 0.45f }, rot,
                         ColorAlpha(THEME_SUMI, 0.16f * alpha));
    }
    drawSeal(c, r.width * scale, rot, alpha);
}
void zenFxDrawWellOver(const Board *board, Rectangle well) {
    int i = sideOfBoard(board);
    if (i >= 0) duelFxDrawUltStage(i, well);
}
float zenFxUltMark(const Board *board, float *glow) {
    int i = sideOfBoard(board);
    if (glow != NULL) *glow = i >= 0 ? duelFxUltGlow(i) : 0.0f;
    return i >= 0 ? duelFxUltSettle(i) : 1.0f;
}
void zenFxDrawWellUnder(const Board *board, Rectangle well) {
    (void)well;
    if (!g_ink || !IsWindowReady()) return;
    int i = sideOfBoard(board);
    if (i < 0) return;
    const ZenSide *s = &g_side[i];
    if (!s->sealed || s->ink <= 0.0f) return;
    Rectangle r = sealRect(s);
    drawSeal((Vector2){ r.x + r.width / 2, r.y + r.height / 2 }, r.width, -6.0f, SEAL_WATERMARK * s->ink);
}
// A stamp coming down: age since it started, its slam time, its size and turn
// at the start and at rest. Speeds up into the paper, then the press settles.
typedef struct { float scale, rot, alpha; } StampPose;
static StampPose stampPose(float age, float slam, float fromScale, float fromRot, float rot) {
    StampPose p = { 1.0f, rot, 1.0f };
    if (age < slam) {
        float k = age / slam, e = k * k;
        p.scale = fromScale + (1.0f - fromScale) * e;
        p.rot = fromRot + (rot - fromRot) * e;
        p.alpha = clampf(k * 3.0f, 0.0f, 1.0f);
    } else {
        float u = age - slam;
        p.scale = 1.0f - 0.03f * expf(-u * 16.0f) * cosf(u * 36.0f);
    }
    return p;
}
// The hanko box with the total, centred on c, w x h, posed.
static void drawHanko(const ZenSide *s, Vector2 c, float w, float h, StampPose p) {
    ensureInkTextures();
    rlDrawRenderBatchActive();
    rlPushMatrix();
    rlTranslatef(c.x, c.y, 0);
    rlRotatef(p.rot, 0, 0, 1);
    rlScalef(p.scale, p.scale, 1);
    float alpha = p.alpha;
    // its shadow on the paper, then the stamp
    DrawRectangleRec((Rectangle){ -w / 2 + 4, -h / 2 + 6, w, h }, ColorAlpha(THEME_SUMI, 0.22f * alpha));
    if (g_hankoTex.id != 0)
        DrawTexturePro(g_hankoTex, (Rectangle){ 0, 0, (float)g_hankoTex.width, (float)g_hankoTex.height },
                       (Rectangle){ -w / 2, -h / 2, w, h }, (Vector2){ 0, 0 }, 0.0f, ColorAlpha(WHITE, alpha));
    else
        DrawRectangleRec((Rectangle){ -w / 2, -h / 2, w, h }, ColorAlpha(ZEN_SEAL_RED, alpha));
    char big[24], sent[24];
    snprintf(big, sizeof(big), "%d LINE%s", s->releaseLines, s->releaseLines == 1 ? "" : "S");
    bool hasSent = s->releaseSent >= 0;
    if (hasSent) snprintf(sent, sizeof(sent), "+%d SENT", s->releaseSent);
    float bsz = uiFitSize(FACE_DISPLAY, big, w * 0.78f, h * (hasSent ? 0.30f : 0.38f), 10.0f);
    float ssz = clampf(h * 0.17f, 10.0f, 30.0f);
    ssz = uiFitSize(FACE_UI_BOLD, hasSent ? sent : "", w * 0.7f, ssz, 9.0f);
    float bh = uiCapHeight(FACE_DISPLAY, bsz), sh = hasSent ? uiCapHeight(FACE_UI_BOLD, ssz) : 0.0f;
    float gap = hasSent ? h * 0.11f : 0.0f;
    float y = -(bh + gap + sh) / 2;
    Color ink = ColorAlpha((Color){ 0xFB, 0xF3, 0xE4, 0xFF }, 0.96f * alpha);
    float bw = uiTextWidth(FACE_DISPLAY, big, bsz);
    uiDrawText(FACE_DISPLAY, big, (Vector2){ -bw / 2, y }, bsz, ink);
    if (hasSent) {
        float sw = uiTextWidth(FACE_UI_BOLD, sent, ssz);
        uiDrawText(FACE_UI_BOLD, sent, (Vector2){ -sw / 2, y + bh + gap }, ssz, ink);
    }
    rlDrawRenderBatchActive();
    rlPopMatrix();
}
// W-315: the release's end in Ink, over the burst: the 静 seal slams down
// (bigger than at activation and turned the other way, so it reads as the
// finish), then the hanko with "N LINES / +M SENT" beside it; both fade out
// by END_FADE_TO. Everything stays inside the well.
static void drawInkEnd(const ZenSide *s) {
    float age = s->releaseAge;
    if (s->releaseLines <= 0 || age < END_SEAL_AT || age >= END_FADE_TO) return;
    float fade = age > END_FADE_FROM ? 1.0f - (age - END_FADE_FROM) / (END_FADE_TO - END_FADE_FROM) : 1.0f;
    Rectangle hr, sr;
    inkEndLayout(s, &hr, &sr);
    Rectangle well = wellOf(s);
    // the seal
    Vector2 sc = { sr.x + sr.width / 2, sr.y + sr.height / 2 };
    float sAge = age - END_SEAL_AT;
    float sFrom = fitStampScale(sc, sr.width, sr.height, 18.0f, well, END_SEAL_SCALE);
    StampPose sp = stampPose(sAge, SEAL_SLAM, sFrom, 18.0f, 7.0f);
    if (sAge < SEAL_SLAM) {   // its shadow, closing in as it comes down
        float lift = (1.0f - sAge / SEAL_SLAM) * sr.width * 0.08f;
        DrawRectanglePro((Rectangle){ sc.x + lift, sc.y + lift * 1.4f, sr.width * sp.scale * 0.9f, sr.height * sp.scale * 0.9f },
                         (Vector2){ sr.width * sp.scale * 0.45f, sr.height * sp.scale * 0.45f }, sp.rot,
                         ColorAlpha(THEME_SUMI, 0.16f * sp.alpha * fade));
    }
    drawSeal(sc, sr.width * sp.scale, sp.rot, sp.alpha * fade);
    // then the hanko
    float hAge = age - END_HANKO_AT;
    if (hAge < 0.0f) return;
    Vector2 hc = { hr.x + hr.width / 2, hr.y + hr.height / 2 };
    float hFrom = fitStampScale(hc, hr.width, hr.height, 11.0f, well, 1.5f);
    StampPose hp = stampPose(hAge, HANKO_SLAM, hFrom, -11.0f, -4.0f);
    hp.alpha *= fade;
    drawHanko(s, hc, hr.width, hr.height, hp);
}
bool zenFxHidesActionText(const GameState *gameState) {
    if (gameState == NULL || gameState->settings == NULL || gameState->settings->ZenStyle != ZEN_STYLE_INK) return false;
    return strcmp(gameState->actionText, "zen") == 0;
}
static void drawSideOverlay(const ZenSide *s) {
    if (!s->present) return;
    float scale = popScale(s);
    bool push = scale != 1.0f;
    if (push) {
        float cx = s->rect.x + s->rect.width / 2, cy = s->rect.y + s->rect.height / 2;
        rlDrawRenderBatchActive();
        rlPushMatrix();
        rlTranslatef(cx, cy, 0);
        rlScalef(scale, scale, 1);
        rlTranslatef(-cx, -cy, 0);
    }
    if (s->active && s->lines > 0) {
        Rectangle slab = { s->rect.x, s->rect.y + (s->rows - s->lines) * s->bs, s->rect.width, s->lines * s->bs };
        // the top edge of the zen lines catches the light
        float glow = s->tier ? 0.55f + 0.25f * sinf(g_time * 5.0f) : 0.35f;
        Color edge = s->tier ? THEME_GOLD : THEME_JADE;
        DrawRectangleGradientV((int)slab.x, (int)(slab.y - 10), (int)slab.width, 10, ColorAlpha(edge, 0.0f), ColorAlpha(edge, glow * 0.6f));
        DrawRectangleRec((Rectangle){ slab.x, slab.y - 1, slab.width, 2 }, ColorAlpha(edge, glow + 0.3f));
        // a slow sheen across the block
        float sx = fmodf(g_time * (s->tier ? 260.0f : 140.0f), slab.width + 120.0f) - 60.0f;
        DrawRectangleGradientH((int)(slab.x + sx - 40), (int)slab.y, 40, (int)slab.height, ColorAlpha(WHITE, 0.0f), ColorAlpha(WHITE, 0.06f));
        DrawRectangleGradientH((int)(slab.x + sx), (int)slab.y, 40, (int)slab.height, ColorAlpha(WHITE, 0.06f), ColorAlpha(WHITE, 0.0f));
        // sparks rise off the zen lines: slow jade, then fast gold from the tier on
        if (g_particles) {
            int n = (int)((s->tier ? 26 : 10) * clampf(g_particleScale, 0.3f, 1.5f));
            float speed = s->tier ? 1.4f : 0.45f, rise = s->tier ? 170.0f : 90.0f;
            for (int k = 0; k < n; k++) {
                unsigned h = (unsigned)k * 2654435761u;
                float u = (float)(h >> 8 & 0xFFFF) / 65536.0f;
                float t = fmodf(g_time * speed + (float)(h >> 4 & 0xFF) / 256.0f, 1.0f);
                Vector2 p = { slab.x + u * slab.width + sinf(t * 6.0f + k) * 6.0f, slab.y - t * rise };
                Color c = s->tier ? (k % 3 ? THEME_GOLD : THEME_CREAM) : THEME_JADE;
                DrawCircleV(p, (s->tier ? 2.4f : 1.8f) * (1.0f - 0.5f * t), ColorAlpha(c, (1.0f - t) * 0.9f));
            }
        }
        drawCounter(s, slab);
    }
    drawThrows(s);
    // the board's frame in ink, with a jade (gold at the tier) halo
    if (s->ink > 0.01f) {
        Rectangle well = { s->rect.x, s->rect.y + BUFFER_ROWS * s->bs, s->rect.width, (s->rows - BUFFER_ROWS) * s->bs };
        float tier = s->tier ? 1.0f : 0.0f;
        float pulse = 0.5f + 0.5f * sinf(g_time * (3.0f + 3.0f * tier));
        Color halo = s->tier ? THEME_GOLD : THEME_JADE;
        for (int k = 1; k <= 3; k++) {
            Rectangle h = uiInset(well, -3.0f - k * 3.0f, -3.0f - k * 3.0f);
            DrawRectangleRoundedLinesEx(h, uiRoundness(h, 8.0f + k * 3), 6, 2.0f,
                                        ColorAlpha(halo, s->ink * (0.20f + 0.15f * tier + 0.1f * pulse * tier) / k));
        }
    }
    // the tier steps up: a ring of light from the zen lines
    if (s->tierAge < 0.6f && s->active) {
        float k = s->tierAge / 0.6f;
        Vector2 c = { s->rect.x + s->rect.width / 2, s->rect.y + (s->rows - s->lines) * s->bs };
        DrawRing(c, s->rect.width * (0.2f + 0.9f * k), s->rect.width * (0.2f + 0.9f * k) + 6.0f, 0, 360, 48,
                 ColorAlpha(THEME_GOLD, 1.0f - k));
        DrawRectangleRec(s->rect, ColorAlpha(WHITE, 0.35f * (1.0f - k)));
    }
    drawSealStamp(s);
    if (s->flash > 0) DrawRectangleRec(s->rect, ColorAlpha(WHITE, 0.85f * s->flash));
    if (push) {
        rlDrawRenderBatchActive();
        rlPopMatrix();
    }
    if (s->character == CHARACTER_JIAWEI || s->active) drawTimerBar(s);
}
// The release total: Classic's banner under the fragments (as it shipped),
// Ink's hanko stamped over them.
static void drawSideTotal(const ZenSide *s, bool overFragments) {
    if (!s->present || g_ink != overFragments) return;
    if (g_ink) drawInkEnd(s);
    else drawTotal(s);
}
static void drawFragments(void) {
    for (int i = 0; i < g_fragCount; i++) {
        const ZenFrag *f = &g_frags[i];
        float a = clampf(1.0f - f->age / f->life, 0, 1);
        a = a < 0.4f ? a / 0.4f : 1.0f;
        Vector2 p = { f->x, f->y };
        switch (f->kind) {
        case FRAG_DROP: DrawCircleV(p, f->size, ColorAlpha(THEME_SUMI, 0.8f * a)); continue;
        case FRAG_DRIP: zenInkDrawDrip(p, (Vector2){ f->vx, f->vy }, f->size, a); continue;
        case FRAG_SPLAT:
            zenInkDrawSplat(p, f->size, f->age / 0.08f, f->age / (f->life * 0.8f), f->seed, a);
            continue;
        case FRAG_SCRAP: zenInkDrawScrap(p, f->size, f->rot, f->flip, f->seed, a); continue;
        case FRAG_FLECK:
            zenInkDrawFleck(p, f->size, f->rot, f->color, a * (0.7f + 0.3f * sinf(f->age * 40.0f + f->seed)));
            continue;
        default: break;
        }
        float w = f->size * (0.25f + 0.75f * fabsf(cosf(f->flip)));
        bool back = cosf(f->flip) < 0;
        Color face = back ? themeScale(f->color, 0.62f) : f->color;
        Rectangle r = { f->x, f->y, w, f->size };
        DrawRectanglePro(r, (Vector2){ w / 2, f->size / 2 }, f->rot, ColorAlpha(themeScale(f->color, 0.45f), a));
        Rectangle in = { f->x, f->y, w * 0.74f, f->size * 0.74f };
        DrawRectanglePro(in, (Vector2){ in.width / 2, in.height / 2 }, f->rot, ColorAlpha(face, a));
    }
}
void zenFxDrawOverlay(GameState *gameState) {
    (void)gameState;
    if (!IsWindowReady()) return;
    for (int i = 0; i < ZENFX_SIDES; i++) {
        drawSideOverlay(&g_side[i]);
        drawSideTotal(&g_side[i], false);
    }
    drawFragments();
    for (int i = 0; i < ZENFX_SIDES; i++) drawSideTotal(&g_side[i], true);
}

// ---- the paper world ---------------------------------------------------------
static void hudTag(Rectangle r, float a) {
    if (a <= 0.01f) return;
    uiPanel(r, 12.0f, ColorAlpha(THEME_SKY, 0.93f * a), ColorAlpha(THEME_PANEL_LINE, a), 1.0f);
}
static void drawEnso(const ZenSide *s) {
    // a brushed zen circle behind the inked board, open at the top right
    float a = s->ink * (0.10f + 0.06f * g_paperTier);
    if (a <= 0.005f) return;
    Vector2 c = { s->rect.x + s->rect.width / 2, s->rect.y + s->rect.height * 0.55f };
    float R = s->rect.height * 0.52f;
    float rot = g_time * 4.0f;
    for (int k = 0; k < 40; k++) {
        float t0 = k / 40.0f;
        float th = 6.0f + 22.0f * sinf(t0 * 3.14159f);
        DrawRing(c, R - th / 2, R + th / 2, rot + t0 * 320.0f, rot + (k + 1) / 40.0f * 320.0f + 0.5f, 3,
                 ColorAlpha(THEME_SUMI, a * (0.5f + 0.5f * sinf(t0 * 3.14159f))));
    }
}
void zenFxDrawBackdrop(GameState *gameState) {
    if (!IsWindowReady() || g_paper <= 0.001f || gameState == NULL) return;
    float p = g_paper;
    int W = GetScreenWidth(), H = GetScreenHeight();
    float base = 0.86f + 0.14f * g_paperTier;
    DrawRectangle(0, 0, W, H, ColorAlpha(THEME_PAPER, p * base));
    // washi fibre and a warm shade at the edges
    DrawRectangleGradientV(0, 0, W, H / 3, ColorAlpha((Color){ 0xD8, 0xCF, 0xBC, 0xFF }, 0.35f * p), ColorAlpha(THEME_PAPER, 0.0f));
    DrawRectangleGradientV(0, H * 2 / 3, W, H / 3, ColorAlpha(THEME_PAPER, 0.0f), ColorAlpha((Color){ 0xD8, 0xCF, 0xBC, 0xFF }, 0.35f * p));
    unsigned fib = 77u;
    for (int i = 0; i < 46; i++) {
        fib = fib * 1103515245u + 12345u;
        float fx = (float)((fib >> 8) % (unsigned)W), fy = (float)((fib >> 4) % (unsigned)H);
        float len = 40.0f + (float)((fib >> 12) % 160u);
        DrawLineEx((Vector2){ fx, fy }, (Vector2){ fx + len, fy + (float)((fib >> 20) % 9u) - 4.0f }, 1.0f,
                   ColorAlpha(THEME_SUMI, 0.035f * p));
    }
    for (int i = 0; i < ZENFX_SIDES; i++) if (g_side[i].present) drawEnso(&g_side[i]);
    // ink blots drifting up through the paper, faster and darker at the tier
    if (g_particles) {
        int n = (int)((9 + 9 * g_paperTier) * clampf(g_particleScale, 0.3f, 1.5f));
        if (n > ZEN_MAX_BLOTS) n = ZEN_MAX_BLOTS;
        for (int i = 0; i < n; i++) {
            const ZenBlot *b = &g_blots[i];
            // a soft ink bleed: a few overlapping washes, no hard disc
            float r = b->r * (1.0f + 0.12f * sinf(b->phase));
            float a = (0.05f + 0.07f * g_paperTier) * p;
            for (int k = 0; k < 3; k++) {
                float ox = cosf(b->phase * 0.7f + k * 2.1f) * r * 0.45f;
                float oy = sinf(b->phase * 0.5f + k * 2.1f) * r * 0.35f;
                float rk = r * (1.5f - 0.3f * k);
                DrawCircleGradient((Vector2){ b->x + ox, b->y + oy }, rk, ColorAlpha(THEME_SUMI, a * (1.0f + 0.5f * k)),
                                   ColorAlpha(THEME_SUMI, 0.0f));
            }
        }
    }
    // dark tags under the HUD that sits on the background, so it stays readable
    Settings *st = gameState->settings;
    MenuState *m = gameState->menuState;
    float boards[2] = { (float)st->StartX, -1 };
    if (m != NULL && m->whichMenu == gamingMenu && gameState->botState != NULL) boards[1] = (float)gameState->botState->settings->StartX;
    else if (m != NULL && m->whichMenu == multiplayerMenu) boards[1] = (float)gameState->boards->rightBoard->startX;
    for (int i = 0; i < 2; i++) {
        if (boards[i] < 0) continue;
        Rectangle sp = statsPanelRect(boards[i], st);
        hudTag((Rectangle){ sp.x - 18, sp.y - 64, sp.width + 36, sp.height + 78 }, p);
        GameState *g = i == 0 ? gameState : gameState->botState;
        if (g != NULL && g->calloutMain[0] && g->calloutAge < calloutLifetime(g->calloutTier)) {
            Rectangle cr = calloutRect(boards[i], st);
            hudTag(uiInset(cr, -14, -12), p);
        }
    }
    hudTag((Rectangle){ st->ScreenWidth / 2.0f - 82, 6, 164, 52 }, p);
    if (m != NULL) {
        MenuButton *back = m->whichMenu == multiplayerMenu ? m->multiplayerMenu->exit : m->gamingMenu->exit;
        if (back != NULL) hudTag(uiInset(back->rect, -8, -6), p);
        if (m->whichMenu == multiplayerMenu) {
            if (gameState->combatTickerCount > 0) hudTag(uiInset(combatTickerRect(), -10, -6), p);
            if (gameState->networkState != NULL && gameState->networkState->series.format > 1)
                hudTag(uiInset(duelRecordRect(), -10, -6), p);
        }
    }
}

// ---- test and screenshot hook -------------------------------------------------
static const Color STACK_COLORS[7] = { THEME_PIECE_I, THEME_PIECE_O, THEME_PIECE_T, THEME_PIECE_L,
                                       THEME_PIECE_J, THEME_PIECE_S, THEME_PIECE_Z };
static void hookFillRow(Board *b, int y, int hole, unsigned seed) {
    for (int x = 0; x < b->xBlocks; x++) {
        Block *blk = getBlock(b, x, y);
        blk->occupied = x != hole;
        blk->color = STACK_COLORS[(seed + (unsigned)x / 2u) % 7u];
    }
}
void zenFxTestHook(GameState *gameState, int what) {
    GameState *gs = gameState;
    if (what == 6 || what == 7) {   // W-312: the Zen style, Classic / Ink
        if (gs->settings != NULL) gs->settings->ZenStyle = what == 6 ? ZEN_STYLE_CLASSIC : ZEN_STYLE_INK;
        return;
    }
    if (what == 8) {   // W-313: 60 Hz, for the fixed-step demo capture (tools/zen-demo.mjs)
        if (gs->settings != NULL) gs->settings->FrameRate = 60;
        return;
    }
    if (what >= 10) {
        if (gs->botState == NULL) return;
        gs = gs->botState;
        what -= 10;
    }
    Board *b = gs->boards->leftBoard;
    int h = b->yBlocks;
    if (what == 1) {
        if (gs->characterId != CHARACTER_JIAWEI) return;
        if (!gs->zoneActive && gs->abilityCharge < ZEN_COST) gs->abilityCharge = ZEN_COST;
        if (!gs->zoneActive) tryZen(gs);
    } else if (what == 2) {
        if (gs->zoneActive) detonateZone(gs);
    } else if (what == 3 || what == 5) {
        int target = what == 3 ? 1 : (ZEN_TIER_LINES - (gs->zoneActive ? gs->zoneLines : 0));
        if (gs->piecesPlaced < 1) gs->piecesPlaced = 1;
        // full rows a few rows up the stack, so they visibly fly down
        int top = h - (gs->zoneActive ? gs->zoneLines : 0) - 1;
        for (int k = 0; k < target && k < 4; k++) {
            int y = top - 3 - k;
            if (y < BUFFER_ROWS) y = top - k;
            hookFillRow(b, y, -1, (unsigned)(k * 3 + gs->zoneLines));
        }
        int spin = gs->pendingSpinType;
        gs->pendingSpinType = -1;
        clearLines(gs);
        gs->pendingSpinType = spin;
    } else if (what == 4) {
        // a ragged stack, 7 rows over the zen lines, one hole per row
        int bottom = h - (gs->zoneActive ? gs->zoneLines : 0);
        for (int y = 0; y < bottom; y++)
            for (int x = 0; x < b->xBlocks; x++) getBlock(b, x, y)->occupied = false;
        static const int holes[7] = { 3, 7, 1, 8, 4, 6, 2 };
        for (int r = 0; r < 7 && bottom - 1 - r >= BUFFER_ROWS; r++) {
            int y = bottom - 1 - r;
            hookFillRow(b, y, holes[r], (unsigned)r * 2u);
            if (r >= 4) for (int x = 0; x < b->xBlocks; x++) if ((x + r) % 3 == 0) getBlock(b, x, y)->occupied = false;
        }
        applyBufferTint(b, gs->settings);
        if (gs->ghostMino != NULL && gs->mino != NULL) {
            copyMinoPosition(gs->mino, gs->ghostMino);
            softDropGhost(gs);
        }
    }
}
