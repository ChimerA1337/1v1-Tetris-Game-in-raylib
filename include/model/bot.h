#ifndef BOT_H
#define BOT_H

#include "model/gameState.h"
#include <stddef.h>

void buildBotPrompt(GameState *gameState, char *out, size_t outSize);
bool parseBotResponse(const char *json, int *column, int *rotations);
void botTick(GameState *gameState);
void heuristicBotTick(GameState *gameState);
void botTickAuto(GameState *gameState);
bool botHasStamina(GameState *gameState); // false when stamina can't afford a placement
void startVsAiGame(GameState *gameState);
void stopVsAiGame(GameState *gameState);

#endif
