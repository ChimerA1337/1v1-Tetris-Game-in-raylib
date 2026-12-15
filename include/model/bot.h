#ifndef BOT_H
#define BOT_H
#include "model/gameState.h"
#include <stddef.h>
void buildBotPrompt(GameState *gameState, char *out, size_t outSize);
bool parseBotResponse(const char *json, int *column, int *rotations);
void botTick(GameState *gameState);
void heuristicBotTick(GameState *gameState);
void botTickAuto(GameState *gameState);
bool botHasStamina(GameState *gameState);
int botPresetCount(void);
const char *botPresetName(int preset);
void applyBotPreset(GameState *gameState, int preset);
void botUseAbilities(GameState *gameState);
void startVsAiGame(GameState *gameState);
void stopVsAiGame(GameState *gameState);
#endif
