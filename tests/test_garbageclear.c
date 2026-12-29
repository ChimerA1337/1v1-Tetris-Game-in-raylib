// W-331 the garbage-clear penalty: a clear that takes a garbage row sends half.
#include "test.h"
#include "model/garbageClear.h"
#include "model/surge.h"
#include "model/tetorisuLogic.h"
#include "model/lineSends.h"
#include "model/abilities.h"
#include "model/board.h"
#include "model/minos.h"
#include "shared/definitions.h"
#include "net/network.h"
#include "view/block.h"
#include "view/theme.h"
#include <string.h>

static GameState *gcGame(void) {
    GameState *gs = createGameState();
    resetGameSeeded(gs, 11);
    gs->damageMultiplier = 1.0;
    return gs;
}
// `rows` full rows at the bottom, the lowest `garbage` of them garbage rows (9
// slate cells, the hole filled by a piece), the rest the player's own. With
// pc false one stray own cell stays above. comboBefore is the combo the
// placement continues (clearLines adds 1). Returns the lines sent.
static int garbageClear(GameState *gs, int rows, int garbage, int spin, int tier, int comboBefore, bool pc) {
    Board *b = gs->boards->leftBoard;
    int h = b->yBlocks, w = b->xBlocks;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            getBlock(b, x, y)->occupied = false;
            getBlock(b, x, y)->color = THEME_WELL;
        }
    for (int i = 0; i < rows; i++) {
        int y = h - 1 - i;
        for (int x = 0; x < w; x++) {
            getBlock(b, x, y)->occupied = true;
            getBlock(b, x, y)->color = i < garbage && x != 3 ? THEME_GARBAGE : THEME_PIECE_T;
        }
    }
    if (!pc) {
        getBlock(b, 0, h - rows - 1)->occupied = true;
        getBlock(b, 0, h - rows - 1)->color = THEME_PIECE_L;
    }
    gs->piecesPlaced++;
    gs->combo = comboBefore;
    gs->pendingSpinType = spin;
    gs->spinTier = tier;
    gs->linesToRecieve = 0;
    gs->garbagePacketCount = 0;
    int before = gs->linesSent;
    clearLines(gs);
    return gs->linesSent - before;
}

void test_garbage_rows_are_identified(void) {
    GameState *gs = gcGame();
    Board *b = gs->boards->leftBoard;
    int h = b->yBlocks;
    CHECK(isGarbageCell(THEME_GARBAGE));
    for (int t = MinoI; t <= MinoZ; t++) CHECK(!isGarbageCell(getMinoColor((MinoType)t)));
    CHECK(!isGarbageCell(THEME_ZEN_ROW) && !isGarbageCell(THEME_WELL));
    // received garbage is marked, and keeps its mark as more pushes it up
    gs->linesToRecieve = 2;
    gs->garbagePacketCount = 0;
    recieveLines(gs);
    CHECK(rowIsGarbage(b, h - 1) && rowIsGarbage(b, h - 2) && !rowIsGarbage(b, h - 3));
    gs->linesToRecieve = 1;
    gs->garbagePacketCount = 0;
    recieveLines(gs);
    CHECK(rowIsGarbage(b, h - 3) && !rowIsGarbage(b, h - 4));
    // a garbage row whose hole a piece filled is still one, and full
    for (int x = 0; x < b->xBlocks; x++)
        if (!getBlock(b, x, h - 3)->occupied) {
            getBlock(b, x, h - 3)->occupied = true;
            getBlock(b, x, h - 3)->color = THEME_PIECE_I;
        }
    CHECK(rowIsGarbage(b, h - 3) && fullGarbageRows(b, 0, h) == 1);
    CHECK(garbageClearMult(0) == 1.0 && garbageClearMult(1) == 0.5 && garbageClearMult(4) == 0.5);
    freeGameState(gs);
}

void test_garbage_clears_send_half(void) {
    GameState *gs = gcGame();
    // own rows first: the base table
    CHECK(garbageClear(gs, 1, 0, -1, 0, 0, false) == 0);
    CHECK(garbageClear(gs, 2, 0, -1, 0, 0, false) == 1);
    CHECK(garbageClear(gs, 4, 0, -1, 0, 0, false) == 4);
    CHECK(garbageClear(gs, 2, 0, MinoT, 2, 0, false) == 4);
    // the same clears through garbage, rounded down: 0, 0, 2, 2, 3, 1
    CHECK(garbageClear(gs, 1, 1, -1, 0, 0, false) == 0);
    CHECK(garbageClear(gs, 2, 2, -1, 0, 0, false) == 0);
    CHECK(garbageClear(gs, 4, 4, -1, 0, 0, false) == 2);
    CHECK(garbageClear(gs, 2, 2, MinoT, 2, 0, false) == 2);
    CHECK(garbageClear(gs, 3, 1, MinoT, 2, 0, false) == 3);   // TST 6
    CHECK(garbageClear(gs, 3, 3, -1, 0, 0, false) == 1);      // triple 2
    // mixed rows: one garbage row under three own rows still halves
    CHECK(garbageClear(gs, 4, 1, -1, 0, 0, false) == 2);
    CHECK(gs->lastClearGarbageRows == 1);
    CHECK(garbageClear(gs, 4, 0, -1, 0, 0, false) == 4 && gs->lastClearGarbageRows == 0);
    // with a combo: the multiplied attack is halved, then rounded down once
    // tetorisu at combo 3 (x = 2): 4 x 1.5 = 6 -> 3
    CHECK(garbageClear(gs, 4, 0, -1, 0, 2, false) == 6);
    CHECK(garbageClear(gs, 4, 2, -1, 0, 2, false) == 3);
    // double at combo 5 (x = 4): 1 x 2 = 2 -> 1
    CHECK(garbageClear(gs, 2, 0, -1, 0, 4, false) == 2);
    CHECK(garbageClear(gs, 2, 1, -1, 0, 4, false) == 1);
    // single at combo 4 (x = 3): ln(1 + 3.75) = 1.56 -> 1 own, 0.78 -> 0 through garbage
    CHECK(garbageClear(gs, 1, 0, -1, 0, 3, false) == 1);
    CHECK(garbageClear(gs, 1, 1, -1, 0, 3, false) == 0);
    // TSD at combo 3: 4 x 1.5 = 6 -> 3
    CHECK(garbageClear(gs, 2, 1, MinoT, 2, 2, false) == 3);
    // a perfect clear through garbage: 8 -> 4
    CHECK(garbageClear(gs, 2, 0, -1, 0, 0, true) == PC_ATTACK);
    CHECK(garbageClear(gs, 2, 2, -1, 0, 0, true) == PC_ATTACK / 2);
    // the round's tally
    CHECK(gs->garbageClears > 0 && gs->garbageClearAttack > 0);
    freeGameState(gs);
}

void test_garbage_penalty_stacks_with_character_multipliers(void) {
    GameState *gs = gcGame();
    // Jiawei's 0.8: a garbage tetorisu sends floor(4 x 0.8 x 0.5) = floor(1.6) = 1
    gs->damageMultiplier = 0.8;
    CHECK(garbageClear(gs, 4, 0, -1, 0, 0, false) == 3);   // floor(3.2)
    CHECK(garbageClear(gs, 4, 1, -1, 0, 0, false) == 1);
    // Lisa's Spike (1.5x on T-spins): a garbage TSD sends 4 x 1.5 x 0.5 = 3
    gs->damageMultiplier = 1.0;
    gs->spikeTimer = 5.0f;
    CHECK(garbageClear(gs, 2, 0, MinoT, 2, 0, false) == 6);
    CHECK(garbageClear(gs, 2, 2, MinoT, 2, 0, false) == 3);
    // 1.25 x 0.5 on a garbage tetorisu: 2.5 -> 2 (one rounding, not two)
    gs->spikeTimer = 0;
    gs->damageMultiplier = 1.25;
    CHECK(garbageClear(gs, 4, 4, -1, 0, 0, false) == 2);
    freeGameState(gs);
}

void test_garbage_penalty_spares_surge_and_streaks(void) {
    GameState *gs = gcGame();
    // the clear still counts for back-to-back and combo
    gs->b2b = B2B_NONE;
    garbageClear(gs, 4, 4, -1, 0, 0, false);
    CHECK(gs->b2b == 0 && gs->combo == 1);
    garbageClear(gs, 2, 2, MinoT, 2, 3, false);
    CHECK(gs->b2b == 1 && gs->combo == 4);
    // a surge released by a garbage clear is not halved: B2B x8 broken by a
    // garbage double sends the full 8 (the double itself sends 0)
    gs->b2b = 8;
    int serial = gs->surgeSerial;
    int sent = garbageClear(gs, 2, 2, -1, 0, 0, false);
    CHECK(gs->surgeSerial == serial + 1);
    CHECK(sent == surgePower(8));
    CHECK(gs->surgeRawSeg[0] + gs->surgeRawSeg[1] + gs->surgeRawSeg[2] == 8);
    // broken by a garbage triple (2 -> 1): 1 + the full 8
    gs->b2b = 8;
    CHECK(garbageClear(gs, 3, 3, -1, 0, 0, false) == 9);
    freeGameState(gs);
}

void test_zen_release_is_not_halved(void) {
    // Jiawei's Zen: full rows bank as zen lines, garbage or not, and the
    // release sends every zen line at full value (they are his rows now)
    GameState *gs = gcGame();
    gs->zoneActive = true;
    gs->zoneLines = 0;
    gs->zoneTimer = 10.0f;
    Board *b = gs->boards->leftBoard;
    int h = b->yBlocks, w = b->xBlocks;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) getBlock(b, x, y)->occupied = false;
    for (int i = 0; i < 3; i++)
        for (int x = 0; x < w; x++) {
            getBlock(b, x, h - 1 - i)->occupied = true;
            getBlock(b, x, h - 1 - i)->color = x != 5 ? THEME_GARBAGE : THEME_PIECE_I;
        }
    getBlock(b, 0, h - 4)->occupied = true;
    getBlock(b, 0, h - 4)->color = THEME_PIECE_L;
    gs->piecesPlaced++;
    gs->linesToRecieve = 0;
    gs->pendingSpinType = -1;
    clearLines(gs);
    CHECK(gs->zoneLines == 3 && gs->lastClearGarbageRows == 3);
    CHECK(!rowIsGarbage(b, h - 1));   // zen lines are not garbage
    int before = gs->linesSent;
    detonateZone(gs);
    CHECK(gs->linesSent - before == 3);
    freeGameState(gs);
}

static unsigned char g_gcBuf[256];
static size_t g_gcLen;
static void captureGcState(NetworkState *from, uint8_t type, const void *payload, size_t len) {
    (void)from;
    if (type != MSG_STATE || len > sizeof(g_gcBuf)) return;
    memcpy(g_gcBuf, payload, len);
    g_gcLen = len;
}
void test_garbage_penalty_online(void) {
    // the sender applies the penalty; the opponent receives exactly what it sent
    GameState *a = gcGame(), *b = gcGame();
    CHECK(garbageClear(a, 4, 1, -1, 0, 0, false) == 2);
    a->networkState->tick = 5;
    netSetSendHook(captureGcState);
    sendState(a);
    netSetSendHook(NULL);
    StateUpdate s;
    memcpy(&s, g_gcBuf, sizeof(s));
    CHECK(g_gcLen >= STATE_UPDATE_SURGE_END && (int)s.linesSent == a->linesSent);
    b->linesToRecieve = 0;
    b->garbagePacketCount = 0;
    b->networkState->lastRemoteLinesSent = 0;
    b->networkState->lastRemoteSurgeSerial = s.surgeSerial;
    applyRemoteAttack(b, &s, true);
    CHECK(b->linesToRecieve == 2);
    // the garbage it lands is marked garbage on b's board too
    recieveLines(b);
    Board *bb = b->boards->leftBoard;
    CHECK(rowIsGarbage(bb, bb->yBlocks - 1) && rowIsGarbage(bb, bb->yBlocks - 2));
    freeGameState(a);
    freeGameState(b);
}
