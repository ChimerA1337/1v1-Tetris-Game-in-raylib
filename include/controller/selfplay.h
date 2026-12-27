#ifndef CONTROLLER_SELFPLAY_H
#define CONTROLLER_SELFPLAY_H
#include <stdbool.h>
#include <stdint.h>
#include "model/gameState.h"
#include "model/board.h"
// Self-play test hooks (W-200). With ?autoplay=<pps> in the page URL (web) or
// TETORISU_AUTOPLAY=<pps> (native) the local bot plays the local board in an
// online match, so tools/mp-selfplay.mjs can run whole series headless.
void selfplayInit(void);
bool selfplayEnabled(void);
float selfplayPps(void);
// Forces it on/off (tests); pps <= 0 turns it off.
void selfplaySet(float pps);
// One frame of autoplay: places a piece whenever the pace timer and stamina
// allow. Only acts while the local board is live.
void selfplayTick(GameState *gameState, float dt);
// FNV-1a over the occupancy of every cell (colours ignored).
uint32_t boardOccupancyHash(Board *board);
int boardOccupiedCount(Board *board);
// The state the harness reads: screen, network, series and both board hashes,
// plus the click targets of the current screen. Returns the length written.
int selfplayStateJson(GameState *gameState, char *out, int outSize);
#endif
