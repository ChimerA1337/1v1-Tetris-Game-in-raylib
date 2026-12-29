// Festival follow-ups (W-271..W-275): the effects ladder, the lantern garbage
// meter and comets, the results card, the settings tab rail, spell voices.
#include "test.h"
#include "model/gameState.h"
#include "model/tetorisuLogic.h"
#include "model/minos.h"
#include "view/block.h"
#include "view/particles.h"
#include "view/stats.h"
#include "view/fonts.h"
#include "shared/settings.h"
#include "shared/definitions.h"
#include <string.h>
#include <math.h>
// W-271: the ladder. Fireworks from a full T-spin single up; minis, other
// spins and plain singles/doubles/triples only get the callout.
void test_clear_callout_tiers_and_text(void) {
    ClearCallout c = clearCallout(1, -1, 0, false);
    CHECK(c.tier == 0 && c.kind == CALLOUT_PLAIN && strcmp(c.main, "SINGLE") == 0 && c.prefix[0] == '\0');
    c = clearCallout(3, -1, 0, false);
    CHECK(c.tier == 0 && strcmp(c.main, "TRIPLE") == 0);
    c = clearCallout(4, -1, 0, false);
    CHECK(c.tier == 2 && c.kind == CALLOUT_TETORISU && strcmp(c.main, "TETORISU") == 0);
    c = clearCallout(1, MinoT, 0, false);
    CHECK(c.tier == 1 && c.kind == CALLOUT_TSPIN && strcmp(c.prefix, "T-SPIN") == 0 && strcmp(c.main, "SINGLE") == 0);
    c = clearCallout(2, MinoT, 0, false);
    CHECK(c.tier == 2 && strcmp(c.main, "DOUBLE") == 0);
    c = clearCallout(3, MinoT, 0, false);
    CHECK(c.tier == 3 && strcmp(c.main, "TRIPLE") == 0);
    c = clearCallout(1, MinoT, 1, false);  // mini
    CHECK(c.tier == 0 && strcmp(c.prefix, "T-SPIN MINI") == 0);
    c = clearCallout(2, MinoS, 0, false);  // all-mini rule: other spins are not a ladder event
    CHECK(c.tier == 0 && strcmp(c.prefix, "S-SPIN") == 0);
    c = clearCallout(2, MinoT, 0, true);
    CHECK(c.tier == 3 && c.kind == CALLOUT_PC && strcmp(c.prefix, "PERFECT") == 0 && strcmp(c.main, "CLEAR") == 0);
    // every callout fits its column at the smallest size the view allows
    CHECK(calloutLifetime(3) > calloutLifetime(0));
}
void test_clear_sets_callout_and_fireworks_follow_particles(void) {
    clearFireworks();
    GameState *gs = makeTestGame();
    Board *board = gs->boards->leftBoard;
    int width = gs->settings->GridWidth;
    gs->settings->ParticlesEnabled = 1;
    gs->settings->ParticleScale = 1.0f;
    gs->pendingSpinType = -1;
    gs->piecesPlaced = 5;
    getBlock(board, 0, 15)->occupied = true;  // not a perfect clear
    for (int y = 20; y < 24; y++)
        for (int x = 0; x < width; x++) getBlock(board, x, y)->occupied = true;
    CHECK(clearLines(gs) == 4);
    CHECK(strcmp(gs->calloutMain, "TETORISU") == 0);
    CHECK(gs->calloutTier == 2);
    CHECK(gs->calloutAge == 0.0f);
    CHECK(pendingFireworkBursts() == 2);
    updateParticles(0.5f);
    CHECK(activeFireworkSparks() > 0);
    updateParticles(3.0f);
    CHECK(activeFireworkSparks() == 0 && pendingFireworkBursts() == 0);
    // Particles off (the Minimal preset): no sparks, the flash ring still plays
    gs->settings->ParticlesEnabled = 0;
    CHECK(fireworkSparkBudget(gs->settings, 3) == 0);
    for (int x = 0; x < width; x++) getBlock(board, x, 23)->occupied = true;
    gs->pendingSpinType = MinoT;
    gs->spinTier = 0;
    CHECK(clearLines(gs) == 1);
    CHECK(gs->calloutTier == 1 && strcmp(gs->calloutPrefix, "T-SPIN") == 0);
    CHECK(pendingFireworkBursts() == 1);
    updateParticles(0.2f);
    CHECK(activeFireworkSparks() == 0);
    // a plain single: callout only
    clearFireworks();
    for (int x = 0; x < width; x++) getBlock(board, x, 23)->occupied = true;
    gs->pendingSpinType = -1;
    CHECK(clearLines(gs) == 1);
    CHECK(gs->calloutTier == 0 && strcmp(gs->calloutMain, "SINGLE") == 0);
    CHECK(pendingFireworkBursts() == 0);
    // the spark budget scales with Particle amount and stays bounded
    gs->settings->ParticlesEnabled = 1;
    gs->settings->ParticleScale = 2.0f;
    CHECK(fireworkSparkBudget(gs->settings, 3) <= 60);
    gs->settings->ParticleScale = 0.5f;
    CHECK(fireworkSparkBudget(gs->settings, 1) < fireworkSparkBudget(gs->settings, 3));
    clearFireworks();
    freeTestGame(gs);
}
// ---- W-272: lantern meters and comets ----
#include "view/meters.h"
#include "view/hold.h"
#include "view/theme.h"
#include "view/menu.h"
#include "net/network.h"
#include "shared/characters.h"
void test_lantern_meters_sit_between_stats_and_board(void) {
    Settings *s = createSettingsStruct();
    setDefaultSettings(s);
    for (int k = 0; k < RESOLUTION_COUNT; k++) {
        applyResolution(s, k);
        float bx = (float)s->StartX, by = (float)s->StartY, bs = (float)s->BlockSize;
        Rectangle g = garbageMeterRect(bx, by, s->GridHeight, s);
        Rectangle st = staminaMeterRect(bx, by, s->GridHeight, s);
        Rectangle stats = statsPanelRect(bx, s);
        CHECK(g.x + g.width <= bx - 4);                     // clear of the board frame
        CHECK(st.x + st.width < g.x);
        CHECK(stats.x + stats.width <= st.x - 3 - 12);      // rims and a margin
        CHECK(fabsf(g.y - (by + BUFFER_ROWS * bs)) < 0.01f); // spans the visible field
        CHECK(fabsf(g.height - (s->GridHeight - BUFFER_ROWS) * bs) < 0.01f);
        Vector2 dial = garbageDialCenter(g);
        CHECK(dial.y + METER_DIAL_R < g.y);
        CHECK(dial.y - METER_DIAL_R > by);                  // inside the buffer band, not above the board
        CHECK(stats.x >= 0);
    }
    freeSettings(s);
}
void test_lantern_colour_and_impact(void) {
    Color c0 = garbageMeterColor(0.0f, false), c1 = garbageMeterColor(1.0f, false);
    Color fin = garbageMeterColor(0.2f, true);
    CHECK(c0.r == THEME_GOLD.r && c0.g == THEME_GOLD.g);
    CHECK(c1.r == THEME_VERMILION.r && c1.g == THEME_VERMILION.g);
    CHECK(fin.r == THEME_VERMILION.r && fin.b == THEME_VERMILION.b);
    Rectangle m = { 100, 200, 14, 600 };
    Vector2 p = garbageMeterImpact(m, 3, 30);
    CHECK(fabsf(p.y - (800 - 90)) < 0.01f && fabsf(p.x - 107) < 0.01f);
    CHECK(fabsf(garbageMeterImpact(m, 0, 30).y - 770) < 0.01f);    // at least one cell up
    CHECK(fabsf(garbageMeterImpact(m, 999, 30).y - 200) < 0.01f);  // capped at the top
}
static unsigned char g_stateBuf[256];
static size_t g_stateLen = 0;
static void captureState(NetworkState *from, uint8_t type, const void *payload, size_t len) {
    (void)from;
    if (type != MSG_STATE || len > sizeof(g_stateBuf)) return;
    memcpy(g_stateBuf, payload, len);
    g_stateLen = len;
}
void test_state_packet_carries_meters_and_reads_v1(void) {
    GameState *a = createGameState();
    GameState *b = createGameState();
    a->linesToRecieve = 6;
    a->garbageTimer = a->garbageInterval * 0.25f;  // 75% of the way to landing
    a->stamina = a->staminaMax * 0.5f;
    a->garbageEdgeGlow = true;
    a->linesSent = 3;
    a->networkState->tick = 10;  // a state at tick 0 reads as stale
    netSetSendHook(captureState);
    sendState(a);
    netSetSendHook(NULL);
    CHECK(g_stateLen == sizeof(StateUpdate));
    NetMessage msg = { MSG_STATE, (uint32_t)g_stateLen };
    handleNetMessage(b, &msg, (char *)g_stateBuf, g_stateLen);
    CHECK(b->remoteMeterKnown);
    CHECK(b->remoteIncoming == 6);
    CHECK(fabsf(b->remoteGarbageFrac - 0.75f) < 0.01f);
    CHECK(fabsf(b->remoteStamina - 0.5f) < 0.01f);
    CHECK(b->remoteFinalSecond);
    // an older build sends the 60-byte v1 layout: still read, meters unknown
    StateUpdate old;
    memset(&old, 0xAB, sizeof(old));   // the padding bytes of an old sender are junk
    old.tick = 99;
    old.round = b->networkState->series.round;
    old.linesSent = 5;
    old.hasMino = 0;
    old.previewCount = 0;
    old.holdHasMino = 1;
    old.holdMinoType = 2;
    NetMessage v1 = { MSG_STATE, STATE_UPDATE_V1_SIZE };
    handleNetMessage(b, &v1, (char *)&old, STATE_UPDATE_V1_SIZE);
    CHECK(!b->remoteMeterKnown);
    CHECK(b->rightHold->hasMino && b->rightHold->minoType == 2);  // the v1 fields still apply
    CHECK(b->networkState->lastRemoteTick == 99);
    // too short to be a state: ignored
    old.tick = 100;
    old.linesSent = 50;
    NetMessage tiny = { MSG_STATE, 20 };
    handleNetMessage(b, &tiny, (char *)&old, 20);
    CHECK(b->networkState->lastRemoteTick == 99);
    freeGameState(a);
    freeGameState(b);
}
void test_comets_fly_and_land(void) {
    clearComets();
    spawnComet((Vector2){ 500, 400 }, (Vector2){ 1200, 700 }, 4, THEME_JADE, true);
    spawnComet((Vector2){ 500, 400 }, (Vector2){ 1200, 700 }, 0, THEME_JADE, true);  // nothing sent: no comet
    CHECK(activeCometCount() == 1);
    updateComets(0.3f);
    CHECK(activeCometCount() == 1);
    updateComets(1.0f);
    CHECK(activeCometCount() == 0);
    for (int i = 0; i < 40; i++) spawnComet((Vector2){ 0, 0 }, (Vector2){ 10, 10 }, 2, THEME_GOLD, false);
    CHECK(activeCometCount() == 12);   // bounded pool, oldest reused
    clearComets();
}
// ---- W-273: results card ----
#include "view/results.h"
#include "view/scoreCard.h"
#include "controller/autopilot.h"
#include <stdlib.h>
static void fxScenarioKey(GameState *gs, const char *key) {
    FILE *f = fopen("/tmp/tetorisu_test_fest_keys.txt", "w");
    fprintf(f, "0 key %s\n", key);
    fclose(f);
    setenv("TETORISU_SCENARIO", "/tmp/tetorisu_test_fest_keys.txt", 1);
    apInit();
    apPoll(gs);
}
void test_results_stats_best_clear_and_max_combo(void) {
    GameState *gs = makeTestGame();
    Board *board = gs->boards->leftBoard;
    int width = gs->settings->GridWidth;
    gs->maxCombo = gs->attackTotal = gs->bestClearRank = 0;
    gs->bestClearText[0] = '\0';
    gs->piecesPlaced = 5;
    gs->pendingSpinType = -1;
    getBlock(board, 0, 10)->occupied = true;  // no perfect clears
    for (int y = 20; y < 24; y++)
        for (int x = 0; x < width; x++) getBlock(board, x, y)->occupied = true;
    clearLines(gs);                          // tetorisu, combo 1
    CHECK(strcmp(gs->bestClearText, "TETORISU") == 0);
    for (int x = 0; x < width; x++) getBlock(board, x, 23)->occupied = true;
    clearLines(gs);                          // single, combo 2: not better
    CHECK(strcmp(gs->bestClearText, "TETORISU") == 0);
    CHECK(gs->maxCombo == 2);
    for (int y = 22; y < 24; y++)
        for (int x = 0; x < width; x++) getBlock(board, x, y)->occupied = true;
    gs->pendingSpinType = MinoT;
    gs->spinTier = 0;
    clearLines(gs);                          // T-spin double with combo: sends more
    CHECK(strcmp(gs->bestClearText, "T-SPIN DOUBLE") == 0);
    CHECK(gs->bestClearKind == CALLOUT_TSPIN);
    CHECK(gs->maxCombo == 3);
    CHECK(gs->attackTotal > 0 && gs->attackTotal >= gs->linesSent);
    gs->elapsedTime = 30.0f;
    gs->piecesPlaced = 60;
    ResultsStats st;
    resultsStats(gs, &st);
    CHECK(fabsf(st.pps - 2.0f) < 0.001f);
    CHECK(fabsf(st.apm - gs->attackTotal * 2.0f) < 0.001f);
    CHECK(st.maxCombo == 3 && st.sent == gs->linesSent);
    char v[32];
    resultsValue(&st, 0, v, sizeof(v));
    CHECK(strcmp(v, "2.00") == 0);
    resultsValue(&st, 4, v, sizeof(v));
    CHECK(strcmp(v, "T-SPIN DOUBLE") == 0);
    CHECK(strcmp(resultsLabel(3), "MAX COMBO") == 0);
    // ranking: a perfect clear beats a T-spin triple beats a tetorisu beats a triple
    ClearCallout pc = clearCallout(1, -1, 0, true), tst = clearCallout(3, MinoT, 0, false);
    ClearCallout tet = clearCallout(4, -1, 0, false), tri = clearCallout(3, -1, 0, false);
    CHECK(clearRank(pc, 1, 10) > clearRank(tst, 3, 6));
    CHECK(clearRank(tst, 3, 6) > clearRank(tet, 4, 4));
    CHECK(clearRank(tet, 4, 4) > clearRank(tri, 3, 2));
    char name[32];
    clearCalloutName(pc, name, sizeof(name));
    CHECK(strcmp(name, "PERFECT CLEAR") == 0);
    // nothing cleared yet: a dash
    resetGame(gs);
    resultsStats(gs, &st);
    CHECK(strcmp(st.best, "-") == 0 && st.maxCombo == 0 && gs->resultsAge == 0);
    freeTestGame(gs);
}
void test_results_card_layout_and_keyboard(void) {
    CHECK(fontsLoadMetrics());
    GameState *gs = createGameState();
    MenuState *m = gs->menuState;
    for (int k = 0; k < RESOLUTION_COUNT; k++) {
        applyResolution(gs->settings, k);
        rebuildBoardLayouts(gs);
        Board *b = gs->boards->leftBoard;
        Rectangle seal = endSealRectAt((float)b->startX, (float)b->startY, gs->settings);
        Rectangle card = resultsCardRect(gs);
        CHECK(card.y >= seal.y + seal.height - 1);  // under the seal
        CHECK(card.x >= 0 && card.y >= 0 && card.x + card.width <= gs->settings->ScreenWidth &&
              card.y + card.height <= gs->settings->ScreenHeight);
        for (int i = 0; i < 2; i++) {
            Rectangle btn = resultsButtonRect(gs, i);
            CHECK(btn.x >= card.x && btn.x + btn.width <= card.x + card.width &&
                  btn.y >= card.y + 150 && btn.y + btn.height <= card.y + card.height);
            CHECK(btn.width >= 120 && btn.height >= 44);   // Fitts: big targets
        }
        CHECK(!CheckCollisionRecs(resultsButtonRect(gs, 0), resultsButtonRect(gs, 1)));
        // the longest best clear fits its slot
        CHECK(uiFitSize(FACE_DISPLAY, "T-SPIN MINI PERFECT", card.width - 36 - 96, TYPE_BODY, 11.0f) >= 11.0f);
    }
    // the online strip sits under the score card, inside the screen
    Rectangle sc = scoreCardRect(), strip = resultsStripRect();
    CHECK(strip.y >= sc.y + sc.height && strip.y + strip.height <= 900);
    // visible only in a solo/bot match that is over, after the seal lands
    m->whichMenu = gamingMenu;
    gs->dead = false;
    gs->resultsAge = 5.0f;
    CHECK(!resultsCardVisible(gs));
    gs->dead = true;
    gs->resultsAge = 0.1f;
    CHECK(!resultsCardVisible(gs));
    CHECK(resultsCardInput(m) == 0);
    gs->resultsAge = RESULTS_DELAY + 0.1f;
    CHECK(resultsCardVisible(gs));
    // keyboard: Enter on the default focus asks for a rematch
    GamingMenu *gm = m->gamingMenu;
    gm->resultsFocus = 0;
    gm->rematchRequested = false;
    fxScenarioKey(gs, "ENTER");
    CHECK(resultsCardInput(m) == 1 && gm->rematchRequested);
    gm->rematchRequested = false;
    fxScenarioKey(gs, "RIGHT");
    CHECK(resultsCardInput(m) == 0 && gm->resultsFocus == 1);
    fxScenarioKey(gs, "LEFT");
    CHECK(resultsCardInput(m) == 0 && gm->resultsFocus == 0);
    fxScenarioKey(gs, "TAB");
    resultsCardInput(m);
    fxScenarioKey(gs, "ENTER");
    CHECK(resultsCardInput(m) == 2);            // Menu
    CHECK(m->whichMenu == mainMenu && !gm->rematchRequested && gm->resultsFocus == 0);
    apShutdown();
    unsetenv("TETORISU_SCENARIO");
    m->whichMenu = multiplayerMenu;
    CHECK(!resultsCardVisible(gs));            // online uses the strip instead
    freeGameState(gs);
}
// W-300: the state packet carries the sender's Zen in trailing bytes; an
// older (shorter) packet leaves it unknown and off.
void test_state_packet_carries_zen_and_reads_older_packets(void) {
    GameState *a = createGameState();
    GameState *b = createGameState();
    a->characterId = CHARACTER_JIAWEI;
    a->zoneActive = true;
    a->zoneLines = ZEN_TIER_LINES + 2;
    a->zoneTimer = ZONE_DURATION * 0.5f;
    a->networkState->tick = 10;
    netSetSendHook(captureState);
    sendState(a);
    netSetSendHook(NULL);
    CHECK(g_stateLen == sizeof(StateUpdate));
    CHECK(g_stateLen >= STATE_UPDATE_ZEN_END);
    StateUpdate sent;
    memcpy(&sent, g_stateBuf, sizeof(sent));
    CHECK(sent.zenFlags == (ZEN_FLAG_ACTIVE | ZEN_FLAG_TIER));
    CHECK(sent.zenLines == ZEN_TIER_LINES + 2);
    CHECK(abs((int)sent.zenTimeQ - 128) <= 1);
    NetMessage msg = { MSG_STATE, (uint32_t)g_stateLen };
    handleNetMessage(b, &msg, (char *)g_stateBuf, g_stateLen);
    CHECK(b->remoteZenKnown && b->remoteZenActive);
    CHECK(b->remoteZenLines == ZEN_TIER_LINES + 2);
    CHECK(fabsf(b->remoteZenFrac - 0.5f) < 0.01f);
    // below the tier the flag drops; Zen off clears the rest
    a->zoneLines = 3;
    StateUpdate s;
    memset(&s, 0, sizeof(s));
    netEncodeZen(a, &s);
    CHECK(s.zenFlags == ZEN_FLAG_ACTIVE && s.zenLines == 3);
    a->zoneActive = false;
    netEncodeZen(a, &s);
    CHECK(s.zenFlags == 0 && s.zenLines == 0 && s.zenTimeQ == 0);
    // a W-277 packet (ends at the round seed) is read; Zen is unknown and off
    a->zoneActive = true;
    a->networkState->tick = 11;
    netSetSendHook(captureState);
    sendState(a);
    netSetSendHook(NULL);
    NetMessage older = { MSG_STATE, STATE_UPDATE_SEED_END };
    handleNetMessage(b, &older, (char *)g_stateBuf, STATE_UPDATE_SEED_END);
    CHECK(b->networkState->lastRemoteTick == 11);
    CHECK(!b->remoteZenKnown && !b->remoteZenActive && b->remoteZenLines == 0);
    CHECK(b->remoteMeterKnown);   // the earlier optional bytes still apply
    freeGameState(a);
    freeGameState(b);
}
