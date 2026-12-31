// Online play: the series state machine, the Bo1/Bo3/Bo5 sync and the
// leave/cancel routing (W-201..W-205). The loopback tests wire two full
// GameStates together through netSetSendHook, so host and joiner exchange the
// real messages in-process.
#include "test.h"
#include "net/network.h"
#include "net/series.h"
#include "model/gameState.h"
#include "model/tetorisuLogic.h"
#include "view/menu.h"
#include "view/block.h"
#include "view/scoreCard.h"
#include "view/theme.h"
#include "shared/characters.h"
#include "net/profile.h"
#include "controller/input.h"
#include <string.h>
#include <stdlib.h>

void test_series_bo3_round_flow(void) {
    Series s;
    seriesInit(&s);
    CHECK(s.format == 1 && s.phase == MATCH_IDLE);
    seriesBegin(&s, 3);
    CHECK(seriesWinsNeeded(3) == 2);
    seriesStartRound(&s, 1);
    CHECK(s.phase == MATCH_PLAYING && s.round == 1);
    CHECK(seriesRoundOver(&s, 1, SERIES_SIDE_HOST));
    CHECK(s.wins[0] == 1 && s.wins[1] == 0);
    CHECK(s.phase == MATCH_ROUND_OVER);
    CHECK(s.lastWinner == SERIES_SIDE_HOST);
    // the same KO again, or the loser's late KO, never counts twice
    CHECK(!seriesRoundOver(&s, 1, SERIES_SIDE_CLIENT));
    CHECK(!seriesRoundOver(&s, 1, SERIES_SIDE_HOST));
    CHECK(s.wins[0] == 1 && s.wins[1] == 0);
    CHECK(seriesTick(&s, SERIES_SCORE_HOLD - 0.1f) == SERIES_STEP_NONE);
    CHECK(seriesTick(&s, 0.2f) == SERIES_STEP_NEXT_ROUND);
    seriesStartRound(&s, 2);
    CHECK(!seriesRoundOver(&s, 1, SERIES_SIDE_CLIENT));  // stale round number
    CHECK(seriesRoundOver(&s, 2, SERIES_SIDE_CLIENT));
    CHECK(s.phase == MATCH_ROUND_OVER && seriesLeader(&s) == -1);
    CHECK(seriesTick(&s, SERIES_SCORE_HOLD) == SERIES_STEP_NEXT_ROUND);
    seriesStartRound(&s, 3);
    CHECK(seriesRoundOver(&s, 3, SERIES_SIDE_HOST));
    CHECK(seriesDecided(&s));
    CHECK(s.phase == MATCH_SERIES_OVER);
    CHECK(seriesLeader(&s) == SERIES_SIDE_HOST);
    CHECK(seriesTick(&s, SERIES_FINAL_HOLD - 0.1f) == SERIES_STEP_NONE);
    CHECK(seriesTick(&s, 0.2f) == SERIES_STEP_TO_LOBBY);
    CHECK(s.phase == MATCH_IDLE);
    CHECK(seriesTick(&s, 10.0f) == SERIES_STEP_NONE);  // fires once
    CHECK(s.wins[0] == 2 && s.wins[1] == 1);            // the result stays readable in the lobby
}
void test_series_bo1_and_bo5(void) {
    Series s;
    seriesInit(&s);
    seriesBegin(&s, 1);
    seriesStartRound(&s, 1);
    CHECK(seriesRoundOver(&s, 1, SERIES_SIDE_CLIENT));
    CHECK(s.phase == MATCH_SERIES_OVER);  // a single game ends the "series"
    seriesBegin(&s, 5);
    CHECK(s.wins[0] == 0 && s.wins[1] == 0 && s.round == 0);
    int winners[5] = { 0, 1, 0, 1, 1 };
    for (int r = 1; r <= 5; r++) {
        seriesStartRound(&s, (uint8_t)r);
        CHECK(seriesRoundOver(&s, (uint8_t)r, winners[r - 1]));
        CHECK(s.phase == (r < 5 ? MATCH_ROUND_OVER : MATCH_SERIES_OVER));
    }
    CHECK(s.wins[0] == 2 && s.wins[1] == 3);
    CHECK(!seriesRoundOver(&s, 6, SERIES_SIDE_HOST));
    CHECK(!seriesValidFormat(0) && !seriesValidFormat(2) && !seriesValidFormat(7));
    seriesBegin(&s, 4);
    CHECK(s.format == 5);  // an invalid format keeps the last valid one
}
void test_series_apply_result_is_bounded(void) {
    Series s;
    seriesInit(&s);
    seriesBegin(&s, 3);
    seriesStartRound(&s, 1);
    CHECK(!seriesApplyResult(&s, 2, SERIES_SIDE_HOST, 1, 0, 3));  // not this round
    CHECK(!seriesApplyResult(&s, 1, 7, 1, 0, 3));                // no such side
    CHECK(seriesApplyResult(&s, 1, SERIES_SIDE_HOST, 200, 0, 3));
    CHECK(s.wins[0] == 2);  // clamped to the wins a Bo3 can have
    CHECK(s.phase == MATCH_SERIES_OVER);
    seriesCancel(&s);
    CHECK(s.phase == MATCH_IDLE && s.wins[0] == 0 && s.round == 0 && s.format == 3);
}
void test_format_sync_last_click_wins(void) {
    Series host, joiner;
    seriesInit(&host);
    seriesInit(&joiner);
    // the joiner clicks Bo5: the host takes it
    CHECK(seriesLocalFormat(&joiner, 5));
    CHECK(seriesRemoteFormat(&host, joiner.format, joiner.formatClock, false));
    CHECK(host.format == 5 && joiner.format == 5);
    // then the host clicks Bo3: the joiner takes it
    CHECK(seriesLocalFormat(&host, 3));
    CHECK(seriesRemoteFormat(&joiner, host.format, host.formatClock, true));
    CHECK(host.format == 3 && joiner.format == 3);
    // both click at once (same clock): both settle on the host's pick
    CHECK(seriesLocalFormat(&host, 1));
    CHECK(seriesLocalFormat(&joiner, 5));
    CHECK(host.formatClock == joiner.formatClock);
    uint16_t hc = host.formatClock, jc = joiner.formatClock;
    CHECK(!seriesRemoteFormat(&host, 5, jc, false));
    CHECK(seriesRemoteFormat(&joiner, 1, hc, true));
    CHECK(host.format == 1 && joiner.format == 1);
    // an older pick arriving late changes nothing
    CHECK(!seriesRemoteFormat(&joiner, 5, (uint16_t)(hc - 1), true));
    CHECK(!seriesLocalFormat(&host, 4));
    // locked once a round starts
    seriesBegin(&host, host.format);
    seriesStartRound(&host, 1);
    CHECK(seriesFormatLocked(&host));
    CHECK(!seriesLocalFormat(&host, 5));
    CHECK(!seriesRemoteFormat(&host, 5, 999, false));
    CHECK(host.format == 1);
}

// ---------- loopback: two GameStates talking through the send hook ----------
typedef struct LoopMsg {
    NetworkState *from;
    uint8_t type;
    size_t len;
    char payload[2048];
} LoopMsg;
static LoopMsg g_loop[256];
static int g_loopCount = 0;
static int g_loopSent[16];
static void loopHook(NetworkState *from, uint8_t type, const void *payload, size_t len) {
    if (type < 16) g_loopSent[type]++;
    if (type == MSG_STATE || type == MSG_SNAPSHOT) return;  // boards are checked directly
    if (g_loopCount >= 256 || len > sizeof(g_loop[0].payload)) return;
    LoopMsg *m = &g_loop[g_loopCount++];
    m->from = from;
    m->type = type;
    m->len = len;
    if (len > 0) memcpy(m->payload, payload, len);
}
static GameState *g_host, *g_joiner;
static void deliver(void) {
    for (int i = 0; i < g_loopCount; i++) {
        LoopMsg m = g_loop[i];
        GameState *to = m.from == g_host->networkState ? g_joiner : g_host;
        NetMessage header = { m.type, (uint32_t)m.len };
        handleNetMessage(to, &header, m.payload, m.len);
    }
    g_loopCount = 0;
}
static GameState *makeNetSide(Player role) {
    GameState *gs = createGameState();
    NetworkState *n = gs->networkState;
    n->player = role;
    n->peerConnected = true;
    snprintf(n->hostUsername, 25, "%s", "hosty");
    snprintf(n->clientUsername, 25, "%s", "joiny");
    snprintf(n->lobbyCode, sizeof(n->lobbyCode), "%s", "ABCD");
    gs->menuState->isHosting = role == server;
    gs->menuState->whichMenu = lobbyMenu;
    return gs;
}
static void loopBegin(void) {
    g_loopCount = 0;
    memset(g_loopSent, 0, sizeof(g_loopSent));
    netSetSendHook(loopHook);
    g_host = makeNetSide(server);
    g_joiner = makeNetSide(client);
}
static void loopEnd(void) {
    netSetSendHook(NULL);
    freeGameState(g_host);
    freeGameState(g_joiner);
    g_host = g_joiner = NULL;
}
// Lobby Start -> character select -> both pick and ready -> round 1.
static void loopToMatch(uint8_t format) {
    sendCharSelect(g_host);
    enterMpCharMenu(g_host->menuState);
    deliver();
    CHECK(g_joiner->menuState->whichMenu == mpCharMenu);
    netPickFormat(g_host, format);
    deliver();
    g_host->menuState->mpCharMenu->selfChar = CHARACTER_JIAWEI;
    g_joiner->menuState->mpCharMenu->selfChar = CHARACTER_LISA;
    g_host->menuState->mpCharMenu->selfReady = true;
    sendReady(g_host);
    g_joiner->menuState->mpCharMenu->selfReady = true;
    sendReady(g_joiner);
    deliver();  // the host hears READY and starts round 1
    deliver();  // the joiner gets MSG_START
}
static void endCountdown(void) {
    g_host->countdown = 0;
    g_joiner->countdown = 0;
}
static void topOut(GameState *gs) {
    gs->dead = true;
    netLocalTopOut(gs);
    deliver();
    deliver();
}
void test_loopback_bo3_series_plays_to_the_lobby(void) {
    loopBegin();
    loopToMatch(3);
    NetworkState *hn = g_host->networkState, *jn = g_joiner->networkState;
    CHECK(g_host->menuState->whichMenu == multiplayerMenu);
    CHECK(g_joiner->menuState->whichMenu == multiplayerMenu);
    CHECK(hn->series.round == 1 && jn->series.round == 1);
    CHECK(hn->series.format == 3 && jn->series.format == 3);
    CHECK(netRoundLive(hn) && netRoundLive(jn));
    endCountdown();
    // round 1: the joiner tops out -> host 1-0
    topOut(g_joiner);
    CHECK(netWinsSelf(hn) == 1 && netWinsPeer(hn) == 0);
    CHECK(netWinsSelf(jn) == 0 && netWinsPeer(jn) == 1);
    CHECK(hn->series.phase == MATCH_ROUND_OVER && jn->series.phase == MATCH_ROUND_OVER);
    CHECK(!netRoundLive(hn) && !netRoundLive(jn));  // the survivor's board freezes too
    CHECK(scoreCardVisible(g_host) && scoreCardVisible(g_joiner));
    char score[16];
    scoreCardScore(jn, score, sizeof(score));
    CHECK(strcmp(score, "0 \u2013 1") == 0);
    // a second top-out report for the same round changes nothing
    netLocalTopOut(g_joiner);
    deliver();
    CHECK(netWinsSelf(hn) == 1 && netWinsPeer(hn) == 0);
    // the next round starts by itself after the score hold
    netTickSeries(g_joiner, SERIES_SCORE_HOLD + 0.1f);
    CHECK(jn->series.phase == MATCH_ROUND_OVER);  // only the host starts rounds
    netTickSeries(g_host, SERIES_SCORE_HOLD + 0.1f);
    deliver();
    CHECK(hn->series.round == 2 && jn->series.round == 2);
    CHECK(netRoundLive(hn) && netRoundLive(jn));
    CHECK(!g_joiner->dead && !g_host->dead);
    // a late KO for round 1 is ignored in round 2
    KoPayload late = { 1 };
    NetMessage koMsg = { MSG_KO, sizeof(late) };
    handleNetMessage(g_host, &koMsg, (char *)&late, sizeof(late));
    CHECK(hn->series.phase == MATCH_PLAYING);
    endCountdown();
    // round 2: the host tops out -> 1-1
    topOut(g_host);
    CHECK(netWinsSelf(hn) == 1 && netWinsPeer(hn) == 1);
    CHECK(netWinsSelf(jn) == 1 && netWinsPeer(jn) == 1);
    netTickSeries(g_host, SERIES_SCORE_HOLD + 0.1f);
    deliver();
    endCountdown();
    // round 3: the joiner tops out -> host takes the series 2-1
    topOut(g_joiner);
    CHECK(netWinsSelf(hn) == 2 && netWinsPeer(hn) == 1);
    CHECK(netWinsSelf(jn) == 1 && netWinsPeer(jn) == 2);
    CHECK(hn->series.phase == MATCH_SERIES_OVER && jn->series.phase == MATCH_SERIES_OVER);
    char title[48];
    scoreCardTitle(hn, title, sizeof(title));
    CHECK(strcmp(title, "VICTORY") == 0);
    scoreCardTitle(jn, title, sizeof(title));
    CHECK(strcmp(title, "DEFEAT") == 0);
    CHECK(g_loopSent[MSG_START] == 3);
    // no rematch clicks: both land in the lobby, still connected
    netTickSeries(g_host, SERIES_FINAL_HOLD + 0.1f);
    netTickSeries(g_joiner, SERIES_FINAL_HOLD + 0.1f);
    deliver();
    CHECK(g_host->menuState->whichMenu == lobbyMenu);
    CHECK(g_joiner->menuState->whichMenu == lobbyMenu);
    CHECK(hn->peerConnected && jn->peerConnected);
    CHECK(g_loopSent[MSG_START] == 3);
    // rematch from the lobby: a fresh series starts at round 1, 0-0
    loopToMatch(1);
    CHECK(hn->series.round == 1 && jn->series.round == 1);
    CHECK(netWinsSelf(hn) == 0 && netWinsPeer(jn) == 0);
    CHECK(jn->series.format == 1);
    endCountdown();
    topOut(g_host);
    CHECK(hn->series.phase == MATCH_SERIES_OVER && jn->series.phase == MATCH_SERIES_OVER);
    CHECK(netWinsSelf(jn) == 1);
    loopEnd();
}
void test_loopback_simultaneous_top_out_counts_once(void) {
    loopBegin();
    loopToMatch(3);
    endCountdown();
    g_host->dead = true;
    g_joiner->dead = true;
    netLocalTopOut(g_joiner);  // its KO is in flight...
    netLocalTopOut(g_host);    // ...when the host tops out too
    deliver();
    deliver();
    NetworkState *hn = g_host->networkState, *jn = g_joiner->networkState;
    CHECK(hn->series.wins[0] + hn->series.wins[1] == 1);
    CHECK(jn->series.wins[0] == hn->series.wins[0] && jn->series.wins[1] == hn->series.wins[1]);
    CHECK(netWinsSelf(jn) == 1);  // the host's own top-out was decided first
    loopEnd();
}
void test_loopback_new_round_resets_boards_and_garbage(void) {
    loopBegin();
    loopToMatch(3);
    endCountdown();
    GameState *j = g_joiner;
    j->linesToRecieve = 6;
    j->linesSent = 9;
    j->abilityCharge = 50.0f;
    j->cooldownS = 4.0f;
    getBlock(j->boards->leftBoard, 3, 20)->occupied = true;
    getBlock(j->boards->rightBoard, 4, 21)->occupied = true;
    topOut(g_joiner);
    netTickSeries(g_host, SERIES_SCORE_HOLD + 0.1f);
    deliver();
    CHECK(!j->dead);
    CHECK(j->linesToRecieve == 0 && j->linesSent == 0);
    CHECK(j->countdown == 3.0f);
    CHECK(!getBlock(j->boards->rightBoard, 4, 21)->occupied);
    CHECK(j->abilityCharge == 45.0f);  // F5: 90% of the charge carries into the next round
    CHECK(j->cooldownS == 4.0f);
    // the opponent's state from the previous round must not land as garbage
    StateUpdate stale;
    memset(&stale, 0, sizeof(stale));
    stale.tick = 99999;
    stale.round = 1;
    stale.linesSent = 7;
    NetMessage st = { MSG_STATE, sizeof(stale) };
    handleNetMessage(j, &st, (char *)&stale, sizeof(stale));
    CHECK(j->linesToRecieve == 0);
    stale.round = 2;
    stale.roundSeed = j->networkState->roundSeed;  // W-277: this round's packet
    handleNetMessage(j, &st, (char *)&stale, sizeof(stale));
    CHECK(j->linesToRecieve == 7);
    // a round-1 board snapshot is dropped too
    Snapshot snap;
    memset(&snap, 0, sizeof(snap));
    snap.round = 1;
    NetMessage sm = { MSG_SNAPSHOT, sizeof(snap) };
    handleNetMessage(j, &sm, (char *)&snap, sizeof(snap));
    CHECK(!getBlock(j->boards->rightBoard, 4, 21)->occupied);
    loopEnd();
}
void test_loopback_garbage_paused_between_rounds(void) {
    loopBegin();
    loopToMatch(3);
    endCountdown();
    topOut(g_host);
    StateUpdate s;
    memset(&s, 0, sizeof(s));
    s.tick = 5;
    s.round = 1;
    s.linesSent = 4;
    NetMessage st = { MSG_STATE, sizeof(s) };
    handleNetMessage(g_host, &st, (char *)&s, sizeof(s));
    CHECK(g_host->linesToRecieve == 0);  // round over: no garbage queues up
    loopEnd();
}
void test_format_sync_over_the_wire(void) {
    loopBegin();
    sendCharSelect(g_host);
    enterMpCharMenu(g_host->menuState);
    deliver();
    netPickFormat(g_joiner, 5);
    deliver();
    CHECK(g_host->networkState->series.format == 5);
    CHECK(g_joiner->networkState->series.format == 5);
    netPickFormat(g_host, 3);
    deliver();
    CHECK(g_joiner->networkState->series.format == 3);
    // a joiner arriving later gets the host's current pick with its hello
    g_joiner->networkState->series.format = 1;
    g_joiner->networkState->series.formatClock = 0;
    netOnPeerJoined(g_host);
    deliver();
    CHECK(g_joiner->networkState->series.format == 3);
    // locked once the match starts
    loopToMatch(3);
    netPickFormat(g_joiner, 5);
    deliver();
    CHECK(g_host->networkState->series.format == 3 && g_joiner->networkState->series.format == 3);
    loopEnd();
}
void test_leave_routing_joiner_leaves_mid_match(void) {
    loopBegin();
    loopToMatch(3);
    endCountdown();
    CHECK(netCancelDestination(true) == lobbyMenu);
    CHECK(netCancelDestination(false) == onlineMenu);
    netCancelMatch(g_joiner, true);
    CHECK(g_joiner->menuState->whichMenu == onlineMenu);
    CHECK(g_joiner->networkState->peer == NULL && !g_joiner->networkState->peerConnected);
    CHECK(g_joiner->menuState->toastTime == 0.0f);  // no toast for the one who left
    deliver();
    CHECK(g_host->menuState->whichMenu == lobbyMenu);
    CHECK(g_host->menuState->isHosting);
    CHECK(strcmp(g_host->networkState->lobbyCode, "ABCD") == 0);  // same code, waiting
    CHECK(!g_host->networkState->peerConnected);
    CHECK(g_host->networkState->clientUsername[0] == '\0');
    CHECK(g_host->networkState->series.phase == MATCH_IDLE);
    CHECK(strcmp(g_host->menuState->toast, "opponent left") == 0);
    CHECK(g_host->menuState->toastTime > 0.0f);
    loopEnd();
}
void test_leave_routing_host_leaves_mid_match(void) {
    loopBegin();
    loopToMatch(5);
    endCountdown();
    netCancelMatch(g_host, true);
    CHECK(g_host->menuState->whichMenu == lobbyMenu);
    CHECK(g_host->menuState->isHosting);
    CHECK(g_loopSent[MSG_LEAVE] == 1);
    deliver();
    CHECK(g_joiner->menuState->whichMenu == onlineMenu);
    CHECK(strcmp(g_joiner->menuState->toast, "opponent left") == 0);
    CHECK(g_joiner->networkState->series.phase == MATCH_IDLE);
    CHECK(g_joiner->networkState->hostUsername[0] == '\0');
    loopEnd();
}
void test_leave_routing_during_score_card_and_char_select(void) {
    loopBegin();
    // the joiner leaves character select
    sendCharSelect(g_host);
    enterMpCharMenu(g_host->menuState);
    deliver();
    netCancelMatch(g_joiner, true);
    deliver();
    CHECK(g_host->menuState->whichMenu == lobbyMenu);
    CHECK(g_joiner->menuState->whichMenu == onlineMenu);
    loopEnd();
    // the connection drops while the score card is up
    loopBegin();
    loopToMatch(3);
    endCountdown();
    topOut(g_joiner);
    CHECK(g_host->networkState->series.phase == MATCH_ROUND_OVER);
    handlePeerLeft(g_host);
    handlePeerLeft(g_joiner);
    CHECK(g_host->menuState->whichMenu == lobbyMenu);
    CHECK(g_joiner->menuState->whichMenu == onlineMenu);
    CHECK(g_host->networkState->series.phase == MATCH_IDLE);
    CHECK(g_joiner->networkState->series.phase == MATCH_IDLE);
    // the cancelled series never sends its next round
    int starts = g_loopSent[MSG_START];
    netTickSeries(g_host, 10.0f);
    CHECK(g_loopSent[MSG_START] == starts);
    loopEnd();
}
void test_leave_routing_lobby(void) {
    loopBegin();
    // a peer leaving the host's lobby: the host keeps hosting
    handlePeerLeft(g_host);
    CHECK(g_host->menuState->whichMenu == lobbyMenu);
    CHECK(!g_host->networkState->peerConnected);
    CHECK(strcmp(g_host->menuState->toast, "opponent left") == 0);
    // the host leaving its lobby stops hosting; the joiner goes back online
    g_host->networkState->peerConnected = true;
    netLeaveLobby(g_host);
    CHECK(g_host->menuState->whichMenu == onlineMenu);
    CHECK(!g_host->menuState->isHosting);
    CHECK(g_host->networkState->lobbyCode[0] == '\0');
    deliver();
    CHECK(g_joiner->menuState->whichMenu == onlineMenu);
    CHECK(strcmp(g_joiner->menuState->toast, "opponent left") == 0);
    loopEnd();
}
// W-230: Blank has its own id (3), so a pick of Blank is never mistaken for "no
// pick yet" (0); it travels as one byte, both sides see it, and the round that
// starts applies Blank's stats. Ids no character owns are still refused.
void test_loopback_blank_pick_round_trips(void) {
    loopBegin();
    sendCharSelect(g_host);
    enterMpCharMenu(g_host->menuState);
    deliver();
    MpCharMenu *hm = g_host->menuState->mpCharMenu, *jm = g_joiner->menuState->mpCharMenu;
    CHECK(hm->charCount == 3 && hm->chars[2].characterId == CHARACTER_BLANK);
    CHECK(hm->selfChar == 0 && jm->peerChar == 0);
    hm->selfChar = CHARACTER_BLANK;
    sendCharPick(g_host, CHARACTER_BLANK);
    deliver();
    CHECK(jm->peerChar == CHARACTER_BLANK && jm->peerChar != 0);
    jm->selfChar = CHARACTER_BLANK;
    sendCharPick(g_joiner, CHARACTER_BLANK);
    deliver();
    CHECK(hm->peerChar == CHARACTER_BLANK);
    // an id nobody owns is dropped, the last valid pick stays
    sendCharPick(g_joiner, 4);
    deliver();
    CHECK(hm->peerChar == CHARACTER_BLANK);
    hm->selfReady = true;
    sendReady(g_host);
    jm->selfReady = true;
    sendReady(g_joiner);
    deliver();
    deliver();
    CHECK(g_host->menuState->whichMenu == multiplayerMenu);
    for (int side = 0; side < 2; side++) {
        GameState *gs = side == 0 ? g_host : g_joiner;
        CHECK(gs->characterId == CHARACTER_BLANK);
        CHECK(gs->staminaMax == BLANK_STAMINA_MAX && gs->staminaRegen == BLANK_STAMINA_REGEN);
        CHECK(!gs->doubleTBag);
    }
    loopEnd();
}
void test_msg_start_rejects_short_and_joiner_only(void) {
    GameState *gs = createGameState();
    gs->menuState->mpCharMenu->selfChar = CHARACTER_LISA;
    StartPayload p = { { 9, 0, 0, 0 }, 3, 1 };
    NetMessage msg = { MSG_START, sizeof(p) };
    gs->networkState->player = server;
    handleNetMessage(gs, &msg, (char *)&p, sizeof(p));
    CHECK(gs->menuState->whichMenu != multiplayerMenu);  // the host never takes a START
    gs->networkState->player = client;
    handleNetMessage(gs, &msg, (char *)&p, sizeof(p) - 1);
    CHECK(gs->menuState->whichMenu != multiplayerMenu);
    handleNetMessage(gs, &msg, (char *)&p, sizeof(p));
    CHECK(gs->menuState->whichMenu == multiplayerMenu);
    CHECK(gs->networkState->series.format == 3 && gs->networkState->series.round == 1);
    CHECK(gs->characterId == CHARACTER_LISA);
    CHECK(gs->doubleTBag);  // Lisa's 8-bag rule applies online too
    freeGameState(gs);
}
void test_score_card_text(void) {
    NetworkState *n = createNetworkState();
    n->player = client;
    seriesBegin(&n->series, 5);
    seriesStartRound(&n->series, 4);
    n->series.wins[SERIES_SIDE_HOST] = 2;
    n->series.wins[SERIES_SIDE_CLIENT] = 1;
    n->series.phase = MATCH_ROUND_OVER;
    char buf[48];
    scoreCardScore(n, buf, sizeof(buf));
    CHECK(strcmp(buf, "1 \u2013 2") == 0);  // own score first
    scoreCardTitle(n, buf, sizeof(buf));
    CHECK(strcmp(buf, "ROUND 4 \u00B7 BEST OF 5") == 0);
    Color self = scoreCardDigitColor(n, true), peer = scoreCardDigitColor(n, false);
    CHECK(peer.r == THEME_GOLD.r && peer.g == THEME_GOLD.g && peer.b == THEME_GOLD.b);  // the leader is gold
    CHECK(!(self.r == THEME_GOLD.r && self.g == THEME_GOLD.g));
    n->series.phaseTime = SERIES_SCORE_HOLD - 1.8f;
    scoreCardFooter(n, buf, sizeof(buf));
    CHECK(strcmp(buf, "next round in 2") == 0);
    n->series.wins[SERIES_SIDE_CLIENT] = 2;
    Color level = scoreCardDigitColor(n, true);
    CHECK(level.r == THEME_CREAM.r && level.b == THEME_CREAM.b);
    seriesBegin(&n->series, 1);
    seriesStartRound(&n->series, 1);
    seriesRoundOver(&n->series, 1, SERIES_SIDE_CLIENT);
    scoreCardScore(n, buf, sizeof(buf));
    CHECK(strcmp(buf, "1 \u2013 0") == 0);  // a single game shows its card too
    scoreCardTitle(n, buf, sizeof(buf));
    CHECK(strcmp(buf, "VICTORY") == 0);
    Rectangle r = scoreCardRect();
    CHECK(r.x >= 0 && r.x + r.width <= 1600 && r.y >= 0 && r.y + r.height <= 900);
    CHECK(r.x + r.width / 2 == 800 && r.y + r.height / 2 == 450);
    freeNetworkState(n);
}
void test_guest_names_differ_without_seeding(void) {
    // two browsers start with the same unseeded rand(): their guests must still differ
    AccountState *a = createAccountState();
    AccountState *b = createAccountState();
    srand(1);
    accountLoginGuest(a);
    srand(1);
    int next = rand();
    srand(1);
    accountLoginGuest(b);
    CHECK(rand() == next);  // guest login never touches the game rand()
    CHECK(strcmp(a->session.guestName, b->session.guestName) != 0 ||
          strcmp(a->session.userId, b->session.userId) != 0);
    CHECK(strcmp(a->session.userId, b->session.userId) != 0);
    CHECK(strncmp(a->session.guestName, "Guest-", 6) == 0);
    freeAccountState(a);
    freeAccountState(b);
}

// W-208: a hello lost on a fresh WebRTC join comes back on its own.
static int g_dropHellos;
static void lossyHook(NetworkState *from, uint8_t type, const void *payload, size_t len) {
    if (type == MSG_HELLO && g_dropHellos > 0) { g_dropHellos--; return; }
    loopHook(from, type, payload, len);
}
void test_lost_hello_is_retried_until_answered(void) {
    loopBegin();
    netSetSendHook(lossyHook);
    g_host->networkState->clientUsername[0] = '\0';
    g_joiner->networkState->hostUsername[0] = '\0';
    // the host's hello gets through; the joiner's own hello and its first answer are lost
    netOnPeerJoined(g_host);
    g_dropHellos = 1;
    netOnPeerJoined(g_joiner);
    g_dropHellos = 1;
    deliver();
    CHECK(strcmp(g_joiner->networkState->hostUsername, "hosty") == 0);
    CHECK(g_host->networkState->clientUsername[0] == '\0');
    CHECK(g_joiner->networkState->peerHelloSeen);
    CHECK(!g_host->networkState->peerHelloSeen);
    // the joiner has what it needs and stays quiet; the host asks again after a second
    int before = g_loopSent[MSG_HELLO];
    for (int i = 0; i < NET_HELLO_RETRY_TICKS - 1; i++) {
        g_host->networkState->tick++;
        g_joiner->networkState->tick++;
        netHelloTick(g_host);
        netHelloTick(g_joiner);
    }
    CHECK(g_loopSent[MSG_HELLO] == before);
    g_host->networkState->tick++;
    netHelloTick(g_host);
    CHECK(g_loopSent[MSG_HELLO] == before + 1);
    deliver();  // the joiner hears needReply and answers once
    CHECK(g_loopSent[MSG_HELLO] == before + 2);
    deliver();
    CHECK(strcmp(g_host->networkState->clientUsername, "joiny") == 0);
    CHECK(g_host->networkState->peerHelloSeen);
    // both satisfied: nothing more goes out
    for (int i = 0; i < NET_HELLO_RETRY_TICKS * 3; i++) {
        g_host->networkState->tick++;
        g_joiner->networkState->tick++;
        netHelloTick(g_host);
        netHelloTick(g_joiner);
    }
    deliver();
    CHECK(g_loopSent[MSG_HELLO] == before + 2);
    CHECK(g_loopCount == 0);
    loopEnd();
}
void test_lost_hello_is_answered_at_once(void) {
    loopBegin();
    netSetSendHook(lossyHook);
    g_host->networkState->clientUsername[0] = '\0';
    netOnPeerJoined(g_host);
    g_dropHellos = 1;
    netOnPeerJoined(g_joiner);
    deliver();  // the host's hello asks for a reply, the joiner answers it
    deliver();
    CHECK(strcmp(g_host->networkState->clientUsername, "joiny") == 0);
    CHECK(g_host->networkState->peerHelloSeen && g_joiner->networkState->peerHelloSeen);
    CHECK(g_loopCount == 0);
    loopEnd();
}
// W-260: the forfeit reason rides on KO / ROUND_END as one appended byte.
void test_net_forfeit_payload_encode_decode(void) {
    uint8_t wire[16];
    KoPayload ko;
    CHECK(netEncodeKo(3, ROUND_REASON_FORFEIT, wire, sizeof(wire)) == 2);
    CHECK(netDecodeKo(wire, 2, &ko) && ko.round == 3 && ko.reason == ROUND_REASON_FORFEIT);
    CHECK(netEncodeKo(3, ROUND_REASON_FORFEIT, wire, 1) == 0);  // no room
    // an old 1-byte KO is a plain top-out
    uint8_t old = 2;
    CHECK(netDecodeKo(&old, 1, &ko) && ko.round == 2 && ko.reason == ROUND_REASON_TOPOUT);
    CHECK(!netDecodeKo(wire, 0, &ko));
    CHECK(!netDecodeKo(NULL, 2, &ko));
    RoundEndPayload in = { 2, SERIES_SIDE_CLIENT, 1, 1, 3, ROUND_REASON_FORFEIT }, out;
    CHECK(netEncodeRoundEnd(&in, wire, sizeof(wire)) == 6);
    CHECK(netDecodeRoundEnd(wire, 6, &out));
    CHECK(out.round == 2 && out.winner == SERIES_SIDE_CLIENT && out.hostWins == 1 && out.clientWins == 1 &&
          out.format == 3 && out.reason == ROUND_REASON_FORFEIT);
    // an old 5-byte ROUND_END decodes as a top-out; shorter is rejected
    CHECK(netDecodeRoundEnd(wire, 5, &out) && out.reason == ROUND_REASON_TOPOUT && out.format == 3);
    CHECK(!netDecodeRoundEnd(wire, 4, &out));
    CHECK(netEncodeRoundEnd(&in, wire, 5) == 0);
    // the old fixed-size checks still pass for the new layouts (old peers read the prefix)
    CHECK(sizeof(KoPayload) >= KO_PAYLOAD_MIN && sizeof(RoundEndPayload) >= ROUND_END_PAYLOAD_MIN);
}
static int applyHoldFor(GameState *gs, float seconds) {
    int triggers = 0;
    for (int i = 0; i < (int)(seconds * 60.0f + 0.5f); i++)
        if (holdActionApply(gs, true, 1.0f / 60.0f) == HOLD_EVENT_TRIGGER) triggers++;
    holdActionApply(gs, false, 1.0f / 60.0f);
    return triggers;
}
void test_loopback_hold_forfeit_counts_for_the_opponent(void) {
    loopBegin();
    loopToMatch(3);
    endCountdown();
    NetworkState *hn = g_host->networkState, *jn = g_joiner->networkState;
    CHECK(holdActionCurrentOutcome(g_joiner) == HOLD_OUTCOME_FORFEIT_ONLINE);
    // a short hold changes nothing
    CHECK(applyHoldFor(g_joiner, 1.0f) == 0);
    deliver();
    CHECK(netRoundLive(hn) && netRoundLive(jn) && !g_joiner->dead);
    // round 1: the joiner holds R for 2 s -> KO(forfeit) -> host 1-0
    int koBefore = g_loopSent[MSG_KO];
    CHECK(applyHoldFor(g_joiner, 2.05f) == 1);
    CHECK(g_joiner->dead);
    CHECK(g_loopSent[MSG_KO] == koBefore + 1);
    deliver();
    deliver();
    CHECK(netWinsSelf(hn) == 1 && netWinsPeer(hn) == 0);
    CHECK(netWinsSelf(jn) == 0 && netWinsPeer(jn) == 1);
    CHECK(hn->series.phase == MATCH_ROUND_OVER && jn->series.phase == MATCH_ROUND_OVER);
    CHECK(hn->lastRoundReason == ROUND_REASON_FORFEIT && jn->lastRoundReason == ROUND_REASON_FORFEIT);
    CHECK(strcmp(scoreCardForfeitNote(hn), "opponent forfeited") == 0);
    CHECK(strcmp(scoreCardForfeitNote(jn), "you forfeited") == 0);
    char buf[64];
    hn->series.phaseTime = SERIES_SCORE_HOLD - 1.8f;
    scoreCardFooter(hn, buf, sizeof(buf));
    CHECK(strcmp(buf, "opponent forfeited  \u00B7  next round in 2") == 0);
    // no forfeit outside a live round; a second report for the round is ignored
    CHECK(!holdActionEnabled(g_joiner) && !holdActionEnabled(g_host));
    CHECK(!netForfeit(g_joiner));
    CHECK(applyHoldFor(g_host, 3.0f) == 0);
    CHECK(netWinsSelf(hn) == 1 && netWinsPeer(hn) == 0);
    // the next round starts by itself as after a top-out, reason cleared
    netTickSeries(g_host, SERIES_SCORE_HOLD + 0.1f);
    deliver();
    CHECK(hn->series.round == 2 && jn->series.round == 2);
    CHECK(netRoundLive(hn) && netRoundLive(jn));
    CHECK(!jn->localForfeit && jn->lastRoundReason == ROUND_REASON_TOPOUT && scoreCardForfeitNote(jn) == NULL);
    endCountdown();
    // round 2: the host forfeits -> ROUND_END(forfeit) -> 1-1 on both
    CHECK(applyHoldFor(g_host, 2.05f) == 1);
    deliver();
    deliver();
    CHECK(netWinsSelf(hn) == 1 && netWinsPeer(hn) == 1);
    CHECK(netWinsSelf(jn) == 1 && netWinsPeer(jn) == 1);
    CHECK(strcmp(scoreCardForfeitNote(jn), "opponent forfeited") == 0);
    CHECK(strcmp(scoreCardForfeitNote(hn), "you forfeited") == 0);
    // round 3: a normal top-out carries no forfeit note
    netTickSeries(g_host, SERIES_SCORE_HOLD + 0.1f);
    deliver();
    endCountdown();
    topOut(g_joiner);
    CHECK(hn->series.phase == MATCH_SERIES_OVER && jn->series.phase == MATCH_SERIES_OVER);
    CHECK(scoreCardForfeitNote(hn) == NULL && scoreCardForfeitNote(jn) == NULL);
    loopEnd();
}
// A pre-W-260 joiner's 1-byte KO still ends the round for the host.
void test_loopback_old_peer_ko_still_counts(void) {
    loopBegin();
    loopToMatch(1);
    endCountdown();
    uint8_t oldKo = g_host->networkState->series.round;
    NetMessage msg = { MSG_KO, 1 };
    handleNetMessage(g_host, &msg, (char *)&oldKo, 1);
    CHECK(netWinsSelf(g_host->networkState) == 1);
    CHECK(g_host->networkState->lastRoundReason == ROUND_REASON_TOPOUT);
    // and an old 5-byte ROUND_END (no reason byte) is applied by the joiner
    g_loopCount = 0;
    uint8_t oldEnd[5] = { oldKo, SERIES_SIDE_HOST, 1, 0, 1 };
    NetMessage endMsg = { MSG_ROUND_END, 5 };
    handleNetMessage(g_joiner, &endMsg, (char *)oldEnd, 5);
    CHECK(netWinsPeer(g_joiner->networkState) == 1);
    CHECK(g_joiner->networkState->lastRoundReason == ROUND_REASON_TOPOUT);
    loopEnd();
}
