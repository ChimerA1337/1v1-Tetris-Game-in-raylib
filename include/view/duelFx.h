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
enum { CUTIN_NONE = 0, CUTIN_ATTACK, CUTIN_HURT, CUTIN_ULT };
bool cutinAttackTriggered(int characterId, int rawAttack);
bool cutinHurtTriggered(int characterId, int linesHit);
// W-400 ULT: the ultimate cut-in, when the character's ultimate starts
// (Jiawei: Zen, his D). Needs its busts (art.txt `cutin_ult`).
bool cutinUltTriggered(int characterId);
// Timeline (seconds from the trigger), CUTIN_SPEC: the attack band holds to
// 1.10 s and is gone at 1.28 s; the hurt band holds to 0.90 s, gone at 1.08 s.
#define CUTIN_ATTACK_LEN 1.28f
#define CUTIN_ATTACK_CLOSE 1.10f
#define CUTIN_HURT_LEN 1.08f
#define CUTIN_HURT_CLOSE 0.90f
// W-400: the ultimate cut-in, a limited three-frame animation with hard cuts.
// W-430: it plays big in the middle of the character's own well (the stage,
// charArtUltStage; W-480: and in the side band too, below): the busts ink in
// over 60 ms on a wash of paper and grow into place (ease-out); frame 1 holds
// to 210 ms,
// frame 2 (a one-frame squash, scaleY 0.97) to 360 ms, then frame 3 with a
// 35 % white flash fading over 80 ms and an ensō brushed round the head. The
// 静 seal lands on CUTIN_ULT_SEAL_HIT (zenFx delays its slam to it) on the
// stage's lower right. With an `ult_bust` the face cuts to it at
// CUTIN_ULT_EYES and its eyes light up. From CUTIN_ULT_CLOSE it settles into
// the paper: the stage fades out while the inked well's watermark of that face
// fades in under the stack, done at CUTIN_ULT_LEN. The bust's lower part
// always fades out; the active piece and the ghost draw over it.
// Priority: while it plays, an attack band on that side does not start (its
// comet flies instead) and a hurt band waits for it to end; it replaces an
// attack or hurt band already up (an attack band's unlaunched volley still
// flies). Purely visual: Zen starts at once, as before.
#define CUTIN_ULT_OPEN 0.06f
#define CUTIN_ULT_SLIDE 0.14f
#define CUTIN_ULT_FRAME2 0.21f
#define CUTIN_ULT_FRAME3 0.36f
#define CUTIN_ULT_FLASH 0.08f
#define CUTIN_ULT_FLASH_ALPHA 0.35f
#define CUTIN_ULT_ENSO_DRAW 0.10f
#define CUTIN_ULT_SEAL_HIT 0.38f
#define CUTIN_ULT_EYES 0.60f
#define CUTIN_ULT_CLOSE 0.84f
#define CUTIN_ULT_LEN 1.20f
// The frame cutinUltStageFrame returns for the ultimate's face (`ult_bust`).
#define CUTIN_ULT_FRAME_BUST CHAR_ART_ULT_FRAMES
// Which bust shows at t (0-based, clamped to the frames the character has),
// or -1 outside the band.
int cutinUltFrame(float t, int frames);
// W-430: the same on the stage: from CUTIN_ULT_EYES the face (`ult_bust`,
// CUTIN_ULT_FRAME_BUST) when the character has one.
int cutinUltStageFrame(float t, int frames, bool hasBust);
// The white flash's alpha at t (0 without effects).
float cutinUltFlash(float t, bool effects);
// W-430: the stage's opacity at t (inks in, settles out), and how far the face
// has settled into the inked well's watermark (0 while the stage is up, 1 once
// it has gone).
float cutinUltStageAlpha(float t);
float cutinUltSettle(float t);
// The ensō round the head on a stage: its centre and radius, inside the stage.
void cutinUltEnso(Rectangle stage, Vector2 *centre, float *radius);
// W-480: the side band plays the ultimate too, and then holds it. When Zen
// begins (duelFxUlt), the character's side band wipes open in its slot like
// the attack and hurt bands, the bust slides in, and the same frames cut at the
// same t as the centre cut-in (cutinZenBandFrame matches cutinUltStageFrame
// while the centre plays: frame 1, 2 at CUTIN_ULT_FRAME2, 3 at
// CUTIN_ULT_FRAME3 with the flash and the ensō, the masked face at
// CUTIN_ULT_EYES). Then, instead of sliding out, it holds the last of them
// (the masked face, else frame 3) for as long as Zen lasts: a slow downward
// breath of CUTIN_ZEN_BOB_PX every CUTIN_ZEN_BOB_PERIOD and the eyes' jade
// pulse (both off with Particles off). When Zen ends the bust slides out and
// the band wipes shut over CUTIN_ZEN_OUT, as the other bands close.
// Conflicts: during the centre cut-in the W-400 priority stands (an attack
// band does not start, a hurt band waits). After it, an attack or hurt band
// takes the held slot in place (no wipe; it shows the masked face) and, at the
// start of its close, the held pose cuts back (a one-frame squash): the slot is
// never empty while Zen is on. If Zen ends under such a band, that band closes
// as usual.
#define CUTIN_ZEN_OUT 0.18f
#define CUTIN_ZEN_BOB_PX 1.5f
#define CUTIN_ZEN_BOB_PERIOD 4.2f
// What the slot shows besides CUTIN_ATTACK / CUTIN_HURT: the held Zen band.
#define CUTIN_ZEN 4
// The bust the side band shows at t since Zen began: the centre cut-in's
// frame while it plays, then its last (held for the rest of Zen); -1 before.
int cutinZenBandFrame(float t, int frames, bool hasBust);
// The held bust's breath at t (0..CUTIN_ZEN_BOB_PX, downward only, so the
// bust's cut edge never shows above the band's bottom); 0 without effects.
float cutinZenBob(float t, bool effects);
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
// W-400: `side` started its ultimate (Zen): its ultimate cut-in plays when the
// character has the art and cut-ins are on. True when the band started.
bool duelFxUlt(int side);
// W-400: one side's Zen as last seen (local and bot: zoneActive; online: the
// peer's Zen bytes). The first call after a reset, or after `known` was
// false, only reads it. True when Zen began: duelFxUlt(side).
bool duelFxZen(int side, bool known, bool active);
// W-400: seconds until the ultimate cut-in's seal beat on `side` (negative
// when none is playing or the beat has passed). zenFx lands the 静 seal on it.
float duelFxUltSealIn(int side);
// W-430: the centre cut-in on `side`'s well (zenFx calls it from the board's
// drawing, over the stack and under the active piece). Nothing when none plays.
void duelFxDrawUltStage(int side, Rectangle well);
// W-430: how far `side`'s inked-well face has settled in (cutinUltSettle; 1
// when no centre cut-in plays), and its eyes' glow pulse (0 with Particles off).
float duelFxUltSettle(int side);
float duelFxUltGlow(int side);
// W-430: `side` shows its ultimate's face (Zen is on and the character has an
// `ult_bust`): any band it plays meanwhile uses that face.
bool duelFxMasked(int side);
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
int duelFxUltStarts(int side);      // W-400: ultimate cut-ins started on `side` since the last reset
// W-480: the held Zen side band: whether it shows (from Zen's start to the
// end of its close), its time since Zen began, the bust it shows now
// (cutinZenBandFrame), and what the slot shows (CUTIN_ATTACK, CUTIN_HURT,
// CUTIN_ZEN or CUTIN_NONE).
bool duelFxZenBand(int side);
float duelFxZenBandTime(int side);
int duelFxZenBandFrame(int side);
int duelFxSlotKind(int side);
// Copies the flight path of the first piece in the air; returns its point count.
int duelFxProjectilePath(Vector2 *out, int maxOut);
#endif
