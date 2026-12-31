#include "model/botSeries.h"
#include "raylib.h"
#include "rlgl.h"
#include "view/menu.h"
#include "view/roundEnd.h"
#include "view/zenFx.h"
#include "net/chat.h"
#include "view/chatView.h"
#include "view/results.h"
#include "view/charSelect.h"
#include "view/theme.h"
static bool backspaceHit(float *timer);
#include "controller/autopilot.h"
#include "shared/characters.h"
#include <math.h>
#include <stdlib.h>
#include <ctype.h>
#include <stdio.h>
#include <time.h>
#include "shared/definitions.h"
#include "shared/settings.h"
#include "shared/debug.h"
#include "shared/audio.h"
#include "net/network.h"
#include "model/gameState.h"
#include "model/tetorisuLogic.h"
#include "model/minos.h"
#include "model/bot.h"
#include "controller/input.h"
#include "view/block.h"
#include "view/preview.h"
#include "view/hold.h"
static MenuButton *createCharButton(const char *text, float x, float y, float w, float h);
static MenuButtonExtend *createColumnButton(const char *text, int slot);
// Esc acts as the "<- Back . Esc" button, unless a text field, prompt, key bind
// is open (those use Esc to cancel themselves).
static bool g_escBack = false;
static bool menuModalOpen(MenuState *m) {
    return m->promptHost || m->promptJoin || m->listeningForBind ||
           m->settingsMenu->editingField >= 0 ||
           m->botMenu->editingField >= 0 || m->profileMenu->editing;
}
// Main menu has Quit (no Esc), login handles Esc itself, and an online match
// is never left by a stray Esc.
bool menuEscBack(MenuState *m, bool escPressed) {
    return escPressed && !menuModalOpen(m) && m->whichMenu != mainMenu &&
           m->whichMenu != loginMenu && m->whichMenu != multiplayerMenu;
}
static bool exitHit(MenuButton *exit) {
    if (g_escBack) return true;
    return uiMousePressed() && exit->isMouseOnTop(exit);
}
MenuState *createMenuState(GameState *gameState) {
    MenuState *menuState = malloc(sizeof(MenuState));
    menuState->running = true;
    menuState->whichMenu = mainMenu;
    menuState->lastMenu = mainMenu;
    menuState->gameState = gameState;
    menuState->settings = gameState->settings;
    menuState->listeningForBind = false;
    menuState->promptHost = false;
    menuState->promptJoin = false;
    menuState->leaderboardStale = false;
    menuState->bindTarget = NULL;
    menuState->joinIpBuffer[0] = '\0';
    menuState->joinIpLength = 0;
    menuState->isHosting = false;
    menuState->copiedAt = -10.0;
    menuState->toast[0] = '\0';
    menuState->toastTime = 0.0f;
    menuState->pendingAction = 0;
    menuState->mainMenu = createMainMenu();
    menuState->soloMenu = createSoloMenu();
    menuState->botMenu = createBotMenu(gameState);
    menuState->onlineMenu = createOnlineMenu();
    menuState->loginMenu = createLoginMenu();
    menuState->profileMenu = createProfileMenu();
    menuState->lobbyMenu = createLobbyMenu();
    menuState->mpCharMenu = createMpCharMenu();
    menuState->settingsMenu = createSettingsMenu(menuState->settings, gameState);
    menuState->gamingMenu = createGamingMenu();
    menuState->multiplayerMenu = createMultiplayerMenu();
    menuState->charMenu = createCharMenu();
    menuState->createMenu = createCreateMenu();
    menuState->handle = handleMenus;
    return menuState;
}
MainMenu *createMainMenu() {
    MainMenu *menu = malloc(sizeof(MainMenu));
    menu->exit = createExitButton();
    menu->solo = createSoloButton();
    menu->online = createOnlineButton();
    menu->settings = createSettingsButton();
    menu->exit->text = "Quit";
    menu->focus = -1;
    menu->handle = handleMainMenu;
    return menu;
}
SoloMenu *createSoloMenu() {
    SoloMenu *menu = malloc(sizeof(SoloMenu));
    menu->exit = createExitButton();
    menu->justMe = createJustMeButton();
    menu->vsBot = createVsBotButton();
    menu->focus = -1;
    menu->handle = handleSoloMenu;
    return menu;
}
// W-148: the online menu is a left column like the other menus (was wide
// right-aligned 980 px buttons); the account strip and leaderboard stay on the right.
OnlineMenu *createOnlineMenu() {
    OnlineMenu *menu = malloc(sizeof(OnlineMenu));
    menu->exit = createExitButton();
    menu->host = createColumnButton("Host", 0);
    menu->join = createColumnButton("Join", 1);
    menu->profile = createColumnButton("Profile", 2);
    menu->focus = -1;
    menu->handle = handleOnlineMenu;
    return menu;
}
LoginMenu *createLoginMenu() {
    LoginMenu *menu = calloc(1, sizeof(LoginMenu));
    menu->exit = createExitButton();
    menu->login = createCharButton("Login", 540, 388, 250, 56);
    menu->login->style = UI_BTN_PRIMARY;
    menu->signup = createCharButton("Sign up", 810, 388, 250, 56);
    menu->guest = createCharButton("Play as guest", 540, 456, 520, 48);
    menu->emailRect = (Rectangle){ 540, 226, 520, 46 };
    menu->passwordRect = (Rectangle){ 540, 308, 520, 46 };
    menu->activeField = 0;
    menu->email[0] = '\0';
    menu->emailLen = 0;
    menu->password[0] = '\0';
    menu->passwordLen = 0;
    menu->handle = handleLoginMenu;
    return menu;
}
void freeLoginMenu(LoginMenu *menu) {
    free(menu->exit);
    free(menu->guest);
    free(menu->login);
    free(menu->signup);
    free(menu);
}
ProfileMenu *createProfileMenu() {
    ProfileMenu *menu = calloc(1, sizeof(ProfileMenu));
    menu->exit = createExitButton();
    menu->save = createCharButton("Save", 500, 410, 200, 60);
    menu->logout = createCharButton("Log out", 720, 410, 200, 60);
    menu->logout->style = UI_BTN_DANGER;
    menu->usernameRect = (Rectangle){ 500, 330, 600, 50 };
    menu->statsRect = (Rectangle){ 500, 196, 600, 100 };
    menu->username[0] = '\0';
    menu->usernameLen = 0;
    menu->editing = false;
    menu->handle = handleProfileMenu;
    return menu;
}
void freeProfileMenu(ProfileMenu *menu) {
    free(menu->exit);
    free(menu->save);
    free(menu->logout);
    free(menu);
}
LobbyMenu *createLobbyMenu() {
    LobbyMenu *menu = malloc(sizeof(LobbyMenu));
    menu->exit = createExitButton();
    menu->start = createStartButton();
    menu->start->rect = (Rectangle){ 1000, 600, 400, 64 };
    menu->start->textPos = (Vector2){ 1000 + 28, 600 };
    menu->sitLisa = (Texture2D){0};
    menu->sitJiawei = (Texture2D){0};
    if (IsWindowReady() && FileExists("data/chars/sprite_lisa_sit_book.png"))
        menu->sitLisa = LoadTexture("data/chars/sprite_lisa_sit_book.png");
    if (IsWindowReady() && FileExists("data/chars/sprite_jiawei_lotus.png"))
        menu->sitJiawei = LoadTexture("data/chars/sprite_jiawei_lotus.png");
    menu->handle = handleLobbyMenu;
    return menu;
}
// a 0..100 slider (Music volume) reads as a whole number, the 0..1 ones as 0.00
static const char *sliderValueFormat(const SettingField *field) {
    return field->type == SETTING_SLIDER && field->maxValue - field->minValue >= 10.0f ? "%.0f" : "%.2f";
}
static void addField(SettingsMenu *menu, int index, const char *section, const char *label, SettingType type, void *target, float minValue, float maxValue) {
    if (index >= SETTINGS_FIELD_MAX) return;  // raise SETTINGS_FIELD_MAX
    SettingField *field = &menu->fields[index];
    field->label = label;
    field->section = section;
    field->type = type;
    field->target = target;
    field->minValue = minValue;
    field->maxValue = maxValue;
}
SettingsMenu *createSettingsMenu(Settings *settings, GameState *gameState) {
    SettingsMenu *menu = malloc(sizeof(SettingsMenu));
    menu->exit = createExitButton();
    menu->save = createSaveButton();
    menu->settings = settings;
    menu->gameState = gameState;
    menu->fields = malloc(sizeof(SettingField) * SETTINGS_FIELD_MAX);
    menu->editingField = -1;
    menu->editBuffer[0] = '\0';
    menu->scroll = 0;
    menu->tab = SETTINGS_TAB_DISPLAY;
    for (int t = 0; t < SETTINGS_TAB_COUNT; t++) menu->tabScroll[t] = 0;
    for (int f = 0; f < SETTINGS_FIELD_MAX; f++) menu->bindFlash[f] = 0;
    // Sections pick the tab (settingsFieldTab): Screen / Board -> Display,
    // Graphics / Scene -> Graphics, Sound, Handling, Colours, Controls.
    int i = 0;
    addField(menu, i++, "Screen", "Resolution", SETTING_RESOLUTION, NULL, 0, 0);
    addField(menu, i++, "Screen", "Frame rate", SETTING_INT, &settings->FrameRate, 10, 240);
    addField(menu, i++, "Board", "Start X", SETTING_INT, &settings->StartX, 0, 2000);
    addField(menu, i++, "Board", "Start Y", SETTING_INT, &settings->StartY, 0, 2000);
    addField(menu, i++, "Board", "Opponent X", SETTING_INT, &settings->OpponentStartX, 0, 2000);
    addField(menu, i++, "Board", "Grid width", SETTING_INT, &settings->GridWidth, 4, 40);
    addField(menu, i++, "Board", "Grid height", SETTING_INT, &settings->GridHeight, 4, 40);
    addField(menu, i++, "Board", "Block size", SETTING_INT, &settings->BlockSize, 5, 100);
    addField(menu, i++, "Sound", "Voice volume", SETTING_SLIDER, &settings->VoiceVolume, 0, 1);
    addField(menu, i++, "Sound", "Spell voices", SETTING_BOOL, &settings->SpellVoices, 0, 1);
    addField(menu, i++, "Sound", "Sfx volume", SETTING_SLIDER, &settings->SfxVolume, 0, 1);
    addField(menu, i++, "Sound", "Music volume", SETTING_SLIDER, &settings->MusicLevel, 0, 100);  // W-410
    addField(menu, i++, "Graphics", "Preset", SETTING_PRESET, &settings->GraphicsPreset, 0, 4);
    addField(menu, i++, "Graphics", "Glow (bloom)", SETTING_BOOL, &settings->GlowEnabled, 0, 1);
    addField(menu, i++, "Graphics", "Bloom brightness", SETTING_SLIDER, &settings->BloomScale, 0, 2);
    addField(menu, i++, "Graphics", "Vignette", SETTING_SLIDER, &settings->VignetteStrength, 0, 1);
    addField(menu, i++, "Graphics", "Screen shake", SETTING_BOOL, &settings->ShakeEnabled, 0, 1);
    addField(menu, i++, "Graphics", "Shake strength", SETTING_SLIDER, &settings->ShakeScale, 0, 2);
    addField(menu, i++, "Graphics", "Particles", SETTING_BOOL, &settings->ParticlesEnabled, 0, 1);
    addField(menu, i++, "Graphics", "Particle amount", SETTING_SLIDER, &settings->ParticleScale, 0, 2);
    addField(menu, i++, "Scene", "Backgrounds", SETTING_BOOL, &settings->BackgroundsEnabled, 0, 1);
    addField(menu, i++, "Scene", "Character cut-ins", SETTING_BOOL, &settings->CutinsEnabled, 0, 1);
    addField(menu, i++, "Scene", "Character in board", SETTING_BOOL, &settings->CharacterInBoard, 0, 1);
    addField(menu, i++, "Scene", "Zen style", SETTING_ZEN_STYLE, &settings->ZenStyle, 0, 1);
    addField(menu, i++, "Handling", "Das", SETTING_SLIDER, &settings->Das, 0, 1);
    addField(menu, i++, "Handling", "Arr", SETTING_SLIDER, &settings->Arr, 0, 0.2);
    addField(menu, i++, "Handling", "Finesse sound", SETTING_BOOL, &settings->FinesseSound, 0, 1);
    addField(menu, i++, "Colours", "Ghost alpha", SETTING_SLIDER, &settings->GhostMinoAlpha, 0, 1);
    addField(menu, i++, "Colours", "Piece symbols", SETTING_BOOL, &settings->PieceSymbols, 0, 1);
    addField(menu, i++, "Colours", "Garbage blink", SETTING_BOOL, &settings->GarbageWarning, 0, 1);
    // Key bindings: one row each; they always open under Controls.
    addField(menu, i++, "Controls", "Hard drop", SETTING_KEY, &settings->HardDrop, 0, 0);
    addField(menu, i++, "Controls", "Soft drop", SETTING_KEY, &settings->SoftDrop, 0, 0);
    addField(menu, i++, "Controls", "Slow soft drop", SETTING_KEY, &settings->SlowDrop, 0, 0);  // W-460
    addField(menu, i++, "Controls", "Move left", SETTING_KEY, &settings->MoveLeft, 0, 0);
    addField(menu, i++, "Controls", "Move right", SETTING_KEY, &settings->MoveRight, 0, 0);
    addField(menu, i++, "Controls", "Rotate left", SETTING_KEY, &settings->RotateLeft, 0, 0);
    addField(menu, i++, "Controls", "Rotate right", SETTING_KEY, &settings->RotateRight, 0, 0);
    addField(menu, i++, "Controls", "Rotate 180°", SETTING_KEY, &settings->Rotate180, 0, 0);
    addField(menu, i++, "Controls", "Ability 1", SETTING_KEY, &settings->Ability1, 0, 0);  // W-460
    addField(menu, i++, "Controls", "Ability 2", SETTING_KEY, &settings->Ability2, 0, 0);
    addField(menu, i++, "Controls", "Ability 3", SETTING_KEY, &settings->Ability3, 0, 0);
    addField(menu, i++, "Controls", "Hold", SETTING_KEY, &settings->Hold, 0, 0);
    addField(menu, i++, "Controls", "Restart / forfeit (hold)", SETTING_KEY, &settings->Restart, 0, 0);
    addField(menu, i++, "Controls", "Chat (/ for commands)", SETTING_KEY, &settings->ChatKey, 0, 0);
    addField(menu, i++, "Controls", "Mute opponent chat", SETTING_BOOL, &settings->ChatMuted, 0, 1);
    menu->fieldCount = i < SETTINGS_FIELD_MAX ? i : SETTINGS_FIELD_MAX;
    menu->handle = handleSettingsMenu;
    return menu;
}
GamingMenu *createGamingMenu() {
    GamingMenu *menu = malloc(sizeof(GamingMenu));
    menu->exit = createExitButton();
    menu->resume = createCharButton("Resume", 630, 396, 340, 56);
    menu->resume->style = UI_BTN_PRIMARY;
    menu->quit = createCharButton("Quit to menu", 630, 466, 340, 56);
    menu->pauseFocus = 0;
    menu->resultsFocus = 0;
    menu->rematchRequested = false;
    menu->handle = handleGamingMenu;
    return menu;
}
MultiplayerMenu *createMultiplayerMenu() {
    MultiplayerMenu *menu = malloc(sizeof(MultiplayerMenu));
    menu->exit = createExitButton();
    menu->exit->text = "\u2190 Leave match";
    menu->handle = handleMultiplayerMenu;
    return menu;
}
void freeMenuState(MenuState *menuState) {
    freeMainMenu(menuState->mainMenu);
    freeSoloMenu(menuState->soloMenu);
    freeBotMenu(menuState->botMenu);
    freeOnlineMenu(menuState->onlineMenu);
    freeLoginMenu(menuState->loginMenu);
    freeProfileMenu(menuState->profileMenu);
    freeLobbyMenu(menuState->lobbyMenu);
    freeMpCharMenu(menuState->mpCharMenu);
    freeSettingsMenu(menuState->settingsMenu);
    freeGamingMenu(menuState->gamingMenu);
    freeMultiplayerMenu(menuState->multiplayerMenu);
    freeCharMenu(menuState->charMenu);
    freeCreateMenu(menuState->createMenu);
    free(menuState);
}
void freeMainMenu(MainMenu *menu) {
    free(menu->exit);
    free(menu->solo->button);
    free(menu->solo);
    free(menu->online->button);
    free(menu->online);
    free(menu->settings->button);
    free(menu->settings);
    free(menu);
}
void freeSoloMenu(SoloMenu *menu) {
    free(menu->exit);
    free(menu->justMe->button);
    free(menu->justMe);
    free(menu->vsBot->button);
    free(menu->vsBot);
    free(menu);
}
void freeOnlineMenu(OnlineMenu *menu) {
    free(menu->exit);
    free(menu->host->button);
    free(menu->host);
    free(menu->join->button);
    free(menu->join);
    free(menu->profile->button);
    free(menu->profile);
    free(menu);
}
void freeLobbyMenu(LobbyMenu *menu) {
    free(menu->exit);
    free(menu->start);
    if (menu->sitLisa.id != 0) UnloadTexture(menu->sitLisa);
    if (menu->sitJiawei.id != 0) UnloadTexture(menu->sitJiawei);
    free(menu);
}
// Online character select (W-206): the W-121 duel cards, raised to leave a
// bar underneath for the opponent, the shared series format and Ready.
Rectangle mpCharCardRect(int index) {
    Rectangle r = charCardRect(index, predefinedCharacterCount());
    r.y = MP_CARD_Y;
    return r;
}
Rectangle mpOpponentPanelRect(void) {
    // aligned with the two-card sheet's left edge, whatever the card count
    return (Rectangle){ MP_BAR_X, MP_BAR_Y, 400, 100 };
}
Rectangle mpFormatButtonRect(int i) {
    float w = 92, gap = 10, total = 3 * w + 2 * gap;
    return (Rectangle){ 800 - total / 2 + i * (w + gap), MP_BAR_Y + 40, w, 52 };
}
static MenuButton *createFormatButton(const char *text, int i) {
    MenuButton *b = calloc(1, sizeof(MenuButton));
    b->rect = mpFormatButtonRect(i);
    b->fontSize = TYPE_BODY;
    b->textPos = (Vector2){ b->rect.x + (b->rect.width - uiTextWidth(FACE_UI_BOLD, text, TYPE_BODY)) / 2, b->rect.y + 14 };
    b->text = text;
    b->draw = drawButton;
    b->isMouseOnTop = isMouseOnTop;
    b->highlight = highlightButton;
    return b;
}
MpCharMenu *createMpCharMenu() {
    MpCharMenu *menu = calloc(1, sizeof(MpCharMenu));
    menu->exit = createExitButton();
    menu->exit->text = "\u2190 Leave \u00B7 Esc";
    menu->ready = createReadyButton();
    menu->bo1 = createFormatButton("Bo1", 0);
    menu->bo3 = createFormatButton("Bo3", 1);
    menu->bo5 = createFormatButton("Bo5", 2);
    int ids[3] = { CHARACTER_JIAWEI, CHARACTER_LISA, CHARACTER_BLANK };
    menu->charCount = predefinedCharacterCount();
    for (int i = 0; i < menu->charCount && i < 3; i++) getPredefinedCharacter(ids[i], &menu->chars[i]);
    menu->handle = handleMpCharMenu;
    return menu;
}
void freeMpCharMenu(MpCharMenu *menu) {
    free(menu->exit);
    free(menu->ready);
    free(menu->bo1);
    free(menu->bo3);
    free(menu->bo5);
    free(menu);
}
void enterMpCharMenu(MenuState *menuState) {
    MpCharMenu *m = menuState->mpCharMenu;
    m->selfChar = 0;
    m->peerChar = 0;
    m->selfReady = false;
    m->peerReady = false;
    Series *s = &menuState->gameState->networkState->series;
    if (s->phase != MATCH_IDLE) seriesCancel(s);
    sendHello(menuState->gameState);
    menuState->whichMenu = mpCharMenu;
}
static const char *mpPeerName(MenuState *menuState) {
    NetworkState *n = menuState->gameState->networkState;
    const char *name = n->player == server ? n->clientUsername : n->hostUsername;
    return name[0] ? name : "opponent";
}
static const char *mpCharName(MpCharMenu *m, int id) {
    for (int i = 0; i < m->charCount; i++)
        if (m->chars[i].characterId == id) return m->chars[i].name;
    return NULL;
}
// A small pill riding on a card's top edge: who picked it.
static float drawPickChip(float right, float y, const char *text, Color edge, Color ink) {
    float w = uiTextWidth(FACE_UI_BOLD, text, TYPE_CAPTION) + 28;
    Rectangle r = { right - w, y, w, 28 };
    uiPanel(r, 14, THEME_PANEL, edge, 2.0f);
    uiDrawTextCentered(FACE_UI_BOLD, text, r, TYPE_CAPTION, ink);
    return r.x - 8;
}
static void mpPick(MenuState *menuState, int id) {
    MpCharMenu *m = menuState->mpCharMenu;
    if (m->selfReady || m->selfChar == id) return;
    m->selfChar = id;
    sendCharPick(menuState->gameState, id);
}
static void mpReady(MenuState *menuState) {
    MpCharMenu *m = menuState->mpCharMenu;
    if (m->selfChar == 0 || m->selfReady) return;
    m->selfReady = true;
    sendReady(menuState->gameState);
    if (m->peerReady && menuState->gameState->networkState->player == server)
        netStartRound(menuState->gameState);
}
void handleMpCharMenu(MenuState *menuState) {
    MpCharMenu *m = menuState->mpCharMenu;
    NetworkState *network = menuState->gameState->networkState;
    int format = network->series.format;
    m->bo1->selected = format == 1;
    m->bo3->selected = format == 3;
    m->bo5->selected = format == 5;
    uiDrawTextCentered(FACE_DISPLAY, "Choose your duelist",
                       (Rectangle){ 0, MP_TITLE_Y, 1600, uiCapHeight(FACE_DISPLAY, TYPE_HEADING) }, TYPE_HEADING, THEME_CREAM);
    m->exit->draw(m->exit);
    m->exit->highlight(m->exit);
    float dt = GetFrameTime();
    Vector2 mouse = { (float)uiMouseX(), (float)uiMouseY() };
    const char *peer = mpPeerName(menuState);
    for (int i = 0; i < m->charCount; i++) {
        const CharacterDef *c = &m->chars[i];
        bool mine = c->characterId == m->selfChar;
        float target = mine ? 1.0f : 0.0f;
        float step = dt / 0.16f;
        if (m->lift[i] < target) m->lift[i] = fminf(target, m->lift[i] + step);
        else if (m->lift[i] > target) m->lift[i] = fmaxf(target, m->lift[i] - step);
        float e = m->lift[i] * m->lift[i] * (3.0f - 2.0f * m->lift[i]);
        Rectangle rest = mpCharCardRect(i);
        bool hover = !m->selfReady && CheckCollisionPointRec(mouse, rest);
        drawCharCard(c, rest, e, mine, hover, (Texture2D){ 0 }, menuState->settings);
        float chipY = rest.y - e * CHAR_CARD_LIFT - 14;
        float right = rest.x + rest.width - 24;
        if (mine) right = drawPickChip(right, chipY, m->selfReady ? "YOU \u00B7 READY" : "YOU", THEME_GOLD, THEME_GOLD);
        if (c->characterId == m->peerChar) {
            char chip[48];
            snprintf(chip, sizeof(chip), "%s%s", peer, m->peerReady ? " \u00B7 READY" : "");
            drawPickChip(right, chipY, chip, uiCharacterColor(c->characterId, THEME_CREAM), THEME_CREAM);
        }
    }
    // the bar: opponent on the left, the shared format in the middle, Ready on the right
    Rectangle op = mpOpponentPanelRect();
    Color peerAccent = uiCharacterColor(m->peerChar, THEME_PANEL_LINE);
    uiPanel(op, 14, THEME_PANEL, m->peerReady ? THEME_GOLD : peerAccent, m->peerReady ? 2.0f : 1.5f);
    uiDrawText(FACE_UI_BOLD, "OPPONENT", (Vector2){ op.x + 22, op.y + 16 }, TYPE_CAPTION, THEME_MUTED);
    float nameSize = uiFitSize(FACE_DISPLAY, peer, op.width - 44, TYPE_HEADING, 14.0f);
    uiDrawText(FACE_DISPLAY, peer, (Vector2){ op.x + 22, op.y + 38 }, nameSize, THEME_CREAM);
    const char *peerChar = mpCharName(m, m->peerChar);
    char status[64];
    if (peerChar == NULL) snprintf(status, sizeof(status), "choosing a duelist\u2026");
    else snprintf(status, sizeof(status), "%s \u00B7 %s", peerChar, m->peerReady ? "ready" : "not ready yet");
    uiDrawText(FACE_UI, status, (Vector2){ op.x + 22, op.y + op.height - 30 }, TYPE_CAPTION,
               m->peerReady ? THEME_GOLD : THEME_CREAM_DIM);
    uiDrawTextCentered(FACE_UI_BOLD, "SERIES", (Rectangle){ 600, MP_BAR_Y + 12, 400, 16 }, TYPE_CAPTION, THEME_MUTED);
    MenuButton *fmt[3] = { m->bo1, m->bo3, m->bo5 };
    for (int i = 0; i < 3; i++) {
        fmt[i]->draw(fmt[i]);
        fmt[i]->highlight(fmt[i]);
    }
    uiDrawTextCentered(FACE_UI, "either player can change it", (Rectangle){ 600, MP_BAR_Y + 100, 400, 14 },
                       TYPE_CAPTION, THEME_MUTED);
    MenuButton *ready = m->ready;
    ready->disabled = m->selfChar == 0 || m->selfReady;
    ready->text = m->selfReady ? "Waiting\u2026" : "Ready";
    ready->textPos.x = ready->rect.x + (ready->rect.width - uiTextWidth(FACE_UI_BOLD, ready->text, ready->fontSize)) / 2;
    ready->draw(ready);
    ready->highlight(ready);
    const char *readyHint = m->selfChar == 0 ? "pick a duelist first"
                          : m->selfReady ? "the match starts when both are ready" : "you can't switch once ready";
    uiDrawTextCentered(FACE_UI, readyHint, (Rectangle){ ready->rect.x, ready->rect.y + ready->rect.height + 10, ready->rect.width, 14 },
                       TYPE_CAPTION, THEME_MUTED);
    uiDrawTextCentered(FACE_UI, "\u2190 \u2192  or  A / D  switch   \u00B7   Enter  ready   \u00B7   Esc  leave",
                       (Rectangle){ 0, MP_HINT_Y, 1600, uiCapHeight(FACE_UI, TYPE_CAPTION) }, TYPE_CAPTION, THEME_MUTED);
    // input
    if (exitHit(m->exit)) {
        netCancelMatch(menuState->gameState, true);
        return;
    }
    if (!m->selfReady) {
        int cur = -1;
        for (int i = 0; i < m->charCount; i++) if (m->chars[i].characterId == m->selfChar) cur = i;
        if (uiKeyPressed(KEY_LEFT) || uiKeyPressed(KEY_A))
            mpPick(menuState, m->chars[cur <= 0 ? m->charCount - 1 : cur - 1].characterId);
        else if (uiKeyPressed(KEY_RIGHT) || uiKeyPressed(KEY_D))
            mpPick(menuState, m->chars[cur < 0 ? 0 : (cur + 1) % m->charCount].characterId);
    }
    if (uiKeyPressed(KEY_ENTER) || uiKeyPressed(KEY_KP_ENTER)) mpReady(menuState);
    if (!uiMousePressed()) return;
    for (int i = 0; i < 3; i++)
        if (fmt[i]->isMouseOnTop(fmt[i])) {
            netPickFormat(menuState->gameState, (uint8_t)(1 + 2 * i));
            return;
        }
    if (ready->isMouseOnTop(ready)) {
        mpReady(menuState);
        return;
    }
    for (int i = 0; i < m->charCount; i++) {
        Rectangle r = mpCharCardRect(i);
        r.y -= CHAR_CARD_LIFT;
        r.height += CHAR_CARD_LIFT;
        if (CheckCollisionPointRec(mouse, r)) {
            mpPick(menuState, m->chars[i].characterId);
            return;
        }
    }
}
void freeSettingsMenu(SettingsMenu *menu) {
    free(menu->exit);
    free(menu->save->button);
    free(menu->save);
    free(menu->fields);
    free(menu);
}
void freeGamingMenu(GamingMenu *menu) {
    free(menu->exit);
    free(menu->resume);
    free(menu->quit);
    free(menu);
}
void freeMultiplayerMenu(MultiplayerMenu *menu) {
    free(menu->exit);
    free(menu);
}
static void startSoloGame(MenuState *menuState, int botMode) {
    GameState *gs = menuState->gameState;
    menuState->whichMenu = gamingMenu;
    gs->settings->BotEnabled = botMode != 0 ? 1 : 0;
    gs->botMode = botMode;
    if (botMode != 0) {
        startVsAiGame(gs);
    } else {
        stopVsAiGame(gs);
        int boardW = gs->settings->GridWidth * gs->settings->BlockSize;
        gs->settings->StartX = (gs->settings->ScreenWidth - boardW) / 2;
        setBoardStartX(gs->boards->leftBoard, gs->settings->StartX, gs->settings->BlockSize);
        correctMinoPos(gs);
        correctMinoPosGhost(gs);
    }
    layoutPreviewCol(gs->previewCol, gs->settings);
    layoutHold(gs->hold, gs->settings);
}
static MenuButton *createCharButton(const char *text, float x, float y, float w, float h) {
    MenuButton *b = calloc(1, sizeof(MenuButton));
    b->rect = (Rectangle){ x, y, w, h };
    b->textPos = (Vector2){ x + 12, y + 12 };
    b->fontSize = TYPE_BODY;
    b->text = text;
    b->draw = drawButton;
    b->highlight = highlightButton;
    b->isMouseOnTop = isMouseOnTop;
    return b;
}
CharMenu *createCharMenu() {
    CharMenu *menu = calloc(1, sizeof(CharMenu));
    menu->exit = createExitButton();
    menu->play = createCharButton("Play", 650, CHAR_CARD_Y + CHAR_CARD_H + 36, 300, 64);
    menu->play->style = UI_BTN_PRIMARY;
    menu->play->fontSize = TYPE_HEADING;
    menu->charCount = loadCharacters(menu->chars, MAX_CHARACTERS);
    for (int i = 0; i < menu->charCount; i++) {
        char path[64];
        int n = 0;
        for (const char *p = menu->chars[i].name; *p && n < 50; p++)
            path[n++] = (char)tolower((unsigned char)*p);
        snprintf(path + n, sizeof(path) - n, ".png");
        char full[80];
        snprintf(full, sizeof(full), "data/chars/%s", path);
        if (IsWindowReady() && FileExists(full))
            menu->charTex[i] = LoadTexture(full);
    }
    menu->selected = menu->charCount > 0 ? 0 : -1;
    menu->returnMenu = mainMenu;
    return menu;
}
void freeCharMenu(CharMenu *menu) {
    free(menu->exit);
    free(menu->play);
    for (int i = 0; i < MAX_CHARACTERS; i++)
        if (menu->charTex[i].id != 0) UnloadTexture(menu->charTex[i]);
    free(menu);
}
// Character select: one duel card per character. Left/Right or A/D switch,
// Enter/Space plays, a click picks a card, the Play button still works.
void handleCharMenu(MenuState *menuState) {
    CharMenu *cm = menuState->charMenu;
    const char *title = menuState->pendingAction != 0 ? "Choose your duelist" : "Characters";
    uiDrawTextCentered(FACE_DISPLAY, title, (Rectangle){ 0, CHAR_TITLE_Y, 1600, uiCapHeight(FACE_DISPLAY, TYPE_HEADING) },
                       TYPE_HEADING, THEME_CREAM);
    cm->exit->draw(cm->exit);
    cm->exit->highlight(cm->exit);
    float dt = GetFrameTime();
    Vector2 mouse = { (float)uiMouseX(), (float)uiMouseY() };
    for (int i = 0; i < cm->charCount; i++) {
        float target = i == cm->selected ? 1.0f : 0.0f;
        float step = dt / 0.16f;
        if (cm->lift[i] < target) cm->lift[i] = cm->lift[i] + step > target ? target : cm->lift[i] + step;
        else if (cm->lift[i] > target) cm->lift[i] = cm->lift[i] - step < target ? target : cm->lift[i] - step;
        float e = cm->lift[i] * cm->lift[i] * (3.0f - 2.0f * cm->lift[i]);
        Rectangle rest = charCardRect(i, cm->charCount);
        drawCharCard(&cm->chars[i], rest, e, i == cm->selected, CheckCollisionPointRec(mouse, rest), cm->charTex[i],
                     menuState->settings);
    }
    if (menuState->pendingAction != 0) {
        Rectangle pr = cm->play->rect;
        cm->play->textPos.x = pr.x + (pr.width - uiTextWidth(FACE_UI_BOLD, cm->play->text, cm->play->fontSize)) / 2.0f;
        cm->play->draw(cm->play);
        cm->play->highlight(cm->play);
    }
    const char *hint = menuState->pendingAction != 0
        ? "\u2190 \u2192  or  A / D  switch   \u00B7   Enter  play   \u00B7   Esc  back"
        : "\u2190 \u2192  or  A / D  switch   \u00B7   Esc  back";
    uiDrawTextCentered(FACE_UI, hint, (Rectangle){ 0, CHAR_HINT_Y, 1600, uiCapHeight(FACE_UI, TYPE_CAPTION) },
                       TYPE_CAPTION, THEME_MUTED);
}
static void charMenuPlay(MenuState *menuState) {
    CharMenu *cm = menuState->charMenu;
    if (cm->selected < 0 && cm->charCount > 0) cm->selected = 0;
    if (cm->selected < 0 || cm->selected >= cm->charCount) return;
    applyCharacter(menuState->gameState, &cm->chars[cm->selected]);
    int action = menuState->pendingAction;
    menuState->pendingAction = 0;
    if (action == 1) startSoloGame(menuState, 0);
    else if (action == 2) startSoloGame(menuState, 2);
    else menuState->whichMenu = cm->returnMenu;
}
void handleCharMenuInput(MenuState *menuState) {
    CharMenu *cm = menuState->charMenu;
    if (cm->charCount > 0) {
        if (cm->selected < 0 || cm->selected >= cm->charCount) cm->selected = 0;
        if (uiKeyPressed(KEY_LEFT) || uiKeyPressed(KEY_A))
            cm->selected = (cm->selected + cm->charCount - 1) % cm->charCount;
        if (uiKeyPressed(KEY_RIGHT) || uiKeyPressed(KEY_D))
            cm->selected = (cm->selected + 1) % cm->charCount;
    }
    if (menuState->pendingAction != 0 &&
        (uiKeyPressed(KEY_ENTER) || uiKeyPressed(KEY_KP_ENTER) || uiKeyPressed(KEY_SPACE))) {
        charMenuPlay(menuState);
        return;
    }
    if (uiMousePressed()) {
        Vector2 mouse = { (float)uiMouseX(), (float)uiMouseY() };
        if (cm->exit->isMouseOnTop(cm->exit)) return;
        if (menuState->pendingAction != 0 && cm->play->isMouseOnTop(cm->play)) {
            charMenuPlay(menuState);
            return;
        }
        for (int i = 0; i < cm->charCount; i++) {
            Rectangle r = charCardRect(i, cm->charCount);
            r.y -= CHAR_CARD_LIFT;
            r.height += CHAR_CARD_LIFT;
            if (CheckCollisionPointRec(mouse, r)) {
                cm->selected = i;
                return;
            }
        }
    }
}
CreateMenu *createCreateMenu() {
    CreateMenu *menu = malloc(sizeof(CreateMenu));
    menu->exit = createExitButton();
    menu->botBtn = createLabeledButton("Bot settings", 300);
    menu->charBtn = createLabeledButton("Characters", 450);
    return menu;
}
void freeCreateMenu(CreateMenu *menu) {
    free(menu->exit);
    free(menu->botBtn->button);
    free(menu->botBtn);
    free(menu->charBtn->button);
    free(menu->charBtn);
    free(menu);
}
void handleCreateMenu(CreateMenu *menu) {
    menu->exit->draw(menu->exit);
    menu->exit->highlight(menu->exit);
    menu->botBtn->button->draw(menu->botBtn->button);
    menu->botBtn->button->highlight(menu->botBtn->button);
    menu->botBtn->extend(menu->botBtn);
    menu->charBtn->button->draw(menu->charBtn->button);
    menu->charBtn->button->highlight(menu->charBtn->button);
    menu->charBtn->extend(menu->charBtn);
}
// Every way off a screen (Back, Esc, a match ending, a dropped connection)
// changes whichMenu, so that change is where the screen's open prompt or
// text field is closed. Otherwise a stale flag keeps menuModalOpen() true
// and Esc-back dead on every later screen. promptHost belongs to the lobby
// (it is set in the same click that opens it), so it is only cleared when
// the lobby is left.
void menuLeaveScreen(MenuState *m, WhichMenu left) {
    switch (left) {
        case onlineMenu: m->promptJoin = false; break;
        case lobbyMenu: m->promptHost = false; break;
        case settingsMenu:
            m->listeningForBind = false;
            m->bindTarget = NULL;
            m->settingsMenu->editingField = -1;
            break;
        case botMenu: m->botMenu->editingField = -1; break;
        case profileMenu: {
            ProfileMenu *pm = m->profileMenu;
            if (pm->editing) {
                snprintf(pm->username, sizeof(pm->username), "%s", pm->usernameBefore);
                pm->usernameLen = (int)strlen(pm->username);
                pm->editing = false;
            }
            break;
        }
        default: break;
    }
}
void menuTrackScreen(MenuState *m) {
    if (m->whichMenu == m->lastMenu) return;
    menuLeaveScreen(m, m->lastMenu);
    m->lastMenu = m->whichMenu;
}
void menuToast(MenuState *menuState, const char *text) {
    snprintf(menuState->toast, sizeof(menuState->toast), "%s", text);
    menuState->toastTime = TOAST_SECONDS;
}
// A pill under the top edge, over whatever screen is up; fades out at the end.
void drawToast(MenuState *menuState) {
    if (menuState->toastTime <= 0.0f || menuState->toast[0] == '\0') return;
    float a = menuState->toastTime < 0.4f ? menuState->toastTime / 0.4f : 1.0f;
    float w = uiTextWidth(FACE_UI_BOLD, menuState->toast, TYPE_BODY) + 56;
    Rectangle r = { (1600 - w) / 2, 70, w, 44 };
    uiPanel(r, 22, ColorAlpha(THEME_PANEL, 0.96f * a), ColorAlpha(THEME_VERMILION, a), 2.0f);
    uiDrawTextCentered(FACE_UI_BOLD, menuState->toast, r, TYPE_BODY, ColorAlpha(THEME_CREAM, a));
}
void handleMenus(MenuState *menuState) {
    menuTrackScreen(menuState);
    if (menuState->toastTime > 0.0f) {
        menuState->toastTime -= GetFrameTime();
        if (menuState->toastTime <= 0.0f) menuState->toast[0] = '\0';
    }
    g_escBack = menuEscBack(menuState, uiKeyPressed(KEY_ESCAPE));
    MainMenu *mMenu = menuState->mainMenu;
    SoloMenu *sSoloMenu = menuState->soloMenu;
    OnlineMenu *oMenu = menuState->onlineMenu;
    LobbyMenu *lMenu = menuState->lobbyMenu;
    SettingsMenu *sMenu = menuState->settingsMenu;
    GamingMenu *gMenu = menuState->gamingMenu;
    MultiplayerMenu *muMenu = menuState->multiplayerMenu;
    switch(menuState->whichMenu) {
        case mainMenu: {
            handleMainMenu(mMenu);
            if(uiMousePressed() && mMenu->exit->isMouseOnTop(mMenu->exit))
                menuState->running = false;
            MenuButtonExtend *items[3] = { mMenu->solo, mMenu->online, mMenu->settings };
            int hit = menuColumnInput(items, 3, &mMenu->focus);
            if (hit == 0) {
                menuState->whichMenu = soloMenu;
                if (!uiMousePressed()) sSoloMenu->focus = 0;
            }
            if (hit == 1) {
                AccountState *account = menuState->gameState->account;
                if (account->session.valid) {
                    if (!account->profileLoaded) accountFetchProfile(account);
                    menuState->whichMenu = account->profileLoaded ? onlineMenu : loginMenu;
                    menuState->leaderboardStale = true;
                } else {
                    menuState->whichMenu = loginMenu;
                }
            }
            if (hit == 2) menuState->whichMenu = settingsMenu;
            break;
        }
        case soloMenu: {
            handleSoloMenu(sSoloMenu);
            if(exitHit(sSoloMenu->exit)) {
                menuState->whichMenu = mainMenu;
                break;
            }
            MenuButtonExtend *items[2] = { sSoloMenu->justMe, sSoloMenu->vsBot };
            int hit = menuColumnInput(items, 2, &sSoloMenu->focus);
            if (hit == 0) {
                menuState->pendingAction = 1;
                menuState->charMenu->returnMenu = soloMenu;
                menuState->whichMenu = charMenu;
            }
            if (hit == 1) {
                menuState->botMenu->returnMenu = soloMenu;
                menuState->whichMenu = botMenu;
            }
            break;
        }
        case botMenu: {
            BotMenu *bMenu = menuState->botMenu;
            handleBotMenu(bMenu);
            if(exitHit(bMenu->exit)) {
                menuState->whichMenu = bMenu->returnMenu;
                break;
            }
            if(uiMousePressed()) {
                if(bMenu->returnMenu != createMenu && bMenu->start->isMouseOnTop(bMenu->start)) {
                    menuState->pendingAction = 2;
                    menuState->charMenu->returnMenu = botMenu;
                    menuState->whichMenu = charMenu;
                }
            }
            handleBotMenuInput(menuState);
            break;
        }
        case onlineMenu:
            {
                // W-320: an invite link (?room=ABCD) opens the Join prompt with the code in it
                char room[8];
                if (chatTakeUrlRoom(room, sizeof(room))) {
                    snprintf(menuState->joinIpBuffer, sizeof(menuState->joinIpBuffer), "%s", room);
                    menuState->joinIpLength = (int)strlen(menuState->joinIpBuffer);
                    menuState->promptJoin = true;
                    menuState->isHosting = false;
                }
            }
            if (menuState->leaderboardStale) {
                AccountState *account = menuState->gameState->account;
                if (account->session.valid && account->profileLoaded) {
                    menuState->leaderboardStale = false;
                    accountFetchLeaderboard(account);
                }
            }
            handleOnlineMenu(oMenu);
            drawOnlineExtras(menuState);
            {
                bool joinOpen = menuState->promptJoin;
                promptJoin(menuState);
                if (joinOpen) {  // the prompt is modal: nothing under it takes the click
                    promptOwnsClicks(menuState, &menuState->promptJoin);
                    break;
                }
            }
            if(exitHit(oMenu->exit)) {
                menuState->whichMenu = mainMenu;
                break;
            }
            {
                MenuButtonExtend *items[3] = { oMenu->host, oMenu->join, oMenu->profile };
                int hit = menuColumnInput(items, 3, &oMenu->focus);
                if (hit == 0) {
                    if (createHost(menuState->gameState->networkState)) {
                        menuState->promptHost = true;
                        menuState->isHosting = true;
                        menuState->whichMenu = lobbyMenu;
                        chatRoomOpened(menuState->gameState, GetTime());
                    } else {
                        dbgLog("host failed: port bind");
                    }
                } else if (hit == 1) {
                    menuState->promptJoin = true;
                    menuState->isHosting = false;
                } else if (hit == 2) {
                    AccountState *account = menuState->gameState->account;
                    ProfileMenu *pm = menuState->profileMenu;
                    snprintf(pm->username, sizeof(pm->username), "%s", account->profile.username);
                    pm->usernameLen = (int)strlen(pm->username);
                    pm->editing = false;
                    account->statusMsg[0] = '\0';
                    account->statusInfo = false;
                    menuState->whichMenu = profileMenu;
                }
            }
            break;
        case loginMenu:
            handleLoginMenu(menuState);
            break;
        case profileMenu:
            handleProfileMenu(menuState);
            break;
        case lobbyMenu:
            handleLobbyMenu(menuState);
            drawLobby(menuState);
            chatDrawLobby(menuState->gameState);  // W-320/321: room chip + chat, under the host popup
            {
                bool hostOpen = menuState->promptHost;
                promptHost(menuState);
                if (hostOpen) {
                    promptOwnsClicks(menuState, &menuState->promptHost);
                    break;
                }
            }
            if(exitHit(lMenu->exit)) {
                netLeaveLobby(menuState->gameState);
                break;
            }
            if(uiMousePressed()) {
                if(lMenu->start->isMouseOnTop(lMenu->start) && lobbyCanStart(menuState)) {
                    sendCharSelect(menuState->gameState);
                    enterMpCharMenu(menuState);
                }
            }
            break;
        case mpCharMenu:
            handleMpCharMenu(menuState);
            break;
        case settingsMenu: {
            GameState *gs = menuState->gameState;
            if (gs->boards->leftBoard->xBlocks != gs->settings->GridWidth ||
                gs->boards->leftBoard->yBlocks != gs->settings->GridHeight) {
                rebuildBoardLayouts(gs);
                resetGame(gs);
            }
            if (gs->dead || gs->mino == NULL) resetGame(gs);
            gs->stamina += gs->staminaRegen * GetFrameTime();
            if (gs->stamina > gs->staminaMax) gs->stamina = gs->staminaMax;
            handleSettingsMenu(sMenu);
            if (sMenu->editingField < 0 && !menuState->listeningForBind) {
                pollInputEvents(gs);
                processInputsFixed(gs, GetFrameTime());
            }
            promptBindingListen(menuState);
            if(exitHit(sMenu->exit)) {
                menuState->whichMenu = mainMenu;
                stopVsAiGame(gs);
                break;
            }
            if(uiMousePressed()) {
                if(sMenu->save->button->isMouseOnTop(sMenu->save->button)) {
                    dbgLog("settings saved");
                    saveSettings(menuState->settings, "data/settings.txt");
                    loadSettings(menuState->settings, "data/settings.txt");
                    rebuildBoardLayouts(menuState->gameState);
                    break;
                }
            }
            handleSettingsMenuInput(menuState);
            break;
        }
        case gamingMenu:
            handleGamingMenu(gMenu);
            if (!gamingMenuInput(menuState, exitHit(gMenu->exit)) && menuState->whichMenu == gamingMenu)
                resultsCardInput(menuState);
            break;
        case multiplayerMenu:
            handleMultiplayerMenu(muMenu);
            if(uiMousePressed()) {
                if(muMenu->exit->isMouseOnTop(muMenu->exit))
                    netCancelMatch(menuState->gameState, true);
            }
            break;
        case createMenu: {
            CreateMenu *crMenu = menuState->createMenu;
            handleCreateMenu(crMenu);
            if(exitHit(crMenu->exit)) {
                menuState->whichMenu = mainMenu;
                break;
            }
            if(uiMousePressed()) {
                if(crMenu->botBtn->button->isMouseOnTop(crMenu->botBtn->button)) {
                    menuState->botMenu->returnMenu = createMenu;
                    menuState->whichMenu = botMenu;
                    break;
                }
                if(crMenu->charBtn->button->isMouseOnTop(crMenu->charBtn->button)) {
                    menuState->pendingAction = 0;
                    menuState->charMenu->returnMenu = createMenu;
                    menuState->whichMenu = charMenu;
                    break;
                }
            }
            break;
        }
        case charMenu: {
            CharMenu *cMenu = menuState->charMenu;
            handleCharMenu(menuState);
            if(exitHit(cMenu->exit)) {
                menuState->whichMenu = cMenu->returnMenu;
                break;
            }
            handleCharMenuInput(menuState);
            break;
        }
    }
}
// "Yomiya" in Dela Gothic One with a small lantern crest, above the column.
static void drawMenuLogo(const char *section) {
    float y = MENU_LOGO_Y;
    float cap = uiCapHeight(FACE_DISPLAY, TYPE_LOGO);
    Vector2 c = { MENU_COL_X + 14, y + cap / 2 };
    DrawCircleGradient(c, 26, ColorAlpha(THEME_GOLD, 0.25f), ColorAlpha(THEME_GOLD, 0.0f));
    DrawEllipseV(c, 12, 16, THEME_VERMILION);
    DrawEllipseV((Vector2){ c.x, c.y + 1 }, 7, 11, ColorAlpha(themeLighten(THEME_VERMILION, 0.4f), 0.6f));
    DrawRectangleRec((Rectangle){ c.x - 7, c.y - 18, 14, 3 }, THEME_INK);
    DrawRectangleRec((Rectangle){ c.x - 7, c.y + 15, 14, 3 }, THEME_INK);
    uiDrawText(FACE_DISPLAY, "Yomiya", (Vector2){ MENU_COL_X + 40, y }, TYPE_LOGO, THEME_CREAM);
    if (section != NULL)
        uiDrawText(FACE_UI_BOLD, section, (Vector2){ MENU_COL_X + 2, MENU_COL_Y - 34 }, TYPE_CAPTION, THEME_GOLD);
}
static void drawColumn(MenuButtonExtend **items, int n) {
    for (int i = 0; i < n; i++) {
        items[i]->button->draw(items[i]->button);
        items[i]->button->highlight(items[i]->button);
    }
}
// Column menus: the mouse (when it moves) or Up/Down/W/S moves the focus; a click
// or Enter/Space activates. Returns the activated index or -1.
int menuColumnInput(MenuButtonExtend **items, int n, int *focus) {
    static int lastX = -1, lastY = -1;
    bool moved = uiMouseX() != lastX || uiMouseY() != lastY;
    lastX = uiMouseX();
    lastY = uiMouseY();
    for (int i = 0; i < n; i++)
        if ((moved || uiMousePressed()) && items[i]->button->wasHovered) *focus = i;
    if (uiKeyPressed(KEY_DOWN) || uiKeyPressed(KEY_S)) *focus = *focus < 0 ? 0 : (*focus + 1) % n;
    if (uiKeyPressed(KEY_UP) || uiKeyPressed(KEY_W)) *focus = *focus < 0 ? n - 1 : (*focus + n - 1) % n;
    int hit = -1;
    if (uiMousePressed())
        for (int i = 0; i < n; i++)
            if (items[i]->button->isMouseOnTop(items[i]->button)) hit = i;
    if (hit < 0 && *focus >= 0 && (uiKeyPressed(KEY_ENTER) || uiKeyPressed(KEY_SPACE))) hit = *focus;
    for (int i = 0; i < n; i++) items[i]->button->focused = i == *focus;
    return hit;
}
void handleMainMenu(MainMenu *menu) {
    drawMenuLogo(NULL);
    menu->exit->draw(menu->exit);
    menu->exit->highlight(menu->exit);
    MenuButtonExtend *items[3] = { menu->solo, menu->online, menu->settings };
    drawColumn(items, 3);
}
void handleSoloMenu(SoloMenu *menu) {
    drawMenuLogo("SOLO");
    menu->exit->draw(menu->exit);
    menu->exit->highlight(menu->exit);
    MenuButtonExtend *items[2] = { menu->justMe, menu->vsBot };
    drawColumn(items, 2);
}
void handleOnlineMenu(OnlineMenu *menu) {
    drawMenuLogo("ONLINE");
    menu->exit->draw(menu->exit);
    menu->exit->highlight(menu->exit);
    MenuButtonExtend *items[3] = { menu->host, menu->join, menu->profile };
    drawColumn(items, 3);
}
Rectangle onlineAccountRect(void) {
    return (Rectangle){ 600, 140, 980, 50 };
}
// W-148: the leaderboard is a panel on the right, clear of the left button column.
Rectangle onlineLeaderboardRect(void) {
    return (Rectangle){ 600, 220, 980, 670 };
}
void drawOnlineExtras(MenuState *menuState) {
    AccountState *account = menuState->gameState->account;
    Rectangle info = onlineAccountRect();
    uiPanel(info, 12.0f, THEME_PANEL, THEME_PANEL_LINE, 1.5f);
    const char *name = account->profile.username[0] ? account->profile.username : "(no profile)";
    char meta[128];
    if (account->session.guest)
        snprintf(meta, sizeof(meta), "guest  \u00B7  unranked");
    else
        snprintf(meta, sizeof(meta), "ELO %d  \u00B7  %dW / %dL",
                 account->profile.elo, account->profile.wins, account->profile.losses);
    float y = uiCenteredY(FACE_UI_BOLD, info, TYPE_BODY);
    uiDrawText(FACE_UI_BOLD, name, (Vector2){ (int)info.x + 20, y }, TYPE_BODY, THEME_CREAM);
    uiDrawText(FACE_UI, meta, (Vector2){ (int)info.x + 36 + uiTextWidth(FACE_UI_BOLD, name, TYPE_BODY), y },
               TYPE_BODY, THEME_CREAM_DIM);
    Rectangle board = onlineLeaderboardRect();
    uiPanel(board, 16.0f, THEME_PANEL, THEME_PANEL_LINE, 1.5f);
    uiDrawText(FACE_DISPLAY, "Leaderboard", (Vector2){ (int)board.x + 24, (int)board.y + 22 }, TYPE_HEADING, THEME_CREAM);
    for (int i = 0; i < account->leaderboardCount && i < LEADERBOARD_MAX; i++) {
        Rectangle row = leaderboardRowRect(i);
        if (i % 2 == 0) uiPanel(row, 6.0f, ColorAlpha(THEME_SKY_LOW, 0.35f), BLANK, 0.0f);
        char rank[8], elo[16];
        snprintf(rank, sizeof(rank), "%d", i + 1);
        snprintf(elo, sizeof(elo), "%d", account->leaderboard[i].elo);
        float ty = uiCenteredY(FACE_UI, row, TYPE_BODY);
        uiDrawTabularRight(FACE_UI_BOLD, rank, row.x + 30, ty, TYPE_BODY, i < 3 ? THEME_GOLD : THEME_MUTED);
        uiDrawText(FACE_UI, account->leaderboard[i].username, (Vector2){ row.x + 44, ty }, TYPE_BODY, THEME_CREAM);
        uiDrawTabularRight(FACE_UI_BOLD, elo, row.x + row.width - 10, ty, TYPE_BODY, THEME_CREAM_DIM);
    }
    if (account->leaderboardCount == 0)
        uiDrawText(FACE_UI, "no ranked players yet", (Vector2){ (int)board.x + 24, (int)board.y + 74 }, TYPE_BODY, THEME_MUTED);
}
// Leaderboard row i: 30 px pitch under the heading, inside the panel.
Rectangle leaderboardRowRect(int i) {
    Rectangle board = onlineLeaderboardRect();
    return (Rectangle){ board.x + 14, board.y + 68 + i * 30, board.width - 28, 28 };
}
float measureTextWidth(const char *text, float fontSize) {
    return uiTextWidth(FACE_UI, text, fontSize);
}
float caretX(Rectangle field, const char *text, float fontSize) {
    return field.x + 12.0f + measureTextWidth(text, fontSize);
}
bool keyRepeatTick(bool held, float dt, float *timer) {
    if (!held) {
        *timer = 0.0f;
        return false;
    }
    float before = *timer;
    *timer += dt;
    if (before <= 0.0f) return false;
    if (before < KEY_REPEAT_DELAY && *timer >= KEY_REPEAT_DELAY) return true;
    if (*timer > KEY_REPEAT_DELAY) {
        float prev = before - KEY_REPEAT_DELAY;
        if (prev < 0.0f) prev = 0.0f;
        float over = *timer - KEY_REPEAT_DELAY;
        return (int)(over / KEY_REPEAT_RATE) > (int)(prev / KEY_REPEAT_RATE);
    }
    return false;
}
static bool backspaceHit(float *timer) {
    if (uiKeyPressed(KEY_BACKSPACE) || uiKeyPressed(KEY_DELETE)) {
        keyRepeatTick(false, 0.0f, timer);
        return true;
    }
    bool held = uiKeyDown(KEY_BACKSPACE) || uiKeyDown(KEY_DELETE);
    return keyRepeatTick(held, GetFrameTime(), timer);
}
// First byte of `text` to show so its tail (where the caret is) fits innerW.
int textFieldVisibleStart(const char *text, float size, float innerW) {
    int start = 0, n = (int)strlen(text);
    while (start < n && uiTextWidth(FACE_UI, text + start, size) > innerW) {
        start++;
        while (start < n && ((unsigned char)text[start] & 0xC0) == 0x80) start++;  // whole UTF-8 chars
    }
    return start;
}
static void drawTextField(Rectangle rect, const char *label, const char *value, bool active) {
    uiDrawText(FACE_UI, label, (Vector2){ (int)rect.x, (int)rect.y - 26 }, TYPE_BODY, THEME_CREAM_DIM);
    uiPanel(rect, 8.0f, ColorAlpha(THEME_SKY_LOW, 0.9f), active ? THEME_GOLD : THEME_PANEL_LINE, active ? 2.0f : 1.5f);
    // long values scroll: the tail stays in view, nothing is drawn past the field
    const char *shown = value + textFieldVisibleStart(value, TYPE_BODY, rect.width - 24);
    float y = uiCenteredY(FACE_UI, rect, TYPE_BODY);
    if (IsWindowReady()) BeginScissorMode((int)rect.x + 4, (int)rect.y, (int)rect.width - 8, (int)rect.height);
    uiDrawText(FACE_UI, shown, (Vector2){ (int)rect.x + 12, y }, TYPE_BODY, THEME_CREAM);
    if (IsWindowReady()) EndScissorMode();
    if (active && (int)(GetTime() * 2) % 2 == 0) {
        float cx = caretX(rect, shown, TYPE_BODY);
        DrawLineEx((Vector2){ cx, rect.y + 10 }, (Vector2){ cx, rect.y + rect.height - 10 }, 2, THEME_GOLD);
    }
}
// Password field: one dot per character, centred on the field's middle line;
// long passwords scroll like text so the caret stays inside.
#define SECRET_DOT_PITCH 14.0f
float secretDotsX(Rectangle rect, int len) {
    int fit = (int)((rect.width - 24) / SECRET_DOT_PITCH);
    int shown = len < fit ? len : fit;
    return rect.x + 12 + shown * SECRET_DOT_PITCH;  // caret x
}
static void drawSecretField(Rectangle rect, const char *label, int len, bool active) {
    drawTextField(rect, label, "", false);
    if (active) uiPanel(rect, 8.0f, BLANK, THEME_GOLD, 2.0f);
    float cy = rect.y + rect.height / 2.0f;
    int fit = (int)((rect.width - 24) / SECRET_DOT_PITCH);
    int shown = len < fit ? len : fit;
    for (int i = 0; i < shown; i++)
        DrawCircleV((Vector2){ rect.x + 12 + SECRET_DOT_PITCH * i + SECRET_DOT_PITCH / 2 - 2, cy }, 4.0f, THEME_CREAM);
    if (active && (int)(GetTime() * 2) % 2 == 0) {
        float cx = secretDotsX(rect, len);
        DrawLineEx((Vector2){ cx, rect.y + 10 }, (Vector2){ cx, rect.y + rect.height - 10 }, 2, THEME_GOLD);
    }
}
static void loginFieldInput(int maxLen, char *buf, int *len, float *repeatTimer) {
    int ch = uiCharPressed();
    while (ch > 0) {
        if (*len < maxLen && ch >= 32 && ch < 127) {
            buf[*len] = (char)ch;
            (*len)++;
            buf[*len] = '\0';
        }
        ch = uiCharPressed();
    }
    if (backspaceHit(repeatTimer) && *len > 0) {
        (*len)--;
        buf[*len] = '\0';
    }
}
static void loginLogin(MenuState *menuState) {
    LoginMenu *menu = menuState->loginMenu;
    AccountState *account = menuState->gameState->account;
    if (!strchr(menu->email, '@')) {
        snprintf(account->statusMsg, sizeof(account->statusMsg), "enter a valid email");
        account->statusInfo = false;
        return;
    }
    account->statusMsg[0] = '\0';
    account->statusInfo = false;
    if (accountLogin(account, menu->email, menu->password) == 0 &&
        accountFetchProfile(account) == 0) {
        menuState->whichMenu = onlineMenu;
        menuState->leaderboardStale = true;
    }
}
void loginSignup(MenuState *menuState) {
    LoginMenu *menu = menuState->loginMenu;
    AccountState *account = menuState->gameState->account;
    if (!strchr(menu->email, '@')) {
        snprintf(account->statusMsg, sizeof(account->statusMsg), "enter a valid email");
        account->statusInfo = false;
        return;
    }
    account->statusMsg[0] = '\0';
    account->statusInfo = false;
    // 0: the sign-up came back with a session (email confirmation off) - straight in.
    // SIGNUP_PENDING: confirmation is on; the gold notice stays up until they log in.
    if (accountSignup(account, menu->email, menu->password) == 0 &&
        accountFetchProfile(account) == 0) {
        menuState->whichMenu = onlineMenu;
        menuState->leaderboardStale = true;
    }
}
void handleLoginMenu(MenuState *menuState) {
    LoginMenu *menu = menuState->loginMenu;
    AccountState *account = menuState->gameState->account;
    Rectangle panel = { 480, 100, 640, 640 };
    uiPanel(panel, 14.0f, ColorAlpha(THEME_PANEL, 0.94f), THEME_PANEL_LINE, 1.5f);
    menu->exit->draw(menu->exit);
    menu->exit->highlight(menu->exit);
    menu->login->draw(menu->login);
    menu->login->highlight(menu->login);
    menu->signup->draw(menu->signup);
    menu->signup->highlight(menu->signup);
    menu->guest->draw(menu->guest);
    menu->guest->highlight(menu->guest);
    uiDrawText(FACE_DISPLAY, "Yomiya online", (Vector2){ 540, 126 }, TYPE_HEADING, THEME_CREAM);
    uiDrawText(FACE_UI, "sign up with email + password (6+ characters)", (Vector2){ 540, 172 }, TYPE_BODY, THEME_MUTED);
    drawTextField(menu->emailRect, "Email", menu->email, menu->activeField == 0);
    drawSecretField(menu->passwordRect, "Password", menu->passwordLen, menu->activeField == 1);
    if (account->statusMsg[0] != '\0')
        uiDrawText(FACE_UI, account->statusMsg, (Vector2){ 540, 516 }, TYPE_BODY,
                   account->statusInfo ? THEME_GOLD : THEME_VERMILION);
    uiDrawText(FACE_UI, "Enter: login / sign up - Esc: back", (Vector2){ 540, 556 }, TYPE_BODY, THEME_MUTED);
    if (uiMousePressed()) {
        Vector2 mouse = GetMousePosition();
        if (CheckCollisionPointRec(mouse, menu->emailRect)) {
            if (menu->activeField != 0) { menu->repeatTimer[0] = 0; menu->repeatTimer[1] = 0; }
            menu->activeField = 0;
        } else if (CheckCollisionPointRec(mouse, menu->passwordRect)) {
            if (menu->activeField != 1) { menu->repeatTimer[0] = 0; menu->repeatTimer[1] = 0; }
            menu->activeField = 1;
        }
        if (menu->exit->isMouseOnTop(menu->exit)) {
            menuState->whichMenu = mainMenu;
            account->statusMsg[0] = '\0';
            account->statusInfo = false;
        }
        if (menu->login->isMouseOnTop(menu->login)) loginLogin(menuState);
        if (menu->signup->isMouseOnTop(menu->signup)) loginSignup(menuState);
        if (menu->guest->isMouseOnTop(menu->guest)) {
            if (accountLoginGuest(account) == 0) {
                menuState->whichMenu = onlineMenu;
                menuState->leaderboardStale = true;
            }
        }
    }
    if (menu->activeField == 0) loginFieldInput(LOGIN_EMAIL_MAX - 1, menu->email, &menu->emailLen, &menu->repeatTimer[0]);
    else loginFieldInput(LOGIN_PASSWORD_MAX - 1, menu->password, &menu->passwordLen, &menu->repeatTimer[1]);
    if (uiKeyPressed(KEY_ENTER)) {
        if (menu->activeField == 0) loginLogin(menuState);
        else loginSignup(menuState);
    }
    if (uiKeyPressed(KEY_ESCAPE)) {
        menuState->whichMenu = mainMenu;
        account->statusMsg[0] = '\0';
        account->statusInfo = false;
    }
}
// W-153: Save is only enabled while the username is 3-16 chars.
bool profileSaveEnabled(const ProfileMenu *menu) {
    return menu->usernameLen >= 3 && menu->usernameLen <= PROFILE_USERNAME_MAX;
}
void handleProfileMenu(MenuState *menuState) {
    ProfileMenu *menu = menuState->profileMenu;
    AccountState *account = menuState->gameState->account;
    Rectangle panel = { 460, 110, 680, 560 };
    uiPanel(panel, 14.0f, ColorAlpha(THEME_PANEL, 0.94f), THEME_PANEL_LINE, 1.5f);
    menu->save->disabled = !profileSaveEnabled(menu);
    menu->exit->draw(menu->exit);
    menu->exit->highlight(menu->exit);
    menu->save->draw(menu->save);
    menu->save->highlight(menu->save);
    menu->logout->draw(menu->logout);
    menu->logout->highlight(menu->logout);
    uiDrawText(FACE_DISPLAY, "Profile", (Vector2){ 500, 150 }, TYPE_HEADING, THEME_CREAM);
    char stats[256];
    if (account->session.guest)
        snprintf(stats, sizeof(stats), "guest    ELO: \u2014    id %s", account->session.userId);
    else
        snprintf(stats, sizeof(stats), "ELO %d    %d wins / %d losses    id %s",
                 account->profile.elo, account->profile.wins, account->profile.losses, account->session.userId);
    uiDrawText(FACE_UI, stats, (Vector2){ 500, 200 }, TYPE_BODY, THEME_CREAM);
    drawTextField(menu->usernameRect, "Username (3-16 chars)", menu->username, menu->editing);
    if (account->statusMsg[0] != '\0')
        uiDrawText(FACE_UI, account->statusMsg, (Vector2){ 500, 500 }, TYPE_BODY, strncmp(account->statusMsg, "username saved", 14) == 0 ? THEME_GOLD : THEME_VERMILION);
    if (exitHit(menu->exit)) {
        menuState->whichMenu = onlineMenu;
        account->statusMsg[0] = '\0';
        account->statusInfo = false;
        return;
    }
    if (uiMousePressed()) {
        Vector2 mouse = GetMousePosition();
        if (CheckCollisionPointRec(mouse, menu->usernameRect)) {
            profileBeginEdit(menu);
        } else if (!menu->save->disabled && menu->save->isMouseOnTop(menu->save)) {
            if (accountUpdateUsername(account, menu->username) == 0)
                menuState->leaderboardStale = true;
        } else if (menu->logout->isMouseOnTop(menu->logout)) {
            accountClearSession(account);
            menuState->whichMenu = loginMenu;
        } else {
            menu->editing = false;
        }
    }
    profileEditInput(menu);
}
void profileBeginEdit(ProfileMenu *menu) {
    if (!menu->editing) snprintf(menu->usernameBefore, sizeof(menu->usernameBefore), "%s", menu->username);
    menu->editing = true;
    menu->repeatTimer = 0;
}
void profileEditInput(ProfileMenu *menu) {
    if (!menu->editing) return;
    int ch = uiCharPressed();
    while (ch > 0) {
        if (menu->usernameLen < PROFILE_USERNAME_MAX - 1 &&
            (isalnum(ch) || ch == '_')) {
            menu->username[menu->usernameLen] = (char)tolower(ch);
            menu->usernameLen++;
            menu->username[menu->usernameLen] = '\0';
        }
        ch = uiCharPressed();
    }
    if (backspaceHit(&menu->repeatTimer) && menu->usernameLen > 0) {
        menu->usernameLen--;
        menu->username[menu->usernameLen] = '\0';
    }
    if (uiKeyPressed(KEY_ENTER)) menu->editing = false;
    if (uiKeyPressed(KEY_ESCAPE)) {
        snprintf(menu->username, sizeof(menu->username), "%s", menu->usernameBefore);
        menu->usernameLen = (int)strlen(menu->username);
        menu->editing = false;
    }
}
void handleLobbyMenu(MenuState *menu) {
    NetworkState *network = menu->gameState->networkState;
    menu->lobbyMenu->exit->draw(menu->lobbyMenu->exit);
    menu->lobbyMenu->exit->highlight(menu->lobbyMenu->exit);
    if(menu->isHosting) {
        MenuButton *start = menu->lobbyMenu->start;
        // W-153: no peer yet -> Start is drawn disabled (slate, muted text) and does nothing
        start->disabled = !lobbyCanStart(menu);
        if (start->disabled)
            uiDrawText(FACE_UI, "waiting for a player to join\u2026",
                       (Vector2){ start->rect.x, start->rect.y - 24 }, TYPE_CAPTION, THEME_MUTED);
        start->draw(start);
        start->highlight(start);
    }
    (void)network;
}
// The host can only start once a player has joined.
bool lobbyCanStart(MenuState *menu) {
    return menu->isHosting && menu->gameState->networkState->peerConnected;
}
const int RESOLUTIONS[RESOLUTION_COUNT][2] = { {1080, 720}, {1600, 900}, {1920, 1080}, {2560, 1440} };
// Picks resolution k and shrinks BlockSize if the board would no longer fit.
void applyResolution(Settings *settings, int k) {
    if (k < 0 || k >= RESOLUTION_COUNT) return;
    settings->ScreenWidth = RESOLUTIONS[k][0];
    settings->ScreenHeight = RESOLUTIONS[k][1];
    settings->BlockSize = fitBlockSize(settings);
    if (IsWindowReady()) SetWindowSize(RESOLUTIONS[k][0], RESOLUTIONS[k][1]);
}
#define SETTINGS_VALUE_DX 250.0f   // value column, from the row's left edge
static Rectangle resolutionButton(Rectangle row, int k) {
    return (Rectangle){ row.x + SETTINGS_VALUE_DX + k * 103, row.y, 98, row.height };
}
static const char *RESOLUTION_LABELS[4] = { "1080x720", "1600x900", "1920x1080", "2560x1440" };

const char *keyDisplayName(int key) {
    switch (key) {
        // W-154: key labels are words, not camelCase ("ArrowLeft" -> "Left")
        case KEY_UP: return "Up";
        case KEY_DOWN: return "Down";
        case KEY_LEFT: return "Left";
        case KEY_RIGHT: return "Right";
        case KEY_SPACE: return "Space";
        case KEY_ENTER: return "Enter";
        case KEY_ESCAPE: return "Esc";
        case KEY_BACKSPACE: return "Backspace";
        case KEY_TAB: return "Tab";
        case KEY_ZERO: return "0";
        case KEY_ONE: return "1";
        case KEY_TWO: return "2";
        case KEY_THREE: return "3";
        case KEY_FOUR: return "4";
        case KEY_FIVE: return "5";
        case KEY_SIX: return "6";
        case KEY_SEVEN: return "7";
        case KEY_EIGHT: return "8";
        case KEY_NINE: return "9";
        case KEY_A: return "A";
        case KEY_B: return "B";
        case KEY_C: return "C";
        case KEY_D: return "D";
        case KEY_E: return "E";
        case KEY_F: return "F";
        case KEY_G: return "G";
        case KEY_H: return "H";
        case KEY_I: return "I";
        case KEY_J: return "J";
        case KEY_K: return "K";
        case KEY_L: return "L";
        case KEY_M: return "M";
        case KEY_N: return "N";
        case KEY_O: return "O";
        case KEY_P: return "P";
        case KEY_Q: return "Q";
        case KEY_R: return "R";
        case KEY_S: return "S";
        case KEY_T: return "T";
        case KEY_U: return "U";
        case KEY_V: return "V";
        case KEY_W: return "W";
        case KEY_X: return "X";
        case KEY_Y: return "Y";
        case KEY_Z: return "Z";
        // W-460: left and right modifiers can hold different binds, so the
        // right ones say so
        case KEY_LEFT_SHIFT: return "Shift";
        case KEY_RIGHT_SHIFT: return "R Shift";
        case KEY_LEFT_CONTROL: return "Ctrl";
        case KEY_RIGHT_CONTROL: return "R Ctrl";
        case KEY_LEFT_ALT: return "Alt";
        case KEY_RIGHT_ALT: return "R Alt";
        case KEY_LEFT_SUPER: return "Super";
        case KEY_RIGHT_SUPER: return "R Super";
        case KEY_CAPS_LOCK: return "Caps";
        case KEY_INSERT: return "Ins";
        case KEY_DELETE: return "Del";
        case KEY_HOME: return "Home";
        case KEY_END: return "End";
        case KEY_PAGE_UP: return "PgUp";
        case KEY_PAGE_DOWN: return "PgDn";
        case KEY_APOSTROPHE: return "'";
        case KEY_COMMA: return ",";
        case KEY_MINUS: return "-";
        case KEY_PERIOD: return ".";
        case KEY_SLASH: return "/";
        case KEY_SEMICOLON: return ";";
        case KEY_EQUAL: return "=";
        case KEY_LEFT_BRACKET: return "[";
        case KEY_BACKSLASH: return "\\";
        case KEY_RIGHT_BRACKET: return "]";
        case KEY_GRAVE: return "`";
        case KEY_KP_DECIMAL: return "Num .";
        case KEY_KP_DIVIDE: return "Num /";
        case KEY_KP_MULTIPLY: return "Num *";
        case KEY_KP_SUBTRACT: return "Num -";
        case KEY_KP_ADD: return "Num +";
        case KEY_KP_ENTER: return "Num Enter";
        case KEY_KP_EQUAL: return "Num =";
        default: break;
    }
    // F1..F12 and the numpad digits, then whatever the platform names (the
    // web build names nothing), then the code itself: never an empty label
    static char buf[4][16];
    static int next = 0;
    char *out = buf[next];
    next = (next + 1) % 4;
    if (key >= KEY_F1 && key <= KEY_F12) snprintf(out, sizeof(buf[0]), "F%d", key - KEY_F1 + 1);
    else if (key >= KEY_KP_0 && key <= KEY_KP_9) snprintf(out, sizeof(buf[0]), "Num %d", key - KEY_KP_0);
    else {
        const char *name = IsWindowReady() ? GetKeyName(key) : NULL;
        if (name != NULL && name[0] != '\0') return name;
        snprintf(out, sizeof(buf[0]), "Key %d", key);
    }
    return out;
}
static const char *PRESET_LABELS[5] = { "Minimal", "Low", "Medium", "High", "Custom" };
static const char *ZEN_STYLE_LABELS[2] = { "Classic", "Ink" };
static Rectangle zenStyleButton(Rectangle row, int k) {
    return (Rectangle){ row.x + SETTINGS_VALUE_DX + k * 138, row.y + 2, 130, row.height - 4 };
}
#define SETTINGS_LIST_TOP 170.0f
#define SETTINGS_LIST_BOTTOM 680.0f
#define SETTINGS_ROW_H 34.0f
#define SETTINGS_HEADER_H 40.0f
#define SETTINGS_PANEL_X 40.0f
#define SETTINGS_PANEL_W 880.0f
#define SETTINGS_LIST_X 232.0f     // right of the tab rail
#define SETTINGS_TAB_H 50.0f
#define SETTINGS_SLIDER_TAIL 130.0f  // room right of a slider for its value
static const char *SETTINGS_TAB_NAMES[SETTINGS_TAB_COUNT] = { "Display", "Graphics", "Sound", "Handling", "Controls", "Colours" };
const char *settingsTabName(int tab) {
    return (tab >= 0 && tab < SETTINGS_TAB_COUNT) ? SETTINGS_TAB_NAMES[tab] : "";
}
int settingsFieldTab(const SettingField *field) {
    if (field->type == SETTING_KEY) return SETTINGS_TAB_CONTROLS;
    static const struct { const char *section; int tab; } MAP[] = {
        { "Screen", SETTINGS_TAB_DISPLAY }, { "Board", SETTINGS_TAB_DISPLAY }, { "Sound", SETTINGS_TAB_SOUND },
        { "Graphics", SETTINGS_TAB_GRAPHICS }, { "Scene", SETTINGS_TAB_GRAPHICS },
        { "Handling", SETTINGS_TAB_HANDLING }, { "Controls", SETTINGS_TAB_CONTROLS },
        { "Colours", SETTINGS_TAB_COLOURS },
    };
    for (size_t k = 0; k < sizeof(MAP) / sizeof(MAP[0]); k++)
        if (field->section != NULL && strcmp(field->section, MAP[k].section) == 0) return MAP[k].tab;
    return SETTINGS_TAB_DISPLAY;  // an unknown section still shows somewhere
}
Rectangle settingsListRect(void) {
    return (Rectangle){ SETTINGS_LIST_X, SETTINGS_LIST_TOP, SETTINGS_PANEL_X + SETTINGS_PANEL_W - SETTINGS_LIST_X,
                        SETTINGS_LIST_BOTTOM - SETTINGS_LIST_TOP };
}
Rectangle settingsTabRect(int tab) {
    return (Rectangle){ SETTINGS_PANEL_X + 12, SETTINGS_LIST_TOP + 8 + tab * (SETTINGS_TAB_H + 6),
                        SETTINGS_LIST_X - SETTINGS_PANEL_X - 30, SETTINGS_TAB_H };
}
void settingsSelectTab(SettingsMenu *menu, int tab) {
    tab = ((tab % SETTINGS_TAB_COUNT) + SETTINGS_TAB_COUNT) % SETTINGS_TAB_COUNT;
    if (tab == menu->tab) return;
    menu->tabScroll[menu->tab] = menu->scroll;
    menu->tab = tab;
    menu->scroll = menu->tabScroll[tab];
    menu->editingField = -1;
}
// A section title above the row: where a new section starts inside the open
// tab, unless the section is named like the tab (Graphics under Graphics).
bool settingsFieldHasHeader(const SettingsMenu *menu, int index) {
    const SettingField *field = &menu->fields[index];
    if (settingsFieldTab(field) != menu->tab) return false;
    if (strcmp(field->section, settingsTabName(menu->tab)) == 0) return false;
    for (int j = index - 1; j >= 0; j--)
        if (settingsFieldTab(&menu->fields[j]) == menu->tab)
            return strcmp(menu->fields[j].section, field->section) != 0;
    return true;
}
int settingsPreviewX(const Settings *s) {
    int holdW = 3 * s->BlockSize + (int)(2 * OUTLINE_THICKNESS);
    return 930 + holdW > 1050 ? 930 + holdW : 1050;
}
// W-460: the open tab's row height. A tab whose rows would overflow the list
// packs them a little tighter (Controls, with its 15 binds), never below
// SETTINGS_ROW_H_MIN; the other tabs keep SETTINGS_ROW_H.
static float settingsTabRowHeight(const SettingsMenu *menu) {
    float fixed = 12;   // the list's top and bottom padding
    int rows = 0;
    for (int i = 0; i < menu->fieldCount; i++) {
        if (settingsFieldTab(&menu->fields[i]) != menu->tab) continue;
        if (settingsFieldHasHeader(menu, i)) fixed += SETTINGS_HEADER_H;
        if (menu->fields[i].type == SETTING_PRESET) fixed += SETTINGS_ROW_H * 2 + 6;
        else rows++;
    }
    float avail = SETTINGS_LIST_BOTTOM - SETTINGS_LIST_TOP - fixed;
    if (rows == 0 || rows * SETTINGS_ROW_H <= avail) return SETTINGS_ROW_H;
    float h = floorf(avail / rows);
    return h < SETTINGS_ROW_H_MIN ? SETTINGS_ROW_H_MIN : h;
}
// A row's text baseline: centred in the row (8 px down in a 34 px row).
static float settingsRowTextY(Rectangle row) {
    return row.y + floorf((row.height - TYPE_BODY) / 2);
}
float layoutFields(SettingsMenu *menu) {
    float rowH = settingsTabRowHeight(menu);
    float y = SETTINGS_LIST_TOP + 6 - menu->scroll;
    for (int i = 0; i < menu->fieldCount; i++) {
        SettingField *field = &menu->fields[i];
        if (settingsFieldTab(field) != menu->tab) {  // other tabs: no area, nothing to click
            field->rect = (Rectangle){ SETTINGS_LIST_X + 12, -1000, 0, 0 };
            continue;
        }
        if (settingsFieldHasHeader(menu, i)) y += SETTINGS_HEADER_H;
        field->rect.x = SETTINGS_LIST_X + 12;
        field->rect.y = y;
        field->rect.width = SETTINGS_PANEL_X + SETTINGS_PANEL_W - SETTINGS_LIST_X - 24;
        field->rect.height = (field->type == SETTING_PRESET) ? SETTINGS_ROW_H * 2 + 6 : rowH;
        y += field->rect.height;
    }
    float contentHeight = y - SETTINGS_LIST_TOP + menu->scroll + 6;
    float maxScroll = contentHeight - (SETTINGS_LIST_BOTTOM - SETTINGS_LIST_TOP);
    if (menu->scroll < 0) menu->scroll = 0;
    if (menu->scroll > maxScroll && maxScroll > 0) menu->scroll = maxScroll;
    return contentHeight;
}
// Shared settings/bot-menu widgets in the festival palette.
static void drawFieldRow(Rectangle r, bool editing) {
    DrawRectangleRec(r, editing ? ColorAlpha(THEME_PANEL_LINE, 0.9f) : ColorAlpha(THEME_SKY_LOW, 0.35f));
    DrawRectangleRec((Rectangle){ r.x, r.y + r.height - 1, r.width, 1 }, ColorAlpha(THEME_PANEL_LINE, 0.9f));
    if (editing) DrawRectangleRec((Rectangle){ r.x, r.y + 4, 3, r.height - 8 }, THEME_GOLD);
}
static void drawChoiceBox(Rectangle r, bool active) {
    uiPanel(r, 6.0f, active ? THEME_GOLD : ColorAlpha(THEME_SKY_LOW, 0.6f), active ? THEME_GOLD : THEME_PANEL_LINE, 1.0f);
}
static void drawCheckbox(Rectangle box, bool on) {
    uiPanel(box, 5.0f, on ? THEME_GOLD : ColorAlpha(THEME_SKY_LOW, 0.8f), on ? THEME_GOLD : THEME_PANEL_LINE, 1.5f);
    if (on) {
        DrawLineEx((Vector2){ box.x + 6, box.y + 12 }, (Vector2){ box.x + 11, box.y + 17 }, 3, THEME_INK);
        DrawLineEx((Vector2){ box.x + 11, box.y + 17 }, (Vector2){ box.x + 20, box.y + 6 }, 3, THEME_INK);
    }
}
static void drawSliderTrack(Rectangle track, float frac) {
    if (frac < 0) frac = 0;
    if (frac > 1) frac = 1;
    uiPanel(track, 6.0f, ColorAlpha(THEME_SKY_LOW, 0.9f), THEME_PANEL_LINE, 1.0f);
    if (frac > 0) DrawRectangleRounded((Rectangle){ track.x, track.y, track.width * frac, track.height }, 1.0f, 6, ColorAlpha(THEME_GOLD, 0.85f));
    DrawCircleV((Vector2){ track.x + track.width * frac, track.y + track.height / 2 }, 7.0f, THEME_CREAM);
}
void handleSettingsMenu(SettingsMenu *menu) {
    layoutFields(menu);
    settingsBindFlashStep(menu, GetFrameTime());
    uiPanel((Rectangle){SETTINGS_PANEL_X, SETTINGS_LIST_TOP - 6, SETTINGS_PANEL_W, SETTINGS_LIST_BOTTOM - SETTINGS_LIST_TOP + 12}, 12.0f,
            ColorAlpha(THEME_PANEL, 0.94f), THEME_PANEL_LINE, 1.5f);
    // the tab rail: the open tab is a lit slab with a gold edge
    Vector2 mouseNow = { (float)uiMouseX(), (float)uiMouseY() };
    for (int t = 0; t < SETTINGS_TAB_COUNT; t++) {
        Rectangle tr = settingsTabRect(t);
        bool open = t == menu->tab;
        bool hover = !open && CheckCollisionPointRec(mouseNow, tr);
        if (open || hover)
            uiPanel(tr, 8.0f, open ? ColorAlpha(THEME_PANEL_LINE, 0.95f) : ColorAlpha(THEME_SKY_LOW, 0.55f),
                    open ? ColorAlpha(THEME_GOLD, 0.55f) : THEME_PANEL_LINE, 1.0f);
        if (open) DrawRectangleRounded((Rectangle){ tr.x, tr.y + 10, 4, tr.height - 20 }, 1.0f, 4, THEME_GOLD);
        uiDrawText(open ? FACE_UI_BOLD : FACE_UI, settingsTabName(t), (Vector2){ tr.x + 18, tr.y + (tr.height - TYPE_BODY) / 2 },
                   TYPE_BODY, open ? THEME_CREAM : (hover ? THEME_CREAM_DIM : THEME_MUTED));
    }
    DrawRectangleRec((Rectangle){ SETTINGS_LIST_X - 6, SETTINGS_LIST_TOP + 8, 1, SETTINGS_LIST_BOTTOM - SETTINGS_LIST_TOP - 16 },
                     ColorAlpha(THEME_PANEL_LINE, 0.9f));
    Rectangle list = settingsListRect();
    BeginScissorMode((int)list.x, (int)list.y, (int)list.width, (int)list.height);
    char valueText[64];
    for (int i = 0; i < menu->fieldCount; i++) {
        SettingField *field = &menu->fields[i];
        if (field->rect.height == 0) continue;
        if (settingsFieldHasHeader(menu, i)) {
            float headerY = field->rect.y - SETTINGS_HEADER_H;
            uiDrawText(FACE_DISPLAY, field->section, (Vector2){ field->rect.x, headerY + 10 }, TYPE_BODY, THEME_GOLD);
        }
        if (field->rect.y + field->rect.height < SETTINGS_LIST_TOP || field->rect.y > SETTINGS_LIST_BOTTOM) continue;
        drawFieldRow(field->rect, i == menu->editingField);
        // the two-row preset keeps its label on the top row
        float ty = field->type == SETTING_PRESET ? field->rect.y + 8 : settingsRowTextY(field->rect);
        if (menu->bindFlash[i] > 0) {
            // W-460: a swapped key row flashes gold, fading out
            float k = menu->bindFlash[i] / BIND_SWAP_FLASH;
            DrawRectangleRec(field->rect, ColorAlpha(THEME_GOLD, 0.35f * k));
            DrawRectangleRec((Rectangle){ field->rect.x, field->rect.y + 4, 3, field->rect.height - 8 }, ColorAlpha(THEME_GOLD, k));
        }
        uiDrawText(FACE_UI, field->label, (Vector2){field->rect.x + 10, ty}, TYPE_BODY, THEME_CREAM_DIM);
        if (i == menu->editingField) {
            uiDrawText(FACE_UI, menu->editBuffer, (Vector2){field->rect.x + SETTINGS_VALUE_DX, ty}, TYPE_BODY, THEME_GOLD);
        } else if (field->type == SETTING_SLIDER) {
            float value = *(float *)field->target;
            float trackX = field->rect.x + SETTINGS_VALUE_DX;
            float trackW = field->rect.width - SETTINGS_VALUE_DX - SETTINGS_SLIDER_TAIL;
            Rectangle track = { trackX, field->rect.y + floorf((field->rect.height - 12) / 2) + 1, trackW, 12 };
            float frac = (value - field->minValue) / (field->maxValue - field->minValue);
            drawSliderTrack(track, frac);
            snprintf(valueText, sizeof(valueText), sliderValueFormat(field), value);
            uiDrawTabular(FACE_UI, valueText, (Vector2){field->rect.x + field->rect.width - 120, ty}, TYPE_BODY, THEME_CREAM);
        } else if (field->type == SETTING_FLOAT) {
            snprintf(valueText, sizeof(valueText), "%.2f", *(float *)field->target);
            uiDrawTabular(FACE_UI, valueText, (Vector2){field->rect.x + SETTINGS_VALUE_DX, ty}, TYPE_BODY, THEME_CREAM);
        } else if (field->type == SETTING_RESOLUTION) {
#ifdef WEB_BUILD
            uiDrawText(FACE_UI, "Fits the browser window", (Vector2){ field->rect.x + SETTINGS_VALUE_DX, field->rect.y + 10 }, TYPE_BODY, THEME_MUTED);
#else
            for (int k = 0; k < 4; k++) {
                Rectangle btn = resolutionButton(field->rect, k);
                bool active = menu->settings->ScreenWidth == RESOLUTIONS[k][0] &&
                              menu->settings->ScreenHeight == RESOLUTIONS[k][1];
                drawChoiceBox(btn, active);
                float size = uiFitSize(FACE_UI, RESOLUTION_LABELS[k], btn.width - 8, TYPE_BODY, 10);
                uiDrawTextCentered(FACE_UI, RESOLUTION_LABELS[k], btn, size, active ? THEME_INK : THEME_CREAM);
            }
#endif
        } else if (field->type == SETTING_PRESET) {
            for (int k = 0; k < 5; k++) {
                int row = k / 3, col = k % 3;
                Rectangle btn = { field->rect.x + SETTINGS_VALUE_DX + col * 138, field->rect.y + row * (SETTINGS_ROW_H + 3), 130, SETTINGS_ROW_H - 4 };
                bool active = *(int *)field->target == k;
                drawChoiceBox(btn, active);
                uiDrawTextCentered(FACE_UI, PRESET_LABELS[k], btn, TYPE_CAPTION, active ? THEME_INK : THEME_CREAM);
            }
        } else if (field->type == SETTING_ZEN_STYLE) {
            for (int k = 0; k < 2; k++) {
                Rectangle btn = zenStyleButton(field->rect, k);
                bool active = *(int *)field->target == k;
                drawChoiceBox(btn, active);
                uiDrawTextCentered(FACE_UI, ZEN_STYLE_LABELS[k], btn, TYPE_CAPTION, active ? THEME_INK : THEME_CREAM);
            }
        } else if (field->type == SETTING_BOOL) {
            drawCheckbox((Rectangle){ field->rect.x + SETTINGS_VALUE_DX, field->rect.y + floorf((field->rect.height - 24) / 2), 26, 24 }, *(int *)field->target != 0);
        } else if (field->type == SETTING_KEY) {
            uiDrawText(FACE_UI, keyDisplayName(*(int *)field->target), (Vector2){field->rect.x + SETTINGS_VALUE_DX, ty}, TYPE_BODY,
                       menu->bindFlash[i] > 0 ? THEME_GOLD : THEME_CREAM);
        } else {
            snprintf(valueText, sizeof(valueText), "%d", *(int *)field->target);
            uiDrawTabular(FACE_UI, valueText, (Vector2){field->rect.x + SETTINGS_VALUE_DX, ty}, TYPE_BODY, THEME_CREAM);
        }
    }
    EndScissorMode();
    const char *title = "Settings";
    const char *hint = "Tab / Shift+Tab or click to switch section - click a value to edit, Enter to confirm, Esc to cancel";
    uiDrawText(FACE_DISPLAY, title, (Vector2){480 - uiTextWidth(FACE_DISPLAY, title, TYPE_HEADING) / 2, 34}, TYPE_HEADING, THEME_CREAM);
    uiDrawText(FACE_UI, hint, (Vector2){480 - uiTextWidth(FACE_UI, hint, TYPE_CAPTION) / 2, 82}, TYPE_CAPTION, THEME_MUTED);
    {
        GameState *gs = menu->gameState;
        Settings *s = menu->settings;
        int boardW = s->GridWidth * s->BlockSize;
        int px = settingsPreviewX(s);
        int savedStartX = s->StartX;
        s->StartX = px;
        setBoardStartX(gs->boards->leftBoard, px, s->BlockSize);
        correctMinoPos(gs);
        correctMinoPosGhost(gs);
        layoutHold(gs->hold, s);
        layoutPreviewColAt(gs->previewCol, s, px + boardW + (int)(2 * OUTLINE_THICKNESS), s->StartY);
        Board *board = gs->boards->leftBoard;
        uiDrawText(FACE_UI, "Preview (playable)", (Vector2){ px, 40 }, TYPE_BODY, THEME_CREAM_DIM);
        drawBoard(board, s);
        if (gs->mino != NULL) drawMino(gs->mino, s);
        if (gs->ghostMino != NULL) drawMino(gs->ghostMino, s);
        drawHold(gs);
        drawPreviewCol(gs->previewCol, s);
        s->StartX = savedStartX;
    }
    menu->exit->draw(menu->exit);
    menu->exit->highlight(menu->exit);
    menu->save->button->draw(menu->save->button);
    menu->save->button->highlight(menu->save->button);
}
// Tab switches settings tabs, unless a game key is bound to it (the preview
// board stays playable while the menu is open).
static bool settingsKeyIsBound(const SettingsMenu *menu, int key) {
    for (int i = 0; i < menu->fieldCount; i++)
        if (menu->fields[i].type == SETTING_KEY && *(const int *)menu->fields[i].target == key) return true;
    return false;
}
static void markCustomIfGraphicsField(SettingsMenu *sMenu, SettingField *field) {
    if (field->type != SETTING_PRESET && strcmp(field->section, "Graphics") == 0)
        sMenu->settings->GraphicsPreset = 4;
}
void handleSettingsMenuInput(MenuState *menuState) {
    SettingsMenu *sMenu = menuState->settingsMenu;
    if (sMenu->editingField >= 0) {
        SettingField *field = &sMenu->fields[sMenu->editingField];
        int len = strlen(sMenu->editBuffer);
        int c;
        while ((c = GetCharPressed()) > 0) {
            if (len < (int)sizeof(sMenu->editBuffer) - 1 &&
                (isdigit(c) || c == '.' || c == '-')) {
                sMenu->editBuffer[len++] = (char)c;
                sMenu->editBuffer[len] = '\0';
            }
        }
        if (backspaceHit(&sMenu->repeatTimer) && len > 0) {
            sMenu->editBuffer[--len] = '\0';
        }
        if (IsKeyPressed(KEY_ENTER)) {
            float value = (float)atof(sMenu->editBuffer);
            if (value < field->minValue) value = field->minValue;
            if (value > field->maxValue) value = field->maxValue;
            if (field->type == SETTING_FLOAT || field->type == SETTING_SLIDER) *(float *)field->target = value;
            else *(int *)field->target = (int)value;
            markCustomIfGraphicsField(sMenu, field);
            menuState->settings->BlockSize = fitBlockSize(menuState->settings);  // board must still fit
            sMenu->editingField = -1;
        }
        if (IsKeyPressed(KEY_ESCAPE)) {
            sMenu->editingField = -1;
        }
        return;
    }
    Vector2 mouse = { (float)uiMouseX(), (float)uiMouseY() };
    if (uiKeyPressed(KEY_TAB) && !settingsKeyIsBound(sMenu, KEY_TAB)) {
        bool back = uiKeyDown(KEY_LEFT_SHIFT) || uiKeyDown(KEY_RIGHT_SHIFT);
        settingsSelectTab(sMenu, sMenu->tab + (back ? -1 : 1));
        playSfx(SFX_HOVER);
    }
    if (uiMousePressed()) {
        for (int t = 0; t < SETTINGS_TAB_COUNT; t++)
            if (CheckCollisionPointRec(mouse, settingsTabRect(t))) {
                if (t != sMenu->tab) playSfx(SFX_CLICK);
                settingsSelectTab(sMenu, t);
                return;
            }
    }
    layoutFields(sMenu);
    sMenu->scroll -= GetMouseWheelMove() * 30;
    layoutFields(sMenu);
    bool inList = CheckCollisionPointRec(mouse, settingsListRect());
    if (inList && uiMouseDown()) {
        for (int i = 0; i < sMenu->fieldCount; i++) {
            SettingField *field = &sMenu->fields[i];
            if (field->type != SETTING_SLIDER) continue;
            if (field->rect.height == 0) continue;
            if (field->rect.y + field->rect.height < SETTINGS_LIST_TOP || field->rect.y > SETTINGS_LIST_BOTTOM) continue;
            float trackX = field->rect.x + SETTINGS_VALUE_DX;
            float trackW = field->rect.width - SETTINGS_VALUE_DX - SETTINGS_SLIDER_TAIL;
            Rectangle track = { trackX, field->rect.y, trackW, field->rect.height };
            if (CheckCollisionPointRec(mouse, track)) {
                float frac = (mouse.x - trackX) / trackW;
                if (frac < 0) frac = 0;
                if (frac > 1) frac = 1;
                *(float *)field->target = field->minValue + frac * (field->maxValue - field->minValue);
                markCustomIfGraphicsField(sMenu, field);
                return;
            }
        }
    }
    if (inList && uiMousePressed()) {
        for (int i = 0; i < sMenu->fieldCount; i++) {
            SettingField *field = &sMenu->fields[i];
            if (field->rect.height == 0) continue;
            if (field->rect.y + field->rect.height < SETTINGS_LIST_TOP || field->rect.y > SETTINGS_LIST_BOTTOM) continue;
            if (CheckCollisionPointRec(mouse, field->rect)) {
                if (field->type == SETTING_PRESET) {
                    for (int k = 0; k < 5; k++) {
                        int row = k / 3, col = k % 3;
                        Rectangle btn = { field->rect.x + SETTINGS_VALUE_DX + col * 138, field->rect.y + row * (SETTINGS_ROW_H + 3), 130, SETTINGS_ROW_H - 4 };
                        if (CheckCollisionPointRec(mouse, btn))
                            applyGraphicsPreset(menuState->settings, k);
                    }
                } else if (field->type == SETTING_RESOLUTION) {
#ifndef WEB_BUILD  // the web canvas stays 1600x900; the page scales it
                    for (int k = 0; k < 4; k++) {
                        Rectangle btn = resolutionButton(field->rect, k);
                        if (CheckCollisionPointRec(mouse, btn))
                            applyResolution(menuState->settings, k);
                    }
#endif
                } else if (field->type == SETTING_ZEN_STYLE) {
                    for (int k = 0; k < 2; k++)
                        if (CheckCollisionPointRec(mouse, zenStyleButton(field->rect, k))) *(int *)field->target = k;
                } else if (field->type == SETTING_BOOL) {
                    *(int *)field->target = !*(int *)field->target;
                    markCustomIfGraphicsField(sMenu, field);
                } else if (field->type == SETTING_KEY) {
                    menuState->listeningForBind = true;
                    menuState->bindTarget = (int *)field->target;
                } else {
                    if (field->type == SETTING_FLOAT || field->type == SETTING_SLIDER)
                        snprintf(sMenu->editBuffer, sizeof(sMenu->editBuffer), sliderValueFormat(field), *(float *)field->target);
                    else
                        snprintf(sMenu->editBuffer, sizeof(sMenu->editBuffer), "%d", *(int *)field->target);
                    sMenu->editingField = i;
                    sMenu->repeatTimer = 0;
                }
                return;
            }
        }
    }
}
void handleGamingMenu(GamingMenu *menu) {
    menu->exit->draw(menu->exit);
    menu->exit->highlight(menu->exit);
}
static void gamingQuit(MenuState *menuState) {
    GameState *gs = menuState->gameState;
    gs->paused = false;
    menuState->whichMenu = mainMenu;
    gs->settings->BotEnabled = 0;
    gs->botMode = 0;
    if (gs->botState != NULL) stopVsAiGame(gs);
    layoutPreviewCol(gs->previewCol, gs->settings);
    layoutHold(gs->hold, gs->settings);
}
static void gamingQuit(MenuState *menuState);
int resultsCardInput(MenuState *menuState) {
    GameState *gs = menuState->gameState;
    GamingMenu *gm = menuState->gamingMenu;
    if (gs->paused || !resultsCardVisible(gs)) return 0;
    if (uiKeyPressed(KEY_LEFT) || uiKeyPressed(KEY_RIGHT) || uiKeyPressed(KEY_UP) ||
        uiKeyPressed(KEY_DOWN) || uiKeyPressed(KEY_TAB)) {
        gm->resultsFocus = 1 - gm->resultsFocus;
        playSfx(SFX_HOVER);
    }
    int act = 0;
    Vector2 mouse = { (float)uiMouseX(), (float)uiMouseY() };
    for (int i = 0; i < 2; i++) {
        if (!CheckCollisionPointRec(mouse, resultsButtonRect(gs, i))) continue;
        static Vector2 lastMouse = { -1, -1 };
        bool moved = mouse.x != lastMouse.x || mouse.y != lastMouse.y;
        lastMouse = mouse;
        if (moved && gm->resultsFocus != i) {  // hover takes focus; a still mouse leaves the keys alone
            gm->resultsFocus = i;
            playSfx(SFX_HOVER);
        }
        if (uiMousePressed()) act = i + 1;
    }
    if (uiKeyPressed(KEY_ENTER) || uiKeyPressed(KEY_KP_ENTER)) act = gm->resultsFocus + 1;
    if (act == 0) return 0;
    playSfx(SFX_CLICK);
    if (act == 2) {
        gm->resultsFocus = 0;
        gamingQuit(menuState);
        return 2;
    }
    gm->rematchRequested = true;
    return 1;
}
bool gamingMenuInput(MenuState *menuState, bool escBack) {
    GameState *gs = menuState->gameState;
    GamingMenu *gm = menuState->gamingMenu;
    if (!gs->paused) {
        if (!escBack) return false;
        // W-370: between series rounds Esc pauses too (the score card's clock stops)
        bool live = (!gs->dead && (gs->botState == NULL || !gs->botState->dead)) || botSeriesBetweenRounds(gs);
        if (!live) {  // game over: Back / Esc leave straight away
            gamingQuit(menuState);
            return false;
        }
        gs->paused = true;
        gm->pauseFocus = 0;
        return true;
    }
    if (uiKeyPressed(KEY_DOWN) || uiKeyPressed(KEY_S) || uiKeyPressed(KEY_UP) || uiKeyPressed(KEY_W))
        gm->pauseFocus = 1 - gm->pauseFocus;
    gm->resume->focused = gm->pauseFocus == 0;
    gm->quit->focused = gm->pauseFocus == 1;
    bool resume = uiKeyPressed(KEY_ESCAPE) || ((uiKeyPressed(KEY_ENTER) || uiKeyPressed(KEY_KP_ENTER)) && gm->pauseFocus == 0);
    bool quit = (uiKeyPressed(KEY_ENTER) || uiKeyPressed(KEY_KP_ENTER)) && gm->pauseFocus == 1;
    if (uiMousePressed()) {
        if (gm->resume->isMouseOnTop(gm->resume)) resume = true;
        else if (gm->quit->isMouseOnTop(gm->quit)) quit = true;
    }
    if (quit) {
        gamingQuit(menuState);
        return false;
    }
    if (resume) gs->paused = false;
    return gs->paused;
}
void drawPauseOverlay(MenuState *menuState) {
    GamingMenu *gm = menuState->gamingMenu;
    uiModalBackdrop();
    Rectangle panel = { 590, 300, 420, 260 };
    uiPanel(panel, 16, THEME_PANEL, THEME_PANEL_LINE, 1.5f);
    uiDrawTextCentered(FACE_DISPLAY, "Paused", (Rectangle){ panel.x, panel.y + 26, panel.width, 30 }, TYPE_HEADING, THEME_CREAM);
    MenuButton *b[2] = { gm->resume, gm->quit };
    for (int i = 0; i < 2; i++) {
        b[i]->textPos.x = b[i]->rect.x + (b[i]->rect.width - uiTextWidth(FACE_UI_BOLD, b[i]->text, b[i]->fontSize)) / 2.0f;
        b[i]->draw(b[i]);
        b[i]->highlight(b[i]);
    }
    uiDrawTextCentered(FACE_UI, "Esc  resume   \u00B7   \u2191 \u2193  choose   \u00B7   Enter  confirm",
                       (Rectangle){ panel.x, panel.y + panel.height - 28, panel.width, 12 }, TYPE_CAPTION, THEME_MUTED);
}
void handleMultiplayerMenu(MultiplayerMenu *menu) {
    menu->exit->draw(menu->exit);
    menu->exit->highlight(menu->exit);
}
MenuButton *createExitButton() {
    MenuButton *button = calloc(1, sizeof(MenuButton));
    button->rect = (Rectangle){ 20, 18, 168, 40 };
    button->textPos = (Vector2){ 20 + 14, 18 };
    button->fontSize = TYPE_BODY;
    button->style = UI_BTN_GHOST;
    button->text = "\u2190 Back \u00B7 Esc";
    button->draw = drawButton;
    button->isMouseOnTop = isMouseOnTop;
    button->highlight = highlightButton;
    return button;
}
static MenuButtonExtend *createColumnButton(const char *text, int slot) {
    MenuButtonExtend *menuButtonExtend = malloc(sizeof(MenuButtonExtend));
    MenuButton *button = calloc(1, sizeof(MenuButton));
    float y = MENU_COL_Y + slot * (MENU_BTN_H + MENU_BTN_GAP);
    button->rect = (Rectangle){ MENU_COL_X, y, MENU_BTN_W, MENU_BTN_H };
    button->textPos = (Vector2){ MENU_COL_X + 28, y };
    button->fontSize = TYPE_HEADING;
    button->text = text;
    button->draw = drawButton;
    button->isMouseOnTop = isMouseOnTop;
    button->highlight = highlightButton;
    menuButtonExtend->button = button;
    menuButtonExtend->extend = extendButton;
    return menuButtonExtend;
}
MenuButtonExtend *createSoloButton() {
    return createColumnButton("Play Solo", 0);
}
MenuButtonExtend *createJustMeButton() {
    return createColumnButton("Just me", 0);
}
MenuButtonExtend *createVsBotButton() {
    return createColumnButton("Vs Bot", 1);
}
// Bot menu geometry (8 px grid): panel 296..1472 x 56..848; content from
// BOTMENU_LEFT to BOTMENU_RIGHT; the second column starts at BOTMENU_COL2.
#define BOTMENU_LEFT 320.0f
#define BOTMENU_RIGHT 1456.0f
#define BOTMENU_GUTTER 16.0f
#define BOTMENU_WEIGHT_ROWS 12
#define BOTMENU_COL_W 560.0f
#define BOTMENU_COL2 (BOTMENU_LEFT + BOTMENU_COL_W + BOTMENU_GUTTER)
#define BOTMENU_PRESET_GAP 12.0f
#define BOTMENU_PRESET_W ((BOTMENU_RIGHT - BOTMENU_LEFT - (BOT_PRESET_COUNT - 1) * BOTMENU_PRESET_GAP) / BOT_PRESET_COUNT)
#define BOTMENU_PRESET_PITCH (BOTMENU_PRESET_W + BOTMENU_PRESET_GAP)
#define BOTMENU_TOP 344.0f
#define BOTMENU_ROW_H 40.0f
#define BOTMENU_LABEL_W 216.0f
#define BOTMENU_VALUE_W 104.0f
static void addBotField(BotMenu *menu, int index, const char *label, void *target,
                        BotFieldKind kind, double minValue, double maxValue, bool enabled) {
    BotField *field = &menu->fields[index];
    field->label = label;
    field->target = target;
    field->kind = kind;
    field->minValue = minValue;
    field->maxValue = maxValue;
    field->enabled = enabled;
}
static void botMenuSyncCharacter(BotMenu *menu);
static const char *botCharacterName(int characterId);
BotMenu *createBotMenu(GameState *gameState) {
    BotMenu *menu = malloc(sizeof(BotMenu));
    BotWeights *w = &gameState->botWeights;
    menu->exit = createExitButton();
    menu->start = createStartButton();
    menu->start->rect = (Rectangle){ BOTMENU_RIGHT - 184, 792, 184, 48 };
    menu->start->textPos = (Vector2){ BOTMENU_RIGHT - 184 + 64, 804 };
    menu->start->fontSize = TYPE_BODY;
    menu->settings = gameState->settings;
    menu->gameState = gameState;
    menu->fieldCount = 21;
    menu->fields = malloc(sizeof(BotField) * menu->fieldCount);
    menu->editingField = -1;
    menu->editBuffer[0] = '\0';
    menu->settingsPath = "data/settings.txt";
    // The saved playstyle and difficulty are what the bot plays with, even
    // before the menu is opened.
    menu->activePreset = menu->settings->BotPreset;
    menu->difficulty = menu->settings->BotDifficulty;
    applyBotPreset(gameState, menu->activePreset);
    applyBotDifficulty(gameState, menu->difficulty);
    int i = 0;
    addBotField(menu, i++, "Landing height", &w->landingHeight, BOTFIELD_DOUBLE, -20, 20, true);
    addBotField(menu, i++, "Lines cleared", &w->linesCleared, BOTFIELD_DOUBLE, -20, 20, true);
    addBotField(menu, i++, "Row transitions", &w->rowTransitions, BOTFIELD_DOUBLE, -20, 20, true);
    addBotField(menu, i++, "Column transitions", &w->colTransitions, BOTFIELD_DOUBLE, -20, 20, true);
    addBotField(menu, i++, "Holes", &w->holes, BOTFIELD_DOUBLE, -20, 20, true);
    addBotField(menu, i++, "Well sums", &w->wellSums, BOTFIELD_DOUBLE, -20, 20, true);
    addBotField(menu, i++, "Bumpiness", &w->bumpiness, BOTFIELD_DOUBLE, -20, 20, true);
    addBotField(menu, i++, "T-spin bonus", &w->tSpin, BOTFIELD_DOUBLE, -20, 20, true);
    addBotField(menu, i++, "T-slot setup", &w->tSlot, BOTFIELD_DOUBLE, -20, 20, true);
    addBotField(menu, i++, "Tamaya bonus", &w->tetorisu, BOTFIELD_DOUBLE, -20, 20, true);
    addBotField(menu, i++, "Perfect clear bonus", &w->perfectClear, BOTFIELD_DOUBLE, -20, 20, true);
    addBotField(menu, i++, "Combo focus", &w->combo, BOTFIELD_DOUBLE, -20, 20, true);
    addBotField(menu, i++, "Lookahead (pieces)", &w->lookahead, BOTFIELD_INT, 0, 8, true);
    addBotField(menu, i++, "Bot speed (PPS)", &w->pps, BOTFIELD_PPS_SLIDER, 0.1, 20, true);
    addBotField(menu, i++, "Bot hold piece", &w->allowHold, BOTFIELD_BOOL, 0, 1, true);
    addBotField(menu, i++, "Stamina max", &w->staminaMax, BOTFIELD_DOUBLE, 20, 300, true);
    addBotField(menu, i++, "Stamina regen/s", &w->staminaRegen, BOTFIELD_DOUBLE, 5, 200, true);
    addBotField(menu, i++, "Garbage timer (s)", &w->garbageInterval, BOTFIELD_DOUBLE, 1, 30, true);
    addBotField(menu, i++, "Garbage drain (s)", &w->garbageDrainInterval, BOTFIELD_DOUBLE, 1, 30, true);
    addBotField(menu, i++, "Damage mult", &w->damageMultiplier, BOTFIELD_DOUBLE, 0, 3, true);
    addBotField(menu, i++, "Defence mult", &w->defenceMultiplier, BOTFIELD_DOUBLE, 0, 3, true);
    // W-341: seven playstyles share the row from BOTMENU_LEFT to BOTMENU_RIGHT
    for (int p = 0; p < BOT_PRESET_COUNT; p++)
        menu->presetButtons[p] = createCharButton(botPresetName(p), BOTMENU_LEFT + p * BOTMENU_PRESET_PITCH, 168.0f,
                                                  BOTMENU_PRESET_W, 40.0f);
    CharacterDef loaded[MAX_CHARACTERS];
    int loadedCount = loadCharacters(loaded, MAX_CHARACTERS);
    menu->charCount = 0;
    for (int c = 0; c < loadedCount && menu->charCount < MAX_CHARACTERS; c++)
        if (characterHasAbilities(loaded[c].characterId))
            menu->chars[menu->charCount++] = loaded[c];
    menu->charButtonCount = 1 + menu->charCount;
    menu->charButtons[0] = createCharButton("None", BOTMENU_LEFT, 256.0f, 112.0f, 40.0f);
    for (int c = 0; c < menu->charCount; c++)
        menu->charButtons[c + 1] = createCharButton(menu->chars[c].name, BOTMENU_LEFT + 128.0f + c * 152.0f, 256.0f, 136.0f, 40.0f);
    botMenuSyncCharacter(menu);
    menu->returnMenu = soloMenu;
    menu->handle = handleBotMenu;
    return menu;
}
void freeBotMenu(BotMenu *menu) {
    free(menu->exit);
    free(menu->start);
    free(menu->fields);
    for (int p = 0; p < BOT_PRESET_COUNT; p++) free(menu->presetButtons[p]);
    for (int c = 0; c < menu->charButtonCount; c++) free(menu->charButtons[c]);
    free(menu);
}
Rectangle botDifficultyMinusRect(void) { return (Rectangle){ BOTMENU_COL2, 256, 40, 40 }; }
Rectangle botDifficultyPlusRect(void) { return (Rectangle){ BOTMENU_RIGHT - 40, 256, 40, 40 }; }
Rectangle botDifficultyLabelRect(void) { return (Rectangle){ BOTMENU_COL2 + 48, 256, BOTMENU_RIGHT - BOTMENU_COL2 - 96, 40 }; }
// W-370: the Series stepper, under the speed/stamina/rules column
#define BOTMENU_SERIES_Y (BOTMENU_TOP + (21 - BOTMENU_WEIGHT_ROWS) * BOTMENU_ROW_H + 16.0f)
#define BOTMENU_SERIES_X (BOTMENU_COL2 + 96.0f)
Rectangle botSeriesMinusRect(void) { return (Rectangle){ BOTMENU_SERIES_X, BOTMENU_SERIES_Y, 40, 40 }; }
Rectangle botSeriesPlusRect(void) { return (Rectangle){ BOTMENU_RIGHT - 40, BOTMENU_SERIES_Y, 40, 40 }; }
Rectangle botSeriesLabelRect(void) {
    return (Rectangle){ BOTMENU_SERIES_X + 48, BOTMENU_SERIES_Y, BOTMENU_RIGHT - BOTMENU_SERIES_X - 96, 40 };
}
Rectangle botSeriesTitleRect(void) { return (Rectangle){ BOTMENU_COL2, BOTMENU_SERIES_Y, 88, 40 }; }
void botMenuSetSeries(BotMenu *menu, int format) {
    if (!seriesValidLocalFormat(format)) return;
    menu->settings->BotSeries = format;
    saveBotSeries(menu->settingsPath, format);
}
static void drawBotSeriesStepper(const BotMenu *menu) {
    int f = menu->settings->BotSeries;
    uiDrawText(FACE_UI_BOLD, "Series", (Vector2){ BOTMENU_COL2, uiCenteredY(FACE_UI_BOLD, botSeriesTitleRect(), TYPE_BODY) },
               TYPE_BODY, THEME_GOLD);
    char text[48];
    if (f > 1) snprintf(text, sizeof(text), "%s  -  first to %d", botSeriesFormatName(f), seriesWinsNeeded(f));
    else snprintf(text, sizeof(text), "%s", botSeriesFormatName(f));
    Rectangle minus = botSeriesMinusRect(), plus = botSeriesPlusRect();
    drawChoiceBox(minus, false);
    uiDrawTextCentered(FACE_UI_BOLD, "-", minus, TYPE_BODY, botSeriesStep(f, -1) != f ? THEME_CREAM : THEME_MUTED);
    uiDrawTextCentered(FACE_UI, text, botSeriesLabelRect(), TYPE_BODY, THEME_GOLD);
    drawChoiceBox(plus, false);
    uiDrawTextCentered(FACE_UI_BOLD, "+", plus, TYPE_BODY, botSeriesStep(f, 1) != f ? THEME_CREAM : THEME_MUTED);
}
void botMenuSetDifficulty(BotMenu *menu, int level) {
    if (level < 0 || level >= botDifficultyCount()) return;
    menu->difficulty = level;
    applyBotDifficulty(menu->gameState, level);
    menu->settings->BotDifficulty = level;
    saveBotChoice(menu->settingsPath, level, menu->settings->BotPreset);
}
// W-181: the playstyle fixes the character, so the "Plays as" row follows it.
static void botMenuSyncCharacter(BotMenu *menu) {
    menu->selectedChar = -1;
    for (int c = 0; c < menu->charCount; c++)
        if (menu->chars[c].characterId == menu->gameState->botCharacterId) menu->selectedChar = c;
}
static const char *botCharacterName(int characterId) {
    return characterId == CHARACTER_LISA ? "Lisa" : characterId == CHARACTER_JIAWEI ? "Jiawei" : "none";
}
void botMenuSetPreset(BotMenu *menu, int preset) {
    if (preset < 0 || preset >= botPresetCount()) return;
    menu->activePreset = preset;
    applyBotPreset(menu->gameState, preset);
    botMenuSyncCharacter(menu);
    menu->settings->BotPreset = preset;
    saveBotChoice(menu->settingsPath, menu->settings->BotDifficulty, preset);
}
// Two columns on the 8 px grid: the BOTMENU_WEIGHT_ROWS evaluation weights on
// the left, speed / stamina / rules on the right; a row is label | slider | value.
void layoutBotFields(BotMenu *menu) {
    for (int i = 0; i < menu->fieldCount; i++) {
        BotField *f = &menu->fields[i];
        int col = i < BOTMENU_WEIGHT_ROWS ? 0 : 1;
        int row = col == 0 ? i : i - BOTMENU_WEIGHT_ROWS;
        float x = BOTMENU_LEFT + col * (BOTMENU_COL_W + BOTMENU_GUTTER);
        float y = BOTMENU_TOP + row * BOTMENU_ROW_H;
        f->rect = (Rectangle){ x, y, BOTMENU_COL_W, BOTMENU_ROW_H };
        f->minusRect = (Rectangle){ x + BOTMENU_COL_W - 80, y + 4, 32, BOTMENU_ROW_H - 8 };
        f->plusRect = (Rectangle){ x + BOTMENU_COL_W - 40, y + 4, 32, BOTMENU_ROW_H - 8 };
    }
}
// The slider track sits between the label (BOTMENU_LABEL_W) and the value
// column (BOTMENU_VALUE_W) so values never touch the track ends.
static Rectangle botFieldTrack(const BotField *f) {
    float x = f->rect.x + BOTMENU_LABEL_W;
    return (Rectangle){ x, f->rect.y, f->rect.width - BOTMENU_LABEL_W - BOTMENU_VALUE_W, f->rect.height };
}
void handleBotMenu(BotMenu *menu) {
    layoutBotFields(menu);
    bool showStart = menu->returnMenu != createMenu;
    uiPanel((Rectangle){ 296, 56, 1176, 792 }, 12.0f, ColorAlpha(THEME_PANEL, 0.94f), THEME_PANEL_LINE, 1.5f);
    uiDrawText(FACE_DISPLAY, "Bot", (Vector2){ BOTMENU_LEFT, 64 }, TYPE_HEADING, THEME_CREAM);
    uiDrawText(FACE_UI, "pick a playstyle and a difficulty, then tweak any weight - drag a slider or click a value, Enter confirms",
               (Vector2){ BOTMENU_LEFT, 104 }, TYPE_CAPTION, THEME_MUTED);
    uiDrawText(FACE_UI_BOLD, "Playstyle", (Vector2){ BOTMENU_LEFT, 136 }, TYPE_BODY, THEME_GOLD);
    for (int p = 0; p < BOT_PRESET_COUNT; p++) {
        menu->presetButtons[p]->selected = p == menu->activePreset;
        menu->presetButtons[p]->draw(menu->presetButtons[p]);
        menu->presetButtons[p]->highlight(menu->presetButtons[p]);
        // the character this playstyle always plays, right-aligned in the button
        Rectangle r = menu->presetButtons[p]->rect;
        const char *who = botCharacterName(botPresetCharacter(p));
        float tw = uiTextWidth(FACE_UI, who, TYPE_CAPTION);
        uiDrawText(FACE_UI, who, (Vector2){ r.x + r.width - 8 - tw, r.y + 13 }, TYPE_CAPTION,
                   p == menu->activePreset ? THEME_GOLD : THEME_MUTED);
    }
    uiDrawText(FACE_UI_BOLD, "Plays as", (Vector2){ BOTMENU_LEFT, 224 }, TYPE_BODY, THEME_GOLD);
    uiDrawText(FACE_UI, "- set by the playstyle", (Vector2){ BOTMENU_LEFT + 96, 228 }, TYPE_CAPTION, THEME_MUTED);
    uiDrawText(FACE_UI_BOLD, "Difficulty", (Vector2){ BOTMENU_COL2, 224 }, TYPE_BODY, THEME_GOLD);
    uiDrawText(FACE_UI_BOLD, "Weights", (Vector2){ BOTMENU_LEFT, 312 }, TYPE_BODY, THEME_GOLD);
    uiDrawText(FACE_UI_BOLD, "Speed, stamina and rules", (Vector2){ BOTMENU_COL2, 312 }, TYPE_BODY, THEME_GOLD);
    {
        const BotDifficulty *d = botDifficulty(menu->difficulty);
        char diffText[64];
        if (d->staminaPace)
            snprintf(diffText, sizeof(diffText), "%d/%d  %s  -  stamina cap, banks and bursts",
                     menu->difficulty + 1, botDifficultyCount(), d->name);
        else if (d->ignoreStamina)
            snprintf(diffText, sizeof(diffText), "%d/%d  %s  -  %.1f PPS, no stamina",
                     menu->difficulty + 1, botDifficultyCount(), d->name, d->pps);
        else
            snprintf(diffText, sizeof(diffText), "%d/%d  %s  -  %.2f PPS",
                     menu->difficulty + 1, botDifficultyCount(), d->name, d->pps);
        Rectangle minus = botDifficultyMinusRect(), plus = botDifficultyPlusRect();
        drawChoiceBox(minus, false);
        uiDrawTextCentered(FACE_UI_BOLD, "-", minus, TYPE_BODY, menu->difficulty > 0 ? THEME_CREAM : THEME_MUTED);
        uiDrawTextCentered(FACE_UI, diffText, botDifficultyLabelRect(), TYPE_BODY, THEME_GOLD);
        drawChoiceBox(plus, false);
        uiDrawTextCentered(FACE_UI_BOLD, "+", plus,
                           TYPE_BODY, menu->difficulty < botDifficultyCount() - 1 ? THEME_CREAM : THEME_MUTED);
    }
    drawBotSeriesStepper(menu);
    for (int c = 0; c < menu->charButtonCount; c++) {
        int sel = c == 0 ? -1 : c - 1;
        menu->charButtons[c]->selected = sel == menu->selectedChar;
        menu->charButtons[c]->draw(menu->charButtons[c]);
        menu->charButtons[c]->highlight(menu->charButtons[c]);
    }
    if (!showStart)
        uiDrawText(FACE_UI, "(configure only - entered from Create menu)", (Vector2){ BOTMENU_LEFT, 808 }, TYPE_CAPTION, THEME_MUTED);
    char valueText[64];
    for (int i = 0; i < menu->fieldCount; i++) {
        BotField *field = &menu->fields[i];
        if (field->rect.height == 0) continue;
        drawFieldRow(field->rect, i == menu->editingField);
        uiDrawText(FACE_UI, field->label, (Vector2){ field->rect.x + 10, field->rect.y + 8 }, TYPE_BODY, field->enabled ? THEME_CREAM_DIM : THEME_MUTED);
        Rectangle track = botFieldTrack(field);
        float valueX = field->rect.x + field->rect.width - BOTMENU_VALUE_W + 16;
        if (i == menu->editingField) {
            uiDrawText(FACE_UI, menu->editBuffer, (Vector2){ track.x, field->rect.y + 8 }, TYPE_BODY, THEME_GOLD);
        } else if (field->kind == BOTFIELD_BOOL) {
            drawCheckbox((Rectangle){ valueX, field->rect.y + 8, 26, 24 }, *(int *)field->target != 0);
        } else if (field->kind == BOTFIELD_INT) {
            snprintf(valueText, sizeof(valueText), "%d", *(int *)field->target);
            uiDrawTabular(FACE_UI, valueText, (Vector2){ field->minusRect.x - 40, field->rect.y + 8 }, TYPE_BODY, THEME_CREAM);
            drawChoiceBox(field->minusRect, false);
            uiDrawTextCentered(FACE_UI_BOLD, "-", field->minusRect, TYPE_BODY, THEME_CREAM);
            drawChoiceBox(field->plusRect, false);
            uiDrawTextCentered(FACE_UI_BOLD, "+", field->plusRect, TYPE_BODY, THEME_CREAM);
        } else {
            double value = field->kind == BOTFIELD_PPS_SLIDER ? *(float *)field->target : *(double *)field->target;
            float frac = (float)((value - field->minValue) / (field->maxValue - field->minValue));
            drawSliderTrack((Rectangle){ track.x, field->rect.y + 14, track.width, 12 }, frac);
            snprintf(valueText, sizeof(valueText), "%.2f", value);
            uiDrawTabular(FACE_UI, valueText, (Vector2){ valueX, field->rect.y + 10 }, TYPE_BODY, THEME_CREAM);
        }
    }
    menu->exit->draw(menu->exit);
    menu->exit->highlight(menu->exit);
    if (showStart) {
        menu->start->draw(menu->start);
        menu->start->highlight(menu->start);
    }
}
void handleBotMenuInput(MenuState *menuState) {
    BotMenu *menu = menuState->botMenu;
    if (menu->editingField >= 0) {
        BotField *field = &menu->fields[menu->editingField];
        int len = strlen(menu->editBuffer);
        int c;
        while ((c = GetCharPressed()) > 0) {
            if (len < (int)sizeof(menu->editBuffer) - 1 && (isdigit(c) || c == '.' || c == '-')) {
                menu->editBuffer[len++] = (char)c;
                menu->editBuffer[len] = '\0';
            }
        }
        if (backspaceHit(&menu->repeatTimer) && len > 0) menu->editBuffer[--len] = '\0';
        if (IsKeyPressed(KEY_ENTER)) {
            double value = atof(menu->editBuffer);
            if (value < field->minValue) value = field->minValue;
            if (value > field->maxValue) value = field->maxValue;
            if (field->kind == BOTFIELD_INT) *(int *)field->target = (int)value;
            else if (field->kind == BOTFIELD_PPS_SLIDER) *(float *)field->target = (float)value;
            else *(double *)field->target = value;
            menu->editingField = -1;
            menu->activePreset = -1;
        }
        if (IsKeyPressed(KEY_ESCAPE)) menu->editingField = -1;
        return;
    }
    layoutBotFields(menu);
    Vector2 mouse = { (float)uiMouseX(), (float)uiMouseY() };
    if (uiMouseDown()) {
        for (int i = 0; i < menu->fieldCount; i++) {
            BotField *field = &menu->fields[i];
            if (field->rect.height == 0) continue;
            if (field->kind == BOTFIELD_INT || field->kind == BOTFIELD_BOOL || !field->enabled) continue;
            Rectangle track = botFieldTrack(field);
            if (CheckCollisionPointRec(mouse, track)) {
                float frac = (mouse.x - track.x) / track.width;
                if (frac < 0) frac = 0;
                if (frac > 1) frac = 1;
                double value = field->minValue + frac * (field->maxValue - field->minValue);
                if (field->kind == BOTFIELD_PPS_SLIDER) *(float *)field->target = (float)value;
                else *(double *)field->target = value;
                return;
            }
        }
    }
    if (uiMousePressed()) {
        for (int i = 0; i < menu->fieldCount; i++) {
            BotField *field = &menu->fields[i];
            if (field->rect.height == 0) continue;
            if (!field->enabled) continue;
            if (CheckCollisionPointRec(mouse, field->rect)) {
                if (field->kind == BOTFIELD_BOOL) {
                    *(int *)field->target = !*(int *)field->target;
                    return;
                }
                if (field->kind == BOTFIELD_INT) {
                    int *target = (int *)field->target;
                    if (CheckCollisionPointRec(mouse, field->plusRect)) {
                        if (*target < (int)field->maxValue) (*target)++;
                        return;
                    }
                    if (CheckCollisionPointRec(mouse, field->minusRect)) {
                        if (*target > (int)field->minValue) (*target)--;
                        return;
                    }
                    snprintf(menu->editBuffer, sizeof(menu->editBuffer), "%d", *target);
                } else if (field->kind == BOTFIELD_PPS_SLIDER) {
                    snprintf(menu->editBuffer, sizeof(menu->editBuffer), "%.2f", *(float *)field->target);
                } else {
                    snprintf(menu->editBuffer, sizeof(menu->editBuffer), "%.2f", *(double *)field->target);
                }
                menu->editingField = i;
                menu->repeatTimer = 0;
                return;
            }
        }
    }
    if (uiMousePressed()) {
        for (int p = 0; p < BOT_PRESET_COUNT; p++) {
            if (menu->presetButtons[p]->isMouseOnTop(menu->presetButtons[p])) {
                botMenuSetPreset(menu, p);
                return;
            }
        }
        if (CheckCollisionPointRec(mouse, botDifficultyMinusRect())) {
            botMenuSetDifficulty(menu, menu->difficulty - 1);
            return;
        }
        if (CheckCollisionPointRec(mouse, botDifficultyPlusRect())) {
            botMenuSetDifficulty(menu, menu->difficulty + 1);
            return;
        }
        if (CheckCollisionPointRec(mouse, botSeriesMinusRect())) {
            botMenuSetSeries(menu, botSeriesStep(menu->settings->BotSeries, -1));
            return;
        }
        if (CheckCollisionPointRec(mouse, botSeriesPlusRect())) {
            botMenuSetSeries(menu, botSeriesStep(menu->settings->BotSeries, 1));
            return;
        }
        // W-181: the "Plays as" buttons only show the playstyle's fixed character.
    }
}
MenuButtonExtend *createOnlineButton() {
    return createColumnButton("Play Online", 1);
}
MenuButtonExtend *createLabeledButton(const char *text, float y) {
    MenuButtonExtend *menuButtonExtend = malloc(sizeof(MenuButtonExtend));
    MenuButton *button = calloc(1, sizeof(MenuButton));
    button->rect.x = 600;
    button->rect.y = y;
    button->rect.width = 980;
    button->rect.height = 100;
    button->textPos = (Vector2) {600 + 20, y + 20};
    button->fontSize = TYPE_HEADING;
    button->text = text;
    button->draw = drawButton;
    button->isMouseOnTop = isMouseOnTop;
    button->highlight = highlightButton;
    menuButtonExtend->button = button;
    menuButtonExtend->extend = extendButton;
    return menuButtonExtend;
}
MenuButtonExtend *createSettingsButton() {
    return createColumnButton("Settings", 2);
}
MenuButtonExtend *createSaveButton() {
    MenuButtonExtend *menuButtonExtend = malloc(sizeof(MenuButtonExtend));
    MenuButton *button = calloc(1, sizeof(MenuButton));
    button->rect.x = 560;
    button->rect.y = 700;
    button->rect.width = 340;
    button->rect.height = 60;
    button->textPos = (Vector2) {560 + 20, 700 + 18};
    button->fontSize = TYPE_HEADING;
    button->style = UI_BTN_PRIMARY;
    button->text = "Save";
    button->draw = drawButton;
    button->isMouseOnTop = isMouseOnTop;
    button->highlight = highlightButton;
    menuButtonExtend->button = button;
    menuButtonExtend->extend = extendButton;
    return menuButtonExtend;
}
MenuButton *createReadyButton() {
    MenuButton *button = calloc(1, sizeof(MenuButton));
    button->rect = (Rectangle){ 1092, MP_BAR_Y + 14, 300, 64 };
    button->textPos = (Vector2){ 1092 + 20, MP_BAR_Y + 14 };
    button->fontSize = TYPE_HEADING;
    button->style = UI_BTN_PRIMARY;
    button->text = "Ready";
    button->draw = drawButton;
    button->isMouseOnTop = isMouseOnTop;
    button->highlight = highlightButton;
    return button;
}
MenuButton *createStartButton() {
    MenuButton *button = calloc(1, sizeof(MenuButton));
    button->rect = (Rectangle){ 1150, 770, 300, 64 };
    button->textPos = (Vector2){ 1150 + 28, 770 };
    button->fontSize = TYPE_HEADING;
    button->style = UI_BTN_PRIMARY;
    button->text = "Start";
    button->draw = drawButton;
    button->isMouseOnTop = isMouseOnTop;
    button->highlight = highlightButton;
    return button;
}
static bool pointInButton(const MenuButton *b) {
    return uiMouseX() > b->rect.x && uiMouseX() < b->rect.x + b->rect.width &&
           uiMouseY() > b->rect.y && uiMouseY() < b->rect.y + b->rect.height;
}
void drawButton(MenuButton *button) {
    float hot = button->disabled ? 0.0f : (button->focused ? 1.0f : button->hoverAnim);
    bool pressed = !button->disabled && pointInButton(button) && uiMouseDown();
    uiButton(button->rect, button->text, button->fontSize, button->textPos.x - button->rect.x,
             button->style, hot, pressed, button->selected, !button->disabled);
}
#define HOVER_FADE_TIME 0.15f
bool isMouseOnTop(MenuButton *button) {
    bool hovered = pointInButton(button);
    if (button->disabled) {  // W-153: no hover ease or sounds on a disabled button
        button->wasHovered = hovered;
        button->hoverAnim = 0.0f;
        return hovered;
    }
    double now = GetTime();
    if (now - button->hoverClock >= GetFrameTime()) {
        button->hoverClock = now;
        float k = GetFrameTime() / HOVER_FADE_TIME;
        if (k > 1.0f) k = 1.0f;
        button->hoverAnim += ((hovered ? 1.0f : 0.0f) - button->hoverAnim) * k;
    }
    if (hovered && !button->wasHovered) playSfx(SFX_HOVER);
    button->wasHovered = hovered;
    static bool clickLatch = false;
    if (hovered && uiMousePressed() && !clickLatch) {
        playSfx(SFX_CLICK);
        clickLatch = true;
    }
    if (!uiMousePressed()) clickLatch = false;
    return hovered;
}
// Hover state is drawn by drawButton; this only ticks the ease and the hover sound.
void highlightButton(MenuButton *button) {
    button->isMouseOnTop(button);
}
// Buttons no longer slide (click targets stay put); the text eases instead.
void extendButton(MenuButtonExtend *extendButton) {
    (void)extendButton;
}
void drawActionText(GameState *gameState) {
    if (gameState->actionText[0] == '\0') return;
    if (zenFxHidesActionText(gameState)) return;   // W-312 ink: the 静 seal says it
    // W-271: a clear's text (or the spell it yelled) belongs to the clear callout
    if (gameState->calloutMain[0] && gameState->calloutAge <= gameState->actionTextAge + 0.001f) return;
    float age = gameState->actionTextAge;
    float alpha = age < 0.15f ? age / 0.15f : (age > 0.9f ? (1.2f - age) / 0.3f : 1.0f);
    if (alpha <= 0) return;
    Settings *settings = gameState->settings;
    static const Color rarityColors[4] = { THEME_CREAM, THEME_PIECE_I, THEME_PIECE_T, THEME_GOLD };
    static const float rarityScale[4] = { 1.0f, 1.1f, 1.2f, 1.35f };
    int rarity = gameState->actionTextRarity;
    if (rarity < 0 || rarity > 3) rarity = 0;
    Color color = ColorAlpha(rarityColors[rarity], alpha);
    float scale = (1.0f + 0.6f * expf(-age * 8.0f)) * rarityScale[rarity];
    uiDrawText(FACE_DISPLAY, gameState->actionText,
        (Vector2){ settings->StartX - 260 - 15 * (scale - 1.0f), settings->StartY + 160 - 15 * (scale - 1.0f) },
        TYPE_HEADING * scale, color);
}
// W-151: game over is a seal stamped over the board, not a modal box.
Rectangle endSealRectAt(float boardX, float boardY, const Settings *s) {
    float bw = s->GridWidth * s->BlockSize, bh = s->GridHeight * s->BlockSize;
    float side = (bw < bh ? bw : bh) * 0.46f;
    float x = boardX + (bw - side) / 2.0f, y = boardY + (bh - side) / 2.0f;
    if (x + side > s->ScreenWidth) x = s->ScreenWidth - side;
    if (x < 0) x = 0;
    if (y + side > s->ScreenHeight) y = s->ScreenHeight - side;
    if (y < 0) y = 0;
    return (Rectangle){ x, y, side, side };
}
Color endSealColor(bool loser) { return loser ? THEME_VERMILION : THEME_GOLD; }
// W-391: no grey wash and no ring seals any more (decision D2). Vs bot and
// online the round-end beat (view/roundEnd.c) stamps the loser and hangs the
// winner's banner; solo keeps a still KO hanko on the board.
static void drawSealOnBoard(Rectangle board, const Settings *s, bool loser) {
    if (!IsWindowReady() || !loser) return;
    roundEndDrawStampIn(endSealRectAt(board.x, board.y, s), -8.0f, 1.0f);
}
static Rectangle leftBoardRect(GameState *gs) {
    Board *b = gs->boards->leftBoard;
    return (Rectangle){ (float)b->startX, (float)b->startY,
                       b->xBlocks * gs->settings->BlockSize, b->yBlocks * gs->settings->BlockSize };
}
void drawEndSeal(GameState *gs, bool loser) {
    if (gs == NULL || gs->boards == NULL) return;
    drawSealOnBoard(leftBoardRect(gs), gs->settings, loser);
}
void drawRightEndSeal(GameState *gs, bool loser) {
    if (gs == NULL || gs->boards == NULL || gs->boards->rightBoard == NULL) return;
    Board *b = gs->boards->rightBoard;
    drawSealOnBoard((Rectangle){ (float)b->startX, (float)b->startY,
                                 b->xBlocks * gs->settings->BlockSize, b->yBlocks * gs->settings->BlockSize },
                    gs->settings, loser);
}
void drawDeathPopup(GameState *gameState) {
    drawEndSeal(gameState, true);
    if (gameState->menuState->whichMenu == multiplayerMenu) drawRightEndSeal(gameState, false);
    else if (gameState->botState != NULL) drawEndSeal(gameState->botState, false);
}
void drawWinPopup(GameState *player, GameState *bot) {
    if (bot != NULL) drawEndSeal(bot, true);
    if (player != NULL) {
        drawEndSeal(player, false);
    }
}
// Dims everything under a modal panel (pause, prompts, key binding).
void uiModalBackdrop(void) {
    DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(), ColorAlpha(THEME_SKY_LOW, 0.72f));
}
void promptBindingListen(MenuState *menuState) {
    if(!menuState->listeningForBind) return;
    Rectangle rec = BIND_PANEL_RECT;
    uiModalBackdrop();
    uiPanel(rec, 16.0f, THEME_PANEL, THEME_GOLD, 2.0f);
    uiDrawTextCentered(FACE_DISPLAY, "Press a key", (Rectangle){ rec.x, rec.y + 34, rec.width, 30 }, TYPE_HEADING, THEME_CREAM);
    // a blinking key-cap outline while it listens
    Rectangle cap = { rec.x + rec.width / 2 - 34, rec.y + 84, 68, 52 };
    float blink = 0.55f + 0.45f * sinf((float)GetTime() * 5.0f);
    uiPanel(cap, 10.0f, THEME_WELL, ColorAlpha(THEME_GOLD, blink), 2.0f);
    uiDrawTextCentered(FACE_UI, "A key in use swaps places", (Rectangle){ rec.x, rec.y + 150, rec.width, 14 }, TYPE_CAPTION, THEME_CREAM_DIM);
    uiDrawTextCentered(FACE_UI, "Esc  cancel", (Rectangle){ rec.x, rec.y + rec.height - 36, rec.width, 14 }, TYPE_CAPTION, THEME_MUTED);
    bindListenInput(menuState);
}
// < 0: the flashes run; otherwise a swap's flash starts this old and holds
// (tetorisuTestFxFreeze: the headless browser draws a few frames a second)
static float g_bindFlashPose = -1.0f;
void settingsBindFlashPose(int ms) {
    g_bindFlashPose = ms < 0 ? -1.0f : fminf(ms / 1000.0f, BIND_SWAP_FLASH * 0.95f);
}
void settingsBindFlashStep(SettingsMenu *menu, float dt) {
    if (g_bindFlashPose >= 0) return;
    for (int i = 0; i < menu->fieldCount; i++)
        if (menu->bindFlash[i] > 0) menu->bindFlash[i] = fmaxf(0.0f, menu->bindFlash[i] - dt);
}
int settingsBindKey(SettingsMenu *menu, int *target, int key) {
    if (target == NULL) return 0;
    int old = *target, self = -1, swapped = 0;
    if (menu != NULL)
        for (int i = 0; i < menu->fieldCount; i++)
            if (menu->fields[i].type == SETTING_KEY && menu->fields[i].target == target) self = i;
    if (menu != NULL && key != old) {
        for (int i = 0; i < menu->fieldCount; i++) {
            SettingField *f = &menu->fields[i];
            if (f->type != SETTING_KEY || f->target == target || *(int *)f->target != key) continue;
            *(int *)f->target = old;
            menu->bindFlash[i] = BIND_SWAP_FLASH - fmaxf(g_bindFlashPose, 0.0f);
            swapped++;
        }
        if (swapped > 0 && self >= 0) menu->bindFlash[self] = BIND_SWAP_FLASH - fmaxf(g_bindFlashPose, 0.0f);
    }
    *target = key;
    return swapped;
}
// Esc only cancels (it can never be bound); any other key is bound, and a key
// another row already holds swaps with it (W-460).
void bindListenInput(MenuState *menuState) {
    if (!menuState->listeningForBind) return;
    int key = uiKeyPressedAny();
    if (key == 0) return;
    if (key != KEY_ESCAPE && menuState->bindTarget != NULL)
        settingsBindKey(menuState->settingsMenu, menuState->bindTarget, key);
    menuState->listeningForBind = false;
    menuState->bindTarget = NULL;
}
// The Join and Host prompts own the mouse while open: a click outside the
// panel closes the prompt and hits nothing under it; clicks inside (the copy
// button) belong to the prompt. Returns true when the prompt was open.
bool promptOwnsClicks(MenuState *menuState, bool *open) {
    (void)menuState;
    if (!*open) return false;
    if (uiMousePressed()) {
        Vector2 p = { (float)uiMouseX(), (float)uiMouseY() };
        if (!CheckCollisionPointRec(p, PROMPT_PANEL_RECT)) *open = false;
    }
    return true;
}
Rectangle lobbyCodeCopyRect(MenuState *menuState) {
    (void)menuState;
    Rectangle panel = {(float)1600/2 - 300, (float)900/2 - 150, 600, 200};
    return (Rectangle){ panel.x + panel.width - 84, panel.y + 18, 64, 64 };
}
void promptHost(MenuState *menuState) {
    if(!menuState->promptHost) return;
    AccountState *account = menuState->gameState->account;
    snprintf(menuState->gameState->networkState->hostUsername, 25, "%s",
             account->profile.username[0] ? account->profile.username : "player");
    Rectangle rec = PROMPT_PANEL_RECT;
    uiModalBackdrop();
    uiPanel(rec, 16.0f, THEME_PANEL, THEME_PANEL_LINE, 1.5f);
    char hostname[128];
    char hostnameString[160];
    char hostIp[20];
#ifdef WEB_BUILD
    snprintf(hostnameString, sizeof(hostnameString), "%s", menuState->gameState->networkState->lobbyCode);
    hostIp[0] = '\0';
#else
    gethostname(hostname, sizeof(hostname));
    hostname[sizeof(hostname) - 1] = '\0';
    snprintf(hostnameString, sizeof(hostnameString), "%s", hostname);
    ENetAddress addr;
    enet_address_set_host(&addr, hostname);
    enet_address_get_host_ip(&addr, hostIp, 20);
#endif
#ifdef WEB_BUILD
    uiDrawText(FACE_UI_BOLD, "LOBBY CODE", (Vector2){ rec.x + 28, rec.y + 24 }, TYPE_CAPTION, THEME_MUTED);
    uiDrawText(FACE_DISPLAY, hostnameString, (Vector2){ rec.x + 28, rec.y + 46 }, TYPE_LOGO, THEME_GOLD);
    uiDrawText(FACE_UI, "Share this code with your opponent.", (Vector2){ rec.x + 28, rec.y + 116 }, TYPE_BODY, THEME_CREAM_DIM);
#else
    uiDrawText(FACE_UI_BOLD, "HOSTING AT", (Vector2){ rec.x + 28, rec.y + 24 }, TYPE_CAPTION, THEME_MUTED);
    uiDrawText(FACE_DISPLAY, hostnameString, (Vector2){ rec.x + 28, rec.y + 46 }, TYPE_HEADING, THEME_CREAM);
    uiDrawTabular(FACE_UI_BOLD, hostIp, (Vector2){ rec.x + 28, rec.y + 94 }, TYPE_HEADING, THEME_GOLD);
#endif
    uiDrawText(FACE_UI, "Esc or click outside to close", (Vector2){ rec.x + 28, rec.y + rec.height - 34 }, TYPE_CAPTION, THEME_MUTED);
#ifdef WEB_BUILD
    Rectangle icon = lobbyCodeCopyRect(menuState);
    Vector2 mouse = GetMousePosition();
    bool hover = CheckCollisionPointRec(mouse, icon);
    Color iconFill = hover ? THEME_PANEL_LINE : THEME_WELL;
    uiPanel(icon, 12.0f, iconFill, hover ? THEME_GOLD : THEME_FRAME, hover ? 2.0f : 1.5f);
    float cx = icon.x + icon.width / 2, cy = icon.y + icon.height / 2;
    // two overlapping sheets: the classic "copy" glyph
    uiPanel((Rectangle){ cx - 12, cy - 14, 18, 22 }, 3.0f, iconFill, THEME_CREAM_DIM, 2.0f);
    uiPanel((Rectangle){ cx - 5, cy - 7, 18, 22 }, 3.0f, iconFill, THEME_CREAM, 2.0f);
    if (uiMousePressed() && hover) {
        SetClipboardText(menuState->gameState->networkState->lobbyCode);
        menuState->copiedAt = GetTime();
        dbgLog("lobby code copied: %s", menuState->gameState->networkState->lobbyCode);
    }
    if (GetTime() - menuState->copiedAt < 1.5)
        uiDrawText(FACE_UI, "copied!", (Vector2){ (int)(icon.x + icon.width / 2 - 34), (int)(icon.y + icon.height + 6) }, TYPE_BODY, THEME_GOLD);
#endif
    if (uiKeyPressed(KEY_ESCAPE)) menuState->promptHost = false;
}
void promptJoin(MenuState *menuState) {
    if(!menuState->promptJoin) return;
    Rectangle rec = PROMPT_PANEL_RECT;
    uiModalBackdrop();
    uiPanel(rec, 16.0f, THEME_PANEL, THEME_PANEL_LINE, 1.5f);
    bool caretOn = (int)(GetTime() * 2) % 2 == 0;
#ifdef WEB_BUILD
    uiDrawText(FACE_DISPLAY, "Join a lobby", (Vector2){ rec.x + 28, rec.y + 22 }, TYPE_HEADING, THEME_CREAM);
    for (int i = 0; i < JOIN_CODE_LEN; i++) {
        Rectangle slot = joinCodeSlotRect(i);
        bool here = i == menuState->joinIpLength;
        uiPanel(slot, 10.0f, THEME_WELL, here ? THEME_GOLD : THEME_PANEL_LINE, here ? 2.0f : 1.5f);
        if (i < menuState->joinIpLength) {
            char c[2] = { menuState->joinIpBuffer[i], '\0' };
            uiDrawTextCentered(FACE_DISPLAY, c, slot, TYPE_HEADING, THEME_CREAM);
        } else if (here && caretOn) {
            DrawRectangleRec((Rectangle){ slot.x + slot.width / 2 - 10, slot.y + slot.height - 16, 20, 3 }, THEME_GOLD);
        }
    }
    Rectangle last = joinCodeSlotRect(JOIN_CODE_LEN - 1);
    uiDrawText(FACE_UI, "the 4-letter code", (Vector2){ last.x + last.width + 28, last.y + 14 }, TYPE_BODY, THEME_CREAM_DIM);
    uiDrawText(FACE_UI, "from the host", (Vector2){ last.x + last.width + 28, last.y + 38 }, TYPE_BODY, THEME_CREAM_DIM);
#else
    uiDrawText(FACE_DISPLAY, "Join a host", (Vector2){ rec.x + 28, rec.y + 22 }, TYPE_HEADING, THEME_CREAM);
    Rectangle field = { rec.x + 28, rec.y + 76, rec.width - 56, 56 };
    uiPanel(field, 10.0f, THEME_WELL, THEME_GOLD, 2.0f);
    float fy = uiCenteredY(FACE_UI_BOLD, field, TYPE_HEADING);
    if (menuState->joinIpLength == 0)
        uiDrawText(FACE_UI, "host IP, e.g. 192.168.1.20", (Vector2){ field.x + 16, uiCenteredY(FACE_UI, field, TYPE_BODY) }, TYPE_BODY, THEME_MUTED);
    uiDrawTabular(FACE_UI_BOLD, menuState->joinIpBuffer, (Vector2){ field.x + 16, fy }, TYPE_HEADING, THEME_CREAM);
    if (caretOn) {
        float cx = field.x + 18 + uiTabularWidth(FACE_UI_BOLD, menuState->joinIpBuffer, TYPE_HEADING);
        DrawLineEx((Vector2){ cx, field.y + 12 }, (Vector2){ cx, field.y + field.height - 12 }, 2, THEME_GOLD);
    }
#endif
    uiDrawText(FACE_UI, "Enter  join   \u00B7   Esc  cancel", (Vector2){ rec.x + 28, rec.y + rec.height - 34 }, TYPE_CAPTION, THEME_MUTED);
    int ch = uiCharPressed();
    while (ch > 0) {
#ifdef WEB_BUILD
        bool valid = (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9');
        if (valid && menuState->joinIpLength < JOIN_CODE_LEN) {
            char c = (char)ch;
            if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
            menuState->joinIpBuffer[menuState->joinIpLength] = c;
            menuState->joinIpLength++;
            menuState->joinIpBuffer[menuState->joinIpLength] = '\0';
        }
#else
        if ((ch >= '0' && ch <= '9') || ch == '.') {
            if (menuState->joinIpLength < 15) {
                menuState->joinIpBuffer[menuState->joinIpLength] = (char)ch;
                menuState->joinIpLength++;
                menuState->joinIpBuffer[menuState->joinIpLength] = '\0';
            }
        }
#endif
        ch = uiCharPressed();
    }
    if (backspaceHit(&menuState->joinRepeatTimer) && menuState->joinIpLength > 0) {
        menuState->joinIpLength--;
        menuState->joinIpBuffer[menuState->joinIpLength] = '\0';
    }
#ifdef WEB_BUILD
    if (uiKeyPressed(KEY_ENTER) && menuState->joinIpLength == JOIN_CODE_LEN) {
#else
    if (uiKeyPressed(KEY_ENTER) && menuState->joinIpLength > 0) {
#endif
        NetworkState *network = menuState->gameState->networkState;
        createClient(network, menuState->joinIpBuffer);
        menuState->promptJoin = false;
        menuState->whichMenu = lobbyMenu;
        chatRoomOpened(menuState->gameState, GetTime());
        AccountState *account = menuState->gameState->account;
        snprintf(network->clientUsername, 25, "%s",
                 account->profile.username[0] ? account->profile.username : "player");
    }
    if(uiKeyPressed(KEY_ESCAPE)) menuState->promptJoin = false;
}
static void drawSitSprite(Texture2D tex, Rectangle box) {
    if (tex.id == 0) return;
    float scale = box.width / tex.width;
    if (box.height / tex.height < scale) scale = box.height / tex.height;
    Rectangle dest = { box.x + (box.width - tex.width * scale) / 2.0f,
                       box.y + (box.height - tex.height * scale) / 2.0f,
                       tex.width * scale, tex.height * scale };
    DrawTexturePro(tex, (Rectangle){ 0, 0, (float)tex.width, (float)tex.height },
                   dest, (Vector2){ 0, 0 }, 0.0f, WHITE);
}
void drawLobby(MenuState *menu) {
    // the bottom-left corner holds the chat panel (W-321), so only Lisa's sprite sits
    drawSitSprite(menu->lobbyMenu->sitLisa, (Rectangle){ 1600 - 240, 640, 220, 240 });
    NetworkState *network = menu->gameState->networkState;
    uiDrawText(FACE_DISPLAY, "Lobby", (Vector2){ 100, 82 }, TYPE_HEADING, THEME_CREAM);
    const char *names[2] = { network->hostUsername[0] ? network->hostUsername : "host",
                             network->clientUsername[0] ? network->clientUsername : "player" };
    const char *roles[2] = { "HOST", "CHALLENGER" };
    bool filled[2] = { true, network->peerConnected };
    int me = menu->isHosting ? 0 : 1;
    for (int i = 0; i < 2; i++) {
        Rectangle card = lobbyCardRect(i);
        if (filled[i]) {
            uiPanel(card, 18.0f, THEME_PANEL, i == me ? THEME_GOLD : THEME_PANEL_LINE, i == me ? 2.0f : 1.5f);
            uiDrawText(FACE_UI_BOLD, roles[i], (Vector2){ card.x + 28, card.y + 26 }, TYPE_CAPTION, THEME_MUTED);
            if (i == me)
                uiDrawText(FACE_UI_BOLD, "YOU", (Vector2){ card.x + card.width - 28 - uiTextWidth(FACE_UI_BOLD, "YOU", TYPE_CAPTION), card.y + 26 },
                           TYPE_CAPTION, THEME_GOLD);
            uiDrawText(FACE_DISPLAY, names[i], (Vector2){ card.x + 28, card.y + 56 }, TYPE_HEADING, THEME_CREAM);
            uiDrawText(FACE_UI, "ready to pick a character", (Vector2){ card.x + 28, card.y + card.height - 46 }, TYPE_BODY, THEME_CREAM_DIM);
        } else {
            // an empty seat: a recessed well, waiting
            uiPanel(card, 18.0f, ColorAlpha(THEME_WELL, 0.8f), THEME_PANEL_LINE, 1.5f);
            uiDrawText(FACE_UI_BOLD, roles[i], (Vector2){ card.x + 28, card.y + 26 }, TYPE_CAPTION, THEME_MUTED);
            int dots = 1 + (int)(GetTime() * 2) % 3;
            const char *waiting[3] = { "waiting for a player.", "waiting for a player..", "waiting for a player..." };
            uiDrawText(FACE_UI, waiting[dots - 1], (Vector2){ card.x + 28, card.y + 62 }, TYPE_BODY, THEME_MUTED);
        }
    }
    uiDrawTextCentered(FACE_DISPLAY, "vs", (Rectangle){ lobbyCardRect(0).x + lobbyCardRect(0).width, lobbyCardRect(0).y,
                       lobbyCardRect(1).x - lobbyCardRect(0).x - lobbyCardRect(0).width, lobbyCardRect(0).height }, TYPE_HEADING, THEME_MUTED);
}
// The two seats: host on the left, the challenger on the right.
Rectangle lobbyCardRect(int side) {
    return (Rectangle){ side == 0 ? 100.0f : 900.0f, 150, 600, 250 };
}
// Web join prompt: one boxed slot per code letter.
Rectangle joinCodeSlotRect(int i) {
    Rectangle rec = PROMPT_PANEL_RECT;
    return (Rectangle){ rec.x + 28 + i * 76.0f, rec.y + 70, 64, 72 };
}

