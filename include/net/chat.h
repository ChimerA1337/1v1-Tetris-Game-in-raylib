#ifndef NET_CHAT_H
#define NET_CHAT_H
// W-321: the chat. One log per room, shared by the lobby panel and the match
// column (view/chatView.c), so it lasts for the series. Lines typed with a
// leading '/' are cheat commands (model/cheats.c), run locally and only
// offline; everything else goes to the opponent as MSG_CHAT on the reliable
// channel. Remote text is only ever shown: it is sanitised to printable ASCII
// and never parsed as a command.
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
typedef struct GameState GameState;
#define CHAT_MAX_LEN 120
#define CHAT_LOG_MAX 48
#define CHAT_NAME_LEN 25
// Sending: at most 3 messages in any 2 s. Receiving: a flooding peer is cut at 5.
#define CHAT_SEND_BURST 3
#define CHAT_RECV_BURST 5
#define CHAT_RATE_WINDOW 2.0
// A line stays on the match column this long with the input closed, the last
// part of it fading out.
#define CHAT_SHOW_SECONDS 8.0
#define CHAT_FADE_SECONDS 1.5
typedef enum ChatKind {
    CHAT_KIND_PEER,     // the opponent's message
    CHAT_KIND_SELF,     // our message
    CHAT_KIND_SYSTEM,   // room greeting, joins, leaves
    CHAT_KIND_ERROR,    // a refused command, the rate limit
    CHAT_KIND_CHEAT     // a command's confirmation
} ChatKind;
typedef struct ChatLine {
    char name[CHAT_NAME_LEN];
    char text[CHAT_MAX_LEN + 1];
    uint8_t kind;
    double time;
} ChatLine;
typedef struct ChatState {
    ChatLine lines[CHAT_LOG_MAX];
    int count;                       // lines pushed since the last clear
    bool open;                       // the input line has the keyboard
    char input[CHAT_MAX_LEN + 1];
    int inputLen;
    float repeatTimer;
    double sendTimes[CHAT_SEND_BURST];
    double recvTimes[CHAT_RECV_BURST];
    double copiedAt;                 // the invite was copied (lobby toast); < 0 never
    char lastCopy[256];              // what the last copy put on the clipboard
} ChatState;
ChatState *chatCreate(void);
void chatFree(ChatState *chat);
void chatClear(ChatState *chat);
// Printable ASCII only (every font has it), runs of spaces folded, trimmed, at
// most CHAT_MAX_LEN characters. Returns the length written.
size_t chatSanitize(const char *in, size_t inLen, char *out, size_t cap);
void chatPush(ChatState *chat, ChatKind kind, const char *name, const char *text, double now);
// Newest first: 0 is the last line pushed. NULL past the end.
const ChatLine *chatLineAt(const ChatState *chat, int fromNewest);
int chatLineCount(const ChatState *chat);
// Sliding-window limiter: true (and the time recorded) when fewer than n
// events happened in the last `window` seconds.
bool chatRateAllow(double *times, int n, double window, double now);
// Wire format of MSG_CHAT: one length byte, then that many text bytes.
size_t netEncodeChat(const char *text, uint8_t *out, size_t cap);
bool netDecodeChat(const void *payload, size_t len, char *out, size_t cap);
// True in the online lobby, online character select and an online match.
bool chatOnlineContext(const GameState *gs);
typedef enum ChatSubmit {
    CHAT_SUBMIT_EMPTY,
    CHAT_SUBMIT_SENT,            // to the opponent (and our log)
    CHAT_SUBMIT_LOCAL,           // offline or nobody connected: our log only
    CHAT_SUBMIT_COMMAND,         // a cheat ran
    CHAT_SUBMIT_COMMAND_ERROR,   // bad command or arguments
    CHAT_SUBMIT_REJECTED,        // a command online: refused, never sent
    CHAT_SUBMIT_RATE_LIMITED
} ChatSubmit;
ChatSubmit chatSubmit(GameState *gs, const char *line, double now);
// A MSG_CHAT payload from the peer. False when dropped (malformed, muted, flood).
bool chatOnRemote(GameState *gs, const void *payload, size_t len, double now);
// A new room (host or join): the log starts over with a greeting.
void chatRoomOpened(GameState *gs, double now);
void chatSystem(GameState *gs, const char *text, double now);
// The invite put on the clipboard: the code and, on the web, a join link.
void chatInviteText(const char *code, const char *pageUrl, char *out, size_t cap);
// The name our own lines carry.
const char *chatSelfName(const GameState *gs);
#endif
