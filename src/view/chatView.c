#include "view/chatView.h"
#include "net/chat.h"
#include "net/network.h"
#include "controller/autopilot.h"
#include "shared/settings.h"
#include "shared/debug.h"
#include "shared/audio.h"
#include "view/fonts.h"
#include "view/theme.h"
#include "view/ui.h"
#include "view/stats.h"
#include "view/meters.h"
#include "view/hold.h"
#include "model/board.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#ifdef WEB_BUILD
#include <emscripten.h>
// navigator.clipboard needs a secure context and the page's permission; when
// it is missing or refuses, a hidden textarea + execCommand('copy') does it.
// The last text is kept on window for the online self-play harness.
EM_JS(void, webClipboardCopy, (const char *text), {
    const s = UTF8ToString(text);
    window.tetorisuLastCopy = s;
    const fallback = () => {
        try {
            const ta = document.createElement('textarea');
            ta.value = s;
            ta.setAttribute('readonly', "");
            ta.style.position = 'fixed';
            ta.style.left = '-9999px';
            document.body.appendChild(ta);
            ta.select();
            document.execCommand('copy');
            document.body.removeChild(ta);
        } catch (e) { console.log('[clipboard] fallback failed: ' + e); }
        const c = document.getElementById('canvas');
        if (c) c.focus();
    };
    try {
        if (navigator.clipboard && window.isSecureContext) {
            navigator.clipboard.writeText(s).then(() => {}, fallback);
            return;
        }
    } catch (e) {}
    fallback();
});
EM_JS(void, webSetChatTyping, (int on), { window.tetorisuChatTyping = !!on; });
EM_JS(int, webPageUrl, (char *out, int cap), {
    try {
        const u = location.origin + location.pathname;
        const bytes = new TextEncoder().encode(u);
        const n = Math.min(bytes.length, cap - 1);
        HEAPU8.set(bytes.subarray(0, n), out);
        HEAPU8[out + n] = 0;
        return n;
    } catch (e) { return 0; }
});
EM_JS(int, webRoomParam, (char *out, int cap), {
    try {
        const v = new URLSearchParams(location.search).get('room');
        if (!v) return 0;
        const code = v.toUpperCase().replace(/[^A-Z0-9]/g, "").slice(0, 4);
        if (code.length !== 4) return 0;
        const bytes = new TextEncoder().encode(code);
        HEAPU8.set(bytes, out);
        HEAPU8[out + bytes.length] = 0;
        return 1;
    } catch (e) { return 0; }
});
#else
#ifdef _WIN32
#include <winsock2.h>
#else
#include <unistd.h>
#endif
#include <enet/enet.h>
#endif

#define CHAT_COLUMN_LEFT 16.0f
#define CHAT_COLUMN_TOP 96.0f      // under the Back button and the lanterns' bodies
#define CHAT_COLUMN_MIN_W 140.0f
#define CHAT_COLUMN_MIN_H 120.0f
#define CHAT_LOBBY_SIZE 16.0f
#define CHAT_MATCH_SIZE TYPE_CAPTION
#define CHAT_COPIED_SECONDS 1.6

// ---------- geometry ----------
Rectangle lobbyCodeChipRect(void) { return (Rectangle){ 100, 428, 340, 44 }; }
Rectangle lobbyChipCopyRect(void) {
    Rectangle c = lobbyCodeChipRect();
    return (Rectangle){ c.x + c.width - 90, c.y + 6, 82, c.height - 12 };
}
Rectangle lobbyCopiedToastRect(void) {
    Rectangle c = lobbyCodeChipRect();
    return (Rectangle){ c.x + c.width + 12, c.y + 6, 104, c.height - 12 };
}
Rectangle chatLobbyPanelRect(void) { return (Rectangle){ 100, 486, 600, 374 }; }
Rectangle chatLobbyInputRect(void) {
    Rectangle p = chatLobbyPanelRect();
    return (Rectangle){ p.x + 14, p.y + p.height - 14 - 38, p.width - 28, 38 };
}
static Rectangle chatLobbyLogRect(void) {
    Rectangle p = chatLobbyPanelRect(), in = chatLobbyInputRect();
    return (Rectangle){ p.x + 18, p.y + 40, p.width - 36, in.y - 10 - (p.y + 40) };
}
static bool nativeHostAddress(char *out, size_t cap) {
#ifdef WEB_BUILD
    (void)out; (void)cap;
    return false;
#else
    static char cached[20] = "";
    if (!cached[0]) {
        char hostname[128];
        if (gethostname(hostname, sizeof(hostname)) != 0) return false;
        hostname[sizeof(hostname) - 1] = '\0';
        ENetAddress addr;
        if (enet_address_set_host(&addr, hostname) != 0) return false;
        if (enet_address_get_host_ip(&addr, cached, sizeof(cached)) != 0) { cached[0] = '\0'; return false; }
    }
    snprintf(out, cap, "%s", cached);
    return true;
#endif
}
// The code the chip shows: the room code, or natively the host's address.
static bool lobbyShareCode(const GameState *gs, char *out, size_t cap) {
    const NetworkState *n = gs->networkState;
    if (n->lobbyCode[0]) { snprintf(out, cap, "%s", n->lobbyCode); return true; }
    if (gs->menuState->isHosting && n->player == server) return nativeHostAddress(out, cap);
    return false;
}
bool lobbyChipVisible(const GameState *gs) {
    if (gs->menuState->whichMenu != lobbyMenu) return false;
    const NetworkState *n = gs->networkState;
    if (n->lobbyCode[0]) return true;
    return gs->menuState->isHosting && n->player == server;  // native host: its address
}
bool lobbyCopiedVisible(const GameState *gs) {
    return lobbyChipVisible(gs) && GetTime() - gs->chat->copiedAt < CHAT_COPIED_SECONDS;
}
bool chatColumnRect(const GameState *gs, Rectangle *out) {
    const Settings *s = gs->settings;
    float bx = (float)s->StartX, by = (float)s->StartY;
    int rows = gs->boards->leftBoard->yBlocks;
    Rectangle stamina = staminaMeterRect(bx, by, rows, s);
    Rectangle garbage = garbageMeterRect(bx, by, rows, s);
    Vector2 dial = garbageDialCenter(garbage);
    float right = fminf(stamina.x, dial.x - METER_DIAL_R);
    right = fminf(right, fuseStickRect(bx, by, rows, s).x - 4.0f);   // W-360: and the ember's halo
    if (gs->hold != NULL) right = fminf(right, holdPanelRect(gs->hold->rect).x);
    right -= 12.0f;
    Rectangle stats = statsPanelRect(bx, s);
    float bottom = stats.y - 12.0f;
    *out = (Rectangle){ CHAT_COLUMN_LEFT, CHAT_COLUMN_TOP, right - CHAT_COLUMN_LEFT, bottom - CHAT_COLUMN_TOP };
    return out->width >= CHAT_COLUMN_MIN_W && out->height >= CHAT_COLUMN_MIN_H;
}
static bool matchScreen(const GameState *gs) {
    WhichMenu w = gs->menuState->whichMenu;
    return w == multiplayerMenu || (w == gamingMenu && !gs->paused);
}
bool chatAvailable(const GameState *gs) {
    return gs->chat != NULL && (gs->menuState->whichMenu == lobbyMenu || matchScreen(gs));
}
static float lineAlpha(const ChatLine *l, double now, bool open) {
    if (open) return 1.0f;
    double age = now - l->time;
    if (age >= CHAT_SHOW_SECONDS) return 0.0f;
    double fadeFrom = CHAT_SHOW_SECONDS - CHAT_FADE_SECONDS;
    return age <= fadeFrom ? 1.0f : (float)((CHAT_SHOW_SECONDS - age) / CHAT_FADE_SECONDS);
}
bool chatColumnVisible(const GameState *gs) {
    if (!matchScreen(gs)) return false;
    Rectangle r;
    if (!chatColumnRect(gs, &r)) return false;
    if (gs->chat->open) return true;
    const ChatLine *l = chatLineAt(gs->chat, 0);
    return l != NULL && lineAlpha(l, GetTime(), false) > 0.0f;
}

// ---------- clipboard and invites ----------
void clipboardCopy(const char *text) {
#ifdef WEB_BUILD
    webClipboardCopy(text);
#else
    if (IsWindowReady()) SetClipboardText(text);
#endif
}
void chatInviteForLobby(const GameState *gs, char *out, size_t cap) {
    char code[32] = "";
    lobbyShareCode(gs, code, sizeof(code));
    char url[512] = "";
#ifdef WEB_BUILD
    // the join link: ?room=ABCD opens the Join prompt with the code filled in
    if (gs->networkState->lobbyCode[0]) webPageUrl(url, (int)sizeof(url));
#endif
    chatInviteText(code, url, out, cap);
}
void chatCopyInvite(GameState *gs) {
    ChatState *c = gs->chat;
    chatInviteForLobby(gs, c->lastCopy, sizeof(c->lastCopy));
    if (!c->lastCopy[0]) return;
    clipboardCopy(c->lastCopy);
    c->copiedAt = GetTime();
    playSfx(SFX_HOVER);
    dbgLog("invite copied: %s", c->lastCopy);
}
bool chatTakeUrlRoom(char *out, size_t cap) {
#ifdef WEB_BUILD
    static bool taken = false;
    if (taken) return false;
    taken = true;
    char buf[8];
    if (!webRoomParam(buf, (int)sizeof(buf))) return false;
    snprintf(out, cap, "%s", buf);
    return true;
#else
    (void)out; (void)cap;
    return false;
#endif
}

// ---------- input ----------
static bool ctrlHeld(void) {
    return uiKeyDownRaw(KEY_LEFT_CONTROL) || uiKeyDownRaw(KEY_RIGHT_CONTROL) ||
           uiKeyDownRaw(KEY_LEFT_SUPER) || uiKeyDownRaw(KEY_RIGHT_SUPER);
}
static bool keyIsGameBound(const Settings *s, int key) {
    return key == s->HardDrop || key == s->SoftDrop || key == s->MoveLeft || key == s->MoveRight ||
           key == s->RotateLeft || key == s->RotateRight || key == s->Rotate180 || key == s->Hold ||
           key == s->Restart;
}
static void drainChars(void) {
    for (int i = 0; i < 64 && uiCharPressed() > 0; i++) {}
}
static void appendChar(ChatState *c, int ch) {
    if (ch < 32 || ch > 126 || c->inputLen >= CHAT_MAX_LEN) return;
    c->input[c->inputLen++] = (char)ch;
    c->input[c->inputLen] = '\0';
}
static void closeInput(ChatState *c) {
    c->open = false;
    c->input[0] = '\0';
    c->inputLen = 0;
}
static void editInput(GameState *gs, bool ctrl, bool lobby) {
    ChatState *c = gs->chat;
    int ch;
    while ((ch = uiCharPressed()) > 0)
        if (!ctrl) appendChar(c, ch);
    bool held = uiKeyDownRaw(KEY_BACKSPACE);
    bool back = uiKeyPressedRaw(KEY_BACKSPACE);
    if (back) keyRepeatTick(false, 0.0f, &c->repeatTimer);
    else back = keyRepeatTick(held, GetFrameTime(), &c->repeatTimer);
    if (back && c->inputLen > 0) c->input[--c->inputLen] = '\0';
    if (uiKeyPressedRaw(KEY_ESCAPE)) {
        closeInput(c);
        return;
    }
    if (uiKeyPressedRaw(KEY_ENTER) || uiKeyPressedRaw(KEY_KP_ENTER)) {
        chatSubmit(gs, c->input, GetTime());
        c->input[0] = '\0';
        c->inputLen = 0;
        // the match column hands the keys back at once; the lobby line keeps focus
        if (!lobby) c->open = false;
    }
}
void chatFrame(GameState *gs) {
    ChatState *c = gs->chat;
    if (c == NULL) return;
    MenuState *m = gs->menuState;
    if (!chatAvailable(gs)) {
        if (c->open) closeInput(c);
        uiSetKeyCapture(false);
#ifdef WEB_BUILD
        webSetChatTyping(0);
#endif
        return;
    }
    bool wasOpen = c->open;
    bool lobby = m->whichMenu == lobbyMenu;
    bool ctrl = ctrlHeld();
    if (lobby) {
        if (ctrl && uiKeyPressedRaw(KEY_C) && lobbyChipVisible(gs)) chatCopyInvite(gs);
        if (!m->promptHost && uiMousePressed()) {
            Vector2 p = { (float)uiMouseX(), (float)uiMouseY() };
            if (lobbyChipVisible(gs) && CheckCollisionPointRec(p, lobbyChipCopyRect())) chatCopyInvite(gs);
            c->open = CheckCollisionPointRec(p, chatLobbyInputRect());  // a click elsewhere blurs it
        }
        if (!c->open && !m->promptHost) {
            // typing anywhere in the lobby goes to the chat line
            int ch;
            while ((ch = uiCharPressed()) > 0) {
                if (ctrl || ch <= 32 || ch > 126) continue;
                c->open = true;
                appendChar(c, ch);
                break;
            }
        }
    } else if (!c->open) {
        const Settings *s = gs->settings;
        bool slash = uiKeyPressedRaw(KEY_SLASH) && !keyIsGameBound(s, KEY_SLASH);
        if (uiKeyPressedRaw(s->ChatKey) || slash) {
            c->open = true;
            drainChars();  // the key that opened it is not typed
            c->input[0] = '\0';
            c->inputLen = 0;
            if (slash) appendChar(c, '/');
        }
    }
    if (c->open && (wasOpen || lobby)) editInput(gs, ctrl, lobby);
    // the frame the input closes still owns its keys (Esc must not also leave)
    uiSetKeyCapture(wasOpen || c->open);
#ifdef WEB_BUILD
    webSetChatTyping(c->open);  // web/shell.html lets Space through to the line
#endif
}

// ---------- drawing ----------
static Color kindColor(ChatKind k) {
    switch (k) {
        case CHAT_KIND_SELF: return THEME_GOLD;
        case CHAT_KIND_PEER: return THEME_JADE;
        case CHAT_KIND_ERROR: return THEME_VERMILION;
        case CHAT_KIND_CHEAT: return THEME_JADE;
        default: return THEME_MUTED;
    }
}
// One log line laid out in `width`: the bold name, then the text wrapping
// under it with a hanging indent. Returns the visual line count.
#define CHAT_WRAP_MAX 8
typedef struct ChatLayout {
    float nameW;
    float indent;
    int n;
    UiLine parts[CHAT_WRAP_MAX];
} ChatLayout;
static void layoutLine(const ChatLine *l, float width, float size, ChatLayout *out) {
    out->nameW = l->name[0] ? uiTextWidth(FACE_UI_BOLD, l->name, size) + size * 0.5f : 0.0f;
    out->indent = out->nameW <= width * 0.45f ? out->nameW : 0.0f;
    float avail = width - out->indent;
    int n = uiWrapText(FACE_UI, l->text, size, avail, out->parts, CHAT_WRAP_MAX);
    if (n > CHAT_WRAP_MAX) n = CHAT_WRAP_MAX;
    // a long name with no indent puts the text on the line under it
    out->n = n + (out->indent == 0.0f && out->nameW > 0.0f ? 1 : 0);
}
static void drawLine(const ChatLine *l, const ChatLayout *lay, float x, float y, float size, float lineH, float alpha) {
    ChatKind k = (ChatKind)l->kind;
    Color body = (k == CHAT_KIND_SYSTEM) ? THEME_MUTED : (k == CHAT_KIND_ERROR ? THEME_VERMILION : THEME_CREAM);
    if (l->name[0]) uiDrawText(FACE_UI_BOLD, l->name, (Vector2){ x, y }, size, ColorAlpha(kindColor(k), alpha));
    float ty = y + (lay->indent == 0.0f && lay->nameW > 0.0f ? lineH : 0.0f);
    int parts = lay->n - (lay->indent == 0.0f && lay->nameW > 0.0f ? 1 : 0);
    for (int i = 0; i < parts; i++) {
        char buf[CHAT_MAX_LEN + 1];
        int len = lay->parts[i].len < CHAT_MAX_LEN ? lay->parts[i].len : CHAT_MAX_LEN;
        memcpy(buf, l->text + lay->parts[i].start, (size_t)len);
        buf[len] = '\0';
        uiDrawText(FACE_UI, buf, (Vector2){ x + lay->indent, ty + i * lineH }, size,
                   ColorAlpha(k == CHAT_KIND_CHEAT ? THEME_JADE : body, alpha));
    }
}
// The log bottom-up inside `area`, newest at the bottom. Returns how many
// lines were drawn; `topOut` gets the y of the highest one.
static int drawLog(const GameState *gs, Rectangle area, float size, bool open, float *topOut) {
    float lineH = roundf(size * 1.4f);
    double now = GetTime();
    float y = area.y + area.height;
    int drawn = 0;
    if (topOut) *topOut = y;
    if (IsWindowReady()) BeginScissorMode((int)area.x - 2, (int)area.y, (int)area.width + 4, (int)area.height + 2);
    for (int i = 0; i < chatLineCount(gs->chat); i++) {
        const ChatLine *l = chatLineAt(gs->chat, i);
        float a = lineAlpha(l, now, open);
        if (a <= 0.0f) break;
        ChatLayout lay;
        layoutLine(l, area.width, size, &lay);
        float h = lay.n * lineH;
        if (y - h < area.y - 0.5f && drawn > 0) break;
        y -= h;
        drawLine(l, &lay, area.x, y, size, lineH, a);
        drawn++;
        if (topOut) *topOut = y;
    }
    if (IsWindowReady()) EndScissorMode();
    return drawn;
}
static void drawInputLine(const ChatState *c, Rectangle r, float size, bool focused, const char *placeholder) {
    uiPanel(r, 8.0f, ColorAlpha(THEME_WELL, 0.92f), focused ? THEME_GOLD : THEME_PANEL_LINE, focused ? 2.0f : 1.5f);
    float y = uiCenteredY(FACE_UI, r, size);
    if (c->inputLen == 0) {
        // focused, the placeholder steps right so the caret sits before it
        float px = r.x + 12 + (focused ? 6 : 0);
        float ps = uiFitSize(FACE_UI, placeholder, r.width - 30, size, 9.0f);
        uiDrawText(FACE_UI, placeholder, (Vector2){ px, uiCenteredY(FACE_UI, r, ps) }, ps, THEME_MUTED);
    }
    const char *shown = c->input + textFieldVisibleStart(c->input, size, r.width - 28);
    uiDrawText(FACE_UI, shown, (Vector2){ r.x + 12, y }, size, THEME_CREAM);
    if (focused && (int)(GetTime() * 2) % 2 == 0) {
        float cx = r.x + 13 + uiTextWidth(FACE_UI, shown, size);
        DrawLineEx((Vector2){ cx, r.y + 8 }, (Vector2){ cx, r.y + r.height - 8 }, 2, THEME_GOLD);
    }
}
static void drawChip(GameState *gs) {
    if (!lobbyChipVisible(gs)) return;
    Rectangle chip = lobbyCodeChipRect();
    char code[32] = "";
    lobbyShareCode(gs, code, sizeof(code));
    uiPanel(chip, 22.0f, ColorAlpha(THEME_PANEL, 0.95f), THEME_GOLD, 1.5f);
    bool room = gs->networkState->lobbyCode[0] != '\0';
    const char *label = room ? "ROOM" : "HOST";
    uiDrawText(FACE_UI_BOLD, label, (Vector2){ chip.x + 18, uiCenteredY(FACE_UI_BOLD, chip, TYPE_CAPTION) }, TYPE_CAPTION, THEME_MUTED);
    float codeX = chip.x + 26 + uiTextWidth(FACE_UI_BOLD, label, TYPE_CAPTION);
    Rectangle copy = lobbyChipCopyRect();
    float codeW = copy.x - 8 - codeX;
    FontFace face = room ? FACE_DISPLAY : FACE_UI_BOLD;
    float cs = uiFitSize(face, code, codeW - 52, room ? TYPE_HEADING * 0.85f : TYPE_BODY, 10.0f);
    uiDrawText(face, code, (Vector2){ codeX, uiCenteredY(face, chip, cs) }, cs, THEME_GOLD);
    uiDrawText(FACE_UI, "Ctrl+C", (Vector2){ copy.x - 52, uiCenteredY(FACE_UI, chip, TYPE_CAPTION) }, TYPE_CAPTION, THEME_MUTED);
    bool hover = !gs->menuState->promptHost && CheckCollisionPointRec((Vector2){ (float)uiMouseX(), (float)uiMouseY() }, copy);
    uiButton(copy, "copy", TYPE_CAPTION, (copy.width - uiTextWidth(FACE_UI_BOLD, "copy", TYPE_CAPTION)) / 2,
             UI_BTN_DEFAULT, hover ? 1.0f : 0.0f, false, false, true);
    double since = GetTime() - gs->chat->copiedAt;
    if (since >= 0 && since < CHAT_COPIED_SECONDS) {
        float a = since > CHAT_COPIED_SECONDS - 0.4 ? (float)((CHAT_COPIED_SECONDS - since) / 0.4) : 1.0f;
        Rectangle t = lobbyCopiedToastRect();
        uiPanel(t, 16.0f, ColorAlpha(THEME_GOLD, 0.95f * a), ColorAlpha(THEME_GOLD, a), 1.0f);
        uiDrawTextCentered(FACE_UI_BOLD, "copied!", t, TYPE_BODY * 0.9f, ColorAlpha(THEME_INK, a));
    }
}
void chatDrawLobby(GameState *gs) {
    drawChip(gs);
    ChatState *c = gs->chat;
    Rectangle p = chatLobbyPanelRect();
    uiPanel(p, 16.0f, ColorAlpha(THEME_PANEL, 0.9f), THEME_PANEL_LINE, 1.5f);
    uiDrawText(FACE_UI_BOLD, "CHAT", (Vector2){ p.x + 18, p.y + 16 }, TYPE_CAPTION, THEME_MUTED);
    const char *hint = "type to chat  \u00B7  Enter send";
    float hw = uiTextWidth(FACE_UI, hint, TYPE_CAPTION);
    uiDrawText(FACE_UI, hint, (Vector2){ p.x + p.width - 18 - hw, p.y + 16 }, TYPE_CAPTION, ColorAlpha(THEME_MUTED, 0.8f));
    drawLog(gs, chatLobbyLogRect(), CHAT_LOBBY_SIZE, true, NULL);
    drawInputLine(c, chatLobbyInputRect(), CHAT_LOBBY_SIZE, c->open, "message...");
}
void chatDrawMatch(GameState *gs) {
    if (!chatColumnVisible(gs)) return;
    ChatState *c = gs->chat;
    Rectangle col;
    chatColumnRect(gs, &col);
    float inputH = 30.0f;
    Rectangle input = { col.x, col.y + col.height - inputH, col.width, inputH };
    Rectangle logArea = { col.x + 10, col.y + 8, col.width - 20, col.height - 16 - (c->open ? inputH + 8 : 0) };
    if (c->open) {
        uiPanel(col, 12.0f, ColorAlpha(THEME_SKY_LOW, 0.88f), THEME_PANEL_LINE, 1.5f);
        drawLog(gs, logArea, CHAT_MATCH_SIZE, true, NULL);
        bool online = gs->menuState->whichMenu == multiplayerMenu;
        drawInputLine(c, input, CHAT_MATCH_SIZE, true,
                      online ? "message...  Enter send  Esc close" : "message or /help  \u00B7  Esc close");
        return;
    }
    // closed: just the recent lines, on a dark wash that fades with them
    float top = 0;
    float alphaMax = 0;
    double now = GetTime();
    for (int i = 0; i < chatLineCount(c); i++) {
        float a = lineAlpha(chatLineAt(c, i), now, false);
        if (a > alphaMax) alphaMax = a;
    }
    logArea.height = col.height - 16;
    // measure first (drawn twice would double the alpha): a scissor-free pass
    int n = 0;
    float y = logArea.y + logArea.height;
    float lineH = roundf(CHAT_MATCH_SIZE * 1.4f);
    for (int i = 0; i < chatLineCount(c); i++) {
        const ChatLine *l = chatLineAt(c, i);
        if (lineAlpha(l, now, false) <= 0) break;
        ChatLayout lay;
        layoutLine(l, logArea.width, CHAT_MATCH_SIZE, &lay);
        if (y - lay.n * lineH < logArea.y - 0.5f && n > 0) break;
        y -= lay.n * lineH;
        n++;
    }
    top = y;
    if (n > 0) {
        Rectangle wash = { col.x, top - 8, col.width, logArea.y + logArea.height - top + 16 };
        uiPanel(wash, 10.0f, ColorAlpha(THEME_SKY_LOW, 0.7f * alphaMax), ColorAlpha(THEME_PANEL_LINE, 0.6f * alphaMax), 1.0f);
        drawLog(gs, logArea, CHAT_MATCH_SIZE, false, NULL);
    }
}
