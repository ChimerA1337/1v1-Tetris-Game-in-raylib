// W-361 festival finale (see model/finale.h).
#include "model/finale.h"
#include "model/lineSends.h"
#include "model/tetorisuLogic.h"
#include "model/minos.h"
#include "view/block.h"
#include "shared/audio.h"
#include "shared/definitions.h"
#include <math.h>
int finaleStepAt(float clock) {
    if (clock < FINALE_HEAT_AT) return 0;
    return 1 + (int)floorf((clock - FINALE_HEAT_AT) / FINALE_STEP_SECONDS + 1e-4f);
}
double finaleMultAt(int step) {
    if (step <= 0) return 1.0;
    double m = pow(FINALE_STEP_MULT, step);
    return m > FINALE_MULT_CAP ? FINALE_MULT_CAP : m;
}
static float rowGap(int k) {
    float g = FINALE_RISE_GAP_FIRST - FINALE_RISE_GAP_STEP * (float)k;
    return g < FINALE_RISE_GAP_MIN ? FINALE_RISE_GAP_MIN : g;
}
float finaleRowTime(int k) {
    float t = FINALE_RISE_AT;
    for (int i = 0; i < k; i++) t += rowGap(i);
    return t;
}
int finaleRowsDueAt(float clock) {
    if (clock < FINALE_RISE_AT) return 0;
    int k = 0;
    float t = FINALE_RISE_AT;
    while (t <= clock + 1e-4f && k < 100000) {
        t += rowGap(k);
        k++;
    }
    return k;
}
int finaleHoleColumn(unsigned seed, int k, int width) {
    if (width <= 0) return 0;
    uint32_t h = seed * 2654435761u ^ (uint32_t)(k + 1) * 2246822519u;
    h ^= h >> 15;
    h *= 2246822519u;
    h ^= h >> 13;
    h *= 3266489917u;
    h ^= h >> 16;
    return (int)(h % (uint32_t)width);
}
double finaleAttackMult(const GameState *gs) {
    return gs->finale.enabled ? finaleMultAt(gs->finale.step) : 1.0;
}
float finaleHeat(int step) {
    float h = step / 10.0f;
    return h < 0 ? 0 : (h > 1 ? 1 : h);
}
void finaleReset(GameState *gs) {
    gs->finale.clock = 0;
    gs->finale.step = 0;
    gs->finale.rowsRisen = 0;
    gs->finale.hostOffset = 0;
}
void finaleRiseRow(GameState *gs) {
    Board *board = gs->boards->leftBoard;
    int hole = finaleHoleColumn(gs->rngSeed, gs->finale.rowsRisen, board->xBlocks);
    gs->finale.rowsRisen++;
    recieveLine(gs, hole);
    board->pushAnim = GARBAGE_PUSH_DURATION;
    undoClear(gs);   // like landed garbage: the rows it pushed cannot be lifted out
    // the active piece rides up out of the new row
    if (gs->mino != NULL) {
        for (int up = 0; up < BUFFER_ROWS && !isLocationLegal(gs); up++) moveMinoY(gs->mino, -1);
        if (gs->ghostMino != NULL) {
            copyMinoPosition(gs->mino, gs->ghostMino);
            softDropGhost(gs);
        }
    }
    for (int x = 0; x < board->xBlocks && !gs->dead; x++)
        for (int y = 0; y < BUFFER_ROWS; y++)
            if (getBlock(board, x, y)->occupied) { gs->dead = true; break; }
}
int finaleAdvance(GameState *gs, float clock, bool audible) {
    if (!gs->finale.enabled || gs->dead) return 0;
    if (clock > gs->finale.clock) gs->finale.clock = clock;
    int step = finaleStepAt(gs->finale.clock);
    if (step > gs->finale.step) {
        gs->finale.step = step;
        gs->finale.announceSerial++;
        if (audible) playSfx(SFX_TAIKO_ROLL);
    }
    int due = finaleRowsDueAt(gs->finale.clock), risen = 0;
    while (gs->finale.rowsRisen < due && !gs->dead) {
        finaleRiseRow(gs);
        risen++;
    }
    if (risen > 0 && audible) playSfxAt(SFX_GARBAGE, 0.55f, 1.0f);
    return risen;
}
