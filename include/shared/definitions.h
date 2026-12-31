#ifndef DEFINITIONS_H
#define DEFINITIONS_H
#define SCREEN_WIDTH 1600
#define SCREEN_HEIGHT 900
#define FRAME_RATE 240
#define FIXED_DT (1.0f / 240.0f)
#define INPUT_BUFFER_MAX_AGE 0.10f
#define GRID_WIDTH 10
#define GRID_HEIGHT 24
#define BUFFER_ROWS 4
#define PREVIEW_PIECE_COUNT 5
#define OUTLINE_THICKNESS 1.5
#define BOARD_OUTLINE_THICKNESS 3
#define BLOCKSIZE 30
#define I_MINO 1
#define O_MINO 2
#define T_MINO 3
#define L_MINO 4
#define J_MINO 5
#define S_MINO 6
#define Z_MINO 7
#define REFRESH_BAG 0
#define BAG_SIZE 7
#define GARBAGE_INTERVAL 3.0f
#define GARBAGE_PUSH_DURATION 0.15f
#define GARBAGE_DRAIN_INTERVAL 5.0f
#define STAMINA_MAX 100.0f
#define STAMINA_REGEN 40.0f
#define STAMINA_COST 20.0f
#define NO_STAMINA_SFX_GAP 0.25f   // W-401: min seconds between "no stamina" knocks
#define SLOW_DROP_RATE 12.0f
// Ability costs: x0.6 of the pre-W-130 values (70/8/20/50), because the TETR.IO
// table and 1:1 cancel cut charge gained per minute by 30-46% (W-163).
#define ZEN_COST 42.0f
#define ZONE_DURATION 12.0f
#define ZONE_MAX_LINES 20
// W-300: from this many banked zen lines the Zen effects step up a tier.
#define ZEN_TIER_LINES 8
// Rows (and columns) of a bank the view animates.
#define ZEN_FX_ROWS 8
#define ZEN_FX_COLS 16
#define ZEN_PASSIVE_INTERVAL 30.0f
#define ZEN_PASSIVE_BONUS 0.05f
#define FORGET_THEORY_PIECES 3
// W-317: the pieces crash one after another, each falling THEORY_FX_FALL, and
// all are down inside THEORY_STALL: the game time from GO (or from the crash,
// if later) in which Jiawei, player or bot, cannot place a piece.
#define THEORY_FX_FALL 0.2f
#define THEORY_FX_STAGGER 0.09f
#define THEORY_FX_DURATION (THEORY_FX_FALL + (FORGET_THEORY_PIECES - 1) * THEORY_FX_STAGGER)
#define THEORY_STALL 0.5f
#define FORESIGHT_COST 5.0f
#define FORESIGHT_COOLDOWN 30.0f
#define FORESIGHT_MAX_PIECES 6
#define FORESIGHT_MAX_CELLS (FORESIGHT_MAX_PIECES * 4)
#define FORESIGHT_BEAM 4
#define SPIKE_COST 12.0f
#define SPIKE_COOLDOWN 20.0f
#define SPIKE_MULT 1.5f
#define SPIKE_DURATION 3.0f
#define CLEANSTACK_COST 30.0f
#define CLEANSTACK_COOLDOWN 120.0f
#define TSPIN_STREAK_CHARGE 3
// Ability charge never needs more than this (the series carry and /give clamp to it).
#define ABILITY_CHARGE_MAX 100.0f
#define UNDO_FX_DURATION 0.6f
#define ZEN_FLASH_DURATION 0.25f
#define PC_ATTACK 8
#define PC_BLOWUP_COMBO 6
#define PC_BLOWUP_STEP 0.5
#define BOT_PRESET_COUNT 7
// Settings key BotRoster: 2 = the W-181 roster (BotPreset indexes botPresetName).
#define BOT_ROSTER_VERSION 2
#define BOT_DIFFICULTY_COUNT 8
#define BOT_DIFFICULTY_DEFAULT 2
#define NET_CHANNEL_RELIABLE 0
#define NET_CHANNEL_UNRELIABLE 1
#endif
