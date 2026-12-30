#ifndef DUEL_FX_H
#define DUEL_FX_H
#include "raylib.h"
#include <stdbool.h>
#include "model/gameState.h"
#include "view/charArt.h"
#include "model/board.h"
#include "shared/settings.h"
// Characters in a match (CUTIN_SPEC): they appear only in the PPT-style
// cut-in bands, for the big clears, and full-body beside the results card.
// Side 0 is the local player, side 1 the bot (vs bot) or the online
// opponent. Purely visual: nothing here reads input or changes the match.
#define DUEL_SIDES 2
// --- cut-in rules --------------------------------------------------------------
// ATTACK: a clear whose attack before cancelling is 4+ lines (a perfect clear
// always is). HURT: 4+ garbage rows land on that side's board at once (W-390:
// the moment the queue lands, never when lines are sent or queued; a fully
// cancelled attack never lands, and the finale's rising rows never count).
#define CUTIN_ATTACK_LINES 4
#define CUTIN_HURT_LINES 4
enum { CUTIN_NONE = 0, CUTIN_ATTACK, CUTIN_HURT };
bool cutinAttackTriggered(int characterId, int rawAttack);
bool cutinHurtTriggered(int characterId, int linesHit);
// Timeline (seconds from the trigger), CUTIN_SPEC: the attack band holds to
// 1.10 s and is gone at 1.28 s; the hurt band holds to 0.90 s, gone at 1.08 s.
#define CUTIN_ATTACK_LEN 1.28f
#define CUTIN_ATTACK_CLOSE 1.10f
#define CUTIN_HURT_LEN 1.08f
#define CUTIN_HURT_CLOSE 0.90f
// The volley: 5 pieces leave from 350 ms, 60 ms apart; each flies 360 ms, so
// the last lands at 950 ms.
#define CUTIN_VOLLEY_START 0.35f
#define CUTIN_VOLLEY_GAP 0.06f
#define CUTIN_VOLLEY_COUNT 5
#define CUTIN_VOLLEY_FLIGHT 0.36f
// --- geometry -----------------------------------------------------------------
// Each side's HUD column (left of its meters) ends in a slot under the clear
// callout: the cut-in band plays there. It never touches a board (buffer rows
// included), the stats, the callout or the meters.
#define RESULTS_FIGURE_MAX 320.0f
typedef struct DuelGeom {
    bool valid;
    Rectangle board;     // the whole board, buffer rows included
    Rectangle well;      // the live field
    Rectangle slot;      // band area
    Rectangle meter;     // the garbage lantern beside the board
    float gutterX;       // the clear lane outside this side's HUD column
    bool outerLeft;      // the band opens from its left edge (slanted right edge)
} DuelGeom;
// False when the side has no board on this screen (solo: side 1), or no room.
bool duelGeom(const GameState *gs, int side, DuelGeom *out);
// Full body beside the results card (vs bot / solo, side 0): bottom-aligned
// in the column, under the stats panel.
Rectangle resultsFigureBox(const GameState *gs);
// The band at opening fraction open (0..1): corners clockwise from top-left.
void cutinBandShape(Rectangle band, bool outerLeft, float open, Vector2 out[4]);
// The lane the volley flies over both boards: under the timer, just above the
// holds and next queues (their tops sit 3 px above the boards). The lantern
// bodies hang down to ~y 83 at rest (~89 at the far end of a swing), so no
// full-size piece fits under them: a piece shrinks to VOLLEY_CRUISE_PX while
// it cruises (thrown far off), which clears every lantern at rest.
#define VOLLEY_CRUISE_PX 10.0f
float volleyCruiseY(const DuelGeom *a, const DuelGeom *b);
// The piece's draw scale at height y on a path cruising at cruiseY: the cruise
// size on the lane, full size 48 px below it.
float volleyPieceScale(float y, float cruiseY, float pieceSize);
// The volley's path from the attacker's book (inside its band) to a garbage
// lantern: out along the band to the attacker's gutter, up, over the top of
// both boards, down the target's gutter, in along its band row and onto the
// lantern at `land`. Corners are rounded. When the target is the attacker
// itself (blocked: everything was cancelled) it is a short hop to its own
// lantern. Writes up to maxOut points; returns the count.
int volleyPath(const DuelGeom *from, const DuelGeom *to, Vector2 book, Vector2 land, float cruiseY,
               Vector2 *out, int maxOut);
// --- runtime ------------------------------------------------------------------
void duelFxReset(void);
// Per frame on the match screens: who plays each side, the geometry, the
// results faces, timers.
void duelFxFrame(GameState *gs, float dt);
// A clear on `side`: its attack before cancelling and what it sent after.
// 4+ raw starts the attack band; the volley flies to the other side's
// lantern, or back onto this side's own when sent is 0 (blocked). True when the
// band started and its volley can fly (both slots on screen): the volley then
// carries this attack and replaces its comet.
bool duelFxAttack(int side, int rawAttack, int sent);
// Picks up the clears made since the last call by the local player and the
// bot (GameState.attackSeq). Call before the frame's duelFxSend / duelFxHit
// calls. Returns a bit per side (1 << side) whose volley carries its attack.
int duelFxPollAttacks(const GameState *gs);
// W-295: `lines` that side `from` got through its cancelling this frame: the
// W-272 comet unless `carried` (that side's attack cut-in volley stands in for
// it). W-390: no hurt band; that waits for the lines to land.
void duelFxSend(int from, int lines, bool carried, const Board *fromBoard, const Board *toBoard, int toIncoming,
                int character, const Settings *s);
// `lines` garbage rows landed on `side`'s board: 4+ start its hurt band (it
// waits for an incoming volley or surge comet to land first).
void duelFxHit(int side, int lines);
// W-390: one side's landing counter (GameState.garbageLandSerial, or online
// the peer's from its state packets). The first call after a reset, or after
// `known` was false, only reads it. True when it changed: duelFxHit(lines).
bool duelFxLanding(int side, bool known, int serial, int lines);
// Polls both sides (duelFxFrame calls it). Returns a bit per side that landed.
int duelFxPollLandings(const GameState *gs);
// W-332: a surge release on `side` (view/surgeFx.c). Its three comets are the
// projectiles: an attack band that plays for this clear flies no volley, and
// the other side's hurt band waits for the first comet (duelFxSurgeLanded),
// at most ~1.2 s.
void duelFxSurgeRelease(int side);
// W-391: the round is over: every open band goes into its normal exit now,
// no more volley pieces leave and no hurt band waits.
void duelFxEndBands(void);
void duelFxSurgeLanded(int side);
// Advances the animations only (the screenshot harness poses them with this).
void duelFxAdvance(float dt);
// Renders the open bands into their textures: call outside any texture mode,
// before the frame's drawing starts.
void duelFxPrerender(const GameState *gs);
// The bands, the volley and the impact sparkles on the lanterns.
void duelFxDrawBands(const GameState *gs);
// The player's full body beside the results card, in the win or KO pose.
void duelFxDrawResults(const GameState *gs);
void duelFxUnload(void);
// For tests and the harness.
int duelFxFace(int side);           // EXPR_NEUTRAL until decided, then EXPR_WIN / EXPR_KO
int duelFxBandKind(int side);
float duelFxBandTime(int side);
int duelFxCharacter(int side);
int duelFxProjectiles(void);
int duelFxImpacts(void);            // impact sparkles showing on the lanterns
bool duelFxHurtPending(int side);
int duelFxVolleyTarget(int side);   // where the last volley of `side` flies, or -1
// Copies the flight path of the first piece in the air; returns its point count.
int duelFxProjectilePath(Vector2 *out, int maxOut);
#endif
