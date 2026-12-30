#ifndef NETWORK_H
#define NETWORK_H
#ifndef WEB_BUILD
#include <enet/enet.h>
#else
typedef void ENetHost;
typedef void ENetPeer;
#endif
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "net/series.h"
typedef struct NetworkState NetworkState;
typedef struct GameState GameState;
typedef enum MessageType {
    MSG_START = 1,     // host -> joiner: StartPayload, round r begins
    MSG_INPUT,
    MSG_STATE,
    MSG_SNAPSHOT,
    MSG_HELLO,
    MSG_CHARSELECT,
    MSG_CHAR_PICK,
    MSG_READY,
    MSG_KO,            // joiner -> host: KoPayload, I topped out in round r
    MSG_BROADCAST,
    MSG_ROUND_END,     // host -> joiner: RoundEndPayload, authoritative result + score
    MSG_FORMAT,        // either way: FormatPayload, Bo1/Bo3/Bo5 with its clock
    MSG_LEAVE,         // either way: I left, the match is cancelled
    MSG_CHAT           // W-321 either way: one chat line (net/chat.h wire format).
                       // Older builds log it as an unknown type and drop it.
} MessageType;
#define BCAST_EMOTE 3
typedef struct BroadcastPayload {
    uint32_t seq;
    uint8_t event;
    uint8_t lines;
    char name[25];
} BroadcastPayload;
// Fixed little wire layouts (W-201); every field is a byte or a byte array so
// the structs have no padding.
typedef struct StartPayload {
    uint8_t seed[4];       // little-endian bag seed
    uint8_t format;
    uint8_t round;
} StartPayload;
// W-260: KO and ROUND_END carry why the round ended. The byte is appended, so
// an older peer still reads the first bytes and simply ignores it, and a short
// (old) message decodes as a plain top-out.
#define ROUND_REASON_TOPOUT 0
#define ROUND_REASON_FORFEIT 1
typedef struct KoPayload {
    uint8_t round;
    uint8_t reason;        // ROUND_REASON_*; absent from pre-W-260 peers
} KoPayload;
#define KO_PAYLOAD_MIN 1
typedef struct RoundEndPayload {
    uint8_t round;
    uint8_t winner;        // SERIES_SIDE_HOST / SERIES_SIDE_CLIENT
    uint8_t hostWins;
    uint8_t clientWins;
    uint8_t format;
    uint8_t reason;        // ROUND_REASON_*; absent from pre-W-260 peers
} RoundEndPayload;
#define ROUND_END_PAYLOAD_MIN 5
// Wire encode/decode; decode returns false for a payload too short to use.
size_t netEncodeKo(uint8_t round, uint8_t reason, uint8_t *out, size_t cap);
bool netDecodeKo(const void *payload, size_t len, KoPayload *out);
size_t netEncodeRoundEnd(const RoundEndPayload *p, uint8_t *out, size_t cap);
bool netDecodeRoundEnd(const void *payload, size_t len, RoundEndPayload *out);
typedef struct FormatPayload {
    uint8_t format;
    uint8_t clock[2];      // little-endian
} FormatPayload;
typedef enum InputAction {
    INPUT_NONE = 0,
    INPUT_MOVE_LEFT,
    INPUT_MOVE_RIGHT,
    INPUT_ROTATE_LEFT,
    INPUT_ROTATE_RIGHT,
    INPUT_ROTATE_180,
    INPUT_SOFT_DROP,
    INPUT_HARD_DROP,
    INPUT_HOLD,
    INPUT_ABILITY_A,
    INPUT_ABILITY_S,
    INPUT_ABILITY_D
} InputAction;
typedef struct NetMessage {
    uint8_t type;
    uint32_t dataSize;
} NetMessage;
typedef struct InputEvent {
    uint32_t tick;
    uint8_t action;
} InputEvent;
typedef struct StateUpdate {
    uint32_t tick;
    uint32_t round;
    uint32_t linesSent;
    uint8_t hasMino;
    uint8_t minoType;
    int16_t minoCells[4][2];
    int16_t ghostCells[4][2];
    uint8_t previewCount;
    uint8_t previewTypes[8];
    uint8_t holdHasMino;
    uint8_t holdMinoType;
    // W-272: the sender's meters. Older builds send the struct without these
    // (STATE_UPDATE_V1_SIZE bytes); they are read only from a full-size packet.
    uint8_t incoming;      // pending garbage lines, clamped to 255
    uint8_t garbageQ;      // garbage timer fraction x 255 (0 just arrived, 255 lands)
    uint8_t staminaQ;      // stamina fraction x 255
    uint8_t meterFlags;    // bit 0: the garbage timer is in its final second
    // W-277: the bag seed of the round this packet belongs to. A new series
    // restarts at round 1, so the round number alone let a late packet from the
    // previous series land as garbage; packets without it (older builds) skip
    // the check.
    uint32_t roundSeed;
    // W-300: the sender's Zen (Jiawei's ult), so the other side can paint its
    // world white and ink the sender's board. Trailing and optional: a packet
    // that ends before zenLines comes from an older build (Zen unknown).
    uint8_t zenFlags;      // ZEN_FLAG_*
    uint8_t zenLines;      // zen lines banked, clamped to 255
    uint8_t zenTimeQ;      // Zen time left, fraction x 255
    // W-330: the sender's back-to-back streak and its last surge release.
    // Trailing and optional like the Zen bytes: a shorter packet comes from an
    // older build (streak unknown, its garbage lands as plain lines).
    uint8_t b2bQ;          // displayed B2B count + 1 (0 = no streak), clamped to 255
    uint8_t surgeSerial;   // the sender's surge release count, mod 256
    uint8_t surgeSeg[3];   // that release's three segments after cancelling
    // W-360/361: the sender's incense fuse and its finale clock. Trailing and
    // optional like the bytes above: a packet that ends before fuseQ comes
    // from an older build (fuse unknown, no stick drawn), one that ends
    // before finaleClockQ has no finale (and turns the finale off on this
    // side, so a mixed-version round stays fair).
    uint8_t fuseQ;           // fuse left x 254 (FUSE_WIRE_NONE: no fuse running)
    uint8_t finaleStep;      // the sender's heat steps reached, clamped to 255
    uint8_t finaleClockQ[2]; // the sender's round clock in 0.1 s, little-endian
    // W-390: the sender's last garbage landing, so the other side's hurt
    // cut-in fires when garbage really lands on it, not when it is queued.
    // Trailing and optional: a shorter packet (older build) plays no hurt band.
    uint8_t landSerial;      // the sender's garbage landings, mod 256
    uint8_t landLines;       // rows the last landing pushed up, clamped to 255
    uint8_t reserved[2];     // zero; keeps the struct free of tail padding
} StateUpdate;
#define ZEN_FLAG_ACTIVE 1
#define ZEN_FLAG_TIER 2    // 8+ zen lines: the effects' second tier
#define STATE_UPDATE_METERS_END (offsetof(StateUpdate, meterFlags) + 1)
#define STATE_UPDATE_SEED_END (offsetof(StateUpdate, roundSeed) + sizeof(uint32_t))
#define STATE_UPDATE_ZEN_END (offsetof(StateUpdate, zenTimeQ) + 1)
#define STATE_UPDATE_SURGE_END (offsetof(StateUpdate, surgeSeg) + 3)
#define STATE_UPDATE_FUSE_END (offsetof(StateUpdate, fuseQ) + 1)
#define STATE_UPDATE_FINALE_END (offsetof(StateUpdate, finaleClockQ) + 2)
#define STATE_UPDATE_LAND_END (offsetof(StateUpdate, landLines) + 1)
_Static_assert(offsetof(StateUpdate, fuseQ) == STATE_UPDATE_SURGE_END,
               "StateUpdate wire layout: the W-360 fuse byte follows the surge bytes");
_Static_assert(offsetof(StateUpdate, landSerial) == STATE_UPDATE_FINALE_END,
               "StateUpdate wire layout: the W-390 landing bytes follow the finale clock");
_Static_assert(sizeof(StateUpdate) == offsetof(StateUpdate, reserved) + 2,
               "StateUpdate wire layout: no padding after the reserved bytes");
_Static_assert(offsetof(StateUpdate, b2bQ) == STATE_UPDATE_ZEN_END,
               "StateUpdate wire layout: the W-330 surge bytes follow the Zen bytes");
_Static_assert(offsetof(StateUpdate, zenFlags) == STATE_UPDATE_SEED_END,
               "StateUpdate wire layout: the W-300 Zen bytes follow the round seed");
// W-300 wire helpers for the Zen bytes (tests use them directly).
void netEncodeZen(const GameState *gameState, StateUpdate *state);
// Applies a state packet's Zen bytes (or marks Zen unknown when hasZen is false).
void netDecodeZen(GameState *gameState, const StateUpdate *state, bool hasZen);
// W-330 wire helpers for the streak and surge bytes.
void netEncodeSurge(const GameState *gameState, StateUpdate *state);
// Applies a packet's lines sent: with hasSurge, the part from a new surge
// release lands as its segment packets (model/surge.h); without, all of it
// is plain garbage and the streak is unknown.
void applyRemoteAttack(GameState *gameState, const StateUpdate *state, bool hasSurge);
// W-360/361 wire helpers for the fuse and finale bytes.
void netEncodeStall(const GameState *gameState, StateUpdate *state);
void netDecodeStall(GameState *gameState, const StateUpdate *state, bool hasFuse, bool hasFinale);
// W-390: the landing bytes (tests use them directly).
void netEncodeLand(const GameState *gameState, StateUpdate *state);
void netDecodeLand(GameState *gameState, const StateUpdate *state, bool hasLand);
// The round clock the finale runs on: the host's own, and on the joiner its
// own plus the offset its host's packets give.
float netFinaleClock(const GameState *gameState);
#define STATE_UPDATE_V1_SIZE 60
#define STATE_UPDATE_V1_MIN offsetof(StateUpdate, incoming)
_Static_assert(offsetof(StateUpdate, incoming) == 57 && sizeof(StateUpdate) > STATE_UPDATE_V1_SIZE,
               "StateUpdate wire layout: the W-272 meter bytes follow the v1 fields");
typedef struct Snapshot {
    uint32_t tick;
    uint32_t round;
    uint32_t checksum;
    uint32_t cellCount;
} Snapshot;
typedef struct HelloPayload {
    char name[25];
    char userId[64];
    uint8_t needReply;   // 1 until this side has the peer's hello (W-208)
} HelloPayload;
#define NET_HELLO_RETRY_TICKS 60
typedef enum Player {
    server,
    client
} Player;
struct NetworkState {
    ENetHost *host;
    ENetPeer *peer;
    char *hostUsername;
    char lobbyCode[8];
    char *clientUsername;
    char peerUserId[64];
    bool matchReported;
    bool peerConnected;
    Player player;
    uint32_t tick;
    uint32_t lastRemoteLinesSent;
    int lastRemoteSurgeSerial;  // W-330: the peer's last surge release seen (-1 = none yet this round)
    uint32_t roundSeed;         // W-277: bag seed of the round being played
    uint32_t lastRemoteTick;
    double lastStateSend;
    uint32_t broadcastSeq;
    uint32_t lastBroadcastSeq;
    bool peerHelloSeen;         // the peer's hello arrived on this connection
    uint32_t helloRetryTick;
    uint32_t lastSnapshotSum;   // own board checksum at the last snapshot sent
    Series series;
    bool deathHandled;          // this round's top-out was already reported
    bool localForfeit;          // W-260: this side's loss this round is a forfeit
    uint8_t lastRoundReason;    // ROUND_REASON_* of the last decided round
};
void initializeENet();
NetworkState *createNetworkState();
bool createHost(NetworkState *networkState);
void createClient(NetworkState *networkState, const char *ipString);
void pollNetworkEvents(GameState *gameState);
void freeNetworkState(NetworkState *network);
void sendInput(GameState *gameState, InputAction action);
void sendState(GameState *gameState);
void sendSnapshot(GameState *gameState);
// Own board checksum (occupancy + colour), what a snapshot carries.
uint32_t netBoardChecksum(GameState *gameState);
void sendHello(GameState *gameState);
void netHelloTick(GameState *gameState);
void sendCharSelect(GameState *gameState);
void sendCharPick(GameState *gameState, int characterId);
void sendReady(GameState *gameState);
void sendBroadcast(GameState *gameState, uint8_t event, uint8_t lines);
void applyBroadcast(GameState *gameState, const BroadcastPayload *b);
void sendFormat(GameState *gameState);
void sendLeave(GameState *gameState);
// W-321: one sanitised chat line to the peer (reliable channel).
void sendChat(GameState *gameState, const char *text);
// Series side of this peer, and the score from its point of view.
int netSelfSide(const NetworkState *network);
int netWinsSelf(const NetworkState *network);
int netWinsPeer(const NetworkState *network);
// True while a round is being played (countdown included): input, clocks and
// garbage only run then; a KO freezes both boards until the next round.
bool netRoundLive(const NetworkState *network);
// Host: starts the next round of the series (a new series from idle).
void netStartRound(GameState *gameState);
// Both sides: resets the local board for round `round` with the shared seed.
void netApplyStart(GameState *gameState, uint32_t seed, uint8_t format, uint8_t round);
// Called once when the local board tops out during a round.
void netLocalTopOut(GameState *gameState);
// W-260: the local player forfeits the round being played (hold R): the board
// counts as topped out and the peer is told it was a forfeit. False when no
// round is live or this round's loss was already reported.
bool netForfeit(GameState *gameState);
// Host: records the round's winner and tells the joiner.
void netDecideRound(GameState *gameState, int winnerSide);
void netDecideRoundReason(GameState *gameState, int winnerSide, uint8_t reason);
// Per frame while in a match: score-card hold, next round, back to the lobby.
void netTickSeries(GameState *gameState, float dt);
// Either player picks Bo1/Bo3/Bo5 in character select (synced, W-204).
void netPickFormat(GameState *gameState, uint8_t format);
// Leaving cancels the game (W-205): the host lands on its lobby (same code),
// the joiner on the Online menu. selfLeft: this player pressed Back (the peer
// is told); otherwise the peer left and an "opponent left" toast shows.
void netCancelMatch(GameState *gameState, bool selfLeft);
// Leaves the lobby itself: the host stops hosting, the joiner leaves the room.
void netLeaveLobby(GameState *gameState);
// Drops the transport (web room / ENet host).
void netDisconnect(NetworkState *network);
// Where a cancelled match leaves this side: a WhichMenu (lobbyMenu for the
// host, onlineMenu for the joiner).
int netCancelDestination(bool isHost);
// The transport reports the peer: hello (+ the host's format) goes out.
void netOnPeerJoined(GameState *gameState);
// Tests: every outgoing message goes to the hook instead of the transport.
typedef void (*NetSendHook)(NetworkState *from, uint8_t type, const void *payload, size_t payloadLen);
void netSetSendHook(NetSendHook hook);
void applyRemoteLinesSent(GameState *gameState, uint32_t remoteLinesSent);
void handleNetMessage(GameState *gameState, NetMessage *message, char *payload, size_t payloadLen);
void handlePeerLeft(GameState *gameState);
void generateLobbyCode(char *out, size_t outSize);
// Bytes from the OS / browser CSPRNG; never touches the game rand().
void netRandomBytes(uint8_t *out, size_t n);
#endif
