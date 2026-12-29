// W-330 back-to-back and Surge, W-331 the clear-sound ladder and the
// big-attack accent.
#include "test.h"
#include "model/surge.h"
#include "model/tetorisuLogic.h"
#include "model/lineSends.h"
#include "model/abilities.h"
#include "model/board.h"
#include "model/minos.h"
#include "shared/audio.h"
#include "shared/definitions.h"
#include "shared/characters.h"
#include "net/network.h"
#include "view/block.h"
#include <string.h>
#include <stdlib.h>

static GameState *surgeGame(void) {
    GameState *gs = createGameState();
    resetGameSeeded(gs, 7);
    return gs;
}
// A clear of `rows` full rows through clearLines, outside any combo. spin: -1 none, else the
// piece (MinoT with tier 2 is a full T-spin, tier 1 a mini). pc leaves the
// board empty after the clear; otherwise one stray cell stays above.
static int clearWith(GameState *gs, int rows, int spin, int tier, bool pc) {
    Board *b = gs->boards->leftBoard;
    int h = b->yBlocks;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < b->xBlocks; x++) getBlock(b, x, y)->occupied = false;
    for (int y = h - rows; y < h; y++)
        for (int x = 0; x < b->xBlocks; x++) getBlock(b, x, y)->occupied = true;
    if (!pc) getBlock(b, 0, h - rows - 1)->occupied = true;
    gs->piecesPlaced++;
    gs->combo = 0;   // a placement without a clear came before: no combo
    gs->pendingSpinType = spin;
    gs->spinTier = tier;
    int before = gs->linesSent;
    clearLines(gs);
    return gs->linesSent - before;
}

void test_b2b_streak_counting(void) {
    bool broke;
    // difficult: 4+ lines, any spin clear (full, mini, other pieces)
    CHECK(b2bDifficult(4, false) && b2bDifficult(1, true) && b2bDifficult(3, true));
    CHECK(!b2bDifficult(1, false) && !b2bDifficult(2, false) && !b2bDifficult(3, false));
    CHECK(!b2bDifficult(0, true));
    // the first difficult clear starts the streak at 0 shown; each more adds 1
    CHECK(b2bAfterClear(B2B_NONE, 4, false, false, &broke) == 0 && !broke);
    CHECK(b2bAfterClear(0, 2, true, false, &broke) == 1 && !broke);
    // no clear: unchanged
    CHECK(b2bAfterClear(5, 0, false, false, &broke) == 5 && !broke);
    // a plain clear breaks it (a broken "none" is no break)
    CHECK(b2bAfterClear(5, 2, false, false, &broke) == B2B_NONE && broke);
    CHECK(b2bAfterClear(0, 1, false, false, &broke) == B2B_NONE && broke);
    CHECK(b2bAfterClear(B2B_NONE, 3, false, false, &broke) == B2B_NONE && !broke);
    // a perfect clear adds 2 whatever the clear, never breaks
    CHECK(b2bAfterClear(B2B_NONE, 1, false, true, &broke) == 1 && !broke);
    CHECK(b2bAfterClear(3, 2, false, true, &broke) == 5 && !broke);
    CHECK(b2bAfterClear(3, 4, false, true, &broke) == 5 && !broke);

    // through clearLines: TSD, tetorisu, mini, S-spin, empty placement, single
    GameState *gs = surgeGame();
    CHECK(gs->b2b == B2B_NONE);
    clearWith(gs, 2, MinoT, 2, false);
    CHECK(gs->b2b == 0);
    clearWith(gs, 4, -1, 0, false);
    CHECK(gs->b2b == 1);
    clearWith(gs, 1, MinoT, 1, false);   // T-spin mini single
    CHECK(gs->b2b == 2);
    clearWith(gs, 2, MinoS, 1, false);   // all-mini S-spin
    CHECK(gs->b2b == 3);
    // a placement that clears nothing leaves it
    Board *b = gs->boards->leftBoard;
    for (int y = 0; y < b->yBlocks; y++)
        for (int x = 0; x < b->xBlocks; x++) getBlock(b, x, y)->occupied = false;
    getBlock(b, 0, b->yBlocks - 1)->occupied = true;
    CHECK(clearLines(gs) == 0 && gs->b2b == 3);
    clearWith(gs, 1, -1, 0, false);      // a plain single breaks it
    CHECK(gs->b2b == B2B_NONE);
    clearWith(gs, 2, -1, 0, true);       // a plain double PC: +2 from none
    CHECK(gs->b2b == 1);
    resetGame(gs);
    CHECK(gs->b2b == B2B_NONE);
    freeGameState(gs);
}

void test_surge_power_and_tiers(void) {
    CHECK(surgePower(B2B_NONE) == 0 && surgePower(0) == 0 && surgePower(3) == 0);
    CHECK(surgePower(4) == 4 && surgePower(8) == 8 && surgePower(25) == 25);
    CHECK(surgeTier(3) == 0 && surgeTier(4) == 1 && surgeTier(7) == 1 && surgeTier(8) == 2);
    CHECK(surgeTier(12) == 3 && surgeTier(23) == 3 && surgeTier(24) == 4 && surgeTier(99) == 4);
    // the lantern's sounds
    CHECK(surgeChargeCue(B2B_NONE, 0) == SURGE_CUE_NONE);   // x0 is not shown
    CHECK(surgeChargeCue(0, 1) == SURGE_CUE_TICK);
    CHECK(surgeChargeCue(3, 4) == 1 && surgeChargeCue(4, 5) == SURGE_CUE_TICK);
    CHECK(surgeChargeCue(7, 8) == 2 && surgeChargeCue(11, 12) == 3 && surgeChargeCue(23, 24) == 4);
    CHECK(surgeChargeCue(2, 4) == 1);       // a perfect clear's +2 into a tier
    CHECK(surgeChargeCue(5, 5) == SURGE_CUE_NONE);
    CHECK(surgeTickStep(1) == 0 && surgeTickStep(13) == 12 && surgeTickStep(40) == 12);
}

void test_surge_split_and_cancel(void) {
    int s[3];
    surgeSplit(8, s);  CHECK(s[0] == 3 && s[1] == 3 && s[2] == 2);
    surgeSplit(4, s);  CHECK(s[0] == 2 && s[1] == 1 && s[2] == 1);
    surgeSplit(5, s);  CHECK(s[0] == 2 && s[1] == 2 && s[2] == 1);
    surgeSplit(9, s);  CHECK(s[0] == 3 && s[1] == 3 && s[2] == 3);
    surgeSplit(25, s); CHECK(s[0] == 9 && s[1] == 8 && s[2] == 8);
    surgeSplit(0, s);  CHECK(s[0] == 0 && s[1] == 0 && s[2] == 0);
    // the clear's own attack cancels first, then the segments in order
    int seg[3] = { 3, 3, 2 }, left[3], clearLeft;
    CHECK(surgeCancel(1, seg, 5, &clearLeft, left) == 5);
    CHECK(clearLeft == 0 && left[0] == 0 && left[1] == 2 && left[2] == 2);
    CHECK(surgeCancel(2, seg, 0, &clearLeft, left) == 0);
    CHECK(clearLeft == 2 && left[0] == 3 && left[1] == 3 && left[2] == 2);
    CHECK(surgeCancel(1, seg, 20, &clearLeft, left) == 9);
    CHECK(clearLeft == 0 && left[0] == 0 && left[1] == 0 && left[2] == 0);
}

void test_surge_releases_on_break(void) {
    GameState *gs = surgeGame();
    for (int i = 0; i < 8; i++) clearWith(gs, 4, -1, 0, false);   // 8 tetorisus: B2B x7
    CHECK(gs->b2b == 7);
    int serial = gs->surgeSerial;
    // a plain double breaks it: 1 line + the 7-line surge as 3, 2, 2
    int sent = clearWith(gs, 2, -1, 0, false);
    CHECK(sent == 1 + 7);
    CHECK(gs->b2b == B2B_NONE);
    CHECK(gs->surgeSerial == serial + 1);
    CHECK(gs->surgeRawSeg[0] == 3 && gs->surgeRawSeg[1] == 2 && gs->surgeRawSeg[2] == 2);
    CHECK(gs->surgeSentSeg[0] == 3 && gs->surgeSentSeg[1] == 2 && gs->surgeSentSeg[2] == 2);
    CHECK(gs->surgeClearSent == 1);
    CHECK(gs->lastAttackRaw == 8 && gs->lastAttackSent == 8);
    CHECK(strstr(gs->actionText, "surge 7") != NULL);
    // breaking a streak under x4 sends nothing extra
    for (int i = 0; i < 4; i++) clearWith(gs, 4, -1, 0, false);   // x3
    CHECK(gs->b2b == 3);
    sent = clearWith(gs, 2, -1, 0, false);
    CHECK(sent == 1 && gs->surgeSerial == serial + 1);
    // the character's damage multiplier applies to the surge too (Jiawei 0.8)
    gs->damageMultiplier = 0.8f;
    for (int i = 0; i < 11; i++) clearWith(gs, 4, -1, 0, false);  // x10
    CHECK(gs->b2b == 10);
    sent = clearWith(gs, 1, -1, 0, false);   // a single (0) + floor(10 * 0.8)
    CHECK(sent == 8);
    CHECK(gs->surgeRawSeg[0] + gs->surgeRawSeg[1] + gs->surgeRawSeg[2] == 8);
    freeGameState(gs);
}

void test_surge_cancels_incoming_garbage(void) {
    GameState *gs = surgeGame();
    for (int i = 0; i < 9; i++) clearWith(gs, 4, -1, 0, false);   // x8
    CHECK(gs->b2b == 8);
    gs->linesToRecieve = 5;
    int sent = clearWith(gs, 2, -1, 0, false);   // 1 + surge 3,3,2 against 5 pending
    CHECK(gs->linesToRecieve == 0);
    CHECK(sent == 9 - 5);
    CHECK(gs->surgeClearSent == 0);
    CHECK(gs->surgeSentSeg[0] == 0 && gs->surgeSentSeg[1] == 2 && gs->surgeSentSeg[2] == 2);
    CHECK(gs->lastAttackRaw == 9 && gs->lastAttackSent == 4);
    // more pending than the whole attack: all of it cancels, the rest stays
    for (int i = 0; i < 5; i++) clearWith(gs, 4, -1, 0, false);   // x4
    gs->linesToRecieve = 20;
    sent = clearWith(gs, 1, -1, 0, false);
    CHECK(sent == 0 && gs->linesToRecieve == 16);
    CHECK(gs->surgeSentSeg[0] == 0 && gs->surgeSentSeg[1] == 0 && gs->surgeSentSeg[2] == 0);
    freeGameState(gs);
}

void test_no_flat_b2b_bonus(void) {
    GameState *gs = surgeGame();
    for (int i = 0; i < 6; i++) clearWith(gs, 4, -1, 0, false);
    CHECK(gs->b2b == 5);
    CHECK(clearWith(gs, 4, -1, 0, false) == 4);           // a tetorisu at B2B x6: 4, no +1
    CHECK(clearWith(gs, 2, MinoT, 2, false) == 4);        // TSD at x7: 4
    CHECK(clearWith(gs, 3, MinoT, 2, false) == 6);        // TST at x8: 6
    CHECK(clearWith(gs, 1, MinoT, 2, false) == 2);        // TSS at x9: 2
    CHECK(gs->b2b == 9);
    // the attack table itself knows nothing of B2B
    CHECK(attackLines(4, SPIN_NONE, false, 1, 1.0) == 4);
    CHECK(attackLines(2, SPIN_FULL, false, 1, 1.0) == 4);
    CHECK(attackLines(3, SPIN_FULL, false, 1, 1.0) == 6);
    freeGameState(gs);
}

void test_zen_leaves_the_streak_alone(void) {
    GameState *gs = surgeGame();
    gs->characterId = CHARACTER_JIAWEI;
    for (int i = 0; i < 6; i++) clearWith(gs, 4, -1, 0, false);
    CHECK(gs->b2b == 5);
    gs->zoneActive = true;
    gs->zoneLines = 0;
    int big = sfxRequestCount(SFX_BIG_ATTACK);
    clearWith(gs, 2, -1, 0, false);   // banks: no break, no release, no gong
    CHECK(gs->b2b == 5);
    clearWith(gs, 4, -1, 0, false);
    CHECK(gs->b2b == 5);
    CHECK(sfxRequestCount(SFX_BIG_ATTACK) == big);
    freeGameState(gs);
}

void test_big_attack_accent_selection(void) {
    CHECK(bigAttackAccent(4, false) && bigAttackAccent(6, false) && bigAttackAccent(8, false));
    CHECK(!bigAttackAccent(3, false) && !bigAttackAccent(2, false) && !bigAttackAccent(0, false));
    CHECK(!bigAttackAccent(10, true));   // Zen plays its own notes
    GameState *gs = surgeGame();
    int n = sfxRequestCount(SFX_BIG_ATTACK);
    clearWith(gs, 4, -1, 0, false);          // tetorisu: 4
    CHECK(sfxRequestCount(SFX_BIG_ATTACK) == n + 1);
    gs->combo = 0;
    clearWith(gs, 2, MinoT, 2, false);       // TSD: 4
    CHECK(sfxRequestCount(SFX_BIG_ATTACK) == n + 2);
    gs->combo = 0;
    clearWith(gs, 3, MinoT, 2, false);       // TST: 6
    CHECK(sfxRequestCount(SFX_BIG_ATTACK) == n + 3);
    gs->combo = 0;
    clearWith(gs, 1, MinoT, 2, false);       // TSS: 2, no accent
    CHECK(sfxRequestCount(SFX_BIG_ATTACK) == n + 3);
    gs->combo = 0;
    clearWith(gs, 2, MinoT, 1, false);       // mini double: 1
    CHECK(sfxRequestCount(SFX_BIG_ATTACK) == n + 3);
    // the clear keeps its own sound under the accent
    int tsd = sfxRequestCount(SFX_TSPIN_DOUBLE), quad = sfxRequestCount(SFX_TETORISU);
    gs->combo = 0;
    clearWith(gs, 2, MinoT, 2, false);
    CHECK(sfxRequestCount(SFX_TSPIN_DOUBLE) == tsd + 1);
    gs->combo = 0;
    clearWith(gs, 4, -1, 0, false);
    CHECK(sfxRequestCount(SFX_TETORISU) == quad + 1);
    n = sfxRequestCount(SFX_BIG_ATTACK);
    // Jiawei's 0.8 multiplier makes a tetorisu send 3, but it is still a 4-line clear
    gs->damageMultiplier = 0.8f;
    gs->combo = 0;
    CHECK(clearWith(gs, 4, -1, 0, false) == 3);
    CHECK(sfxRequestCount(SFX_BIG_ATTACK) == n + 1);
    gs->damageMultiplier = 1.0f;
    // a perfect clear (8) and a surge release on a plain single
    gs->combo = 0;
    clearWith(gs, 1, -1, 0, true);
    CHECK(sfxRequestCount(SFX_BIG_ATTACK) == n + 2);
    while (gs->b2b < 5) { gs->combo = 0; clearWith(gs, 4, -1, 0, false); }
    n = sfxRequestCount(SFX_BIG_ATTACK);
    gs->combo = 0;
    clearWith(gs, 1, -1, 0, false);          // 0 + surge 5
    CHECK(sfxRequestCount(SFX_BIG_ATTACK) == n + 1);
    // a plain double, combo 1: nothing
    gs->combo = 0;
    clearWith(gs, 2, -1, 0, false);
    CHECK(sfxRequestCount(SFX_BIG_ATTACK) == n + 1);
    freeGameState(gs);
}

void test_surge_sounds_follow_the_streak(void) {
    GameState *gs = surgeGame();
    int ticks = surgeTickRequestCount(), tier1 = sfxRequestCount(SFX_SURGE_TIER1);
    int fizzle = sfxRequestCount(SFX_SURGE_FIZZLE);
    clearWith(gs, 4, -1, 0, false);   // x0: nothing shown, no tick
    CHECK(surgeTickRequestCount() == ticks);
    clearWith(gs, 4, -1, 0, false);   // x1: tick
    CHECK(surgeTickRequestCount() == ticks + 1);
    clearWith(gs, 4, -1, 0, false);
    clearWith(gs, 4, -1, 0, false);   // x3
    clearWith(gs, 4, -1, 0, false);   // x4: the tier sound instead of the tick
    CHECK(surgeTickRequestCount() == ticks + 3);
    CHECK(sfxRequestCount(SFX_SURGE_TIER1) == tier1 + 1);
    clearWith(gs, 1, -1, 0, false);   // release: no fizzle
    CHECK(sfxRequestCount(SFX_SURGE_FIZZLE) == fizzle);
    clearWith(gs, 4, -1, 0, false);
    clearWith(gs, 4, -1, 0, false);   // x1
    clearWith(gs, 1, -1, 0, false);   // breaks x1: fizzle
    CHECK(sfxRequestCount(SFX_SURGE_FIZZLE) == fizzle + 1);
    freeGameState(gs);
}

void test_garbage_packets_land_with_their_own_holes(void) {
    GameState *gs = surgeGame();
    // plain attacks share one packet
    garbageAdd(gs, 2);
    garbageAdd(gs, 3);
    CHECK(gs->linesToRecieve == 5 && gs->garbagePacketCount == 1 && gs->garbagePacket[0] == 5);
    // a surge adds a packet per segment; a later attack starts a new plain one
    int seg[3] = { 3, 3, 2 };
    garbageAddSurge(gs, seg);
    garbageAdd(gs, 1);
    CHECK(gs->linesToRecieve == 14 && gs->garbagePacketCount == 5);
    CHECK(gs->garbagePacket[1] == 3 && gs->garbagePacketSurge[1] && !gs->garbagePacketSurge[4]);
    // cancelling takes the oldest lines first
    gs->linesToRecieve -= 6;
    garbageSyncPackets(gs);
    CHECK(gs->garbagePacketCount == 4 && gs->garbagePacket[0] == 2 && gs->garbagePacket[1] == 3
          && gs->garbagePacket[2] == 2 && gs->garbagePacket[3] == 1);
    // lines added straight to the total join the newest plain packet
    gs->linesToRecieve += 2;
    garbageSyncPackets(gs);
    CHECK(gs->garbagePacketCount == 4 && gs->garbagePacket[3] == 3);
    // they land oldest first, so the newest ends at the bottom; each block
    // has one hole column
    Board *b = gs->boards->leftBoard;
    for (int y = 0; y < b->yBlocks; y++)
        for (int x = 0; x < b->xBlocks; x++) getBlock(b, x, y)->occupied = false;
    recieveLines(gs);
    CHECK(gs->linesToRecieve == 0 && gs->garbagePacketCount == 0);
    int h = b->yBlocks, sizes[4] = { 3, 2, 3, 2 }, y = h - 1;   // bottom up
    for (int p = 0; p < 4; p++) {
        int hole = -1;
        for (int r = 0; r < sizes[p]; r++, y--) {
            int empty = 0, col = -1;
            for (int x = 0; x < b->xBlocks; x++)
                if (!getBlock(b, x, y)->occupied) { empty++; col = x; }
            CHECK(empty == 1);
            if (r == 0) hole = col;
            CHECK(col == hole);
        }
    }
    for (int x = 0; x < b->xBlocks; x++) CHECK(!getBlock(b, x, y)->occupied);
    freeGameState(gs);
}

void test_deliver_attack_carves_the_surge(void) {
    GameState *a = surgeGame(), *b = surgeGame();
    int last = a->surgeSerial;
    // a normal attack
    a->linesSent += 2;
    CHECK(deliverAttack(a, b, 2, &last) == 0);
    CHECK(b->linesToRecieve == 2 && b->garbagePacketCount == 1);
    // a release: 1 line of its own plus the 3,3,2 surge in the same delta
    for (int i = 0; i < 9; i++) clearWith(a, 4, -1, 0, false);
    int base = a->linesSent;
    int sent = clearWith(a, 2, -1, 0, false);
    (void)base;
    CHECK(sent == 9);
    CHECK(deliverAttack(a, b, sent, &last) == 8);
    CHECK(last == a->surgeSerial);
    CHECK(b->linesToRecieve == 2 + 9);
    // the release's own 1 line joined the plain packet; then 3 segment packets
    CHECK(b->garbagePacketCount == 4 && b->garbagePacket[0] == 3);
    CHECK(b->garbagePacket[1] == 3 && b->garbagePacket[2] == 3 && b->garbagePacket[3] == 2);
    // the same serial again is plain garbage
    CHECK(deliverAttack(a, b, 2, &last) == 0);
    CHECK(b->garbagePacketCount == 5);
    // a release that does not fit the delta (a stale serial): plain garbage
    int segs[3] = { 4, 4, 4 };
    CHECK(deliverRemoteAttack(b, 3, last + 1, segs, &last) == 0);
    freeGameState(a);
    freeGameState(b);
}

static unsigned char g_surgeBuf[256];
static size_t g_surgeLen;
static void captureSurgeState(NetworkState *from, uint8_t type, const void *payload, size_t len) {
    (void)from;
    if (type != MSG_STATE || len > sizeof(g_surgeBuf)) return;
    memcpy(g_surgeBuf, payload, len);
    g_surgeLen = len;
}
void test_state_packet_carries_b2b_and_surge(void) {
    GameState *a = surgeGame(), *b = surgeGame();
    a->b2b = 13;
    a->surgeSerial = 260;   // sent mod 256
    a->surgeSentSeg[0] = 5; a->surgeSentSeg[1] = 4; a->surgeSentSeg[2] = 300;
    a->networkState->tick = 10;
    netSetSendHook(captureSurgeState);
    sendState(a);
    netSetSendHook(NULL);
    CHECK(g_surgeLen == sizeof(StateUpdate) && g_surgeLen >= STATE_UPDATE_SURGE_END);
    StateUpdate s;
    memcpy(&s, g_surgeBuf, sizeof(s));
    CHECK(s.b2bQ == 14 && s.surgeSerial == 4);
    CHECK(s.surgeSeg[0] == 5 && s.surgeSeg[1] == 4 && s.surgeSeg[2] == 255);
    NetMessage msg = { MSG_STATE, (uint32_t)g_surgeLen };
    handleNetMessage(b, &msg, (char *)g_surgeBuf, g_surgeLen);
    CHECK(b->remoteB2bKnown && b->remoteB2b == 13);
    CHECK(b->remoteSurgeSerial == 4 && b->remoteSurgeSeg[0] == 5);
    // no streak travels as 0
    a->b2b = B2B_NONE;
    netEncodeSurge(a, &s);
    CHECK(s.b2bQ == 0);
    // an older packet (ends after the Zen bytes): the streak is unknown
    a->b2b = 6;
    a->networkState->tick = 11;
    netSetSendHook(captureSurgeState);
    sendState(a);
    netSetSendHook(NULL);
    NetMessage older = { MSG_STATE, STATE_UPDATE_ZEN_END };
    handleNetMessage(b, &older, (char *)g_surgeBuf, STATE_UPDATE_ZEN_END);
    CHECK(b->networkState->lastRemoteTick == 11);
    CHECK(!b->remoteB2bKnown && b->remoteB2b == B2B_NONE);
    CHECK(b->remoteZenKnown);   // the earlier optional bytes still apply
    // lines from a new release land as segment packets, from an old build as one
    b->linesToRecieve = 0;
    b->garbagePacketCount = 0;
    b->networkState->lastRemoteLinesSent = 0;
    b->networkState->lastRemoteSurgeSerial = -1;
    StateUpdate st;
    memset(&st, 0, sizeof(st));
    st.linesSent = 0;
    st.surgeSerial = 9;
    applyRemoteAttack(b, &st, true);          // the first packet only syncs the serial
    CHECK(b->linesToRecieve == 0 && b->networkState->lastRemoteSurgeSerial == 9);
    st.linesSent = 9;
    st.surgeSerial = 10;
    st.surgeSeg[0] = 3; st.surgeSeg[1] = 3; st.surgeSeg[2] = 2;
    applyRemoteAttack(b, &st, true);
    CHECK(b->linesToRecieve == 9 && b->garbagePacketCount == 4);
    st.linesSent = 12;
    applyRemoteAttack(b, &st, false);          // an old build's packet
    CHECK(b->linesToRecieve == 12 && b->garbagePacketCount == 5);
    freeGameState(a);
    freeGameState(b);
}
