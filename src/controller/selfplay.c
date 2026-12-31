#include "controller/selfplay.h"
#include "model/abilities.h"
#include "model/fuse.h"
#include "raylib.h"
#include "model/bot.h"
#include "net/network.h"
#include "net/profile.h"
#include "view/menu.h"
#include "view/block.h"
#include "view/scoreCard.h"
#include "view/charSelect.h"
#include "view/duelFx.h"
#include "view/surgeFx.h"
#include "view/chatView.h"
#include "net/chat.h"
#include "shared/characters.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef WEB_BUILD
#include <emscripten.h>
EM_JS(int, webAutoplayParam, (char *out, int outSize), {
    try {
        const v = new URLSearchParams(location.search).get('autoplay');
        if (v === null) return 0;
        const bytes = new TextEncoder().encode(v);
        const n = Math.min(bytes.length, outSize - 1);
        HEAPU8.set(bytes.subarray(0, n), out);
        HEAPU8[out + n] = 0;
        return 1;
    } catch (e) { return 0; }
});
#endif
static float g_pps = 0.0f;
static float g_timer = 0.0f;
void selfplaySet(float pps) {
    g_pps = pps > 0.0f ? pps : 0.0f;
    g_timer = 0.0f;
}
void selfplayInit(void) {
    char buf[32] = "";
    bool found = false;
#ifdef WEB_BUILD
    found = webAutoplayParam(buf, sizeof(buf)) != 0;
#else
    const char *env = getenv("TETORISU_AUTOPLAY");
    if (env != NULL) {
        snprintf(buf, sizeof(buf), "%s", env);
        found = true;
    }
#endif
    if (!found) return;
    float pps = (float)atof(buf);
    selfplaySet(pps > 0.0f ? pps : 2.5f);
}
bool selfplayEnabled(void) { return g_pps > 0.0f; }
float selfplayPps(void) { return g_pps; }
void selfplayTick(GameState *gameState, float dt) {
    if (!selfplayEnabled() || gameState->dead || gameState->mino == NULL) return;
    if (gameState->countdown > 0) {
        g_timer = 0.0f;
        return;
    }
    float interval = 1.0f / g_pps;
    g_timer += dt;
    if (g_timer > interval * 2.0f) g_timer = interval * 2.0f;
    // W-360: the autoplayer places ahead of its pace when its fuse runs low
    if ((g_timer < interval && !fuseUrgent(gameState)) || !botHasStamina(gameState) ||
        placementStalled(gameState)) return;
    g_timer -= interval;
    gameState->botWeights.pps = g_pps;
    gameState->botWeights.thinkJitter = 0;
    gameState->botInterval = 0;
    heuristicBotTick(gameState);
}
uint32_t boardOccupancyHash(Board *board) {
    uint32_t h = 2166136261u;
    for (int y = 0; y < board->yBlocks; y++)
        for (int x = 0; x < board->xBlocks; x++) {
            h ^= getBlock(board, x, y)->occupied ? 1u : 0u;
            h *= 16777619u;
        }
    return h;
}
int boardOccupiedCount(Board *board) {
    int n = 0;
    for (int y = 0; y < board->yBlocks; y++)
        for (int x = 0; x < board->xBlocks; x++)
            if (getBlock(board, x, y)->occupied) n++;
    return n;
}
typedef struct JsonOut {
    char *buf;
    int cap;
    int len;
} JsonOut;
static void jput(JsonOut *j, const char *fmt, ...) {
    if (j->len >= j->cap - 1) return;
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(j->buf + j->len, (size_t)(j->cap - j->len), fmt, ap);
    va_end(ap);
    if (n < 0) return;
    j->len += n;
    if (j->len > j->cap - 1) j->len = j->cap - 1;
}
// JSON-safe copy of a short player-chosen string.
static void jstr(JsonOut *j, const char *key, const char *s) {
    jput(j, "\"%s\":\"", key);
    for (const char *p = s != NULL ? s : ""; *p && j->len < j->cap - 8; p++) {
        unsigned char c = (unsigned char)*p;
        if (c == '"' || c == '\\') jput(j, "\\%c", c);
        else if (c < 32) jput(j, " ");
        else jput(j, "%c", c);
    }
    jput(j, "\",");
}
static bool g_firstTarget;
static void jtarget(JsonOut *j, const char *name, const MenuButton *b) {
    if (b == NULL) return;
    jput(j, "%s\"%s\":[%.0f,%.0f,%.0f,%.0f]", g_firstTarget ? "" : ",", name,
         b->rect.x, b->rect.y, b->rect.width, b->rect.height);
    g_firstTarget = false;
}
static void jrect(JsonOut *j, const char *name, Rectangle r) {
    jput(j, "%s\"%s\":[%.0f,%.0f,%.0f,%.0f]", g_firstTarget ? "" : ",", name, r.x, r.y, r.width, r.height);
    g_firstTarget = false;
}
static void screenTargets(JsonOut *j, MenuState *m) {
    g_firstTarget = true;
    switch (m->whichMenu) {
        case mainMenu:
            jtarget(j, "online", m->mainMenu->online->button);
            jtarget(j, "solo", m->mainMenu->solo->button);
            break;
        case soloMenu:
            jtarget(j, "justMe", m->soloMenu->justMe->button);
            jtarget(j, "vsBot", m->soloMenu->vsBot->button);
            break;
        case botMenu: {
            BotMenu *b = m->botMenu;
            jtarget(j, "start", b->start);
            char name[16];
            for (int i = 0; i < BOT_PRESET_COUNT; i++) {
                snprintf(name, sizeof(name), "preset%d", i);
                jtarget(j, name, b->presetButtons[i]);
            }
            break;
        }
        case charMenu: {
            CharMenu *c = m->charMenu;
            jtarget(j, "play", c->play);
            for (int i = 0; i < c->charCount; i++)
                jrect(j, c->chars[i].characterId == CHARACTER_LISA ? "charLisa"
                         : c->chars[i].characterId == CHARACTER_BLANK ? "charBlank" : "charJiawei",
                      charCardRect(i, c->charCount));
            break;
        }
        case loginMenu:
            jtarget(j, "guest", m->loginMenu->guest);
            jtarget(j, "back", m->loginMenu->exit);
            jtarget(j, "login", m->loginMenu->login);
            jtarget(j, "signup", m->loginMenu->signup);
            jrect(j, "email", m->loginMenu->emailRect);
            jrect(j, "password", m->loginMenu->passwordRect);
            break;
        case onlineMenu:
            jtarget(j, "host", m->onlineMenu->host->button);
            jtarget(j, "join", m->onlineMenu->join->button);
            jtarget(j, "back", m->onlineMenu->exit);
            break;
        case lobbyMenu:
            jtarget(j, "start", m->lobbyMenu->start);
            jtarget(j, "back", m->lobbyMenu->exit);
            if (lobbyChipVisible(m->gameState)) {
                jrect(j, "codeChip", lobbyCodeChipRect());
                jrect(j, "copy", lobbyChipCopyRect());
            }
            jrect(j, "chatPanel", chatLobbyPanelRect());
            jrect(j, "chatInput", chatLobbyInputRect());
            break;
        case mpCharMenu: {
            MpCharMenu *c = m->mpCharMenu;
            jtarget(j, "back", c->exit);
            jtarget(j, "ready", c->ready);
            jtarget(j, "bo1", c->bo1);
            jtarget(j, "bo3", c->bo3);
            jtarget(j, "bo5", c->bo5);
            for (int i = 0; i < c->charCount; i++)
                jrect(j, c->chars[i].characterId == CHARACTER_LISA ? "charLisa"
                         : c->chars[i].characterId == CHARACTER_BLANK ? "charBlank" : "charJiawei", mpCharCardRect(i));
            break;
        }
        case multiplayerMenu:
            jtarget(j, "back", m->multiplayerMenu->exit);
            /* fall through: the match chat column */
        case gamingMenu: {
            Rectangle col;
            if (chatColumnVisible(m->gameState) && chatColumnRect(m->gameState, &col)) jrect(j, "chatColumn", col);
            break;
        }
        default:
            break;
    }
}
int selfplayStateJson(GameState *gs, char *out, int outSize) {
    JsonOut j = { out, outSize, 0 };
    if (outSize <= 0) return 0;
    out[0] = '\0';
    MenuState *m = gs->menuState;
    NetworkState *n = gs->networkState;
    jput(&j, "{\"frame\":%ld,\"fps\":%d,\"menu\":%d,\"hosting\":%s,", gs->frameIndex, GetFPS(), (int)m->whichMenu,
         m->isHosting ? "true" : "false");
    jstr(&j, "code", n->lobbyCode);
    jstr(&j, "hostName", n->hostUsername);
    jstr(&j, "clientName", n->clientUsername);
    jput(&j, "\"peerConnected\":%s,\"hasPeer\":%s,", n->peerConnected ? "true" : "false",
         n->peer != NULL ? "true" : "false");
    jput(&j, "\"seriesFormat\":%d,\"formatClock\":%d,\"phase\":%d,\"round\":%d,\"winsSelf\":%d,\"winsPeer\":%d,"
             "\"lastWinnerSelf\":%s,\"scoreCard\":%s,",
         n->series.format, n->series.formatClock, (int)n->series.phase, n->series.round, netWinsSelf(n), netWinsPeer(n),
         n->series.lastWinner < 0 ? "null" : (n->series.lastWinner == netSelfSide(n) ? "true" : "false"),
         scoreCardVisible(gs) ? "true" : "false");
    jstr(&j, "toast", m->toastTime > 0.0f ? m->toast : "");
    jput(&j, "\"selfChar\":%d,\"peerChar\":%d,\"selfReady\":%s,\"peerReady\":%s,",
         m->mpCharMenu->selfChar, m->mpCharMenu->peerChar,
         m->mpCharMenu->selfReady ? "true" : "false", m->mpCharMenu->peerReady ? "true" : "false");
    jput(&j, "\"dead\":%s,\"countdown\":%.2f,\"pieces\":%d,\"linesSent\":%d,\"incoming\":%d,\"elapsed\":%.2f,",
         gs->dead ? "true" : "false", gs->countdown, gs->piecesPlaced, gs->linesSent, gs->linesToRecieve,
         gs->elapsedTime);
    jput(&j, "\"hold\":%.3f,\"roundReason\":%d,", holdActionProgress(&gs->holdAction), (int)n->lastRoundReason);
    // W-300: Zen, own and (from the state packets) the opponent's
    jput(&j, "\"zen\":{\"active\":%s,\"lines\":%d,\"frac\":%.3f,\"releases\":%d,\"released\":%d,\"releaseSent\":%d,"
             "\"remoteKnown\":%s,\"remoteActive\":%s,\"remoteLines\":%d},",
         gs->zoneActive ? "true" : "false", gs->zoneActive ? gs->zoneLines : 0, zenTimeFraction(gs),
         gs->zenReleaseSerial, gs->zenReleaseLines, gs->zenReleaseSent, gs->remoteZenKnown ? "true" : "false",
         gs->remoteZenActive ? "true" : "false", gs->remoteZenLines);
    // W-350: Jiawei's undo charges and history
    jput(&j, "\"undo\":{\"charges\":%d,\"depth\":%d},", undoCharges(gs), undoDepth(gs));
    // W-330 / W-332: the streak, own and the opponent's, and the lanterns
    jput(&j, "\"surge\":{\"b2b\":%d,\"serial\":%d,\"remoteKnown\":%s,\"remoteB2b\":%d,\"remoteSerial\":%d,"
             "\"shown\":[%d,%d],\"comets\":%d},",
         gs->b2b, gs->surgeSerial, gs->remoteB2bKnown ? "true" : "false", gs->remoteB2b, gs->remoteSurgeSerial,
         surgeFxShown(0), surgeFxShown(1), surgeFxComets());
    // W-290: the character portraits and cut-in bands (side 0 local, 1 opponent)
    jput(&j, "\"duel\":{\"char\":[%d,%d],\"face\":[%d,%d],\"band\":[%d,%d],\"bandT\":[%.3f,%.3f],\"volley\":%d,"
             "\"impacts\":%d,\"target\":[%d,%d],\"ult\":[%d,%d],\"slot\":[%d,%d],\"zenBand\":[%s,%s],"
             "\"zenT\":[%.3f,%.3f]},",
         duelFxCharacter(0), duelFxCharacter(1), duelFxFace(0), duelFxFace(1), duelFxBandKind(0), duelFxBandKind(1),
         duelFxBandTime(0), duelFxBandTime(1), duelFxProjectiles(), duelFxImpacts(), duelFxVolleyTarget(0),
         duelFxVolleyTarget(1), duelFxUltStarts(0), duelFxUltStarts(1), duelFxSlotKind(0), duelFxSlotKind(1),
         duelFxZenBand(0) ? "true" : "false", duelFxZenBand(1) ? "true" : "false", duelFxZenBandTime(0),
         duelFxZenBandTime(1));
    jput(&j, "\"leftHash\":%u,\"rightHash\":%u,\"leftCells\":%d,\"rightCells\":%d,",
         boardOccupancyHash(gs->boards->leftBoard), boardOccupancyHash(gs->boards->rightBoard),
         boardOccupiedCount(gs->boards->leftBoard), boardOccupiedCount(gs->boards->rightBoard));
    AccountState *a = gs->account;
    jput(&j, "\"loggedIn\":%s,", a != NULL && a->session.valid ? "true" : "false");
    jstr(&j, "status", a != NULL ? a->statusMsg : "");
    jput(&j, "\"statusInfo\":%s,", (a != NULL && a->statusInfo) ? "true" : "false");
    // W-320..W-322: chat, the lobby chip and cheats
    ChatState *c = gs->chat;
    const ChatLine *last = chatLineAt(c, 0);
    jput(&j, "\"chat\":{\"open\":%s,\"lines\":%d,\"lastKind\":%d,\"chip\":%s,\"copied\":%s,",
         c->open ? "true" : "false", chatLineCount(c), last != NULL ? (int)last->kind : -1,
         lobbyChipVisible(gs) ? "true" : "false", lobbyCopiedVisible(gs) ? "true" : "false");
    jstr(&j, "input", c->input);
    jstr(&j, "lastName", last != NULL ? last->name : "");
    jstr(&j, "last", last != NULL ? last->text : "");
    jstr(&j, "lastCopy", c->lastCopy);
    jput(&j, "\"cheats\":%s,\"paused\":%s,\"botIncoming\":%d},", gs->cheats.used ? "true" : "false",
         gs->paused ? "true" : "false", gs->botState != NULL ? gs->botState->linesToRecieve : -1);
    jput(&j, "\"autoplay\":%.2f,\"targets\":{", g_pps);
    screenTargets(&j, m);
    jput(&j, "}}");
    return j.len;
}
