// W-400: Jiawei's Zen activation cut-in (the ultimate cut-in): its art, the
// three-frame timing, the trigger for both sides (vs bot and online), the
// setting gates, its priority over the other bands, the 静 seal landing on
// its beat, the layout at every resolution, and his Zen pose in the well.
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
    // Lisa (cut-ins, no ultimate), Blank and none: no ultimate cut-in
    int none[] = { CHARACTER_LISA, CHARACTER_BLANK, 0, -1, CHAR_ART_MAX_ID + 2 };
    for (int i = 0; i < 5; i++) {
        CHECK(!charArtHasUltCutin(none[i]) && !cutinUltTriggered(none[i]));
        const CharArtInfo *o = charArtInfo(none[i]);
        CHECK(o == NULL || (o->ultFrames == 0 && o->ultFull.file[0] == '\0'));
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
    // no keys: no ultimate
    CHECK(charArtParse(base, &info));
    CHECK(info.ultFrames == 0 && info.ultFull.file[0] == '\0');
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
    // the squash stands on the image's bottom edge at 97 %
    Vector2 face = { 0.5f, 0.42f };
    Rectangle r = cutinUltBust(0.25f, 500, 200, true, face, false);
    Rectangle q = cutinUltBust(0.25f, 500, 200, true, face, true);
    CHECK(fabsf(q.height - r.height * 0.97f) < 0.01f && fabsf((q.y + q.height) - (r.y + r.height)) < 0.01f);
    CHECK(q.width == r.width && q.x == r.x);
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
    frames(gs, 0.3f);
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
static bool circleInside(Vector2 c, float r, float w, float h) {
    return r > 0.0f && c.x - r >= -0.01f && c.y - r >= -0.01f && c.x + r <= w + 0.01f && c.y + r <= h + 0.01f;
}
// At every resolution and block size, both sides, vs bot and online: the
// band is its slot (inside the screen, checked by the cut-in layout test),
// the bust slides in from past the band's outer edge and out again, its face
// and the ensō stay inside the band.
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
                    if (!duelGeom(gs, side, &g)) continue;
                    float w = g.slot.width, h = g.slot.height;
                    bool ok = g.slot.x >= 0 && g.slot.y >= 0 && g.slot.x + w <= s->ScreenWidth + 0.01f &&
                              g.slot.y + h <= s->ScreenHeight + 0.01f;
                    Rectangle in0 = cutinUltBust(0.0f, w, h, g.outerLeft, a->ultFace, false);
                    Rectangle out = cutinUltBust(CUTIN_ULT_LEN, w, h, g.outerLeft, a->ultFace, false);
                    // off the band at both ends, on the outer side
                    ok &= g.outerLeft ? in0.x + in0.width <= 0.0f && out.x + out.width <= 0.0f
                                      : in0.x >= w && out.x >= w;
                    for (float t = CUTIN_ULT_SLIDE; t <= CUTIN_ULT_CLOSE; t += 0.04f) {
                        Rectangle b = cutinUltBust(t, w, h, g.outerLeft, a->ultFace, false);
                        Vector2 f = { b.x + a->ultFace.x * b.width, b.y + a->ultFace.y * b.height };
                        ok &= f.x > 0.0f && f.x < w && f.y > 0.0f && f.y < h;
                        // the bust fills the band: its cut bottom edge sits at or under the band's
                        ok &= b.y + b.height >= h - 0.01f;
                        Vector2 c;
                        float rad;
                        cutinUltEnso(b, a->ultFace, w, h, &c, &rad);
                        ok &= circleInside(c, rad, w, h) && rad >= fminf(w, h) * 0.2f;
                    }
                    if (!ok)
                        printf("[ult %dx%d bs%d screen %d side %d] slot %.0f,%.0f %.0fx%.0f\n", s->ScreenWidth,
                               s->ScreenHeight, s->BlockSize, screen, side, g.slot.x, g.slot.y, w, h);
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
    drawWellUltFigure((Rectangle){ 0, 0, 300, 600 }, CHARACTER_JIAWEI, s, 1.0f);   // headless: safe
    drawWellUltFigure((Rectangle){ 0, 0, 300, 600 }, CHARACTER_BLANK, s, 1.0f);
    freeSettings(s);
}
