#ifndef BOT_H
#define BOT_H
#include "model/gameState.h"
#include "model/minos.h"
#include <stddef.h>
void botTick(GameState *gameState);
void heuristicBotTick(GameState *gameState);
void botTickAuto(GameState *gameState);
bool botHasStamina(GameState *gameState);
#define BOT_STRATEGY_STANDARD 0
#define BOT_STRATEGY_4WIDE_SIDE 1
#define BOT_STRATEGY_4WIDE_CENTER 2
#define BOT_STRATEGY_LST 3
#define BOT_STRATEGY_SIX_THREE 4
#define BOT_STRATEGY_PC 5
#define BOT_STRATEGY_OPENER_KID 6
#define BOT_STRATEGY_SIX_THREE_LEARNED 7   // W-251: feature evaluator (model/feat63.c)
// W-181 roster: exactly six playstyles, each with a fixed character.
#define BOT_PRESET_ALLROUNDER 0
#define BOT_PRESET_LST 1
#define BOT_PRESET_4WIDE 2
#define BOT_PRESET_PERFECTIONIST 3
#define BOT_PRESET_SIX_THREE 4
#define BOT_PRESET_OPENER_KID 5
// W-251: an extra playstyle outside the six-button menu roster (botPresetCount()
// stays 6): tetris-only 6-3 stacking scored by learned feature weights
// (data/weights/sixthree.txt, trained by tools/tune63). No character.
#define BOT_PRESET_SIX_THREE_LEARNED 6
#define BOT_PRESET_COUNT_ALL 7
typedef struct BotDifficulty {
    const char *name;
    float pps;
    int lookahead;
    int allowHold;
    double mistakeRate;
    double garbageReaction;
    int ignoreStamina;
    int staminaPace;     // 1: bank stamina and burst; sustained pace = the stamina cap
    double thinkJitter;  // seconds: each piece's gap varies by up to +-this, same mean
} BotDifficulty;
int botDifficultyCount(void);
const BotDifficulty *botDifficulty(int level);
const char *botDifficultyName(int level);
void applyBotDifficulty(GameState *gameState, int level);
// Sustained pieces per second of a step for a bot with this stamina regen.
float botDifficultyPps(int level, float staminaRegen);
// Seconds the bot waits before its next piece (main.c and the harness pace with it).
float botPaceInterval(GameState *gameState);
// Sets up a bot's own GameState from the configured weights and character,
// the way startVsAiGame does (stamina, timers, multipliers, hold, pace).
void configureBotState(GameState *bot, const BotWeights *weights, int characterId);
int botPresetCount(void);
const char *botPresetName(int preset);
// The character a playstyle always plays (0 = none, the All-rounder).
int botPresetCharacter(int preset);
// Maps a BotPreset index saved by a W-139 build to the W-181 roster.
int botPresetFromLegacy(int oldPreset);
// Sets the weights, the strategy and gameState->botCharacterId.
void applyBotPreset(GameState *gameState, int preset);
void botUseAbilities(GameState *gameState);
void botPieceCells(GameState *gameState, MinoType type, int rotation, int cells[4][2]);
bool botSimulatePlacement(bool occ[10][24], int width, int height,
                          const int cells[4][2], int anchorX, bool isT,
                          int *linesCleared, int *landingHeight, bool *tSpin, int *restYOut);
double botEvaluateGrid(bool occ[10][24], int width, int height,
                       int linesCleared, int landingHeight, bool tSpin,
                       int combo, const BotWeights *wt);
// W-251: search breadth of the 6-3 Learned bot (root placements expanded,
// placements kept per deeper node). Defaults 6 and 2.
void botLearnedSetBeam(int rootBeam, int beam);
void startVsAiGame(GameState *gameState);
void stopVsAiGame(GameState *gameState);
// W-300: the rows the bot's search sees while Zen's zen lines fill the bottom.
int botZenFieldHeight(const GameState *gameState, int height);
#endif
