// W-400: Jiawei's Zen activation cut-in (the ultimate cut-in): its art, the
// three-frame timing, the trigger for both sides (vs bot and online), the
// setting gates, its priority over the other bands, the 静 seal landing on
// its beat, the layout at every resolution, and his Zen pose in the well.
// W-430: it plays in the middle of his own well, and his masked face (the
// `ult_bust`) stays for exactly as long as Zen lasts, on both sides.
#include "test.h"
#include "view/charArt.h"
#include "view/duelFx.h"
#include "view/zenFx.h"
#include "view/menu.h"
#include "model/tetorisuLogic.h"
#include "model/bot.h"
#include "model/abilities.h"
#include "net/network.h"
#include "shared/audio.h"
#include "shared/characters.h"
#include "shared/settings.h"
#include "shared/definitions.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static bool pngDims(const char *path, int *w, int *h) {
    FILE *f = fopen(path, "rb");
    if (f == NULL) return false;
    unsigned char b[24];
    bool ok = fread(b, 1, 24, f) == 24 && memcmp(b + 12, "IHDR", 4) == 0;
    fclose(f);
    if (!ok) return false;
    *w = (b[16] << 24) | (b[17] << 16) | (b[18] << 8) | b[19];
    *h = (b[20] << 24) | (b[21] << 16) | (b[22] << 8) | b[23];
    return true;
}
void test_ult_cutin_art_and_manifest(void) {
    const CharArtInfo *a = charArtInfo(CHARACTER_JIAWEI);
    CHECK(a != NULL);
    if (a == NULL) return;
    CHECK(charArtHasUltCutin(CHARACTER_JIAWEI) && cutinUltTriggered(CHARACTER_JIAWEI));
    CHECK(a->ultFrames == CHAR_ART_ULT_FRAMES);
    for (int k = 0; k < a->ultFrames; k++) {
        char path[160];
        int w = 0, h = 0;
        snprintf(path, sizeof(path), "%s/%s", a->dir, a->cutinUlt[k]);
        CHECK(pngDims(path, &w, &h) && w == h && w > 0 && w <= 512);   // shrunk like the other busts
    }
    CHECK(a->ultFace.x > 0.3f && a->ultFace.x < 0.7f && a->ultFace.y > 0.2f && a->ultFace.y < 0.6f);
    // the standing Zen pose: one frame the size of the sheet's
    char path[160];
    int w = 0, h = 0;
    snprintf(path, sizeof(path), "%s/%s", a->dir, a->ultFull.file);
    CHECK(pngDims(path, &w, &h) && w == a->full.frameW && h == a->full.frameH);
    CHECK(a->ultFull.top >= 0 && a->ultFull.feet > a->ultFull.top && a->ultFull.feet <= a->ultFull.frameH);
    CHECK(abs(a->ultFull.feet - a->full.feet) <= 2);   // the same feet line as his other poses
    // W-430: the masked face, framed and shrunk like the other busts, eyes on the mask
    CHECK(charArtHasUltBust(CHARACTER_JIAWEI));
    snprintf(path, sizeof(path), "%s/%s", a->dir, a->ultBust);
    CHECK(pngDims(path, &w, &h) && w == h && w > 0 && w <= 512);
    CHECK(a->ultBustFace.x > 0.4f && a->ultBustFace.x < 0.6f && a->ultBustFace.y > 0.3f && a->ultBustFace.y < 0.6f);
    CHECK(a->ultBustHasEyes && a->ultBustEyes[0].x < a->ultBustFace.x && a->ultBustEyes[1].x > a->ultBustFace.x);
    for (int k = 0; k < 2; k++) CHECK(fabsf(a->ultBustEyes[k].y - a->ultBustFace.y) < 0.08f);
    // Lisa (cut-ins, no ultimate), Blank and none: no ultimate cut-in
    int none[] = { CHARACTER_LISA, CHARACTER_BLANK, 0, -1, CHAR_ART_MAX_ID + 2 };
    for (int i = 0; i < 5; i++) {
        CHECK(!charArtHasUltCutin(none[i]) && !cutinUltTriggered(none[i]) && !charArtHasUltBust(none[i]));
        const CharArtInfo *o = charArtInfo(none[i]);
        CHECK(o == NULL || (o->ultFrames == 0 && o->ultFull.file[0] == '\0' && o->ultBust[0] == '\0'));
    }
    CHECK(charArtHasCutins(CHARACTER_LISA));
}
void test_ult_cutin_parse(void) {
    CharArtInfo info;
    const char *base = "full=f.png\nfull_frame=10 20\nfull_cols=3\nfull_top=2\nfull_feet=18\n";
    char text[512];
    snprintf(text, sizeof(text), "%scutin_ult=a.png  b.png c.png d.png\ncutin_ult_face=0.4 0.3\n"
             "ult_full=u.png\nult_full_top=3\nult_full_feet=17\n", base);
    CHECK(charArtParse(text, &info));
    CHECK(info.ultFrames == 3);   // at most three; a fourth name is ignored
    CHECK(strcmp(info.cutinUlt[0], "a.png") == 0 && strcmp(info.cutinUlt[1], "b.png") == 0 &&
          strcmp(info.cutinUlt[2], "c.png") == 0);
    CHECK(fabsf(info.ultFace.x - 0.4f) < 1e-5f && fabsf(info.ultFace.y - 0.3f) < 1e-5f);
    CHECK(strcmp(info.ultFull.file, "u.png") == 0 && info.ultFull.top == 3 && info.ultFull.feet == 17);
    CHECK(info.ultFull.frameW == 10 && info.ultFull.frameH == 20 && info.ultFull.cols == 1);
    // one frame, no face (the default face), a bad feet line (the sheet's)
    snprintf(text, sizeof(text), "%scutin_ult=only.png\nult_full=u.png\nult_full_feet=99\n", base);
    CHECK(charArtParse(text, &info));
    CHECK(info.ultFrames == 1 && fabsf(info.ultFace.x - 0.5f) < 1e-5f && fabsf(info.ultFace.y - 0.42f) < 1e-5f);
    CHECK(info.ultFull.top == 2 && info.ultFull.feet == 18);
    // W-430: the masked face, its face spot and its eyes
    snprintf(text, sizeof(text), "%sult_bust=m.png\nult_bust_face=0.45 0.40\nult_bust_eyes=0.4 0.4 0.6 0.41\n", base);
    CHECK(charArtParse(text, &info));
    CHECK(strcmp(info.ultBust, "m.png") == 0 && fabsf(info.ultBustFace.x - 0.45f) < 1e-5f);
    CHECK(info.ultBustHasEyes && fabsf(info.ultBustEyes[1].x - 0.6f) < 1e-5f && fabsf(info.ultBustEyes[1].y - 0.41f) < 1e-5f);
    // no face: the default; three numbers or one off the image: no eyes
    snprintf(text, sizeof(text), "%sult_bust=m.png\nult_bust_eyes=0.4 0.4 0.6\n", base);
    CHECK(charArtParse(text, &info));
    CHECK(fabsf(info.ultBustFace.x - 0.5f) < 1e-5f && fabsf(info.ultBustFace.y - 0.44f) < 1e-5f && !info.ultBustHasEyes);
    snprintf(text, sizeof(text), "%sult_bust=m.png\nult_bust_eyes=0.4 0.4 1.6 0.4\n", base);
    CHECK(charArtParse(text, &info) && !info.ultBustHasEyes);
    // eyes without a bust mean nothing
    snprintf(text, sizeof(text), "%sult_bust_eyes=0.4 0.4 0.6 0.4\n", base);
    CHECK(charArtParse(text, &info) && !info.ultBustHasEyes && info.ultBust[0] == '\0');
    // no keys: no ultimate
    CHECK(charArtParse(base, &info));
    CHECK(info.ultFrames == 0 && info.ultFull.file[0] == '\0' && info.ultBust[0] == '\0');
}
void test_ult_cutin_frame_timing(void) {
    // hard cuts: frame 1 to 210 ms, frame 2 to 360 ms, frame 3 to the end
    CHECK(cutinUltFrame(-0.01f, 3) == -1);
    CHECK(cutinUltFrame(0.0f, 3) == 0);
    CHECK(cutinUltFrame(0.06f, 3) == 0);
    CHECK(cutinUltFrame(0.209f, 3) == 0);
    CHECK(cutinUltFrame(0.21f, 3) == 1);
    CHECK(cutinUltFrame(0.359f, 3) == 1);
    CHECK(cutinUltFrame(0.36f, 3) == 2);
    CHECK(cutinUltFrame(0.50f, 3) == 2);
    CHECK(cutinUltFrame(CUTIN_ULT_LEN - 0.001f, 3) == 2);
    CHECK(cutinUltFrame(CUTIN_ULT_LEN, 3) == -1);
    // fewer busts: the last one holds; none: nothing
    CHECK(cutinUltFrame(0.40f, 2) == 1 && cutinUltFrame(0.25f, 1) == 0 && cutinUltFrame(0.1f, 0) == -1);
    // the beat: frame 3 at 360 ms, the seal 20 ms later, the hold after it
    CHECK(CUTIN_ULT_OPEN <= CUTIN_ULT_FRAME2 && CUTIN_ULT_FRAME2 < CUTIN_ULT_FRAME3);
    CHECK(CUTIN_ULT_SEAL_HIT > CUTIN_ULT_FRAME3 && CUTIN_ULT_SEAL_HIT - CUTIN_ULT_FRAME3 <= 0.03f);
    CHECK(CUTIN_ULT_CLOSE >= 0.50f && CUTIN_ULT_LEN > CUTIN_ULT_CLOSE && CUTIN_ULT_LEN < CUTIN_ATTACK_LEN);
    // the flash: 35 % at frame 3, gone 80 ms later; none with effects off
    CHECK(cutinUltFlash(0.35f, true) == 0.0f);
    CHECK(fabsf(cutinUltFlash(CUTIN_ULT_FRAME3, true) - 0.35f) < 1e-5f);
    CHECK(fabsf(cutinUltFlash(CUTIN_ULT_FRAME3 + 0.04f, true) - 0.175f) < 1e-3f);
    CHECK(cutinUltFlash(CUTIN_ULT_FRAME3 + CUTIN_ULT_FLASH, true) == 0.0f);
    CHECK(cutinUltFlash(CUTIN_ULT_FRAME3, false) == 0.0f);
    // W-430 on the stage: from the eyes beat the masked face (with one), frame 3 without
    CHECK(CUTIN_ULT_SEAL_HIT < CUTIN_ULT_EYES && CUTIN_ULT_EYES < CUTIN_ULT_CLOSE);
    CHECK(cutinUltStageFrame(0.10f, 3, true) == 0 && cutinUltStageFrame(0.30f, 3, true) == 1);
    CHECK(cutinUltStageFrame(CUTIN_ULT_EYES - 0.001f, 3, true) == 2);
    CHECK(cutinUltStageFrame(CUTIN_ULT_EYES, 3, true) == CUTIN_ULT_FRAME_BUST);
    CHECK(cutinUltStageFrame(CUTIN_ULT_LEN - 0.001f, 3, true) == CUTIN_ULT_FRAME_BUST);
    CHECK(cutinUltStageFrame(CUTIN_ULT_EYES, 3, false) == 2 && cutinUltStageFrame(CUTIN_ULT_LEN, 3, true) == -1);
    // it inks in over 60 ms, holds, then settles into the well's watermark by the end
    CHECK(cutinUltStageAlpha(0.0f) == 0.0f && fabsf(cutinUltStageAlpha(CUTIN_ULT_OPEN) - 1.0f) < 1e-5f);
    CHECK(fabsf(cutinUltStageAlpha(CUTIN_ULT_CLOSE) - 1.0f) < 1e-5f && cutinUltStageAlpha(CUTIN_ULT_LEN) == 0.0f);
    CHECK(cutinUltSettle(0.2f) == 0.0f && cutinUltSettle(CUTIN_ULT_CLOSE) == 0.0f && cutinUltSettle(CUTIN_ULT_LEN) == 1.0f);
    float prevA = 1.0f, prevS = 0.0f;
    bool fades = true;
    for (float t = CUTIN_ULT_CLOSE; t <= CUTIN_ULT_LEN; t += 0.01f) {
        fades &= cutinUltStageAlpha(t) <= prevA + 1e-5f && cutinUltSettle(t) >= prevS - 1e-5f;
        fades &= fabsf(cutinUltStageAlpha(t) + cutinUltSettle(t) - 1.0f) < 1e-4f;   // one hands over to the other
        prevA = cutinUltStageAlpha(t);
        prevS = cutinUltSettle(t);
    }
    CHECK(fades);
}
static GameState *vsBot(int me, int bot) {
    GameState *gs = createGameState();
    resetGame(gs);
    startVsAiGame(gs);
    gs->menuState->whichMenu = gamingMenu;
    gs->countdown = 0;
    gs->characterId = me;
    gs->botState->characterId = bot;
    gs->settings->CutinsEnabled = 1;
    duelFxReset();
    duelFxFrame(gs, 0.0f);
    return gs;
}
static void frames(GameState *gs, float seconds) {
    for (float t = 0.0f; t < seconds; t += 1.0f / 60.0f) duelFxFrame(gs, 1.0f / 60.0f);
}
static void endVsBot(GameState *gs) {
    duelFxReset();
    stopVsAiGame(gs);
    freeGameState(gs);
}
void test_ult_cutin_triggers_once_per_activation(void) {
    GameState *gs = vsBot(CHARACTER_JIAWEI, CHARACTER_JIAWEI);
    // Zen already on at the first look (a round that starts mid-Zen): nothing
    CHECK(duelFxBandKind(0) == CUTIN_NONE && duelFxUltStarts(0) == 0);
    // the player's Zen begins: one ultimate band, however long Zen lasts
    gs->zoneActive = true;
    duelFxFrame(gs, 1.0f / 60.0f);
    CHECK(duelFxBandKind(0) == CUTIN_ULT && duelFxUltStarts(0) == 1);
    CHECK(duelFxBandKind(1) == CUTIN_NONE && duelFxUltStarts(1) == 0);
    frames(gs, 2.0f);
    CHECK(duelFxBandKind(0) == CUTIN_NONE && duelFxUltStarts(0) == 1);
    // released and started again: a second one
    gs->zoneActive = false;
    frames(gs, 0.2f);
    CHECK(duelFxUltStarts(0) == 1);
    gs->zoneActive = true;
    frames(gs, 0.1f);
    CHECK(duelFxUltStarts(0) == 2 && duelFxBandKind(0) == CUTIN_ULT);
    gs->zoneActive = false;
    frames(gs, 1.0f);
    // the bot's Zen, the same way
    gs->botState->zoneActive = true;
    duelFxFrame(gs, 1.0f / 60.0f);
    CHECK(duelFxBandKind(1) == CUTIN_ULT && duelFxUltStarts(1) == 1 && duelFxUltStarts(0) == 2);
    frames(gs, 1.0f);
    CHECK(duelFxUltStarts(1) == 1);
    gs->botState->zoneActive = false;
    endVsBot(gs);
    // a band that holds from its start to its end, frame by frame
    gs = vsBot(CHARACTER_JIAWEI, CHARACTER_LISA);
    gs->zoneActive = true;
    duelFxFrame(gs, 0.0f);
    float t = 0.0f;
    bool held = true;
    while (t < CUTIN_ULT_LEN - 0.02f) {
        duelFxFrame(gs, 1.0f / 120.0f);
        t += 1.0f / 120.0f;
        held &= duelFxBandKind(0) == CUTIN_ULT && fabsf(duelFxBandTime(0) - t) < 1e-3f;
    }
    CHECK(held);
    frames(gs, 0.1f);
    CHECK(duelFxBandKind(0) == CUTIN_NONE);
    endVsBot(gs);
}
static uint8_t g_pkt[512];
static size_t g_pktLen;
static void capturePkt(NetworkState *from, uint8_t type, const void *payload, size_t len) {
    (void)from;
    if (type != MSG_STATE || len > sizeof(g_pkt)) return;
    memcpy(g_pkt, payload, len);
    g_pktLen = len;
}
// The peer sends its state; we read it, as the real loop does.
static void peerSends(GameState *peer, GameState *gs) {
    g_pktLen = 0;
    netSetSendHook(capturePkt);
    sendState(peer);
    netSetSendHook(NULL);
    NetMessage msg = { MSG_STATE, (uint32_t)g_pktLen };
    if (g_pktLen > 0) handleNetMessage(gs, &msg, (char *)g_pkt, g_pktLen);
}
void test_ult_cutin_online_follows_the_zen_bytes(void) {
    GameState *gs = createGameState();
    GameState *peer = createGameState();
    gs->menuState->whichMenu = multiplayerMenu;
    gs->menuState->mpCharMenu->peerChar = CHARACTER_JIAWEI;
    gs->characterId = CHARACTER_LISA;
    gs->countdown = 0;
    gs->settings->CutinsEnabled = 1;
    peer->characterId = CHARACTER_JIAWEI;
    duelFxReset();
    peer->networkState->tick = 5;
    peerSends(peer, gs);
    CHECK(gs->remoteZenKnown && !gs->remoteZenActive);
    duelFxFrame(gs, 0.0f);   // reads it
    CHECK(duelFxBandKind(1) == CUTIN_NONE);
    // the peer presses D: its next packet carries Zen, and its band plays here
    peer->zoneActive = true;
    peer->zoneTimer = ZONE_DURATION;
    for (int k = 0; k < 30; k++) {
        peer->networkState->tick = 6 + k;
        peerSends(peer, gs);
        duelFxFrame(gs, 1.0f / 60.0f);
        if (k == 0) CHECK(gs->remoteZenActive && duelFxBandKind(1) == CUTIN_ULT);
    }
    CHECK(duelFxUltStarts(1) == 1 && duelFxUltStarts(0) == 0);
    // packets that lose the Zen bytes (an older build) never re-trigger it
    gs->remoteZenKnown = false;
    duelFxFrame(gs, 1.0f / 60.0f);
    gs->remoteZenKnown = true;
    duelFxFrame(gs, 1.0f / 60.0f);
    CHECK(duelFxUltStarts(1) == 1);
    duelFxReset();
    freeGameState(peer);
    freeGameState(gs);
}
void test_ult_cutin_setting_gates_and_characters_without_art(void) {
    // Character cut-ins off: no band (and no seal delay), Zen still syncs
    GameState *gs = vsBot(CHARACTER_JIAWEI, CHARACTER_JIAWEI);
    gs->settings->CutinsEnabled = 0;
    duelFxFrame(gs, 0.0f);
    gs->zoneActive = true;
    gs->botState->zoneActive = true;
    frames(gs, 0.1f);
    CHECK(duelFxBandKind(0) == CUTIN_NONE && duelFxBandKind(1) == CUTIN_NONE);
    CHECK(duelFxUltStarts(0) == 0 && duelFxUltSealIn(0) < 0.0f);
    // turning them on mid-Zen does not replay it
    gs->settings->CutinsEnabled = 1;
    frames(gs, 0.1f);
    CHECK(duelFxBandKind(0) == CUTIN_NONE && duelFxUltStarts(0) == 0);
    endVsBot(gs);
    // Lisa, Blank and none against him: never a band for them, no crash
    int bare[] = { CHARACTER_LISA, CHARACTER_BLANK, 0 };
    for (int i = 0; i < 3; i++) {
        gs = vsBot(bare[i], bare[i]);
        gs->zoneActive = true;
        gs->botState->zoneActive = true;
        frames(gs, 0.1f);
        CHECK(!duelFxUlt(0) && !duelFxUlt(1));
        CHECK(duelFxBandKind(0) == CUTIN_NONE && duelFxBandKind(1) == CUTIN_NONE);
        duelFxPrerender(gs);   // headless: a safe no-op
        duelFxDrawBands(gs);
        endVsBot(gs);
    }
    // solo: no opponent, no cut-ins
    gs = createGameState();
    resetGame(gs);
    gs->menuState->whichMenu = gamingMenu;
    gs->characterId = CHARACTER_JIAWEI;
    gs->settings->CutinsEnabled = 1;
    duelFxReset();
    duelFxFrame(gs, 0.0f);
    gs->zoneActive = true;
    frames(gs, 0.1f);
    CHECK(duelFxBandKind(0) == CUTIN_NONE);
    duelFxReset();
    freeGameState(gs);
}
void test_ult_cutin_priority(void) {
    GameState *gs = vsBot(CHARACTER_JIAWEI, CHARACTER_LISA);
    duelFxPollAttacks(gs);
    // an attack band that fires at the same moment loses: its comet flies instead
    gs->zoneActive = true;
    duelFxFrame(gs, 1.0f / 60.0f);
    CHECK(duelFxBandKind(0) == CUTIN_ULT);
    CHECK(!duelFxAttack(0, 8, 8));
    CHECK(duelFxBandKind(0) == CUTIN_ULT && duelFxProjectiles() == 0);
    // big garbage landing on him meanwhile: his hurt band waits for the ultimate
    duelFxHit(0, 6);
    CHECK(duelFxBandKind(0) == CUTIN_ULT && duelFxHurtPending(0));
    float t = 0.0f, hurtAt = -1.0f;
    while (t < 1.5f) {
        duelFxFrame(gs, 1.0f / 120.0f);
        t += 1.0f / 120.0f;
        if (hurtAt < 0.0f && duelFxBandKind(0) == CUTIN_HURT) hurtAt = t;
    }
    CHECK(hurtAt > CUTIN_ULT_LEN - 0.03f && hurtAt < CUTIN_ULT_LEN + 0.05f);
    gs->zoneActive = false;
    frames(gs, 1.5f);
    // an attack band already up: the ultimate replaces it, and the volley still flies
    CHECK(duelFxAttack(0, 6, 6));
    frames(gs, 0.1f);
    CHECK(duelFxBandKind(0) == CUTIN_ATTACK && duelFxProjectiles() == 0);
    gs->zoneActive = true;
    duelFxFrame(gs, 1.0f / 60.0f);
    CHECK(duelFxBandKind(0) == CUTIN_ULT);
    bool flew = false, landedOnBot = false;
    for (int i = 0; i < 90; i++) {
        duelFxFrame(gs, 1.0f / 60.0f);
        if (duelFxProjectiles() > 0) flew = true;
        if (flew && duelFxImpacts() > 0) landedOnBot = true;
    }
    CHECK(flew && landedOnBot);
    // the other side's bands are not its business
    CHECK(duelFxAttack(1, 6, 6));
    CHECK(duelFxBandKind(1) == CUTIN_ATTACK);
    gs->zoneActive = false;
    frames(gs, 2.0f);
    // the round end: an open ultimate goes into its exit, no new one starts
    gs->zoneActive = true;
    duelFxFrame(gs, 1.0f / 60.0f);
    CHECK(duelFxBandKind(0) == CUTIN_ULT);
    duelFxEndBands();
    CHECK(duelFxBandTime(0) >= CUTIN_ULT_CLOSE);
    frames(gs, CUTIN_ULT_LEN - CUTIN_ULT_CLOSE + 0.05f);
    CHECK(duelFxBandKind(0) == CUTIN_NONE);
    gs->zoneActive = false;
    frames(gs, 0.1f);
    gs->zoneActive = true;
    frames(gs, 0.1f);
    CHECK(duelFxBandKind(0) == CUTIN_NONE);
    gs->zoneActive = false;
    endVsBot(gs);
}
// The activation's 静 seal lands on the cut-in's beat (Ink), or at its old
// 150 ms without a cut-in; one stamp either way.
void test_ult_cutin_and_seal_are_one_beat(void) {
    for (int pass = 0; pass < 2; pass++) {
        GameState *gs = vsBot(CHARACTER_JIAWEI, CHARACTER_LISA);
        gs->settings->ZenStyle = ZEN_STYLE_INK;
        gs->settings->CutinsEnabled = pass == 0;
        zenFxReset();
        duelFxFrame(gs, 0.0f);
        zenFxFrame(gs, 0.0f);
        int stamps = zenStampRequestCount();
        gs->abilityCharge = ZEN_COST;
        CHECK(tryZen(gs));
        CHECK(gs->zoneActive);   // Zen starts at once: the cut-in never delays it
        float dt = 1.0f / 120.0f, t = 0.0f, landed = -1.0f;
        duelFxFrame(gs, dt);
        zenFxFrame(gs, dt);
        t += dt;
        float want = pass == 0 ? CUTIN_ULT_SEAL_HIT : 0.15f;
        CHECK(fabsf(zenFxSealLandsAt(0) - (want - (pass == 0 ? dt : 0.0f))) < 0.02f);
        while (t < 0.8f) {
            duelFxFrame(gs, dt);
            zenFxFrame(gs, dt);
            t += dt;
            if (landed < 0.0f && zenFxSealed(0)) landed = t;
        }
        CHECK(fabsf(landed - want) < 0.02f);
        CHECK(zenStampRequestCount() == stamps + 1);
        if (pass == 0) CHECK(duelFxUltStarts(0) == 1);
        else CHECK(duelFxUltStarts(0) == 0);
        zenFxReset();
        endVsBot(gs);
    }
}
static bool rectInside(Rectangle r, Rectangle in) {
    return r.width > 0.0f && r.x >= in.x - 0.01f && r.y >= in.y - 0.01f && r.x + r.width <= in.x + in.width + 0.01f &&
           r.y + r.height <= in.y + in.height + 0.01f;
}
// W-430: at every resolution and block size, both sides, vs bot and online
// (with or without room for the band's slot): the stage is inside the well and
// about its width, every frame's face lands on the stage's face spot, the
// ensō stays inside the stage, and the painting's 静 seal sits inside the well
// on the stage's lower right, clear of the face.
void test_ult_cutin_layout_at_every_resolution(void) {
    GameState *gs = createGameState();
    Settings *s = gs->settings;
    const CharArtInfo *a = charArtInfo(CHARACTER_JIAWEI);
    CHECK(a != NULL);
    if (a == NULL) {
        freeGameState(gs);
        return;
    }
    int checked = 0;
    for (int r = 0; r < RESOLUTION_COUNT; r++) {
        for (int pass = 0; pass < 2; pass++) {
            setDefaultSettings(s);
            applyResolution(s, r);
            if (pass == 1) s->BlockSize = 14;
            rebuildBoardLayouts(gs);
            for (int screen = 0; screen < 2; screen++) {
                if (screen == 0) {
                    startVsAiGame(gs);
                    gs->menuState->whichMenu = gamingMenu;
                } else {
                    gs->menuState->whichMenu = multiplayerMenu;
                }
                for (int side = 0; side < 2; side++) {
                    DuelGeom g;
                    duelGeom(gs, side, &g);
                    if (g.well.width <= 0.0f) continue;
                    Rectangle well = g.well;
                    Rectangle st = charArtUltStage(well);
                    bool ok = rectInside(st, well) && st.width >= well.width * 0.85f;
                    // centred across the well, the face in its upper half
                    ok &= fabsf((st.x + st.width / 2) - (well.x + well.width / 2)) < 0.5f;
                    Vector2 spot = { st.x + ULT_STAGE_FACE_X * st.width, st.y + ULT_STAGE_FACE_Y * st.height };
                    ok &= spot.y > well.y && spot.y < well.y + well.height * 0.5f;
                    Vector2 faces[2] = { a->ultFace, a->ultBustFace };
                    for (int k = 0; k < 2; k++)
                        for (float grow = 0.92f * ULT_STAGE_ART_SCALE; grow <= ULT_STAGE_ART_SCALE + 1e-4f; grow += 0.04f) {
                            Rectangle im = charArtUltImage(st, faces[k], grow);
                            Vector2 f = { im.x + faces[k].x * im.width, im.y + faces[k].y * im.height };
                            ok &= fabsf(f.x - spot.x) < 0.01f && fabsf(f.y - spot.y) < 0.01f;
                            ok &= im.x + im.width * 0.25f >= well.x && im.x + im.width * 0.75f <= well.x + well.width;
                        }
                    Vector2 c;
                    float rad;
                    cutinUltEnso(st, &c, &rad);
                    float half = rad * 0.13f;   // the brush's widest
                    ok &= rad >= st.width * 0.3f && rectInside((Rectangle){ c.x - rad - half, c.y - rad - half,
                                                                            2 * (rad + half), 2 * (rad + half) }, st);
                    Rectangle seal = zenSealRect(well, true);
                    ok &= rectInside(seal, well) && !CheckCollisionPointRec(spot, seal);
                    ok &= seal.x + seal.width / 2 > spot.x && seal.y + seal.height / 2 > spot.y;
                    ok &= rectInside(zenSealRect(well, false), well);
                    if (!ok)
                        printf("[ult %dx%d bs%d screen %d side %d] well %.0f,%.0f %.0fx%.0f\n", s->ScreenWidth,
                               s->ScreenHeight, s->BlockSize, screen, side, well.x, well.y, well.width, well.height);
                    CHECK(ok);
                    checked++;
                }
                if (screen == 0) stopVsAiGame(gs);
            }
        }
    }
    CHECK(checked >= 20);
    freeGameState(gs);
}
void test_ult_pose_in_the_inked_well(void) {
    Settings *s = createSettingsStruct();
    setDefaultSettings(s);
    CHECK(wellHasUltMark(s, CHARACTER_JIAWEI));
    int none[] = { CHARACTER_LISA, CHARACTER_BLANK, 0, -1 };
    for (int i = 0; i < 4; i++) CHECK(!wellHasUltMark(s, none[i]));
    s->CharacterInBoard = 0;
    CHECK(!wellHasUltMark(s, CHARACTER_JIAWEI));
    s->CharacterInBoard = 1;
    drawWellUltFigure((Rectangle){ 0, 0, 300, 600 }, CHARACTER_JIAWEI, s, 1.0f, 0.5f);   // headless: safe
    drawWellUltFigure((Rectangle){ 0, 0, 300, 600 }, CHARACTER_BLANK, s, 1.0f, 0.5f);
    charArtDrawEyeGlow(CHARACTER_JIAWEI, (Rectangle){ 0, 0, 300, 300 }, 1.0f);
    charArtDrawFadedBust((Texture2D){ 0 }, (Rectangle){ 0, 0, 300, 300 }, WHITE);
    duelFxDrawUltStage(0, (Rectangle){ 0, 0, 300, 600 });
    freeSettings(s);
}
// W-430: his masked face shows for exactly as long as Zen lasts, on both
// sides (the player, the bot, and online the peer from its Zen bytes): in any
// band meanwhile, and in the inked well, where it settles in as the centre
// cut-in leaves and goes with the ink when Zen ends. Never for a character
// without the art.
static void both(GameState *gs, float seconds) {
    for (float t = 0.0f; t < seconds; t += 1.0f / 60.0f) {
        duelFxFrame(gs, 1.0f / 60.0f);
        zenFxFrame(gs, 1.0f / 60.0f);
    }
}
void test_ult_masked_face_exactly_while_zen(void) {
    GameState *gs = vsBot(CHARACTER_JIAWEI, CHARACTER_JIAWEI);
    gs->settings->ZenStyle = ZEN_STYLE_INK;
    zenFxReset();
    zenFxFrame(gs, 0.0f);
    Board *mine = gs->boards->leftBoard, *bots = gs->botState->boards->leftBoard;
    CHECK(!duelFxMasked(0) && !duelFxMasked(1));
    CHECK(fabsf(zenFxUltMark(mine, NULL) - 1.0f) < 1e-5f && zenFxInk(0) == 0.0f);
    gs->abilityCharge = ZEN_COST;
    CHECK(tryZen(gs));
    both(gs, 1.0f / 60.0f);
    CHECK(duelFxMasked(0) && !duelFxMasked(1));
    // the centre cut-in is up: the well's face waits under it, then settles in
    CHECK(duelFxBandKind(0) == CUTIN_ULT && zenFxUltMark(mine, NULL) < 0.01f);
    both(gs, CUTIN_ULT_LEN + 0.1f);
    CHECK(duelFxBandKind(0) == CUTIN_NONE && fabsf(zenFxUltMark(mine, NULL) - 1.0f) < 1e-5f && zenFxInk(0) > 0.95f);
    bool held = true;
    for (int k = 0; k < 6 * 60 && gs->zoneActive; k++) {   // the face stays while Zen lasts
        both(gs, 1.0f / 60.0f);
        held &= duelFxMasked(0) == gs->zoneActive;
    }
    CHECK(held);
    // the bot's Zen, meanwhile: its side only
    gs->botState->characterId = CHARACTER_JIAWEI;
    gs->botState->abilityCharge = ZEN_COST;
    CHECK(tryZen(gs->botState));
    both(gs, 1.0f / 60.0f);
    CHECK(duelFxMasked(1) && duelFxBandKind(1) == CUTIN_ULT && zenFxUltMark(bots, NULL) < 0.01f);
    // the player's Zen ends: the face goes at once from the bands, with the ink from the well
    detonateZone(gs);
    both(gs, 1.0f / 60.0f);
    CHECK(!gs->zoneActive && !duelFxMasked(0) && duelFxMasked(1));
    both(gs, 2.0f);
    CHECK(zenFxInk(0) == 0.0f && zenFxInk(1) > 0.95f);
    detonateZone(gs->botState);
    both(gs, 1.0f / 60.0f);
    CHECK(!duelFxMasked(1));
    zenFxReset();
    endVsBot(gs);
    // the glow is the eyes' breath, off with Particles off
    gs = vsBot(CHARACTER_JIAWEI, CHARACTER_LISA);
    float glow = -1.0f;
    zenFxFrame(gs, 0.0f);
    zenFxUltMark(gs->boards->leftBoard, &glow);
    CHECK(glow > 0.2f && glow < 0.6f);
    gs->settings->ParticlesEnabled = 0;
    duelFxFrame(gs, 1.0f / 60.0f);
    zenFxUltMark(gs->boards->leftBoard, &glow);
    CHECK(glow == 0.0f);
    zenFxReset();
    endVsBot(gs);
    // Lisa and Blank in Zen-like states never wear a face that is not theirs
    int bare[] = { CHARACTER_LISA, CHARACTER_BLANK, 0 };
    for (int i = 0; i < 3; i++) {
        gs = vsBot(bare[i], bare[i]);
        gs->zoneActive = true;
        gs->botState->zoneActive = true;
        frames(gs, 0.2f);
        CHECK(!duelFxMasked(0) && !duelFxMasked(1));
        gs->zoneActive = gs->botState->zoneActive = false;
        endVsBot(gs);
    }
    // online: the peer's face follows its Zen bytes
    gs = createGameState();
    GameState *peer = createGameState();
    gs->menuState->whichMenu = multiplayerMenu;
    gs->menuState->mpCharMenu->peerChar = CHARACTER_JIAWEI;
    gs->characterId = CHARACTER_LISA;
    gs->countdown = 0;
    gs->settings->CutinsEnabled = 1;
    peer->characterId = CHARACTER_JIAWEI;
    duelFxReset();
    peer->networkState->tick = 5;
    peerSends(peer, gs);
    duelFxFrame(gs, 0.0f);
    CHECK(!duelFxMasked(1));
    peer->zoneActive = true;
    peer->zoneTimer = ZONE_DURATION;
    peer->networkState->tick = 6;
    peerSends(peer, gs);
    duelFxFrame(gs, 1.0f / 60.0f);
    CHECK(duelFxMasked(1) && !duelFxMasked(0));
    peer->zoneActive = false;
    peer->networkState->tick = 7;
    peerSends(peer, gs);
    duelFxFrame(gs, 1.0f / 60.0f);
    CHECK(!duelFxMasked(1));
    duelFxReset();
    freeGameState(peer);
    freeGameState(gs);
}
// W-430: a character with cut-in frames but no masked face keeps frame 3 to
// the end of the stage, and its well falls back to the standing pose; one
// with neither keeps the seal big in the middle of the well.
void test_ult_fallback_without_ult_art(void) {
    CHECK(cutinUltStageFrame(CUTIN_ULT_CLOSE + 0.1f, 3, false) == 2);
    CHECK(cutinUltStageFrame(CUTIN_ULT_CLOSE + 0.1f, 1, false) == 0);
    Settings *s = createSettingsStruct();
    setDefaultSettings(s);
    CHECK(!wellHasUltMark(s, CHARACTER_LISA) && !charArtHasUltBust(CHARACTER_LISA));
    Rectangle well = { 100, 200, 300, 600 };
    Rectangle mid = zenSealRect(well, false);
    CHECK(fabsf(mid.x + mid.width / 2 - 250.0f) < 0.5f && fabsf(mid.y + mid.height / 2 - (200.0f + 600.0f * 0.4f)) < 0.5f);
    Rectangle corner = zenSealRect(well, true);
    CHECK(corner.width < mid.width && corner.x + corner.width / 2 > 250.0f);
    // the bands never use a face a character lacks
    GameState *gs = vsBot(CHARACTER_LISA, CHARACTER_JIAWEI);
    gs->zoneActive = true;
    frames(gs, 0.1f);
    CHECK(!duelFxMasked(0));
    gs->zoneActive = false;
    endVsBot(gs);
    freeSettings(s);
}
// W-480: the Zen side band. When Zen begins the side slot plays the same
// three frames as the centre cut-in, at the same t, then holds his masked face
// (with his flute) for exactly as long as Zen lasts, on both sides (the
// player, the bot, and online the peer from its Zen bytes), and closes when
// Zen ends.
void test_zen_band_frames_match_the_centre(void) {
    // while the centre plays, the band shows the very same bust at every t
    bool same = true;
    for (float t = 0.0f; t < CUTIN_ULT_LEN; t += 1.0f / 240.0f)
        for (int frames = 1; frames <= 3; frames++)
            for (int bust = 0; bust < 2; bust++)
                same &= cutinZenBandFrame(t, frames, bust) == cutinUltStageFrame(t, frames, bust);
    CHECK(same);
    // the hard cuts on the W-400 beat
    CHECK(cutinZenBandFrame(0.0f, 3, true) == 0 && cutinZenBandFrame(CUTIN_ULT_FRAME2 - 0.001f, 3, true) == 0);
    CHECK(cutinZenBandFrame(CUTIN_ULT_FRAME2, 3, true) == 1 && cutinZenBandFrame(CUTIN_ULT_FRAME3 - 0.001f, 3, true) == 1);
    CHECK(cutinZenBandFrame(CUTIN_ULT_FRAME3, 3, true) == 2 && cutinZenBandFrame(CUTIN_ULT_EYES, 3, true) == CUTIN_ULT_FRAME_BUST);
    CHECK(fabsf(CUTIN_ULT_FRAME2 - 0.21f) < 1e-5f && fabsf(CUTIN_ULT_FRAME3 - 0.36f) < 1e-5f);
    // then the last one holds for the rest of Zen: the masked face, or frame 3 without one
    bool holds = true;
    for (float t = CUTIN_ULT_LEN; t < ZONE_DURATION + 1.0f; t += 0.25f) {
        holds &= cutinZenBandFrame(t, 3, true) == CUTIN_ULT_FRAME_BUST;
        holds &= cutinZenBandFrame(t, 3, false) == 2 && cutinZenBandFrame(t, 1, false) == 0;
    }
    CHECK(holds);
    CHECK(cutinZenBandFrame(-0.01f, 3, true) == -1 && cutinZenBandFrame(1.0f, 0, false) == -1);
    // the breath: at rest when the centre has gone, never more than its few px,
    // downward only, none with effects off
    CHECK(cutinZenBob(0.5f, true) == 0.0f && cutinZenBob(CUTIN_ULT_LEN, true) < 1e-4f);
    float lo = 1e9f, hi = -1e9f;
    for (float t = CUTIN_ULT_LEN; t < CUTIN_ULT_LEN + 3.0f * CUTIN_ZEN_BOB_PERIOD; t += 0.01f) {
        float b = cutinZenBob(t, true);
        lo = fminf(lo, b);
        hi = fmaxf(hi, b);
        CHECK(cutinZenBob(t, false) == 0.0f);
    }
    CHECK(lo >= 0.0f && lo < 0.01f && hi <= CUTIN_ZEN_BOB_PX + 1e-4f && hi > CUTIN_ZEN_BOB_PX - 0.01f);
    CHECK(CUTIN_ZEN_BOB_PX >= 1.0f && CUTIN_ZEN_BOB_PX <= 2.0f && CUTIN_ZEN_BOB_PERIOD >= 3.0f);
}
static void endsWithin(GameState *gs, int side, float limit, bool *ok) {
    float t = 0.0f;
    while (duelFxZenBand(side) && t < 1.0f) {
        duelFxFrame(gs, 1.0f / 120.0f);
        t += 1.0f / 120.0f;
    }
    *ok = !duelFxZenBand(side) && duelFxSlotKind(side) == CUTIN_NONE && t <= limit + 0.01f;
}
void test_zen_band_holds_exactly_while_zen(void) {
    GameState *gs = vsBot(CHARACTER_JIAWEI, CHARACTER_JIAWEI);
    DuelGeom g;
    CHECK(duelGeom(gs, 0, &g) && duelGeom(gs, 1, &g));
    CHECK(!duelFxZenBand(0) && !duelFxZenBand(1) && duelFxSlotKind(0) == CUTIN_NONE);
    gs->abilityCharge = ZEN_COST;
    CHECK(tryZen(gs));
    duelFxFrame(gs, 0.0f);
    // it starts with the centre, on the same clock, and shows its frame
    CHECK(duelFxZenBand(0) && duelFxBandKind(0) == CUTIN_ULT && duelFxSlotKind(0) == CUTIN_ZEN);
    CHECK(!duelFxZenBand(1));
    bool sync = true;
    while (duelFxBandKind(0) == CUTIN_ULT) {
        sync &= fabsf(duelFxZenBandTime(0) - duelFxBandTime(0)) < 1e-5f;
        sync &= duelFxZenBandFrame(0) == cutinUltStageFrame(duelFxBandTime(0), CHAR_ART_ULT_FRAMES, true);
        duelFxFrame(gs, 1.0f / 120.0f);
    }
    CHECK(sync);
    // then it holds the masked face for as long as Zen lasts
    bool held = true;
    for (int k = 0; k < 8 * 60; k++) {
        duelFxFrame(gs, 1.0f / 60.0f);
        held &= duelFxZenBand(0) && duelFxSlotKind(0) == CUTIN_ZEN && duelFxZenBandFrame(0) == CUTIN_ULT_FRAME_BUST;
    }
    CHECK(held && gs->zoneActive);
    // the bot's Zen, meanwhile: its own band, on its side
    gs->botState->abilityCharge = ZEN_COST;
    CHECK(tryZen(gs->botState));
    duelFxFrame(gs, 1.0f / 60.0f);
    CHECK(duelFxZenBand(1) && duelFxSlotKind(1) == CUTIN_ZEN && duelFxZenBandTime(1) < 0.02f);
    // the player's Zen ends: his band slides out as the other bands close
    detonateZone(gs);
    duelFxFrame(gs, 1.0f / 120.0f);
    bool ok = false;
    endsWithin(gs, 0, CUTIN_ZEN_OUT, &ok);
    CHECK(ok && duelFxZenBand(1));
    frames(gs, 1.0f);
    CHECK(!duelFxZenBand(0) && duelFxUltStarts(0) == 1);   // and it never comes back by itself
    detonateZone(gs->botState);
    duelFxFrame(gs, 1.0f / 120.0f);
    endsWithin(gs, 1, CUTIN_ZEN_OUT, &ok);
    CHECK(ok);
    // a Zen released during the centre cut-in closes the band at once; the centre plays out
    gs->zoneActive = true;
    frames(gs, 0.3f);
    CHECK(duelFxZenBand(0));
    gs->zoneActive = false;
    duelFxFrame(gs, 1.0f / 120.0f);
    endsWithin(gs, 0, CUTIN_ZEN_OUT, &ok);
    CHECK(ok && duelFxBandKind(0) == CUTIN_ULT);
    frames(gs, 1.0f);
    CHECK(duelFxBandKind(0) == CUTIN_NONE && duelFxSlotKind(0) == CUTIN_NONE);
    endVsBot(gs);
    // online: the peer's band follows its Zen bytes, in and out
    gs = createGameState();
    GameState *peer = createGameState();
    gs->menuState->whichMenu = multiplayerMenu;
    gs->menuState->mpCharMenu->peerChar = CHARACTER_JIAWEI;
    gs->characterId = CHARACTER_LISA;
    gs->countdown = 0;
    gs->settings->CutinsEnabled = 1;
    peer->characterId = CHARACTER_JIAWEI;
    duelFxReset();
    peer->networkState->tick = 5;
    peerSends(peer, gs);
    duelFxFrame(gs, 0.0f);
    bool online = duelGeom(gs, 1, &g);
    CHECK(online && !duelFxZenBand(1));
    peer->zoneActive = true;
    peer->zoneTimer = ZONE_DURATION;
    held = true;
    for (int k = 0; k < 4 * 60; k++) {
        peer->networkState->tick = 6 + k;
        peerSends(peer, gs);
        duelFxFrame(gs, 1.0f / 60.0f);
        held &= duelFxZenBand(1) && duelFxSlotKind(1) == CUTIN_ZEN && !duelFxZenBand(0);
    }
    CHECK(held && duelFxZenBandFrame(1) == CUTIN_ULT_FRAME_BUST);
    peer->zoneActive = false;
    peer->networkState->tick = 400;
    peerSends(peer, gs);
    duelFxFrame(gs, 1.0f / 120.0f);
    endsWithin(gs, 1, CUTIN_ZEN_OUT, &ok);
    CHECK(ok);
    // a packet that loses the Zen bytes never leaves the band stuck
    peer->zoneActive = true;
    peer->networkState->tick = 401;
    peerSends(peer, gs);
    duelFxFrame(gs, 1.0f / 60.0f);
    CHECK(duelFxZenBand(1));
    gs->remoteZenKnown = false;
    duelFxFrame(gs, 1.0f / 120.0f);
    endsWithin(gs, 1, CUTIN_ZEN_OUT, &ok);
    CHECK(ok);
    duelFxReset();
    freeGameState(peer);
    freeGameState(gs);
}
// The conflict rule: during the centre cut-in the W-400 priority stands; after
// it an attack or hurt band takes the held slot in place and gives it back at
// its close. The slot is never empty while Zen is on.
void test_zen_band_attack_and_hurt_take_the_slot_briefly(void) {
    GameState *gs = vsBot(CHARACTER_JIAWEI, CHARACTER_LISA);
    duelFxPollAttacks(gs);
    gs->zoneActive = true;
    duelFxFrame(gs, 1.0f / 60.0f);
    CHECK(duelFxZenBand(0));
    CHECK(!duelFxAttack(0, 8, 8) && duelFxSlotKind(0) == CUTIN_ZEN);   // the activation keeps the slot
    frames(gs, CUTIN_ULT_LEN + 0.05f);
    CHECK(duelFxBandKind(0) == CUTIN_NONE && duelFxSlotKind(0) == CUTIN_ZEN);
    for (int pass = 0; pass < 2; pass++) {
        int kind = pass == 0 ? CUTIN_ATTACK : CUTIN_HURT;
        if (pass == 0) CHECK(duelFxAttack(0, 6, 6));
        else duelFxHit(0, 6);
        // in place: no new wipe, the pose swaps on the open band
        CHECK(duelFxSlotKind(0) == kind && duelFxBandTime(0) > 0.05f && duelFxZenBand(0));
        bool never = true, flew = false;
        float t = 0.0f, back = -1.0f;
        while (t < 2.0f) {
            duelFxFrame(gs, 1.0f / 120.0f);
            t += 1.0f / 120.0f;
            never &= duelFxSlotKind(0) != CUTIN_NONE;
            flew |= duelFxProjectiles() > 0;
            if (back < 0.0f && duelFxSlotKind(0) == CUTIN_ZEN) back = t;
        }
        CHECK(never && duelFxZenBand(0) && duelFxSlotKind(0) == CUTIN_ZEN);
        float close = (pass == 0 ? CUTIN_ATTACK_CLOSE : CUTIN_HURT_CLOSE) - 0.08f;
        CHECK(back > close - 0.02f && back < close + 0.02f);
        if (pass == 0) CHECK(flew);   // the attack's volley still flies
    }
    // the release: Zen ends and its attack band fires in the same frame, either
    // order: the attack pose swaps onto the open band (no new wipe), then closes
    for (int order = 0; order < 2; order++) {
        CHECK(duelFxZenBand(0) && duelFxSlotKind(0) == CUTIN_ZEN);
        if (order == 1) CHECK(duelFxAttack(0, 6, 6));
        gs->zoneActive = false;
        duelFxFrame(gs, 1.0f / 60.0f);
        if (order == 0) CHECK(duelFxAttack(0, 6, 6));
        CHECK(!duelFxZenBand(0) && duelFxSlotKind(0) == CUTIN_ATTACK && duelFxBandTime(0) > 0.05f);
        bool up = true;
        float t = 0.0f;
        while (duelFxSlotKind(0) != CUTIN_NONE && t < 2.0f) {
            duelFxFrame(gs, 1.0f / 120.0f);
            t += 1.0f / 120.0f;
            up &= duelFxSlotKind(0) == CUTIN_ATTACK || duelFxSlotKind(0) == CUTIN_NONE;
        }
        CHECK(up && t > CUTIN_ATTACK_LEN - 0.2f && t < CUTIN_ATTACK_LEN);
        gs->zoneActive = true;   // the next Zen
        duelFxFrame(gs, 1.0f / 60.0f);
        frames(gs, CUTIN_ULT_LEN + 0.05f);
    }
    // Zen ends under an attack band: that band closes as usual and takes the slot out
    CHECK(duelFxAttack(0, 6, 6));
    frames(gs, 0.2f);
    gs->zoneActive = false;
    duelFxFrame(gs, 1.0f / 60.0f);
    CHECK(!duelFxZenBand(0) && duelFxSlotKind(0) == CUTIN_ATTACK);
    frames(gs, CUTIN_ATTACK_LEN);
    CHECK(duelFxSlotKind(0) == CUTIN_NONE && duelFxBandKind(0) == CUTIN_NONE);
    endVsBot(gs);
}
// The round end (W-391) closes the held band with the others, no new one
// starts after the KO, and a new round starts with an empty slot.
void test_zen_band_clears_at_round_end(void) {
    for (int pass = 0; pass < 2; pass++) {
        GameState *gs = vsBot(CHARACTER_JIAWEI, CHARACTER_JIAWEI);
        gs->zoneActive = true;
        gs->botState->zoneActive = true;
        frames(gs, CUTIN_ULT_LEN + 0.2f);
        CHECK(duelFxZenBand(0) && duelFxZenBand(1));
        if (pass == 1) CHECK(duelFxAttack(0, 6, 6) && duelFxSlotKind(0) == CUTIN_ATTACK);
        gs->botState->dead = true;   // the KO
        duelFxEndBands();
        float t = 0.0f;
        while ((duelFxSlotKind(0) != CUTIN_NONE || duelFxSlotKind(1) != CUTIN_NONE) && t < 2.0f) {
            duelFxFrame(gs, 1.0f / 120.0f);
            t += 1.0f / 120.0f;
        }
        // Zen is still on in the model: nothing comes back
        CHECK(t <= (pass == 0 ? CUTIN_ZEN_OUT : CUTIN_ATTACK_LEN - CUTIN_ATTACK_CLOSE) + 0.02f);
        frames(gs, 1.0f);
        CHECK(!duelFxZenBand(0) && !duelFxZenBand(1) && duelFxSlotKind(0) == CUTIN_NONE && duelFxSlotKind(1) == CUTIN_NONE);
        // the next round of the series: an empty slot, and the next Zen plays again
        gs->zoneActive = gs->botState->zoneActive = false;
        gs->botState->dead = false;
        gs->countdown = 3.0f;
        duelFxFrame(gs, 1.0f / 60.0f);
        CHECK(!duelFxZenBand(0) && !duelFxZenBand(1));
        gs->countdown = 0.0f;
        duelFxFrame(gs, 1.0f / 60.0f);
        gs->zoneActive = true;
        duelFxFrame(gs, 1.0f / 60.0f);
        CHECK(duelFxZenBand(0) && duelFxSlotKind(0) == CUTIN_ZEN);
        gs->zoneActive = false;
        endVsBot(gs);
    }
}
// Fallbacks: no band for a character without the ultimate's art, with cut-ins
// off, in solo, or where the side has no slot (the centre still plays there);
// headless drawing is a safe no-op.
void test_zen_band_fallbacks(void) {
    int bare[] = { CHARACTER_LISA, CHARACTER_BLANK, 0 };
    for (int i = 0; i < 3; i++) {
        GameState *gs = vsBot(bare[i], bare[i]);
        gs->zoneActive = gs->botState->zoneActive = true;
        frames(gs, 0.5f);
        CHECK(!duelFxZenBand(0) && !duelFxZenBand(1) && duelFxZenBandFrame(0) == -1);
        CHECK(duelFxSlotKind(0) == CUTIN_NONE && duelFxSlotKind(1) == CUTIN_NONE);
        gs->zoneActive = gs->botState->zoneActive = false;
        endVsBot(gs);
    }
    GameState *gs = vsBot(CHARACTER_JIAWEI, CHARACTER_JIAWEI);
    gs->settings->CutinsEnabled = 0;
    duelFxFrame(gs, 0.0f);
    gs->zoneActive = true;
    frames(gs, 0.5f);
    CHECK(!duelFxZenBand(0) && duelFxSlotKind(0) == CUTIN_NONE);
    gs->settings->CutinsEnabled = 1;   // turned on mid-Zen: no late band
    frames(gs, 0.5f);
    CHECK(!duelFxZenBand(0));
    gs->zoneActive = false;
    frames(gs, 0.1f);
    // Particles off: the band still plays and holds (no speed lines, flash, ensō, breath or glow)
    gs->settings->ParticlesEnabled = 0;
    gs->zoneActive = true;
    frames(gs, CUTIN_ULT_LEN + 0.5f);
    CHECK(duelFxZenBand(0) && duelFxSlotKind(0) == CUTIN_ZEN);
    duelFxPrerender(gs);   // headless: safe
    duelFxDrawBands(gs);
    gs->zoneActive = false;
    endVsBot(gs);
    // every resolution and block size, vs bot and online: the band comes exactly
    // where the side has a slot (the centre needs only the well)
    gs = createGameState();
    Settings *s = gs->settings;
    int checked = 0, noSlot = 0;
    for (int r = 0; r < RESOLUTION_COUNT; r++) {
        for (int pass = 0; pass < 2; pass++) {
            for (int screen = 0; screen < 2; screen++) {
                setDefaultSettings(s);
                applyResolution(s, r);
                if (pass == 1) s->BlockSize = 14;
                rebuildBoardLayouts(gs);
                gs->countdown = 0;
                gs->characterId = CHARACTER_JIAWEI;
                if (screen == 0) {
                    startVsAiGame(gs);
                    gs->menuState->whichMenu = gamingMenu;
                    gs->botState->characterId = CHARACTER_JIAWEI;
                } else {
                    gs->menuState->whichMenu = multiplayerMenu;
                    gs->menuState->mpCharMenu->peerChar = CHARACTER_JIAWEI;
                    gs->remoteZenKnown = true;
                    gs->remoteZenActive = false;
                }
                s->CutinsEnabled = 1;
                duelFxReset();
                duelFxFrame(gs, 0.0f);
                gs->zoneActive = true;
                if (screen == 0) gs->botState->zoneActive = true;
                else gs->remoteZenActive = true;
                duelFxFrame(gs, 1.0f / 60.0f);
                for (int side = 0; side < 2; side++) {
                    DuelGeom g;
                    bool slot = duelGeom(gs, side, &g);
                    CHECK(duelFxZenBand(side) == slot && duelFxUltStarts(side) == (g.well.width > 0.0f));
                    checked++;
                    noSlot += !slot;
                }
                gs->zoneActive = gs->remoteZenActive = false;
                duelFxReset();
                if (screen == 0) {
                    gs->botState->zoneActive = false;
                    stopVsAiGame(gs);
                }
            }
        }
    }
    CHECK(checked >= 4 * RESOLUTION_COUNT * 2);
    printf("zen band: %d side layouts checked, %d without a slot\n", checked, noSlot);
    freeGameState(gs);
}
