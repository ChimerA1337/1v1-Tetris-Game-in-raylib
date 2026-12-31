// W-320..W-322: the lobby room-code chip, the chat (lobby panel, match column,
// MSG_CHAT) and the offline cheat commands.
#include "test.h"
#include "net/chat.h"
#include "net/network.h"
#include "model/cheats.h"
#include "model/gameState.h"
#include "model/tetorisuLogic.h"
#include "model/replay.h"
#include "model/bot.h"
#include "model/board.h"
#include "model/abilities.h"
#include "view/chatView.h"
#include "view/menu.h"
#include "view/layout.h"
#include "view/preview.h"
#include "view/block.h"
#include "controller/autopilot.h"
#include "controller/input.h"
#include "shared/characters.h"
#include "shared/settings.h"
#include "shared/definitions.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int g_chatSent[32];
static uint8_t g_lastChat[256];
static size_t g_lastChatLen;
static NetworkState *g_lastFrom;
static void chatHook(NetworkState *from, uint8_t type, const void *payload, size_t len) {
    if (type < 32) g_chatSent[type]++;
    if (type == MSG_CHAT && len <= sizeof(g_lastChat)) {
        memcpy(g_lastChat, payload, len);
        g_lastChatLen = len;
        g_lastFrom = from;
    }
}
static void hookBegin(void) {
    memset(g_chatSent, 0, sizeof(g_chatSent));
    g_lastChatLen = 0;
    netSetSendHook(chatHook);
}
static GameState *onlineSide(Player role) {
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
static int countKind(const GameState *gs, ChatKind k) {
    int n = 0;
    for (int i = 0; i < chatLineCount(gs->chat); i++)
        if (chatLineAt(gs->chat, i)->kind == k) n++;
    return n;
}

// ---------- parser ----------
void test_cheat_parser_valid_and_invalid(void) {
    CheatCmd c;
    char err[96];
    CHECK(cheatParse("/help", &c, err, sizeof(err)) && c.id == CHEAT_HELP);
    CHECK(cheatParse("/send 4", &c, err, sizeof(err)) && c.id == CHEAT_SEND && c.n == 4);
    CHECK(cheatParse("/SEND 40", &c, err, sizeof(err)) && c.n == 40);       // case-insensitive
    CHECK(cheatParse("  /send   3  ", &c, err, sizeof(err)) == false);        // must start with '/'
    CHECK(cheatParse("/send   3  ", &c, err, sizeof(err)) && c.n == 3);      // spaces between words
    CHECK(!cheatParse("/send", &c, err, sizeof(err)) && strstr(err, "usage: /send") != NULL);
    CHECK(!cheatParse("/send 0", &c, err, sizeof(err)));
    CHECK(!cheatParse("/send 41", &c, err, sizeof(err)));
    CHECK(!cheatParse("/send -2", &c, err, sizeof(err)));
    CHECK(!cheatParse("/send 3x", &c, err, sizeof(err)));
    CHECK(!cheatParse("/send abc", &c, err, sizeof(err)));
    CHECK(!cheatParse("/send 3 4", &c, err, sizeof(err)));
    CHECK(cheatParse("/garbage 7", &c, err, sizeof(err)) && c.id == CHEAT_GARBAGE && c.n == 7);
    CHECK(!cheatParse("/garbage 99", &c, err, sizeof(err)) && strstr(err, "/garbage") != NULL);
    CHECK(cheatParse("/give 10", &c, err, sizeof(err)) && c.id == CHEAT_GIVE && c.n == 10);
    CHECK(cheatParse("/give 10 charge", &c, err, sizeof(err)) && c.id == CHEAT_GIVE && c.n == 10);
    CHECK(cheatParse("/give 1000 CHARGE", &c, err, sizeof(err)) && c.n == 1000);
    CHECK(!cheatParse("/give 10 gold", &c, err, sizeof(err)));
    CHECK(!cheatParse("/give 1001", &c, err, sizeof(err)));
    CHECK(!cheatParse("/give", &c, err, sizeof(err)));
    CHECK(cheatParse("/stamina full", &c, err, sizeof(err)) && c.id == CHEAT_STAMINA);
    CHECK(!cheatParse("/stamina", &c, err, sizeof(err)));
    CHECK(!cheatParse("/stamina half", &c, err, sizeof(err)));
    CHECK(cheatParse("/nostamina", &c, err, sizeof(err)) && c.id == CHEAT_NOSTAMINA);
    CHECK(!cheatParse("/nostamina on", &c, err, sizeof(err)));
    CHECK(cheatParse("/godmode", &c, err, sizeof(err)) && c.id == CHEAT_GODMODE);
    CHECK(cheatParse("/clear", &c, err, sizeof(err)) && c.id == CHEAT_CLEAR);
    CHECK(!cheatParse("/clear all", &c, err, sizeof(err)));
    CHECK(cheatParse("/zen", &c, err, sizeof(err)) && c.id == CHEAT_ZEN);
    CHECK(cheatParse("/piece T", &c, err, sizeof(err)) && c.id == CHEAT_PIECE && c.piece == T_MINO);
    CHECK(cheatParse("/piece i", &c, err, sizeof(err)) && c.piece == I_MINO);
    CHECK(cheatParse("/piece z", &c, err, sizeof(err)) && c.piece == Z_MINO);
    CHECK(!cheatParse("/piece X", &c, err, sizeof(err)));
    CHECK(!cheatParse("/piece TT", &c, err, sizeof(err)));
    CHECK(!cheatParse("/piece", &c, err, sizeof(err)));
    CHECK(cheatParse("/cd reset", &c, err, sizeof(err)) && c.id == CHEAT_CD_RESET);
    CHECK(!cheatParse("/cd", &c, err, sizeof(err)) && strstr(err, "/cd reset") != NULL);
    CHECK(cheatParse("/bot pause", &c, err, sizeof(err)) && c.id == CHEAT_BOT_PAUSE);
    CHECK(cheatParse("/bot resume", &c, err, sizeof(err)) && c.id == CHEAT_BOT_RESUME);
    CHECK(!cheatParse("/bot", &c, err, sizeof(err)));
    CHECK(!cheatParse("/bot stop", &c, err, sizeof(err)));
    CHECK(cheatParse("/speed 2.5", &c, err, sizeof(err)) && c.id == CHEAT_SPEED && c.x > 2.49f && c.x < 2.51f);
    CHECK(cheatParse("/speed 10", &c, err, sizeof(err)));
    CHECK(!cheatParse("/speed 0", &c, err, sizeof(err)));
    CHECK(!cheatParse("/speed 11", &c, err, sizeof(err)));
    CHECK(!cheatParse("/speed fast", &c, err, sizeof(err)));
    CHECK(!cheatParse("/speed nan", &c, err, sizeof(err)));
    CHECK(!cheatParse("/teleport", &c, err, sizeof(err)) && strstr(err, "unknown command /teleport") != NULL);
    CHECK(!cheatParse("/", &c, err, sizeof(err)));
    CHECK(!cheatParse("/send 1 2 3 4 5", &c, err, sizeof(err)));
    CHECK(!cheatParse("/aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa", &c, err, sizeof(err)));
    CHECK(!cheatParse("hello", &c, err, sizeof(err)));
    CHECK(!cheatParse(NULL, &c, err, sizeof(err)));
}
// Online every command is refused before it is parsed, and nothing is sent.
void test_cheats_rejected_online(void) {
    hookBegin();
    GameState *gs = onlineSide(server);
    char reply[128];
    int lines = gs->linesToRecieve;
    CHECK(cheatRun(gs, "/garbage 5", true, reply, sizeof(reply)) == CHEAT_REJECTED_ONLINE);
    CHECK(strcmp(reply, CHEAT_ONLINE_MESSAGE) == 0);
    CHECK(gs->linesToRecieve == lines && !gs->cheats.used);
    CHECK(cheatRun(gs, "hello", true, reply, sizeof(reply)) == CHEAT_NOT_COMMAND);
    // through the chat: lobby, character select and the match are all online
    WhichMenu screens[3] = { lobbyMenu, mpCharMenu, multiplayerMenu };
    for (int i = 0; i < 3; i++) {
        gs->menuState->whichMenu = screens[i];
        CHECK(chatOnlineContext(gs));
        int before = chatLineCount(gs->chat);
        CHECK(chatSubmit(gs, "/give 50", 100.0 + i) == CHAT_SUBMIT_REJECTED);
        CHECK(chatSubmit(gs, "/help", 100.0 + i) == CHAT_SUBMIT_REJECTED);
        CHECK(chatLineCount(gs->chat) == before + 2);
        const ChatLine *l = chatLineAt(gs->chat, 0);
        CHECK(l->kind == CHAT_KIND_ERROR && strcmp(l->text, "commands are disabled in multiplayer") == 0);
    }
    CHECK(gs->abilityCharge == 0 && !gs->cheats.used);
    CHECK(g_chatSent[MSG_CHAT] == 0);  // a command never goes on the wire
    // a connected peer alone makes it online too (whatever screen)
    gs->menuState->whichMenu = gamingMenu;
    CHECK(chatOnlineContext(gs));
    CHECK(chatSubmit(gs, "/garbage 2", 200.0) == CHAT_SUBMIT_REJECTED);
    gs->networkState->peerConnected = false;
    CHECK(!chatOnlineContext(gs));
    netSetSendHook(NULL);
    freeGameState(gs);
}

// ---------- effects ----------
static GameState *offlineVsBot(int character) {
    GameState *gs = createGameState();
    gs->characterId = character;
    startVsAiGame(gs);
    gs->countdown = 0;
    gs->botState->countdown = 0;
    gs->menuState->whichMenu = gamingMenu;
    return gs;
}
static int run(GameState *gs, const char *line, char *reply, size_t cap) {
    return (int)cheatRun(gs, line, false, reply, cap);
}
void test_cheat_effects(void) {
    char reply[320];
    GameState *gs = offlineVsBot(CHARACTER_LISA);
    GameState *bot = gs->botState;
    // /help lists the commands and is not itself a cheat
    CHECK(run(gs, "/help", reply, sizeof(reply)) == CHEAT_OK);
    CHECK(strstr(reply, "/send N") && strstr(reply, "/garbage N") && strstr(reply, "/give N") &&
          strstr(reply, "/piece") && strstr(reply, "/speed X") && strstr(reply, "/godmode"));
    CHECK(!gs->cheats.used);
    // /send: lines into the bot's queue, as an attack would
    int botIn = bot->linesToRecieve;
    CHECK(run(gs, "/send 4", reply, sizeof(reply)) == CHEAT_OK);
    CHECK(bot->linesToRecieve == botIn + 4 && strstr(reply, "4 lines") != NULL);
    CHECK(gs->cheats.used);
    CHECK(gs->linesSent == 0);  // not counted as the player's attack
    // /garbage: our own queue
    CHECK(run(gs, "/garbage 3", reply, sizeof(reply)) == CHEAT_OK && gs->linesToRecieve == 3);
    // /give: clamped to the max charge
    gs->abilityCharge = 10;
    CHECK(run(gs, "/give 20", reply, sizeof(reply)) == CHEAT_OK && gs->abilityCharge == 30);
    CHECK(run(gs, "/give 500 charge", reply, sizeof(reply)) == CHEAT_OK && gs->abilityCharge == ABILITY_CHARGE_MAX);
    CHECK(strstr(reply, "max") != NULL);
    // /stamina full and /nostamina
    gs->stamina = 0;
    CHECK(run(gs, "/stamina full", reply, sizeof(reply)) == CHEAT_OK && gs->stamina == gs->staminaMax);
    CHECK(run(gs, "/nostamina", reply, sizeof(reply)) == CHEAT_OK && gs->cheats.noStamina);
    gs->stamina = 0;
    cheatTick(gs);
    CHECK(gs->stamina == gs->staminaMax);
    CHECK(run(gs, "/nostamina", reply, sizeof(reply)) == CHEAT_OK && !gs->cheats.noStamina);
    gs->stamina = 0;
    cheatTick(gs);
    CHECK(gs->stamina == 0);
    // /clear empties the board, the falling piece stays
    Board *b = gs->boards->leftBoard;
    for (int x = 0; x < b->xBlocks - 1; x++) getBlock(b, x, b->yBlocks - 1)->occupied = true;
    int type = gs->mino->minoType;
    CHECK(run(gs, "/clear", reply, sizeof(reply)) == CHEAT_OK);
    int cells = 0;
    for (int y = 0; y < b->yBlocks; y++)
        for (int x = 0; x < b->xBlocks; x++) cells += getBlock(b, x, y)->occupied;
    CHECK(cells == 0 && gs->mino != NULL && (int)gs->mino->minoType == type);
    // /godmode: a top-out wipes the board instead of ending the game
    CHECK(run(gs, "/godmode", reply, sizeof(reply)) == CHEAT_OK && gs->cheats.godmode);
    getBlock(b, 3, 2)->occupied = true;
    gs->dead = true;
    cheatTick(gs);
    CHECK(!gs->dead && !getBlock(b, 3, 2)->occupied && matchLive(gs));
    // a hold-R forfeit is still a forfeit under /godmode
    gs->holdAction.ticks = 0;
    holdActionApply(gs, true, 2.5f);
    CHECK(gs->dead && !gs->cheats.godmode);
    cheatTick(gs);
    CHECK(gs->dead);
    gs->dead = false;
    // /cd reset
    gs->cooldownA = 5; gs->cooldownS = 6; gs->cooldownD = 7; gs->undo.charges = 2;
    CHECK(run(gs, "/cd reset", reply, sizeof(reply)) == CHEAT_OK);
    CHECK(gs->cooldownA == 0 && gs->cooldownS == 0 && gs->cooldownD == 0 && undoCharges(gs) == UNDO_CHARGES);
    CHECK(strstr(reply, "undo") != NULL);
    // /zen is Jiawei's
    CHECK(run(gs, "/zen", reply, sizeof(reply)) == CHEAT_ERROR && strstr(reply, "Jiawei") != NULL);
    // /bot pause | resume
    CHECK(run(gs, "/bot pause", reply, sizeof(reply)) == CHEAT_OK && gs->cheats.botPaused);
    CHECK(run(gs, "/bot resume", reply, sizeof(reply)) == CHEAT_OK && !gs->cheats.botPaused);
    // /speed: the bot's pace (stamina off), undone by the next game
    float pps = bot->botWeights.pps;
    int ign = bot->botWeights.ignoreStamina;
    CHECK(run(gs, "/speed 5", reply, sizeof(reply)) == CHEAT_OK);
    CHECK(bot->botWeights.pps == 5.0f && bot->botWeights.ignoreStamina == 1);
    CHECK(run(gs, "/speed 2", reply, sizeof(reply)) == CHEAT_OK && bot->botWeights.pps == 2.0f);
    // replays: a cheated game is not replayable, so it is not saved
    CHECK(!replaySave(gs, "/tmp/tetorisu_test_cheat_replay.txt"));
    char dump[256];
    replayDump(gs, dump, sizeof(dump));
    CHECK(strstr(dump, "cheats=1") != NULL);
    // a rematch (resetGame) is a clean game again
    resetGame(gs);
    CHECK(!gs->cheats.used && !gs->cheats.godmode && !gs->cheats.botPaused && !gs->cheats.noStamina);
    CHECK(bot->botWeights.pps == pps && bot->botWeights.ignoreStamina == ign);
    CHECK(replaySave(gs, "/tmp/tetorisu_test_cheat_replay.txt"));
    remove("/tmp/tetorisu_test_cheat_replay.txt");
    // errors do not mark the game
    CHECK(run(gs, "/send 99", reply, sizeof(reply)) == CHEAT_ERROR && !gs->cheats.used);
    CHECK(run(gs, "/bogus", reply, sizeof(reply)) == CHEAT_ERROR && !gs->cheats.used);
    stopVsAiGame(gs);
    // solo: /send has no target (use /garbage); the bot commands too
    CHECK(gs->botState == NULL);
    CHECK(run(gs, "/send 2", reply, sizeof(reply)) == CHEAT_ERROR && strstr(reply, "/garbage") != NULL);
    CHECK(gs->linesToRecieve == 0 && !gs->cheats.used);
    CHECK(run(gs, "/bot pause", reply, sizeof(reply)) == CHEAT_ERROR);
    CHECK(run(gs, "/speed 3", reply, sizeof(reply)) == CHEAT_ERROR);
    CHECK(run(gs, "/garbage 2", reply, sizeof(reply)) == CHEAT_OK && gs->linesToRecieve == 2);
    freeGameState(gs);
}
// /piece swaps inside the bag: the next piece changes, the bag keeps its seven.
void test_cheat_piece_keeps_the_bag(void) {
    char reply[128];
    GameState *gs = createGameState();
    gs->menuState->whichMenu = gamingMenu;
    resetGameSeeded(gs, 1234u);
    for (int p = I_MINO; p <= Z_MINO; p++) {
        for (int k = 0; k < 9; k++) {  // across bag boundaries
            char cmd[16];
            snprintf(cmd, sizeof(cmd), "/piece %c", "?IOTLJSZ"[p]);
            CHECK(run(gs, cmd, reply, sizeof(reply)) == CHEAT_OK);
            CHECK(peekBag(gs->bags, 0) == p - 1);
            CHECK(gs->previewCol->previews[0].minoType == (MinoType)(p - 1));
            // the bag after the next one is untouched: still one of each
            bool nextInBag1 = false;
            for (int i = 0; i < gs->bags->size; i++) nextInBag1 |= gs->bags->bag1[i] != 0;
            if (nextInBag1 && gs->bags->size == BAG_SIZE) {
                int count[8] = { 0 };
                for (int i = 0; i < BAG_SIZE; i++) count[gs->bags->bag2[i]]++;
                for (int t = 1; t <= 7; t++) CHECK(count[t] == 1);
            }
            spawnMino(gs);  // deal it
            CHECK(gs->mino != NULL && (int)gs->mino->minoType == p - 1);
            if (gs->dead) resetGameSeeded(gs, 99u + (unsigned)k);
        }
    }
    freeGameState(gs);
}
void test_cheat_zen_for_jiawei(void) {
    char reply[128];
    GameState *gs = offlineVsBot(CHARACTER_JIAWEI);
    gs->abilityCharge = 5;
    gs->cooldownD = 3;
    int ability3 = gs->settings->Ability3;
    gs->settings->Ability3 = KEY_E;   // W-460: the reply names the bound key
    CHECK(run(gs, "/zen", reply, sizeof(reply)) == CHEAT_OK);
    CHECK(strstr(reply, "press E") != NULL);
    gs->settings->Ability3 = ability3;
    CHECK(gs->abilityCharge >= ZEN_COST && gs->cooldownD == 0);
    CHECK(tryZen(gs) && gs->zoneActive);
    CHECK(run(gs, "/zen", reply, sizeof(reply)) == CHEAT_ERROR);  // already in Zen
    freeGameState(gs);
}

// ---------- chat wire, sanitising, rate limits ----------
void test_chat_wire_sanitize_and_rate_limit(void) {
    char out[CHAT_MAX_LEN + 1];
    uint8_t buf[256];
    size_t n = netEncodeChat("good luck!", buf, sizeof(buf));
    CHECK(n == 11 && buf[0] == 10);
    CHECK(netDecodeChat(buf, n, out, sizeof(out)) && strcmp(out, "good luck!") == 0);
    // short packet: what arrived; a lying length byte reads no further
    buf[0] = 200;
    CHECK(netDecodeChat(buf, 5, out, sizeof(out)) && strcmp(out, "good") == 0);
    CHECK(!netDecodeChat(buf, 1, out, sizeof(out)));
    CHECK(!netDecodeChat(NULL, 4, out, sizeof(out)));
    uint8_t empty[2] = { 0, 'x' };
    CHECK(!netDecodeChat(empty, 2, out, sizeof(out)));
    // control bytes, non-ASCII and DEL are dropped, spaces folded and trimmed
    const char *raw = "  hi\x01\x1b[31m  th\xC3\xA9re\x7f\t\n !  ";
    CHECK(chatSanitize(raw, strlen(raw), out, sizeof(out)) > 0);
    CHECK(strcmp(out, "hi[31m thre !") == 0);
    CHECK(chatSanitize("a\nb", 3, out, sizeof(out)) == 3 && strcmp(out, "a b") == 0);
    CHECK(chatSanitize("   ", 3, out, sizeof(out)) == 0 && out[0] == '\0');
    // length: never past CHAT_MAX_LEN, on the wire or in the log
    char longText[300];
    memset(longText, 'a', sizeof(longText) - 1);
    longText[sizeof(longText) - 1] = '\0';
    CHECK(chatSanitize(longText, strlen(longText), out, sizeof(out)) == CHAT_MAX_LEN);
    n = netEncodeChat(longText, buf, sizeof(buf));
    CHECK(n == CHAT_MAX_LEN + 1 && buf[0] == CHAT_MAX_LEN);
    // sliding window: 3 per 2 s
    double t[CHAT_SEND_BURST] = { -1e9, -1e9, -1e9 };
    CHECK(chatRateAllow(t, 3, 2.0, 10.0));
    CHECK(chatRateAllow(t, 3, 2.0, 10.1));
    CHECK(chatRateAllow(t, 3, 2.0, 10.2));
    CHECK(!chatRateAllow(t, 3, 2.0, 10.3));
    CHECK(!chatRateAllow(t, 3, 2.0, 11.9));
    CHECK(chatRateAllow(t, 3, 2.0, 12.05));   // the first slot is 2 s old
    CHECK(!chatRateAllow(t, 3, 2.0, 12.06));
    // invites: the code plus a join link on the web, the code alone otherwise
    char inv[256];
    chatInviteText("ABCD", "https://example.org/tetorisu/out/tetorisu.html", inv, sizeof(inv));
    CHECK(strcmp(inv, "Yomiya room ABCD: https://example.org/tetorisu/out/tetorisu.html?room=ABCD") == 0);
    chatInviteText("ABCD", "", inv, sizeof(inv));
    CHECK(strcmp(inv, "ABCD") == 0);
    chatInviteText("192.168.1.20", NULL, inv, sizeof(inv));
    CHECK(strcmp(inv, "192.168.1.20") == 0);
}
// Two sides in-process: a message goes over MSG_CHAT and shows on the other
// side under the sender's name; the sender's rate limit holds.
void test_chat_round_trip_and_rate_limit(void) {
    hookBegin();
    GameState *host = onlineSide(server), *joiner = onlineSide(client);
    CHECK(chatSubmit(host, "  hi   there ", 50.0) == CHAT_SUBMIT_SENT);
    CHECK(g_chatSent[MSG_CHAT] == 1 && g_lastFrom == host->networkState);
    NetMessage h = { MSG_CHAT, (uint32_t)g_lastChatLen };
    handleNetMessage(joiner, &h, (char *)g_lastChat, g_lastChatLen);
    const ChatLine *l = chatLineAt(joiner->chat, 0);
    CHECK(l != NULL && l->kind == CHAT_KIND_PEER && strcmp(l->name, "hosty") == 0 && strcmp(l->text, "hi there") == 0);
    l = chatLineAt(host->chat, 0);
    CHECK(l->kind == CHAT_KIND_SELF && strcmp(l->name, "hosty") == 0 && strcmp(l->text, "hi there") == 0);
    // the reply comes back under the joiner's name
    CHECK(chatSubmit(joiner, "gl hf", 50.0) == CHAT_SUBMIT_SENT);
    h.dataSize = (uint32_t)g_lastChatLen;
    handleNetMessage(host, &h, (char *)g_lastChat, g_lastChatLen);
    CHECK(strcmp(chatLineAt(host->chat, 0)->name, "joiny") == 0);
    // empty lines are not sent
    CHECK(chatSubmit(host, "   ", 50.0) == CHAT_SUBMIT_EMPTY);
    // 3 per 2 s: the 4th inside the window is refused locally, not sent
    CHECK(chatSubmit(host, "two", 50.1) == CHAT_SUBMIT_SENT);
    CHECK(chatSubmit(host, "three", 50.2) == CHAT_SUBMIT_SENT);
    CHECK(chatSubmit(host, "four", 50.3) == CHAT_SUBMIT_RATE_LIMITED);
    CHECK(g_chatSent[MSG_CHAT] == 4);
    CHECK(chatLineAt(host->chat, 0)->kind == CHAT_KIND_ERROR);
    CHECK(chatSubmit(host, "later", 52.5) == CHAT_SUBMIT_SENT);
    // the receiving side cuts a flood at 5 per 2 s
    uint8_t buf[64];
    size_t n = netEncodeChat("spam", buf, sizeof(buf));
    int accepted = 0;
    for (int i = 0; i < 9; i++) accepted += chatOnRemote(joiner, buf, n, 80.0 + i * 0.01);
    CHECK(accepted == CHAT_RECV_BURST);
    // mute: the opponent's lines are not shown
    joiner->settings->ChatMuted = 1;
    CHECK(!chatOnRemote(joiner, buf, n, 200.0));
    joiner->settings->ChatMuted = 0;
    CHECK(chatOnRemote(joiner, buf, n, 200.0));
    // nobody connected: our log only
    host->networkState->peerConnected = false;
    int sent = g_chatSent[MSG_CHAT];
    CHECK(chatSubmit(host, "anyone?", 300.0) == CHAT_SUBMIT_LOCAL && g_chatSent[MSG_CHAT] == sent);
    netSetSendHook(NULL);
    freeGameState(host);
    freeGameState(joiner);
}
// A remote line that looks like a command is only text: nothing runs.
void test_remote_chat_is_never_a_command(void) {
    GameState *gs = offlineVsBot(CHARACTER_JIAWEI);
    gs->networkState->player = server;
    snprintf(gs->networkState->clientUsername, 25, "%s", "mallory");
    const char *evil[] = { "/send 40", "/garbage 40", "/give 1000", "/godmode", "/clear", "/zen", "/bot pause" };
    for (size_t i = 0; i < sizeof(evil) / sizeof(evil[0]); i++) {
        uint8_t buf[64];
        size_t n = netEncodeChat(evil[i], buf, sizeof(buf));
        for (int k = 0; k < CHAT_RECV_BURST; k++) gs->chat->recvTimes[k] = -1e9;  // not a flood test
        NetMessage h = { MSG_CHAT, (uint32_t)n };
        handleNetMessage(gs, &h, (char *)buf, n);
        const ChatLine *l = chatLineAt(gs->chat, 0);
        CHECK(l->kind == CHAT_KIND_PEER && strcmp(l->text, evil[i]) == 0 && strcmp(l->name, "mallory") == 0);
    }
    CHECK(gs->linesToRecieve == 0 && gs->botState->linesToRecieve == 0);
    CHECK(gs->abilityCharge == 0 && !gs->cheats.used && !gs->cheats.godmode && !gs->cheats.botPaused);
    CHECK(countKind(gs, CHAT_KIND_CHEAT) == 0);
    // an older build gets MSG_CHAT as an unknown type: the same default branch
    // as any type it does not know, which only logs it
    int lines = chatLineCount(gs->chat);
    uint8_t junk[4] = { 3, 'a', 'b', 'c' };
    NetMessage unknown = { MSG_CHAT + 7, 4 };
    handleNetMessage(gs, &unknown, (char *)junk, 4);
    CHECK(chatLineCount(gs->chat) == lines && gs->linesToRecieve == 0);
    freeGameState(gs);
}
// Lobby system lines: the greeting with the room code, joins and leaves.
void test_chat_room_system_lines(void) {
    hookBegin();
    GameState *host = onlineSide(server);
    host->networkState->peerConnected = false;
    host->networkState->peerHelloSeen = false;
    chatRoomOpened(host, 1.0);
    CHECK(chatLineCount(host->chat) == 1 && strstr(chatLineAt(host->chat, 0)->text, "Room ABCD") != NULL);
    HelloPayload hello;
    memset(&hello, 0, sizeof(hello));
    snprintf(hello.name, sizeof(hello.name), "%s", "Guest-77AB");
    NetMessage h = { MSG_HELLO, sizeof(HelloPayload) };
    handleNetMessage(host, &h, (char *)&hello, sizeof(hello));
    CHECK(strcmp(chatLineAt(host->chat, 0)->text, "Guest-77AB joined") == 0);
    handleNetMessage(host, &h, (char *)&hello, sizeof(hello));  // a repeated hello is not a second join
    CHECK(chatLineCount(host->chat) == 2);
    handlePeerLeft(host);
    CHECK(strcmp(chatLineAt(host->chat, 0)->text, "Guest-77AB left") == 0);
    CHECK(host->menuState->whichMenu == lobbyMenu);  // the host keeps its room and its chat
    netLeaveLobby(host);
    CHECK(chatLineCount(host->chat) == 0);
    netSetSendHook(NULL);
    freeGameState(host);
}

// ---------- input focus ----------
static void scenario(GameState *gs, const char *lines) {
    FILE *f = fopen("/tmp/tetorisu_test_chat_keys.txt", "w");
    fputs(lines, f);
    fclose(f);
    setenv("TETORISU_SCENARIO", "/tmp/tetorisu_test_chat_keys.txt", 1);
    apInit();
    apPoll(gs);
    uiNewFrame();
}
static void drainChars(void) {
    for (int i = 0; i < 256 && uiCharPressed() > 0; i++) {}
}
void test_chat_input_captures_game_keys(void) {
    GameState *gs = createGameState();
    resetGame(gs);
    gs->menuState->whichMenu = gamingMenu;
    scenario(gs, "");
    drainChars();
    gs->inputQueueLen = 0;
    // T opens the input; that key is not typed
    scenario(gs, "0 key T\n0 type t\n");
    chatFrame(gs);
    CHECK(gs->chat->open && gs->chat->inputLen == 0 && uiKeyCaptured());
    pollInputEvents(gs);
    CHECK(gs->inputQueueLen == 0);
    // typing: game keys and their held state do nothing, the text goes in
    scenario(gs, "0 key LEFT\n0 key SPACE\n0 key Z\n0 key C\n0 keydown LEFT\n0 keydown R\n0 type gl hf\n");
    chatFrame(gs);
    pollInputEvents(gs);
    CHECK(gs->inputQueueLen == 0 && !gs->leftHeld);
    CHECK(!uiKeyDown(KEY_LEFT) && uiKeyDownRaw(KEY_LEFT));
    CHECK(strcmp(gs->chat->input, "gl hf") == 0);
    float hold0 = holdActionProgress(&gs->holdAction);
    holdActionStep(gs, 0.5f);
    CHECK(holdActionProgress(&gs->holdAction) == hold0);  // hold-R does not run either
    // the game keeps running underneath: the piece did not move but time does
    int x = gs->mino->anchor->x;
    processInputsFixed(gs, FIXED_DT * 40);
    CHECK(gs->mino->anchor->x == x);
    // Esc closes the input, and in that frame Esc reaches nothing else
    scenario(gs, "0 keyup LEFT\n0 keyup R\n0 key ESC\n");
    chatFrame(gs);
    CHECK(!gs->chat->open && gs->chat->inputLen == 0);
    CHECK(!uiKeyPressed(KEY_ESCAPE) && uiKeyPressedRaw(KEY_ESCAPE));
    CHECK(!gamingMenuInput(gs->menuState, false) && !gs->paused);  // no pause from that Esc
    // next frame the keys are the game's again
    scenario(gs, "0 key LEFT\n");
    chatFrame(gs);
    CHECK(!uiKeyCaptured());
    pollInputEvents(gs);
    CHECK(gs->inputQueueLen == 1 && gs->inputQueue[0] == INPUT_MOVE_LEFT);
    gs->inputQueueLen = 0;
    // "/" opens straight into a command; Enter runs it and hands the keys back
    scenario(gs, "0 key SLASH\n0 type /\n");
    chatFrame(gs);
    CHECK(gs->chat->open && strcmp(gs->chat->input, "/") == 0);
    scenario(gs, "0 type garbage 2\n");
    chatFrame(gs);
    CHECK(strcmp(gs->chat->input, "/garbage 2") == 0);
    scenario(gs, "0 key ENTER\n");
    chatFrame(gs);
    CHECK(!gs->chat->open && gs->linesToRecieve == 2 && gs->cheats.used);
    CHECK(chatLineAt(gs->chat, 0)->kind == CHAT_KIND_CHEAT);
    // a rebound chat key
    gs->settings->ChatKey = KEY_Y;
    scenario(gs, "0 key T\n");
    chatFrame(gs);
    CHECK(!gs->chat->open);
    scenario(gs, "0 key Y\n");
    chatFrame(gs);
    CHECK(gs->chat->open);
    scenario(gs, "0 key ESC\n");
    chatFrame(gs);
    // paused: no chat
    gs->paused = true;
    scenario(gs, "0 key Y\n");
    chatFrame(gs);
    CHECK(!gs->chat->open && !uiKeyCaptured());
    gs->paused = false;
    // leaving the screen closes the input and releases the keys
    scenario(gs, "0 key Y\n");
    chatFrame(gs);
    CHECK(gs->chat->open);
    gs->menuState->whichMenu = mainMenu;
    scenario(gs, "");
    chatFrame(gs);
    CHECK(!gs->chat->open && !uiKeyCaptured());
    apShutdown();
    unsetenv("TETORISU_SCENARIO");
    uiSetKeyCapture(false);
    freeGameState(gs);
}
// In the lobby the line is always there: typing focuses it, Enter sends and
// keeps the focus, Esc leaves the line (not the lobby).
void test_lobby_chat_typing(void) {
    hookBegin();
    GameState *gs = onlineSide(server);
    gs->menuState->promptHost = false;
    scenario(gs, "");
    drainChars();
    scenario(gs, "0 type hello\n");
    chatFrame(gs);
    CHECK(gs->chat->open && strcmp(gs->chat->input, "hello") == 0);
    scenario(gs, "0 key ENTER\n");
    chatFrame(gs);
    CHECK(gs->chat->open && gs->chat->inputLen == 0 && g_chatSent[MSG_CHAT] == 1);
    scenario(gs, "0 key ESC\n");
    chatFrame(gs);
    CHECK(!gs->chat->open && !menuEscBack(gs->menuState, uiKeyPressed(KEY_ESCAPE)));
    CHECK(gs->menuState->whichMenu == lobbyMenu);
    // a click on the line focuses it, a click elsewhere blurs it
    Rectangle in = chatLobbyInputRect();
    char line[96];
    snprintf(line, sizeof(line), "0 click %d %d\n", (int)(in.x + 20), (int)(in.y + 10));
    scenario(gs, line);
    chatFrame(gs);
    CHECK(gs->chat->open);
    scenario(gs, "0 click 1200 300\n");
    chatFrame(gs);
    CHECK(!gs->chat->open);
    // with the host popup up, typing does not steal its keys
    gs->menuState->promptHost = true;
    scenario(gs, "0 type x\n");
    chatFrame(gs);
    CHECK(!gs->chat->open);
    gs->menuState->promptHost = false;
    // Ctrl+C and the copy button copy the invite and show "copied!"
    gs->chat->copiedAt = -1e9;
    scenario(gs, "0 keydown LCTRL\n0 key C\n");
    chatFrame(gs);
    CHECK(strcmp(gs->chat->lastCopy, "ABCD") == 0 && lobbyCopiedVisible(gs));
    scenario(gs, "0 keyup LCTRL\n");
    gs->chat->copiedAt = -1e9;
    gs->chat->lastCopy[0] = '\0';
    Rectangle cp = lobbyChipCopyRect();
    snprintf(line, sizeof(line), "0 click %d %d\n", (int)(cp.x + cp.width / 2), (int)(cp.y + cp.height / 2));
    scenario(gs, line);
    chatFrame(gs);
    CHECK(strcmp(gs->chat->lastCopy, "ABCD") == 0 && lobbyCopiedVisible(gs));
    apShutdown();
    unsetenv("TETORISU_SCENARIO");
    uiSetKeyCapture(false);
    netSetSendHook(NULL);
    freeGameState(gs);
}

// ---------- the chip and the layout ----------
static bool hasElement(GameState *gs, const char *name, Rectangle *out) {
    LayoutElement els[160];
    int n = collectLayoutElements(gs, els, 160);
    for (int i = 0; i < n; i++)
        if (strcmp(els[i].name, name) == 0) { if (out) *out = els[i].rect; return true; }
    return false;
}
// The host's code used to live only in the popup: Esc or a click outside and
// it was gone. The chip stays on the lobby whatever the popup does.
void test_lobby_code_chip_survives_the_popup(void) {
    GameState *gs = onlineSide(server);
    gs->networkState->peerConnected = false;
    MenuState *m = gs->menuState;
    m->promptHost = true;
    CHECK(lobbyChipVisible(gs) && hasElement(gs, "lobby: room code chip", NULL));
    CHECK(hasElement(gs, "lobby: chat panel", NULL));
    // Esc closes the popup (promptHost() clears the flag on Esc; it draws, so
    // the flag is cleared here directly) ...
    m->promptHost = false;
    // ... the chip is still there, with its copy button
    CHECK(lobbyChipVisible(gs) && hasElement(gs, "lobby: room code chip", NULL));
    char inv[256];
    chatInviteForLobby(gs, inv, sizeof(inv));
    CHECK(strcmp(inv, "ABCD") == 0);  // native test build: no page URL, the code alone
    // a click outside closes it too; the chip stays
    m->promptHost = true;
    scenario(gs, "0 click 1300 150\n");
    CHECK(promptOwnsClicks(m, &m->promptHost) && !m->promptHost);
    CHECK(hasElement(gs, "lobby: room code chip", NULL));
    // after a cancelled match the host is back in the same lobby: chip again
    m->whichMenu = multiplayerMenu;
    gs->networkState->peerConnected = true;
    netCancelMatch(gs, false);
    CHECK(m->whichMenu == lobbyMenu && !m->promptHost && lobbyChipVisible(gs));
    // the joiner sees the room code too; nothing outside the lobby
    GameState *j = onlineSide(client);
    CHECK(lobbyChipVisible(j));
    j->menuState->whichMenu = mpCharMenu;
    CHECK(!lobbyChipVisible(j));
    j->networkState->lobbyCode[0] = '\0';
    j->menuState->whichMenu = lobbyMenu;
    CHECK(!lobbyChipVisible(j));  // a native joiner has no code to show
    apShutdown();
    unsetenv("TETORISU_SCENARIO");
    freeGameState(j);
    freeGameState(gs);
}
// Lobby: chip, toast and chat panel clear of every lobby element (host popup
// aside, it is modal); every resolution: the match column clear of the wells,
// meters, queues, stats, callouts and cut-in bands, in solo, vs bot and online.
static int columnOverlaps(GameState *gs, const char *label) {
    LayoutElement els[160];
    int n = collectLayoutElements(gs, els, 160);
    int col = -1;
    for (int i = 0; i < n; i++) if (strcmp(els[i].name, "chat column") == 0) col = i;
    if (col < 0) { printf("[chat %s] no chat column\n", label); return 1; }
    int bad = 0;
    Rectangle c = els[col].rect;
    if (c.x < 0 || c.y < 0 || c.x + c.width > gs->settings->ScreenWidth || c.y + c.height > gs->settings->ScreenHeight) {
        printf("[chat %s] column off screen\n", label);
        bad++;
    }
    for (int i = 0; i < n; i++) {
        if (i == col) continue;
        if (CheckCollisionRecs(c, els[i].rect)) {
            printf("[chat %s] column overlaps %s\n", label, els[i].name);
            bad++;
        }
    }
    return bad;
}
void test_chat_layout_never_overlaps(void) {
    GameState *gs = onlineSide(server);
    gs->chat->copiedAt = GetTime();
    gs->menuState->promptHost = false;
    LayoutElement els[160];
    int n = collectLayoutElements(gs, els, 160);
    int bad = 0;
    bool chip = false, toast = false, panel = false;
    for (int a = 0; a < n; a++) {
        chip |= strcmp(els[a].name, "lobby: room code chip") == 0;
        toast |= strcmp(els[a].name, "lobby: copied toast") == 0;
        panel |= strcmp(els[a].name, "lobby: chat panel") == 0;
        for (int b = a + 1; b < n; b++)
            if (CheckCollisionRecs(els[a].rect, els[b].rect)) {
                printf("[chat lobby] %s / %s\n", els[a].name, els[b].name);
                bad++;
            }
    }
    CHECK(chip && toast && panel && bad == 0);
    freeGameState(gs);
    gs = createGameState();
    Settings *s = gs->settings;
    int columns = 0;
    for (int r = 0; r < RESOLUTION_COUNT; r++) {
        setDefaultSettings(s);
        applyResolution(s, r);
        rebuildBoardLayouts(gs);
        char label[48];
        for (int c = 0; c <= CHARACTER_BLANK; c++) {
            if (c == 0) continue;
            gs->characterId = c;
            // solo
            stopVsAiGame(gs);
            gs->menuState->whichMenu = gamingMenu;
            gs->chat->open = true;
            snprintf(label, sizeof(label), "solo %dx%d c%d", s->ScreenWidth, s->ScreenHeight, c);
            Rectangle col;
            CHECK(chatColumnRect(gs, &col) && chatColumnVisible(gs));
            CHECK(columnOverlaps(gs, label) == 0);
            columns++;
            // vs bot
            startVsAiGame(gs);
            gs->menuState->whichMenu = gamingMenu;
            snprintf(label, sizeof(label), "vsbot %dx%d c%d", s->ScreenWidth, s->ScreenHeight, c);
            CHECK(chatColumnRect(gs, &col) && col.width >= 140 && col.height >= 120);
            CHECK(columnOverlaps(gs, label) == 0);
            columns++;
            stopVsAiGame(gs);
            // online
            gs->menuState->whichMenu = multiplayerMenu;
            snprintf(label, sizeof(label), "online %dx%d c%d", s->ScreenWidth, s->ScreenHeight, c);
            CHECK(chatColumnRect(gs, &col));
            CHECK(columnOverlaps(gs, label) == 0);
            columns++;
        }
    }
    CHECK(columns == RESOLUTION_COUNT * 3 * 3);
    // closed, with nothing recent, the column is not there at all
    gs->chat->open = false;
    chatClear(gs->chat);
    gs->menuState->whichMenu = gamingMenu;
    CHECK(!chatColumnVisible(gs) && !hasElement(gs, "chat column", NULL));
    // a custom layout with no room beside the board: no column rather than an overlap
    s->StartX = 120;
    rebuildBoardLayouts(gs);
    gs->chat->open = true;
    Rectangle col;
    CHECK(!chatColumnRect(gs, &col) && !chatColumnVisible(gs));
    gs->chat->open = false;
    freeGameState(gs);
}
// Settings: the chat key under Controls (default T, saved), the mute toggle.
void test_chat_settings(void) {
    Settings *s = createSettingsStruct();
    setDefaultSettings(s);
    CHECK(s->ChatKey == KEY_T && s->ChatMuted == 0);
    s->ChatKey = KEY_Y;
    s->ChatMuted = 1;
    saveSettings(s, "/tmp/tetorisu_test_chat_settings.txt");
    Settings *t = createSettingsStruct();
    loadSettings(t, "/tmp/tetorisu_test_chat_settings.txt");
    CHECK(t->ChatKey == KEY_Y && t->ChatMuted == 1);
    remove("/tmp/tetorisu_test_chat_settings.txt");
    SettingsMenu *menu = createSettingsMenu(s, NULL);
    bool key = false, mute = false;
    for (int i = 0; i < menu->fieldCount; i++) {
        if (menu->fields[i].target == &s->ChatKey) {
            key = menu->fields[i].type == SETTING_KEY && settingsFieldTab(&menu->fields[i]) == SETTINGS_TAB_CONTROLS;
        }
        if (menu->fields[i].target == &s->ChatMuted)
            mute = menu->fields[i].type == SETTING_BOOL && settingsFieldTab(&menu->fields[i]) == SETTINGS_TAB_CONTROLS;
    }
    CHECK(key && mute);
    CHECK(strcmp(keyDisplayName(KEY_T), "T") == 0);
    freeSettingsMenu(menu);
    freeSettings(s);
    freeSettings(t);
}
