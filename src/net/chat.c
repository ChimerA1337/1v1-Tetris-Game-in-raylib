#include "net/chat.h"
#include "net/network.h"
#include "net/profile.h"
#include "model/cheats.h"
#include "model/gameState.h"
#include "shared/settings.h"
#include "shared/debug.h"
#include "view/menu.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

ChatState *chatCreate(void) {
    ChatState *chat = calloc(1, sizeof(ChatState));
    if (chat != NULL) chatClear(chat);
    return chat;
}
void chatFree(ChatState *chat) { free(chat); }
void chatClear(ChatState *chat) {
    if (chat == NULL) return;
    chat->count = 0;
    chat->open = false;
    chat->input[0] = '\0';
    chat->inputLen = 0;
    chat->repeatTimer = 0;
    for (int i = 0; i < CHAT_SEND_BURST; i++) chat->sendTimes[i] = -1e9;
    for (int i = 0; i < CHAT_RECV_BURST; i++) chat->recvTimes[i] = -1e9;
    chat->copiedAt = -1e9;
}
size_t chatSanitize(const char *in, size_t inLen, char *out, size_t cap) {
    if (out == NULL || cap == 0) return 0;
    size_t max = cap - 1 < CHAT_MAX_LEN ? cap - 1 : CHAT_MAX_LEN;
    size_t n = 0;
    bool space = false;
    for (size_t i = 0; in != NULL && i < inLen && in[i] != '\0' && n < max; i++) {
        unsigned char c = (unsigned char)in[i];
        if (c == ' ' || c == '\t' || c == '\n' || c == '\r') { space = n > 0; continue; }
        if (c < 33 || c > 126) continue;  // control bytes, DEL and every non-ASCII byte
        if (space && n < max - 1) out[n++] = ' ';
        space = false;
        out[n++] = (char)c;
    }
    out[n] = '\0';
    return n;
}
void chatPush(ChatState *chat, ChatKind kind, const char *name, const char *text, double now) {
    if (chat == NULL || text == NULL) return;
    ChatLine *l = &chat->lines[chat->count % CHAT_LOG_MAX];
    snprintf(l->name, sizeof(l->name), "%s", name != NULL ? name : "");
    snprintf(l->text, sizeof(l->text), "%.*s", CHAT_MAX_LEN, text);
    l->kind = (uint8_t)kind;
    l->time = now;
    chat->count++;
}
int chatLineCount(const ChatState *chat) {
    if (chat == NULL) return 0;
    return chat->count < CHAT_LOG_MAX ? chat->count : CHAT_LOG_MAX;
}
const ChatLine *chatLineAt(const ChatState *chat, int fromNewest) {
    if (chat == NULL || fromNewest < 0 || fromNewest >= chatLineCount(chat)) return NULL;
    return &chat->lines[(chat->count - 1 - fromNewest) % CHAT_LOG_MAX];
}
bool chatRateAllow(double *times, int n, double window, double now) {
    for (int i = 0; i < n; i++) {
        if (now - times[i] >= window) {  // a slot older than the window: reuse it
            times[i] = now;
            return true;
        }
    }
    return false;
}
size_t netEncodeChat(const char *text, uint8_t *out, size_t cap) {
    if (out == NULL || cap < 2 || text == NULL) return 0;
    size_t len = strlen(text);
    if (len > CHAT_MAX_LEN) len = CHAT_MAX_LEN;
    if (len > cap - 1) len = cap - 1;
    out[0] = (uint8_t)len;
    memcpy(out + 1, text, len);
    return len + 1;
}
bool netDecodeChat(const void *payload, size_t len, char *out, size_t cap) {
    if (payload == NULL || len < 2 || out == NULL || cap == 0) return false;
    const uint8_t *p = payload;
    size_t n = p[0];
    if (n > len - 1) n = len - 1;          // a short packet: what arrived
    if (n > CHAT_MAX_LEN) n = CHAT_MAX_LEN;
    return chatSanitize((const char *)p + 1, n, out, cap) > 0;
}
bool chatOnlineContext(const GameState *gs) {
    const MenuState *m = gs->menuState;
    if (m != NULL && (m->whichMenu == lobbyMenu || m->whichMenu == mpCharMenu || m->whichMenu == multiplayerMenu))
        return true;
    return gs->networkState != NULL && gs->networkState->peerConnected;
}
static const char *peerName(const GameState *gs) {
    const NetworkState *n = gs->networkState;
    const char *name = n->player == server ? n->clientUsername : n->hostUsername;
    return name != NULL && name[0] ? name : "opponent";
}
const char *chatSelfName(const GameState *gs) {
    const NetworkState *n = gs->networkState;
    if (chatOnlineContext(gs) && n != NULL) {
        const char *name = n->player == server ? n->hostUsername : n->clientUsername;
        if (name != NULL && name[0]) return name;
    }
    if (gs->account != NULL && gs->account->profile.username[0]) return gs->account->profile.username;
    return "you";
}
// Pushes each '\n'-separated line of a command reply.
static void pushLines(ChatState *chat, ChatKind kind, const char *text, double now) {
    const char *p = text;
    while (p != NULL && *p) {
        const char *nl = strchr(p, '\n');
        size_t len = nl ? (size_t)(nl - p) : strlen(p);
        char line[CHAT_MAX_LEN + 1];
        if (len > CHAT_MAX_LEN) len = CHAT_MAX_LEN;
        memcpy(line, p, len);
        line[len] = '\0';
        chatPush(chat, kind, "", line, now);
        p = nl ? nl + 1 : NULL;
    }
}
ChatSubmit chatSubmit(GameState *gs, const char *line, double now) {
    ChatState *chat = gs->chat;
    char text[CHAT_MAX_LEN + 1];
    if (line == NULL || chatSanitize(line, strlen(line), text, sizeof(text)) == 0) return CHAT_SUBMIT_EMPTY;
    bool online = chatOnlineContext(gs);
    if (text[0] == '/') {
        // commands never leave this machine, and online they do not run at all
        char reply[320];
        CheatOutcome r = cheatRun(gs, text, online, reply, sizeof(reply));
        if (r == CHEAT_REJECTED_ONLINE) {
            chatPush(chat, CHAT_KIND_ERROR, "", reply, now);
            dbgLog("chat: command refused online");
            return CHAT_SUBMIT_REJECTED;
        }
        chatPush(chat, CHAT_KIND_SELF, chatSelfName(gs), text, now);
        pushLines(chat, r == CHEAT_OK ? CHAT_KIND_CHEAT : CHAT_KIND_ERROR, reply, now);
        dbgLog("chat command: %s -> %s", text, r == CHEAT_OK ? "ok" : "error");
        return r == CHEAT_OK ? CHAT_SUBMIT_COMMAND : CHAT_SUBMIT_COMMAND_ERROR;
    }
    NetworkState *n = gs->networkState;
    bool peer = online && n != NULL && n->peerConnected;
    if (peer && !chatRateAllow(chat->sendTimes, CHAT_SEND_BURST, CHAT_RATE_WINDOW, now)) {
        chatPush(chat, CHAT_KIND_ERROR, "", "slow down - 3 messages per 2 seconds", now);
        return CHAT_SUBMIT_RATE_LIMITED;
    }
    chatPush(chat, CHAT_KIND_SELF, chatSelfName(gs), text, now);
    if (!peer) return CHAT_SUBMIT_LOCAL;
    sendChat(gs, text);
    return CHAT_SUBMIT_SENT;
}
bool chatOnRemote(GameState *gs, const void *payload, size_t len, double now) {
    char text[CHAT_MAX_LEN + 1];
    if (!netDecodeChat(payload, len, text, sizeof(text))) return false;
    if (gs->settings != NULL && gs->settings->ChatMuted) return false;
    if (!chatRateAllow(gs->chat->recvTimes, CHAT_RECV_BURST, CHAT_RATE_WINDOW, now)) {
        dbgLog("chat: peer flood, message dropped");
        return false;
    }
    // shown as text, whatever it starts with: a remote line is never a command
    chatPush(gs->chat, CHAT_KIND_PEER, peerName(gs), text, now);
    return true;
}
void chatSystem(GameState *gs, const char *text, double now) {
    chatPush(gs->chat, CHAT_KIND_SYSTEM, "", text, now);
}
void chatRoomOpened(GameState *gs, double now) {
    chatClear(gs->chat);
    const NetworkState *n = gs->networkState;
    char text[64];
    if (n->lobbyCode[0]) snprintf(text, sizeof(text), "Room %s \xC2\xB7 say hi", n->lobbyCode);
    else snprintf(text, sizeof(text), "%s \xC2\xB7 say hi", n->player == server ? "Lobby open" : "Joined");
    chatSystem(gs, text, now);
}
void chatInviteText(const char *code, const char *pageUrl, char *out, size_t cap) {
    if (out == NULL || cap == 0) return;
    if (code == NULL) code = "";
    if (pageUrl != NULL && pageUrl[0])
        snprintf(out, cap, "tetorisu room %s: %s?room=%s", code, pageUrl, code);
    else
        snprintf(out, cap, "%s", code);
}
