// W-360 incense fuse (see model/fuse.h).
#include "model/fuse.h"
#include "model/abilities.h"
#include "model/tetorisuLogic.h"
#include "shared/audio.h"
#include <math.h>
bool fuseActive(const GameState *gs) {
    return gs->fuse.enabled && !gs->cheats.noFuse && gs->mino != NULL && !gs->dead;
}
void fuseNewPiece(GameState *gs) {
    gs->fuse.timer = FUSE_SECONDS;
    gs->fuse.holdUsed = false;
    gs->fuse.tickStage = 0;
}
void fuseOnHold(GameState *gs) {
    if (gs->fuse.holdUsed) return;
    gs->fuse.holdUsed = true;
    gs->fuse.timer = FUSE_SECONDS;
    gs->fuse.tickStage = 0;
}
void fuseLock(GameState *gs) {
    if (gs->mino == NULL || gs->dead) return;
    gs->fuse.locks++;
    gs->fuse.lockSerial++;
    spawnMino(gs);   // hardDrop + the next piece (its fresh fuse)
}
bool fuseTick(GameState *gs, float dt, bool audible) {
    if (!fuseActive(gs) || gs->countdown > 0 || dt <= 0) return false;
    if (placementStalled(gs)) return false;   // the stall holds the fuse too
    gs->fuse.timer -= dt;
    if (audible && gs->fuse.timer > 0 && gs->fuse.timer <= FUSE_WARN_SECONDS) {
        int stage = (int)ceilf(gs->fuse.timer / FUSE_TICK_STEP);
        if (stage != gs->fuse.tickStage) {
            gs->fuse.tickStage = stage;
            // the last tick a little higher, all of them quiet
            playSfxAt(SFX_FUSE_TICK, 1.0f, stage <= 1 ? 1.19f : 1.0f);
        }
    }
    if (gs->fuse.timer > 0) return false;
    fuseLock(gs);
    return true;
}
float fuseFraction(const GameState *gs) {
    float f = gs->fuse.timer / FUSE_SECONDS;
    return f < 0 ? 0 : (f > 1 ? 1 : f);
}
bool fuseUrgent(const GameState *gs) {
    return fuseActive(gs) && gs->fuse.timer <= FUSE_BOT_MARGIN;
}
unsigned char fuseEncode(const GameState *gs) {
    if (!fuseActive(gs)) return FUSE_WIRE_NONE;
    return (unsigned char)lroundf(fuseFraction(gs) * 254.0f);
}
float fuseDecode(unsigned char q) {
    return q == FUSE_WIRE_NONE ? -1.0f : q / 254.0f;
}
