#ifndef MODEL_FINALE_H
#define MODEL_FINALE_H
// W-361 festival finale: the overtime that makes every versus round end.
// "The lanterns burn down."
//
//   From FINALE_HEAT_AT (2:00) of round time both sides' attack multiplier
//   rises x1.1 every 15 s, compounding (1.1, 1.21, 1.33 ...), capped at x3.0
//   (reached at 4:45). It multiplies into the same product as the character's
//   multiplier (the clear, the surge release, the Zen release).
//   From FINALE_RISE_AT (3:00) both sides also get one rising garbage row
//   every 10 s, the gap 0.5 s shorter after each row, down to every 4 s. The
//   rows are a separate stream: they rise at once from the bottom (above the
//   zen lines during Zen), are never queued and never cancelled, and are
//   garbage rows, so the garbage-clear penalty applies to clearing them. The
//   hole column comes from the round seed and the row's index, so both sides
//   of an online round get the same holes without sending them.
//   The clock is the round's game time (it restarts every round, in
//   resetGame). Vs bot both sides read the player's clock; online the joiner
//   reads the host's clock from its state packets.
#include "model/gameState.h"
#include <stdbool.h>
#define FINALE_HEAT_AT 120.0f
#define FINALE_STEP_SECONDS 15.0f
#define FINALE_STEP_MULT 1.1
#define FINALE_MULT_CAP 3.0
#define FINALE_RISE_AT 180.0f
#define FINALE_RISE_GAP_FIRST 10.0f
#define FINALE_RISE_GAP_MIN 4.0f
#define FINALE_RISE_GAP_STEP 0.5f
// Heat steps reached at a round time: 0 before 2:00, 1 at 2:00, +1 each 15 s.
int finaleStepAt(float clock);
// The attack multiplier of a step: 1.1^step, at most FINALE_MULT_CAP.
double finaleMultAt(int step);
// When rising row k (0 = the first) rises, in round time.
float finaleRowTime(int k);
// Rising rows due by a round time.
int finaleRowsDueAt(float clock);
// The hole column of rising row k (same seed, same holes).
int finaleHoleColumn(unsigned seed, int k, int width);
// This side's attack multiplier now (1 with the finale off).
double finaleAttackMult(const GameState *gs);
// Moves the finale to round time `clock`: announces new steps (the taiko roll
// when audible) and raises the rows that are due. Returns the rows raised.
int finaleAdvance(GameState *gs, float clock, bool audible);
// One rising row on this side's board (the top-out check included).
void finaleRiseRow(GameState *gs);
// resetGame: the round's clock, steps and rows back to 0.
void finaleReset(GameState *gs);
// 0..1 for the presentation: how far the lanterns have burnt down.
float finaleHeat(int step);
#endif
