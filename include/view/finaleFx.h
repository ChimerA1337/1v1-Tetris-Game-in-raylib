#ifndef VIEW_FINALEFX_H
#define VIEW_FINALEFX_H
// W-361 festival finale presentation: "the lanterns burn down".
//   - each step warms the playfields: a bottom-heavy amber-to-vermilion wash
//     over each visible field and the meters' gutter on its left, with a thin
//     ember line along the floor. Never outside those rects, never a flash.
//   - a step pulses a warm rim on each well for about a second (the taiko
//     roll plays with it, model/finale.c).
//   - the background lanterns' flames grow with the heat (festivalSetHeat).
//   - a small FINALE chip left of the match timer shows the multiplier.
#include "raylib.h"
#include "model/gameState.h"
#include <stdbool.h>
void finaleFxFrame(GameState *gs, float dt);
float finaleFxHeat(void);              // the smoothed heat, 0..1
// The tint on every live board of the match screen (call after the boards).
void finaleFxDrawTint(GameState *gs);
// The indicator; finaleChipVisible says when it shows (and the layout registers it).
Rectangle finaleChipRect(const Settings *s);
bool finaleChipVisible(const GameState *gs);
void finaleFxDrawChip(GameState *gs);
// The finale this screen shows (vs bot: the player's; online: once the peer
// has one), or NULL.
const GameState *finaleShown(const GameState *gs);
#endif
