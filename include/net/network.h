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
typedef struct NetworkState NetworkState;
typedef struct GameState GameState;
typedef enum MessageType {
    MSG_START = 1,
    MSG_INPUT,
    MSG_STATE,
    MSG_SNAPSHOT,
    MSG_HELLO,
    MSG_CHARSELECT,
    MSG_CHAR_PICK,
    MSG_READY,
    MSG_RESULT,
    MSG_BROADCAST,
    MSG_REMATCH,
    MSG_SERIES
} MessageType;
#define BCAST_PARRY 1
#define BCAST_LASTSTAND 2
#define BCAST_EMOTE 3
typedef struct BroadcastPayload {
    uint32_t seq;
    uint8_t event;
    uint8_t lines;
    char name[25];
} BroadcastPayload;
typedef struct SeriesPayload {
    uint8_t format;
    uint8_t hostWins;
    uint8_t clientWins;
    uint8_t lastWinner;
} SeriesPayload;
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
    INPUT_ABILITY_D,
    INPUT_PARRY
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
    uint32_t linesSent;
    uint8_t hasMino;
    uint8_t minoType;
    int16_t minoCells[4][2];
    int16_t ghostCells[4][2];
    uint8_t previewCount;
    uint8_t previewTypes[8];
    uint8_t holdHasMino;
    uint8_t holdMinoType;
} StateUpdate;
typedef struct Snapshot {
    uint32_t tick;
    uint32_t checksum;
    uint32_t cellCount;
} Snapshot;
typedef struct HelloPayload {
    char name[25];
    char userId[64];
} HelloPayload;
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
    uint32_t lastRemoteTick;
    double lastStateSend;
    uint32_t broadcastSeq;
    uint32_t lastBroadcastSeq;
    bool rematchSelf;
    bool rematchPeer;
    bool startLatched;
    uint8_t seriesFormat;
    uint8_t seriesWinsSelf;
    uint8_t seriesWinsPeer;
    bool inSeries;
    bool deathHandled;
};
void initializeENet();
NetworkState *createNetworkState();
bool createHost(NetworkState *networkState);
void createClient(NetworkState *networkState, const char *ipString);
void pollNetworkEvents(GameState *gameState);
void freeNetworkState(NetworkState *network);
void sendStart(GameState *gameState);
void sendInput(GameState *gameState, InputAction action);
void sendState(GameState *gameState);
void sendSnapshot(GameState *gameState);
void sendHello(GameState *gameState);
void sendCharSelect(GameState *gameState);
void sendCharPick(GameState *gameState, int characterId);
void sendReady(GameState *gameState);
void sendResult(GameState *gameState, bool winnerIsSender);
void sendBroadcast(GameState *gameState, uint8_t event, uint8_t lines);
void sendRematch(GameState *gameState, bool accept);
void sendSeriesState(GameState *gameState);
void seriesRecordResult(GameState *gameState, bool selfWon);
void seriesOnMatchEnd(GameState *gameState, bool selfWon);
bool seriesWinnerSelf(NetworkState *network);
void applyBroadcast(GameState *gameState, const BroadcastPayload *b);
void netLeaveMatch(GameState *gameState);
void applyRemoteLinesSent(GameState *gameState, uint32_t remoteLinesSent);
void handleNetMessage(GameState *gameState, NetMessage *message, char *payload, size_t payloadLen);
void handlePeerLeft(GameState *gameState);
void generateLobbyCode(char *out, size_t outSize);
#endif
