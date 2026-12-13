#ifndef PARTICLES_H
#define PARTICLES_H

#include "model/gameState.h"
#include <stdbool.h>

// Screen shake magnitude for the post-process shader (decays over time).
void shakeScreen(float magnitude);
float currentShake(void);

// Particle burst on a line clear (called from clearLines; pure data — safe
// to call headless, only drawParticles touches raylib drawing).
void spawnClearBurst(GameState *gameState, int lineCount, bool perfectClear);
void spawnGarbagePuff(GameState *gameState); // dust at the top when garbage rises
void updateParticles(float dt);
void drawParticles(void);
int activeParticleCount(void);

#endif
