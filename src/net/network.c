#ifndef WEB_BUILD
#include <enet/enet.h>
#endif
#include "view/theme.h"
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
#include "model/fuse.h"
#include "model/finale.h"
#include "model/abilities.h"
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
#include "model/surge.h"
#include "view/stats.h"
#include "net/series.h"
#include "net/chat.h"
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
    NetworkState *networkState = calloc(1, sizeof(NetworkState));
    networkState->lastRemoteSurgeSerial = -1;
    networkState->hostUsername = calloc(25, sizeof(char));
    networkState->clientUsername = calloc(25, sizeof(char));
    networkState->player = client;
    seriesInit(&networkState->series);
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
void netRandomBytes(uint8_t *out, size_t n) {
#ifdef WEB_BUILD
    webRandomBytes(out, (int)n);
#else
    size_t got = 0;
    FILE *f = fopen("/dev/urandom", "rb");
    if (f != NULL) {
        got = fread(out, 1, n, f);
        fclose(f);
    }
    static uint32_t counter = 0;
    uint32_t x = processEntropy() ^ (uint32_t)clock() ^ (uint32_t)time(NULL) ^ (++counter * 2654435761u);
    for (size_t i = got; i < n; i++) {
        x ^= x << 13; x ^= x >> 17; x ^= x << 5;
        out[i] = (uint8_t)x;
    }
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
    seriesCancel(&networkState->series);
    networkState->peerConnected = false;
    networkState->clientUsername[0] = '\0';
    networkState->peerUserId[0] = '\0';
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
    networkState->player = client;
    seriesCancel(&networkState->series);
    networkState->series.formatClock = 0;
    networkState->hostUsername[0] = '\0';
#ifdef WEB_BUILD
    {
        // the room code, as the shell normalises it (the joiner's chat greeting)
        int k = 0;
        for (const char *p = ipString; *p && k < JOIN_CODE_LEN; p++) {
            char c = *p;
            if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
            if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) networkState->lobbyCode[k++] = c;
        }
        networkState->lobbyCode[k] = '\0';
    }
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
    memset(state, 0, sizeof(*state));
    state->tick = tick;
    state->round = gameState->networkState->series.round;
    state->roundSeed = gameState->networkState->roundSeed;
    state->linesSent = (uint32_t)gameState->linesSent;
    int incoming = gameState->linesToRecieve;
    state->incoming = (uint8_t)(incoming < 0 ? 0 : (incoming > 255 ? 255 : incoming));
    float gf = incoming > 0 ? garbageBarFraction(gameState) : 0.0f;
    state->garbageQ = (uint8_t)lroundf(gf * 255.0f);
    float st = gameState->staminaMax > 0 ? gameState->stamina / gameState->staminaMax : 0.0f;
    st = st < 0 ? 0 : (st > 1 ? 1 : st);
    state->staminaQ = (uint8_t)lroundf(st * 255.0f);
    state->meterFlags = gameState->garbageEdgeGlow ? 1 : 0;
    netEncodeZen(gameState, state);
    netEncodeSurge(gameState, state);
    netEncodeStall(gameState, state);
    netEncodeLand(gameState, state);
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
static void applyRemoteLines(GameState *gameState, uint32_t remoteLinesSent, bool hasSurge,
                             const StateUpdate *state) {
    NetworkState *network = gameState->networkState;
    if (remoteLinesSent < network->lastRemoteLinesSent) {
        network->lastRemoteLinesSent = remoteLinesSent;
        return;
    }
    uint32_t delta = remoteLinesSent - network->lastRemoteLinesSent;
    if (delta > 4096) delta = 4096;
    network->lastRemoteLinesSent = remoteLinesSent;
    if (!hasSurge) {
        garbageAdd(gameState, (int)delta);
        return;
    }
    int seg[SURGE_SEGMENTS];
    for (int i = 0; i < SURGE_SEGMENTS; i++) seg[i] = state->surgeSeg[i];
    deliverRemoteAttack(gameState, (int)delta, state->surgeSerial, seg, &network->lastRemoteSurgeSerial);
}
void applyRemoteLinesSent(GameState *gameState, uint32_t remoteLinesSent) {
    applyRemoteLines(gameState, remoteLinesSent, false, NULL);
}
void netEncodeSurge(const GameState *gameState, StateUpdate *state) {
    int b = gameState->b2b + 1;
    state->b2bQ = (uint8_t)(b < 0 ? 0 : (b > 255 ? 255 : b));
    state->surgeSerial = (uint8_t)(gameState->surgeSerial & 0xff);
    for (int i = 0; i < SURGE_SEGMENTS; i++) {
        int v = gameState->surgeSentSeg[i];
        state->surgeSeg[i] = (uint8_t)(v < 0 ? 0 : (v > 255 ? 255 : v));
    }
}
void applyRemoteAttack(GameState *gameState, const StateUpdate *state, bool hasSurge) {
    applyRemoteLines(gameState, state->linesSent, hasSurge, state);
    gameState->remoteB2bKnown = hasSurge;
    gameState->remoteB2b = hasSurge ? (int)state->b2bQ - 1 : B2B_NONE;
    if (hasSurge && (int)state->surgeSerial != (gameState->remoteSurgeSerial & 0xff)) {
        gameState->remoteSurgeSerial = state->surgeSerial;
        for (int i = 0; i < SURGE_SEGMENTS; i++) gameState->remoteSurgeSeg[i] = state->surgeSeg[i];
    }
}
void netEncodeZen(const GameState *gameState, StateUpdate *state) {
    state->zenFlags = (uint8_t)((gameState->zoneActive ? ZEN_FLAG_ACTIVE : 0) |
                                (zenIntensified(gameState) ? ZEN_FLAG_TIER : 0));
    int lines = gameState->zoneActive ? gameState->zoneLines : 0;
    state->zenLines = (uint8_t)(lines < 0 ? 0 : (lines > 255 ? 255 : lines));
    state->zenTimeQ = (uint8_t)lroundf(zenTimeFraction(gameState) * 255.0f);
}
void netDecodeZen(GameState *gameState, const StateUpdate *state, bool hasZen) {
    gameState->remoteZenKnown = hasZen;
    bool active = hasZen && (state->zenFlags & ZEN_FLAG_ACTIVE) != 0;
    gameState->remoteZenActive = active;
    gameState->remoteZenLines = active ? state->zenLines : 0;
    gameState->remoteZenFrac = active ? state->zenTimeQ / 255.0f : 0.0f;
}
void netEncodeStall(const GameState *gameState, StateUpdate *state) {
    state->fuseQ = fuseEncode(gameState);
    int step = gameState->finale.step;
    state->finaleStep = (uint8_t)(step < 0 ? 0 : (step > 255 ? 255 : step));
    long q = lroundf(gameState->elapsedTime * 10.0f);
    if (q < 0) q = 0;
    if (q > 65535) q = 65535;
    state->finaleClockQ[0] = (uint8_t)(q & 0xff);
    state->finaleClockQ[1] = (uint8_t)(q >> 8);
}
void netDecodeStall(GameState *gameState, const StateUpdate *state, bool hasFuse, bool hasFinale) {
    gameState->fuse.remoteKnown = hasFuse;
    gameState->fuse.remoteFrac = hasFuse ? fuseDecode(state->fuseQ) : -1.0f;
    gameState->finale.peerKnown = hasFinale;
    if (!hasFinale) return;
    // the joiner runs the finale on the host's clock
    NetworkState *network = gameState->networkState;
    if (network != NULL && network->player == client && gameState->countdown <= 0) {
        float host = (state->finaleClockQ[0] | (state->finaleClockQ[1] << 8)) / 10.0f;
        gameState->finale.hostOffset = host - gameState->elapsedTime;
    }
}
void netEncodeLand(const GameState *gameState, StateUpdate *state) {
    state->landSerial = (uint8_t)(gameState->garbageLandSerial & 0xff);
    int n = gameState->garbageLandLines;
    state->landLines = (uint8_t)(n < 0 ? 0 : (n > 255 ? 255 : n));
}
void netDecodeLand(GameState *gameState, const StateUpdate *state, bool hasLand) {
    gameState->remoteLandKnown = hasLand;
    if (!hasLand) return;
    gameState->remoteLandSerial = state->landSerial;
    gameState->remoteLandLines = state->landLines;
}
float netFinaleClock(const GameState *gameState) {
    const NetworkState *network = gameState->networkState;
    float clock = gameState->elapsedTime;
    if (network != NULL && network->player == client) clock += gameState->finale.hostOffset;
    return clock;
}
static void applyStateUpdate(GameState *gameState, const StateUpdate *state, bool hasMeters, bool hasZen,
                             bool hasSurge, bool hasFuse, bool hasFinale, bool hasLand) {
    applyRemoteAttack(gameState, state, hasSurge);
    netDecodeStall(gameState, state, hasFuse, hasFinale);
    netDecodeLand(gameState, state, hasLand);
    netDecodeZen(gameState, state, hasZen);
    gameState->remoteMeterKnown = hasMeters;
    if (hasMeters) {
        gameState->remoteIncoming = state->incoming;
        gameState->remoteGarbageFrac = state->garbageQ / 255.0f;
        gameState->remoteStamina = state->staminaQ / 255.0f;
        gameState->remoteFinalSecond = (state->meterFlags & 1) != 0;
    }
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
static NetSendHook g_sendHook = NULL;
void netSetSendHook(NetSendHook hook) { g_sendHook = hook; }
static void sendPacket(NetworkState *network, uint8_t channel, NetMessage *header, const void *payload, size_t payloadSize) {
    if (g_sendHook != NULL) {
        g_sendHook(network, header->type, payload, payloadSize);
        return;
    }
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
int netSelfSide(const NetworkState *network) {
    return network->player == server ? SERIES_SIDE_HOST : SERIES_SIDE_CLIENT;
}
int netWinsSelf(const NetworkState *network) {
    return network->series.wins[netSelfSide(network)];
}
int netWinsPeer(const NetworkState *network) {
    return network->series.wins[1 - netSelfSide(network)];
}
bool netRoundLive(const NetworkState *network) {
    return network->series.phase == MATCH_PLAYING;
}
static uint16_t readU16(const uint8_t b[2]) { return (uint16_t)(b[0] | (b[1] << 8)); }
static void writeU16(uint8_t b[2], uint16_t v) { b[0] = (uint8_t)(v & 0xFF); b[1] = (uint8_t)(v >> 8); }
static uint32_t readU32(const uint8_t b[4]) {
    return (uint32_t)b[0] | ((uint32_t)b[1] << 8) | ((uint32_t)b[2] << 16) | ((uint32_t)b[3] << 24);
}
static void writeU32(uint8_t b[4], uint32_t v) {
    for (int i = 0; i < 4; i++) b[i] = (uint8_t)(v >> (8 * i));
}
static bool validCharacter(int id) {
    return id == CHARACTER_JIAWEI || id == CHARACTER_LISA || id == CHARACTER_BLANK;
}
static void clearRightBoard(GameState *gameState) {
    Board *board = gameState->boards->rightBoard;
    for (int x = 0; x < board->xBlocks; x++)
        for (int y = 0; y < board->yBlocks; y++) {
            Block *block = getBlock(board, x, y);
            block->occupied = false;
            block->color = (y < BUFFER_ROWS) ? THEME_WELL_FADE : THEME_WELL;
        }
    gameState->hasRemoteMino = false;
    gameState->rightHold->hasMino = false;
}
void netApplyStart(GameState *gameState, uint32_t seed, uint8_t format, uint8_t round) {
    NetworkState *network = gameState->networkState;
    MenuState *menu = gameState->menuState;
    if (round == 0) round = 1;
    if (round == 1) {
        seriesBegin(&network->series, format);
        network->matchReported = false;
    } else if (seriesValidFormat(format)) {
        network->series.format = format;
    }
    // F5: later rounds of a series keep 90% of the charge and the cooldowns
    float charge = gameState->abilityCharge;
    float cdA = gameState->cooldownA, cdS = gameState->cooldownS, cdD = gameState->cooldownD;
    CharacterDef cd;
    getPredefinedCharacter(menu->mpCharMenu->selfChar, &cd);
    applyCharacter(gameState, &cd);
    gameState->fuse.enabled = true;     // W-360: online is versus: the incense fuse
    gameState->finale.enabled = true;   // W-361: and the finale (once the peer's packets show it has one)
    if (round == 1) gameState->finale.peerKnown = false;
    resetGameSeeded(gameState, seed);
    if (round > 1) {
        gameState->abilityCharge = fminf(ABILITY_CHARGE_MAX, charge * 0.9f);
        gameState->cooldownA = cdA;
        gameState->cooldownS = cdS;
        gameState->cooldownD = cdD;
    }
    clearRightBoard(gameState);
    network->lastRemoteLinesSent = 0;
    network->lastRemoteSurgeSerial = -1;
    network->roundSeed = seed;
    network->lastRemoteTick = 0;
    network->lastSnapshotSum = 0;
    network->deathHandled = false;
    network->localForfeit = false;
    network->lastRoundReason = ROUND_REASON_TOPOUT;
    seriesStartRound(&network->series, round);
    menu->whichMenu = multiplayerMenu;
    gameState->countdown = 3.0f;
    gameState->countdownStage = 0;
    dbgLog("round %d of Bo%d starts (seed %u)", (int)round, (int)network->series.format, (unsigned)seed);
}
static uint32_t roundSeed(void) {
    char code[8];
    generateLobbyCode(code, sizeof(code));
    uint32_t h = (uint32_t)time(NULL);
    for (int i = 0; code[i]; i++) h = h * 31u + (uint8_t)code[i];
    return h;
}
void netStartRound(GameState *gameState) {
    NetworkState *network = gameState->networkState;
    if (network->player != server) return;
    Series *s = &network->series;
    uint8_t round = s->phase == MATCH_IDLE ? 1 : (uint8_t)(s->round + 1);
    uint32_t seed = roundSeed();
    StartPayload p;
    writeU32(p.seed, seed);
    p.format = s->format;
    p.round = round;
    NetMessage header = { MSG_START, sizeof(p) };
    sendPacket(network, NET_CHANNEL_RELIABLE, &header, &p, sizeof(p));
    netApplyStart(gameState, seed, s->format, round);
}
static void reportSeries(GameState *gameState) {
    NetworkState *network = gameState->networkState;
    if (network->player != server || network->matchReported) return;
    network->matchReported = true;
    reportMatch(gameState, network->series.wins[SERIES_SIDE_HOST] > network->series.wins[SERIES_SIDE_CLIENT]);
}
size_t netEncodeKo(uint8_t round, uint8_t reason, uint8_t *out, size_t cap) {
    if (cap < sizeof(KoPayload)) return 0;
    out[0] = round;
    out[1] = reason;
    return sizeof(KoPayload);
}
bool netDecodeKo(const void *payload, size_t len, KoPayload *out) {
    if (payload == NULL || len < KO_PAYLOAD_MIN) return false;
    const uint8_t *b = payload;
    out->round = b[0];
    out->reason = len >= 2 ? b[1] : ROUND_REASON_TOPOUT;
    return true;
}
size_t netEncodeRoundEnd(const RoundEndPayload *p, uint8_t *out, size_t cap) {
    if (cap < sizeof(RoundEndPayload)) return 0;
    out[0] = p->round;
    out[1] = p->winner;
    out[2] = p->hostWins;
    out[3] = p->clientWins;
    out[4] = p->format;
    out[5] = p->reason;
    return sizeof(RoundEndPayload);
}
bool netDecodeRoundEnd(const void *payload, size_t len, RoundEndPayload *out) {
    if (payload == NULL || len < ROUND_END_PAYLOAD_MIN) return false;
    const uint8_t *b = payload;
    out->round = b[0];
    out->winner = b[1];
    out->hostWins = b[2];
    out->clientWins = b[3];
    out->format = b[4];
    out->reason = len >= 6 ? b[5] : ROUND_REASON_TOPOUT;
    return true;
}
void netDecideRound(GameState *gameState, int winnerSide) {
    netDecideRoundReason(gameState, winnerSide, ROUND_REASON_TOPOUT);
}
void netDecideRoundReason(GameState *gameState, int winnerSide, uint8_t reason) {
    NetworkState *network = gameState->networkState;
    if (network->player != server) return;
    Series *s = &network->series;
    if (!seriesRoundOver(s, s->round, winnerSide)) return;
    network->lastRoundReason = reason;
    RoundEndPayload p = { s->round, (uint8_t)winnerSide, s->wins[SERIES_SIDE_HOST], s->wins[SERIES_SIDE_CLIENT], s->format,
                          reason };
    uint8_t wire[sizeof(RoundEndPayload)];
    size_t n = netEncodeRoundEnd(&p, wire, sizeof(wire));
    NetMessage header = { MSG_ROUND_END, (uint32_t)n };
    sendPacket(network, NET_CHANNEL_RELIABLE, &header, wire, n);
    dbgLog("round %d to %s: %d-%d%s", (int)s->round, winnerSide == SERIES_SIDE_HOST ? "host" : "joiner",
           (int)p.hostWins, (int)p.clientWins, reason == ROUND_REASON_FORFEIT ? " (forfeit)" : "");
    if (seriesDecided(s)) reportSeries(gameState);
}
void netLocalTopOut(GameState *gameState) {
    NetworkState *network = gameState->networkState;
    if (network->deathHandled || network->series.phase != MATCH_PLAYING) return;
    network->deathHandled = true;
    sendSnapshot(gameState);  // the opponent's view ends on the exact final stack
    network->lastSnapshotSum = netBoardChecksum(gameState);
    uint8_t reason = network->localForfeit ? ROUND_REASON_FORFEIT : ROUND_REASON_TOPOUT;
    if (network->player == server) {
        netDecideRoundReason(gameState, SERIES_SIDE_CLIENT, reason);
    } else {
        uint8_t wire[sizeof(KoPayload)];
        size_t n = netEncodeKo(network->series.round, reason, wire, sizeof(wire));
        NetMessage header = { MSG_KO, (uint32_t)n };
        sendPacket(network, NET_CHANNEL_RELIABLE, &header, wire, n);
    }
}
bool netForfeit(GameState *gameState) {
    NetworkState *network = gameState->networkState;
    if (network->deathHandled || network->series.phase != MATCH_PLAYING || gameState->dead) return false;
    network->localForfeit = true;
    gameState->dead = true;
    dbgLog("forfeit round %d", (int)network->series.round);
    netLocalTopOut(gameState);
    return true;
}
void netTickSeries(GameState *gameState, float dt) {
    NetworkState *network = gameState->networkState;
    SeriesStep step = seriesTick(&network->series, dt);
    if (step == SERIES_STEP_NEXT_ROUND && network->player == server) {
        netStartRound(gameState);
    } else if (step == SERIES_STEP_TO_LOBBY) {
        MpCharMenu *mcm = gameState->menuState->mpCharMenu;
        mcm->selfReady = false;
        mcm->peerReady = false;
        gameState->menuState->whichMenu = lobbyMenu;
        dbgLog("series over: back to the lobby");
    }
}
void sendFormat(GameState *gameState) {
    NetworkState *network = gameState->networkState;
    FormatPayload p;
    p.format = network->series.format;
    writeU16(p.clock, network->series.formatClock);
    NetMessage header = { MSG_FORMAT, sizeof(p) };
    sendPacket(network, NET_CHANNEL_RELIABLE, &header, &p, sizeof(p));
}
void netPickFormat(GameState *gameState, uint8_t format) {
    if (gameState->menuState->whichMenu == multiplayerMenu) return;
    if (seriesLocalFormat(&gameState->networkState->series, format)) sendFormat(gameState);
}
void sendLeave(GameState *gameState) {
    NetMessage header = { MSG_LEAVE, 0 };
    sendPacket(gameState->networkState, NET_CHANNEL_RELIABLE, &header, NULL, 0);
}
void sendChat(GameState *gameState, const char *text) {
    uint8_t buf[CHAT_MAX_LEN + 1];
    size_t n = netEncodeChat(text, buf, sizeof(buf));
    if (n == 0) return;
    NetMessage header = { MSG_CHAT, (uint32_t)n };
    sendPacket(gameState->networkState, NET_CHANNEL_RELIABLE, &header, buf, n);
}
void netDisconnect(NetworkState *network) {
#ifdef WEB_BUILD
    if (network->peer != NULL) webnetLeave();
#else
    if (network->peer != NULL && network->host != NULL) {
        enet_peer_disconnect_now(network->peer, 0);
        enet_host_flush(network->host);
    }
    if (network->host != NULL) enet_host_destroy(network->host);
    network->host = NULL;
#endif
    network->peer = NULL;
    network->peerConnected = false;
}
static void forgetPeer(NetworkState *network) {
    network->peerConnected = false;
    network->peerHelloSeen = false;
    network->peerUserId[0] = '\0';
    if (network->player == server) network->clientUsername[0] = '\0';
    else network->hostUsername[0] = '\0';
}
// Leaving mid-match keeps the W-89 rating rule: the host reports a win when the
// joiner walks out of a single game, the games-won leader of a series (a level
// series is a draw, no report), and a loss when the host itself leaves.
static void reportForfeit(GameState *gameState, bool selfLeft) {
    NetworkState *network = gameState->networkState;
    if (network->player != server || network->matchReported) return;
    if (network->series.phase == MATCH_IDLE) return;
    network->matchReported = true;
    if (selfLeft) { reportMatch(gameState, false); return; }
    if (network->series.format <= 1) { reportMatch(gameState, true); return; }
    int lead = seriesLeader(&network->series);
    if (lead >= 0) reportMatch(gameState, lead == SERIES_SIDE_HOST);
}
int netCancelDestination(bool isHost) {
    return isHost ? lobbyMenu : onlineMenu;
}
void netCancelMatch(GameState *gameState, bool selfLeft) {
    NetworkState *network = gameState->networkState;
    MenuState *menu = gameState->menuState;
    if (menu->whichMenu == multiplayerMenu) reportForfeit(gameState, selfLeft);
    if (selfLeft) sendLeave(gameState);
    seriesCancel(&network->series);
    network->deathHandled = false;
    MpCharMenu *mcm = menu->mpCharMenu;
    mcm->selfReady = false;
    mcm->peerReady = false;
    mcm->peerChar = 0;
    bool host = network->player == server;
    menu->whichMenu = netCancelDestination(host);
    if (host) {
        // still hosting the same code, waiting for the next player
        menu->isHosting = true;
        forgetPeer(network);
    } else {
        netDisconnect(network);
        forgetPeer(network);
        network->lobbyCode[0] = '\0';
        menu->isHosting = false;
        menu->leaderboardStale = true;
        chatClear(gameState->chat);  // the room is gone, and its chat with it
    }
    if (!selfLeft) menuToast(menu, "opponent left");
    dbgLog("match cancelled (%s left): %s -> %s", selfLeft ? "self" : "opponent", host ? "host" : "joiner",
           host ? "lobby" : "online menu");
}
void netLeaveLobby(GameState *gameState) {
    NetworkState *network = gameState->networkState;
    MenuState *menu = gameState->menuState;
    if (network->peerConnected) sendLeave(gameState);
    netDisconnect(network);
    forgetPeer(network);
    seriesCancel(&network->series);
    network->lobbyCode[0] = '\0';
    chatClear(gameState->chat);
    menu->isHosting = false;
    menu->promptHost = false;
    menu->whichMenu = onlineMenu;
    menu->leaderboardStale = true;
}
void handlePeerLeft(GameState *gameState) {
    NetworkState *network = gameState->networkState;
    MenuState *menu = gameState->menuState;
    bool wasConnected = network->peerConnected;
    if (wasConnected) {
        const char *who = network->player == server ? network->clientUsername : network->hostUsername;
        char line[48];
        snprintf(line, sizeof(line), "%s left", who[0] ? who : "opponent");
        chatSystem(gameState, line, GetTime());
    }
    WhichMenu w = menu->whichMenu;
    bool inGame = w == mpCharMenu || w == multiplayerMenu || network->series.phase != MATCH_IDLE;
    if (inGame || (network->player == client && w == lobbyMenu)) {
        netCancelMatch(gameState, false);
        return;
    }
    if (network->player == client) netDisconnect(network);
    forgetPeer(network);
    if (wasConnected && w == lobbyMenu) menuToast(menu, "opponent left");
}
void netOnPeerJoined(GameState *gameState) {
    NetworkState *network = gameState->networkState;
    network->peerConnected = true;
    network->peerHelloSeen = false;
    network->helloRetryTick = network->tick;
    sendHello(gameState);
    if (network->player == server) sendFormat(gameState);
}
void handleNetMessage(GameState *gameState, NetMessage *message, char *payload, size_t payloadLen) {
    NetworkState *network = gameState->networkState;
    MenuState *menu = gameState->menuState;
    Series *series = &network->series;
    bool inMatch = menu != NULL && menu->whichMenu == multiplayerMenu;
    if (message->type != MSG_STATE && message->type != MSG_SNAPSHOT)
        dbgLog("net msg type=%d len=%u", (int)message->type, (unsigned)payloadLen);
    switch (message->type) {
        case MSG_START: {
            if (payloadLen < sizeof(StartPayload) || network->player != client) break;
            StartPayload p;
            memcpy(&p, payload, sizeof(p));
            netApplyStart(gameState, readU32(p.seed), p.format, p.round);
            break;
        }
        case MSG_INPUT:
            break;
        case MSG_STATE: {
            // a v1 packet (older build) has no meter bytes; read what came
            if (payloadLen < STATE_UPDATE_V1_MIN) break;
            StateUpdate state;
            memset(&state, 0, sizeof(state));
            memcpy(&state, payload, payloadLen < sizeof(state) ? payloadLen : sizeof(state));
            bool hasMeters = payloadLen >= STATE_UPDATE_METERS_END;
            bool hasZen = payloadLen >= STATE_UPDATE_ZEN_END;
            bool hasSurge = payloadLen >= STATE_UPDATE_SURGE_END;
            bool hasFuse = payloadLen >= STATE_UPDATE_FUSE_END;
            bool hasFinale = payloadLen >= STATE_UPDATE_FINALE_END;
            bool hasLand = payloadLen >= STATE_UPDATE_LAND_END;
            if (inMatch && state.round != series->round) break;
            if (inMatch && payloadLen >= STATE_UPDATE_SEED_END && state.roundSeed != network->roundSeed) break;
            if (state.tick <= network->lastRemoteTick) break;
            network->lastRemoteTick = state.tick;
            if (!netRoundLive(network)) state.linesSent = network->lastRemoteLinesSent;
            applyStateUpdate(gameState, &state, hasMeters, hasZen, hasSurge, hasFuse, hasFinale, hasLand);
            break;
        }
        case MSG_SNAPSHOT: {
            if (payloadLen < sizeof(Snapshot)) break;
            Snapshot snapshot;
            memcpy(&snapshot, payload, sizeof(snapshot));
            if (inMatch && snapshot.round != series->round) break;
            char *cells = payload + sizeof(Snapshot);
            uint32_t boardCells = (uint32_t)(gameState->boards->rightBoard->xBlocks * gameState->boards->rightBoard->yBlocks);
            if (snapshot.cellCount > boardCells) snapshot.cellCount = boardCells;
            uint32_t avail = (uint32_t)((payloadLen - sizeof(Snapshot)) / CELL_STRIDE);
            if (snapshot.cellCount > avail) snapshot.cellCount = avail;
            uint32_t actual = checksumCells((const uint8_t *)cells, snapshot.cellCount);
            if (actual != snapshot.checksum) {
                dbgLog("snapshot checksum mismatch (got %u, want %u)", actual, snapshot.checksum);
                break;
            }
            applySnapshot(gameState, &snapshot, cells);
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
            network->peerConnected = true;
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
            bool needReply = payloadLen >= sizeof(HelloPayload) &&
                             payload[offsetof(HelloPayload, needReply)] != 0;
            if (!network->peerHelloSeen) {
                char line[48];
                snprintf(line, sizeof(line), "%s joined", name);
                chatSystem(gameState, line, GetTime());
            }
            network->peerHelloSeen = true;
            dbgLog("peer hello, name=%s%s", name, needReply ? " (wants ours)" : "");
            if (needReply) sendHello(gameState);
            break;
        }
        case MSG_KO: {
            KoPayload ko;
            if (!netDecodeKo(payload, payloadLen, &ko) || network->player != server) break;
            if (ko.round == series->round) netDecideRoundReason(gameState, SERIES_SIDE_HOST, ko.reason);
            break;
        }
        case MSG_ROUND_END: {
            RoundEndPayload p;
            if (!netDecodeRoundEnd(payload, payloadLen, &p) || network->player != client) break;
            if (seriesApplyResult(series, p.round, p.winner, p.hostWins, p.clientWins, p.format)) {
                network->lastRoundReason = p.reason;
                dbgLog("round %d result: %d-%d%s", (int)p.round, (int)p.hostWins, (int)p.clientWins,
                       p.reason == ROUND_REASON_FORFEIT ? " (forfeit)" : "");
            }
            break;
        }
        case MSG_FORMAT: {
            if (payloadLen < sizeof(FormatPayload)) break;
            FormatPayload p;
            memcpy(&p, payload, sizeof(p));
            seriesRemoteFormat(series, p.format, readU16(p.clock), network->player == client);
            break;
        }
        case MSG_LEAVE:
            handlePeerLeft(gameState);
            break;
        case MSG_CHAT:
            chatOnRemote(gameState, payload, payloadLen, GetTime());
            break;
        case MSG_BROADCAST: {
            if (payloadLen < sizeof(BroadcastPayload)) break;
            BroadcastPayload b;
            memcpy(&b, payload, sizeof(b));
            if (b.seq <= network->lastBroadcastSeq) break;
            network->lastBroadcastSeq = b.seq;
            applyBroadcast(gameState, &b);
            break;
        }
        case MSG_CHARSELECT: {
            if (network->player != client) break;
            if (menu->whichMenu == lobbyMenu || series->phase == MATCH_IDLE || series->phase == MATCH_SERIES_OVER)
                enterMpCharMenu(menu);
            break;
        }
        case MSG_CHAR_PICK: {
            if (payloadLen < 1 || !validCharacter((int)(uint8_t)payload[0])) break;
            menu->mpCharMenu->peerChar = (int)(uint8_t)payload[0];
            break;
        }
        case MSG_READY: {
            MpCharMenu *mcm = menu->mpCharMenu;
            bool wasReady = mcm->peerReady;
            mcm->peerReady = true;
            if (!wasReady && mcm->selfReady && network->player == server && menu->whichMenu == mpCharMenu)
                netStartRound(gameState);
            break;
        }
        default:
            dbgLog("unknown message type: %d", message->type);
    }
}
uint32_t netBoardChecksum(GameState *gameState) {
    Board *board = gameState->boards->leftBoard;
    uint32_t hash = 2166136261u;
    for (int i = 0; i < board->xBlocks * board->yBlocks; i++) {
        Block *block = getBlock(board, i % board->xBlocks, i / board->xBlocks);
        uint8_t bytes[5] = { block->occupied ? 1 : 0, block->color.r, block->color.g, block->color.b, block->color.a };
        for (int k = 0; k < 5; k++) {
            hash ^= bytes[k];
            hash *= 16777619u;
        }
    }
    return hash;
}
void pollNetworkEvents(GameState *gameState) {
    NetworkState *network = gameState->networkState;
#ifndef WEB_BUILD
    if (network->host == NULL) return;
#endif
    network->tick++;
    if (network->peer != NULL && network->peerConnected) {
        netHelloTick(gameState);
        double now = GetTime();
        if (now - network->lastStateSend >= 1.0 / 60.0) {
            sendState(gameState);
            network->lastStateSend = now;
        }
        // the board goes out whenever it changes (a lock, a clear, garbage),
        // and once a second regardless
        uint32_t sum = netBoardChecksum(gameState);
        if (sum != network->lastSnapshotSum || network->tick % NET_SNAPSHOT_INTERVAL == 0) {
            sendSnapshot(gameState);
            network->lastSnapshotSum = sum;
        }
    }
#ifdef WEB_BUILD
    char pkt[8192];
    int n;
    while ((n = webnetPoll((uint8_t *)pkt, sizeof(pkt))) > 0) {
        if (n >= (int)sizeof(NetMessage)) {
            NetMessage message;
            memcpy(&message, pkt, sizeof(message));
            handleNetMessage(gameState, &message, pkt + sizeof(NetMessage), n - sizeof(NetMessage));
        }
    }
    return;
#else
    ENetEvent event;
    while (network->host != NULL && enet_host_service(network->host, &event, 0) > 0) {
        switch (event.type) {
            case ENET_EVENT_TYPE_CONNECT:
                dbgLog("peer connected (enet)");
                network->peer = event.peer;
                netOnPeerJoined(gameState);
                break;
            case ENET_EVENT_TYPE_DISCONNECT:
                dbgLog("peer disconnected (enet)");
                network->peer = NULL;
                handlePeerLeft(gameState);
                break;
            case ENET_EVENT_TYPE_RECEIVE: {
                ENetPacket *packet = event.packet;
                if (packet->dataLength >= sizeof(NetMessage)) {
                    NetMessage message;
                    memcpy(&message, packet->data, sizeof(message));
                    char *payload = (char *)packet->data + sizeof(NetMessage);
                    handleNetMessage(gameState, &message, payload, packet->dataLength - sizeof(NetMessage));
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
void sendHello(GameState *gameState) {
    NetworkState *network = gameState->networkState;
    const char *name = network->player == server ? network->hostUsername : network->clientUsername;
    HelloPayload hello;
    memset(&hello, 0, sizeof(hello));
    snprintf(hello.name, sizeof(hello.name), "%s", name);
    if (gameState->account != NULL)
        snprintf(hello.userId, sizeof(hello.userId), "%s", gameState->account->session.userId);
    hello.needReply = network->peerHelloSeen ? 0 : 1;
    NetMessage header = { MSG_HELLO, sizeof(HelloPayload) };
    sendPacket(network, NET_CHANNEL_RELIABLE, &header, &hello, sizeof(HelloPayload));
}
// A hello sent the moment a WebRTC peer joins can go missing (seen on a quick
// re-join to the same host: the host showed the peer but never its name). Until
// the peer's hello arrives, ours goes out again once a second asking for a reply;
// the side that hears needReply answers once, so the exchange stops by itself.
void netHelloTick(GameState *gameState) {
    NetworkState *network = gameState->networkState;
    if (!network->peerConnected || network->peerHelloSeen) return;
    if (network->tick - network->helloRetryTick < NET_HELLO_RETRY_TICKS) return;
    network->helloRetryTick = network->tick;
    dbgLog("no hello from the peer yet: sending ours again");
    sendHello(gameState);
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
void applyBroadcast(GameState *gameState, const BroadcastPayload *b) {
    char name[25];
    memcpy(name, b->name, 25);
    name[24] = '\0';
    // Only the emote is a live broadcast. Ids 1 (parry, W-180) and 2 (Last
    // Stand, W-270) came from old builds, and any other id is unknown: ignore
    // them all rather than misread them as an emote.
    if (b->event != BCAST_EMOTE) return;
    char text[72];
    snprintf(text, sizeof(text), "%s: good duel", name);
    tickerPush(gameState, BCAST_EMOTE, text);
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
    NetMessage header = { MSG_BROADCAST, sizeof(BroadcastPayload) };
    sendPacket(network, NET_CHANNEL_RELIABLE, &header, &b, sizeof(BroadcastPayload));
}
void sendInput(GameState *gameState, InputAction action) {
    NetworkState *network = gameState->networkState;
    if (action == INPUT_NONE) return;
    InputEvent event = { network->tick, (uint8_t)action };
    NetMessage header = { MSG_INPUT, sizeof(InputEvent) };
    sendPacket(network, NET_CHANNEL_UNRELIABLE, &header, &event, sizeof(InputEvent));
}
void sendState(GameState *gameState) {
    NetworkState *network = gameState->networkState;
    StateUpdate state;
    fillStateUpdate(gameState, network->tick, &state);
    NetMessage header = { MSG_STATE, sizeof(StateUpdate) };
    sendPacket(network, NET_CHANNEL_UNRELIABLE, &header, &state, sizeof(StateUpdate));
}
void sendSnapshot(GameState *gameState) {
    NetworkState *network = gameState->networkState;
    Board *board = gameState->boards->leftBoard;
    int width = board->xBlocks;
    uint32_t cellCount = (uint32_t)(board->xBlocks * board->yBlocks);
    size_t cellsSize = cellCount * CELL_STRIDE;
    char *payload = calloc(1, sizeof(Snapshot) + cellsSize);
    Snapshot snapshot;
    memset(&snapshot, 0, sizeof(snapshot));
    snapshot.tick = network->tick;
    snapshot.round = network->series.round;
    snapshot.cellCount = cellCount;
    char *cells = payload + sizeof(Snapshot);
    for (uint32_t i = 0; i < cellCount; i++) {
        Block *block = getBlock(board, i % width, i / width);
        cells[i * CELL_STRIDE] = block->occupied ? 1 : 0;
        memcpy(cells + i * CELL_STRIDE + 1, &block->color, sizeof(Color));
    }
    snapshot.checksum = checksumCells((const uint8_t *)cells, cellCount);
    memcpy(payload, &snapshot, sizeof(snapshot));
    NetMessage header = { MSG_SNAPSHOT, (uint32_t)(sizeof(Snapshot) + cellsSize) };
    sendPacket(network, NET_CHANNEL_RELIABLE, &header, payload, sizeof(Snapshot) + cellsSize);
    free(payload);
}
