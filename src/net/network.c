#ifndef WEB_BUILD
#include <enet/enet.h>
#endif
#include <stdio.h>
#ifdef WEB_BUILD
#include <emscripten.h>
EM_JS(void, webnetInit, (void), { window.tetorisuNet && window.tetorisuNet.init(); });
EM_JS(void, webnetHost, (const char *room), { window.tetorisuNet && window.tetorisuNet.host(UTF8ToString(room)); });
EM_JS(void, webnetJoin, (const char *room), { window.tetorisuNet && window.tetorisuNet.join(UTF8ToString(room)); });
EM_JS(void, webnetLeave, (void), { window.tetorisuNet && window.tetorisuNet.leave(); });
EM_JS(void, webnetSend, (const uint8_t *data, int len, int reliable), {
    window.tetorisuNet && window.tetorisuNet.send(new Uint8Array(HEAPU8.buffer, data, len), reliable === 1);
});
EM_JS(int, webnetPoll, (uint8_t *out, int maxLen), {
    if (!window.tetorisuNet) return 0;
    const msg = window.tetorisuNet.recv();
    if (!msg) return 0;
    const n = Math.min(msg.length, maxLen);
    HEAPU8.set(msg, out);
    return n;
});
EM_JS(void, webRandomBytes, (uint8_t *out, int len), {
    const buf = new Uint8Array(len);
    crypto.getRandomValues(buf);
    HEAPU8.set(buf, out);
});
#else
#ifdef _WIN32
#include <process.h>
#else
#include <unistd.h>
#endif
#endif
#include <stdlib.h>
#include <time.h>
#include <stdint.h>
#include <string.h>
#include <math.h>
#include "net/network.h"
#include "model/gameState.h"
#include "view/menu.h"
#include "model/tetorisuLogic.h"
#include "view/preview.h"
#include "shared/definitions.h"
#include "shared/debug.h"
#include "shared/characters.h"
#include "shared/settings.h"
#include "net/profile.h"
#include "view/block.h"
#include "view/hold.h"
#include "model/minos.h"
#include "model/lineSends.h"
#include "view/stats.h"
#define NET_SNAPSHOT_INTERVAL 60
void initializeENet() {
#ifdef WEB_BUILD
    webnetInit();
#else
    if (enet_initialize() != 0) {
        fprintf(stderr, "An error occurred while initializing ENet.\n");
        exit(EXIT_FAILURE);
    }
    atexit(enet_deinitialize);
#endif
}
NetworkState *createNetworkState() {
    NetworkState *networkState = malloc(sizeof(NetworkState));
    networkState->host = NULL;
    networkState->peer = NULL;
    networkState->hostUsername = malloc(25 * sizeof(char));
    networkState->clientUsername = malloc(25 * sizeof(char));
    networkState->hostUsername[0] = '\0';
    networkState->lobbyCode[0] = '\0';
    networkState->clientUsername[0] = '\0';
    networkState->peerUserId[0] = '\0';
    networkState->matchReported = false;
    networkState->peerConnected = false;
    networkState->player = client;
    networkState->tick = 0;
    networkState->lastRemoteLinesSent = 0;
    networkState->lastRemoteTick = 0;
    networkState->lastStateSend = 0;
    networkState->broadcastSeq = 0;
    networkState->lastBroadcastSeq = 0;
    networkState->rematchSelf = false;
    networkState->rematchPeer = false;
    networkState->startLatched = false;
    networkState->seriesFormat = 0;
    networkState->seriesWinsSelf = 0;
    networkState->seriesWinsPeer = 0;
    networkState->inSeries = false;
    networkState->deathHandled = false;
    return networkState;
}
static uint32_t processEntropy(void) {
#ifdef WEB_BUILD
    return 0;
#elif defined(_WIN32)
    return (uint32_t)_getpid();
#else
    return (uint32_t)getpid();
#endif
}
void generateLobbyCode(char *out, size_t outSize) {
    static const char *AL = "ABCDEFGHJKMNPQRSTUVWXYZ23456789";
    size_t alphabetLen = strlen(AL);
    static uint32_t counter = 0;
    uint32_t local = 0;
    uint32_t entropy = (++counter) * 2654435761u;
    uint32_t rnd = 0;
#ifdef WEB_BUILD
    uint8_t bytes[4] = { 0, 0, 0, 0 };
    webRandomBytes(bytes, 4);
    rnd = (uint32_t)bytes[0] | ((uint32_t)bytes[1] << 8) | ((uint32_t)bytes[2] << 16) | ((uint32_t)bytes[3] << 24);
#else
    FILE *f = fopen("/dev/urandom", "rb");
    if (f != NULL) {
        if (fread(&rnd, 1, sizeof(rnd), f) != sizeof(rnd)) rnd = 0;
        fclose(f);
    }
    if (rnd == 0) rnd = processEntropy() ^ (uint32_t)clock() ^ (uint32_t)(uintptr_t)&local;
#endif
    entropy ^= rnd ^ processEntropy();
    size_t n = outSize >= 5 ? 4 : (outSize > 0 ? outSize - 1 : 0);
    for (size_t i = 0; i < n; i++)
        out[i] = AL[((entropy >> (i * 8)) & 0xFFu) % alphabetLen];
    out[n] = '\0';
}
bool createHost(NetworkState *networkState) {
    networkState->player = server;
#ifdef WEB_BUILD
    generateLobbyCode(networkState->lobbyCode, sizeof(networkState->lobbyCode));
    webnetHost(networkState->lobbyCode);
    networkState->peer = (void *)1;
    return true;
#else
    ENetAddress address;
    address.host = ENET_HOST_ANY;
    address.port = 9000;
    networkState->host = enet_host_create(&address, 1, 2, 0, 0);
    if (networkState->host == NULL) {
        fprintf(stderr, "FAILED: enet_host_create() returned NULL (port in use?)\n");
        return false;
    }
    return true;
#endif
}
void createClient(NetworkState *networkState, const char *ipString) {
#ifdef WEB_BUILD
    webnetJoin(ipString);
    networkState->peer = (void *)1;
    return;
#else
    networkState->player = client;
    networkState->host = enet_host_create(NULL, 1, 2, 0, 0);
    if (networkState->host == NULL) {
        fprintf(stderr, "Failed to create ENet host\n");
        exit(1);
    }
    ENetAddress address;
    enet_address_set_host(&address, ipString);
    address.port = 9000;
    ENetPeer *peer = enet_host_connect(networkState->host, &address, 2, 0);
    if (peer == NULL) {
        fprintf(stderr, "Failed to connect\n");
        exit(1);
    }
    printf("Connecting to %s...\n", ipString);
#endif
}
static const uint32_t CELL_STRIDE = sizeof(uint8_t) + sizeof(Color);
static uint32_t checksumCells(const uint8_t *cells, uint32_t cellCount) {
    uint32_t hash = 2166136261u;
    for (uint32_t i = 0; i < cellCount * CELL_STRIDE; i++) {
        hash ^= cells[i];
        hash *= 16777619u;
    }
    return hash;
}
static void fillStateUpdate(GameState *gameState, uint32_t tick, StateUpdate *state) {
    state->tick = tick;
    state->linesSent = (uint32_t)gameState->linesSent;
    Hold *hold = gameState->hold;
    state->holdHasMino = hold->hasMino ? 1 : 0;
    state->holdMinoType = (uint8_t)hold->minoType;
    PreviewCol *previewCol = gameState->previewCol;
    int previewCount = previewCol->size < 8 ? previewCol->size : 8;
    state->previewCount = (uint8_t)previewCount;
    for (int i = 0; i < previewCount; i++) {
        state->previewTypes[i] = (uint8_t)getPreview(previewCol, i)->minoType;
    }
    Mino *mino = gameState->mino;
    Mino *ghost = gameState->ghostMino;
    state->hasMino = mino != NULL ? 1 : 0;
    state->minoType = mino != NULL ? (uint8_t)mino->minoType : 0;
    Block *minoBlocks[4] = { NULL, NULL, NULL, NULL };
    Block *ghostBlocks[4] = { NULL, NULL, NULL, NULL };
    if (mino != NULL) {
        minoBlocks[0] = mino->anchor; minoBlocks[1] = mino->block1;
        minoBlocks[2] = mino->block2; minoBlocks[3] = mino->block3;
    }
    if (ghost != NULL) {
        ghostBlocks[0] = ghost->anchor; ghostBlocks[1] = ghost->block1;
        ghostBlocks[2] = ghost->block2; ghostBlocks[3] = ghost->block3;
    }
    for (int i = 0; i < 4; i++) {
        if (minoBlocks[i] != NULL) {
            state->minoCells[i][0] = (int16_t)minoBlocks[i]->x;
            state->minoCells[i][1] = (int16_t)minoBlocks[i]->y;
        } else {
            state->minoCells[i][0] = -1;
            state->minoCells[i][1] = -1;
        }
        if (ghostBlocks[i] != NULL) {
            state->ghostCells[i][0] = (int16_t)ghostBlocks[i]->x;
            state->ghostCells[i][1] = (int16_t)ghostBlocks[i]->y;
        } else {
            state->ghostCells[i][0] = -1;
            state->ghostCells[i][1] = -1;
        }
    }
}
void applyRemoteLinesSent(GameState *gameState, uint32_t remoteLinesSent) {
    NetworkState *network = gameState->networkState;
    if (remoteLinesSent < network->lastRemoteLinesSent) {
        network->lastRemoteLinesSent = remoteLinesSent;
        return;
    }
    uint32_t delta = remoteLinesSent - network->lastRemoteLinesSent;
    if (delta > 4096) delta = 4096;
    if (delta > 0) gameState->linesToRecieve += (int)delta;
    network->lastRemoteLinesSent = remoteLinesSent;
}
static void applyStateUpdate(GameState *gameState, const StateUpdate *state) {
    applyRemoteLinesSent(gameState, state->linesSent);
    gameState->rightHold->hasMino = state->holdHasMino != 0;
    gameState->rightHold->minoType = (MinoType)state->holdMinoType;
    int previewCount = state->previewCount;
    int maxPreviews = (int)(sizeof(state->previewTypes) / sizeof(state->previewTypes[0]));
    if (previewCount > maxPreviews) previewCount = maxPreviews;
    if (previewCount > gameState->rightPreviewCol->size) previewCount = gameState->rightPreviewCol->size;
    for (int i = 0; i < previewCount; i++) {
        getPreview(gameState->rightPreviewCol, i)->minoType = (MinoType)state->previewTypes[i];
    }
    gameState->hasRemoteMino = state->hasMino != 0;
    gameState->remoteMinoType = state->minoType;
    for (int i = 0; i < 4; i++) {
        gameState->remoteMinoCells[i][0] = state->minoCells[i][0];
        gameState->remoteMinoCells[i][1] = state->minoCells[i][1];
        gameState->remoteGhostCells[i][0] = state->ghostCells[i][0];
        gameState->remoteGhostCells[i][1] = state->ghostCells[i][1];
    }
}
static void applySnapshot(GameState *gameState, const Snapshot *snapshot, const char *payload) {
    Board *rightBoard = gameState->boards->rightBoard;
    int width = rightBoard->xBlocks;
    for (uint32_t i = 0; i < snapshot->cellCount && i < (uint32_t)(rightBoard->xBlocks * rightBoard->yBlocks); i++) {
        Block *block = getBlock(rightBoard, i % width, i / width);
        block->occupied = payload[i * CELL_STRIDE] != 0;
        memcpy(&block->color, payload + i * CELL_STRIDE + 1, sizeof(Color));
    }
}
void handleNetMessage(GameState *gameState, NetMessage *message, char *payload, size_t payloadLen) {
    NetworkState *network = gameState->networkState;
    dbgLog("net msg type=%d len=%u", (int)message->type, (unsigned)payloadLen);
    switch (message->type) {
        case MSG_START: {
            if (payloadLen < sizeof(uint32_t)) break;
            uint32_t seed;
            memcpy(&seed, payload, sizeof(uint32_t));
            srand(seed);
            network->lastRemoteLinesSent = 0;
            network->lastRemoteTick = 0;
            network->matchReported = false;
            network->rematchSelf = false;
            network->rematchPeer = false;
            network->startLatched = false;
            network->deathHandled = false;
            uint8_t format = payloadLen >= sizeof(uint32_t) + 1 ? (uint8_t)payload[sizeof(uint32_t)] : 0;
            if (format > 0) {
                if (!network->inSeries) {
                    network->seriesWinsSelf = 0;
                    network->seriesWinsPeer = 0;
                }
                network->seriesFormat = format;
                network->inSeries = true;
            }
            float savedCharge = gameState->abilityCharge;
            float savedCdA = gameState->cooldownA, savedCdS = gameState->cooldownS, savedCdD = gameState->cooldownD;
            {
                CharacterDef cd;
                getPredefinedCharacter(gameState->menuState->mpCharMenu->selfChar, &cd);
                applyCharacter(gameState, &cd);
            }
            if (network->inSeries) {
                gameState->abilityCharge = fminf(100.0f, savedCharge * 0.9f);
                gameState->cooldownA = savedCdA;
                gameState->cooldownS = savedCdS;
                gameState->cooldownD = savedCdD;
            }
            gameState->menuState->whichMenu = multiplayerMenu;
            gameState->countdown = 3.0f;
            gameState->countdownStage = 0;
            {
                Board *board = gameState->boards->leftBoard;
                Settings *settings = gameState->settings;
                for (int x = 0; x < board->xBlocks; x++)
                    for (int y = 0; y < board->yBlocks; y++) {
                        Block *block = getBlock(board, x, y);
                        block->occupied = false;
                        block->color = (y < BUFFER_ROWS) ? settings->TopRowsColor : settings->BoardColor;
                    }
            }
            if (gameState->bags != NULL) {
                freeBags(gameState->bags);
                gameState->bags = NULL;
            }
            gameState->bags = createBags();
            if (gameState->mino != NULL) {
                freeMino(gameState->mino);
                gameState->mino = NULL;
            }
            if (gameState->ghostMino != NULL) {
                freeMino(gameState->ghostMino);
                gameState->ghostMino = NULL;
            }
            spawnMinoNoDelete(gameState);
            spawnGhostMinoNoDelete(gameState);
            updatePreviewCol(gameState->previewCol, gameState->bags);
            break;
        }
        case MSG_INPUT: {
            InputEvent *event = (InputEvent *)payload;
            if (network->player == server && network->peer != NULL) {
            }
            (void)event;
            break;
        }
        case MSG_STATE: {
            if (payloadLen < sizeof(StateUpdate)) break;
            const StateUpdate *state = (const StateUpdate *)payload;
            if (state->tick <= network->lastRemoteTick) break;
            network->lastRemoteTick = state->tick;
            applyStateUpdate(gameState, state);
            break;
        }
        case MSG_SNAPSHOT: {
            if (payloadLen < sizeof(Snapshot)) break;
            Snapshot *snapshot = (Snapshot *)payload;
            char *cells = payload + sizeof(Snapshot);
            uint32_t boardCells = (uint32_t)(gameState->boards->rightBoard->xBlocks * gameState->boards->rightBoard->yBlocks);
            if (snapshot->cellCount > boardCells) snapshot->cellCount = boardCells;
            uint32_t avail = (uint32_t)((payloadLen - sizeof(Snapshot)) / CELL_STRIDE);
            if (snapshot->cellCount > avail) snapshot->cellCount = avail;
            uint32_t actual = checksumCells((const uint8_t *)cells, snapshot->cellCount);
            if (actual != snapshot->checksum) {
                printf("Snapshot checksum mismatch (got %u, want %u)\n", actual, snapshot->checksum);
            }
            applySnapshot(gameState, snapshot, cells);
            break;
        }
        case MSG_HELLO: {
            if (payloadLen < 25) break;
            char name[25];
            memcpy(name, payload, 25);
            name[24] = '\0';
            bool nameOk = name[0] != '\0';
            for (int i = 0; name[i] && nameOk; i++) {
                unsigned char c = (unsigned char)name[i];
                if (c < 32 || c > 126) nameOk = false;
            }
            if (!nameOk) snprintf(name, sizeof(name), "player");
            if (network->player == server) snprintf(network->clientUsername, 25, "%s", name);
            else snprintf(network->hostUsername, 25, "%s", name);
            network->peerUserId[0] = '\0';
            if (payloadLen >= 25 + 8) {
                size_t off = offsetof(HelloPayload, userId);
                size_t avail = payloadLen > off ? payloadLen - off : 0;
                size_t n = avail < 63 ? avail : 63;
                char uid[64];
                memcpy(uid, payload + off, n);
                uid[n] = '\0';
                size_t ulen = strnlen(uid, n);
                bool valid = ulen >= 8;
                for (size_t i = 0; i < ulen && valid; i++) {
                    char c = uid[i];
                    bool ok = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') ||
                              (c >= 'A' && c <= 'F') || c == '-';
                    if (!ok) valid = false;
                }
                if (valid) snprintf(network->peerUserId, sizeof(network->peerUserId), "%s", uid);
            }
            dbgLog("peer hello, name=%s", name);
            break;
        }
        case MSG_RESULT: {
            if (payloadLen < 1) break;
            bool senderWon = payload[0] != 0;
            if (network->player == server &&
                gameState->menuState->whichMenu == multiplayerMenu && !network->matchReported) {
                network->matchReported = true;
                AccountState *account = gameState->account;
                if (account != NULL && account->session.valid && account->profileLoaded &&
                    network->peerUserId[0] != '\0') {
                    accountReportMatchResult(account, network->peerUserId, !senderWon);
                    dbgLog("match reported via MSG_RESULT: %s", account->statusMsg);
                }
                seriesRecordResult(gameState, !senderWon);
                sendSeriesState(gameState);
            }
            break;
        }
        case MSG_BROADCAST: {
            if (payloadLen < sizeof(BroadcastPayload)) break;
            BroadcastPayload *b = (BroadcastPayload *)payload;
            if (b->seq <= network->lastBroadcastSeq) break;
            network->lastBroadcastSeq = b->seq;
            applyBroadcast(gameState, b);
            break;
        }
        case MSG_REMATCH: {
            if (payloadLen < 1) break;
            bool accept = payload[0] != 0;
            bool wasBoth = network->rematchSelf && network->rematchPeer;
            network->rematchPeer = accept;
            if (!accept && network->rematchSelf) sendBroadcast(gameState, BCAST_EMOTE, 0);
            if (accept && network->rematchSelf && !wasBoth && network->player == server &&
                !network->startLatched) {
                network->startLatched = true;
                sendSeriesState(gameState);
                sendStart(gameState);
            }
            break;
        }
        case MSG_SERIES: {
            if (payloadLen < sizeof(SeriesPayload)) break;
            SeriesPayload *sp = (SeriesPayload *)payload;
            if (sp->format > 0) {
                if (!network->inSeries) {
                    network->seriesWinsSelf = 0;
                    network->seriesWinsPeer = 0;
                }
                network->seriesFormat = sp->format;
                network->inSeries = true;
            }
            if (network->player == server) {
                network->seriesWinsSelf = sp->hostWins;
                network->seriesWinsPeer = sp->clientWins;
            } else {
                network->seriesWinsSelf = sp->clientWins;
                network->seriesWinsPeer = sp->hostWins;
            }
            break;
        }
        case MSG_CHARSELECT: {
            enterMpCharMenu(gameState->menuState);
            break;
        }
        case MSG_CHAR_PICK: {
            if (payloadLen < 1) break;
            gameState->menuState->mpCharMenu->peerChar = (int)payload[0];
            break;
        }
        case MSG_READY: {
            MpCharMenu *mcm = gameState->menuState->mpCharMenu;
            bool wasReady = mcm->peerReady;
            mcm->peerReady = true;
            if (!wasReady && mcm->selfReady && network->player == server) sendStart(gameState);
            break;
        }
        default:
            printf("Unknown message type: %d\n", message->type);
    }
}
void pollNetworkEvents(GameState *gameState) {
    NetworkState *network = gameState->networkState;
#ifndef WEB_BUILD
    if (network->host == NULL) return;
#endif
    network->tick++;
    if (network->peer != NULL) {
        double now = GetTime();
        if (now - network->lastStateSend >= 1.0 / 60.0) {
            sendState(gameState);
            network->lastStateSend = now;
        }
        if (network->tick % NET_SNAPSHOT_INTERVAL == 0) {
            sendSnapshot(gameState);
        }
    }
#ifdef WEB_BUILD
    char pkt[8192];
    int n;
    while ((n = webnetPoll((uint8_t *)pkt, sizeof(pkt))) > 0) {
        if (n >= (int)sizeof(NetMessage)) {
            NetMessage *message = (NetMessage *)pkt;
            handleNetMessage(gameState, message, pkt + sizeof(NetMessage), n - sizeof(NetMessage));
        }
    }
    return;
#else
    ENetEvent event;
    while (enet_host_service(network->host, &event, 0) > 0) {
        switch (event.type) {
            case ENET_EVENT_TYPE_CONNECT:
                printf("Peer connected on channel: %d\n", event.channelID);
                dbgLog("peer connected (enet)");
                network->peer = event.peer;
                network->peerConnected = true;
                sendHello(gameState);
                break;
            case ENET_EVENT_TYPE_DISCONNECT:
                printf("Peer disconnected\n");
                dbgLog("peer disconnected (enet)");
                handlePeerLeft(gameState);
                break;
            case ENET_EVENT_TYPE_RECEIVE: {
                ENetPacket *packet = event.packet;
                if (packet->dataLength >= sizeof(NetMessage)) {
                    NetMessage *message = (NetMessage *)packet->data;
                    char *payload = (char *)packet->data + sizeof(NetMessage);
                    handleNetMessage(gameState, message, payload, packet->dataLength - sizeof(NetMessage));
                }
                enet_packet_destroy(packet);
                break;
            }
            default:
                break;
        }
    }
#endif
}
void freeNetworkState(NetworkState *network) {
#ifdef WEB_BUILD
    webnetLeave();
#else
    if (network->host != NULL) enet_host_destroy(network->host);
#endif
    free(network->hostUsername);
    free(network->clientUsername);
    free(network);
}
static void sendPacket(NetworkState *network, uint8_t channel, NetMessage *header, const void *payload, size_t payloadSize) {
    if (network->peer == NULL) return;
#ifdef WEB_BUILD
    size_t totalSize = sizeof(NetMessage) + payloadSize;
    char *packet = malloc(totalSize);
    memcpy(packet, header, sizeof(NetMessage));
    if (payloadSize > 0) memcpy(packet + sizeof(NetMessage), payload, payloadSize);
    webnetSend((const uint8_t *)packet, (int)totalSize, channel == NET_CHANNEL_RELIABLE);
    free(packet);
    return;
#else
    size_t totalSize = sizeof(NetMessage) + payloadSize;
    char *packet = malloc(totalSize);
    memcpy(packet, header, sizeof(NetMessage));
    if (payloadSize > 0) memcpy(packet + sizeof(NetMessage), payload, payloadSize);
    ENetPacket *enetPacket = enet_packet_create(
        packet,
        totalSize,
        channel == NET_CHANNEL_RELIABLE ? ENET_PACKET_FLAG_RELIABLE : 0
    );
    enet_peer_send(network->peer, channel, enetPacket);
    enet_host_flush(network->host);
    free(packet);
#endif
}
static void reportMatch(GameState *gameState, bool won) {
    NetworkState *network = gameState->networkState;
    AccountState *account = gameState->account;
    if (account != NULL && account->session.guest) return;
    if (isGuestId(network->peerUserId)) return;
    if (account != NULL && account->session.valid && account->profileLoaded &&
        network->peerUserId[0] != '\0') {
        accountReportMatchResult(account, network->peerUserId, won);
        dbgLog("match reported: %s", account->statusMsg);
    }
}
void handlePeerLeft(GameState *gameState) {
    NetworkState *network = gameState->networkState;
    bool wasConnected = network->peerConnected || network->peer != NULL;
    network->peer = NULL;
    network->peerConnected = false;
    if (wasConnected && gameState->menuState->whichMenu == multiplayerMenu && !network->matchReported) {
        network->matchReported = true;
        if (network->player == server) {
            if (network->inSeries) {
                if (network->seriesWinsSelf > network->seriesWinsPeer) reportMatch(gameState, true);
                else if (network->seriesWinsSelf < network->seriesWinsPeer) reportMatch(gameState, false);
            } else {
                reportMatch(gameState, true);
            }
        }
    }
    network->inSeries = false;
    network->rematchSelf = false;
    network->rematchPeer = false;
    network->startLatched = false;
    if (gameState->menuState->whichMenu == multiplayerMenu) {
        gameState->menuState->whichMenu = onlineMenu;
        gameState->menuState->leaderboardStale = true;
    }
}
void sendResult(GameState *gameState, bool winnerIsSender) {
    uint8_t flag = winnerIsSender ? 1 : 0;
    NetMessage header = { MSG_RESULT, 1 };
    sendPacket(gameState->networkState, NET_CHANNEL_RELIABLE, &header, &flag, 1);
}
void netLeaveMatch(GameState *gameState) {
    NetworkState *network = gameState->networkState;
    network->rematchSelf = false;
    network->rematchPeer = false;
    network->startLatched = false;
    network->inSeries = false;
    if (network->peer == NULL || network->matchReported) return;
    if (gameState->menuState->whichMenu != multiplayerMenu) return;
    network->matchReported = true;
    if (network->player == server) reportMatch(gameState, false);
    else sendResult(gameState, false);
}
void sendHello(GameState *gameState) {
    NetworkState *network = gameState->networkState;
    const char *name = network->player == server ? network->hostUsername : network->clientUsername;
    HelloPayload hello;
    memset(&hello, 0, sizeof(hello));
    snprintf(hello.name, sizeof(hello.name), "%s", name);
    if (gameState->account != NULL)
        snprintf(hello.userId, sizeof(hello.userId), "%s", gameState->account->session.userId);
    NetMessage header = { MSG_HELLO, sizeof(HelloPayload) };
    sendPacket(network, NET_CHANNEL_RELIABLE, &header, &hello, sizeof(HelloPayload));
}
void sendCharSelect(GameState *gameState) {
    NetMessage header = { MSG_CHARSELECT, 0 };
    sendPacket(gameState->networkState, NET_CHANNEL_RELIABLE, &header, NULL, 0);
}
void sendCharPick(GameState *gameState, int characterId) {
    uint8_t id = (uint8_t)characterId;
    NetMessage header = { MSG_CHAR_PICK, 1 };
    sendPacket(gameState->networkState, NET_CHANNEL_RELIABLE, &header, &id, 1);
}
void sendReady(GameState *gameState) {
    NetMessage header = { MSG_READY, 0 };
    sendPacket(gameState->networkState, NET_CHANNEL_RELIABLE, &header, NULL, 0);
}
void sendStart(GameState *gameState) {
    NetworkState *network = gameState->networkState;
    uint32_t rngSeed = (uint32_t)time(NULL);
    network->lastRemoteLinesSent = 0;
    network->lastRemoteTick = 0;
    network->matchReported = false;
    if (network->seriesFormat > 0) {
        if (!network->inSeries) {
            network->seriesWinsSelf = 0;
            network->seriesWinsPeer = 0;
        }
        network->inSeries = true;
    }
    float savedCharge = gameState->abilityCharge;
    float savedCdA = gameState->cooldownA, savedCdS = gameState->cooldownS, savedCdD = gameState->cooldownD;
    {
        CharacterDef cd;
        getPredefinedCharacter(gameState->menuState->mpCharMenu->selfChar, &cd);
        applyCharacter(gameState, &cd);
    }
    if (network->inSeries) {
        gameState->abilityCharge = fminf(100.0f, savedCharge * 0.9f);
        gameState->cooldownA = savedCdA;
        gameState->cooldownS = savedCdS;
        gameState->cooldownD = savedCdD;
    }
    gameState->menuState->whichMenu = multiplayerMenu;
    gameState->countdown = 3.0f;
    gameState->countdownStage = 0;
    uint8_t payload[sizeof(uint32_t) + 1];
    memcpy(payload, &rngSeed, sizeof(uint32_t));
    payload[sizeof(uint32_t)] = network->seriesFormat;
    NetMessage header = { MSG_START, sizeof(payload) };
    sendPacket(network, NET_CHANNEL_RELIABLE, &header, payload, sizeof(payload));
    srand(rngSeed);
    if (gameState->bags != NULL) freeBags(gameState->bags);
    gameState->bags = createBags();
    if (gameState->mino != NULL) {
        freeMino(gameState->mino);
        gameState->mino = NULL;
    }
    if (gameState->ghostMino != NULL) {
        freeMino(gameState->ghostMino);
        gameState->ghostMino = NULL;
    }
    spawnMinoNoDelete(gameState);
    spawnGhostMinoNoDelete(gameState);
    updatePreviewCol(gameState->previewCol, gameState->bags);
    network->rematchSelf = false;
    network->rematchPeer = false;
    network->startLatched = false;
    network->deathHandled = false;
}
void applyBroadcast(GameState *gameState, const BroadcastPayload *b) {
    char name[25];
    memcpy(name, b->name, 25);
    name[24] = '\0';
    char text[72];
    if (b->event == BCAST_PARRY) {
        snprintf(text, sizeof(text), "%s parried %d lines!", name, (int)b->lines);
        gameState->remoteParryFlash = 0.6f;
        tickerPush(gameState, BCAST_PARRY, text);
    } else if (b->event == BCAST_LASTSTAND) {
        snprintf(text, sizeof(text), "%s - LAST STAND", name);
        gameState->remoteLastStandFx = LASTSTAND_DURATION;
        tickerPush(gameState, BCAST_LASTSTAND, text);
    } else {
        snprintf(text, sizeof(text), "%s: good duel", name);
        tickerPush(gameState, BCAST_EMOTE, text);
    }
}
void sendBroadcast(GameState *gameState, uint8_t event, uint8_t lines) {
    NetworkState *network = gameState->networkState;
    BroadcastPayload b;
    memset(&b, 0, sizeof(b));
    b.seq = ++network->broadcastSeq;
    b.event = event;
    b.lines = lines;
    const char *name = network->player == server ? network->hostUsername : network->clientUsername;
    snprintf(b.name, sizeof(b.name), "%s", name != NULL ? name : "player");
    network->lastBroadcastSeq = b.seq;
    applyBroadcast(gameState, &b);
    if (network->peer == NULL) return;
    NetMessage header = { MSG_BROADCAST, sizeof(BroadcastPayload) };
    sendPacket(network, NET_CHANNEL_RELIABLE, &header, &b, sizeof(BroadcastPayload));
}
void sendRematch(GameState *gameState, bool accept) {
    uint8_t flag = accept ? 1 : 0;
    NetMessage header = { MSG_REMATCH, 1 };
    sendPacket(gameState->networkState, NET_CHANNEL_RELIABLE, &header, &flag, 1);
}
bool seriesWinnerSelf(NetworkState *network) {
    return network->seriesWinsSelf > network->seriesWinsPeer;
}
void seriesOnMatchEnd(GameState *gameState, bool selfWon) {
    NetworkState *network = gameState->networkState;
    if (network->inSeries) {
        seriesRecordResult(gameState, selfWon);
        sendSeriesState(gameState);
    }
    if (network->player == client && network->peer != NULL && !network->matchReported)
        sendResult(gameState, selfWon);
}
void seriesRecordResult(GameState *gameState, bool selfWon) {
    NetworkState *network = gameState->networkState;
    if (!network->inSeries || network->seriesFormat == 0) return;
    if (selfWon) network->seriesWinsSelf++;
    else network->seriesWinsPeer++;
    if (network->seriesWinsSelf * 2 > network->seriesFormat ||
        network->seriesWinsPeer * 2 > network->seriesFormat)
        network->inSeries = false;
}
void sendSeriesState(GameState *gameState) {
    NetworkState *network = gameState->networkState;
    SeriesPayload sp;
    sp.format = network->seriesFormat;
    sp.hostWins = network->player == server ? network->seriesWinsSelf : network->seriesWinsPeer;
    sp.clientWins = network->player == server ? network->seriesWinsPeer : network->seriesWinsSelf;
    sp.lastWinner = 0;
    NetMessage header = { MSG_SERIES, sizeof(SeriesPayload) };
    sendPacket(network, NET_CHANNEL_RELIABLE, &header, &sp, sizeof(SeriesPayload));
}
void sendInput(GameState *gameState, InputAction action) {
    NetworkState *network = gameState->networkState;
    if (network->peer == NULL || action == INPUT_NONE) return;
    InputEvent event = { network->tick, (uint8_t)action };
    NetMessage header = { MSG_INPUT, sizeof(InputEvent) };
    sendPacket(network, NET_CHANNEL_UNRELIABLE, &header, &event, sizeof(InputEvent));
}
void sendState(GameState *gameState) {
    NetworkState *network = gameState->networkState;
    if (network->peer == NULL) return;
    StateUpdate state;
    fillStateUpdate(gameState, network->tick, &state);
    NetMessage header = { MSG_STATE, sizeof(StateUpdate) };
    sendPacket(network, NET_CHANNEL_UNRELIABLE, &header, &state, sizeof(StateUpdate));
}
void sendSnapshot(GameState *gameState) {
    NetworkState *network = gameState->networkState;
    Board *board = gameState->boards->leftBoard;
    int width = gameState->settings->GridWidth;
    uint32_t cellCount = (uint32_t)(board->xBlocks * board->yBlocks);
    size_t cellsSize = cellCount * (sizeof(uint8_t) + sizeof(Color));
    char *payload = malloc(sizeof(Snapshot) + cellsSize);
    Snapshot *snapshot = (Snapshot *)payload;
    snapshot->tick = network->tick;
    snapshot->cellCount = cellCount;
    char *cells = payload + sizeof(Snapshot);
    for (uint32_t i = 0; i < cellCount; i++) {
        Block *block = getBlock(board, i % width, i / width);
        cells[i * CELL_STRIDE] = block->occupied ? 1 : 0;
        memcpy(cells + i * CELL_STRIDE + 1, &block->color, sizeof(Color));
    }
    snapshot->checksum = checksumCells((const uint8_t *)cells, cellCount);
    NetMessage header = { MSG_SNAPSHOT, (uint32_t)(sizeof(Snapshot) + cellsSize) };
    sendPacket(network, NET_CHANNEL_RELIABLE, &header, payload, sizeof(Snapshot) + cellsSize);
    free(payload);
}
