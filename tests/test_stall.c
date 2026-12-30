// W-360 incense fuse and W-361 festival finale: the two answers to stalling.
#include "test.h"
#include "model/fuse.h"
#include "model/finale.h"
#include "model/bot.h"
#include "model/abilities.h"
#include "model/cheats.h"
#include "model/garbageClear.h"
#include "model/surge.h"
#include "model/tetorisuLogic.h"
#include "model/minos.h"
#include "view/block.h"
#include "view/theme.h"
#include "view/hold.h"
#include "view/layout.h"
#include "view/meters.h"
#include "view/menu.h"
#include "view/finaleFx.h"
#include "view/chatView.h"
#include "model/botSeries.h"
#include "net/series.h"
#include "net/network.h"
#include "net/chat.h"
#include "shared/audio.h"
#include "shared/settings.h"
#include "shared/definitions.h"
#include <math.h>
#include <string.h>

static GameState *fuseGame(void) {
    GameState *gs = createGameState();
    resetGameSeeded(gs, 7);
    gs->fuse.enabled = true;
    gs->countdown = 0;
    return gs;
}
// dt in small steps, like the game's frames; returns the fuse locks it caused
static int tickFor(GameState *gs, float seconds) {
    int locks = 0;
    for (float t = 0; t < seconds - 1e-4f; t += 1.0f / 120.0f) locks += fuseTick(gs, 1.0f / 120.0f, false);
    return locks;
}

void test_fuse_counts_down_and_locks(void) {
    GameState *gs = fuseGame();
    CHECK(fuseActive(gs));
    CHECK(fabsf(gs->fuse.timer - FUSE_SECONDS) < 1e-4f && fuseFraction(gs) == 1.0f);
    CHECK(tickFor(gs, 5.9f) == 0);
    CHECK(gs->piecesPlaced == 0 && gs->fuse.locks == 0);
    CHECK(fuseFraction(gs) < 0.03f && fuseFraction(gs) > 0.0f);
    CHECK(tickFor(gs, 0.2f) == 1);
    // it locked where it was, as a hard drop, and the next piece has a fresh fuse
    CHECK(gs->piecesPlaced == 1 && gs->fuse.locks == 1 && gs->fuse.lockSerial == 1);
    CHECK(gs->fuse.timer > FUSE_SECONDS - 0.2f);
    // a hard drop gives the next piece a fresh fuse too
    tickFor(gs, 3.0f);
    spawnMino(gs);
    CHECK(gs->piecesPlaced == 2 && fabsf(gs->fuse.timer - FUSE_SECONDS) < 1e-4f);
    // off in the mode, or by /nofuse: it never runs
    gs->fuse.enabled = false;
    CHECK(!fuseActive(gs) && tickFor(gs, 10.0f) == 0);
    gs->fuse.enabled = true;
    char reply[128];
    CHECK(cheatRun(gs, "/nofuse", false, reply, sizeof(reply)) == CHEAT_OK);
    CHECK(gs->cheats.noFuse && gs->cheats.used && strstr(reply, "off") != NULL);
    CHECK(tickFor(gs, 10.0f) == 0 && gs->piecesPlaced == 2);
    CHECK(cheatRun(gs, "/nofuse", true, reply, sizeof(reply)) == CHEAT_REJECTED_ONLINE);
    resetGame(gs);   // cheats last one game; the mode setting stays
    CHECK(!gs->cheats.noFuse && gs->fuse.enabled && gs->fuse.locks == 0);
    freeGameState(gs);
}
void test_fuse_lock_ignores_the_stamina_refusal(void) {
    GameState *gs = fuseGame();
    gs->stamina = 5.0f;   // a hard drop is refused below STAMINA_COST
    CHECK(tickFor(gs, FUSE_SECONDS + 0.05f) == 1);
    CHECK(gs->piecesPlaced == 1);
    CHECK(gs->stamina == 0.0f);   // it still costs, floored at 0
    freeGameState(gs);
}
void test_fuse_hold_refreshes_once_per_piece(void) {
    GameState *gs = fuseGame();
    int first = gs->mino->minoType;
    tickFor(gs, 4.0f);
    hold(gs);   // the first hold: a fresh fuse for the piece from the queue
    CHECK(gs->hold->hasMino && (int)gs->hold->minoType == first);
    CHECK(fabsf(gs->fuse.timer - FUSE_SECONDS) < 1e-4f && gs->fuse.holdUsed);
    tickFor(gs, 3.0f);
    float left = gs->fuse.timer;
    hold(gs);   // swapping back to the first piece does not refresh it
    CHECK((int)gs->mino->minoType == first);
    CHECK(fabsf(gs->fuse.timer - left) < 1e-4f);
    hold(gs);
    CHECK(fabsf(gs->fuse.timer - left) < 1e-4f);
    CHECK(tickFor(gs, left + 0.05f) == 1);
    // the next piece may hold (and refresh) once again
    CHECK(!gs->fuse.holdUsed);
    tickFor(gs, 2.0f);
    hold(gs);
    CHECK(fabsf(gs->fuse.timer - FUSE_SECONDS) < 1e-4f);
    freeGameState(gs);
}
void test_fuse_waits_for_the_countdown_and_the_stall(void) {
    GameState *gs = fuseGame();
    gs->countdown = 2.0f;
    CHECK(tickFor(gs, 10.0f) == 0 && fabsf(gs->fuse.timer - FUSE_SECONDS) < 1e-4f);
    gs->countdown = 0;
    gs->theoryStallTimer = THEORY_STALL;   // Forget the Theory holds placement
    CHECK(placementStalled(gs));
    CHECK(tickFor(gs, 10.0f) == 0 && fabsf(gs->fuse.timer - FUSE_SECONDS) < 1e-4f);
    gs->theoryStallTimer = 0;
    CHECK(tickFor(gs, 1.0f) == 0 && gs->fuse.timer < FUSE_SECONDS - 0.9f);
    // a dead side has no fuse
    gs->dead = true;
    CHECK(tickFor(gs, 10.0f) == 0 && gs->piecesPlaced == 0);
    gs->dead = false;
    // only the local player's fuse ticks aloud, and only in its last 2 s
    int before = sfxRequestCount(SFX_FUSE_TICK);
    for (int i = 0; i < 240; i++) fuseTick(gs, 1.0f / 120.0f, true);   // 5 s -> 3 s left
    CHECK(sfxRequestCount(SFX_FUSE_TICK) == before);
    for (int i = 0; i < 240; i++) fuseTick(gs, 1.0f / 120.0f, true);   // 3 s -> 1 s left
    CHECK(sfxRequestCount(SFX_FUSE_TICK) == before + 2);               // at 2.0 and 1.5
    // an undo hands the piece back with a fresh fuse
    gs->fuse.timer = 1.0f;
    fuseNewPiece(gs);
    CHECK(gs->fuse.timer == FUSE_SECONDS && !gs->fuse.holdUsed);
    freeGameState(gs);
}
// One bot alone on the main.c / botduel pace, garbage-free: its pieces and
// whether its fuse ever locked one.
static GameState *paceBot(int preset, int difficulty) {
    GameState *b = createGameState();
    b->botMode = 2;
    applyBotPreset(b, preset);
    applyBotDifficulty(b, difficulty);
    BotWeights w = b->botWeights;
    configureBotState(b, &w, botPresetCharacter(preset));
    resetGameSeeded(b, 1234u + (unsigned)preset * 17u + (unsigned)difficulty);
    b->countdown = 0;
    return b;
}
static void paceRun(GameState *b, float seconds) {
    float timer = 0, dt = 1.0f / 60.0f;
    for (float t = 0; t < seconds && !b->dead; t += dt) {
        tickCharacterAbilities(b, dt);
        float interval = botPaceInterval(b);
        timer += dt;
        if (timer > interval) timer = interval;
        if ((timer >= interval || fuseUrgent(b)) && botHasStamina(b) && !placementStalled(b)) {
            timer = timer >= interval ? timer - interval : 0.0f;
            botTickAuto(b);
        }
        b->stamina += b->staminaRegen * dt;
        if (b->stamina > b->staminaMax) b->stamina = b->staminaMax;
        fuseTick(b, dt, false);
        b->elapsedTime += dt;
    }
}
void test_bots_never_get_fuse_locked(void) {
    GameState *any = paceBot(0, 0);
    CHECK(any->fuse.enabled && any->finale.enabled);   // a bot always plays versus rules
    freeGameState(any);
    // every playstyle at the slowest step (0.4 PPS with jitter), a mid step and
    // LST Master (it banks stamina and bursts)
    static const int steps[3] = { 0, 3, 6 };
    for (int p = 0; p < botPresetCount(); p++)
        for (int k = 0; k < 3; k++) {
            GameState *b = paceBot(p, steps[k]);
            b->finale.enabled = false;
            paceRun(b, 40.0f);
            CHECK(b->piecesPlaced >= 12);
            if (b->fuse.locks != 0) printf("preset %d step %d: %d fuse locks\n", p, steps[k], b->fuse.locks);
            CHECK(b->fuse.locks == 0);
            freeGameState(b);
        }
    // even a bot slowed far below the fuse (/speed 0.1) places in time
    GameState *slow = paceBot(0, 3);
    slow->botWeights.pps = 0.1f;
    slow->botWeights.thinkJitter = 0;
    slow->botInterval = 0;
    paceRun(slow, 30.0f);
    CHECK(slow->fuse.locks == 0);
    CHECK(slow->piecesPlaced >= 5 && slow->piecesPlaced <= 7);   // one each ~5 s
    freeGameState(slow);
}

void test_finale_steps_and_multiplier(void) {
    CHECK(finaleStepAt(0) == 0 && finaleStepAt(119.9f) == 0);
    CHECK(finaleStepAt(120.0f) == 1 && finaleStepAt(134.9f) == 1);
    CHECK(finaleStepAt(135.0f) == 2 && finaleStepAt(180.0f) == 5);
    CHECK(finaleMultAt(0) == 1.0);
    CHECK(fabs(finaleMultAt(1) - 1.1) < 1e-9 && fabs(finaleMultAt(2) - 1.21) < 1e-9);
    CHECK(fabs(finaleMultAt(5) - 1.61051) < 1e-9);
    CHECK(finaleMultAt(11) < FINALE_MULT_CAP && finaleMultAt(12) == FINALE_MULT_CAP);
    CHECK(finaleMultAt(40) == FINALE_MULT_CAP);
    CHECK(finaleStepAt(285.0f) == 12);   // the cap at 4:45
    // the multiplier rides in the clear's product: a tetorisu at x1.61 sends 6
    GameState *gs = fuseGame();
    gs->finale.enabled = true;
    CHECK(finaleAttackMult(gs) == 1.0);
    finaleAdvance(gs, 180.0f, false);
    CHECK(gs->finale.step == 5 && fabs(finaleAttackMult(gs) - 1.61051) < 1e-9);
    Board *b = gs->boards->leftBoard;
    int h = b->yBlocks, w = b->xBlocks;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) { getBlock(b, x, y)->occupied = false; getBlock(b, x, y)->color = THEME_WELL; }
    for (int y = h - 4; y < h; y++)
        for (int x = 0; x < w; x++) { getBlock(b, x, y)->occupied = true; getBlock(b, x, y)->color = THEME_PIECE_I; }
    getBlock(b, 0, h - 5)->occupied = true;
    gs->piecesPlaced = 1;
    gs->pendingSpinType = -1;
    int sent = gs->linesSent;
    clearLines(gs);
    CHECK(gs->linesSent - sent == 6);
    // with the finale off it is the plain 4
    gs->finale.enabled = false;
    for (int y = h - 4; y < h; y++)
        for (int x = 0; x < w; x++) { getBlock(b, x, y)->occupied = true; getBlock(b, x, y)->color = THEME_PIECE_I; }
    getBlock(b, 0, h - 5)->occupied = true;   // not a perfect clear
    gs->combo = 0;
    sent = gs->linesSent;
    clearLines(gs);
    CHECK(gs->linesSent - sent == 4);
    freeGameState(gs);
}
void test_finale_rows_rise_on_time(void) {
    CHECK(finaleRowsDueAt(179.9f) == 0 && finaleRowsDueAt(180.0f) == 1);
    CHECK(finaleRowsDueAt(189.9f) == 1 && finaleRowsDueAt(190.0f) == 2);
    CHECK(finaleRowsDueAt(199.5f) == 3);   // the gap shrinks 0.5 s a row
    CHECK(fabsf(finaleRowTime(1) - finaleRowTime(0) - 10.0f) < 1e-3f);
    CHECK(fabsf(finaleRowTime(2) - finaleRowTime(1) - 9.5f) < 1e-3f);
    CHECK(fabsf(finaleRowTime(13) - finaleRowTime(12) - FINALE_RISE_GAP_MIN) < 1e-3f);
    CHECK(fabsf(finaleRowTime(40) - finaleRowTime(39) - FINALE_RISE_GAP_MIN) < 1e-3f);
    for (int k = 0; k < 30; k++) CHECK(finaleRowsDueAt(finaleRowTime(k)) == k + 1);
    GameState *a = fuseGame(), *c = fuseGame();
    a->finale.enabled = c->finale.enabled = true;
    Board *b = a->boards->leftBoard;
    int h = b->yBlocks, w = b->xBlocks;
    CHECK(finaleAdvance(a, 179.0f, false) == 0);
    int before = sfxRequestCount(SFX_TAIKO_ROLL);
    CHECK(finaleAdvance(a, 180.0f, true) == 1);
    CHECK(sfxRequestCount(SFX_TAIKO_ROLL) == before + 1);   // the step at 3:00 is announced
    // a garbage row with one hole, from the round seed
    int hole = finaleHoleColumn(a->rngSeed, 0, w);
    for (int x = 0; x < w; x++) CHECK(getBlock(b, x, h - 1)->occupied == (x != hole));
    CHECK(rowIsGarbage(b, h - 1));
    CHECK(a->linesToRecieve == 0);   // never queued, so nothing can cancel it
    CHECK(finaleAdvance(a, 205.0f, false) == 2 && a->finale.rowsRisen == 3);
    // the same seed gets the same holes (both sides of an online round)
    CHECK(c->rngSeed == a->rngSeed);
    finaleAdvance(c, 205.0f, false);
    for (int y = h - 3; y < h; y++)
        for (int x = 0; x < w; x++)
            CHECK(getBlock(c->boards->leftBoard, x, y)->occupied == getBlock(b, x, y)->occupied);
    // the clock never runs back, and a jump raises every row due
    CHECK(finaleAdvance(a, 150.0f, false) == 0 && a->finale.clock == 205.0f);
    // clearing a rising row is a garbage clear (the penalty applies)
    for (int x = 0; x < w; x++) getBlock(b, x, h - 1)->occupied = true;
    getBlock(b, 0, 2 + BUFFER_ROWS)->occupied = true;
    a->pendingSpinType = -1;
    a->piecesPlaced = 1;
    clearLines(a);
    CHECK(a->lastClearGarbageRows == 1 && a->garbageClears == 1);
    // a new round starts its finale again; the mode setting stays
    resetGame(a);
    CHECK(a->finale.enabled && a->finale.clock == 0 && a->finale.step == 0 && a->finale.rowsRisen == 0);
    // rows keep rising until the stack tops out
    resetGame(a);
    int rows = 0;
    for (float t = 180.0f; t < 600.0f && !a->dead; t += 1.0f) rows += finaleAdvance(a, t, false);
    CHECK(a->dead && rows >= BUFFER_ROWS && rows <= h);
    freeGameState(a);
    freeGameState(c);
}
void test_finale_rows_lift_the_active_piece(void) {
    GameState *gs = fuseGame();
    gs->finale.enabled = true;
    Board *b = gs->boards->leftBoard;
    int h = b->yBlocks;
    // park the piece on the floor, then raise rows under it
    softDrop(gs);
    int lowest = 0;
    int ys[4] = { gs->mino->anchor->y, gs->mino->block1->y, gs->mino->block2->y, gs->mino->block3->y };
    for (int i = 0; i < 4; i++) if (ys[i] > lowest) lowest = ys[i];
    CHECK(lowest == h - 1);
    finaleAdvance(gs, 190.0f, false);
    CHECK(isLocationLegal(gs));   // it rode up out of the new rows
    CHECK(!gs->dead);
    freeGameState(gs);
}

static unsigned char g_stallBuf[256];
static size_t g_stallLen;
static void captureStall(NetworkState *from, uint8_t type, const void *payload, size_t len) {
    (void)from;
    if (type != MSG_STATE || len > sizeof(g_stallBuf)) return;
    memcpy(g_stallBuf, payload, len);
    g_stallLen = len;
}
void test_state_packet_carries_fuse_and_finale(void) {
    GameState *a = fuseGame(), *b = fuseGame();
    a->networkState->player = server;
    b->networkState->player = client;
    a->fuse.timer = FUSE_SECONDS / 2;
    a->elapsedTime = 150.3f;
    a->finale.enabled = true;
    a->finale.step = 3;
    b->elapsedTime = 150.0f;
    a->networkState->tick = 10;
    netSetSendHook(captureStall);
    sendState(a);
    netSetSendHook(NULL);
    CHECK(g_stallLen == sizeof(StateUpdate) && g_stallLen == STATE_UPDATE_FINALE_END);
    StateUpdate s;
    memcpy(&s, g_stallBuf, sizeof(s));
    CHECK(s.fuseQ == 127 && s.finaleStep == 3);
    CHECK((s.finaleClockQ[0] | (s.finaleClockQ[1] << 8)) == 1503);
    NetMessage msg = { MSG_STATE, (uint32_t)g_stallLen };
    handleNetMessage(b, &msg, (char *)g_stallBuf, g_stallLen);
    CHECK(b->fuse.remoteKnown && fabsf(b->fuse.remoteFrac - 0.5f) < 0.01f);
    CHECK(b->finale.peerKnown);
    CHECK(fabsf(netFinaleClock(b) - 150.3f) < 0.06f);   // the joiner runs on the host's clock
    CHECK(fabsf(netFinaleClock(a) - 150.3f) < 1e-4f);   // the host on its own
    // no fuse running travels as FUSE_WIRE_NONE
    a->cheats.noFuse = true;
    netEncodeStall(a, &s);
    CHECK(s.fuseQ == FUSE_WIRE_NONE && fuseDecode(s.fuseQ) < 0);
    a->cheats.noFuse = false;
    // an older packet (it ends after the surge bytes): fuse unknown, no finale
    a->networkState->tick = 11;
    netSetSendHook(captureStall);
    sendState(a);
    netSetSendHook(NULL);
    NetMessage older = { MSG_STATE, STATE_UPDATE_SURGE_END };
    handleNetMessage(b, &older, (char *)g_stallBuf, STATE_UPDATE_SURGE_END);
    CHECK(b->networkState->lastRemoteTick == 11);
    CHECK(!b->fuse.remoteKnown && b->fuse.remoteFrac < 0);
    CHECK(!b->finale.peerKnown);
    CHECK(b->remoteB2bKnown && b->remoteZenKnown);   // the earlier optional bytes still apply
    // a packet with the fuse but not the finale clock
    a->networkState->tick = 12;
    netSetSendHook(captureStall);
    sendState(a);
    netSetSendHook(NULL);
    NetMessage fuseOnly = { MSG_STATE, STATE_UPDATE_FUSE_END };
    handleNetMessage(b, &fuseOnly, (char *)g_stallBuf, STATE_UPDATE_FUSE_END);
    CHECK(b->fuse.remoteKnown && !b->finale.peerKnown);
    freeGameState(a);
    freeGameState(b);
}

static bool rectsOverlap(Rectangle a, Rectangle b) {
    return a.x < b.x + b.width && b.x < a.x + a.width && a.y < b.y + b.height && b.y < a.y + a.height;
}
// The fuse sticks and the finale chip: on screen, and clear of every other element.
static int checkStallLayout(GameState *gs, const char *label, int *sticks, int *chips) {
    LayoutElement els[160];
    int n = collectLayoutElements(gs, els, 160);
    const Settings *s = gs->settings;
    int bad = 0;
    for (int a = 0; a < n; a++) {
        bool stick = strstr(els[a].name, "fuse stick") != NULL;
        bool chip = strcmp(els[a].name, "finale chip") == 0;
        if (!stick && !chip) continue;
        *sticks += stick;
        *chips += chip;
        Rectangle r = els[a].rect;
        // the stick sits left of its board, so it can only leave the screen at the
        // left, top or bottom (at 1080x720 with block size 14 the online opponent's
        // whole board already starts past the right edge; that is not the stick's doing)
        if (r.x < 0 || r.y < 0 || r.y + r.height > s->ScreenHeight || (chip && r.x + r.width > s->ScreenWidth)) {
            printf("[stall %s] off screen: %s\n", label, els[a].name);
            bad++;
        }
        for (int b = 0; b < n; b++) {
            if (b == a || !rectsOverlap(r, els[b].rect)) continue;
            printf("[stall %s] overlap: %s / %s\n", label, els[a].name, els[b].name);
            bad++;
        }
    }
    return bad;
}
void test_fuse_and_finale_layout_every_resolution(void) {
    GameState *gs = createGameState();
    Settings *s = gs->settings;
    int bad = 0, sticks = 0, chips = 0;
    for (int r = 0; r < RESOLUTION_COUNT; r++) {
        for (int pass = 0; pass < 2; pass++) {
            setDefaultSettings(s);
            applyResolution(s, r);
            if (pass == 1) s->BlockSize = 14;
            char label[48];
            snprintf(label, sizeof(label), "%dx%d bs%d", s->ScreenWidth, s->ScreenHeight, s->BlockSize);
            rebuildBoardLayouts(gs);
            for (int chat = 0; chat < 2; chat++) {
                gs->chat->open = chat == 1;
                s->BotSeries = chat == 1 ? 7 : 1;   // the chip beside the Bo7 record too
                startVsAiGame(gs);
                gs->menuState->whichMenu = gamingMenu;
                gs->finale.step = 4;
                CHECK(finaleChipVisible(gs));
                bad += checkStallLayout(gs, label, &sticks, &chips);
                stopVsAiGame(gs);
                gs->menuState->whichMenu = multiplayerMenu;
                gs->fuse.enabled = gs->finale.enabled = gs->finale.peerKnown = true;
                gs->finale.step = 4;
                bad += checkStallLayout(gs, label, &sticks, &chips);
                gs->finale.peerKnown = false;   // an older peer: no finale, no chip
                CHECK(!finaleChipVisible(gs));
            }
            gs->chat->open = false;
        }
    }
    CHECK(bad == 0);
    CHECK(sticks == RESOLUTION_COUNT * 2 * 2 * 4);   // player + bot, player + opponent
    CHECK(chips == RESOLUTION_COUNT * 2 * 2 * 2);
    // Just me: no fuse, no finale
    stopVsAiGame(gs);
    gs->menuState->whichMenu = gamingMenu;
    CHECK(!gs->fuse.enabled && !finaleChipVisible(gs));
    freeGameState(gs);
}

// W-370 series: every round (and a rematch) starts the finale clock from 0:00
// and gives both sides a fresh fuse, with versus rules still on.
static void burnBoth(GameState *gs) {
    for (int side = 0; side < 2; side++) {
        GameState *g = side == 0 ? gs : gs->botState;
        g->countdown = 0;
        g->elapsedTime = 200.0f;
        finaleAdvance(g, 200.0f, false);
        fuseOnHold(g);
        tickFor(g, 3.0f);
        CHECK(g->finale.step > 0 && g->finale.rowsRisen > 0 && g->fuse.timer < FUSE_SECONDS - 1.0f);
    }
}
static void checkFreshRound(GameState *gs) {
    for (int side = 0; side < 2; side++) {
        GameState *g = side == 0 ? gs : gs->botState;
        CHECK(g->fuse.enabled && g->finale.enabled);
        CHECK(g->finale.clock == 0 && g->finale.step == 0 && g->finale.rowsRisen == 0);
        CHECK(fabsf(g->fuse.timer - FUSE_SECONDS) < 1e-4f && !g->fuse.holdUsed);
        CHECK(g->elapsedTime == 0 && g->countdown > 0);
        CHECK(finaleAttackMult(g) == 1.0f);
        // the countdown holds the fuse
        tickFor(g, 1.0f);
        CHECK(fabsf(g->fuse.timer - FUSE_SECONDS) < 1e-4f);
    }
}
void test_series_rounds_reset_fuse_and_finale(void) {
    GameState *gs = createGameState();
    gs->menuState->whichMenu = gamingMenu;
    gs->settings->BotEnabled = 1;
    gs->settings->BotSeries = 3;
    startVsAiGame(gs);
    CHECK(botSeriesActive(gs));
    burnBoth(gs);
    gs->botState->dead = true;               // round 1 to the player
    botSeriesTick(gs, 1.0f / 60.0f);
    CHECK(botSeriesBetweenRounds(gs));
    botSeriesTick(gs, SERIES_SCORE_HOLD);    // round 2 starts
    CHECK(gs->botSeries.series.round == 2);
    checkFreshRound(gs);
    burnBoth(gs);
    gs->botState->dead = true;               // 2 - 0: the series is over
    botSeriesTick(gs, 1.0f / 60.0f);
    CHECK(botSeriesOver(gs));
    botSeriesRematch(gs);
    CHECK(gs->botSeries.series.round == 1);
    checkFreshRound(gs);
    stopVsAiGame(gs);
    freeGameState(gs);
}
