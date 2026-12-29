// Character portraits, expression swaps and PPT-style cut-in bands (see
// include/view/duelFx.h, VISUAL_DIRECTION 6, design-refs/CUTIN_SPEC.md).
#include "view/duelFx.h"
#include "view/charSelect.h"
#include "view/meters.h"
#include "view/preview.h"
#include "model/board.h"
#include "view/block.h"
#include "view/stats.h"
#include "view/menu.h"
#include "view/results.h"
#include "view/theme.h"
#include "view/ui.h"
#include "view/particles.h"
#include "shared/characters.h"
#include "shared/definitions.h"
#include "shared/settings.h"
#include "net/network.h"
#include "rlgl.h"
#include <math.h>
#include <string.h>
// --- expressions ------------------------------------------------------------
static int resolveFace(const Portrait *p) {
    if (p->final >= 0) return p->final;
    if (p->timedLeft > 0.0f) return p->timedFace;
    return p->danger ? EXPR_DANGER : EXPR_NEUTRAL;
}
static void portraitRefresh(Portrait *p) {
    int f = resolveFace(p);
    if (f != p->face) {
        p->face = f;
        p->swapAge = 0.0f;
    }
}
void portraitReset(Portrait *p) {
    p->face = EXPR_NEUTRAL;
    p->timedFace = EXPR_NEUTRAL;
    p->timedLeft = 0.0f;
    p->danger = false;
    p->final = -1;
    p->swapAge = PORTRAIT_SWAP_TIME;
}
void portraitTrigger(Portrait *p, int expr) {
    if (expr == EXPR_KO || expr == EXPR_WIN) {
        p->final = expr;
    } else if (expr == EXPR_ATTACK || expr == EXPR_HURT) {
        // a fresh event restarts the timer; the same face again does not re-bounce
        p->timedFace = expr;
        p->timedLeft = expr == EXPR_ATTACK ? PORTRAIT_ATTACK_HOLD : PORTRAIT_HURT_HOLD;
    }
    portraitRefresh(p);
}
void portraitSetDanger(Portrait *p, bool danger) {
    p->danger = danger;
    portraitRefresh(p);
}
void portraitTick(Portrait *p, float dt) {
    if (p->timedLeft > 0.0f) {
        p->timedLeft -= dt;
        if (p->timedLeft < 0.0f) p->timedLeft = 0.0f;
    }
    p->swapAge += dt;
    portraitRefresh(p);
}
int portraitFace(const Portrait *p) { return p->face; }
void portraitBounce(const Portrait *p, float *squash, float *lift) {
    *squash = 0.0f;
    *lift = 0.0f;
    float t = p->swapAge;
    if (t < 0.0f || t >= PORTRAIT_SWAP_TIME) return;
    // 4 px squash for the first 50 ms, then a 4 px hop that settles by 120 ms
    const float squashEnd = 0.05f;
    if (t < squashEnd) *squash = PORTRAIT_SQUASH_PX * sinf((float)M_PI * t / squashEnd);
    else *lift = PORTRAIT_SQUASH_PX * sinf((float)M_PI * (t - squashEnd) / (PORTRAIT_SWAP_TIME - squashEnd));
}
bool boardInDanger(const Board *board) {
    if (board == NULL) return false;
    int limit = (board->yBlocks > BUFFER_ROWS ? BUFFER_ROWS : 0) + DANGER_ROWS;
    if (limit > board->yBlocks) limit = board->yBlocks;
    for (int y = 0; y < limit; y++)
        for (int x = 0; x < board->xBlocks; x++)
            if (getBlock((Board *)board, x, y)->occupied) return true;
    return false;
}
// --- cut-in rules -------------------------------------------------------------
bool cutinAttackTriggered(int characterId, int linesSent, bool perfectClear, bool spell) {
    if (!charArtHasCutins(characterId)) return false;
    return linesSent >= CUTIN_ATTACK_LINES || perfectClear || spell;
}
bool cutinHurtTriggered(int characterId, int linesHit) {
    return charArtHasCutins(characterId) && linesHit >= CUTIN_HURT_LINES;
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
    // the column: from the screen edge (side 0) or the left side's next panel,
    // to the stamina candle, with a little air either way
    float colR = out->board.x - METER_COLUMN_W - 6.0f;
    float colL = 0.0f;
    if (side == 1) {
        const Board *left = sideBoard(gs, 0);
        Rectangle lb = boardRect(left, bs);
        colL = lb.x + lb.width;
        const PreviewCol *pc = gs->previewCol;
        for (int i = 0; pc != NULL && i < pc->size; i++) {
            Rectangle r = pc->previews[i].rect;
            if (r.x + r.width > colL) colL = r.x + r.width;
        }
        colL += 8.0f;
    }
    Rectangle callout = calloutRect(out->board.x, s);
    Rectangle stats = statsPanelRect(out->board.x, s);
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
    float p = fminf(PORTRAIT_MAX, fminf(h, colR - colL));
    out->portrait = (Rectangle){ colR - p, bottom - p, p, p };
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
int volleyPath(Vector2 from, Vector2 to, Vector2 *out, int maxOut) {
    if (maxOut < 2) return 0;
    // a quadratic arc peaking a little above the higher end
    float dx = fabsf(to.x - from.x);
    float peak = fminf(from.y, to.y) - fmaxf(36.0f, dx * 0.10f);
    Vector2 ctrl = { (from.x + to.x) / 2, 2 * peak - (from.y + to.y) / 2 };
    int n = maxOut < 32 ? maxOut : 32;
    for (int i = 0; i < n; i++) {
        float t = (float)i / (n - 1), u = 1 - t;
        out[i] = (Vector2){ u * u * from.x + 2 * u * t * ctrl.x + t * t * to.x,
                            u * u * from.y + 2 * u * t * ctrl.y + t * t * to.y };
    }
    return n;
}
// --- runtime state --------------------------------------------------------------
typedef struct Band {
    int kind;
    float t;
    bool skipWipe;     // re-triggered while open: no new wipe
} Band;
#define VOLLEY_PATH_MAX 32
typedef struct Projectile {
    bool active;
    int from, to, character;
    float t, flight;
    float size;
    int n;
    Vector2 pts[VOLLEY_PATH_MAX];
    float cum[VOLLEY_PATH_MAX];
} Projectile;
typedef struct Side {
    bool present;
    int character;
    Portrait portrait;
    Band band;
    int launched;
    bool hurtPending;
    float hurtWait;
    int lastSpells, lastPCs;
    DuelGeom geom;
    RenderTexture2D rt;
} Side;
#define MAX_PROJECTILES 20
static Side g_side[DUEL_SIDES];
static Projectile g_proj[MAX_PROJECTILES];
static bool g_synced;           // counters read since the last reset
static bool g_cutins = true;
static bool g_fancy = true;      // speed lines and thread trails (off with particles off)
static bool g_shake = true;
static float g_prevCountdown, g_prevElapsed;
static bool g_prevDead;
static int g_prevMenu = -1;
void duelFxReset(void) {
    for (int i = 0; i < DUEL_SIDES; i++) {
        Side *s = &g_side[i];
        portraitReset(&s->portrait);
        s->band = (Band){ 0 };
        s->launched = 0;
        s->hurtPending = false;
        s->hurtWait = 0.0f;
    }
    for (int i = 0; i < MAX_PROJECTILES; i++) g_proj[i].active = false;
    g_synced = false;
}
static float bandLength(int kind) { return kind == CUTIN_ATTACK ? CUTIN_ATTACK_LEN : CUTIN_HURT_LEN; }
static float bandOpenTime(int kind) { return kind == CUTIN_ATTACK ? 0.12f : 0.10f; }
static float bandCloseStart(int kind) { return kind == CUTIN_ATTACK ? 1.10f : 0.90f; }
// The band covers the portrait, so the face it shows stays on for a moment
// after the band closes.
#define PORTRAIT_AFTER_BAND 0.8f
static void bandStart(int side, int kind) {
    Side *s = &g_side[side];
    Band *b = &s->band;
    bool open = b->kind != CUTIN_NONE && b->t < bandLength(b->kind);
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
    Portrait *p = &s->portrait;
    p->timedFace = kind == CUTIN_ATTACK ? EXPR_ATTACK : EXPR_HURT;
    float hold = bandLength(kind) - b->t + PORTRAIT_AFTER_BAND;
    if (p->timedLeft < hold) p->timedLeft = hold;
    portraitRefresh(p);
}
static bool canCutin(int side) {
    return g_cutins && g_side[side].present && g_side[1 - side].present;
}
static void attackEvent(int side, int lines, bool pc, bool spell) {
    Side *s = &g_side[side];
    if (!s->present) return;
    portraitTrigger(&s->portrait, EXPR_ATTACK);
    if (canCutin(side) && cutinAttackTriggered(s->character, lines, pc, spell)) bandStart(side, CUTIN_ATTACK);
}
void duelFxSent(int side, int lines) {
    if (side < 0 || side >= DUEL_SIDES || lines < CUTIN_ATTACK_LINES) return;
    attackEvent(side, lines, false, false);
}
void duelFxSpell(int side) {
    if (side >= 0 && side < DUEL_SIDES) attackEvent(side, 0, false, true);
}
void duelFxPerfectClear(int side) {
    if (side >= 0 && side < DUEL_SIDES) attackEvent(side, 0, true, false);
}
void duelFxHit(int side, int lines) {
    if (side < 0 || side >= DUEL_SIDES || lines <= 0) return;
    Side *s = &g_side[side];
    if (!s->present) return;
    portraitTrigger(&s->portrait, EXPR_HURT);
    if (!canCutin(side) || !cutinHurtTriggered(s->character, lines)) return;
    // the attacker's volley is on its way: the hurt band waits for the first piece
    const Band *ab = &g_side[1 - side].band;
    bool volleyComing = ab->kind == CUTIN_ATTACK && ab->t < bandCloseStart(CUTIN_ATTACK) &&
                        g_side[1 - side].geom.valid && s->geom.valid;
    if (volleyComing) {
        s->hurtPending = true;
        s->hurtWait = 1.8f;   // fallback if no piece ever lands
    } else {
        bandStart(side, CUTIN_HURT);
    }
}
// --- poses ----------------------------------------------------------------------
static float clamp01(float x) { return x < 0 ? 0 : (x > 1 ? 1 : x); }
static float easeOutCubic(float x) { x = clamp01(x); return 1 - powf(1 - x, 3); }
static float easeInCubic(float x) { x = clamp01(x); return x * x * x; }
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
    float size = h * 1.38f;
    float restCx = outerLeft ? w * 0.40f : w * 0.60f;
    float out = outerLeft ? -1.0f : 1.0f;            // towards the outer edge
    float travel = w * 0.42f + size * 0.5f + 8.0f;   // fully off the band
    float t = b->t, dx = 0.0f, dy = 0.0f;
    if (b->kind == CUTIN_ATTACK) {
        float in = b->skipWipe ? 1.0f : easeOutBack((t - 0.08f) / 0.22f);
        dx = out * (1.0f - in) * travel;
        if (t >= 0.30f && t < 0.42f && g_shake) dx += 4.0f * sinf((t - 0.30f) * 2.0f * (float)M_PI * 25.0f);
        if (t >= 0.30f) dy = 2.0f * sinf((t - 0.30f) * 2.0f * (float)M_PI * 1.4f);
        if (t > 1.10f) dx += out * easeInCubic((t - 1.10f) / 0.18f) * travel;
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
        if (t > 0.90f) dx += out * easeInCubic((t - 0.90f) / 0.18f) * travel;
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
// The point the volley leaves from (side's attack pose) or lands on (its band).
static Vector2 bandPoint(int side, bool launch) {
    Side *s = &g_side[side];
    const DuelGeom *g = &s->geom;
    const CharArtInfo *a = charArtInfo(s->character);
    if (launch && a != NULL) {
        Pose p = bandPose(&s->band, g->slot.width, g->slot.height, g->outerLeft);
        return (Vector2){ g->slot.x + p.dest.x + a->launch.x * p.dest.width,
                          g->slot.y + p.dest.y + a->launch.y * p.dest.height };
    }
    float cx = g->outerLeft ? 0.42f : 0.58f;
    return (Vector2){ g->slot.x + g->slot.width * cx, g->slot.y + g->slot.height * 0.52f };
}
static void launchPiece(int from) {
    int to = 1 - from;
    Side *a = &g_side[from], *b = &g_side[to];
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
    p->size = a->geom.slot.height * 0.22f;
    p->n = volleyPath(bandPoint(from, true), bandPoint(to, false), p->pts, VOLLEY_PATH_MAX);
    p->cum[0] = 0.0f;
    for (int i = 1; i < p->n; i++) {
        float dx = p->pts[i].x - p->pts[i - 1].x, dy = p->pts[i].y - p->pts[i - 1].y;
        p->cum[i] = p->cum[i - 1] + sqrtf(dx * dx + dy * dy);
    }
    p->flight = CUTIN_VOLLEY_FLIGHT;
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
void duelFxAdvance(float dt) {
    for (int i = 0; i < DUEL_SIDES; i++) {
        Side *s = &g_side[i];
        portraitTick(&s->portrait, dt);
        Band *b = &s->band;
        if (b->kind != CUTIN_NONE) {
            b->t += dt;
            if (b->kind == CUTIN_ATTACK) {
                while (s->launched < CUTIN_VOLLEY_COUNT &&
                       b->t >= CUTIN_VOLLEY_START + s->launched * CUTIN_VOLLEY_GAP && b->t < bandCloseStart(CUTIN_ATTACK)) {
                    launchPiece(i);
                    s->launched++;
                }
            }
            if (b->t >= bandLength(b->kind)) *b = (Band){ 0 };
        }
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
            Side *target = &g_side[p->to];
            if (target->hurtPending) {
                target->hurtPending = false;
                bandStart(p->to, CUTIN_HURT);
            }
        }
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
void duelFxFrame(GameState *gs, float dt) {
    if (gs == NULL || gs->menuState == NULL) return;
    WhichMenu m = gs->menuState->whichMenu;
    bool match = m == gamingMenu || m == multiplayerMenu;
    // a new match, round or restart: fresh faces, no bands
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
    for (int i = 0; i < DUEL_SIDES; i++) {
        Side *s = &g_side[i];
        bool present;
        int c = sideCharacter(gs, i, &present);
        if (c != s->character) {
            s->band = (Band){ 0 };
            s->hurtPending = false;
        }
        s->character = c;
        s->present = present;
        duelGeom(gs, i, &s->geom);
    }
    // danger: the stack in the top rows (no sound, ever)
    portraitSetDanger(&g_side[0].portrait, !gs->dead && boardInDanger(gs->boards->leftBoard));
    if (bot != NULL) portraitSetDanger(&g_side[1].portrait, !bot->dead && boardInDanger(bot->boards->leftBoard));
    else if (m == multiplayerMenu) portraitSetDanger(&g_side[1].portrait, boardInDanger(gs->boards->rightBoard));
    // results
    if (m == gamingMenu) {
        if (gs->dead) {
            portraitTrigger(&g_side[0].portrait, EXPR_KO);
            if (bot != NULL) portraitTrigger(&g_side[1].portrait, EXPR_WIN);
        } else if (bot != NULL && bot->dead) {
            portraitTrigger(&g_side[1].portrait, EXPR_KO);
            portraitTrigger(&g_side[0].portrait, EXPR_WIN);
        }
    } else if (gs->networkState != NULL) {
        const Series *se = &gs->networkState->series;
        if ((se->phase == MATCH_ROUND_OVER || se->phase == MATCH_SERIES_OVER) && se->lastWinner >= 0) {
            bool selfWon = se->lastWinner == netSelfSide(gs->networkState);
            portraitTrigger(&g_side[0].portrait, selfWon ? EXPR_WIN : EXPR_KO);
            portraitTrigger(&g_side[1].portrait, selfWon ? EXPR_KO : EXPR_WIN);
        } else if (gs->dead) {
            portraitTrigger(&g_side[0].portrait, EXPR_KO);
        }
    }
    // spells and perfect clears (the bot's too; an online opponent's are not sent)
    GameState *src[DUEL_SIDES] = { gs, bot };
    for (int i = 0; i < DUEL_SIDES; i++) {
        Side *s = &g_side[i];
        if (src[i] == NULL) continue;
        int spells = src[i]->spellCasts, pcs = src[i]->perfectClears;
        if (g_synced && !src[i]->dead) {
            if (spells > s->lastSpells) duelFxSpell(i);
            if (pcs > s->lastPCs) duelFxPerfectClear(i);
        }
        s->lastSpells = spells;
        s->lastPCs = pcs;
    }
    g_synced = true;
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
void duelFxPrerender(const GameState *gs) {
    (void)gs;
    if (!IsWindowReady()) return;
    for (int i = 0; i < DUEL_SIDES; i++) {
        Side *s = &g_side[i];
        const Band *b = &s->band;
        if (b->kind == CUTIN_NONE || !s->geom.valid) continue;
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
        if (g_fancy) drawSpeedLines(s->character, (float)w, (float)h, b->t, s->geom.outerLeft);
        Pose p = bandPose(b, (float)w, (float)h, s->geom.outerLeft);
        Texture2D pose = b->kind == CUTIN_ATTACK ? tex->cutinAttack : tex->cutinHurt;
        if (pose.id != 0) {
            Rectangle dst = { p.dest.x + p.dest.width / 2, p.dest.y + p.dest.height / 2, p.dest.width, p.dest.height };
            DrawTexturePro(pose, (Rectangle){ 0, 0, (float)pose.width, (float)pose.height }, dst,
                           (Vector2){ p.dest.width / 2, p.dest.height / 2 }, p.rotation, WHITE);
        }
        // a glint on the book while the volley leaves
        if (b->kind == CUTIN_ATTACK && g_fancy && tex->sparkle.id != 0 && b->t > 0.30f && b->t < 1.10f) {
            float tw = 0.5f + 0.5f * sinf(b->t * 18.0f);
            float sz = h * 0.16f * (0.7f + 0.3f * tw);
            Vector2 c = { p.dest.x + art->launch.x * p.dest.width, p.dest.y + (art->launch.y - 0.08f) * p.dest.height };
            DrawTexturePro(tex->sparkle, (Rectangle){ 0, 0, (float)tex->sparkle.width, (float)tex->sparkle.height },
                           (Rectangle){ c.x, c.y, sz, sz }, (Vector2){ sz / 2, sz / 2 }, b->t * 90.0f, ColorAlpha(WHITE, 0.6f + 0.4f * tw));
        }
        if (b->kind == CUTIN_HURT && tex->impact.id != 0) {
            // three stars over the face, 50 ms apart: 0.3 -> 1.0, +60 degrees, fading out
            static const float off[3][2] = { { -0.17f, -0.13f }, { 0.10f, -0.03f }, { -0.30f, 0.13f } };
            Vector2 face = { p.dest.x + art->face.x * p.dest.width, p.dest.y + art->face.y * p.dest.height };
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
#define VOLLEY_WELL_ALPHA 0.45f
static void drawProjectiles(void) {
    for (int i = 0; i < MAX_PROJECTILES; i++) {
        const Projectile *p = &g_proj[i];
        if (!p->active || p->n < 2) continue;
        const CharArtTextures *tex = charArtTextures(p->character);
        if (tex == NULL || tex->projectile.id == 0) continue;
        float u = p->t / p->flight, angle;
        Vector2 pos = pieceAt(p, u, &angle);
        if (g_fancy && tex->trail.id != 0 && !CheckCollisionPointRec(pos, g_side[0].geom.well) &&
            !CheckCollisionPointRec(pos, g_side[1].geom.well)) {
            float len = p->size * 2.6f, th = p->size * 0.42f;
            DrawTexturePro(tex->trail, (Rectangle){ 0, 0, (float)tex->trail.width, (float)tex->trail.height },
                           (Rectangle){ pos.x, pos.y, len, th }, (Vector2){ len, th / 2 }, angle * RAD2DEG,
                           ColorAlpha(WHITE, 0.85f * (1.0f - 0.6f * u)));
        }
        // over a live well the piece goes see-through, so the stack under it stays readable
        bool overWell = CheckCollisionPointRec(pos, g_side[0].geom.well) || CheckCollisionPointRec(pos, g_side[1].geom.well);
        float w = p->size, h = p->size * tex->projectile.height / (float)tex->projectile.width;
        DrawTexturePro(tex->projectile, (Rectangle){ 0, 0, (float)tex->projectile.width, (float)tex->projectile.height },
                       (Rectangle){ pos.x, pos.y, w, h }, (Vector2){ w / 2, h / 2 }, 540.0f * u,
                       ColorAlpha(WHITE, overWell ? VOLLEY_WELL_ALPHA : 1.0f));
    }
}
void duelFxDrawBands(const GameState *gs) {
    (void)gs;
    if (!IsWindowReady()) return;
    for (int i = 0; i < DUEL_SIDES; i++) {
        const Side *s = &g_side[i];
        if (s->band.kind == CUTIN_NONE || !s->geom.valid || s->rt.id == 0) continue;
        if (charArtTextures(s->character) == NULL) continue;
        float open = bandOpenFrac(&s->band);
        if (open <= 0.001f) continue;
        Vector2 c[4];
        cutinBandShape(s->geom.slot, s->geom.outerLeft, open, c);
        drawBandQuad(s, c);
        for (int k = 0; k < 4; k++) DrawLineEx(c[k], c[(k + 1) % 4], 3.0f, WHITE);
    }
    drawProjectiles();
}
// Crest seal for a character without art (the duel card's placeholder).
static void drawPortraitCrest(int character, Rectangle r) {
    CharacterDef def;
    getPredefinedCharacter(character, &def);
    if (def.characterId != character) return;
    float rad = fminf(r.width, r.height) * 0.30f;
    drawCharCrest(&def, (Vector2){ r.x + r.width / 2, r.y + r.height - rad - 12.0f }, rad, false);
}
void duelFxDrawPortraits(const GameState *gs) {
    if (!IsWindowReady() || gs == NULL || gs->menuState == NULL) return;
    WhichMenu m = gs->menuState->whichMenu;
    for (int i = 0; i < DUEL_SIDES; i++) {
        const Side *s = &g_side[i];
        if (!s->present || !s->geom.valid || s->character <= 0) continue;
        Color accent = uiCharacterColor(s->character, THEME_GOLD);
        // the results card: the full body, win or lose pose, beside it
        if (i == 0 && m == gamingMenu && resultsCardVisible(gs) && charArtHasSprites(s->character)) {
            Rectangle box = resultsFigureBox(gs);
            if (box.height > 0) {
                float in = fminf(1.0f, (gs->resultsAge - RESULTS_DELAY) / 0.18f);
                float ease = 1.0f - (1.0f - in) * (1.0f - in);
                box.y += (1.0f - ease) * 16.0f;
                charArtDrawFull(s->character, portraitFace(&s->portrait), box, ColorAlpha(WHITE, ease));
                continue;
            }
        }
        Rectangle r = s->geom.portrait;
        // the cut-in band takes the portrait's place: it fades out while the band is up
        float shown = 1.0f;
        if (s->band.kind != CUTIN_NONE && s->rt.id != 0) shown = 1.0f - bandOpenFrac(&s->band);
        if (shown <= 0.01f) continue;
        if (!charArtHasSprites(s->character)) {
            drawPortraitCrest(s->character, r);
            continue;
        }
        float squash, lift;
        portraitBounce(&s->portrait, &squash, &lift);
        // a soft plate in the character's colour; the bust is clipped to it, its
        // cut-off chest running out of the plate's bottom edge
        uiPanel(r, 14.0f, ColorAlpha(THEME_PANEL, 0.55f * shown), ColorAlpha(accent, 0.45f * shown), 1.5f);
        float over = r.height * 0.06f;
        Rectangle dest = { r.x - squash / 2, r.y - lift + squash, r.width + squash, r.height + over - squash };
        BeginScissorMode((int)r.x, (int)r.y, (int)r.width, (int)r.height);
        charArtDrawBust(s->character, portraitFace(&s->portrait), dest,
                        ColorAlpha(s->portrait.face == EXPR_KO ? (Color){ 200, 196, 214, 255 } : WHITE, shown));
        EndScissorMode();
    }
}
void duelFxUnload(void) {
    for (int i = 0; i < DUEL_SIDES; i++) {
        if (g_side[i].rt.id != 0) UnloadRenderTexture(g_side[i].rt);
        g_side[i].rt = (RenderTexture2D){ 0 };
    }
    charArtUnloadAll();
}
int duelFxFace(int side) { return side >= 0 && side < DUEL_SIDES ? g_side[side].portrait.face : EXPR_NEUTRAL; }
int duelFxBandKind(int side) { return side >= 0 && side < DUEL_SIDES ? g_side[side].band.kind : CUTIN_NONE; }
float duelFxBandTime(int side) { return side >= 0 && side < DUEL_SIDES ? g_side[side].band.t : 0.0f; }
int duelFxCharacter(int side) { return side >= 0 && side < DUEL_SIDES ? g_side[side].character : 0; }
bool duelFxHurtPending(int side) { return side >= 0 && side < DUEL_SIDES && g_side[side].hurtPending; }
int duelFxProjectiles(void) {
    int n = 0;
    for (int i = 0; i < MAX_PROJECTILES; i++) n += g_proj[i].active;
    return n;
}
