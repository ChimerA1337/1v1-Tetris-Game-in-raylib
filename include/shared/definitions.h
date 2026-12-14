#ifndef DEFINITIONS_H
#define DEFINITIONS_H

/***************************************************************/
// Metadata
/***************************************************************/
#define SCREEN_WIDTH 1600
#define SCREEN_HEIGHT 900

#define FRAME_RATE 240
// Fixed-timestep input/simulation step: input is polled once per render frame
// into a queue and consumed at this constant rate, so latency and DAS timing
// don't depend on the (possibly OBS-throttled) render rate.
#define FIXED_DT (1.0f / 240.0f)
#define INPUT_BUFFER_MAX_AGE 0.10f // presses (e.g. hard drop) wait this long for a legal moment
/***************************************************************/



/***************************************************************/
// Board data
/***************************************************************/
// Measured in blocks. Top BUFFER_ROWS rows are the hidden spawn buffer.
#define GRID_WIDTH 10
#define GRID_HEIGHT 24
#define BUFFER_ROWS 4

#define PREVIEW_PIECE_COUNT 5

#define OUTLINE_THICKNESS 1.5
#define BOARD_OUTLINE_THICKNESS 3
#define BLOCKSIZE 30 // Can have it relative sometime?
/***************************************************************/



/***************************************************************/
// Mino data
/***************************************************************/
#define I_MINO 1
#define O_MINO 2
#define T_MINO 3
#define L_MINO 4
#define J_MINO 5
#define S_MINO 6
#define Z_MINO 7

/***************************************************************/



/***************************************************************/
// Randomizer data
/***************************************************************/

#define REFRESH_BAG 0
#define BAG_SIZE 7
/***************************************************************/



/***************************************************************/



/***************************************************************/
// Versus mechanics
/***************************************************************/
// Garbage is queued on line clears and lands when this timer expires.
#define GARBAGE_INTERVAL 5.0f
// When no garbage is queued (e.g. it was canceled), the garbage bar drains
// from full to zero over this long — kept separate so the drain rate is easy
// to retune later.
#define GARBAGE_DRAIN_INTERVAL 5.0f
// Stamina limits placement speed: each piece costs STAMINA_COST and the bar
// regenerates STAMINA_REGEN per second, so the sustainable max is 2 pieces/s.
#define STAMINA_MAX 100.0f
#define STAMINA_REGEN 40.0f
#define STAMINA_COST 20.0f

// Shift+soft drop: the mino descends at SLOW_DROP_RATE cells per second.
#define SLOW_DROP_RATE 12.0f

// Character abilities (Jiawei)
#define UNDO_COOLDOWN 10.0f       // ability 1 (A): undo the last placed piece, free, on cooldown
#define ZEN_COST 70.0f            // ultimate (D): enter the zen zone
#define ZONE_DURATION 20.0f       // seconds the zen zone lasts
#define ZONE_MAX_LINES 20         // max lines stored in the zone
#define ZEN_PASSIVE_INTERVAL 30.0f // Zen State: every 30 s ...
#define ZEN_PASSIVE_BONUS 0.05f    // ... attack and defence +0.05
#define FORGET_THEORY_PIECES 3    // passive (S): random pieces at game start
#define THEORY_FX_DURATION 0.25f  // ... they drop in over this many seconds with white light above

// Lisa
#define TPIECE_COST 10.0f         // ability 1 (A): swap current piece for a T
#define TPIECE_COOLDOWN 20.0f
#define SPIKE_COST 20.0f          // ability 2 (S): 1.5x attack on t-spin clears
#define SPIKE_COOLDOWN 20.0f
#define SPIKE_MULT 1.5f
#define SPIKE_DURATION 3.0f
#define CLEANSTACK_COST 50.0f     // ultimate (D): reset board + randomizer, first piece I
#define CLEANSTACK_COOLDOWN 120.0f
#define TSPIN_STREAK_CHARGE 3     // passive: consecutive same-column t-spin clears
#define UNDO_FX_DURATION 0.6f     // undo fanfare: fade-to-white then fade-out length (s)
#define ZEN_FLASH_DURATION 0.25f  // all pieces flash white briefly when the zen zone starts
/***************************************************************/


/***************************************************************/
// Network data
/***************************************************************/
// Two channels: reliable for control/snapshots, unreliable for input events.
#define NET_CHANNEL_RELIABLE 0
#define NET_CHANNEL_UNRELIABLE 1

#endif