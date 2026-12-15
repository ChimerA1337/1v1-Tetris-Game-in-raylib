#include "raylib.h"
#include "view/menu.h"
static bool backspaceHit(float *timer);
#include "controller/autopilot.h"
#include "shared/characters.h"
#include <math.h>
#include "view/colors.h"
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
#include "model/tetrisLogic.h"
#include "model/minos.h"
#include "model/bot.h"
#include "controller/input.h"
#include "view/block.h"
#include "view/preview.h"
#include "view/hold.h"
static MenuButton *createCharButton(const char *text, float x, float y, float w, float h);
MenuState *createMenuState(GameState *gameState) {
    MenuState *menuState = malloc(sizeof(MenuState));
    menuState->running = true;
    menuState->whichMenu = mainMenu;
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
    menu->create = createLabeledButton("Create", 650);
    menu->bot = createLabeledButton("Bot", 800);
    menu->handle = handleMainMenu;
    return menu;
}
SoloMenu *createSoloMenu() {
    SoloMenu *menu = malloc(sizeof(SoloMenu));
    menu->exit = createExitButton();
    menu->justMe = createJustMeButton();
    menu->vsBot = createVsBotButton();
    menu->handle = handleSoloMenu;
    return menu;
}
OnlineMenu *createOnlineMenu() {
    OnlineMenu *menu = malloc(sizeof(OnlineMenu));
    menu->exit = createExitButton();
    menu->host = createHostButton();
    menu->join = createJoinButton();
    menu->profile = createProfileButton();
    menu->handle = handleOnlineMenu;
    return menu;
}
LoginMenu *createLoginMenu() {
    LoginMenu *menu = calloc(1, sizeof(LoginMenu));
    menu->exit = createExitButton();
    menu->login = createCharButton("Login", 540, 388, 250, 56);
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
    menu->start =createStartButton();
    menu->handle = handleLobbyMenu;
    return menu;
}
static void addField(SettingsMenu *menu, int index, const char *section, const char *label, SettingType type, void *target, float minValue, float maxValue, bool advanced) {
    SettingField *field = &menu->fields[index];
    field->label = label;
    field->section = section;
    field->type = type;
    field->target = target;
    field->minValue = minValue;
    field->maxValue = maxValue;
    field->advanced = advanced;
}
SettingsMenu *createSettingsMenu(Settings *settings, GameState *gameState) {
    SettingsMenu *menu = malloc(sizeof(SettingsMenu));
    menu->exit = createExitButton();
    menu->save = createSaveButton();
    menu->settings = settings;
    menu->gameState = gameState;
    menu->fieldCount = 48;
    menu->fields = malloc(sizeof(SettingField) * menu->fieldCount);
    menu->editingField = -1;
    menu->editBuffer[0] = '\0';
    menu->scroll = 0;
    menu->colorPickerOpen = false;
    menu->colorField = -1;
    menu->panelRect = (Rectangle){200, 120, 640, 560};
    menu->planeRect = (Rectangle){230, 190, 300, 300};
    menu->sliderRect = (Rectangle){230, 520, 300, 24};
    menu->smallFont = GetFontDefault();
    menu->customFontLoaded = false;
    int i = 0;
    addField(menu, i++, "Display", "Resolution", SETTING_RESOLUTION, NULL, 0, 0, false);
    addField(menu, i++, "Display", "FrameRate", SETTING_INT, &settings->FrameRate, 10, 240, false);
    addField(menu, i++, "Display", "Advanced", SETTING_BOOL, &settings->Advanced, 0, 1, false);
    addField(menu, i++, "Graphics", "Preset", SETTING_PRESET, &settings->GraphicsPreset, 0, 4, false);
    addField(menu, i++, "Graphics", "Glow (bloom)", SETTING_BOOL, &settings->GlowEnabled, 0, 1, false);
    addField(menu, i++, "Graphics", "Bloom brightness", SETTING_SLIDER, &settings->BloomScale, 0, 2, false);
    addField(menu, i++, "Graphics", "Vignette", SETTING_SLIDER, &settings->VignetteStrength, 0, 1, false);
    addField(menu, i++, "Graphics", "Screen shake", SETTING_BOOL, &settings->ShakeEnabled, 0, 1, false);
    addField(menu, i++, "Graphics", "Shake strength", SETTING_SLIDER, &settings->ShakeScale, 0, 2, false);
    addField(menu, i++, "Graphics", "Particles", SETTING_BOOL, &settings->ParticlesEnabled, 0, 1, false);
    addField(menu, i++, "Graphics", "Particle amount", SETTING_SLIDER, &settings->ParticleScale, 0, 2, false);
    addField(menu, i++, "Board", "StartX", SETTING_INT, &settings->StartX, 0, 2000, true);
    addField(menu, i++, "Board", "StartY", SETTING_INT, &settings->StartY, 0, 2000, true);
    addField(menu, i++, "Board", "OpponentStartX", SETTING_INT, &settings->OpponentStartX, 0, 2000, true);
    addField(menu, i++, "Board", "GridWidth", SETTING_INT, &settings->GridWidth, 4, 40, true);
    addField(menu, i++, "Board", "GridHeight", SETTING_INT, &settings->GridHeight, 4, 40, true);
    addField(menu, i++, "Board", "BlockSize", SETTING_INT, &settings->BlockSize, 5, 100, true);
    addField(menu, i++, "Board", "OutlineThickness", SETTING_SLIDER, &settings->OutlineThickness, 0, 10, true);
    addField(menu, i++, "Board", "BoardlineThickness", SETTING_SLIDER, &settings->BoardlineThickness, 0, 10, true);
    addField(menu, i++, "Colors", "BoardColor", SETTING_COLOR, &settings->BoardColor, 0, 0, true);
    addField(menu, i++, "Colors", "TopRowsColor", SETTING_COLOR, &settings->TopRowsColor, 0, 0, true);
    addField(menu, i++, "Colors", "OutlineColor", SETTING_COLOR, &settings->OutlineColor, 0, 0, true);
    addField(menu, i++, "Colors", "BoardEdgeColor", SETTING_COLOR, &settings->BoardEdgeColor, 0, 0, true);
    addField(menu, i++, "Colors", "GarbageColor", SETTING_COLOR, &settings->GarbageColor, 0, 0, true);
    addField(menu, i++, "Mino colors", "Mino I", SETTING_COLOR, &settings->MinoColors[MinoI], 0, 0, false);
    addField(menu, i++, "Mino colors", "Mino O", SETTING_COLOR, &settings->MinoColors[MinoO], 0, 0, false);
    addField(menu, i++, "Mino colors", "Mino T", SETTING_COLOR, &settings->MinoColors[MinoT], 0, 0, false);
    addField(menu, i++, "Mino colors", "Mino L", SETTING_COLOR, &settings->MinoColors[MinoL], 0, 0, false);
    addField(menu, i++, "Mino colors", "Mino J", SETTING_COLOR, &settings->MinoColors[MinoJ], 0, 0, false);
    addField(menu, i++, "Mino colors", "Mino S", SETTING_COLOR, &settings->MinoColors[MinoS], 0, 0, false);
    addField(menu, i++, "Mino colors", "Mino Z", SETTING_COLOR, &settings->MinoColors[MinoZ], 0, 0, false);
    addField(menu, i++, "Gameplay", "GhostMinoAlpha", SETTING_SLIDER, &settings->GhostMinoAlpha, 0, 1, true);
    addField(menu, i++, "Gameplay", "Das", SETTING_SLIDER, &settings->Das, 0, 1, true);
    addField(menu, i++, "Gameplay", "Arr", SETTING_SLIDER, &settings->Arr, 0, 0.2, true);
    addField(menu, i++, "Gameplay", "Garbage blink", SETTING_BOOL, &settings->GarbageWarning, 0, 1, false);
    addField(menu, i++, "Gameplay", "Finesse sound", SETTING_BOOL, &settings->FinesseSound, 0, 1, false);
    addField(menu, i++, "Gameplay", "Music volume", SETTING_SLIDER, &settings->MusicVolume, 0, 1, false);
    addField(menu, i++, "Gameplay", "Voice volume", SETTING_SLIDER, &settings->VoiceVolume, 0, 1, false);
    addField(menu, i++, "Gameplay", "Sfx volume", SETTING_SLIDER, &settings->SfxVolume, 0, 1, false);
    addField(menu, i++, "Controls", "HardDrop", SETTING_KEY, &settings->HardDrop, 0, 0, false);
    addField(menu, i++, "Controls", "SoftDrop", SETTING_KEY, &settings->SoftDrop, 0, 0, false);
    addField(menu, i++, "Controls", "MoveLeft", SETTING_KEY, &settings->MoveLeft, 0, 0, false);
    addField(menu, i++, "Controls", "MoveRight", SETTING_KEY, &settings->MoveRight, 0, 0, false);
    addField(menu, i++, "Controls", "RotateLeft", SETTING_KEY, &settings->RotateLeft, 0, 0, false);
    addField(menu, i++, "Controls", "RotateRight", SETTING_KEY, &settings->RotateRight, 0, 0, false);
    addField(menu, i++, "Controls", "Rotate180", SETTING_KEY, &settings->Rotate180, 0, 0, false);
    addField(menu, i++, "Controls", "Hold", SETTING_KEY, &settings->Hold, 0, 0, false);
    addField(menu, i++, "Controls", "Parry", SETTING_KEY, &settings->Parry, 0, 0, false);
    menu->handle = handleSettingsMenu;
    return menu;
}
GamingMenu *createGamingMenu() {
    GamingMenu *menu = malloc(sizeof(GamingMenu));
    menu->exit = createExitButton();
    menu->handle = handleGamingMenu;
    return menu;
}
static MenuButton *createSmallButton(const char *text, float x, float y, Color c) {
    MenuButton *button = calloc(1, sizeof(MenuButton));
    button->color = c;
    button->rect = (Rectangle){ x, y, 140, 50 };
    button->textPos = (Vector2){ x + 18, y + 14 };
    button->font = GetFontDefault();
    button->fontSize = 22;
    button->textColor = WHITE;
    button->text = text;
    button->spacing = 2;
    button->draw = drawButton;
    button->isMouseOnTop = isMouseOnTop;
    button->highlight = highlightButton;
    return button;
}
MultiplayerMenu *createMultiplayerMenu() {
    MultiplayerMenu *menu = malloc(sizeof(MultiplayerMenu));
    menu->exit = createExitButton();
    menu->rematchAccept = createSmallButton("Rematch", 680, 740, DARKPURPLE_TRANSPARENT);
    menu->rematchDecline = createSmallButton("Good duel", 840, 740, DARKGRAY_TRANSPARENT);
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
    free(menu->create->button);
    free(menu->create);
    free(menu->bot->button);
    free(menu->bot);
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
    free(menu);
}
MpCharMenu *createMpCharMenu() {
    MpCharMenu *menu = malloc(sizeof(MpCharMenu));
    menu->exit = createExitButton();
    menu->lisa = createMpCharButton("Lisa", 380, 400);
    menu->jiawei = createMpCharButton("Jiawei", 820, 400);
    menu->ready = createReadyButton();
    menu->bo3 = createSmallButton("Bo3", 560, 600, DARKGRAY_TRANSPARENT);
    menu->bo5 = createSmallButton("Bo5", 720, 600, DARKGRAY_TRANSPARENT);
    menu->selfChar = 0;
    menu->peerChar = 0;
    menu->selfReady = false;
    menu->peerReady = false;
    menu->handle = handleMpCharMenu;
    return menu;
}
void freeMpCharMenu(MpCharMenu *menu) {
    free(menu->exit);
    free(menu->lisa);
    free(menu->jiawei);
    free(menu->ready);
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
    sendHello(menuState->gameState);
    menuState->whichMenu = mpCharMenu;
}
void handleMpCharMenu(MenuState *menuState) {
    MpCharMenu *m = menuState->mpCharMenu;
    m->exit->draw(m->exit);
    m->exit->highlight(m->exit);
    m->lisa->draw(m->lisa);
    m->lisa->highlight(m->lisa);
    m->jiawei->draw(m->jiawei);
    m->jiawei->highlight(m->jiawei);
    m->ready->draw(m->ready);
    m->ready->highlight(m->ready);
    m->bo3->draw(m->bo3);
    m->bo3->highlight(m->bo3);
    m->bo5->draw(m->bo5);
    m->bo5->highlight(m->bo5);
    DrawText("Pick your character", 1600/2 - 190, 280, 40, LIGHTGRAY);
    DrawText("series format (host):", 1600/2 - 190, 566, 20, GRAY);
    if (menuState->gameState->networkState->seriesFormat == 3)
        DrawRectangleLinesEx(m->bo3->rect, 4, GREEN);
    if (menuState->gameState->networkState->seriesFormat == 5)
        DrawRectangleLinesEx(m->bo5->rect, 4, GREEN);
    if (m->selfChar == CHARACTER_LISA) DrawRectangleLinesEx(m->lisa->rect, 4, GREEN);
    if (m->selfChar == CHARACTER_JIAWEI) DrawRectangleLinesEx(m->jiawei->rect, 4, GREEN);
    const char *peerName = m->peerChar == CHARACTER_LISA ? "Lisa" : m->peerChar == CHARACTER_JIAWEI ? "Jiawei" : "none";
    char statusLine[96];
    snprintf(statusLine, sizeof(statusLine), "opponent: %s %s", peerName, m->peerReady ? "(ready)" : "(not ready)");
    DrawText(statusLine, 1600/2 - 190, 540, 24, m->peerReady ? GREEN : GRAY);
    if (m->selfReady) DrawText("you are ready", 1600/2 - 190, 660, 24, GREEN);
    if (uiMousePressed()) {
        if (m->exit->isMouseOnTop(m->exit)) {
            menuState->whichMenu = lobbyMenu;
            return;
        }
        if (m->lisa->isMouseOnTop(m->lisa)) {
            m->selfChar = CHARACTER_LISA;
            sendCharPick(menuState->gameState, m->selfChar);
            return;
        }
        if (m->jiawei->isMouseOnTop(m->jiawei)) {
            m->selfChar = CHARACTER_JIAWEI;
            sendCharPick(menuState->gameState, m->selfChar);
            return;
        }
        if (m->bo3->isMouseOnTop(m->bo3)) {
            menuState->gameState->networkState->seriesFormat = 3;
            return;
        }
        if (m->bo5->isMouseOnTop(m->bo5)) {
            menuState->gameState->networkState->seriesFormat = 5;
            return;
        }
        if (m->ready->isMouseOnTop(m->ready) && m->selfChar != 0 && !m->selfReady) {
            m->selfReady = true;
            sendReady(menuState->gameState);
            if (m->peerReady && menuState->isHosting) sendStart(menuState->gameState);
        }
    }
}
void freeSettingsMenu(SettingsMenu *menu) {
    free(menu->exit);
    free(menu->save->button);
    free(menu->save);
    free(menu->fields);
    if (menu->customFontLoaded) UnloadFont(menu->smallFont);
    free(menu);
}
void freeGamingMenu(GamingMenu *menu) {
    free(menu->exit);
    free(menu);
}
void freeMultiplayerMenu(MultiplayerMenu *menu) {
    free(menu->exit);
    free(menu->rematchAccept);
    free(menu->rematchDecline);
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
    b->color = DARKGRAY_TRANSPARENT;
    b->rect = (Rectangle){ x, y, w, h };
    b->textPos = (Vector2){ x + 12, y + 12 };
    b->font = GetFontDefault();
    b->fontSize = 20;
    b->textColor = LIGHTGRAY;
    b->text = text;
    b->spacing = 2;
    b->draw = drawButton;
    b->highlight = highlightButton;
    b->isMouseOnTop = isMouseOnTop;
    return b;
}
CharMenu *createCharMenu() {
    CharMenu *menu = calloc(1, sizeof(CharMenu));
    menu->exit = createExitButton();
    menu->play = createCharButton("Play", 60, 660, 140, 50);
    menu->save = createCharButton("Save", 220, 660, 140, 50);
    menu->newChar = createCharButton("New", 380, 660, 140, 50);
    for (int i = 0; i < MAX_CHARACTERS; i++) {
        menu->charButton[i] = createCharButton("", 60, 150.0f + i * 56, 320, 48);
        menu->editButton[i] = createCharButton("Edit", 390, 150.0f + i * 56, 80, 48);
    }
    for (int i = 0; i < CHAR_FIELD_COUNT; i++)
        menu->fieldRect[i] = (Rectangle){ 490, 150.0f + i * 56, 1050, 48 };
    menu->charCount = loadCharacters(menu->chars, MAX_CHARACTERS);
    menu->selected = -1;
    menu->editingField = -1;
    menu->editBuffer[0] = '\0';
    menu->returnMenu = mainMenu;
    return menu;
}
void freeCharMenu(CharMenu *menu) {
    free(menu->exit);
    free(menu->play);
    free(menu->save);
    free(menu->newChar);
    for (int i = 0; i < MAX_CHARACTERS; i++) {
        free(menu->charButton[i]);
        free(menu->editButton[i]);
    }
    free(menu);
}
static const char *charFieldLabel(int i) {
    static const char *labels[CHAR_FIELD_COUNT] = {
        "Name", "Lookahead (0-8)", "Stamina max", "Stamina regen/s",
        "Garbage timer (s)", "Garbage drain (s)", "Hold piece",
        "Damage mult", "Defence mult"
    };
    return labels[i];
}
static float charFieldMin(int i) {
    static const float mn[CHAR_FIELD_COUNT] = { 0, 0, 20, 5, 1, 1, 0, 0, 0 };
    return mn[i];
}
static float charFieldMax(int i) {
    static const float mx[CHAR_FIELD_COUNT] = { 0, 8, 300, 200, 30, 30, 1, 3, 3 };
    return mx[i];
}
static void getCharField(CharacterDef *c, int i, float *fval, int *ival, char *nameOut) {
    switch (i) {
        case 0: snprintf(nameOut, CHAR_NAME_LEN, "%s", c->name); break;
        case 1: *ival = c->lookahead; break;
        case 2: *fval = c->staminaMax; break;
        case 3: *fval = c->staminaRegen; break;
        case 4: *fval = c->garbageInterval; break;
        case 5: *fval = c->garbageDrainInterval; break;
        case 6: *ival = c->allowHold; break;
        case 7: *fval = c->damageMultiplier; break;
        case 8: *fval = c->defenceMultiplier; break;
    }
}
static void setCharField(CharacterDef *c, int i, float fval, int ival, const char *nameIn) {
    switch (i) {
        case 0: snprintf(c->name, CHAR_NAME_LEN, "%s", nameIn ? nameIn : ""); break;
        case 1: c->lookahead = ival < 0 ? 0 : (ival > 8 ? 8 : ival); break;
        case 2: c->staminaMax = fval; break;
        case 3: c->staminaRegen = fval; break;
        case 4: c->garbageInterval = fval; break;
        case 5: c->garbageDrainInterval = fval; break;
        case 6: c->allowHold = ival ? 1 : 0; break;
        case 7: c->damageMultiplier = fval; break;
        case 8: c->defenceMultiplier = fval; break;
    }
}
void handleCharMenu(MenuState *menuState) {
    CharMenu *cm = menuState->charMenu;
    Font font = menuState->settingsMenu->smallFont;
    DrawRectangleRec((Rectangle){ 40, 100, 1520, 720 }, (Color){ 24, 24, 34, 255 });
    DrawRectangleLinesEx((Rectangle){ 40, 100, 1520, 720 }, 2, SKYBLUE);
    DrawTextEx(font, "Characters", (Vector2){ 60, 112 }, 26, 1, SKYBLUE);
    cm->exit->draw(cm->exit);
    cm->exit->highlight(cm->exit);
    for (int i = 0; i < cm->charCount; i++) {
        cm->charButton[i]->text = cm->chars[i].name;
        if (i == cm->selected) cm->charButton[i]->color = BLUE_TRANSPARENT;
        else cm->charButton[i]->color = DARKGRAY_TRANSPARENT;
        cm->charButton[i]->draw(cm->charButton[i]);
        cm->charButton[i]->highlight(cm->charButton[i]);
        cm->editButton[i]->draw(cm->editButton[i]);
        cm->editButton[i]->highlight(cm->editButton[i]);
    }
    if (menuState->pendingAction != 0) {
        cm->play->draw(cm->play);
        cm->play->highlight(cm->play);
    }
    cm->save->draw(cm->save);
    cm->save->highlight(cm->save);
    cm->newChar->draw(cm->newChar);
    cm->newChar->highlight(cm->newChar);
    if (cm->selected >= 0 && cm->selected < cm->charCount) {
        CharacterDef *c = &cm->chars[cm->selected];
        char valueText[64];
        for (int i = 0; i < CHAR_FIELD_COUNT; i++) {
            Rectangle r = cm->fieldRect[i];
            Color rowColor = (i == cm->editingField) ? BLUE_TRANSPARENT : DARKGRAY_TRANSPARENT;
            DrawRectangleRec(r, rowColor);
            DrawRectangleLinesEx(r, 1, GRAY);
            DrawTextEx(font, charFieldLabel(i), (Vector2){ r.x + 10, r.y + 12 }, 18, 1, LIGHTGRAY);
            if (i == cm->editingField) {
                DrawTextEx(font, cm->editBuffer, (Vector2){ r.x + 400, r.y + 12 }, 18, 1, SKYBLUE);
            } else if (i == 0) {
                DrawTextEx(font, c->name, (Vector2){ r.x + 400, r.y + 12 }, 18, 1, YELLOW);
            } else if (i == 1 || i == 6) {
                int iv; float fv; char nm[CHAR_NAME_LEN];
                getCharField(c, i, &fv, &iv, nm);
                if (i == 6) {
                    Rectangle box = { r.x + 400, r.y + 10, 26, 26 };
                    DrawRectangleRec(box, DARKGRAY);
                    DrawRectangleLinesEx(box, 1, WHITE);
                    if (iv) {
                        DrawLineEx((Vector2){ box.x + 4, box.y + 14 }, (Vector2){ box.x + 10, box.y + 20 }, 3, GREEN);
                        DrawLineEx((Vector2){ box.x + 10, box.y + 20 }, (Vector2){ box.x + 22, box.y + 5 }, 3, GREEN);
                    }
                } else {
                    snprintf(valueText, sizeof(valueText), "%d", iv);
                    DrawTextEx(font, valueText, (Vector2){ r.x + 400, r.y + 12 }, 18, 1, YELLOW);
                    if (i == 1) {
                        Rectangle minusR = { r.x + r.width - 66, r.y + 10, 30, 28 };
                        Rectangle plusR  = { r.x + r.width - 32, r.y + 10, 30, 28 };
                        DrawRectangleRec(minusR, (Color){120, 30, 30, 255});
                        DrawRectangleLinesEx(minusR, 1, RED);
                        DrawTextEx(font, "-", (Vector2){ minusR.x + 10, minusR.y + 5 }, 20, 1, RED);
                        DrawRectangleRec(plusR, (Color){30, 120, 30, 255});
                        DrawRectangleLinesEx(plusR, 1, GREEN);
                        DrawTextEx(font, "+", (Vector2){ plusR.x + 9, plusR.y + 5 }, 20, 1, GREEN);
                    }
                }
            } else {
                float fv; int iv; char nm[CHAR_NAME_LEN];
                getCharField(c, i, &fv, &iv, nm);
                float trackX = r.x + 400, trackW = r.width - 520;
                Rectangle track = { trackX, r.y + 18, trackW, 12 };
                float frac = (fv - charFieldMin(i)) / (charFieldMax(i) - charFieldMin(i));
                if (frac < 0) frac = 0;
                if (frac > 1) frac = 1;
                DrawRectangleRec(track, DARKGRAY);
                DrawRectangleRec((Rectangle){ trackX, track.y, trackW * frac, track.height }, SKYBLUE);
                DrawRectangleLinesEx(track, 1, WHITE);
                snprintf(valueText, sizeof(valueText), "%.2f", fv);
                DrawTextEx(font, valueText, (Vector2){ r.x + r.width - 110, r.y + 12 }, 18, 1, YELLOW);
            }
        }
        const char *desc = characterDescription(c->characterId);
        if (desc != NULL) {
            float dy = 664;
            const char *p = desc;
            while (*p) {
                const char *nl = strchr(p, '\n');
                int len = nl ? (int)(nl - p) : (int)strlen(p);
                char line[256];
                if (len > 255) len = 255;
                memcpy(line, p, len); line[len] = '\0';
                const char *wp = line;
                while (textWidthUpper(wp, 16.0f) > 1000.0f) {
                    int cut = (int)strlen(wp);
                    while (cut > 0 && wp[cut] != ' ') cut--;
                    if (cut == 0) cut = (int)strlen(wp);
                    char part[256];
                    memcpy(part, wp, cut); part[cut] = '\0';
                    DrawTextEx(font, part, (Vector2){ 540, dy }, 16, 1, LIGHTGRAY);
                    dy += 20;
                    wp += cut;
                    while (*wp == ' ') wp++;
                }
                DrawTextEx(font, wp, (Vector2){ 540, dy }, 16, 1, LIGHTGRAY);
                dy += 20;
                p = nl ? nl + 1 : p + len;
            }
        }
    }
}
void handleCharMenuInput(MenuState *menuState) {
    CharMenu *cm = menuState->charMenu;
    if (cm->editingField >= 0) {
        int len = strlen(cm->editBuffer);
        int c;
        while ((c = GetCharPressed()) > 0) {
            bool nameField = cm->editingField == 0;
            if (len < (int)sizeof(cm->editBuffer) - 1 &&
                (nameField ? (isalnum(c) || c == ' ' || c == '-') : (isdigit(c) || c == '.'))) {
                cm->editBuffer[len++] = (char)c;
                cm->editBuffer[len] = '\0';
            }
        }
        if (backspaceHit(&cm->repeatTimer) && len > 0) cm->editBuffer[--len] = '\0';
        if (IsKeyPressed(KEY_ENTER) && cm->selected >= 0) {
            CharacterDef *ch = &cm->chars[cm->selected];
            if (cm->editingField == 0) {
                if (len > 0) setCharField(ch, 0, 0, 0, cm->editBuffer);
            } else {
                float v = (float)atof(cm->editBuffer);
                if (v < charFieldMin(cm->editingField)) v = charFieldMin(cm->editingField);
                if (v > charFieldMax(cm->editingField)) v = charFieldMax(cm->editingField);
                setCharField(ch, cm->editingField, v, (int)v, NULL);
            }
            cm->editingField = -1;
        }
        if (IsKeyPressed(KEY_ESCAPE)) cm->editingField = -1;
        return;
    }
    Vector2 mouse = { (float)uiMouseX(), (float)uiMouseY() };
    if (uiMouseDown() && cm->selected >= 0) {
        for (int i = 2; i < CHAR_FIELD_COUNT; i++) {
            if (i == 6) continue;
            Rectangle r = cm->fieldRect[i];
            float trackX = r.x + 400, trackW = r.width - 520;
            Rectangle track = { trackX, r.y, trackW, r.height };
            if (CheckCollisionPointRec(mouse, track)) {
                float frac = (mouse.x - trackX) / trackW;
                if (frac < 0) frac = 0;
                if (frac > 1) frac = 1;
                setCharField(&cm->chars[cm->selected], i,
                             charFieldMin(i) + frac * (charFieldMax(i) - charFieldMin(i)), 0, NULL);
                return;
            }
        }
    }
    if (uiMousePressed()) {
        if (cm->exit->isMouseOnTop(cm->exit)) return;
        if (cm->newChar->isMouseOnTop(cm->newChar)) {
            if (cm->charCount < MAX_CHARACTERS) {
                char name[CHAR_NAME_LEN];
                snprintf(name, sizeof(name), "Char %d", cm->charCount + 1);
                defaultCharacter(&cm->chars[cm->charCount], name);
                cm->selected = cm->charCount;
                cm->charCount++;
            }
            return;
        }
        if (cm->save->isMouseOnTop(cm->save)) {
            saveCharacters(cm->chars, cm->charCount);
            return;
        }
        if (menuState->pendingAction != 0 && cm->play->isMouseOnTop(cm->play)) {
            if (cm->selected < 0 && cm->charCount > 0) cm->selected = 0;
            if (cm->selected >= 0 && cm->selected < cm->charCount) {
                GameState *gs = menuState->gameState;
                applyCharacter(gs, &cm->chars[cm->selected]);
                saveCharacters(cm->chars, cm->charCount);
                int action = menuState->pendingAction;
                menuState->pendingAction = 0;
                if (action == 1) startSoloGame(menuState, 0);
                else if (action == 2) startSoloGame(menuState, 2);
                else menuState->whichMenu = cm->returnMenu;
            }
            return;
        }
        for (int i = 0; i < cm->charCount; i++) {
            if (cm->charButton[i]->isMouseOnTop(cm->charButton[i]) ||
                cm->editButton[i]->isMouseOnTop(cm->editButton[i])) {
                cm->selected = i;
                cm->editingField = -1;
                return;
            }
        }
        if (cm->selected >= 0) {
            Rectangle fr1 = cm->fieldRect[1];
            Rectangle minusR = { fr1.x + fr1.width - 66, fr1.y + 10, 30, 28 };
            Rectangle plusR  = { fr1.x + fr1.width - 32, fr1.y + 10, 30, 28 };
            if (CheckCollisionPointRec(mouse, minusR)) {
                if (cm->chars[cm->selected].lookahead > 0) cm->chars[cm->selected].lookahead--;
                return;
            }
            if (CheckCollisionPointRec(mouse, plusR)) {
                if (cm->chars[cm->selected].lookahead < 8) cm->chars[cm->selected].lookahead++;
                return;
            }
            for (int i = 0; i < CHAR_FIELD_COUNT; i++) {
                if (CheckCollisionPointRec(mouse, cm->fieldRect[i])) {
                    if (i == 6) {
                        CharacterDef *ch = &cm->chars[cm->selected];
                        ch->allowHold = !ch->allowHold;
                    } else {
                        cm->editingField = i;
                        cm->repeatTimer = 0;
                        float fv; int iv; char nm[CHAR_NAME_LEN];
                        getCharField(&cm->chars[cm->selected], i, &fv, &iv, nm);
                        if (i == 0) snprintf(cm->editBuffer, sizeof(cm->editBuffer), "%s", nm);
                        else if (i == 1) snprintf(cm->editBuffer, sizeof(cm->editBuffer), "%d", iv);
                        else snprintf(cm->editBuffer, sizeof(cm->editBuffer), "%.2f", fv);
                    }
                    return;
                }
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
void handleMenus(MenuState *menuState) {
    MainMenu *mMenu = menuState->mainMenu;
    SoloMenu *sSoloMenu = menuState->soloMenu;
    OnlineMenu *oMenu = menuState->onlineMenu;
    LobbyMenu *lMenu = menuState->lobbyMenu;
    SettingsMenu *sMenu = menuState->settingsMenu;
    GamingMenu *gMenu = menuState->gamingMenu;
    MultiplayerMenu *muMenu = menuState->multiplayerMenu;
    switch(menuState->whichMenu) {
        case mainMenu:
            handleMainMenu(mMenu);
            if(uiMousePressed()) {
                if(mMenu->exit->isMouseOnTop(mMenu->exit))
                    menuState->running = false;
                if(mMenu->solo->button->isMouseOnTop(mMenu->solo->button)) {
                    menuState->whichMenu = soloMenu;
                }
                if(mMenu->online->button->isMouseOnTop(mMenu->online->button)) {
                    AccountState *account = menuState->gameState->account;
                    if (account->session.valid) {
                        if (!account->profileLoaded) accountFetchProfile(account);
                        menuState->whichMenu = account->profileLoaded ? onlineMenu : loginMenu;
                        menuState->leaderboardStale = true;
                    } else {
                        menuState->whichMenu = loginMenu;
                    }
                }
                if(mMenu->create->button->isMouseOnTop(mMenu->create->button))
                    menuState->whichMenu = createMenu;
                if(mMenu->settings->button->isMouseOnTop(mMenu->settings->button))
                    menuState->whichMenu = settingsMenu;
                if(mMenu->bot->button->isMouseOnTop(mMenu->bot->button)) {
                    menuState->botMenu->returnMenu = mainMenu;
                    menuState->whichMenu = botMenu;
                }
            }
            break;
        case soloMenu:
            handleSoloMenu(sSoloMenu);
            if(uiMousePressed()) {
                if(sSoloMenu->exit->isMouseOnTop(sSoloMenu->exit))
                    menuState->whichMenu = mainMenu;
                if(sSoloMenu->justMe->button->isMouseOnTop(sSoloMenu->justMe->button)) {
                    menuState->pendingAction = 1;
                    menuState->charMenu->returnMenu = soloMenu;
                    menuState->whichMenu = charMenu;
                }
                if(sSoloMenu->vsBot->button->isMouseOnTop(sSoloMenu->vsBot->button)) {
                    menuState->botMenu->returnMenu = soloMenu;
                    menuState->whichMenu = botMenu;
                }
            }
            break;
        case botMenu: {
            BotMenu *bMenu = menuState->botMenu;
            handleBotMenu(bMenu);
            if(uiMousePressed()) {
                if(bMenu->exit->isMouseOnTop(bMenu->exit)) {
                    menuState->whichMenu = bMenu->returnMenu;
                    break;
                }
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
            if (menuState->leaderboardStale) {
                AccountState *account = menuState->gameState->account;
                if (account->session.valid && account->profileLoaded) {
                    menuState->leaderboardStale = false;
                    accountFetchLeaderboard(account);
                }
            }
            handleOnlineMenu(oMenu);
            drawOnlineExtras(menuState);
            promptJoin(menuState);
            if(uiMousePressed()) {
                if(oMenu->exit->isMouseOnTop(oMenu->exit))
                    menuState->whichMenu = mainMenu;
                if(oMenu->host->button->isMouseOnTop(oMenu->host->button)) {
                    if (createHost(menuState->gameState->networkState)) {
                        menuState->promptHost = true;
                        menuState->isHosting = true;
                        menuState->whichMenu = lobbyMenu;
                    } else {
                        dbgLog("host failed: port bind");
                    }
                }
                if(oMenu->join->button->isMouseOnTop(oMenu->join->button)) {
                    menuState->promptJoin = true;
                    menuState->isHosting = false;
                }
                if(oMenu->profile->button->isMouseOnTop(oMenu->profile->button)) {
                    AccountState *account = menuState->gameState->account;
                    ProfileMenu *pm = menuState->profileMenu;
                    snprintf(pm->username, sizeof(pm->username), "%s", account->profile.username);
                    pm->usernameLen = (int)strlen(pm->username);
                    pm->editing = false;
                    account->statusMsg[0] = '\0';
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
            promptHost(menuState);
            if(uiMousePressed()) {
                if(lMenu->exit->isMouseOnTop(lMenu->exit))
                    menuState->whichMenu = onlineMenu;
            }
            if(uiMousePressed()) {
                if(lMenu->start->isMouseOnTop(lMenu->start) && menuState->isHosting) {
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
            if (gs->dead || gs->mino == NULL) resetGame(gs);
            gs->stamina += gs->staminaRegen * GetFrameTime();
            if (gs->stamina > gs->staminaMax) gs->stamina = gs->staminaMax;
            handleSettingsMenu(sMenu);
            if (sMenu->editingField < 0 && !sMenu->colorPickerOpen && !menuState->listeningForBind) {
                pollInputEvents(gs);
                processInputsFixed(gs, GetFrameTime());
            }
            promptBindingListen(menuState);
            if(uiMousePressed()) {
                if(sMenu->exit->isMouseOnTop(sMenu->exit)) {
                    menuState->whichMenu = mainMenu;
                    stopVsAiGame(gs);
                    break;
                }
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
            if(uiMousePressed()) {
                if(gMenu->exit->isMouseOnTop(gMenu->exit)) {
                    menuState->whichMenu = mainMenu;
                    menuState->gameState->settings->BotEnabled = 0;
                    menuState->gameState->botMode = 0;
                    if (menuState->gameState->botState != NULL) stopVsAiGame(menuState->gameState);
                    layoutPreviewCol(menuState->gameState->previewCol, menuState->gameState->settings);
                    layoutHold(menuState->gameState->hold, menuState->gameState->settings);
                }
            }
            break;
        case multiplayerMenu:
            handleMultiplayerMenu(muMenu);
            if(uiMousePressed()) {
                if(muMenu->exit->isMouseOnTop(muMenu->exit)) {
                    netLeaveMatch(menuState->gameState);
                    menuState->whichMenu = lobbyMenu;
                }
            }
            break;
        case createMenu: {
            CreateMenu *crMenu = menuState->createMenu;
            handleCreateMenu(crMenu);
            if(uiMousePressed()) {
                if(crMenu->exit->isMouseOnTop(crMenu->exit)) {
                    menuState->whichMenu = mainMenu;
                    break;
                }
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
            if(uiMousePressed()) {
                if(cMenu->exit->isMouseOnTop(cMenu->exit)) {
                    menuState->whichMenu = cMenu->returnMenu;
                    break;
                }
            }
            handleCharMenuInput(menuState);
            break;
        }
    }
}
void handleMainMenu(MainMenu *menu) {
    menu->exit->draw(menu->exit);
    menu->exit->highlight(menu->exit);
    menu->solo->button->draw(menu->solo->button);
    menu->solo->button->highlight(menu->solo->button);
    menu->solo->extend(menu->solo);
    menu->online->button->draw(menu->online->button);
    menu->online->button->highlight(menu->online->button);
    menu->online->extend(menu->online);
    menu->create->button->draw(menu->create->button);
    menu->create->button->highlight(menu->create->button);
    menu->create->extend(menu->create);
    menu->bot->button->draw(menu->bot->button);
    menu->bot->button->highlight(menu->bot->button);
    menu->bot->extend(menu->bot);
    menu->settings->button->draw(menu->settings->button);
    menu->settings->button->highlight(menu->settings->button);
    menu->settings->extend(menu->settings);
}
void handleSoloMenu(SoloMenu *menu) {
    menu->exit->draw(menu->exit);
    menu->exit->highlight(menu->exit);
    menu->justMe->button->draw(menu->justMe->button);
    menu->justMe->button->highlight(menu->justMe->button);
    menu->justMe->extend(menu->justMe);
    menu->vsBot->button->draw(menu->vsBot->button);
    menu->vsBot->button->highlight(menu->vsBot->button);
    menu->vsBot->extend(menu->vsBot);
}
void handleOnlineMenu(OnlineMenu *menu) {
    menu->exit->draw(menu->exit);
    menu->exit->highlight(menu->exit);
    menu->host->button->draw(menu->host->button);
    menu->host->button->highlight(menu->host->button);
    menu->host->extend(menu->host);
    menu->join->button->draw(menu->join->button);
    menu->join->button->highlight(menu->join->button);
    menu->join->extend(menu->join);
    menu->profile->button->draw(menu->profile->button);
    menu->profile->button->highlight(menu->profile->button);
    menu->profile->extend(menu->profile);
}
Rectangle onlineAccountRect(void) {
    return (Rectangle){ 600, 140, 980, 50 };
}
Rectangle onlineLeaderboardRect(void) {
    return (Rectangle){ 40, 150, 350, 700 };
}
void drawOnlineExtras(MenuState *menuState) {
    AccountState *account = menuState->gameState->account;
    Rectangle info = onlineAccountRect();
    DrawRectangleRec(info, DARKGRAY_TRANSPARENT);
    DrawRectangleLinesEx(info, 1.5, GRAY);
    char line[256];
    if (account->session.guest)
        snprintf(line, sizeof(line), "%s  -  ELO: \u2014  (guest)",
                 account->profile.username[0] ? account->profile.username : "(no profile)");
    else
        snprintf(line, sizeof(line), "%s  -  ELO %d  -  %dW / %dL",
                 account->profile.username[0] ? account->profile.username : "(no profile)",
                 account->profile.elo, account->profile.wins, account->profile.losses);
    DrawText(line, (int)info.x + 16, (int)info.y + 12, 24, LIGHTGRAY);
    Rectangle board = onlineLeaderboardRect();
    DrawRectangleRec(board, BLUE_TRANSPARENT);
    DrawRectangleLinesEx(board, 1.5, SKYBLUE);
    DrawText("Leaderboard", (int)board.x + 16, (int)board.y + 12, 28, SKYBLUE);
    for (int i = 0; i < account->leaderboardCount && i < LEADERBOARD_MAX; i++) {
        char row[64];
        snprintf(row, sizeof(row), "%2d. %-16s %d", i + 1, account->leaderboard[i].username, account->leaderboard[i].elo);
        DrawText(row, (int)board.x + 12, (int)board.y + 56 + i * 30, 18,
                 i < 3 ? YELLOW : LIGHTGRAY);
    }
    if (account->leaderboardCount == 0)
        DrawText("(no ranked players yet)", (int)board.x + 16, (int)board.y + 60, 18, GRAY);
}
float measureTextWidth(Font font, const char *text, float fontSize) {
    if (font.texture.id != 0 && font.glyphCount > 0 && text != NULL)
        return MeasureTextEx(font, text, fontSize, 1).x;
    return textWidthUpper(text, fontSize);
}
float caretX(Rectangle field, const char *text, float fontSize) {
    return field.x + 12.0f + measureTextWidth(GetFontDefault(), text, fontSize);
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
static void drawTextField(Rectangle rect, const char *label, const char *value, bool active) {
    DrawText(label, (int)rect.x, (int)rect.y - 26, 18, LIGHTGRAY);
    DrawRectangleRec(rect, (Color){ 20, 20, 30, 255 });
    DrawRectangleLinesEx(rect, active ? 3 : 1.5, active ? YELLOW : GRAY);
    DrawText(value, (int)rect.x + 12, (int)rect.y + 12, 24, WHITE);
    if (active && (int)(GetTime() * 2) % 2 == 0) {
        float cx = caretX(rect, value, 24.0f);
        DrawLineEx((Vector2){ cx, rect.y + 10 }, (Vector2){ cx, rect.y + rect.height - 10 }, 2, YELLOW);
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
        return;
    }
    account->statusMsg[0] = '\0';
    if (accountLogin(account, menu->email, menu->password) == 0 &&
        accountFetchProfile(account) == 0) {
        menuState->whichMenu = onlineMenu;
        menuState->leaderboardStale = true;
    }
}
static void loginSignup(MenuState *menuState) {
    LoginMenu *menu = menuState->loginMenu;
    AccountState *account = menuState->gameState->account;
    if (!strchr(menu->email, '@')) {
        snprintf(account->statusMsg, sizeof(account->statusMsg), "enter a valid email");
        return;
    }
    account->statusMsg[0] = '\0';
    if (accountSignup(account, menu->email, menu->password) == 0) {
        if (account->session.valid && accountFetchProfile(account) == 0) {
            menuState->whichMenu = onlineMenu;
            menuState->leaderboardStale = true;
        }
    }
}
void handleLoginMenu(MenuState *menuState) {
    LoginMenu *menu = menuState->loginMenu;
    AccountState *account = menuState->gameState->account;
    menu->exit->draw(menu->exit);
    menu->exit->highlight(menu->exit);
    menu->login->draw(menu->login);
    menu->login->highlight(menu->login);
    menu->signup->draw(menu->signup);
    menu->signup->highlight(menu->signup);
    menu->guest->draw(menu->guest);
    menu->guest->highlight(menu->guest);
    Rectangle panel = { 480, 100, 640, 640 };
    DrawRectangleRec(panel, (Color){ 12, 12, 22, 235 });
    DrawRectangleLinesEx(panel, 2, SKYBLUE);
    DrawText("tetorisu online", 540, 126, 36, SKYBLUE);
    DrawText("email + password - no code needed", 540, 172, 18, GRAY);
    drawTextField(menu->emailRect, "Email", menu->email, menu->activeField == 0);
    char mask[LOGIN_PASSWORD_MAX];
    for (int i = 0; i < menu->passwordLen; i++) mask[i] = '*';
    mask[menu->passwordLen] = '\0';
    drawTextField(menu->passwordRect, "Password", mask, menu->activeField == 1);
    if (account->statusMsg[0] != '\0')
        DrawText(account->statusMsg, 540, 516, 20, RED);
    DrawText("Enter: login / sign up - Esc: back", 540, 556, 18, GRAY);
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
    }
}
void handleProfileMenu(MenuState *menuState) {
    ProfileMenu *menu = menuState->profileMenu;
    AccountState *account = menuState->gameState->account;
    menu->exit->draw(menu->exit);
    menu->exit->highlight(menu->exit);
    menu->save->draw(menu->save);
    menu->save->highlight(menu->save);
    menu->logout->draw(menu->logout);
    menu->logout->highlight(menu->logout);
    Rectangle panel = { 460, 110, 680, 560 };
    DrawRectangleRec(panel, (Color){ 12, 12, 22, 235 });
    DrawRectangleLinesEx(panel, 2, PURPLE);
    DrawText("Profile", 500, 150, 40, PURPLE);
    char stats[256];
    if (account->session.guest)
        snprintf(stats, sizeof(stats), "guest    ELO: \u2014    id %s", account->session.userId);
    else
        snprintf(stats, sizeof(stats), "ELO %d    %d wins / %d losses    id %s",
                 account->profile.elo, account->profile.wins, account->profile.losses, account->session.userId);
    DrawText(stats, 500, 200, 20, LIGHTGRAY);
    drawTextField(menu->usernameRect, "Username (3-16 chars)", menu->username, menu->editing);
    if (account->statusMsg[0] != '\0')
        DrawText(account->statusMsg, 500, 500, 20,
                 strncmp(account->statusMsg, "username saved", 14) == 0 ? GREEN : RED);
    if (uiMousePressed()) {
        Vector2 mouse = GetMousePosition();
        if (menu->exit->isMouseOnTop(menu->exit)) {
            menuState->whichMenu = onlineMenu;
            account->statusMsg[0] = '\0';
        } else if (CheckCollisionPointRec(mouse, menu->usernameRect)) {
            menu->editing = true;
            menu->repeatTimer = 0;
        } else if (menu->save->isMouseOnTop(menu->save)) {
            if (accountUpdateUsername(account, menu->username) == 0)
                menuState->leaderboardStale = true;
        } else if (menu->logout->isMouseOnTop(menu->logout)) {
            accountClearSession(account);
            menuState->whichMenu = loginMenu;
        } else {
            menu->editing = false;
        }
    }
    if (menu->editing) {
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
    }
}
void handleLobbyMenu(MenuState *menu) {
    NetworkState *network = menu->gameState->networkState;
    menu->lobbyMenu->exit->draw(menu->lobbyMenu->exit);
    menu->lobbyMenu->exit->highlight(menu->lobbyMenu->exit);
    if(menu->isHosting) {
        menu->lobbyMenu->start->draw(menu->lobbyMenu->start);
        menu->lobbyMenu->start->highlight(menu->lobbyMenu->start);
    }
}
void loadSettingsMenuFont(SettingsMenu *menu) {
    if (menu->customFontLoaded) return;
    const char *fontCandidates[] = {
        "assets/custom.ttf",
        "assets/arial.ttf",
        "C:/Windows/Fonts/segoeui.ttf",
        "/usr/share/fonts/truetype/ubuntu/Ubuntu-R.ttf",
        "/usr/share/fonts/truetype/noto/NotoSans-Regular.ttf",
        "/usr/share/fonts/noto/NotoSans-Regular.ttf",
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
        "/usr/share/fonts/dejavu/DejaVuSans.ttf",
        "/usr/share/fonts/truetype/freefont/FreeSans.ttf",
        "/usr/share/fonts/TTF/DejaVuSans.ttf",
        "/System/Library/Fonts/Helvetica.ttc"
    };
    for (unsigned int f = 0; f < sizeof(fontCandidates) / sizeof(fontCandidates[0]); f++) {
        bool found = FileExists(fontCandidates[f]);
        printf("[font] candidate %s: %s\n", fontCandidates[f], found ? "FOUND" : "missing");
        if (found) {
            Font loaded = LoadFontEx(fontCandidates[f], 64, NULL, 0);
            if (loaded.glyphCount > 0) {
                SetTextureFilter(loaded.texture, TEXTURE_FILTER_BILINEAR);
                menu->smallFont = loaded;
                menu->customFontLoaded = true;
                printf("[font] loaded %s (glyphs: %d)\n", fontCandidates[f], loaded.glyphCount);
                return;
            }
            printf("[font] %s loaded but has no glyphs, skipping\n", fontCandidates[f]);
        }
    }
    printf("[font] no custom font found, using raylib default font\n");
}
static const int RESOLUTIONS[4][2] = { {1080, 720}, {1600, 900}, {1920, 1080}, {2560, 1440} };
static const char *RESOLUTION_LABELS[4] = { "1080x720", "1600x900", "1920x1080", "2560x1440" };

const char *keyDisplayName(int key) {
    switch (key) {
        case KEY_UP: return "ArrowUp";
        case KEY_DOWN: return "ArrowDown";
        case KEY_LEFT: return "ArrowLeft";
        case KEY_RIGHT: return "ArrowRight";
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
        case KEY_LEFT_SHIFT:
        case KEY_RIGHT_SHIFT: return "Shift";
        case KEY_LEFT_CONTROL:
        case KEY_RIGHT_CONTROL: return "Ctrl";
        case KEY_LEFT_ALT:
        case KEY_RIGHT_ALT: return "Alt";
        default: return GetKeyName(key);
    }
}
static const char *PRESET_LABELS[5] = { "Minimal", "Low", "Medium", "High", "Custom" };
#define SETTINGS_LIST_TOP 170.0f
#define SETTINGS_LIST_BOTTOM 680.0f
#define SETTINGS_ROW_H 34.0f
#define SETTINGS_HEADER_H 42.0f
float layoutFields(SettingsMenu *menu) {
    float y = SETTINGS_LIST_TOP - menu->scroll;
    const char *lastSection = NULL;
    bool showAdvanced = menu->settings != NULL && menu->settings->Advanced != 0;
    for (int i = 0; i < menu->fieldCount; i++) {
        SettingField *field = &menu->fields[i];
        if (field->advanced && !showAdvanced) {
            field->rect = (Rectangle){0, 0, 0, 0};
            continue;
        }
        if (field->section != lastSection) {
            y += SETTINGS_HEADER_H;
            lastSection = field->section;
        }
        field->rect.x = 60;
        field->rect.y = y;
        field->rect.width = 860;
        field->rect.height = (field->type == SETTING_PRESET) ? SETTINGS_ROW_H * 2 + 6 : SETTINGS_ROW_H;
        y += field->rect.height;
    }
    float contentHeight = y - SETTINGS_LIST_TOP + menu->scroll;
    float maxScroll = contentHeight - (SETTINGS_LIST_BOTTOM - SETTINGS_LIST_TOP);
    if (menu->scroll < 0) menu->scroll = 0;
    if (menu->scroll > maxScroll && maxScroll > 0) menu->scroll = maxScroll;
    return contentHeight;
}
static void drawColorPicker(SettingsMenu *menu) {
    Color *color = (Color *)menu->fields[menu->colorField].target;
    DrawRectangleRec(menu->panelRect, (Color){28, 28, 38, 255});
    DrawRectangleLinesEx(menu->panelRect, 2, SKYBLUE);
    DrawText("Color picker (R-G plane, B slider)", 230, 150, 20, SKYBLUE);
    for (int x = 0; x < (int)menu->planeRect.width; x += 2) {
        for (int y = 0; y < (int)menu->planeRect.height; y += 2) {
            Color c = {
                (unsigned char)(255.0f * x / menu->planeRect.width),
                (unsigned char)(255.0f * y / menu->planeRect.height),
                color->b, 255
            };
            DrawRectangleRec((Rectangle){ menu->planeRect.x + x, menu->planeRect.y + y, 2, 2 }, c);
        }
    }
    DrawRectangleLinesEx(menu->planeRect, 2, WHITE);
    float markerX = menu->planeRect.x + color->r / 255.0f * menu->planeRect.width;
    float markerY = menu->planeRect.y + color->g / 255.0f * menu->planeRect.height;
    DrawCircleV((Vector2){ markerX, markerY }, 6, WHITE);
    DrawText("B", 230, 495, 20, LIGHTGRAY);
    DrawRectangleRec(menu->sliderRect, (Color){ color->b, color->b, color->b, 255 });
    DrawRectangleGradientH((int)menu->sliderRect.x, (int)menu->sliderRect.y, (int)menu->sliderRect.width, (int)menu->sliderRect.height, BLACK, BLUE);
    DrawRectangleLinesEx(menu->sliderRect, 2, WHITE);
    float sliderMarker = menu->sliderRect.x + color->b / 255.0f * menu->sliderRect.width;
    DrawLineEx((Vector2){ sliderMarker, menu->sliderRect.y - 4 }, (Vector2){ sliderMarker, menu->sliderRect.y + menu->sliderRect.height + 4 }, 3, WHITE);
    DrawRectangleRec((Rectangle){ 570, 190, 120, 120 }, *color);
    DrawRectangleLinesEx((Rectangle){ 570, 190, 120, 120 }, 2, WHITE);
    char rgbText[48];
    snprintf(rgbText, sizeof(rgbText), "R%d G%d B%d A%d", color->r, color->g, color->b, color->a);
    DrawText(rgbText, 570, 320, 18, LIGHTGRAY);
    DrawText("Enter/Esc or click outside to close", 230, 570, 18, GRAY);
}
void handleSettingsMenu(SettingsMenu *menu) {
    layoutFields(menu);
    DrawRectangleRec((Rectangle){40, SETTINGS_LIST_TOP - 6, 880, SETTINGS_LIST_BOTTOM - SETTINGS_LIST_TOP + 12}, (Color){24, 24, 34, 255});
    DrawRectangleLinesEx((Rectangle){40, SETTINGS_LIST_TOP - 6, 880, SETTINGS_LIST_BOTTOM - SETTINGS_LIST_TOP + 12}, 2, menu->settings->BoardEdgeColor);
    BeginScissorMode(40, (int)SETTINGS_LIST_TOP, 880, (int)(SETTINGS_LIST_BOTTOM - SETTINGS_LIST_TOP));
    char valueText[64];
    const char *lastSection = NULL;
    for (int i = 0; i < menu->fieldCount; i++) {
        SettingField *field = &menu->fields[i];
        if (field->rect.height == 0) continue;
        if (field->section != lastSection) {
            float headerY = field->rect.y - SETTINGS_HEADER_H;
            DrawTextEx(menu->smallFont, field->section, (Vector2){60, headerY + 10}, 26, 1, SKYBLUE);
            lastSection = field->section;
        }
        if (field->rect.y + field->rect.height < SETTINGS_LIST_TOP || field->rect.y > SETTINGS_LIST_BOTTOM) continue;
        Color rowColor = (i == menu->editingField) ? BLUE_TRANSPARENT : DARKGRAY_TRANSPARENT;
        DrawRectangleRec(field->rect, rowColor);
        DrawRectangleLinesEx(field->rect, 1, menu->settings->BoardEdgeColor);
        DrawTextEx(menu->smallFont, field->label, (Vector2){field->rect.x + 10, field->rect.y + 8}, 18, 1, LIGHTGRAY);
        if (i == menu->editingField) {
            DrawTextEx(menu->smallFont, menu->editBuffer, (Vector2){field->rect.x + 430, field->rect.y + 8}, 18, 1, SKYBLUE);
        } else if (field->type == SETTING_SLIDER) {
            float value = *(float *)field->target;
            float trackX = field->rect.x + 430;
            float trackW = field->rect.width - 560;
            Rectangle track = { trackX, field->rect.y + 12, trackW, 12 };
            float frac = (value - field->minValue) / (field->maxValue - field->minValue);
            DrawRectangleRec(track, DARKGRAY);
            DrawRectangleRec((Rectangle){ trackX, track.y, trackW * frac, track.height }, SKYBLUE);
            DrawRectangleLinesEx(track, 1, WHITE);
            DrawLineEx((Vector2){ trackX + trackW * frac, track.y - 4 }, (Vector2){ trackX + trackW * frac, track.y + track.height + 4 }, 3, WHITE);
            snprintf(valueText, sizeof(valueText), "%.2f", value);
            DrawTextEx(menu->smallFont, valueText, (Vector2){field->rect.x + field->rect.width - 120, field->rect.y + 8}, 18, 1, YELLOW);
        } else if (field->type == SETTING_FLOAT) {
            snprintf(valueText, sizeof(valueText), "%.2f", *(float *)field->target);
            DrawTextEx(menu->smallFont, valueText, (Vector2){field->rect.x + 430, field->rect.y + 8}, 18, 1, YELLOW);
        } else if (field->type == SETTING_RESOLUTION) {
            for (int k = 0; k < 4; k++) {
                Rectangle btn = { field->rect.x + 430 + k * 220, field->rect.y, 200, field->rect.height };
                bool active = menu->settings->ScreenWidth == RESOLUTIONS[k][0] &&
                              menu->settings->ScreenHeight == RESOLUTIONS[k][1];
                DrawRectangleRec(btn, active ? SKYBLUE : DARKGRAY_TRANSPARENT);
                DrawRectangleLinesEx(btn, 1, WHITE);
                Vector2 labelSize = MeasureTextEx(menu->smallFont, RESOLUTION_LABELS[k], 18, 1);
                DrawTextEx(menu->smallFont, RESOLUTION_LABELS[k],
                    (Vector2){ btn.x + (btn.width - labelSize.x) / 2, btn.y + 8 }, 18, 1, active ? BLACK : YELLOW);
            }
        } else if (field->type == SETTING_PRESET) {
            for (int k = 0; k < 5; k++) {
                int row = k / 3, col = k % 3;
                Rectangle btn = { field->rect.x + 430 + col * 150, field->rect.y + row * (SETTINGS_ROW_H + 3), 140, SETTINGS_ROW_H - 4 };
                bool active = *(int *)field->target == k;
                DrawRectangleRec(btn, active ? SKYBLUE : DARKGRAY_TRANSPARENT);
                DrawRectangleLinesEx(btn, 1, WHITE);
                Vector2 labelSize = MeasureTextEx(menu->smallFont, PRESET_LABELS[k], 16, 1);
                DrawTextEx(menu->smallFont, PRESET_LABELS[k],
                    (Vector2){ btn.x + (btn.width - labelSize.x) / 2, btn.y + 8 }, 16, 1, active ? BLACK : YELLOW);
            }
        } else if (field->type == SETTING_BOOL) {
            Rectangle box = { field->rect.x + 430, field->rect.y + 5, 26, 24 };
            DrawRectangleRec(box, DARKGRAY);
            DrawRectangleLinesEx(box, 1, WHITE);
            if (*(int *)field->target) {
                DrawLineEx((Vector2){ box.x + 4, box.y + 13 }, (Vector2){ box.x + 10, box.y + 19 }, 3, GREEN);
                DrawLineEx((Vector2){ box.x + 10, box.y + 19 }, (Vector2){ box.x + 22, box.y + 4 }, 3, GREEN);
            }
        } else if (field->type == SETTING_KEY) {
            DrawTextEx(menu->smallFont, keyDisplayName(*(int *)field->target), (Vector2){field->rect.x + 430, field->rect.y + 8}, 18, 1, YELLOW);
        } else if (field->type == SETTING_COLOR) {
            Color *c = (Color *)field->target;
            DrawRectangleRec((Rectangle){ field->rect.x + 430, field->rect.y + 5, 26, 24 }, *c);
            DrawRectangleLinesEx((Rectangle){ field->rect.x + 430, field->rect.y + 5, 26, 24 }, 1, WHITE);
            snprintf(valueText, sizeof(valueText), "R%d G%d B%d A%d", c->r, c->g, c->b, c->a);
            DrawTextEx(menu->smallFont, valueText, (Vector2){field->rect.x + 470, field->rect.y + 8}, 18, 1, YELLOW);
        } else {
            snprintf(valueText, sizeof(valueText), "%d", *(int *)field->target);
            DrawTextEx(menu->smallFont, valueText, (Vector2){field->rect.x + 430, field->rect.y + 8}, 18, 1, YELLOW);
        }
    }
    EndScissorMode();
    const char *title = "Settings";
    const char *hint = "scroll to see more - click a value to edit, Enter to confirm, Esc to cancel";
    Vector2 titleSize = MeasureTextEx(menu->smallFont, title, 40, 1);
    Vector2 hintSize = MeasureTextEx(menu->smallFont, hint, 15, 1);
    DrawTextEx(menu->smallFont, title, (Vector2){480 - titleSize.x / 2, 30}, 40, 1, DARKGRAY);
    DrawTextEx(menu->smallFont, hint, (Vector2){480 - hintSize.x / 2, 82}, 15, 1, GRAY);
    {
        GameState *gs = menu->gameState;
        Settings *s = menu->settings;
        int boardW = s->GridWidth * s->BlockSize;
        int savedStartX = s->StartX;
        s->StartX = 1050;
        setBoardStartX(gs->boards->leftBoard, 1050, s->BlockSize);
        correctMinoPos(gs);
        correctMinoPosGhost(gs);
        layoutHold(gs->hold, s);
        layoutPreviewColAt(gs->previewCol, s, 1050 + boardW + (int)(2 * s->OutlineThickness), s->StartY);
        Board *board = gs->boards->leftBoard;
        for (int bx = 0; bx < board->xBlocks; bx++)
            for (int by = 0; by < board->yBlocks; by++) {
                Block *b = getBlock(board, bx, by);
                if (!b->occupied)
                    b->color = (by < BUFFER_ROWS) ? s->TopRowsColor : s->BoardColor;
            }
        DrawTextEx(menu->smallFont, "Preview (playable)", (Vector2){ 1050, 40 }, 20, 1, GRAY);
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
    if (menu->colorPickerOpen && menu->colorField >= 0) {
        drawColorPicker(menu);
    }
}
static void handleColorPickerInput(SettingsMenu *menu) {
    SettingField *field = &menu->fields[menu->colorField];
    Color *color = (Color *)field->target;
    Vector2 mouse = { (float)uiMouseX(), (float)uiMouseY() };
    if (uiMouseDown()) {
        if (CheckCollisionPointRec(mouse, menu->planeRect)) {
            color->r = (unsigned char)(255.0f * (mouse.x - menu->planeRect.x) / menu->planeRect.width);
            color->g = (unsigned char)(255.0f * (mouse.y - menu->planeRect.y) / menu->planeRect.height);
        } else if (CheckCollisionPointRec(mouse, menu->sliderRect)) {
            color->b = (unsigned char)(255.0f * (mouse.x - menu->sliderRect.x) / menu->sliderRect.width);
        }
    }
    if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_ESCAPE)) {
        menu->colorPickerOpen = false;
        menu->colorField = -1;
        return;
    }
    if (uiMousePressed() && !CheckCollisionPointRec(mouse, menu->panelRect)) {
        menu->colorPickerOpen = false;
        menu->colorField = -1;
    }
}
static void markCustomIfGraphicsField(SettingsMenu *sMenu, SettingField *field) {
    if (field->type != SETTING_PRESET && strcmp(field->section, "Graphics") == 0)
        sMenu->settings->GraphicsPreset = 4;
}
void handleSettingsMenuInput(MenuState *menuState) {
    SettingsMenu *sMenu = menuState->settingsMenu;
    if (sMenu->colorPickerOpen && sMenu->colorField >= 0) {
        handleColorPickerInput(sMenu);
        return;
    }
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
            sMenu->editingField = -1;
        }
        if (IsKeyPressed(KEY_ESCAPE)) {
            sMenu->editingField = -1;
        }
        return;
    }
    layoutFields(sMenu);
    sMenu->scroll -= GetMouseWheelMove() * 30;
    layoutFields(sMenu);
    Vector2 mouse = { (float)uiMouseX(), (float)uiMouseY() };
    if (uiMouseDown()) {
        for (int i = 0; i < sMenu->fieldCount; i++) {
            SettingField *field = &sMenu->fields[i];
            if (field->type != SETTING_SLIDER) continue;
            if (field->rect.height == 0) continue;
            if (field->rect.y + field->rect.height < SETTINGS_LIST_TOP || field->rect.y > SETTINGS_LIST_BOTTOM) continue;
            float trackX = field->rect.x + 430;
            float trackW = field->rect.width - 560;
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
    if (uiMousePressed()) {
        for (int i = 0; i < sMenu->fieldCount; i++) {
            SettingField *field = &sMenu->fields[i];
            if (field->rect.height == 0) continue;
            if (field->rect.y + field->rect.height < SETTINGS_LIST_TOP || field->rect.y > SETTINGS_LIST_BOTTOM) continue;
            if (CheckCollisionPointRec(mouse, field->rect)) {
                if (field->type == SETTING_PRESET) {
                    for (int k = 0; k < 5; k++) {
                        int row = k / 3, col = k % 3;
                        Rectangle btn = { field->rect.x + 430 + col * 150, field->rect.y + row * (SETTINGS_ROW_H + 3), 140, SETTINGS_ROW_H - 4 };
                        if (CheckCollisionPointRec(mouse, btn))
                            applyGraphicsPreset(menuState->settings, k);
                    }
                } else if (field->type == SETTING_RESOLUTION) {
                    for (int k = 0; k < 4; k++) {
                        Rectangle btn = { field->rect.x + 430 + k * 100, field->rect.y, 95, field->rect.height };
                        if (CheckCollisionPointRec(mouse, btn)) {
                            menuState->settings->ScreenWidth = RESOLUTIONS[k][0];
                            menuState->settings->ScreenHeight = RESOLUTIONS[k][1];
                            SetWindowSize(RESOLUTIONS[k][0], RESOLUTIONS[k][1]);
                        }
                    }
                } else if (field->type == SETTING_BOOL) {
                    *(int *)field->target = !*(int *)field->target;
                    markCustomIfGraphicsField(sMenu, field);
                } else if (field->type == SETTING_KEY) {
                    menuState->listeningForBind = true;
                    menuState->bindTarget = (int *)field->target;
                } else if (field->type == SETTING_COLOR) {
                    sMenu->colorPickerOpen = true;
                    sMenu->colorField = i;
                } else {
                    if (field->type == SETTING_FLOAT || field->type == SETTING_SLIDER)
                        snprintf(sMenu->editBuffer, sizeof(sMenu->editBuffer), "%.2f", *(float *)field->target);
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
void handleMultiplayerMenu(MultiplayerMenu *menu) {
    menu->exit->draw(menu->exit);
    menu->exit->highlight(menu->exit);
}
MenuButton *createExitButton() {
    MenuButton *button = calloc(1, sizeof(MenuButton));
    button->color = MAROON_TRANSPARENT;
    button->rect.x = 0;
    button->rect.y = 50;
    button->rect.width = 150;
    button->rect.height = 50;
    button->textPos = (Vector2) {0+20, 45 + 20};
    button->font = GetFontDefault();
    button->fontSize = 20;
    button->textColor = RED;
    button->text = "Back";
    button->spacing = 5;
    button->draw = drawButton;
    button->isMouseOnTop = isMouseOnTop;
    button->highlight = highlightButton;
    return button;
}
MenuButtonExtend *createSoloButton() {
    MenuButtonExtend *menuButtonExtend = malloc(sizeof(MenuButtonExtend));
    MenuButton *button = calloc(1, sizeof(MenuButton));
    button->color = DARKPURPLE_TRANSPARENT;
    button->rect.x = 600;
    button->rect.y = 200;
    button->rect.width = 980;
    button->rect.height = 100;
    button->textPos = (Vector2) {600 + 20, 200 + 20};
    button->font = GetFontDefault();
    button->fontSize = 50;
    button->textColor = PURPLE;
    button->text = "Play Solo";
    button->spacing = 5;
    button->draw = drawButton;
    button->isMouseOnTop = isMouseOnTop;
    button->highlight = highlightButton;
    menuButtonExtend->button = button;
    menuButtonExtend->extend = extendButton;
    return menuButtonExtend;
}
MenuButtonExtend *createJustMeButton() {
    MenuButtonExtend *menuButtonExtend = malloc(sizeof(MenuButtonExtend));
    MenuButton *button = calloc(1, sizeof(MenuButton));
    button->color = DARKPURPLE_TRANSPARENT;
    button->rect.x = 600;
    button->rect.y = 300;
    button->rect.width = 980;
    button->rect.height = 100;
    button->textPos = (Vector2) {600 + 20, 300 + 20};
    button->font = GetFontDefault();
    button->fontSize = 50;
    button->textColor = PURPLE;
    button->text = "Just me";
    button->spacing = 5;
    button->draw = drawButton;
    button->isMouseOnTop = isMouseOnTop;
    button->highlight = highlightButton;
    menuButtonExtend->button = button;
    menuButtonExtend->extend = extendButton;
    return menuButtonExtend;
}
MenuButtonExtend *createVsBotButton() {
    MenuButtonExtend *menuButtonExtend = malloc(sizeof(MenuButtonExtend));
    MenuButton *button = calloc(1, sizeof(MenuButton));
    button->color = DARKGRAY_TRANSPARENT;
    button->rect.x = 600;
    button->rect.y = 450;
    button->rect.width = 980;
    button->rect.height = 100;
    button->textPos = (Vector2) {600 + 20, 450 + 20};
    button->font = GetFontDefault();
    button->fontSize = 50;
    button->textColor = LIGHTGRAY;
    button->text = "Vs Bot";
    button->spacing = 5;
    button->draw = drawButton;
    button->isMouseOnTop = isMouseOnTop;
    button->highlight = highlightButton;
    menuButtonExtend->button = button;
    menuButtonExtend->extend = extendButton;
    return menuButtonExtend;
}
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
BotMenu *createBotMenu(GameState *gameState) {
    BotMenu *menu = malloc(sizeof(BotMenu));
    BotWeights *w = &gameState->botWeights;
    menu->exit = createExitButton();
    menu->start = createStartButton();
    menu->start->rect = (Rectangle){ 1240, 720, 180, 55 };
    menu->start->textPos = (Vector2){ 1275, 735 };
    menu->start->fontSize = 24;
    menu->settings = gameState->settings;
    menu->gameState = gameState;
    menu->fieldCount = 21;
    menu->fields = malloc(sizeof(BotField) * menu->fieldCount);
    menu->editingField = -1;
    menu->editBuffer[0] = '\0';
    menu->activePreset = -1;
    int i = 0;
    addBotField(menu, i++, "Landing height", &w->landingHeight, BOTFIELD_DOUBLE, -20, 20, true);
    addBotField(menu, i++, "Lines cleared", &w->linesCleared, BOTFIELD_DOUBLE, -20, 20, true);
    addBotField(menu, i++, "Row transitions", &w->rowTransitions, BOTFIELD_DOUBLE, -20, 20, true);
    addBotField(menu, i++, "Column transitions", &w->colTransitions, BOTFIELD_DOUBLE, -20, 20, true);
    addBotField(menu, i++, "Holes", &w->holes, BOTFIELD_DOUBLE, -20, 20, true);
    addBotField(menu, i++, "Well sums", &w->wellSums, BOTFIELD_DOUBLE, -20, 20, true);
    addBotField(menu, i++, "Bumpiness", &w->bumpiness, BOTFIELD_DOUBLE, -20, 20, true);
    addBotField(menu, i++, "T-spin bonus", &w->tSpin, BOTFIELD_DOUBLE, -20, 20, true);
    addBotField(menu, i++, "Tetris bonus", &w->tetris, BOTFIELD_DOUBLE, -20, 20, true);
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
    addBotField(menu, i++, "Parry", &w->parry, BOTFIELD_DOUBLE, 0, 1, true);
    for (int p = 0; p < BOT_PRESET_COUNT; p++)
        menu->presetButtons[p] = createCharButton(botPresetName(p), 310.0f + p * 226.0f, 138.0f, 218.0f, 36.0f);
    CharacterDef loaded[MAX_CHARACTERS];
    int loadedCount = loadCharacters(loaded, MAX_CHARACTERS);
    menu->charCount = 0;
    for (int c = 0; c < loadedCount && menu->charCount < MAX_CHARACTERS; c++)
        if (loaded[c].characterId > 0)
            menu->chars[menu->charCount++] = loaded[c];
    menu->charButtonCount = 1 + menu->charCount;
    menu->charButtons[0] = createCharButton("None", 310.0f, 200.0f, 110.0f, 36.0f);
    for (int c = 0; c < menu->charCount; c++)
        menu->charButtons[c + 1] = createCharButton(menu->chars[c].name, 430.0f + c * 150.0f, 200.0f, 140.0f, 36.0f);
    menu->selectedChar = -1;
    for (int c = 0; c < menu->charCount; c++)
        if (menu->chars[c].characterId == gameState->botCharacterId) menu->selectedChar = c;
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
#define BOTMENU_TOP 246.0f
#define BOTMENU_ROW_H 40.0f
#define BOTMENU_COLS 2
#define BOTMENU_COL_W 560.0f
void layoutBotFields(BotMenu *menu) {
    int visible = 0;
    int cols = (menu->fieldCount + 9) / 10;
    if (cols < 1) cols = 1;
    float colW = (1160.0f - (cols - 1) * 15.0f) / cols;
    for (int i = 0; i < menu->fieldCount; i++) {
        BotField *f = &menu->fields[i];
        int col = visible / 10, row = visible % 10;
        float x = 310.0f + col * (colW + 15);
        float y = BOTMENU_TOP + row * BOTMENU_ROW_H;
        f->rect = (Rectangle){ x, y, colW, BOTMENU_ROW_H };
        f->minusRect = (Rectangle){ x + colW - 66, y + 4, 30, BOTMENU_ROW_H - 8 };
        f->plusRect = (Rectangle){ x + colW - 32, y + 4, 30, BOTMENU_ROW_H - 8 };
        visible++;
    }
}
void handleBotMenu(BotMenu *menu) {
    layoutBotFields(menu);
    Font font = menu->start->font;
    bool showStart = menu->returnMenu != createMenu;
    DrawRectangleRec((Rectangle){ 300, 60, 1170, 790 }, (Color){24, 24, 34, 255});
    DrawRectangleLinesEx((Rectangle){ 300, 60, 1170, 790 }, 2, SKYBLUE);
    DrawTextEx(font, "Bot", (Vector2){ 320, 70 }, 28, 1, SKYBLUE);
    DrawTextEx(font, "pick a personality preset, then tweak any weight - drag a slider or click a value, Enter confirms",
               (Vector2){ 320, 104 }, 14, 1, GRAY);
    DrawTextEx(font, "Preset:", (Vector2){ 310, 120 }, 14, 1, LIGHTGRAY);
    for (int p = 0; p < BOT_PRESET_COUNT; p++) {
        menu->presetButtons[p]->draw(menu->presetButtons[p]);
        menu->presetButtons[p]->highlight(menu->presetButtons[p]);
        if (p == menu->activePreset) DrawRectangleLinesEx(menu->presetButtons[p]->rect, 3, GREEN);
    }
    DrawTextEx(font, "Plays as:", (Vector2){ 310, 182 }, 14, 1, LIGHTGRAY);
    for (int c = 0; c < menu->charButtonCount; c++) {
        menu->charButtons[c]->draw(menu->charButtons[c]);
        menu->charButtons[c]->highlight(menu->charButtons[c]);
        int sel = c == 0 ? -1 : c - 1;
        if (sel == menu->selectedChar) DrawRectangleLinesEx(menu->charButtons[c]->rect, 3, GREEN);
    }
    if (!showStart)
        DrawTextEx(font, "(configure only - entered from Create menu)", (Vector2){ 320, 700 }, 15, 1, GRAY);
    char valueText[64];
    for (int i = 0; i < menu->fieldCount; i++) {
        BotField *field = &menu->fields[i];
        if (field->rect.height == 0) continue;
        Color rowColor = (i == menu->editingField) ? BLUE_TRANSPARENT : DARKGRAY_TRANSPARENT;
        if (!field->enabled) rowColor = (Color){40, 40, 48, 255};
        DrawRectangleRec(field->rect, rowColor);
        DrawRectangleLinesEx(field->rect, 1, GRAY);
        DrawTextEx(font, field->label, (Vector2){ field->rect.x + 10, field->rect.y + 8 }, 18, 1,
                   field->enabled ? LIGHTGRAY : GRAY);
        if (i == menu->editingField) {
            DrawTextEx(font, menu->editBuffer, (Vector2){ field->rect.x + 190, field->rect.y + 8 }, 18, 1, SKYBLUE);
        } else if (field->kind == BOTFIELD_BOOL) {
            Rectangle box = { field->rect.x + field->rect.width - 100, field->rect.y + 5, 26, 24 };
            DrawRectangleRec(box, DARKGRAY);
            DrawRectangleLinesEx(box, 1, WHITE);
            if (*(int *)field->target) {
                DrawLineEx((Vector2){ box.x + 4, box.y + 13 }, (Vector2){ box.x + 10, box.y + 19 }, 3, GREEN);
                DrawLineEx((Vector2){ box.x + 10, box.y + 19 }, (Vector2){ box.x + 22, box.y + 4 }, 3, GREEN);
            }
        } else if (field->kind == BOTFIELD_INT) {
            snprintf(valueText, sizeof(valueText), "%d", *(int *)field->target);
            DrawTextEx(font, valueText, (Vector2){ field->rect.x + field->rect.width - 100, field->rect.y + 8 }, 18, 1, YELLOW);
            DrawRectangleRec(field->minusRect, (Color){120, 30, 30, 255});
            DrawRectangleLinesEx(field->minusRect, 1, RED);
            DrawTextEx(font, "-", (Vector2){ field->minusRect.x + 12, field->minusRect.y + 8 }, 20, 1, RED);
            DrawRectangleRec(field->plusRect, (Color){30, 120, 30, 255});
            DrawRectangleLinesEx(field->plusRect, 1, GREEN);
            DrawTextEx(font, "+", (Vector2){ field->plusRect.x + 11, field->plusRect.y + 8 }, 20, 1, GREEN);
        } else {
            double value = field->kind == BOTFIELD_PPS_SLIDER ? *(float *)field->target : *(double *)field->target;
            float trackX = field->rect.x + 190;
            float trackW = field->rect.width - 190 - 110;
            Rectangle track = { trackX, field->rect.y + 14, trackW, 12 };
            float frac = (float)((value - field->minValue) / (field->maxValue - field->minValue));
            if (frac < 0) frac = 0;
            if (frac > 1) frac = 1;
            DrawRectangleRec(track, DARKGRAY);
            DrawRectangleRec((Rectangle){ trackX, track.y, trackW * frac, track.height }, SKYBLUE);
            DrawRectangleLinesEx(track, 1, WHITE);
            DrawLineEx((Vector2){ trackX + trackW * frac, track.y - 4 },
                       (Vector2){ trackX + trackW * frac, track.y + track.height + 4 }, 3, WHITE);
            snprintf(valueText, sizeof(valueText), "%.2f", value);
            DrawTextEx(font, valueText, (Vector2){ field->rect.x + field->rect.width - 110, field->rect.y + 10 }, 18, 1, YELLOW);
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
            float trackX = field->rect.x + 190;
            float trackW = field->rect.width - 190 - 110;
            Rectangle track = { trackX, field->rect.y, trackW, field->rect.height };
            if (CheckCollisionPointRec(mouse, track)) {
                float frac = (mouse.x - trackX) / trackW;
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
                applyBotPreset(menuState->gameState, p);
                menu->activePreset = p;
                return;
            }
        }
        for (int c = 0; c < menu->charButtonCount; c++) {
            if (menu->charButtons[c]->isMouseOnTop(menu->charButtons[c])) {
                menu->selectedChar = c == 0 ? -1 : c - 1;
                menuState->gameState->botCharacterId =
                    menu->selectedChar >= 0 ? menu->chars[menu->selectedChar].characterId : 0;
                return;
            }
        }
    }
}
MenuButtonExtend *createOnlineButton() {
    MenuButtonExtend *menuButtonExtend = malloc(sizeof(MenuButtonExtend));
    MenuButton *button = calloc(1, sizeof(MenuButton));
    button->color = ORANGE_TRANSPARENT;
    button->rect.x = 600;
    button->rect.y = 350;
    button->rect.width = 980;
    button->rect.height = 100;
    button->textPos = (Vector2) {600 + 20, 350 + 20};
    button->font = GetFontDefault();
    button->fontSize = 50;
    button->textColor = YELLOW;
    button->text = "Play Online";
    button->spacing = 5;
    button->draw = drawButton;
    button->isMouseOnTop = isMouseOnTop;
    button->highlight = highlightButton;
    menuButtonExtend->button = button;
    menuButtonExtend->extend = extendButton;
    return menuButtonExtend;
}
MenuButtonExtend *createLabeledButton(const char *text, float y) {
    MenuButtonExtend *menuButtonExtend = malloc(sizeof(MenuButtonExtend));
    MenuButton *button = calloc(1, sizeof(MenuButton));
    button->color = DARKGRAY_TRANSPARENT;
    button->rect.x = 600;
    button->rect.y = y;
    button->rect.width = 980;
    button->rect.height = 100;
    button->textPos = (Vector2) {600 + 20, y + 20};
    button->font = GetFontDefault();
    button->fontSize = 50;
    button->textColor = LIGHTGRAY;
    button->text = text;
    button->spacing = 5;
    button->draw = drawButton;
    button->isMouseOnTop = isMouseOnTop;
    button->highlight = highlightButton;
    menuButtonExtend->button = button;
    menuButtonExtend->extend = extendButton;
    return menuButtonExtend;
}
MenuButtonExtend *createSettingsButton() {
    MenuButtonExtend *menuButtonExtend = malloc(sizeof(MenuButtonExtend));
    MenuButton *button = calloc(1, sizeof(MenuButton));
    button->color = DARKGRAY_TRANSPARENT;
    button->rect.x = 600;
    button->rect.y = 500;
    button->rect.width = 980;
    button->rect.height = 100;
    button->textPos = (Vector2) {600 + 20, 500 + 20};
    button->font = GetFontDefault();
    button->fontSize = 50;
    button->textColor = LIGHTGRAY;
    button->text = "Settings";
    button->spacing = 5;
    button->draw = drawButton;
    button->isMouseOnTop = isMouseOnTop;
    button->highlight = highlightButton;
    menuButtonExtend->button = button;
    menuButtonExtend->extend = extendButton;
    return menuButtonExtend;
}
MenuButtonExtend *createSaveButton() {
    MenuButtonExtend *menuButtonExtend = malloc(sizeof(MenuButtonExtend));
    MenuButton *button = calloc(1, sizeof(MenuButton));
    button->color = BLUE_TRANSPARENT;
    button->rect.x = 560;
    button->rect.y = 700;
    button->rect.width = 340;
    button->rect.height = 60;
    button->textPos = (Vector2) {560 + 20, 700 + 18};
    button->font = GetFontDefault();
    button->fontSize = 30;
    button->textColor = SKYBLUE;
    button->text = "Save";
    button->spacing = 5;
    button->draw = drawButton;
    button->isMouseOnTop = isMouseOnTop;
    button->highlight = highlightButton;
    menuButtonExtend->button = button;
    menuButtonExtend->extend = extendButton;
    return menuButtonExtend;
}
MenuButtonExtend *createHostButton() {
    MenuButtonExtend *menuButtonExtend = malloc(sizeof(MenuButtonExtend));
    MenuButton *button = calloc(1, sizeof(MenuButton));
    button->color = DARKPURPLE_TRANSPARENT;
    button->rect.x = 600;
    button->rect.y = 350;
    button->rect.width = 980;
    button->rect.height = 100;
    button->textPos = (Vector2) {600 + 20, 350 + 20};
    button->font = GetFontDefault();
    button->fontSize = 50;
    button->textColor = PURPLE;
    button->text = "Host";
    button->spacing = 5;
    button->draw = drawButton;
    button->isMouseOnTop = isMouseOnTop;
    button->highlight = highlightButton;
    menuButtonExtend->button = button;
    menuButtonExtend->extend = extendButton;
    return menuButtonExtend;
}
MenuButtonExtend *createJoinButton() {
    MenuButtonExtend *menuButtonExtend = malloc(sizeof(MenuButtonExtend));
    MenuButton *button = calloc(1, sizeof(MenuButton));
    button->color = ORANGE_TRANSPARENT;
    button->rect.x = 600;
    button->rect.y = 500;
    button->rect.width = 980;
    button->rect.height = 100;
    button->textPos = (Vector2) {600 + 20, 500 + 20};
    button->font = GetFontDefault();
    button->fontSize = 50;
    button->textColor = YELLOW;
    button->text = "Join";
    button->spacing = 5;
    button->draw = drawButton;
    button->isMouseOnTop = isMouseOnTop;
    button->highlight = highlightButton;
    menuButtonExtend->button = button;
    menuButtonExtend->extend = extendButton;
    return menuButtonExtend;
}
MenuButtonExtend *createProfileButton() {
    MenuButtonExtend *menuButtonExtend = malloc(sizeof(MenuButtonExtend));
    MenuButton *button = calloc(1, sizeof(MenuButton));
    button->color = DARKGRAY_TRANSPARENT;
    button->rect.x = 600;
    button->rect.y = 650;
    button->rect.width = 980;
    button->rect.height = 100;
    button->textPos = (Vector2) {600 + 20, 650 + 20};
    button->font = GetFontDefault();
    button->fontSize = 50;
    button->textColor = LIGHTGRAY;
    button->text = "Profile";
    button->spacing = 5;
    button->draw = drawButton;
    button->isMouseOnTop = isMouseOnTop;
    button->highlight = highlightButton;
    menuButtonExtend->button = button;
    menuButtonExtend->extend = extendButton;
    return menuButtonExtend;
}
MenuButton *createMpCharButton(const char *text, float x, float y) {
    MenuButton *button = calloc(1, sizeof(MenuButton));
    button->color = DARKGRAY_TRANSPARENT;
    button->rect.x = x;
    button->rect.y = y;
    button->rect.width = 400;
    button->rect.height = 120;
    button->textPos = (Vector2) {x + 20, y + 30};
    button->font = GetFontDefault();
    button->fontSize = 50;
    button->textColor = LIGHTGRAY;
    button->text = text;
    button->spacing = 5;
    button->draw = drawButton;
    button->isMouseOnTop = isMouseOnTop;
    button->highlight = highlightButton;
    return button;
}
MenuButton *createReadyButton() {
    MenuButton *button = calloc(1, sizeof(MenuButton));
    button->color = MAROON_TRANSPARENT;
    button->rect.x = 600;
    button->rect.y = 700;
    button->rect.width = 400;
    button->rect.height = 80;
    button->textPos = (Vector2) {620, 720};
    button->font = GetFontDefault();
    button->fontSize = 40;
    button->textColor = RED;
    button->text = "Ready";
    button->spacing = 5;
    button->draw = drawButton;
    button->isMouseOnTop = isMouseOnTop;
    button->highlight = highlightButton;
    return button;
}
MenuButton *createStartButton() {
    MenuButton *button = calloc(1, sizeof(MenuButton));
    button->color = MAROON_TRANSPARENT;
    button->rect.x = (float) 1600/2 + 100;
    button->rect.y = (float) 900/2 + 150;
    button->rect.width = (float) 1600/2 - 200;
    button->rect.height = (float) 900/2 - 200;
    button->textPos = (Vector2) {(float) 1600/2 + 100 +20, (float) 900/2 + 150 + 20};
    button->font = GetFontDefault();
    button->fontSize = 40;
    button->textColor = RED;
    button->text = "Start";
    button->spacing = 5;
    button->draw = drawButton;
    button->isMouseOnTop = isMouseOnTop;
    button->highlight = highlightButton;
    return button;
}
void drawButton(MenuButton *button) {
    DrawRectangleRec(button->rect, button->color);
    DrawRectangleLinesEx(button->rect, 1.5, button->textColor);
    DrawTextEx(
        button->font,
        button->text,
        button->textPos,
        button->fontSize,
        button->spacing,
        button->textColor
    );
}
#define HOVER_FADE_TIME 0.25f
bool isMouseOnTop(MenuButton *button) {
    bool hovered =
        uiMouseX() > button->rect.x &&
        uiMouseX() < button->rect.x + button->rect.width &&
        uiMouseY() > button->rect.y &&
        uiMouseY() < button->rect.y + button->rect.height;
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
void highlightButton(MenuButton *button) {
    if (button->isMouseOnTop(button) && button->hoverAnim > 0.01f) {
        Color c = TRANSPARENT_WHITE;
        c.a = (unsigned char)(c.a * button->hoverAnim);
        DrawRectangleRec(button->rect, c);
    }
}
void extendButton(MenuButtonExtend *extendButton) {
    float speed = 20;
    float minX = 400;
    float maxX = 600;
    if(
        extendButton->button->isMouseOnTop(extendButton->button) &&
        extendButton->button->rect.x >= minX
    ) {
        extendButton->button->rect.x -= speed;
        extendButton->button->textPos.x -= speed;
        if(extendButton->button->rect.x < minX) {
            extendButton->button->rect.x = minX;
            extendButton->button->textPos.x = minX+20;
        }
    }
    else if(extendButton->button->rect.x <= 600) {
        extendButton->button->rect.x += speed;
        extendButton->button->textPos.x += speed;
        if(extendButton->button->rect.x > maxX) {
            extendButton->button->rect.x = maxX;
            extendButton->button->textPos.x = maxX+20;
        }
    }
}
void drawActionText(GameState *gameState) {
    if (gameState->actionText[0] == '\0') return;
    float age = gameState->actionTextAge;
    float alpha = age < 0.15f ? age / 0.15f : (age > 0.9f ? (1.2f - age) / 0.3f : 1.0f);
    if (alpha <= 0) return;
    Settings *settings = gameState->settings;
    static const Color rarityColors[4] = { WHITE, SKYBLUE, PURPLE, GOLD };
    static const float rarityScale[4] = { 1.0f, 1.1f, 1.2f, 1.35f };
    int rarity = gameState->actionTextRarity;
    if (rarity < 0 || rarity > 3) rarity = 0;
    Color color = ColorAlpha(rarity == 0 ? YELLOW : rarityColors[rarity], alpha);
    Font font = gameState->menuState->settingsMenu->smallFont;
    float scale = (1.0f + 0.6f * expf(-age * 8.0f)) * rarityScale[rarity];
    DrawTextEx(font, gameState->actionText,
        (Vector2){ settings->StartX - 260 - 15 * (scale - 1.0f), settings->StartY + 160 - 15 * (scale - 1.0f) },
        30 * scale, 1, color);
}
float textWidthUpper(const char *s, float fontSize) {
    return s ? 0.65f * fontSize * (float)strlen(s) : 0.0f;
}
Rectangle endPopupPanel(Settings *s, const char *title, const char *sub) {
    float w = fmaxf(textWidthUpper(title, 40.0f), textWidthUpper(sub, 18.0f)) + 90.0f;
    if (w < 380.0f) w = 380.0f;
    float x = s->StartX - 40;
    if (x + w > s->ScreenWidth) x = s->ScreenWidth - w;
    if (x < 0) x = 0;
    return (Rectangle){ x, s->StartY + 200, w, 150 };
}
static void drawEndPopup(GameState *gameState, const char *title, Color titleColor) {
    Settings *settings = gameState->settings;
    const char *sub = "click anywhere or press Enter to restart";
    Rectangle panel = endPopupPanel(settings, title, sub);
    Font font = gameState->menuState->settingsMenu->smallFont;
    DrawRectangleRec(panel, (Color){ 10, 10, 16, 235 });
    DrawRectangleLinesEx(panel, 3, titleColor);
    DrawTextEx(font, title,
        (Vector2){ panel.x + (panel.width - textWidthUpper(title, 40.0f)) / 2, panel.y + 24 },
        40, 1, titleColor);
    DrawTextEx(font, sub,
        (Vector2){ panel.x + (panel.width - textWidthUpper(sub, 18.0f)) / 2, panel.y + 88 },
        18, 1, WHITE);
}
void drawDeathPopup(GameState *gameState) { drawEndPopup(gameState, "GAME OVER", RED); }
void drawWinPopup(GameState *gameState)   { drawEndPopup(gameState, "YOU WIN!", GREEN); }
void promptBindingListen(MenuState *menuState) {
    if(!menuState->listeningForBind) return;
    Rectangle rec = {(float)1600/2 - 150, (float)900/2 - 150, 300, 200};
    DrawRectangleRec(rec, (Color){0, 60, 140, 255});
    DrawRectangleLinesEx(rec, 1.5, SKYBLUE);
    DrawText("Enter a key...", 1600/2 - 150 + 20, 900/2 - 150 + 10, 40, SKYBLUE);
    int key = uiKeyPressedAny();
    if(key == KEY_ESCAPE) menuState->listeningForBind = false;
    if(key != 0) {
        *menuState->bindTarget = key;
        menuState->listeningForBind = false;
    }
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
    Rectangle rec = {(float)1600/2 - 300, (float)900/2 - 150, 600, 200};
    DrawRectangleRec(rec, DARKPURPLE_TRANSPARENT);
    DrawRectangleLinesEx(rec, 1.5, PURPLE);
    char hostname[128];
    char hostnameString[160];
    char hostIp[20];
#ifdef WEB_BUILD
    snprintf(hostnameString, sizeof(hostnameString), "Lobby code: %s", menuState->gameState->networkState->lobbyCode);
    hostIp[0] = '\0';
#else
    gethostname(hostname, sizeof(hostname));
    hostname[sizeof(hostname) - 1] = '\0';
    snprintf(hostnameString, sizeof(hostnameString), "Hosting at: %s", hostname);
    ENetAddress addr;
    enet_address_set_host(&addr, hostname);
    enet_address_get_host_ip(&addr, hostIp, 20);
#endif
    DrawText(hostnameString, 1600/2 - 300 + 20, 900/2 - 150 + 10, 40, PURPLE);
    DrawText(hostIp, 1600/2 - 300 + 20, 900/2 - 100 + 10, 40, PURPLE);
#ifdef WEB_BUILD
    Rectangle icon = lobbyCodeCopyRect(menuState);
    Vector2 mouse = GetMousePosition();
    bool hover = CheckCollisionPointRec(mouse, icon);
    DrawRectangleRec(icon, hover ? (Color){ 96, 64, 150, 255 } : (Color){ 56, 38, 96, 255 });
    DrawRectangleLinesEx(icon, 2, PURPLE);
    float cx = icon.x + icon.width / 2, cy = icon.y + icon.height / 2;
    DrawRectangleLinesEx((Rectangle){ cx - 13, cy - 8, 26, 22 }, 2, WHITE);
    DrawRectangleRec((Rectangle){ cx - 6, cy - 13, 12, 8 }, WHITE);
    DrawLineEx((Vector2){ cx - 7, cy - 1 }, (Vector2){ cx + 7, cy - 1 }, 2, (Color){ 56, 38, 96, 255 });
    DrawLineEx((Vector2){ cx - 7, cy + 5 }, (Vector2){ cx + 3, cy + 5 }, 2, (Color){ 56, 38, 96, 255 });
    if (uiMousePressed() && hover) {
        SetClipboardText(menuState->gameState->networkState->lobbyCode);
        menuState->copiedAt = GetTime();
        dbgLog("lobby code copied: %s", menuState->gameState->networkState->lobbyCode);
    }
    if (GetTime() - menuState->copiedAt < 1.5)
        DrawText("copied!", (int)(icon.x + icon.width / 2 - 34), (int)(icon.y + icon.height + 6), 20, GREEN);
#endif
    if (uiKeyPressed(KEY_ESCAPE)) menuState->promptHost = false;
}
void promptJoin(MenuState *menuState) {
    if(!menuState->promptJoin) return;
    Rectangle rec = {(float)1600/2 - 300, (float)900/2 - 150, 600, 200};
    DrawRectangleRec(rec, ORANGE_TRANSPARENT);
    DrawRectangleLinesEx(rec, 1.5, YELLOW);
#ifdef WEB_BUILD
    DrawText("Enter lobby code: ", 1600/2 - 300 + 20, 900/2 - 150 + 10, 40, YELLOW);
#else
    DrawText("Enter Host IP: ", 1600/2 - 300 + 20, 900/2 - 150 + 10, 40, YELLOW);
#endif
    DrawText(menuState->joinIpBuffer, 1600/2 - 300 + 20, 900/2 - 150 + 60, 40, YELLOW);
    int ch = uiCharPressed();
    while (ch > 0) {
#ifdef WEB_BUILD
        bool valid = (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9');
        if (valid && menuState->joinIpLength < 4) {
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
    if (uiKeyPressed(KEY_ENTER) && menuState->joinIpLength == 4) {
#else
    if (uiKeyPressed(KEY_ENTER) && menuState->joinIpLength > 0) {
#endif
        NetworkState *network = menuState->gameState->networkState;
        createClient(network, menuState->joinIpBuffer);
        menuState->promptJoin = false;
        menuState->whichMenu = lobbyMenu;
        AccountState *account = menuState->gameState->account;
        snprintf(network->clientUsername, 25, "%s",
                 account->profile.username[0] ? account->profile.username : "player");
    }
    if(uiKeyPressed(KEY_ESCAPE)) menuState->promptJoin = false;
}
void drawLobby(MenuState *menu) {
    Rectangle recHost = {100, 150, (float) 1600/2 - 200, (float) 900/2 - 200};
    Rectangle recClient = {(float) 1600/2 + 100, 150, (float) 1600/2 - 200, (float) 900/2 - 200};
    Rectangle recChat = {100, (float) 900/2 + 150, (float) 1600/2 - 100, (float) 900/2 - 200};
    DrawRectangleRec(recHost, BLUE_TRANSPARENT);
    DrawRectangleLinesEx(recHost, 1.5, SKYBLUE);
    DrawRectangleRec(recClient, ORANGE_TRANSPARENT);
    DrawRectangleLinesEx(recClient, 1.5, YELLOW);
    DrawRectangleRec(recChat, DARKGRAY_TRANSPARENT);
    DrawRectangleLinesEx(recChat, 1.5, GRAY);
    NetworkState *network = menu->gameState->networkState;
    const char *hostName = network->hostUsername[0] ? network->hostUsername : "host";
    const char *clientName = (network->peerConnected && network->clientUsername[0]) ? network->clientUsername : "(open slot)";
    DrawText(hostName, 100+20, 150+10, 30, SKYBLUE);
    DrawText(clientName, (float) 1600/2 + 100+20, 150+10, 30, YELLOW);
}

