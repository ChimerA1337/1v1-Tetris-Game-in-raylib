#include "view/particles.h"
#include "view/block.h"
#include "shared/definitions.h"
#include "shared/settings.h"
#include "raylib.h"
#include "view/theme.h"
#include "view/ui.h"
#include "model/tetorisuLogic.h"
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
static float shakeDecay = 30.0f;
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
// W-271: fireworks behind the board (the effects ladder). Bursts are queued
// with a small stagger; each is a flash ring plus a radial spray of sparks.
// The sparks follow the Particles setting (count x ParticleScale, none when
// off); the flash rings always play, so Minimal still shows the event.
#define MAX_SPARKS 480
#define MAX_BURSTS 16
typedef struct {
    Vector2 pos, vel;
    float life, maxLife, size;
    Color color;
    bool active;
} Spark;
typedef struct {
    Vector2 pos;
    float delay;    // > 0: waiting to go off
    float age;      // flash ring age once it went off
    float radius;
    int sparks;
    Color color;
    bool active;
} Burst;
static Spark sparks[MAX_SPARKS];
static Burst bursts[MAX_BURSTS];
static float flareAge = 99.0f;
static Vector2 flareCenter;
static Color flareColor;
#define FLASH_TIME 0.32f
#define FLARE_TIME 0.7f
static float frand(void) { return (float)rand() / (float)RAND_MAX; }
static void queueBurst(Vector2 pos, float delay, float radius, int sparkCount, Color color) {
    for (int i = 0; i < MAX_BURSTS; i++) {
        if (bursts[i].active) continue;
        bursts[i] = (Burst){ pos, delay, 0.0f, radius, sparkCount, color, true };
        return;
    }
}
static void goOff(Burst *b) {
    for (int k = 0, i = 0; k < b->sparks && i < MAX_SPARKS; i++) {
        if (sparks[i].active) continue;
        float a = (k + frand() * 0.6f) / (float)b->sparks * 2.0f * PI;
        float sp = b->radius * (2.3f + frand() * 1.0f);
        Color c = frand() < 0.25f ? THEME_CREAM : b->color;
        sparks[i] = (Spark){ b->pos, { cosf(a) * sp, sinf(a) * sp }, 0.0f, 0.75f + frand() * 0.45f,
                             2.6f + frand() * 2.4f, c, true };
        sparks[i].life = sparks[i].maxLife;
        k++;
    }
}
int fireworkSparkBudget(const Settings *s, int tier) {
    if (s == NULL || !s->ParticlesEnabled || s->ParticleScale <= 0.0f) return 0;
    int n = (int)((22 + 8 * tier) * s->ParticleScale);
    return n < 6 ? 6 : (n > 60 ? 60 : n);
}
void spawnClearFireworks(GameState *gameState, int tier, int kind) {
    spawnBoardFireworks(gameState->boards->leftBoard, gameState->settings, gameState->characterId, tier, kind);
}
void spawnBoardFireworks(const Board *board, const Settings *s, int characterId, int tier, int kind) {
    if (tier <= 0 || board == NULL || s == NULL) return;
    if (tier > 3) tier = 3;
    float bs = (float)s->BlockSize;
    float bw = board->xBlocks * bs;
    float top = board->startY + BUFFER_ROWS * bs, bottom = board->startY + board->yBlocks * bs;
    Color identity = uiCharacterColor(characterId, THEME_GOLD);
    Color kindColor = kind == CALLOUT_PC ? THEME_GOLD : kind == CALLOUT_TSPIN ? THEME_PIECE_T
                    : kind == CALLOUT_TETORISU ? THEME_PIECE_I : THEME_CREAM;
    int n = fireworkSparkBudget(s, tier);
    if (kind == CALLOUT_PC) {
        // a ring of bursts all round the board, and the sky flares behind it
        for (int i = 0; i < 8; i++) {
            float a = i / 8.0f * 2.0f * PI - PI / 2;
            Vector2 c = { board->startX + bw / 2 + cosf(a) * (bw * 0.5f + 90.0f),
                          (top + bottom) / 2 + sinf(a) * ((bottom - top) * 0.5f + 20.0f) };
            queueBurst(c, i * 0.07f, 95.0f, n, i % 2 ? identity : THEME_GOLD);
        }
        flareAge = 0.0f;
        flareCenter = (Vector2){ board->startX + bw / 2, (top + bottom) / 2 };
        flareColor = THEME_GOLD;
        return;
    }
    // 1-3 bursts on the board's sides, alternating left/right, never on the stack
    int count = tier;
    bool left = frand() < 0.5f;
    for (int i = 0; i < count; i++, left = !left) {
        float y = top + (0.05f + frand() * 0.5f) * (bottom - top);
        float x = left ? board->startX - 50 - frand() * 60 : board->startX + bw + 50 + frand() * 60;
        queueBurst((Vector2){ x, y }, i * 0.14f, 70.0f + 20.0f * tier, n, i % 2 ? identity : kindColor);
    }
}
static void updateFireworks(float dt) {
    for (int i = 0; i < MAX_BURSTS; i++) {
        Burst *b = &bursts[i];
        if (!b->active) continue;
        if (b->delay > 0) {
            b->delay -= dt;
            if (b->delay <= 0) goOff(b);
            continue;
        }
        b->age += dt;
        if (b->age > FLASH_TIME) b->active = false;
    }
    float drag = expf(-2.6f * dt);
    for (int i = 0; i < MAX_SPARKS; i++) {
        Spark *p = &sparks[i];
        if (!p->active) continue;
        p->life -= dt;
        if (p->life <= 0) { p->active = false; continue; }
        p->vel.x *= drag;
        p->vel.y = p->vel.y * drag + 90.0f * dt;
        p->pos.x += p->vel.x * dt;
        p->pos.y += p->vel.y * dt;
    }
    if (flareAge < FLARE_TIME) flareAge += dt;
}
void drawFireworks(void) {
    if (flareAge < FLARE_TIME) {
        float k = 1.0f - flareAge / FLARE_TIME;
        DrawCircleGradient(flareCenter, 720.0f, ColorAlpha(flareColor, 0.30f * k * k), BLANK);
    }
    BeginBlendMode(BLEND_ADDITIVE);
    for (int i = 0; i < MAX_BURSTS; i++) {
        Burst *b = &bursts[i];
        if (!b->active || b->delay > 0) continue;
        float t = b->age / FLASH_TIME;
        float r = b->radius * (0.3f + 0.9f * t);
        DrawRing(b->pos, r * 0.80f, r, 0, 360, 40, ColorAlpha(b->color, 0.65f * (1.0f - t)));
        DrawCircleV(b->pos, b->radius * 0.28f * (1.0f - t), ColorAlpha(THEME_CREAM, 0.9f * (1.0f - t)));
    }
    for (int i = 0; i < MAX_SPARKS; i++) {
        Spark *p = &sparks[i];
        if (!p->active) continue;
        float t = p->life / p->maxLife;
        Color c = ColorAlpha(p->color, t * t);
        Vector2 tail = { p->pos.x - p->vel.x * 0.05f, p->pos.y - p->vel.y * 0.05f };
        DrawLineEx(tail, p->pos, p->size * 0.8f, ColorAlpha(c, 0.5f * t));
        DrawCircleV(p->pos, p->size * (0.6f + 0.4f * t), c);
    }
    EndBlendMode();
}
int activeFireworkSparks(void) {
    int n = 0;
    for (int i = 0; i < MAX_SPARKS; i++) if (sparks[i].active) n++;
    return n;
}
int pendingFireworkBursts(void) {
    int n = 0;
    for (int i = 0; i < MAX_BURSTS; i++) if (bursts[i].active) n++;
    return n;
}
void clearFireworks(void) {
    for (int i = 0; i < MAX_SPARKS; i++) sparks[i].active = false;
    for (int i = 0; i < MAX_BURSTS; i++) bursts[i].active = false;
    flareAge = 99.0f;
}
// Screenshot harness only (tetorisuTestFxFreeze): holds every effect still.
static bool fxFrozen = false;
void particlesFreeze(bool frozen) { fxFrozen = frozen; }
bool particlesFrozen(void) { return fxFrozen; }
void updateParticles(float dt) {
    if (fxFrozen) return;
    updateFireworks(dt);
    for (int i = 0; i < MAX_PARTICLES; i++) {
        if (!particles[i].active) continue;
        particles[i].life -= dt;
        if (particles[i].life <= 0) { particles[i].active = false; continue; }
        particles[i].vel.y += 700.0f * dt;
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
