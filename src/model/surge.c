// Back-to-back and Surge (W-330): see include/model/surge.h.
#include "model/surge.h"
#include "shared/audio.h"
#include <string.h>
const int SURGE_TIER_AT[SURGE_TIER_COUNT] = { 4, 8, 12, 24 };
bool b2bDifficult(int lineCount, bool spin) {
    return lineCount >= 4 || (spin && lineCount > 0);
}
int b2bAfterClear(int b2b, int lineCount, bool spin, bool perfectClear, bool *broke) {
    if (broke != NULL) *broke = false;
    if (b2b < B2B_NONE) b2b = B2B_NONE;
    if (lineCount <= 0) return b2b;
    if (perfectClear) return b2b + 2;
    if (b2bDifficult(lineCount, spin)) return b2b + 1;
    if (broke != NULL) *broke = b2b >= 0;
    return B2B_NONE;
}
int surgePower(int b2b) {
    return b2b >= SURGE_START ? b2b : 0;
}
int surgeTier(int b2b) {
    int t = 0;
    for (int i = 0; i < SURGE_TIER_COUNT; i++)
        if (b2b >= SURGE_TIER_AT[i]) t = i + 1;
    return t;
}
void surgeSplit(int lines, int seg[SURGE_SEGMENTS]) {
    if (lines < 0) lines = 0;
    int base = lines / SURGE_SEGMENTS, rem = lines % SURGE_SEGMENTS;
    for (int i = 0; i < SURGE_SEGMENTS; i++) seg[i] = base + (i < rem ? 1 : 0);
}
int surgeCancel(int clearAttack, const int seg[SURGE_SEGMENTS], int incoming,
                int *clearLeft, int segLeft[SURGE_SEGMENTS]) {
    int left = incoming > 0 ? incoming : 0, total = 0;
    int c = clearAttack > 0 ? clearAttack : 0;
    int take = c < left ? c : left;
    *clearLeft = c - take;
    left -= take;
    total += take;
    for (int i = 0; i < SURGE_SEGMENTS; i++) {
        int s = seg[i] > 0 ? seg[i] : 0;
        take = s < left ? s : left;
        segLeft[i] = s - take;
        left -= take;
        total += take;
    }
    return total;
}
bool comboBreakGong(int combo, float comboSent) {
    return combo >= 2 && comboSent > BIG_COMBO_LINES;
}
// ---- garbage packets ------------------------------------------------------------
static int packetSum(const GameState *gs) {
    int sum = 0;
    for (int i = 0; i < gs->garbagePacketCount; i++) sum += gs->garbagePacket[i];
    return sum;
}
static void dropEmptyPackets(GameState *gs) {
    int n = 0;
    for (int i = 0; i < gs->garbagePacketCount; i++) {
        if (gs->garbagePacket[i] <= 0) continue;
        gs->garbagePacket[n] = gs->garbagePacket[i];
        gs->garbagePacketSurge[n] = gs->garbagePacketSurge[i];
        n++;
    }
    gs->garbagePacketCount = n;
}
static void pushPacket(GameState *gs, int lines, bool surge) {
    if (lines <= 0) return;
    int n = gs->garbagePacketCount;
    // a normal attack joins the newest normal packet
    if (!surge && n > 0 && !gs->garbagePacketSurge[n - 1]) { gs->garbagePacket[n - 1] += lines; return; }
    if (n >= GARBAGE_PACKETS_MAX) { gs->garbagePacket[n - 1] += lines; return; }   // full: merge
    gs->garbagePacket[n] = lines;
    gs->garbagePacketSurge[n] = surge;
    gs->garbagePacketCount = n + 1;
}
void garbageSyncPackets(GameState *gs) {
    int total = gs->linesToRecieve > 0 ? gs->linesToRecieve : 0;
    int sum = packetSum(gs);
    if (sum < total) {
        pushPacket(gs, total - sum, false);
    } else if (sum > total) {
        int cut = sum - total;
        for (int i = 0; i < gs->garbagePacketCount && cut > 0; i++) {
            int take = gs->garbagePacket[i] < cut ? gs->garbagePacket[i] : cut;
            gs->garbagePacket[i] -= take;
            cut -= take;
        }
    }
    dropEmptyPackets(gs);
}
void garbageAdd(GameState *gs, int lines) {
    if (lines <= 0) return;
    garbageSyncPackets(gs);
    pushPacket(gs, lines, false);
    gs->linesToRecieve += lines;
}
void garbageAddSurge(GameState *gs, const int seg[SURGE_SEGMENTS]) {
    garbageSyncPackets(gs);
    for (int i = 0; i < SURGE_SEGMENTS; i++) {
        if (seg[i] <= 0) continue;
        pushPacket(gs, seg[i], true);
        gs->linesToRecieve += seg[i];
    }
}
int deliverRemoteAttack(GameState *to, int delta, int serial, const int seg[SURGE_SEGMENTS], int *lastSerial) {
    if (delta <= 0 && serial == *lastSerial) return 0;
    int surge = 0;
    if (serial != *lastSerial) {
        *lastSerial = serial;
        for (int i = 0; i < SURGE_SEGMENTS; i++) surge += seg[i] > 0 ? seg[i] : 0;
        // a release this delta cannot hold (a dropped round, a reset): plain garbage
        if (surge > delta) surge = 0;
    }
    garbageAdd(to, delta - surge);
    if (surge > 0) garbageAddSurge(to, seg);
    return surge;
}
int deliverAttack(const GameState *from, GameState *to, int delta, int *lastSerial) {
    return deliverRemoteAttack(to, delta, from->surgeSerial, from->surgeSentSeg, lastSerial);
}
void surgeReset(GameState *gs) {
    gs->b2b = B2B_NONE;
    memset(gs->surgeSentSeg, 0, sizeof(gs->surgeSentSeg));
    memset(gs->surgeRawSeg, 0, sizeof(gs->surgeRawSeg));
    gs->surgeClearSent = 0;
    gs->garbagePacketCount = 0;
    memset(gs->garbagePacket, 0, sizeof(gs->garbagePacket));
    memset(gs->garbagePacketSurge, 0, sizeof(gs->garbagePacketSurge));
    gs->remoteB2bKnown = false;
    gs->remoteB2b = B2B_NONE;
}
int surgeChargeCue(int before, int after) {
    if (after < 1 || after <= before) return SURGE_CUE_NONE;
    int tierBefore = surgeTier(before), tierAfter = surgeTier(after);
    if (tierAfter > tierBefore) return tierAfter;
    return SURGE_CUE_TICK;
}
void playSurgeChargeSfx(int before, int after) {
    int cue = surgeChargeCue(before, after);
    if (cue == SURGE_CUE_TICK) playSurgeTickSfx(after);
    else if (cue >= 1) playSfx((SfxId)(SFX_SURGE_TIER1 + cue - 1));
}
