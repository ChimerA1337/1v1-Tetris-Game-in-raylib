// W-391: the round end, "The last firework". See include/view/roundEnd.h and
// design-refs/ROUND_END_SPEC.md (section numbers below are the spec's).
#include "view/roundEnd.h"
#include "view/charArt.h"
#include "view/duelFx.h"
#include "view/fonts.h"
#include "view/layout.h"
#include "view/particles.h"
#include "view/results.h"
#include "view/scoreCard.h"
#include "view/theme.h"
#include "view/ui.h"
#include "view/block.h"
#include "view/menu.h"
#include "model/minos.h"
#include "model/botSeries.h"
#include "net/network.h"
#include "shared/audio.h"
#include "shared/characters.h"
#include "shared/definitions.h"
#include "shared/settings.h"
#include "rlgl.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#define SEAL_RED (Color){ 0xC8, 0x38, 0x2E, 0xFF }
#define MAX_CELLS 1024
#define PAPER_CAP 96
static float clamp01(float x) { return x < 0 ? 0 : (x > 1 ? 1 : x); }
static float easeOut(float x) { x = clamp01(x); return 1 - (1 - x) * (1 - x); }
static float easeInOut(float x) { x = clamp01(x); return x * x * (3 - 2 * x); }
static float outBack(float x) {
    x = clamp01(x);
    const float c1 = 1.70158f, c3 = c1 + 1;
    return 1 + c3 * powf(x - 1, 3) + c1 * powf(x - 1, 2);
}
// A stable pseudo-random number in [0, 1) for (a, b): every particle is a
// function of its index and the clock, so pause holds it and nothing is stored.
static float hrand(unsigned a, unsigned b) {
    unsigned h = a * 0x9E3779B1u ^ (b + 0x7F4A7C15u) * 0x85EBCA77u;
    h ^= h >> 15; h *= 0x2C1B3C6Du; h ^= h >> 12; h *= 0x297A2D39u; h ^= h >> 15;
    return (h & 0xFFFFFFu) / 16777216.0f;
}
// Position after t seconds from p0 at v0 with linear drag and gravity (+y down).
static Vector2 ballistic(Vector2 p0, Vector2 v0, float drag, float g, float t) {
    if (drag <= 0.0f) return (Vector2){ p0.x + v0.x * t, p0.y + v0.y * t + 0.5f * g * t * t };
    float f = (1.0f - expf(-drag * t)) / drag;
    return (Vector2){ p0.x + v0.x * f, p0.y + g * t / drag + (v0.y - g / drag) * f };
}
// --- who won, and when ----------------------------------------------------------
RoundEndView roundEndView(const GameState *gs) {
    RoundEndView v = { 0 };
    if (gs == NULL || gs->menuState == NULL) return v;
    WhichMenu m = gs->menuState->whichMenu;
    if (m == gamingMenu) {
        const GameState *bot = gs->botState;
        if (bot == NULL || (!gs->dead && !bot->dead)) return v;
        v.active = true;
        v.winner = gs->dead ? 1 : 0;   // a double KO goes to the bot, as the series scores it
        v.doubleKo = gs->dead && bot->dead;
        v.forfeit = gs->dead && gs->forfeited;
        v.t = gs->resultsAge;
        const Series *s = &gs->botSeries.series;
        v.series = botSeriesActive(gs);
        if (!v.series) v.final = true;
        else if (s->phase == MATCH_SERIES_OVER) v.final = true;
        else if (s->phase == MATCH_PLAYING)   // the KO frame, before botSeriesTick scores it
            v.final = s->wins[v.winner == 0 ? BOT_SERIES_PLAYER : BOT_SERIES_BOT] + 1 >= seriesWinsNeeded(s->format);
        return v;
    }
    if (m == multiplayerMenu && gs->networkState != NULL) {
        const NetworkState *n = gs->networkState;
        const Series *s = &n->series;
        if ((s->phase != MATCH_ROUND_OVER && s->phase != MATCH_SERIES_OVER) || s->lastWinner < 0) return v;
        v.active = true;
        v.winner = s->lastWinner == netSelfSide(n) ? 0 : 1;
        v.t = s->phaseTime;
        v.final = s->phase == MATCH_SERIES_OVER;
        v.series = s->format > 1;
        v.forfeit = n->lastRoundReason == ROUND_REASON_FORFEIT;
    }
    return v;
}
float roundEndCardDelay(const GameState *gs) {
    if (gs == NULL || gs->botState == NULL) return RESULTS_DELAY;   // solo stays as it was (D7)
    return botSeriesActive(gs) ? ROUND_END_FINAL_CARD_AT : ROUND_END_CARD_AT;
}
float roundEndFinalCardGrow(float t) { return easeInOut((t - ROUND_END_FINAL_CARD_AT) / 0.25f); }
// --- geometry -----------------------------------------------------------------
static const Board *sideBoard(const GameState *gs, int side) {
    if (gs == NULL || gs->menuState == NULL || gs->boards == NULL) return NULL;
    WhichMenu m = gs->menuState->whichMenu;
    if (side == 0) return (m == gamingMenu || m == multiplayerMenu) ? gs->boards->leftBoard : NULL;
    if (m == gamingMenu && gs->botState != NULL) return gs->botState->boards->leftBoard;
    if (m == multiplayerMenu) return gs->boards->rightBoard;
    return NULL;
}
static int sideCharacter(const GameState *gs, int side) {
    if (side == 0) return gs->characterId;
    WhichMenu m = gs->menuState->whichMenu;
    if (m == gamingMenu && gs->botState != NULL) return gs->botState->characterId;
    if (m == multiplayerMenu && gs->menuState->mpCharMenu != NULL) return gs->menuState->mpCharMenu->peerChar;
    return 0;
}
// Everything a side's sequence needs, recomputed every frame from the board.
typedef struct Geo {
    bool valid;
    float B, u;          // block size; vertical scale for a well shorter than 20 rows
    float in;            // +1 on the left board (the screen's centre is to the right), -1 on the right
    Rectangle board, well;
    Vector2 P;
    float colL, colR;
    Vector2 koFeet, winFeet;
    float koH, winH;
    Vector2 koChest, winChest;
    float medal;         // medallion diameter
    Vector2 stampC;
    float stampSize, stampRot;
    Rectangle banner;    // at rest, unrotated
} Geo;
static bool geoFor(const GameState *gs, int side, Geo *g) {
    memset(g, 0, sizeof(*g));
    const Board *b = sideBoard(gs, side);
    if (b == NULL || gs->settings == NULL) return false;
    float B = (float)gs->settings->BlockSize;
    int buf = b->yBlocks > BUFFER_ROWS ? BUFFER_ROWS : 0;
    g->B = B;
    g->board = (Rectangle){ (float)b->startX, (float)b->startY, b->xBlocks * B, b->yBlocks * B };
    g->well = (Rectangle){ (float)b->startX, b->startY + buf * B, b->xBlocks * B, (b->yBlocks - buf) * B };
    Rectangle W = g->well;
    if (W.width < 3 * B || W.height < 8 * B) return false;
    float u = fminf(1.0f, W.height / (20.0f * B));
    g->u = u;
    g->in = side == 0 ? 1.0f : -1.0f;
    float cx = W.x + W.width / 2;
    g->P = (Vector2){ cx, g->board.y + 2 * B };
    g->colL = W.x - 3 * B;
    g->colR = W.x + W.width + 3 * B;
    g->koFeet = (Vector2){ cx, W.y + 11.5f * B * u };
    g->winFeet = (Vector2){ cx, W.y + 15.5f * B * u };
    g->koH = 11 * B * u;
    g->winH = 12 * B * u;
    g->koChest = (Vector2){ cx, W.y + 7 * B * u };
    g->winChest = (Vector2){ cx, W.y + 9.5f * B * u };
    g->medal = fminf(7 * B * u, W.width - 0.5f * B);
    g->stampSize = 5.5f * B * u;
    g->stampC = (Vector2){ cx + 0.8f * B * g->in, W.y + 13.6f * B * u };
    g->stampRot = -10.0f * g->in;
    // the tenugui: 11 B wide by the spec, but kept over its own board, swing
    // included, so it never covers the meter, the hold or the next queue
    float bw = fminf(11 * B, (W.width - 2.0f) / 1.045f), bh = bw * 4.0f / 11.0f;
    g->banner = (Rectangle){ cx - bw / 2, W.y - 0.8f * B, bw, bh };
    g->valid = true;
    return true;
}
static Rectangle rotatedBounds(Vector2 c, float w, float h, float deg) {
    float a = fabsf(deg) * DEG2RAD;
    float bw = w * cosf(a) + h * sinf(a), bh = w * sinf(a) + h * cosf(a);
    return (Rectangle){ c.x - bw / 2, c.y - bh / 2, bw, bh };
}
static Rectangle unionRect(Rectangle a, Rectangle b) {
    if (a.width <= 0) return b;
    float x0 = fminf(a.x, b.x), y0 = fminf(a.y, b.y);
    float x1 = fmaxf(a.x + a.width, b.x + b.width), y1 = fmaxf(a.y + a.height, b.y + b.height);
    return (Rectangle){ x0, y0, x1 - x0, y1 - y0 };
}
// --- the speech bubble's text -------------------------------------------------------
#define BUBBLE_WRAP 14
static int utf8Len(const char *s, int bytes) {
    int n = 0;
    for (int i = 0; i < bytes; i++) if (((unsigned char)s[i] & 0xC0) != 0x80) n++;
    return n;
}
// Word-wraps at BUBBLE_WRAP characters, 2 lines at most. Returns the line count.
static int wrapLine(const char *text, char out[2][64]) {
    out[0][0] = out[1][0] = '\0';
    int line = 0;
    const char *p = text;
    while (*p && line < 2) {
        while (*p == ' ') p++;
        const char *start = p, *lastSpace = NULL, *q = p;
        while (*q && utf8Len(start, (int)(q - start)) < BUBBLE_WRAP) {
            if (*q == ' ') lastSpace = q;
            q++;
            while (((unsigned char)*q & 0xC0) == 0x80) q++;
        }
        const char *end = q;
        if (*q && *q != ' ' && lastSpace != NULL && line == 0) end = lastSpace;
        if (line == 1 && *q) end = q;   // the second line takes the rest it can
        int len = (int)(end - start);
        if (len > 63) len = 63;
        memcpy(out[line], start, (size_t)len);
        out[line][len] = '\0';
        while (len > 0 && out[line][len - 1] == ' ') out[line][--len] = '\0';
        if (len > 0) line++;
        p = end;
    }
    return line > 0 ? line : 1;
}
static const char *bubbleText(const GameState *gs, int side, const RoundEndView *v) {
    bool won = side == v->winner;
    if (!won && v->forfeit) return "Next time!";
    return charArtLine(sideCharacter(gs, side), won);
}
static Rectangle bubbleRect(const Geo *g, const char *text, bool won, float poseTop) {
    char lines[2][64];
    int n = wrapLine(text, lines);
    float fs = 0.75f * g->B, pad = 0.4f * g->B;
    float tw = fmaxf(uiTextWidth(FACE_UI_BOLD, lines[0], fs), n > 1 ? uiTextWidth(FACE_UI_BOLD, lines[1], fs) : 0.0f);
    float w = tw + 2 * pad, h = 1.25f * g->B * n;
    float y = won ? fmaxf(g->banner.y + g->banner.height + 0.2f * g->B, poseTop + 0.2f * g->B) : poseTop + 0.2f * g->B;
    float x = g->in > 0 ? g->well.x + g->well.width - 0.2f * g->B - w : g->well.x + 0.2f * g->B;
    // inside the board frame
    if (x < g->board.x) x = g->board.x;
    if (x + w > g->board.x + g->board.width) x = g->board.x + g->board.width - w;
    if (y < g->board.y) y = g->board.y;
    return (Rectangle){ x, y, w, h };
}
// --- layout (rest positions; the tests sweep these) --------------------------------
static Rectangle poseRest(int character, Vector2 feet, float h, float rotLo, float rotHi, float dyLo, float dyHi,
                          float sx, float sy) {
    Rectangle a, b, c, d;
    charArtDrawFigure(character, EXPR_KO, (Vector2){ feet.x, feet.y + dyLo }, h, sx, sy, rotLo, false, WHITE, &a);
    charArtDrawFigure(character, EXPR_KO, (Vector2){ feet.x, feet.y + dyHi }, h, sx, sy, rotHi, false, WHITE, &b);
    charArtDrawFigure(character, EXPR_KO, (Vector2){ feet.x, feet.y + dyLo }, h, sx, sy, rotHi, false, WHITE, &c);
    charArtDrawFigure(character, EXPR_KO, (Vector2){ feet.x, feet.y + dyHi }, h, sx, sy, rotLo, false, WHITE, &d);
    return unionRect(unionRect(a, b), unionRect(c, d));
}
bool roundEndLayout(const GameState *gs, int side, int character, RoundEndLayout *out) {
    memset(out, 0, sizeof(*out));
    Geo g;
    if (!geoFor(gs, side, &g)) return false;
    out->B = g.B;
    out->board = g.board;
    out->well = g.well;
    out->burst = g.P;
    out->columnL = g.colL;
    out->columnR = g.colR;
    float B = g.B;
    // the KO pose sways -4 +- 2 degrees and 0.08 B; the win pose hops 0.12 B and squashes
    out->koPose = poseRest(character, g.koFeet, g.koH, -6.0f, -2.0f, -0.08f * B, 0.08f * B, 1.0f, 1.0f);
    out->winPose = unionRect(poseRest(character, g.winFeet, g.winH, 0.0f, 0.0f, -0.12f * B, 0.0f, 1.0f, 1.0f),
                             poseRest(character, g.winFeet, g.winH, 0.0f, 0.0f, 0.0f, 0.0f, 1.04f, 0.96f));
    out->koMedal = rotatedBounds((Vector2){ g.koChest.x, g.koChest.y }, g.medal, g.medal, 16.0f);
    out->koMedal.y -= 0.08f * B;
    out->koMedal.height += 0.16f * B + 0.4f * B;   // the orbiting stars over its top edge
    out->koMedal.y -= 0.4f * B;
    out->winMedal = rotatedBounds(g.winChest, g.medal, g.medal, 3.0f);
    out->winMedal.y -= 0.12f * B;
    out->winMedal.height += 0.12f * B;
    Rectangle stamp = rotatedBounds(g.stampC, g.stampSize, g.stampSize, g.stampRot);
    float dots = g.stampSize / 2 + 1.0f * B;
    out->stamp = unionRect(stamp, (Rectangle){ g.stampC.x - dots, g.stampC.y - dots, 2 * dots, 2 * dots });
    // the banner swings up to 7 degrees about its top centre, then sways 1.2
    Rectangle br = g.banner;
    float a = 7.0f * DEG2RAD;
    float sw = br.width * cosf(a) + br.height * sinf(a), sh = br.width * sinf(a) + br.height * cosf(a);
    out->banner = (Rectangle){ br.x + br.width / 2 - sw / 2, br.y, sw, sh };
    float winTop = charArtInfo(character) != NULL ? out->winPose.y : g.winChest.y - g.medal / 2;
    float koTop = charArtInfo(character) != NULL ? out->koPose.y + 0.08f * B : g.koChest.y - g.medal / 2;
    RoundEndView v = roundEndView(gs);
    out->koBubble = bubbleRect(&g, v.active && !(side == v.winner) && v.forfeit ? "Next time!" : charArtLine(character, false),
                               false, koTop);
    out->winBubble = bubbleRect(&g, charArtLine(character, true), true, winTop);
    out->koBubble.y -= 0.08f * B;
    out->koBubble.height += 0.16f * B;
    out->winBubble.y -= 0.12f * B;
    out->winBubble.height += 0.12f * B;
    out->valid = true;
    return true;
}
// --- the round chip ---------------------------------------------------------------
static bool chipObstacle(const char *name) {
    static const char *const skip[] = { "cut-in band", "surge", "chat column", "garbage edge glow",
                                        "foresight outline" };
    for (size_t i = 0; i < sizeof(skip) / sizeof(skip[0]); i++)
        if (strstr(name, skip[i]) != NULL) return false;
    return true;
}
Rectangle roundEndChipRect(const GameState *gs) {
    Geo a, b;
    if (gs == NULL || !geoFor(gs, 0, &a) || !geoFor(gs, 1, &b)) return (Rectangle){ 0 };
    const Settings *s = gs->settings;
    float sw = (float)s->ScreenWidth, sh = (float)s->ScreenHeight;
    LayoutElement el[160];
    int n = collectLayoutElements((GameState *)gs, el, 160);
    // the spec's spot first (centred between the boards, W.y + 8 B), else the
    // free spot nearest to it in the gap between the boards
    float want = a.well.y + 8 * a.B;
    float lo = a.board.x + a.board.width, hi = b.board.x;
    static const float sizes[3] = { 1.0f, 0.85f, 0.72f };
    for (int k = 0; k < 3; k++) {
        float w = 280.0f * sizes[k], h = 150.0f * sizes[k];
        Rectangle best = { 0 };
        float bestD = 1e9f;
        for (float cy = a.board.y + h / 2; cy + h / 2 <= fminf(a.board.y + a.board.height, sh - 8); cy += 6.0f)
            for (float cx = lo + w / 2; cx + w / 2 <= hi; cx += 6.0f) {
                Rectangle r = { cx - w / 2, cy - h / 2, w, h };
                if (r.x < 0 || r.y < 0 || r.x + r.width > sw || r.y + r.height > sh) continue;
                Rectangle pad = { r.x - 6, r.y - 6, r.width + 12, r.height + 12 };
                bool hit = false;
                for (int i = 0; i < n && !hit; i++)
                    if (chipObstacle(el[i].name) && CheckCollisionRecs(pad, el[i].rect)) hit = true;
                if (hit) continue;
                float d = fabsf(cx - sw / 2) + fabsf(cy - want);
                if (d < bestD) { bestD = d; best = r; }
            }
        if (best.width > 0) return best;
    }
    return (Rectangle){ 0 };
}
// --- runtime state ------------------------------------------------------------
typedef struct Captured {
    int n;
    int16_t col[MAX_CELLS], row[MAX_CELLS];
    Color color[MAX_CELLS];
} Captured;
static struct {
    bool active;
    int winner;
    float lastT;
    unsigned seed;
    Captured cells[ROUND_END_SIDES];
    const Board *board[ROUND_END_SIDES];
    Rectangle chip;
    int chipW, chipH;
} g_re;
typedef struct ReTex {
    bool tried;
    Texture2D stamp, banner, confetti, medalWin, medalKo, frameWin, frameKo;
} ReTex;
static ReTex g_tex;
static Texture2D loadFx(const char *file) {
    char path[128];
    snprintf(path, sizeof(path), "data/art/fx/%s", file);
    if (!FileExists(path)) return (Texture2D){ 0 };
    Texture2D t = LoadTexture(path);
    if (t.id == 0) return t;
    GenTextureMipmaps(&t);
    SetTextureFilter(t, t.mipmaps > 1 ? TEXTURE_FILTER_TRILINEAR : TEXTURE_FILTER_BILINEAR);
    return t;
}
static const ReTex *tex(void) {
    if (!g_tex.tried && IsWindowReady()) {
        g_tex.tried = true;
        g_tex.stamp = loadFx("roundend-stamp-ko.png");
        g_tex.banner = loadFx("roundend-banner-win.png");
        g_tex.confetti = loadFx("roundend-confetti.png");
        g_tex.medalWin = loadFx("roundend-medallion-win.png");
        g_tex.medalKo = loadFx("roundend-medallion-ko.png");
        g_tex.frameWin = loadFx("roundend-medallion-frame-win.png");
        g_tex.frameKo = loadFx("roundend-medallion-frame-ko.png");
    }
    return &g_tex;
}
void roundEndUnload(void) {
    Texture2D *all[7] = { &g_tex.stamp, &g_tex.banner, &g_tex.confetti, &g_tex.medalWin, &g_tex.medalKo,
                          &g_tex.frameWin, &g_tex.frameKo };
    for (int i = 0; i < 7; i++) {
        if (all[i]->id != 0) UnloadTexture(*all[i]);
        *all[i] = (Texture2D){ 0 };
    }
    g_tex.tried = false;
}
static void capture(const GameState *gs, int side, Captured *c) {
    c->n = 0;
    const Board *b = sideBoard(gs, side);
    if (b == NULL) return;
    for (int y = 0; y < b->yBlocks; y++)
        for (int x = 0; x < b->xBlocks && c->n < MAX_CELLS; x++) {
            const Block *k = &b->blocks[y * b->xBlocks + x];
            if (!k->occupied) continue;
            c->col[c->n] = (int16_t)x;
            c->row[c->n] = (int16_t)y;
            c->color[c->n] = k->color;
            c->n++;
        }
    // the falling piece is part of the stack it froze on (vs bot both sides, online our own)
    const GameState *owner = side == 0 ? gs : (gs->menuState->whichMenu == gamingMenu ? gs->botState : NULL);
    const Mino *m = owner != NULL ? owner->mino : NULL;
    if (m == NULL) return;
    const Block *mb[4] = { m->anchor, m->block1, m->block2, m->block3 };
    for (int i = 0; i < 4 && c->n < MAX_CELLS; i++) {
        if (mb[i] == NULL || mb[i]->x < 0 || mb[i]->x >= b->xBlocks || mb[i]->y < 0 || mb[i]->y >= b->yBlocks) continue;
        c->col[c->n] = (int16_t)mb[i]->x;
        c->row[c->n] = (int16_t)mb[i]->y;
        c->color[c->n] = mb[i]->color;
        c->n++;
    }
}
static bool sideLaunches(const RoundEndView *v, int side) { return side != v->winner || v->doubleKo; }
static float burstAt(const Settings *s) {
    return (s->ParticlesEnabled && s->ParticleScale > 0.0f) ? ROUND_END_BURST_AT : ROUND_END_BURST_AT_PLAIN;
}
static float winRiseAt(const RoundEndView *v) { return v->doubleKo ? ROUND_END_BANNER_AT : ROUND_END_WIN_AT; }
static bool crossed(float a, float b, float at) { return a < at && b >= at; }
static void sfx(SfxId id) { playSfxAt(id, 1.0f, 1.0f); }
static void winnerFireworks(const GameState *gs, int winner, int tier) {
    const Board *b = sideBoard(gs, winner);
    if (b == NULL) return;
    spawnBoardFireworks(b, gs->settings, sideCharacter(gs, winner), tier, 0);
}
void roundEndFrame(const GameState *gs) {
    RoundEndView v = roundEndView(gs);
    if (!v.active) {
        g_re.active = false;
        return;
    }
    const Settings *s = gs->settings;
    bool fresh = !g_re.active || v.winner != g_re.winner || v.t + 0.05f < g_re.lastT;
    if (fresh) {
        g_re.active = true;
        g_re.winner = v.winner;
        // a beat picked up part-way (the window came back to it) does not replay what passed
        g_re.lastT = v.t > 0.1f ? v.t : -1.0f;
        g_re.seed = (unsigned)gs->rngSeed * 2654435761u + (unsigned)gs->frameIndex;
        for (int i = 0; i < ROUND_END_SIDES; i++) capture(gs, i, &g_re.cells[i]);
        g_re.chipW = 0;   // recompute the chip's spot
        duelFxEndBands();   // D5: the cut-ins end at t = 0
    }
    for (int i = 0; i < ROUND_END_SIDES; i++) g_re.board[i] = sideBoard(gs, i);   // a resize rebuilds them
    if (g_re.chipW != s->ScreenWidth || g_re.chipH != s->ScreenHeight) {
        g_re.chip = v.series ? roundEndChipRect(gs) : (Rectangle){ 0 };
        g_re.chipW = s->ScreenWidth;
        g_re.chipH = s->ScreenHeight;
    }
    float a = g_re.lastT, b = v.t;
    float B = (float)s->BlockSize;
    bool shake = s->ShakeEnabled != 0 && s->ShakeScale > 0.0f;
    if (crossed(a, b, 0.0f)) {
        sfx(SFX_ROUNDEND_DON);
        if (shake) shakeScreen(0.15f * B);
    }
    if (crossed(a, b, ROUND_END_TIP_END)) sfx(SFX_ROUNDEND_LAUNCH);
    float burstSfx = burstAt(s) - ROUND_END_BURST_SFX_LEAD;
    if (crossed(a, b, burstSfx)) sfx(SFX_ROUNDEND_BURST);
    if (v.doubleKo && crossed(a, b, burstSfx + 0.06f)) playSfxAt(SFX_ROUNDEND_BURST, 1.0f, powf(2.0f, -2.0f / 12.0f));
    if (!v.doubleKo && crossed(a, b, ROUND_END_SWEEP_AT)) sfx(SFX_ROUNDEND_SWEEP);
    if (crossed(a, b, ROUND_END_KO_AT)) sfx(SFX_ROUNDEND_KO);
    if (crossed(a, b, ROUND_END_STAMP_AT)) {
        sfx(SFX_ROUNDEND_STAMP);
        if (shake) shakeScreen(0.1f * B);
    }
    if (crossed(a, b, ROUND_END_KO_BUBBLE_AT) && s->CharacterInBoard) sfx(SFX_ROUNDEND_POP);
    if (crossed(a, b, ROUND_END_BANNER_AT)) {
        sfx(SFX_ROUNDEND_WIN);
        winnerFireworks(gs, v.winner, 2);
    }
    if (crossed(a, b, ROUND_END_WIN_BUBBLE_AT) && s->CharacterInBoard) sfx(SFX_ROUNDEND_POP);
    if (crossed(a, b, 1.5f) || crossed(a, b, 2.1f)) winnerFireworks(gs, v.winner, 1);
    if (v.final && v.series && crossed(a, b, ROUND_END_FINAL_CARD_AT)) winnerFireworks(gs, v.winner, 3);
    g_re.lastT = b;
}
bool roundEndHidesCells(const Board *b) {
    if (!g_re.active || b == NULL) return false;
    return b == g_re.board[0] || b == g_re.board[1];   // the beat draws their cells from its copy
}
bool roundEndHidesPiece(int side) {
    (void)side;
    return g_re.active;
}
// --- drawing helpers -------------------------------------------------------------
static Rectangle cellRect(const Geo *g, int col, int row) {
    return (Rectangle){ g->board.x + col * g->B, g->board.y + row * g->B, g->B, g->B };
}
static void drawCell(const Settings *s, Rectangle r, Color c) {
    drawMinoCell(r, c, (Settings *)s, isGarbageColor(c));
}
// The stack's centre of mass and its bottom centre (the tip's pivot).
static void stackPoints(const Geo *g, const Captured *c, Vector2 *com, Vector2 *base) {
    float sx = 0, sy = 0, maxY = g->well.y + g->well.height, bottom = 0;
    for (int i = 0; i < c->n; i++) {
        Rectangle r = cellRect(g, c->col[i], c->row[i]);
        sx += r.x + r.width / 2;
        sy += r.y + r.height / 2;
        bottom = fmaxf(bottom, r.y + r.height);
    }
    if (c->n == 0) {
        *com = (Vector2){ g->well.x + g->well.width / 2, maxY - g->B };
        *base = (Vector2){ com->x, maxY };
        return;
    }
    *com = (Vector2){ sx / c->n, sy / c->n };
    *base = (Vector2){ com->x, bottom };
}
// The loser's stack as one object: tip (wind-up), then the launch.
typedef struct StackPose {
    bool visible;
    Vector2 pivot;   // the transform's pivot, in board space
    Vector2 pos;     // where the pivot is drawn
    float angle, sx, sy, alpha;
    float core;      // the gold core's radius (launch)
} StackPose;
static StackPose stackPose(const Geo *g, const Captured *c, float t, bool plain) {
    StackPose p = { 0 };
    Vector2 com, base;
    stackPoints(g, c, &com, &base);
    float out = -g->in;
    float tipK = easeOut(t / ROUND_END_TIP_END);
    float tipAngle = out * 4.0f * tipK, sink = 0.25f * g->B * tipK, tipSy = 1.0f - 0.06f * tipK;
    p.alpha = 1.0f;
    p.sx = 1.0f;
    if (t < ROUND_END_TIP_END) {
        p.visible = true;
        p.pivot = base;
        p.pos = (Vector2){ base.x, base.y + sink };
        p.angle = tipAngle;
        p.sy = tipSy;
        return p;
    }
    // after the tip the centre of mass sits a little lower, the stack turned out
    p.pivot = com;
    Vector2 start = { com.x, com.y + sink };
    if (plain) {   // Particles off: it slides up 3 B and fades, no scale or spin
        float k = (t - ROUND_END_TIP_END) / (ROUND_END_BURST_AT_PLAIN - ROUND_END_TIP_END);
        if (k >= 1.0f) return p;
        p.visible = true;
        p.pos = (Vector2){ start.x, start.y - 3 * g->B * easeOut(k) };
        p.angle = tipAngle;
        p.sy = tipSy;
        p.alpha = 1.0f - k;
        return p;
    }
    float k = (t - ROUND_END_TIP_END) / (ROUND_END_LAUNCH_END - ROUND_END_TIP_END);
    if (k >= 1.0f) return p;
    p.visible = true;
    float m = easeInOut(k);
    p.pos = (Vector2){ start.x + (g->P.x - start.x) * m, start.y + (g->P.y - start.y) * m };
    float s = 1.0f - 0.82f * k * k;
    p.sx = s;
    p.sy = s * (tipSy + (1.0f - tipSy) * k);
    p.angle = tipAngle + out * 540.0f * k * k;
    p.core = 0.6f * g->B * k;
    return p;
}
static void drawStack(const Settings *s, const Geo *g, const Captured *c, const StackPose *p, float flash) {
    if (!p->visible || c->n == 0) return;
    rlPushMatrix();
    rlTranslatef(p->pos.x, p->pos.y, 0.0f);
    rlRotatef(p->angle, 0.0f, 0.0f, 1.0f);
    rlScalef(p->sx, p->sy, 1.0f);
    rlTranslatef(-p->pivot.x, -p->pivot.y, 0.0f);
    for (int i = 0; i < c->n; i++) {
        Rectangle r = cellRect(g, c->col[i], c->row[i]);
        drawCell(s, r, ColorAlpha(c->color[i], p->alpha));
        if (flash > 0.0f) DrawRectangleRec(r, ColorAlpha(WHITE, flash * p->alpha));
    }
    rlPopMatrix();
}
// When the sweep band's centre passes the row whose cells are centred at y.
static float sweepPass(const Geo *g, float y) {
    float bottom = g->well.y + g->well.height;
    float k = clamp01((bottom - y) / g->well.height);
    return ROUND_END_SWEEP_AT + ROUND_END_SWEEP_LEN * k;
}
void roundEndDrawField(const GameState *gs) {
    if (!IsWindowReady() || !g_re.active) return;
    RoundEndView v = roundEndView(gs);
    if (!v.active) return;
    const Settings *s = gs->settings;
    bool plain = !(s->ParticlesEnabled && s->ParticleScale > 0.0f);
    for (int side = 0; side < ROUND_END_SIDES; side++) {
        Geo g;
        if (!geoFor(gs, side, &g)) continue;
        const Captured *c = &g_re.cells[side];
        if (sideLaunches(&v, side)) {
            if (v.t < ROUND_END_TIP_END) {
                StackPose p = stackPose(&g, c, v.t, plain);
                drawStack(s, &g, c, &p, v.t < 0.08f ? 0.7f : 0.0f);
            }
            continue;
        }
        // the winner: the sweep band rises, each row pops as its centre passes
        float bandK = (v.t - ROUND_END_SWEEP_AT) / ROUND_END_SWEEP_LEN;
        for (int i = 0; i < c->n; i++) {
            Rectangle r = cellRect(&g, c->col[i], c->row[i]);
            float tp = sweepPass(&g, r.y + r.height / 2);
            float k = (v.t - tp) / 0.09f;
            if (k >= 1.0f) continue;
            float sc = k <= 0.0f ? 1.0f : (k < 0.5f ? 1.0f + 0.25f * (k / 0.5f) : 1.25f * (1.0f - (k - 0.5f) / 0.5f));
            Rectangle d = { r.x + r.width * (1 - sc) / 2, r.y + r.height * (1 - sc) / 2, r.width * sc, r.height * sc };
            drawCell(s, d, c->color[i]);
        }
        if (bandK > 0.0f && bandK < 1.0f) {
            float h = 1.2f * g.B;
            float cy = g.well.y + g.well.height - g.well.height * bandK;
            Color gold = ColorAlpha(THEME_GOLD, 0.85f), white = ColorAlpha(WHITE, 0.85f);
            DrawRectangleGradientV((int)g.well.x, (int)(cy - h / 2), (int)g.well.width, (int)(h / 2), ColorAlpha(THEME_GOLD, 0.0f), gold);
            DrawRectangleGradientV((int)g.well.x, (int)(cy - h / 4), (int)g.well.width, (int)(h / 4), gold, white);
            DrawRectangleGradientV((int)g.well.x, (int)cy, (int)g.well.width, (int)(h / 4), white, gold);
            DrawRectangleGradientV((int)g.well.x, (int)(cy + h / 4), (int)g.well.width, (int)(h / 4), gold, ColorAlpha(THEME_GOLD, 0.0f));
        }
    }
}
// --- poses ------------------------------------------------------------------------
typedef struct Motion {
    bool visible;
    float dy;        // from the rest feet / chest
    float scale, rot, sx, sy;
    bool clipWell;   // rising: clipped to the well
} Motion;
static Motion koMotion(const Geo *g, float t) {
    Motion m = { 0 };
    m.scale = m.sx = m.sy = 1.0f;
    if (t < ROUND_END_KO_AT) return m;
    m.visible = true;
    float B = g->B;
    float startDy = g->P.y - g->koFeet.y;
    if (t < ROUND_END_KO_LAND) {
        float u = (t - ROUND_END_KO_AT) / (ROUND_END_KO_LAND - ROUND_END_KO_AT);
        m.dy = startDy * (1 - u * u);
        m.scale = 0.6f + 0.4f * u;
        m.rot = 25.0f + (-4.0f - 25.0f) * easeOut(u);
        return m;
    }
    if (t < ROUND_END_KO_LAND + 0.18f) {
        float u = (t - ROUND_END_KO_LAND) / 0.18f;
        m.dy = -0.6f * B * 4.0f * u * (1 - u);
        m.rot = -4.0f;
        return m;
    }
    float ph = 2.0f * PI * (t - ROUND_END_KO_LAND - 0.18f) / 1.4f;
    m.dy = 0.08f * B * sinf(ph);
    m.rot = -4.0f + 2.0f * sinf(ph);
    return m;
}
static Motion winMotion(const Geo *g, float t, float at) {
    Motion m = { 0 };
    m.scale = m.sx = m.sy = 1.0f;
    if (t < at) return m;
    m.visible = true;
    float B = g->B, land = at + (ROUND_END_WIN_LAND - ROUND_END_WIN_AT);
    float startDy = (g->well.y + g->well.height + 2 * B) - g->winFeet.y;
    if (t < land) {
        float u = (t - at) / (land - at);
        m.dy = startDy * (1 - outBack(u));
        m.clipWell = true;
        return m;
    }
    float ph = fmodf(t - land, 0.5f);
    m.dy = -0.12f * B * fabsf(sinf(PI * (t - land) / 0.5f));
    if (ph < 0.06f) { m.sx = 1.04f; m.sy = 0.96f; }
    return m;
}
// Series rounds: everything fades out over the last 250 ms (the spec's exit).
static float exitK(const RoundEndView *v) {
    if (!v->series || v->final) return 0.0f;
    return clamp01((v->t - ROUND_END_EXIT_AT) / 0.25f);
}
static const char *crestGlyph(int character, char *buf) {
    if (character == CHARACTER_JIAWEI) return "\u9759";
    if (character == CHARACTER_LISA) return "\u5146";
    if (character <= 0 || character == CHARACTER_BLANK) return NULL;
    CharacterDef cd;
    getPredefinedCharacter(character, &cd);
    snprintf(buf, 4, "%c", cd.name[0] ? cd.name[0] : '?');
    return buf;
}
static void drawTex(Texture2D t, Rectangle src, Vector2 c, float w, float h, float rot, Color tint) {
    if (t.id == 0) return;
    DrawTexturePro(t, src, (Rectangle){ c.x, c.y, w, h }, (Vector2){ w / 2, h / 2 }, rot, tint);
}
static Rectangle confettiFrame(int f) { return (Rectangle){ (float)(f % 8) * 64.0f, 0, 64, 64 }; }
static void drawMedallion(int character, Vector2 c, float d, bool won, float rot, float alpha, float t) {
    const ReTex *x = tex();
    char buf[4];
    const char *glyph = crestGlyph(character, buf);
    Color tint = ColorAlpha(WHITE, alpha);
    Rectangle full = { 0, 0, 256, 256 };
    if (glyph == NULL) {
        Texture2D m = won ? x->medalWin : x->medalKo;
        if (m.id != 0) drawTex(m, full, c, d, d, rot, tint);
        else DrawCircleV(c, d / 2, ColorAlpha(THEME_CREAM, alpha));
    } else {
        Texture2D f = won ? x->frameWin : x->frameKo;
        if (f.id != 0) drawTex(f, full, c, d, d, rot, tint);
        else DrawCircleV(c, d / 2, ColorAlpha(THEME_CREAM, alpha));
        float size = d * 0.55f;
        float tw = uiTextWidth(FACE_DISPLAY, glyph, size), cap = uiCapHeight(FACE_DISPLAY, size);
        rlPushMatrix();
        rlTranslatef(c.x, c.y, 0.0f);
        rlRotatef(rot, 0.0f, 0.0f, 1.0f);
        uiDrawText(FACE_DISPLAY, glyph, (Vector2){ -tw / 2, -cap / 2 - size * 0.06f }, size, ColorAlpha(THEME_INK, alpha));
        rlPopMatrix();
    }
    if (!won && x->confetti.id != 0) {   // three small gold stars orbiting its top edge
        for (int i = 0; i < 3; i++) {
            float a = 2.0f * PI * (t / 1.2f + i / 3.0f);
            Vector2 p = { c.x + cosf(a) * d * 0.32f, c.y - d * 0.46f + sinf(a) * d * 0.08f };
            float sz = d / 7.0f * 0.4f * 2.0f;
            drawTex(x->confetti, confettiFrame(3), p, sz, sz, a * 40.0f, ColorAlpha(THEME_GOLD, alpha));
        }
    }
}
static void drawFigure(const GameState *gs, const Geo *g, int side, bool won, const Motion *m, float alpha, float slide,
                       float t, Rectangle *bounds) {
    int c = sideCharacter(gs, side);
    *bounds = (Rectangle){ 0 };
    if (!m->visible || alpha <= 0.01f) return;
    bool clip = m->clipWell;
    if (clip) BeginScissorMode((int)g->well.x, (int)g->well.y, (int)g->well.width, (int)g->well.height);
    if (charArtHasSprites(c)) {
        Vector2 feet = won ? g->winFeet : g->koFeet;
        feet.y += m->dy + slide;
        float h = (won ? g->winH : g->koH) * m->scale;
        charArtDrawFigure(c, won ? EXPR_WIN : EXPR_KO, feet, h, m->sx, m->sy, m->rot, won && side == 1,
                          ColorAlpha(WHITE, alpha), bounds);
    } else {
        Vector2 ch = won ? g->winChest : g->koChest;
        ch.y += m->dy + slide;
        float rot = won ? 3.0f * sinf(2.0f * PI * t / 1.6f) : -14.0f + (m->rot + 4.0f);
        float d = g->medal * m->scale;
        drawMedallion(c, ch, d, won, rot, alpha, t);
        *bounds = (Rectangle){ ch.x - d / 2, ch.y - d / 2, d, d };
    }
    if (clip) EndScissorMode();
}
static void drawBubble(const Geo *g, Rectangle r, const char *text, float k, float dy, float alpha, float faceX) {
    if (k <= 0.0f || alpha <= 0.01f) return;
    float sc = k < 0.10f ? 1.12f * (k / 0.10f) : (k < 0.16f ? 1.12f - 0.12f * ((k - 0.10f) / 0.06f) : 1.0f);
    if (sc <= 0.01f) return;
    float B = g->B;
    r.y += dy;
    Rectangle s = { r.x + r.width * (1 - sc) / 2, r.y + r.height * (1 - sc) / 2, r.width * sc, r.height * sc };
    float lw = fmaxf(1.0f, 0.067f * B);
    // the tail points down at the face, from the side nearer to it
    bool tailLeft = faceX < s.x + s.width / 2;
    float tx = tailLeft ? s.x + s.width * 0.25f : s.x + s.width * 0.75f;
    Vector2 t0 = { tx - 0.22f * B * sc, s.y + s.height - lw }, t1 = { tx + 0.22f * B * sc, s.y + s.height - lw };
    Vector2 tip = { tx + (tailLeft ? -0.3f : 0.3f) * B * sc, s.y + s.height + 0.5f * B * sc };
    DrawTriangle(t0, tip, t1, ColorAlpha(THEME_INK, alpha));
    DrawTriangle(t1, t0, tip, ColorAlpha(THEME_INK, alpha));
    Rectangle in = { s.x + lw, s.y + lw, s.width - 2 * lw, s.height - 2 * lw };
    DrawRectangleRounded(s, uiRoundness(s, 0.35f * B * sc), 8, ColorAlpha(THEME_INK, alpha));
    DrawRectangleRounded(in, uiRoundness(in, 0.35f * B * sc - lw), 8, ColorAlpha(THEME_CREAM, alpha));
    Vector2 i0 = { t0.x + lw, t0.y - lw }, i1 = { t1.x - lw, t1.y - lw };
    Vector2 itip = { tip.x + (tailLeft ? lw : -lw), tip.y - 2 * lw };
    DrawTriangle(i0, itip, i1, ColorAlpha(THEME_CREAM, alpha));
    DrawTriangle(i1, i0, itip, ColorAlpha(THEME_CREAM, alpha));
    if (sc < 0.6f) return;
    char lines[2][64];
    int n = wrapLine(text, lines);
    float fs = 0.75f * B * sc;
    for (int i = 0; i < n; i++) {
        float cap = uiCapHeight(FACE_UI_BOLD, fs);
        float lh = 1.25f * B * sc;
        uiDrawTextCentered(FACE_UI_BOLD, lines[i], (Rectangle){ s.x, s.y + i * lh + (lh - cap) / 2, s.width, cap }, fs,
                           ColorAlpha(THEME_INK, alpha));
    }
}
// --- the stamp, the banner ----------------------------------------------------------
void roundEndDrawStampIn(Rectangle box, float rotation, float alpha) {
    if (!IsWindowReady()) return;
    const ReTex *x = tex();
    Vector2 c = { box.x + box.width / 2, box.y + box.height / 2 };
    float sz = fminf(box.width, box.height);
    if (x->stamp.id != 0) {
        drawTex(x->stamp, (Rectangle){ 0, 0, (float)x->stamp.width, (float)x->stamp.height }, c, sz, sz, rotation,
                ColorAlpha(WHITE, alpha));
        return;
    }
    DrawRectangleRounded((Rectangle){ c.x - sz / 2, c.y - sz / 2, sz, sz }, 0.12f, 6, ColorAlpha(SEAL_RED, alpha));
}
static void drawStampAt(const Geo *g, Vector2 c, float t, float alpha, bool particles) {
    float k = t - ROUND_END_STAMP_AT;
    if (k < 0.0f || alpha <= 0.01f) return;
    float sc = k < 0.11f ? 1.7f - (1.7f - 0.94f) * (k / 0.11f) * (k / 0.11f)
             : (k < 0.17f ? 0.94f + 0.06f * (k - 0.11f) / 0.06f : 1.0f);
    float a = clamp01(k / 0.06f) * alpha;
    float sz = g->stampSize * sc;
    if (particles && k >= 0.11f) {   // ink dots flung out on impact, static after
        for (int i = 0; i < 10; i++) {
            float ang = hrand(g_re.seed, 300 + i) * 2.0f * PI;
            float d = g->stampSize / 2 + (0.15f + 0.75f * hrand(g_re.seed, 320 + i)) * g->B;
            float r = (0.06f + 0.09f * hrand(g_re.seed, 340 + i)) * g->B;
            Vector2 p = { c.x + cosf(ang) * d, c.y + sinf(ang) * d };
            if (!CheckCollisionPointRec(p, g->well)) continue;
            DrawCircleV(p, r, ColorAlpha(SEAL_RED, a * 0.9f));
        }
    }
    roundEndDrawStampIn((Rectangle){ c.x - sz / 2, c.y - sz / 2, sz, sz }, g->stampRot, a);
}
static void drawBanner(const Geo *g, float t, float alpha, float slide, bool breeze) {
    float k = t - ROUND_END_BANNER_AT;
    if (k < 0.0f || alpha <= 0.01f) return;
    const ReTex *x = tex();
    float B = g->B;
    Rectangle r = g->banner;
    float y = r.y;
    if (k < 0.22f) y = r.y - 5 * B * (1 - (k / 0.22f) * (k / 0.22f));
    else if (k < 0.34f) y = r.y + 0.3f * B * sinf(PI * (k - 0.22f) / 0.12f);
    y += slide;
    float ang = 0.0f;
    if (k >= 0.22f) {
        float p = k - 0.22f;
        ang = 7.0f * expf(-p / 0.35f) * cosf(2.0f * PI * p / 0.55f);
        if (breeze) ang += 1.2f * sinf(2.0f * PI * 0.4f * p);
    }
    Vector2 top = { r.x + r.width / 2, y };
    float ca = cosf(ang * DEG2RAD), sa = sinf(ang * DEG2RAD);
    float lw = fmaxf(1.5f, 0.067f * B);
    for (int i = 0; i < 2; i++) {   // the cords: from the gold rings up to the frame top
        float lx = (i == 0 ? -0.38f : 0.38f) * r.width;
        Vector2 ring = { top.x + lx * ca, top.y + lx * sa };
        Vector2 hook = { ring.x + (i == 0 ? -0.3f : 0.3f) * B, g->board.y };
        if (hook.y < ring.y) DrawLineEx(hook, ring, lw, ColorAlpha(THEME_INK, alpha));
    }
    Color tint = ColorAlpha(WHITE, alpha);
    if (x->banner.id != 0) {
        DrawTexturePro(x->banner, (Rectangle){ 0, 0, (float)x->banner.width, (float)x->banner.height },
                       (Rectangle){ top.x, top.y, r.width, r.height }, (Vector2){ r.width / 2, 0 }, ang, tint);
    } else {
        rlPushMatrix();
        rlTranslatef(top.x, top.y, 0.0f);
        rlRotatef(ang, 0.0f, 0.0f, 1.0f);
        Rectangle br = { -r.width / 2, 0, r.width, r.height };
        DrawRectangleRec(br, ColorAlpha(THEME_CREAM, alpha));
        uiDrawTextCentered(FACE_DISPLAY, "WIN", (Rectangle){ br.x, br.height * 0.3f, br.width, br.height * 0.4f },
                           br.height * 0.5f, ColorAlpha(THEME_INK, alpha));
        rlPopMatrix();
    }
}
// --- particles (layer 8) --------------------------------------------------------------
static void drawPaper(Vector2 p, float size, Color c, float phase, float rot, float a) {
    float sx = fmaxf(0.2f, fabsf(cosf(phase)));
    float w = size * sx;
    DrawRectanglePro((Rectangle){ p.x, p.y, w + 2, size + 2 }, (Vector2){ (w + 2) / 2, (size + 2) / 2 }, rot,
                     ColorAlpha(THEME_CREAM, a));
    DrawRectanglePro((Rectangle){ p.x, p.y, w, size }, (Vector2){ w / 2, size / 2 }, rot, ColorAlpha(c, a));
}
static void drawConfettiPiece(Vector2 p, float size, int frame, float phase, float rot, float a) {
    const ReTex *x = tex();
    float sx = fmaxf(0.2f, fabsf(cosf(phase)));
    if (x->confetti.id != 0) {
        DrawTexturePro(x->confetti, confettiFrame(frame), (Rectangle){ p.x, p.y, size * sx, size },
                       (Vector2){ size * sx / 2, size / 2 }, rot, ColorAlpha(WHITE, a));
        return;
    }
    static const Color pal[4] = { THEME_GOLD, THEME_VERMILION, THEME_JADE, THEME_CREAM };
    DrawRectanglePro((Rectangle){ p.x, p.y, size * sx, size * 0.6f }, (Vector2){ size * sx / 2, size * 0.3f }, rot,
                     ColorAlpha(pal[frame % 4], a));
}
static int scaled(int base, float amount) { return (int)lroundf(base * amount); }
static bool inColumn(const Geo *g, Vector2 p) { return p.x >= g->colL && p.x <= g->colR; }
// The burst at P: flash, ring, one paper square per stack cell, 18 confetti.
static void drawBurst(const Geo *g, const Captured *c, int side, float t, float at, bool particles, float amount) {
    float k = t - at;
    if (k < 0.0f) return;
    float B = g->B;
    if (k < 0.18f) DrawCircleV(g->P, 2 * B, ColorAlpha(WHITE, 0.9f * (1 - k / 0.18f)));
    if (k < 0.4f) {   // the ring always draws, as the fireworks' rings do
        float r = 5 * B * easeOut(k / 0.4f);
        DrawRing(g->P, fmaxf(0.0f, r - 0.12f * B), r, 0, 360, 48, ColorAlpha(THEME_GOLD, 1.0f - k / 0.4f));
    }
    if (!particles) return;
    unsigned sd = g_re.seed + 977u * (unsigned)side;
    int n = c->n < PAPER_CAP ? c->n : PAPER_CAP;
    n = scaled(n, amount);
    for (int i = 0; i < n; i++) {
        int idx = c->n <= PAPER_CAP ? i : (int)(hrand(sd, 7000 + i) * c->n);
        float life = 1.6f + 0.6f * hrand(sd, 1000 + i);
        if (k > life) continue;
        float ang = hrand(sd, 1100 + i) * 2 * PI, sp = (6 + 8 * hrand(sd, 1200 + i)) * B;
        Vector2 p = ballistic(g->P, (Vector2){ cosf(ang) * sp, sinf(ang) * sp }, 1.8f, 14 * B, k);
        if (!inColumn(g, p)) continue;
        float spin = 2 + 4 * hrand(sd, 1300 + i);
        float a = clamp01((life - k) / 0.4f);
        drawPaper(p, 0.5f * B, c->color[idx], spin * 2 * PI * k + i, hrand(sd, 1400 + i) * 90.0f, a);
    }
    int m = scaled(18, amount);
    for (int i = 0; i < m; i++) {
        float life = 1.6f + 0.6f * hrand(sd, 2000 + i);
        if (k > life) continue;
        float ang = hrand(sd, 2100 + i) * 2 * PI, sp = (4 + 6 * hrand(sd, 2200 + i)) * B;
        Vector2 p = ballistic(g->P, (Vector2){ cosf(ang) * sp, sinf(ang) * sp }, 1.8f, 8 * B, k);
        if (!inColumn(g, p)) continue;
        float spin = 2 + 4 * hrand(sd, 2300 + i);
        drawConfettiPiece(p, 0.55f * B, (int)(hrand(sd, 2400 + i) * 8), spin * 2 * PI * k, hrand(sd, 2500 + i) * 360.0f,
                          clamp01((life - k) / 0.4f));
    }
}
// The launch's gold spark trail: 90 a second from the shell's base.
static void drawTrail(const Geo *g, const Captured *c, int side, float t, float amount) {
    float B = g->B;
    float rate = 90.0f * amount;
    if (rate <= 0.0f) return;
    unsigned sd = g_re.seed + 31u * (unsigned)side;
    int total = (int)((ROUND_END_LAUNCH_END - ROUND_END_TIP_END) * rate);
    for (int i = 0; i < total; i++) {
        float ts = ROUND_END_TIP_END + i / rate;
        if (ts > t) break;
        float age = t - ts;
        if (age > 0.3f) continue;
        StackPose p = stackPose(g, c, ts, false);
        if (!p.visible) continue;
        Vector2 base = { p.pos.x, p.pos.y + 0.5f * g->B * p.sx };
        Vector2 v = { (hrand(sd, 3000 + i) - 0.5f) * 3 * B, (1 + 2 * hrand(sd, 3100 + i)) * B };
        Vector2 q = ballistic(base, v, 0.0f, 14 * B, age);
        if (!inColumn(g, q)) continue;
        float sz = 0.15f * B;
        DrawRectangleRec((Rectangle){ q.x - sz / 2, q.y - sz / 2, sz, sz }, ColorAlpha(THEME_GOLD, 1 - age / 0.3f));
    }
}
// Two gold sparks from each cell the sweep pops.
static void drawSweepSparks(const Geo *g, const Captured *c, int side, float t, float amount) {
    float B = g->B;
    unsigned sd = g_re.seed + 57u * (unsigned)side;
    int per = scaled(2, amount);
    for (int i = 0; i < c->n; i++) {
        Rectangle r = cellRect(g, c->col[i], c->row[i]);
        float tp = sweepPass(g, r.y + r.height / 2);
        float age = t - tp;
        if (age < 0.0f || age > 0.4f) continue;
        for (int j = 0; j < per; j++) {
            float ang = (-90.0f + (hrand(sd, 4000 + i * 4 + j) - 0.5f) * 80.0f) * DEG2RAD;
            float sp = (3 + 3 * hrand(sd, 4100 + i * 4 + j)) * B;
            Vector2 p = ballistic((Vector2){ r.x + r.width / 2, r.y + r.height / 2 },
                                  (Vector2){ cosf(ang) * sp, sinf(ang) * sp }, 0.0f, 8 * B, age);
            float sz = 0.15f * B;
            DrawRectangleRec((Rectangle){ p.x - sz / 2, p.y - sz / 2, sz, sz },
                             ColorAlpha(THEME_GOLD, 1 - age / 0.4f));
        }
    }
}
// The banner's confetti: 36 from its two ends, then the rain along the frame top.
static void drawWinConfetti(const Geo *g, const RoundEndView *v, float amount) {
    float k = v->t - ROUND_END_BANNER_AT;
    if (k < 0.0f) return;
    float B = g->B;
    unsigned sd = g_re.seed + 4242u;
    int n = scaled(36, amount);
    for (int i = 0; i < n; i++) {
        float life = 1.6f + 0.6f * hrand(sd, 5000 + i);
        if (k > life) continue;
        bool left = i % 2 == 0;
        Vector2 o = { left ? g->banner.x : g->banner.x + g->banner.width, g->banner.y + g->banner.height / 2 };
        float ang = (-90.0f + (hrand(sd, 5100 + i) - 0.5f) * 100.0f) * DEG2RAD;
        float sp = (5 + 4 * hrand(sd, 5200 + i)) * B;
        Vector2 p = ballistic(o, (Vector2){ cosf(ang) * sp, sinf(ang) * sp }, 1.8f, 8 * B, k);
        if (!inColumn(g, p)) continue;
        drawConfettiPiece(p, 0.55f * B, (int)(hrand(sd, 5300 + i) * 8), (2 + 4 * hrand(sd, 5400 + i)) * 2 * PI * k,
                          hrand(sd, 5500 + i) * 360.0f, clamp01((life - k) / 0.4f));
    }
    // rain: 10 a second (6 after the card), until the series exit or 8 s
    float stop = v->series && !v->final ? ROUND_END_EXIT_AT : ROUND_END_RAIN_END;
    float r1 = 10.0f * amount, r2 = 6.0f * amount;
    if (r1 <= 0.0f) return;
    float bottom = g->well.y + g->well.height;
    for (int i = 0; i < 200; i++) {
        float ts;
        int n1 = (int)((ROUND_END_FINAL_CARD_AT - ROUND_END_BANNER_AT) * r1);
        if (i < n1 || v->series && !v->final) ts = ROUND_END_BANNER_AT + i / r1;
        else ts = ROUND_END_FINAL_CARD_AT + (i - n1) / r2;
        if (ts > v->t || ts > stop) break;
        float age = v->t - ts;
        float vy = (3 + 2 * hrand(sd, 6000 + i)) * B;
        float y = g->board.y + vy * age;
        if (y > bottom) continue;
        float x = g->board.x + g->board.width * hrand(sd, 6100 + i) + 0.3f * B * sinf(age * 3 + i);
        drawConfettiPiece((Vector2){ x, y }, 0.55f * B, (int)(hrand(sd, 6200 + i) * 8),
                          (2 + 3 * hrand(sd, 6300 + i)) * 2 * PI * age, hrand(sd, 6400 + i) * 360.0f,
                          clamp01((bottom - y) / (1.5f * B)));
    }
}
// --- the frame's draw ---------------------------------------------------------------
// Single game: the card that follows covers the player's board; the stamp on it
// moves to the card's top edge and draws over the card (roundEndDrawOverCard).
static bool stampOnCard(const GameState *gs, const RoundEndView *v, int side, Rectangle *card, float *ease) {
    if (gs->menuState->whichMenu != gamingMenu || v->series || side != 0 || side == v->winner) return false;
    if (v->t < ROUND_END_CARD_AT) return false;
    *card = resultsCardRect(gs);
    *ease = easeOut((v->t - ROUND_END_CARD_AT) / 0.18f);
    return true;
}
static Vector2 stampCentre(const GameState *gs, const RoundEndView *v, const Geo *g, int side, bool *onCard) {
    Rectangle card;
    float ease;
    *onCard = stampOnCard(gs, v, side, &card, &ease);
    Vector2 c = g->stampC;
    if (*onCard) c.y += (card.y - 0.4f * g->B - c.y) * ease;
    return c;
}
void roundEndDraw(const GameState *gs) {
    if (!IsWindowReady() || !g_re.active) return;
    RoundEndView v = roundEndView(gs);
    if (!v.active) return;
    const Settings *s = gs->settings;
    bool particles = s->ParticlesEnabled != 0 && s->ParticleScale > 0.0f;
    float amount = particles ? s->ParticleScale : 0.0f;
    bool breeze = particles || (s->ShakeEnabled && s->ShakeScale > 0.0f);   // Minimal: no breeze
    bool figures = s->CharacterInBoard != 0;
    float ex = exitK(&v), alpha = 1.0f - ex;
    Geo geo[ROUND_END_SIDES];
    for (int side = 0; side < ROUND_END_SIDES; side++) geoFor(gs, side, &geo[side]);
    // 5: poses and medallions
    Rectangle figBounds[ROUND_END_SIDES] = { 0 };
    Motion mot[ROUND_END_SIDES];
    for (int side = 0; side < ROUND_END_SIDES; side++) {
        const Geo *g = &geo[side];
        if (!g->valid) continue;
        bool won = side == v.winner;
        mot[side] = won ? winMotion(g, v.t, winRiseAt(&v)) : koMotion(g, v.t);
        if (figures) drawFigure(gs, g, side, won, &mot[side], alpha, 0.5f * g->B * ex, v.t, &figBounds[side]);
    }
    // 6: the stamp and its ink dots; the banner and cords
    for (int side = 0; side < ROUND_END_SIDES; side++) {
        const Geo *g = &geo[side];
        if (!g->valid) continue;
        bool won = side == v.winner;
        if (!won) {
            bool onCard;
            Vector2 c = stampCentre(gs, &v, g, side, &onCard);
            c.y += 0.5f * g->B * ex;
            if (!onCard) drawStampAt(g, c, v.t, alpha, particles);
        } else {
            drawBanner(g, v.t, alpha, -1.0f * g->B * ex, breeze);
        }
    }
    // 8: the shells, their trails and bursts; the sweep's sparks; the winner's confetti
    for (int side = 0; side < ROUND_END_SIDES; side++) {
        const Geo *g = &geo[side];
        if (!g->valid) continue;
        const Captured *c = &g_re.cells[side];
        if (sideLaunches(&v, side)) {
            if (v.t >= ROUND_END_TIP_END) {
                StackPose p = stackPose(g, c, v.t, !particles);
                drawStack(s, g, c, &p, 0.0f);
                if (p.visible && p.core > 0.0f) {
                    DrawCircleV(p.pos, p.core * 1.6f, ColorAlpha(THEME_GOLD, 0.35f));
                    DrawCircleV(p.pos, p.core, THEME_GOLD);
                    DrawCircleV(p.pos, p.core * 0.5f, ColorAlpha(WHITE, 0.9f));
                }
                if (particles) drawTrail(g, c, side, v.t, amount);
            }
            drawBurst(g, c, side, v.t, burstAt(s), particles, amount);
        } else {
            if (particles) drawSweepSparks(g, c, side, v.t, amount);
            if (particles) drawWinConfetti(g, &v, amount);
        }
    }
    if (v.doubleKo && particles) drawWinConfetti(&geo[v.winner], &v, amount);
    // 7: bubbles, drawn last here so the falling paper never hides a line
    if (figures) {
        for (int side = 0; side < ROUND_END_SIDES; side++) {
            const Geo *g = &geo[side];
            if (!g->valid || !mot[side].visible) continue;
            bool won = side == v.winner;
            const char *text = bubbleText(gs, side, &v);
            float poseTop = figBounds[side].height > 0 ? figBounds[side].y - mot[side].dy : g->koFeet.y - g->koH;
            Rectangle r = bubbleRect(g, text, won, poseTop);
            float at = won ? ROUND_END_WIN_BUBBLE_AT : ROUND_END_KO_BUBBLE_AT;
            float settled = won ? (v.t >= ROUND_END_WIN_LAND ? mot[side].dy : 0.0f) : (v.t >= ROUND_END_KO_LAND + 0.18f ? mot[side].dy : 0.0f);
            float faceX = g->well.x + g->well.width / 2;
            drawBubble(g, r, text, v.t - at, settled + 0.5f * g->B * ex, alpha, faceX);
        }
    }
}
void roundEndDrawOverCard(const GameState *gs) {
    if (!IsWindowReady() || !g_re.active) return;
    RoundEndView v = roundEndView(gs);
    if (!v.active) return;
    int side = 1 - v.winner;
    Geo g;
    if (!geoFor(gs, side, &g)) return;
    bool onCard;
    Vector2 c = stampCentre(gs, &v, &g, side, &onCard);
    if (onCard) drawStampAt(&g, c, v.t, 1.0f, false);
}
void roundEndDrawChip(const GameState *gs) {
    if (!IsWindowReady() || !g_re.active) return;
    RoundEndView v = roundEndView(gs);
    if (!v.active || !v.series || v.t < ROUND_END_CHIP_AT) return;
    if (v.final && v.t >= ROUND_END_FINAL_CARD_AT) return;   // it has grown into the final card
    Rectangle r = g_re.chip;
    if (r.width <= 0) return;
    float B = (float)gs->settings->BlockSize;
    float k = clamp01((v.t - ROUND_END_CHIP_AT) / 0.18f);
    float a = easeOut(k);
    r.y += (1 - a) * 0.5f * B;
    SeriesView sv = gs->menuState->whichMenu == gamingMenu ? seriesViewBot(gs) : seriesViewOnline(gs->networkState);
    const Series *se = sv.series;
    uiPanel(r, 18.0f, ColorAlpha(THEME_PANEL, 0.97f * a), ColorAlpha(THEME_PANEL_LINE, a), 2.0f);
    float sc = r.height / 150.0f;
    char title[24], foot[64];
    snprintf(title, sizeof(title), "ROUND %d", (int)se->round);
    uiDrawTextCentered(FACE_UI_BOLD, title, (Rectangle){ r.x, r.y + 14 * sc, r.width, uiCapHeight(FACE_UI_BOLD, TYPE_CAPTION) },
                       TYPE_CAPTION, ColorAlpha(THEME_MUTED, a));
    int mine = se->wins[sv.selfSide], theirs = se->wins[1 - sv.selfSide];
    char ms[8], ts[8];
    snprintf(ms, sizeof(ms), "%d", mine);
    snprintf(ts, sizeof(ts), "%d", theirs);
    float size = 48.0f * sc, cx = r.x + r.width / 2, cy = r.y + 38 * sc;
    float dash = uiTextWidth(FACE_DISPLAY, "\u2013", size);
    uiDrawText(FACE_DISPLAY, "\u2013", (Vector2){ cx - dash / 2, cy }, size, ColorAlpha(THEME_MUTED, a));
    uiDrawText(FACE_DISPLAY, ms, (Vector2){ cx - dash / 2 - 16 * sc - uiTextWidth(FACE_DISPLAY, ms, size), cy }, size,
               ColorAlpha(seriesViewDigitColor(&sv, true), a));
    uiDrawText(FACE_DISPLAY, ts, (Vector2){ cx + dash / 2 + 16 * sc, cy }, size,
               ColorAlpha(seriesViewDigitColor(&sv, false), a));
    int need = seriesWinsNeeded(se->format);
    float pr = 5 * sc, gap = 16 * sc, py = r.y + 104 * sc;
    for (int side = 0; side < 2; side++) {
        int won = side == 0 ? mine : theirs;
        for (int i = 0; i < need; i++) {
            float x = side == 0 ? cx - 18 * sc - i * gap : cx + 18 * sc + i * gap;
            Vector2 c = { x, py };
            if (i < won) DrawCircleV(c, pr, ColorAlpha(THEME_GOLD, a));
            else DrawRing(c, pr - 1.5f, pr, 0, 360, 24, ColorAlpha(THEME_PANEL_LINE, a));
        }
    }
    const char *note = seriesViewForfeitNote(&sv);
    if (v.final) snprintf(foot, sizeof(foot), "%s", note ? note : "");
    else {
        int left = (int)ceilf(SERIES_SCORE_HOLD - v.t);
        snprintf(foot, sizeof(foot), "%s%snext round in %d", note ? note : "", note ? "  \u00B7  " : "", left < 1 ? 1 : left);
    }
    float fs = fminf(TYPE_CAPTION, 14.0f * sc + 1);
    fs = uiFitSize(FACE_UI, foot, r.width - 16, fs, 9.0f);
    uiDrawTextCentered(FACE_UI, foot, (Rectangle){ r.x, r.y + r.height - 26 * sc, r.width, uiCapHeight(FACE_UI, fs) }, fs,
                       ColorAlpha(THEME_CREAM_DIM, a));
}
