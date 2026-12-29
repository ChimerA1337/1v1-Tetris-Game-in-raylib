#include "model/replay.h"
#include "model/board.h"
#include "model/minos.h"
#include "model/randomizer.h"
#include "view/block.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void replayReset(GameState *gs, unsigned seed) {
    gs->rngSeed = seed;
    gs->replayHead = 0;
    gs->replayCount = 0;
}

void replaySeedBags(GameState *gs, unsigned seed) {
    gs->rngSeed = seed;
    srand(seed);
    if (gs->bags != NULL) freeBags(gs->bags);
    gs->bags = createBagsDoubleT(gs->doubleTBag);
}

void replayRecord(GameState *gs, long frame, int input) {
    unsigned enc = ((unsigned)frame << 8) | ((unsigned)input & 0xFFu);
    gs->replayRing[gs->replayHead] = (int)enc;
    gs->replayHead = (gs->replayHead + 1) % REPLAY_RING_CAP;
    gs->replayCount++;
}

int replayEventCount(const GameState *gs) {
    return gs->replayCount;
}

static long replayRetainedStart(const GameState *gs) {
    return gs->replayCount > REPLAY_RING_CAP ? (long)gs->replayCount - REPLAY_RING_CAP : 0;
}

bool replayEventAt(const GameState *gs, long index, long *frame, int *input) {
    if (index < replayRetainedStart(gs) || index >= gs->replayCount) return false;
    long slot = index % REPLAY_RING_CAP;
    unsigned enc = (unsigned)gs->replayRing[slot];
    if (frame) *frame = (long)(enc >> 8);
    if (input) *input = (int)(enc & 0xFFu);
    return true;
}

static void hashBytes(unsigned long long *h, const void *data, size_t len) {
    const unsigned char *p = data;
    for (size_t i = 0; i < len; i++) {
        *h ^= p[i];
        *h *= 1099511628211ULL;
    }
}

unsigned long long replayStateHash(const GameState *gs) {
    unsigned long long h = 1469598103934665603ULL;
    hashBytes(&h, &gs->rngSeed, sizeof(gs->rngSeed));
    Board *b = gs->boards->leftBoard;
    hashBytes(&h, &b->xBlocks, sizeof(b->xBlocks));
    hashBytes(&h, &b->yBlocks, sizeof(b->yBlocks));
    for (int y = 0; y < b->yBlocks; y++) {
        for (int x = 0; x < b->xBlocks; x++) {
            Block *blk = getBlock(b, x, y);
            hashBytes(&h, &blk->occupied, sizeof(blk->occupied));
            hashBytes(&h, &blk->color, sizeof(blk->color));
        }
    }
    if (gs->mino != NULL) {
        hashBytes(&h, &gs->mino->minoType, sizeof(gs->mino->minoType));
        hashBytes(&h, &gs->mino->rotation, sizeof(gs->mino->rotation));
        hashBytes(&h, &gs->mino->anchor->x, sizeof(gs->mino->anchor->x));
        hashBytes(&h, &gs->mino->anchor->y, sizeof(gs->mino->anchor->y));
    } else {
        int nul = -1;
        hashBytes(&h, &nul, sizeof(nul));
    }
    hashBytes(&h, &gs->piecesPlaced, sizeof(gs->piecesPlaced));
    hashBytes(&h, &gs->linesCleared, sizeof(gs->linesCleared));
    hashBytes(&h, &gs->combo, sizeof(gs->combo));
    hashBytes(&h, &gs->linesSent, sizeof(gs->linesSent));
    hashBytes(&h, &gs->dead, sizeof(gs->dead));
    return h;
}

// W-322: a game with cheat commands is not replayable (they change the state
// outside the recorded inputs), so it is never saved.
bool replaySave(const GameState *gs, const char *path) {
    if (gs->cheats.used) return false;
    FILE *f = fopen(path, "w");
    if (!f) return false;
    long start = replayRetainedStart(gs);
    fprintf(f, "tetorisu-replay 1\nseed %u\ncount %d\n", gs->rngSeed, (int)(gs->replayCount - start));
    for (long i = start; i < gs->replayCount; i++) {
        long frame;
        int input;
        if (!replayEventAt(gs, i, &frame, &input)) break;
        fprintf(f, "%ld %d\n", frame, input);
    }
    fclose(f);
    return true;
}

bool replayLoad(GameState *gs, const char *path) {
    FILE *f = fopen(path, "r");
    if (!f) return false;
    char magic[32];
    int version = 0, count = 0;
    unsigned seed = 0;
    bool ok = fscanf(f, "%31s %d", magic, &version) == 2 && strcmp(magic, "tetorisu-replay") == 0 && version == 1;
    ok = ok && fscanf(f, "%31s %u", magic, &seed) == 2 && strcmp(magic, "seed") == 0;
    ok = ok && fscanf(f, "%31s %d", magic, &count) == 2 && strcmp(magic, "count") == 0 && count >= 0;
    if (ok) {
        replayReset(gs, seed);
        for (long i = 0; i < count; i++) {
            long frame;
            int input;
            if (fscanf(f, "%ld %d", &frame, &input) != 2) { ok = false; break; }
            replayRecord(gs, frame, input);
        }
    }
    fclose(f);
    if (ok) replaySeedBags(gs, seed);
    return ok;
}

int replayDump(const GameState *gs, char *out, size_t cap) {
    size_t used = 0;
    int n = snprintf(out, cap, "replay seed=%u events=%d%s\n", gs->rngSeed, gs->replayCount,
                     gs->cheats.used ? " cheats=1 (not replayable)" : "");
    if (n < 0) return 0;
    used = (size_t)n < cap ? (size_t)n : cap;
    for (long i = replayRetainedStart(gs); i < gs->replayCount && used < cap; i++) {
        long frame;
        int input;
        if (!replayEventAt(gs, i, &frame, &input)) break;
        n = snprintf(out + used, cap - used, "f=%ld in=%d\n", frame, input);
        if (n < 0) break;
        used += (size_t)n < cap - used ? (size_t)n : cap - used;
    }
    return (int)used;
}
