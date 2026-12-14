#ifndef NETWORK_H
#define NETWORK_H

#include <enet/enet.h>
#include <stdint.h>

typedef struct NetworkState NetworkState;
typedef struct GameState GameState;

typedef enum MessageType {
    MSG_START = 1,  // reliable:   payload = uint32 rng seed
    MSG_INPUT,      // unreliable: payload = InputEvent
    MSG_STATE,      // unreliable: payload = StateUpdate (live mino/ghost/preview/hold, every tick)
    MSG_SNAPSHOT    // reliable:   payload = Snapshot + per-cell (uint8 occupied, Color color)
} MessageType;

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
    int32_t linesToRecieve;
    uint32_t cellCount;
} Snapshot;

typedef enum Player {
    server,
    client
} Player;

struct NetworkState {
    ENetHost *host;           // your local endpoint
    ENetPeer *peer;           // connection to the other player (NULL if not connected yet)
    char *hostUsername;
    char *clientUsername;
    Player player;            // server or client
    uint32_t tick;            // local frame counter, drives snapshot interval
    double lastStateSend;     // GetTime() of last MSG_STATE, keeps live updates at 60 Hz regardless of framerate
};

void initializeENet();
NetworkState *createNetworkState();
void createHost(NetworkState *networkState);
void createClient(NetworkState *networkState, const char *ipString);

void pollNetworkEvents(GameState *gameState);

void freeNetworkState(NetworkState *network);

void sendStart(GameState *gameState);
void sendInput(GameState *gameState, InputAction action);
void sendState(GameState *gameState);
void sendSnapshot(GameState *gameState);

void lobbyChat(GameState *gameState);

#endif
