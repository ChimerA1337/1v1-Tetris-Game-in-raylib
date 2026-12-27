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
} BotDifficulty;
int botDifficultyCount(void);
const BotDifficulty *botDifficulty(int level);
const char *botDifficultyName(int level);
void applyBotDifficulty(GameState *gameState, int level);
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
