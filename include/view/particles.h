#ifndef PARTICLES_H
#define PARTICLES_H
#include "model/gameState.h"
#include "model/board.h"
#include <stdbool.h>
void shakeScreen(float magnitude);
float currentShake(void);
void spawnClearBurst(GameState *gameState, int lineCount, bool perfectClear);
void spawnGarbagePuff(GameState *gameState);
void updateParticles(float dt);
void drawParticles(void);
int activeParticleCount(void);
// W-271: fireworks behind the board for tier 1..3 clears (kind = CALLOUT_*).
struct Settings;
int fireworkSparkBudget(const struct Settings *s, int tier);
void spawnClearFireworks(GameState *gameState, int tier, int kind);
// The same behind any board (W-391: the round end's winner, online's too).
void spawnBoardFireworks(const Board *board, const struct Settings *s, int characterId, int tier, int kind);
void drawFireworks(void);
int activeFireworkSparks(void);
int pendingFireworkBursts(void);
void clearFireworks(void);
void particlesFreeze(bool frozen);
bool particlesFrozen(void);
#endif
