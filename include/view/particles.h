#ifndef PARTICLES_H
#define PARTICLES_H
#include "model/gameState.h"
#include <stdbool.h>
void shakeScreen(float magnitude);
float currentShake(void);
void spawnClearBurst(GameState *gameState, int lineCount, bool perfectClear);
void spawnGarbagePuff(GameState *gameState);
void updateParticles(float dt);
void drawParticles(void);
int activeParticleCount(void);
#endif
