#ifndef BOT_H
#define BOT_H

#include "model/gameState.h"
#include <stddef.h>

void buildBotPrompt(GameState *gameState, char *out, size_t outSize);
bool parseBotResponse(const char *json, int *column, int *rotations);
void botTick(GameState *gameState);

#endif
