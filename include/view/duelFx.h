#ifndef DUEL_FX_H
#define DUEL_FX_H
#include "raylib.h"
#include <stdbool.h>
#include "model/gameState.h"
#include "view/charArt.h"
// Character presentation in a match (VISUAL_DIRECTION 6.1 / 6.6, CUTIN_SPEC):
// the bust portrait beside each board with its expression swaps, the
// PPT-style attack and hurt cut-in bands, the projectile volley between them
// and the full body beside the results card. Side 0 is the local player,
// side 1 the bot (vs bot) or the online opponent. Purely visual: nothing here
// reads input or changes the match.
#define DUEL_SIDES 2
// --- expressions (6.6) ------------------------------------------------------
#define PORTRAIT_ATTACK_HOLD 1.4f   // seconds the attack face stays
#define PORTRAIT_HURT_HOLD 1.1f
#define PORTRAIT_SWAP_TIME 0.12f    // the squash-and-bounce of a face swap
#define PORTRAIT_SQUASH_PX 4.0f
#define DANGER_ROWS 6               // a block in the top 6 rows of the field
typedef struct Portrait {
    int face;         // CharExpr shown
    int timedFace;    // EXPR_ATTACK / EXPR_HURT while timedLeft > 0
    float timedLeft;
    bool danger;
    int final;        // EXPR_KO / EXPR_WIN once the match is decided, else -1
    float swapAge;    // seconds since the face last changed
} Portrait;
void portraitReset(Portrait *p);
// EXPR_ATTACK / EXPR_HURT: timed; EXPR_KO / EXPR_WIN: sticky until a reset.
void portraitTrigger(Portrait *p, int expr);
void portraitSetDanger(Portrait *p, bool danger);
void portraitTick(Portrait *p, float dt);
int portraitFace(const Portrait *p);
// The swap animation now: squash (px off the height) and lift (px up).
void portraitBounce(const Portrait *p, float *squash, float *lift);
// The stack reaches the top DANGER_ROWS rows of the visible field (or the buffer).
bool boardInDanger(const Board *board);
// --- cut-in rules (CUTIN_SPEC "What happens") ---------------------------------
#define CUTIN_ATTACK_LINES 4
#define CUTIN_HURT_LINES 4
enum { CUTIN_NONE = 0, CUTIN_ATTACK, CUTIN_HURT };
bool cutinAttackTriggered(int characterId, int linesSent, bool perfectClear, bool spell);
bool cutinHurtTriggered(int characterId, int linesHit);
// Timeline (seconds from the trigger).
#define CUTIN_ATTACK_LEN 1.28f
#define CUTIN_HURT_LEN 1.08f
#define CUTIN_VOLLEY_START 0.35f
#define CUTIN_VOLLEY_GAP 0.06f
#define CUTIN_VOLLEY_COUNT 5
#define CUTIN_VOLLEY_FLIGHT 0.45f   // each piece, book to band
// --- geometry ---------------------------------------------------------------
// Each side's HUD column (left of its meters) ends in a slot under the clear
// callout: the portrait sits in it, the cut-in band covers it. Neither ever
// touches a board (buffer rows included), the stats, the callout or the meters.
#define PORTRAIT_MAX 240.0f
#define RESULTS_FIGURE_MAX 320.0f
typedef struct DuelGeom {
    bool valid;
    Rectangle board;     // the whole board, buffer rows included
    Rectangle well;      // the live field
    Rectangle slot;      // band area
    Rectangle portrait;  // square bust, bottom-right of the slot
    bool outerLeft;      // the band opens from its left edge (slanted right edge)
} DuelGeom;
// False when the side has no board on this screen (solo: side 1).
bool duelGeom(const GameState *gs, int side, DuelGeom *out);
// Full body beside the results card (vs bot / solo, side 0): bottom-aligned
// in the column, under the stats panel.
Rectangle resultsFigureBox(const GameState *gs);
// The band at opening fraction open (0..1): corners clockwise from top-left.
void cutinBandShape(Rectangle band, bool outerLeft, float open, Vector2 out[4]);
// The volley's flight path from the book to the other band: a shallow arc,
// at most 32 points written; returns the count.
int volleyPath(Vector2 from, Vector2 to, Vector2 *out, int maxOut);
// --- runtime ------------------------------------------------------------------
void duelFxReset(void);
// Per frame on the match screens: who plays each side, danger, results,
// casts and perfect clears (from the GameState counters), timers.
void duelFxFrame(GameState *gs, float dt);
// The attack that left `side` this move (lines after cancelling), and the hit
// that landed on `side` (lines added to its incoming garbage).
void duelFxSent(int side, int lines);
void duelFxHit(int side, int lines);
void duelFxSpell(int side);
void duelFxPerfectClear(int side);
// Advances the animations only (the screenshot harness poses them with this).
void duelFxAdvance(float dt);
// Renders the open bands into their textures: call outside any texture mode,
// before the frame's drawing starts.
void duelFxPrerender(const GameState *gs);
void duelFxDrawPortraits(const GameState *gs);
void duelFxDrawBands(const GameState *gs);
void duelFxUnload(void);
// For tests and the harness.
int duelFxFace(int side);
int duelFxBandKind(int side);
float duelFxBandTime(int side);
int duelFxCharacter(int side);
int duelFxProjectiles(void);
bool duelFxHurtPending(int side);
#endif
