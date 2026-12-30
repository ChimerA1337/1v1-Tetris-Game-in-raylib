// W-350: Jiawei's Undo history (model/undo.h).
#include "model/undo.h"
#include "model/fuse.h"
#include "model/gameState.h"
#include "model/tetorisuLogic.h"
#include "model/minos.h"
#include "model/board.h"
#include "model/surge.h"
#include "model/randomizer.h"
#include "view/block.h"
#include "view/hold.h"
#include "view/preview.h"
#include "shared/characters.h"
#include "shared/definitions.h"
#include <stdlib.h>
#include <string.h>
static UndoStep *stepAt(UndoHistory *u, int fromTop) {
    int i = (u->top - 1 - fromTop) % UNDO_HISTORY_MAX;
    if (i < 0) i += UNDO_HISTORY_MAX;
    return &u->steps[i];
}
void undoClear(GameState *gs) {
    gs->undo.count = 0;
    gs->undo.top = 0;
    gs->undo.pendingValid = false;
}
void undoReset(GameState *gs) {
    undoClear(gs);
    gs->undo.charges = UNDO_CHARGES;
}
int undoDepth(const GameState *gs) { return gs->undo.count; }
int undoCharges(const GameState *gs) { return gs->undo.charges; }
static void copyBag(int *dst, const int *src, int size) {
    for (int i = 0; i < UNDO_BAG_MAX; i++) dst[i] = i < size ? src[i] : 0;
}
void undoBeforeLock(GameState *gs) {
    UndoHistory *u = &gs->undo;
    u->pendingValid = false;
    // only Jiawei can undo; the board must fit the snapshot
    if (gs->characterId != CHARACTER_JIAWEI || gs->mino == NULL || gs->bags == NULL) return;
    Board *board = gs->boards->leftBoard;
    if (board->xBlocks * board->yBlocks > UNDO_MAX_CELLS || gs->bags->size > UNDO_BAG_MAX) return;
    UndoStep *st = &u->pending;
    st->w = board->xBlocks;
    st->h = board->yBlocks;
    for (int y = 0; y < st->h; y++)
        for (int x = 0; x < st->w; x++) {
            Block *b = getBlock(board, x, y);
            st->cells[y * st->w + x].occupied = b->occupied;
            st->cells[y * st->w + x].color = b->color;
        }
    st->pieceType = (int)gs->mino->minoType;
    st->holdHasMino = gs->hold != NULL && gs->hold->hasMino;
    st->holdType = gs->hold != NULL ? (int)gs->hold->minoType : 0;
    st->bagSize = gs->bags->size;
    st->bagsUsed = gs->bags->bagsUsed;
    st->lisaBag = gs->bags->lisaBag;
    copyBag(st->bag1, gs->bags->bag1, st->bagSize);
    copyBag(st->bag2, gs->bags->bag2, st->bagSize);
    st->combo = gs->combo;
    st->maxCombo = gs->maxCombo;
    st->b2b = gs->b2b;
    st->comboSent = gs->comboSent;
    st->piecesPlaced = gs->piecesPlaced;
    st->linesCleared = gs->linesCleared;
    st->finesseErrors = gs->finesseErrors;
    st->attackTotal = gs->attackTotal;
    st->bestClearRank = gs->bestClearRank;
    st->bestClearKind = gs->bestClearKind;
    memcpy(st->bestClearText, gs->bestClearText, sizeof(st->bestClearText));
    st->lastClearGarbageRows = gs->lastClearGarbageRows;
    st->garbageClears = gs->garbageClears;
    st->garbageClearAttack = gs->garbageClearAttack;
    st->lastTSpinAnchorX = gs->lastTSpinAnchorX;
    garbageSyncPackets(gs);
    st->linesToRecieve = gs->linesToRecieve;
    st->packetCount = gs->garbagePacketCount < UNDO_PACKETS_MAX ? gs->garbagePacketCount : UNDO_PACKETS_MAX;
    for (int i = 0; i < UNDO_PACKETS_MAX; i++) {
        st->packet[i] = i < st->packetCount ? gs->garbagePacket[i] : 0;
        st->packetSurge[i] = i < st->packetCount ? gs->garbagePacketSurge[i] : false;
    }
    st->garbageTimer = gs->garbageTimer;
    st->elapsed = gs->elapsedTime;
    u->linesSentBefore = gs->linesSent;
    u->zenLinesBefore = gs->zoneActive ? gs->zoneLines : 0;
    u->chargeBefore = gs->abilityCharge;
    u->pendingValid = true;
}
void undoAfterLock(GameState *gs) {
    UndoHistory *u = &gs->undo;
    if (!u->pendingValid) return;
    u->pendingValid = false;
    int zenNow = gs->zoneActive ? gs->zoneLines : 0;
    // barriers: lines already sent cannot be called back, banked zen lines have
    // moved the stack, and a top-out ends the game
    if (gs->linesSent != u->linesSentBefore || zenNow > u->zenLinesBefore || gs->dead) {
        undoClear(gs);
        return;
    }
    UndoStep *st = &u->pending;
    st->cancelled = st->linesToRecieve - gs->linesToRecieve;
    if (st->cancelled < 0) st->cancelled = 0;
    st->chargeGained = gs->abilityCharge - u->chargeBefore;
    if (st->chargeGained < 0) st->chargeGained = 0;
    for (int c = 0; c < 4; c++) {
        st->placedCells[c][0] = gs->lastPlacedCells[c][0];
        st->placedCells[c][1] = gs->lastPlacedCells[c][1];
    }
    u->steps[u->top] = *st;
    u->top = (u->top + 1) % UNDO_HISTORY_MAX;
    if (u->count < UNDO_HISTORY_MAX) u->count++;
}
static Mino *spawnType(Board *board, int type) {
    switch (type) {
        case MinoI: return spawnI(board);
        case MinoO: return spawnO(board);
        case MinoT: return spawnT(board);
        case MinoL: return spawnL(board);
        case MinoJ: return spawnJ(board);
        case MinoS: return spawnS(board);
        case MinoZ: return spawnZ(board);
        default:    return spawnT(board);
    }
}
static void pushPacketTo(int *pk, bool *sg, int *n, int lines, bool surge) {
    if (lines <= 0) return;
    if (*n >= GARBAGE_PACKETS_MAX) { pk[*n - 1] += lines; return; }
    pk[*n] = lines;
    sg[*n] = surge;
    (*n)++;
}
// The lock's cancel took its lines from the front of the queue (oldest
// first). Put them back there; whatever arrived since stays queued behind.
static void restoreGarbage(GameState *gs, const UndoStep *st) {
    if (st->cancelled <= 0) return;
    garbageSyncPackets(gs);
    int pk[GARBAGE_PACKETS_MAX];
    bool sg[GARBAGE_PACKETS_MAX];
    int n = 0, left = st->cancelled, partial = 0;
    for (int i = 0; i < st->packetCount && left > 0; i++) {
        int take = st->packet[i] < left ? st->packet[i] : left;
        left -= take;
        if (take == st->packet[i]) pushPacketTo(pk, sg, &n, take, st->packetSurge[i]);
        else partial = take;   // the rest of this packet is still the front one
    }
    for (int j = 0; j < gs->garbagePacketCount; j++) {
        int lines = gs->garbagePacket[j] + (j == 0 ? partial : 0);
        pushPacketTo(pk, sg, &n, lines, gs->garbagePacketSurge[j]);
    }
    if (gs->garbagePacketCount == 0) pushPacketTo(pk, sg, &n, partial, false);
    if (left > 0) pushPacketTo(pk, sg, &n, left, false);   // cheat lines without a packet
    for (int i = 0; i < GARBAGE_PACKETS_MAX; i++) {
        gs->garbagePacket[i] = i < n ? pk[i] : 0;
        gs->garbagePacketSurge[i] = i < n ? sg[i] : false;
    }
    gs->garbagePacketCount = n;
    gs->linesToRecieve += st->cancelled;
    // the timer runs on as if the cancel never happened: the queue was
    // counting down from st->garbageTimer when the piece locked
    float t = st->garbageTimer - (gs->elapsedTime - st->elapsed);
    if (t < 0) t = 0;
    if (t < gs->garbageTimer) gs->garbageTimer = t;
}
bool undoStep(GameState *gs) {
    UndoHistory *u = &gs->undo;
    if (u->count <= 0 || u->charges <= 0) return false;
    Board *board = gs->boards->leftBoard;
    UndoStep *st = stepAt(u, 0);
    if (st->w != board->xBlocks || st->h != board->yBlocks) { undoClear(gs); return false; }
    for (int y = 0; y < st->h; y++)
        for (int x = 0; x < st->w; x++) {
            Block *b = getBlock(board, x, y);
            b->occupied = st->cells[y * st->w + x].occupied;
            b->color = st->cells[y * st->w + x].color;
        }
    if (gs->bags->size != st->bagSize) {
        free(gs->bags->bag1);
        free(gs->bags->bag2);
        gs->bags->bag1 = malloc(sizeof(int) * st->bagSize);
        gs->bags->bag2 = malloc(sizeof(int) * st->bagSize);
        gs->bags->size = st->bagSize;
    }
    memcpy(gs->bags->bag1, st->bag1, sizeof(int) * st->bagSize);
    memcpy(gs->bags->bag2, st->bag2, sizeof(int) * st->bagSize);
    gs->bags->bagsUsed = st->bagsUsed;
    gs->bags->lisaBag = st->lisaBag;
    if (gs->hold != NULL) {
        gs->hold->hasMino = st->holdHasMino;
        gs->hold->minoType = (MinoType)st->holdType;
    }
    gs->combo = st->combo;
    gs->maxCombo = st->maxCombo;
    gs->b2b = st->b2b;
    gs->comboSent = st->comboSent;
    gs->piecesPlaced = st->piecesPlaced;
    gs->linesCleared = st->linesCleared;
    gs->finesseErrors = st->finesseErrors;
    gs->attackTotal = st->attackTotal;
    gs->bestClearRank = st->bestClearRank;
    gs->bestClearKind = st->bestClearKind;
    memcpy(gs->bestClearText, st->bestClearText, sizeof(gs->bestClearText));
    gs->lastClearGarbageRows = st->lastClearGarbageRows;
    gs->garbageClears = st->garbageClears;
    gs->garbageClearAttack = st->garbageClearAttack;
    gs->lastTSpinAnchorX = st->lastTSpinAnchorX;
    restoreGarbage(gs, st);
    gs->abilityCharge -= st->chargeGained;
    if (gs->abilityCharge < 0) gs->abilityCharge = 0;
    if (gs->mino != NULL) freeMino(gs->mino);
    gs->mino = spawnType(board, st->pieceType);
    gs->mino->color = getMinoColor(gs->mino->minoType);
    if (gs->settings != NULL) spawnGhostMino(gs);   // a ghost of the returned piece
    fuseNewPiece(gs);   // W-360: the returned piece gets a fresh fuse
    gs->pendingSpinType = -1;
    gs->spinTier = 0;
    gs->lastActionWasRotation = false;
    gs->undoFxActive = true;
    gs->undoFxTimer = UNDO_FX_DURATION;
    for (int c = 0; c < 4; c++) {
        gs->undoFxCells[c][0] = st->placedCells[c][0];
        gs->undoFxCells[c][1] = st->placedCells[c][1];
    }
    if (gs->previewCol != NULL) updatePreviewCol(gs->previewCol, gs->bags);
    u->top = (u->top - 1 + UNDO_HISTORY_MAX) % UNDO_HISTORY_MAX;
    u->count--;
    u->charges--;
    beginMinoTracking(gs);
    return true;
}
