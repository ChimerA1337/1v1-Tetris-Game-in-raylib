#ifndef MODEL_SURGE_H
#define MODEL_SURGE_H
// Back-to-back and Surge (W-330), after TETR.IO's B2B charging
// (tetrio.wiki.gg/wiki/Mechanics). There is no flat B2B line bonus: the
// streak only charges Surge, which is released when the streak breaks.
//
//   GameState.b2b is the displayed count "B2B xN": -1 with no streak, 0 after
//   the first difficult clear, +1 for each further one.
//   A difficult clear is 4+ lines or any spin clear (all-mini spins count).
//   A plain single/double/triple breaks the streak; a placement that clears
//   nothing leaves it alone; a perfect clear adds 2 whatever the clear.
//   From b2b 4 the streak holds a surge of b2b lines (no cap). When it
//   breaks, the surge is sent at once as three segments (8 -> 3, 3, 2).
#include "model/gameState.h"
#include <stdbool.h>
#define B2B_NONE (-1)
#define SURGE_START 4
#define SURGE_SEGMENTS 3
// Colour tiers of the charge: 0 below SURGE_START, then 1 at 4, 2 at 8, 3 at
// 12 and 4 at 24.
#define SURGE_TIER_COUNT 4
extern const int SURGE_TIER_AT[SURGE_TIER_COUNT];
// A clear is difficult (it keeps the streak): 4+ lines, or any spin clear.
bool b2bDifficult(int lineCount, bool spin);
// The streak after a clear of lineCount lines (0 = no clear: unchanged).
// *broke is set when a streak of 0+ ended.
int b2bAfterClear(int b2b, int lineCount, bool spin, bool perfectClear, bool *broke);
// The surge lines a streak holds: b2b from SURGE_START up, else 0.
int surgePower(int b2b);
int surgeTier(int b2b);
// Splits a surge into three segments, the first two taking the remainder.
void surgeSplit(int lines, int seg[SURGE_SEGMENTS]);
// 1:1 cancelling for a clear's attack plus a surge release: the clear's own
// attack cancels first, then the segments in order. Returns the total
// cancelled and writes what is left of the clear attack and each segment.
int surgeCancel(int clearAttack, const int seg[SURGE_SEGMENTS], int incoming,
                int *clearLeft, int segLeft[SURGE_SEGMENTS]);
// True when a clear's attack, before cancelling and before the character's
// damage multiplier, reaches the "big attack" accent (4+ lines). Zen clears
// never do: they play the zen notes.
// the gong: a combo of 2+ clears that sent more than this many raw lines,
// played when the combo breaks (a placement that clears nothing)
#define BIG_COMBO_LINES 10
bool comboBreakGong(int combo, float comboSent);
// The lantern's sound for a streak going from `before` to `after` (a
// difficult clear): its tier (1..4) when it reaches 4, 8, 12 or 24, a tick
// (SURGE_CUE_TICK) for any other step shown (x1 up), else SURGE_CUE_NONE.
#define SURGE_CUE_NONE (-1)
#define SURGE_CUE_TICK 0
int surgeChargeCue(int before, int after);
void playSurgeChargeSfx(int before, int after);
// ---- garbage packets (the receiver's queue) ----------------------------------
// Pending garbage is kept as packets: each lands with its own hole column.
// Normal attacks share one packet (the old one-batch-one-hole rule); each
// surge segment is a packet of its own. linesToRecieve stays the total:
// garbageSyncPackets brings the packets in line with it (lines taken away by
// cancelling leave the oldest packets first; lines added outside these
// helpers join the newest normal packet).
void garbageSyncPackets(GameState *gs);
void garbageAdd(GameState *gs, int lines);
void garbageAddSurge(GameState *gs, const int seg[SURGE_SEGMENTS]);
// Lines `from` sent since the last call (`delta`, already counted in its
// linesSent) arrive on `to`: the part that came from a new surge release
// (from->surgeSerial differs from *lastSerial) as its segment packets, the
// rest as normal garbage. Returns the surge lines delivered.
int deliverAttack(const GameState *from, GameState *to, int delta, int *lastSerial);
// The same for a peer, from what its state packet says.
int deliverRemoteAttack(GameState *to, int delta, int serial, const int seg[SURGE_SEGMENTS], int *lastSerial);
// Clears the streak, the surge and the garbage packets (resetGame).
void surgeReset(GameState *gs);
#endif
