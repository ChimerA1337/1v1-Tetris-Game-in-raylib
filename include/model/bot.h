#ifndef BOT_H
#define BOT_H
#include "model/gameState.h"
#include "model/minos.h"
#include <stddef.h>
void buildBotPrompt(GameState *gameState, char *out, size_t outSize);
bool parseBotResponse(const char *json, int *column, int *rotations);
void botTick(GameState *gameState);
void heuristicBotTick(GameState *gameState);
void botTickAuto(GameState *gameState);
bool botHasStamina(GameState *gameState);
#define BOT_STRATEGY_STANDARD 0
#define BOT_STRATEGY_4WIDE_SIDE 1
#define BOT_STRATEGY_4WIDE_CENTER 2
typedef struct BotDifficulty {
    const char *name;
    float pps;
    int lookahead;
    int allowHold;
    double mistakeRate;
    double garbageReaction;
    double parry;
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
void applyBotPreset(GameState *gameState, int preset);
void botUseAbilities(GameState *gameState);
void botPieceCells(GameState *gameState, MinoType type, int rotation, int cells[4][2]);
bool botSimulatePlacement(bool occ[10][24], int width, int height,
                          const int cells[4][2], int anchorX, bool isT,
                          int *linesCleared, int *landingHeight, bool *tSpin, int *restYOut);
double botEvaluateGrid(bool occ[10][24], int width, int height,
                       int linesCleared, int landingHeight, bool tSpin,
                       int combo, const BotWeights *wt);
void startVsAiGame(GameState *gameState);
void stopVsAiGame(GameState *gameState);
#endif
