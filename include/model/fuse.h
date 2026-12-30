#ifndef MODEL_FUSE_H
#define MODEL_FUSE_H
// W-360 incense fuse: the minimum speed. With no gravity and no lock delay a
// player could hold a piece forever; the fuse ends that.
//
//   Each new active piece gets FUSE_SECONDS of game time. It does not run
//   during the countdown, a pause, the menus, or a placement stall (Forget the
//   Theory's): the caller ticks it only while the match runs, and fuseTick
//   itself waits out placementStalled().
//   Hold refreshes it once per piece (the first hold after a lock); swapping
//   back through hold does not.
//   At 0 the piece hard-drops where it is: the same lock as a hard drop
//   (spawnMino), except that it ignores the stamina refusal. It still costs
//   STAMINA_COST, floored at 0 (commitMinoToBoard).
//   It is on in versus (vs bot, online) and off in Just me and the Settings
//   preview (FuseState.enabled). The offline cheat /nofuse turns it off.
#include "model/gameState.h"
#include <stdbool.h>
#define FUSE_SECONDS 6.0f
#define FUSE_WARN_SECONDS 2.0f    // the stick glows and ticks from here
#define FUSE_TICK_STEP 0.5f       // one warning tick per half second
// Bots and the autoplayer place at once when this little fuse is left, ahead
// of their pace timer (they never get fuse-locked in normal play).
#define FUSE_BOT_MARGIN 1.0f
// The fuse runs for this side now (mode on, no /nofuse, a live piece).
bool fuseActive(const GameState *gs);
// A fresh fuse: every new active piece (spawnMino, a new game, an undo).
void fuseNewPiece(GameState *gs);
// A hold: the first one since the last lock refreshes the fuse.
void fuseOnHold(GameState *gs);
// One step of game time. audible: this is the local player's board (the
// warning ticks). Returns true when the fuse ran out and locked the piece.
bool fuseTick(GameState *gs, float dt, bool audible);
// The fuse lock itself (a hard drop that ignores the stamina refusal).
void fuseLock(GameState *gs);
// Fuse left, 1 (fresh) .. 0.
float fuseFraction(const GameState *gs);
// True when a bot must place now to beat the fuse.
bool fuseUrgent(const GameState *gs);
// Wire form for the state packet: 0..254 = fraction x 254, 255 = no fuse.
#define FUSE_WIRE_NONE 255
unsigned char fuseEncode(const GameState *gs);
float fuseDecode(unsigned char q);   // -1 for FUSE_WIRE_NONE
#endif
