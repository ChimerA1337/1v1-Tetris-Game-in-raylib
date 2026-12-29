#ifndef SURGEFX_H
#define SURGEFX_H
// W-332 the B2B lantern (design-refs/SURGE_HUD.md): a paper lantern hangs
// under each side's next queue and shows "B2B xN" (model/surge.h). It swells
// and changes colour by tier (x4 / x8 / x12 / x24), and when the streak breaks
// with a surge it pops into three firework comets, one per segment, that fly
// the volley lane to the opponent's garbage lantern. Purely visual: garbage
// is already delivered when the comets launch.
//
// Side 0 is the local board; side 1 is the bot (vs bot) or the online
// opponent (from its state packets).
#include "raylib.h"
#include <stdbool.h>
typedef struct GameState GameState;
#define SURGEFX_SIDES 2
// The lantern's slot: under the next queue, from 6 px below the panel to the
// bottom of the well, as wide as the panel plus 8 px. False when the side has
// no board on this screen (duelGeom is false) or no room below its queue.
bool surgeSlotRect(const GameState *gs, int side, Rectangle *out);
// How the lantern fits its slot: a scale (0.6..1) for the tallest tier, or
// false when it would need less than 0.6 and the side shows the compact
// "B2B xN" chip on its stats header instead (chipOut).
bool surgeLanternFits(const GameState *gs, int side, float *scaleOut, Rectangle *chipOut);
// After the model stepped and before the frame's sends: picks up new streak
// counts and surge releases. Returns a bit per side (1 << side) that released
// this frame: its comets carry that attack (no ordinary comet, no volley).
int surgeFxPoll(GameState *gs);
// Per frame: resets on a new match or round, fades at a KO, runs the
// animations (not while particles are frozen).
void surgeFxFrame(GameState *gs, float dt);
void surgeFxAdvance(float dt);
// The lanterns (clipped to their slots): after the boards, next queues and
// meters, before the callouts and cut-in bands.
void surgeFxDrawLanterns(const GameState *gs);
// The release comets and their bursts, with the cut-in volley.
void surgeFxDrawComets(void);
void surgeFxReset(void);
// Tests and the screenshot hook.
int surgeFxShown(int side);          // the count on the lantern, -1 when hidden
int surgeFxTier(int side);
int surgeFxComets(void);             // comets in the air or waiting to launch
int surgeFxCometPath(int i, Vector2 *out, int maxOut);   // the i-th live comet's path
int surgeFxCometTarget(int i);       // where it flies: the other side, or its own (blocked)
int surgeFxSparks(void);             // sparks, embers and shards alive
// The comet route: up the right edge of the sender's slot to the volley lane,
// across, down the target's gutter onto its garbage lantern (its own when
// blocked). Never inside a well. Returns the point count.
int surgeCometPath(const GameState *gs, int from, int to, Vector2 start, Vector2 land, Vector2 *out, int maxOut);
#endif
