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
