#include "view/particles.h"
#include "view/block.h"
#include "shared/definitions.h"
#include "shared/settings.h"
#include "raylib.h"
#include <math.h>
#include <stdlib.h>

#define MAX_PARTICLES 600

typedef struct {
    Vector2 pos;
    Vector2 vel;
    float life;
    float maxLife;
    float size;
    Color color;
    bool active;
} Particle;

static Particle particles[MAX_PARTICLES];
static float shakeMag = 0.0f;
static float shakeDecay = 30.0f; // magnitude units per second

void shakeScreen(float magnitude) {
    if (magnitude > shakeMag) shakeMag = magnitude;
}

float currentShake(void) {
    return shakeMag;
}

static void spawnParticle(Vector2 pos, Vector2 vel, float life, float size, Color color) {
    for (int i = 0; i < MAX_PARTICLES; i++) {
        if (!particles[i].active) {
            particles[i] = (Particle){ pos, vel, life, life, size, color, true };
            return;
        }
    }
}

// Burst along the bottom of the board where the lines cleared; gold for
// perfect clears, sky blue for tetrises, white otherwise. Bigger clears shake.
void spawnClearBurst(GameState *gameState, int lineCount, bool perfectClear) {
    Board *board = gameState->boards->leftBoard;
    Settings *settings = gameState->settings;
    float boardW = board->xBlocks * settings->BlockSize;
    float baseY = board->startY + board->yBlocks * settings->BlockSize;
    Color color = perfectClear ? (Color){ 255, 215, 80, 255 }
                 : lineCount >= 4 ? (Color){ 135, 206, 250, 255 }
                 : (Color){ 240, 240, 255, 255 };
    int count = (int)((16 + lineCount * 14) * settings->ParticleScale);
    if (count > 120) count = 120;
    if (!settings->ParticlesEnabled) count = 0;
    for (int i = 0; i < count; i++) {
        float fx = (float)rand() / (float)RAND_MAX;
        Vector2 pos = { board->startX + fx * boardW, baseY - (float)(rand() % 3) * settings->BlockSize };
        Vector2 vel = { ((float)rand() / RAND_MAX - 0.5f) * 260.0f,
                        -140.0f - (float)rand() / RAND_MAX * 320.0f };
        spawnParticle(pos, vel, 0.5f + (float)rand() / RAND_MAX * 0.6f,
                      3.0f + (float)rand() / RAND_MAX * 5.0f, color);
    }
    shakeScreen(perfectClear || lineCount >= 4 ? 9.0f : 3.5f);
}

// Gray dust where garbage lines rose into the buffer zone.
void spawnGarbagePuff(GameState *gameState) {
    Board *board = gameState->boards->leftBoard;
    Settings *settings = gameState->settings;
    float boardW = board->xBlocks * settings->BlockSize;
    int count = (int)(24 * settings->ParticleScale);
    if (count > 120) count = 120;
    if (!settings->ParticlesEnabled) count = 0;
    for (int i = 0; i < count; i++) {
        float fx = (float)rand() / (float)RAND_MAX;
        Vector2 pos = { board->startX + fx * boardW,
                        board->startY + (float)(rand() % BUFFER_ROWS) * settings->BlockSize };
        Vector2 vel = { ((float)rand() / RAND_MAX - 0.5f) * 120.0f,
                        -60.0f - (float)rand() / RAND_MAX * 160.0f };
        spawnParticle(pos, vel, 0.4f + (float)rand() / RAND_MAX * 0.5f,
                      2.0f + (float)rand() / RAND_MAX * 4.0f, (Color){ 200, 200, 210, 255 });
    }
}

void updateParticles(float dt) {
    for (int i = 0; i < MAX_PARTICLES; i++) {
        if (!particles[i].active) continue;
        particles[i].life -= dt;
        if (particles[i].life <= 0) { particles[i].active = false; continue; }
        particles[i].vel.y += 700.0f * dt; // gravity
        particles[i].pos.x += particles[i].vel.x * dt;
        particles[i].pos.y += particles[i].vel.y * dt;
    }
    if (shakeMag > 0) {
        shakeMag -= shakeDecay * dt;
        if (shakeMag < 0) shakeMag = 0;
    }
}

void drawParticles(void) {
    BeginBlendMode(BLEND_ADDITIVE);
    for (int i = 0; i < MAX_PARTICLES; i++) {
        if (!particles[i].active) continue;
        float t = particles[i].life / particles[i].maxLife;
        Color c = particles[i].color;
        c.a = (unsigned char)(255 * t * t);
        DrawRectangleRec((Rectangle){ particles[i].pos.x - particles[i].size / 2,
                                      particles[i].pos.y - particles[i].size / 2,
                                      particles[i].size, particles[i].size }, c);
    }
    EndBlendMode();
}

int activeParticleCount(void) {
    int n = 0;
    for (int i = 0; i < MAX_PARTICLES; i++) if (particles[i].active) n++;
    return n;
}
