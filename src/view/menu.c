#include "raylib.h"
#include "view/menu.h"
#include "view/colors.h"
#include <stdlib.h>
#include <ctype.h>
#include <stdio.h>
#include <time.h>
#include "shared/definitions.h"
#include "shared/settings.h"
//#include <netdb.h>
#include "net/network.h"
#include "model/gameState.h"
#include "model/tetrisLogic.h"
#include "model/minos.h"
#include "model/bot.h"
#include "view/preview.h"
#include "view/hold.h"


MenuState *createMenuState(GameState *gameState) {
    MenuState *menuState = malloc(sizeof(MenuState));
    menuState->running = true;
    menuState->whichMenu = mainMenu;
    menuState->gameState = gameState;
    menuState->settings = gameState->settings;
    menuState->listeningForBind = false;
    menuState->promptHost = false;
    menuState->promptJoin = false;
    menuState->bindTarget = NULL;
    menuState->joinIpBuffer[0] = '\0';
    menuState->joinIpLength = 0;
    menuState->getUser = false;
    menuState->isHosting = false;

    menuState->mainMenu = createMainMenu();
    menuState->soloMenu = createSoloMenu();
    menuState->botMenu = createBotMenu(gameState);
    menuState->onlineMenu = createOnlineMenu();
    menuState->lobbyMenu = createLobbyMenu();
    menuState->settingsMenu = createSettingsMenu(menuState->settings);
    menuState->gamingMenu = createGamingMenu();
    menuState->multiplayerMenu = createMultiplayerMenu();

    menuState->handle = handleMenus;
    return menuState;
}

MainMenu *createMainMenu() {
    MainMenu *menu = malloc(sizeof(MainMenu));

    menu->exit = createExitButton();
    menu->solo = createSoloButton();
    menu->online = createOnlineButton();
    menu->settings = createSettingsButton();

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
    
    menu->username[0] = '\0';
    menu->userLen = 0;

    menu->handle = handleOnlineMenu;
    return menu;
}

LobbyMenu *createLobbyMenu() {
    LobbyMenu *menu = malloc(sizeof(LobbyMenu));

    menu->exit = createExitButton();
    menu->start =createStartButton();

    menu->handle = handleLobbyMenu;
    return menu;
}

static void addField(SettingsMenu *menu, int index, const char *section, const char *label, SettingType type, void *target, float minValue, float maxValue) {
    SettingField *field = &menu->fields[index];
    field->label = label;
    field->section = section;
    field->type = type;
    field->target = target;
    field->minValue = minValue;
    field->maxValue = maxValue;
}

SettingsMenu *createSettingsMenu(Settings *settings) {
    SettingsMenu *menu = malloc(sizeof(SettingsMenu));

    menu->exit = createExitButton();
    menu->save = createSaveButton();

    menu->settings = settings;
    menu->fieldCount = 26;
    menu->fields = malloc(sizeof(SettingField) * menu->fieldCount);
    menu->editingField = -1;
    menu->editBuffer[0] = '\0';
    menu->scroll = 0;
    menu->colorPickerOpen = false;
    menu->colorField = -1;
    menu->panelRect = (Rectangle){480, 120, 640, 560};
    menu->planeRect = (Rectangle){510, 190, 300, 300};
    menu->sliderRect = (Rectangle){510, 520, 300, 24};

    menu->smallFont = GetFontDefault();
    menu->customFontLoaded = false;

    int i = 0;
    addField(menu, i++, "Display", "Resolution", SETTING_RESOLUTION, NULL, 0, 0);
    addField(menu, i++, "Display", "FrameRate", SETTING_INT, &settings->FrameRate, 10, 240);
    addField(menu, i++, "Board", "StartX", SETTING_INT, &settings->StartX, 0, 2000);
    addField(menu, i++, "Board", "StartY", SETTING_INT, &settings->StartY, 0, 2000);
    addField(menu, i++, "Board", "OpponentStartX", SETTING_INT, &settings->OpponentStartX, 0, 2000);
    addField(menu, i++, "Board", "GridWidth", SETTING_INT, &settings->GridWidth, 4, 40);
    addField(menu, i++, "Board", "GridHeight", SETTING_INT, &settings->GridHeight, 4, 40);
    addField(menu, i++, "Board", "BlockSize", SETTING_INT, &settings->BlockSize, 5, 100);
    addField(menu, i++, "Board", "OutlineThickness", SETTING_SLIDER, &settings->OutlineThickness, 0, 10);
    addField(menu, i++, "Board", "BoardlineThickness", SETTING_SLIDER, &settings->BoardlineThickness, 0, 10);
    addField(menu, i++, "Colors", "BoardColor", SETTING_COLOR, &settings->BoardColor, 0, 0);
    addField(menu, i++, "Colors", "TopRowsColor", SETTING_COLOR, &settings->TopRowsColor, 0, 0);
    addField(menu, i++, "Colors", "OutlineColor", SETTING_COLOR, &settings->OutlineColor, 0, 0);
    addField(menu, i++, "Colors", "BoardEdgeColor", SETTING_COLOR, &settings->BoardEdgeColor, 0, 0);
    addField(menu, i++, "Colors", "GarbageColor", SETTING_COLOR, &settings->GarbageColor, 0, 0);
    addField(menu, i++, "Gameplay", "GhostMinoAlpha", SETTING_SLIDER, &settings->GhostMinoAlpha, 0, 1);
    addField(menu, i++, "Gameplay", "Das", SETTING_SLIDER, &settings->Das, 0, 1);
    addField(menu, i++, "Gameplay", "LLM Bot", SETTING_INT, &settings->BotEnabled, 0, 1);
    addField(menu, i++, "Controls", "HardDrop", SETTING_KEY, &settings->HardDrop, 0, 0);
    addField(menu, i++, "Controls", "SoftDrop", SETTING_KEY, &settings->SoftDrop, 0, 0);
    addField(menu, i++, "Controls", "MoveLeft", SETTING_KEY, &settings->MoveLeft, 0, 0);
    addField(menu, i++, "Controls", "MoveRight", SETTING_KEY, &settings->MoveRight, 0, 0);
    addField(menu, i++, "Controls", "RotateLeft", SETTING_KEY, &settings->RotateLeft, 0, 0);
    addField(menu, i++, "Controls", "RotateRight", SETTING_KEY, &settings->RotateRight, 0, 0);
    addField(menu, i++, "Controls", "Rotate180", SETTING_KEY, &settings->Rotate180, 0, 0);
    addField(menu, i++, "Controls", "Hold", SETTING_KEY, &settings->Hold, 0, 0);

    menu->handle = handleSettingsMenu;
    return menu;
}

GamingMenu *createGamingMenu() {
    GamingMenu *menu = malloc(sizeof(GamingMenu));

    menu->exit = createExitButton();

    menu->handle = handleGamingMenu;
    return menu;
}

MultiplayerMenu *createMultiplayerMenu() {
    MultiplayerMenu *menu = malloc(sizeof(MultiplayerMenu));

    menu->exit = createExitButton();

    menu->handle = handleMultiplayerMenu;
    return menu;
}

void freeMenuState(MenuState *menuState) {
    freeMainMenu(menuState->mainMenu);
    freeSoloMenu(menuState->soloMenu);
    freeBotMenu(menuState->botMenu);
    freeOnlineMenu(menuState->onlineMenu);
    freeSettingsMenu(menuState->settingsMenu);
    freeGamingMenu(menuState->gamingMenu);
    freeMultiplayerMenu(menuState->multiplayerMenu);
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

void freeBotMenu(BotMenu *menu) {
    free(menu->exit);
    free(menu->start);
    free(menu->fields);
    free(menu);
}

void freeOnlineMenu(OnlineMenu *menu) {
    free(menu->exit);
    free(menu->host->button);
    free(menu->host);
    free(menu->join->button);
    free(menu->join);
    free(menu);
}

void freeLobbyMenu(LobbyMenu *menu) {
    free(menu->exit);
    free(menu->start);
    free(menu);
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
            if(IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
                if(mMenu->exit->isMouseOnTop(mMenu->exit)) 
                    menuState->running = false;
                if(mMenu->solo->button->isMouseOnTop(mMenu->solo->button)) {
                    menuState->whichMenu = soloMenu;
                }

                if(mMenu->online->button->isMouseOnTop(mMenu->online->button)) {
                    menuState->whichMenu = onlineMenu;
                    menuState->getUser = true;
                }
                if(mMenu->settings->button->isMouseOnTop(mMenu->settings->button)) 
                    menuState->whichMenu = settingsMenu;
            }
            break;
        case soloMenu:
            handleSoloMenu(sSoloMenu);
            if(IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
                if(sSoloMenu->exit->isMouseOnTop(sSoloMenu->exit))
                    menuState->whichMenu = mainMenu;
                if(sSoloMenu->justMe->button->isMouseOnTop(sSoloMenu->justMe->button))
                    startSoloGame(menuState, 0);
                if(sSoloMenu->vsBot->button->isMouseOnTop(sSoloMenu->vsBot->button))
                    menuState->whichMenu = botMenu;
            }
            break;
        case botMenu: {
            BotMenu *bMenu = menuState->botMenu;
            handleBotMenu(bMenu);
            if(IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
                if(bMenu->exit->isMouseOnTop(bMenu->exit)) {
                    menuState->whichMenu = soloMenu;
                    break;
                }
                if(bMenu->start->isMouseOnTop(bMenu->start))
                    startSoloGame(menuState, 2);
            }
            handleBotMenuInput(menuState);
            break;
        }
        case onlineMenu:
            handleOnlineMenu(oMenu);
            promptJoin(menuState);
            getUsername(menuState);
            if(IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
                if(oMenu->exit->isMouseOnTop(oMenu->exit)) 
                    menuState->whichMenu = mainMenu;
                if(oMenu->host->button->isMouseOnTop(oMenu->host->button)) {
                    menuState->promptHost = true;
                    menuState->isHosting = true;
                    menuState->whichMenu = lobbyMenu;
                    createHost(menuState->gameState->networkState);
                }
                if(oMenu->join->button->isMouseOnTop(oMenu->join->button)) {
                    menuState->promptJoin = true;
                    menuState->isHosting = false;
                }
            }
            break;
        case lobbyMenu:
            handleLobbyMenu(menuState);
            drawLobby(menuState);
            promptHost(menuState);
            if(IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
                if(lMenu->exit->isMouseOnTop(lMenu->exit)) 
                    menuState->whichMenu = onlineMenu;
            }
            if(IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
                if(lMenu->start->isMouseOnTop(lMenu->start) && menuState->isHosting)
                    sendStart(menuState->gameState);
            }
            break;
        case settingsMenu:
            handleSettingsMenu(sMenu);
            promptBindingListen(menuState);
            if(IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
                if(sMenu->exit->isMouseOnTop(sMenu->exit)) {
                    menuState->whichMenu = mainMenu;
                    break;
                }
                if(sMenu->save->button->isMouseOnTop(sMenu->save->button)) {
                    saveSettings(menuState->settings, "data/settings.txt");
                    loadSettings(menuState->settings, "data/settings.txt");
                    break;
                }
            }
            handleSettingsMenuInput(menuState);
            break;
        case gamingMenu:
            handleGamingMenu(gMenu);
            if(IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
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
            if(IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
                if(muMenu->exit->isMouseOnTop(muMenu->exit))
                    menuState->whichMenu = lobbyMenu;
            }
            break;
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

static const char *keyDisplayName(int key) {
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
        default: return GetKeyName(key);
    }
}

#define SETTINGS_LIST_TOP 170.0f
#define SETTINGS_LIST_BOTTOM 680.0f
#define SETTINGS_ROW_H 34.0f
#define SETTINGS_HEADER_H 42.0f

float layoutFields(SettingsMenu *menu) {
    float y = SETTINGS_LIST_TOP - menu->scroll;
    const char *lastSection = NULL;
    for (int i = 0; i < menu->fieldCount; i++) {
        SettingField *field = &menu->fields[i];
        if (field->section != lastSection) {
            y += SETTINGS_HEADER_H;
            lastSection = field->section;
        }
        field->rect.x = 80;
        field->rect.y = y;
        field->rect.width = 1460;
        field->rect.height = SETTINGS_ROW_H;
        y += SETTINGS_ROW_H;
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
    DrawText("Color picker (R-G plane, B slider)", 510, 150, 20, SKYBLUE);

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

    DrawText("B", 510, 495, 20, LIGHTGRAY);
    DrawRectangleRec(menu->sliderRect, (Color){ color->b, color->b, color->b, 255 });
    DrawRectangleGradientH((int)menu->sliderRect.x, (int)menu->sliderRect.y, (int)menu->sliderRect.width, (int)menu->sliderRect.height, BLACK, BLUE);
    DrawRectangleLinesEx(menu->sliderRect, 2, WHITE);
    float sliderMarker = menu->sliderRect.x + color->b / 255.0f * menu->sliderRect.width;
    DrawLineEx((Vector2){ sliderMarker, menu->sliderRect.y - 4 }, (Vector2){ sliderMarker, menu->sliderRect.y + menu->sliderRect.height + 4 }, 3, WHITE);

    DrawRectangleRec((Rectangle){ 850, 190, 120, 120 }, *color);
    DrawRectangleLinesEx((Rectangle){ 850, 190, 120, 120 }, 2, WHITE);
    char rgbText[48];
    snprintf(rgbText, sizeof(rgbText), "R%d G%d B%d A%d", color->r, color->g, color->b, color->a);
    DrawText(rgbText, 850, 320, 18, LIGHTGRAY);
    DrawText("Enter/Esc or click outside to close", 510, 570, 18, GRAY);
}

void handleSettingsMenu(SettingsMenu *menu) {
    layoutFields(menu);

    DrawRectangleRec((Rectangle){70, SETTINGS_LIST_TOP - 6, 1480, SETTINGS_LIST_BOTTOM - SETTINGS_LIST_TOP + 12}, (Color){24, 24, 34, 255});
    DrawRectangleLinesEx((Rectangle){70, SETTINGS_LIST_TOP - 6, 1480, SETTINGS_LIST_BOTTOM - SETTINGS_LIST_TOP + 12}, 2, menu->settings->BoardEdgeColor);

    BeginScissorMode(70, (int)SETTINGS_LIST_TOP, 1480, (int)(SETTINGS_LIST_BOTTOM - SETTINGS_LIST_TOP));

    char valueText[64];
    const char *lastSection = NULL;
    for (int i = 0; i < menu->fieldCount; i++) {
        SettingField *field = &menu->fields[i];
        if (field->section != lastSection) {
            float headerY = field->rect.y - SETTINGS_HEADER_H;
            DrawTextEx(menu->smallFont, field->section, (Vector2){80, headerY + 10}, 26, 1, SKYBLUE);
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
            snprintf(valueText, sizeof(valueText), "%.4f", value);
            DrawTextEx(menu->smallFont, valueText, (Vector2){field->rect.x + field->rect.width - 120, field->rect.y + 8}, 18, 1, YELLOW);
        } else if (field->type == SETTING_FLOAT) {
            snprintf(valueText, sizeof(valueText), "%.4f", *(float *)field->target);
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
    DrawTextEx(menu->smallFont, title, (Vector2){800 - titleSize.x / 2, 30}, 40, 1, DARKGRAY);
    DrawTextEx(menu->smallFont, hint, (Vector2){800 - hintSize.x / 2, 82}, 15, 1, GRAY);

    menu->exit->draw(menu->exit);
    menu->exit->highlight(menu->exit);

    menu->save->button->draw(menu->save->button);
    menu->save->button->highlight(menu->save->button);
    menu->save->extend(menu->save);

    if (menu->colorPickerOpen && menu->colorField >= 0) {
        drawColorPicker(menu);
    }
}

static void handleColorPickerInput(SettingsMenu *menu) {
    SettingField *field = &menu->fields[menu->colorField];
    Color *color = (Color *)field->target;
    Vector2 mouse = { (float)GetMouseX(), (float)GetMouseY() };

    if (IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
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
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && !CheckCollisionPointRec(mouse, menu->panelRect)) {
        menu->colorPickerOpen = false;
        menu->colorField = -1;
    }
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
        if (IsKeyPressed(KEY_BACKSPACE) && len > 0) {
            sMenu->editBuffer[--len] = '\0';
        }
        if (IsKeyPressed(KEY_ENTER)) {
            float value = (float)atof(sMenu->editBuffer);
            if (value < field->minValue) value = field->minValue;
            if (value > field->maxValue) value = field->maxValue;
            if (field->type == SETTING_FLOAT || field->type == SETTING_SLIDER) *(float *)field->target = value;
            else *(int *)field->target = (int)value;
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

    Vector2 mouse = { (float)GetMouseX(), (float)GetMouseY() };

    if (IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
        for (int i = 0; i < sMenu->fieldCount; i++) {
            SettingField *field = &sMenu->fields[i];
            if (field->type != SETTING_SLIDER) continue;
            if (field->rect.y + field->rect.height < SETTINGS_LIST_TOP || field->rect.y > SETTINGS_LIST_BOTTOM) continue;
            float trackX = field->rect.x + 430;
            float trackW = field->rect.width - 560;
            Rectangle track = { trackX, field->rect.y, trackW, field->rect.height };
            if (CheckCollisionPointRec(mouse, track)) {
                float frac = (mouse.x - trackX) / trackW;
                if (frac < 0) frac = 0;
                if (frac > 1) frac = 1;
                *(float *)field->target = field->minValue + frac * (field->maxValue - field->minValue);
                return;
            }
        }
    }

    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        for (int i = 0; i < sMenu->fieldCount; i++) {
            SettingField *field = &sMenu->fields[i];
            if (field->rect.y + field->rect.height < SETTINGS_LIST_TOP || field->rect.y > SETTINGS_LIST_BOTTOM) continue;
            if (CheckCollisionPointRec(mouse, field->rect)) {
                if (field->type == SETTING_RESOLUTION) {
                    for (int k = 0; k < 4; k++) {
                        Rectangle btn = { field->rect.x + 430 + k * 220, field->rect.y, 200, field->rect.height };
                        if (CheckCollisionPointRec(mouse, btn)) {
                            menuState->settings->ScreenWidth = RESOLUTIONS[k][0];
                            menuState->settings->ScreenHeight = RESOLUTIONS[k][1];
                            SetWindowSize(RESOLUTIONS[k][0], RESOLUTIONS[k][1]);
                        }
                    }
                } else if (field->type == SETTING_KEY) {
                    menuState->listeningForBind = true;
                    menuState->bindTarget = (int *)field->target;
                } else if (field->type == SETTING_COLOR) {
                    sMenu->colorPickerOpen = true;
                    sMenu->colorField = i;
                } else {
                    if (field->type == SETTING_FLOAT || field->type == SETTING_SLIDER)
                        snprintf(sMenu->editBuffer, sizeof(sMenu->editBuffer), "%.4f", *(float *)field->target);
                    else
                        snprintf(sMenu->editBuffer, sizeof(sMenu->editBuffer), "%d", *(int *)field->target);
                    sMenu->editingField = i;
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
    MenuButton *button = malloc(sizeof(MenuButton));
    button->color = MAROON_TRANSPARENT;
    button->rect.x = 0;
    button->rect.y = 50;
    button->rect.width = 150;
    button->rect.height = 50;
    button->textPos = (Vector2) {0+20, 45 + 20};
    button->font = GetFontDefault(); // Use a custom font later, smth like roboto or smth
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
    MenuButton *button = malloc(sizeof(MenuButton));

    button->color = DARKPURPLE_TRANSPARENT;
    button->rect.x = 600;
    button->rect.y = 200;
    button->rect.width = 1300;
    button->rect.height = 100;
    button->textPos = (Vector2) {600 + 20, 200 + 20};
    button->font = GetFontDefault(); // Use a custom font later, smth like roboto or smth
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
    MenuButton *button = malloc(sizeof(MenuButton));

    button->color = DARKPURPLE_TRANSPARENT;
    button->rect.x = 600;
    button->rect.y = 300;
    button->rect.width = 1300;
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
    MenuButton *button = malloc(sizeof(MenuButton));

    button->color = DARKGRAY_TRANSPARENT;
    button->rect.x = 600;
    button->rect.y = 600;
    button->rect.width = 1300;
    button->rect.height = 100;
    button->textPos = (Vector2) {600 + 20, 600 + 20};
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
    menu->start->rect = (Rectangle){ 1000, 715, 180, 55 };
    menu->start->textPos = (Vector2){ 1035, 730 };
    menu->start->fontSize = 24;
    menu->fieldCount = 13;
    menu->fields = malloc(sizeof(BotField) * menu->fieldCount);
    menu->editingField = -1;
    menu->editBuffer[0] = '\0';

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
    addBotField(menu, i++, "Combo focus (locked)", &w->combo, BOTFIELD_DOUBLE, 0, 0, false);
    addBotField(menu, i++, "Lookahead (pieces)", &w->lookahead, BOTFIELD_INT, 0, 10, true);
    addBotField(menu, i++, "Bot speed (PPS)", &w->pps, BOTFIELD_PPS_SLIDER, 0.1, 10, true);

    menu->handle = handleBotMenu;
    return menu;
}

#define BOTMENU_TOP 190.0f
#define BOTMENU_ROW_H 40.0f

void layoutBotFields(BotMenu *menu) {
    float y = BOTMENU_TOP;
    for (int i = 0; i < menu->fieldCount; i++) {
        BotField *f = &menu->fields[i];
        f->rect = (Rectangle){ 400, y, 800, BOTMENU_ROW_H };
        f->minusRect = (Rectangle){ 730, y + 5, 34, BOTMENU_ROW_H - 10 };
        f->plusRect = (Rectangle){ 774, y + 5, 34, BOTMENU_ROW_H - 10 };
        y += BOTMENU_ROW_H;
    }
}

void handleBotMenu(BotMenu *menu) {
    layoutBotFields(menu);
    Font font = menu->start->font;

    DrawRectangleRec((Rectangle){ 380, 100, 840, 700 }, (Color){24, 24, 34, 255});
    DrawRectangleLinesEx((Rectangle){ 380, 100, 840, 700 }, 2, SKYBLUE);
    DrawTextEx(font, "Bot settings", (Vector2){ 600, 112 }, 30, 1, SKYBLUE);
    DrawTextEx(font, "drag a slider or click a value to type it, Enter confirms",
               (Vector2){ 400, 158 }, 15, 1, GRAY);

    char valueText[64];
    for (int i = 0; i < menu->fieldCount; i++) {
        BotField *field = &menu->fields[i];
        Color rowColor = (i == menu->editingField) ? BLUE_TRANSPARENT : DARKGRAY_TRANSPARENT;
        if (!field->enabled) rowColor = (Color){40, 40, 48, 255};
        DrawRectangleRec(field->rect, rowColor);
        DrawRectangleLinesEx(field->rect, 1, GRAY);
        DrawTextEx(font, field->label, (Vector2){ field->rect.x + 10, field->rect.y + 8 }, 18, 1,
                   field->enabled ? LIGHTGRAY : GRAY);

        if (i == menu->editingField) {
            DrawTextEx(font, menu->editBuffer, (Vector2){ field->rect.x + 330, field->rect.y + 10 }, 18, 1, SKYBLUE);
        } else if (field->kind == BOTFIELD_INT) {
            snprintf(valueText, sizeof(valueText), "%d", *(int *)field->target);
            DrawTextEx(font, valueText, (Vector2){ field->rect.x + 690, field->rect.y + 10 }, 20, 1, YELLOW);
            DrawRectangleRec(field->minusRect, (Color){120, 30, 30, 255});
            DrawRectangleLinesEx(field->minusRect, 1, RED);
            DrawTextEx(font, "-", (Vector2){ field->minusRect.x + 12, field->minusRect.y + 8 }, 20, 1, RED);
            DrawRectangleRec(field->plusRect, (Color){30, 120, 30, 255});
            DrawRectangleLinesEx(field->plusRect, 1, GREEN);
            DrawTextEx(font, "+", (Vector2){ field->plusRect.x + 11, field->plusRect.y + 8 }, 20, 1, GREEN);
        } else {
            double value = field->kind == BOTFIELD_PPS_SLIDER ? *(float *)field->target : *(double *)field->target;
            float trackX = field->rect.x + 330;
            float trackW = field->rect.width - 330 - 120;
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
    menu->start->draw(menu->start);
    menu->start->highlight(menu->start);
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
        if (IsKeyPressed(KEY_BACKSPACE) && len > 0) menu->editBuffer[--len] = '\0';
        if (IsKeyPressed(KEY_ENTER)) {
            double value = atof(menu->editBuffer);
            if (value < field->minValue) value = field->minValue;
            if (value > field->maxValue) value = field->maxValue;
            if (field->kind == BOTFIELD_INT) *(int *)field->target = (int)value;
            else if (field->kind == BOTFIELD_PPS_SLIDER) *(float *)field->target = (float)value;
            else *(double *)field->target = value;
            menu->editingField = -1;
        }
        if (IsKeyPressed(KEY_ESCAPE)) menu->editingField = -1;
        return;
    }

    layoutBotFields(menu);
    Vector2 mouse = { (float)GetMouseX(), (float)GetMouseY() };

    if (IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
        for (int i = 0; i < menu->fieldCount; i++) {
            BotField *field = &menu->fields[i];
            if (field->kind == BOTFIELD_INT || !field->enabled) continue;
            float trackX = field->rect.x + 330;
            float trackW = field->rect.width - 330 - 120;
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

    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        for (int i = 0; i < menu->fieldCount; i++) {
            BotField *field = &menu->fields[i];
            if (!field->enabled) continue;
            if (CheckCollisionPointRec(mouse, field->rect)) {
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
                return;
            }
        }
    }
}

MenuButtonExtend *createOnlineButton() {
    MenuButtonExtend *menuButtonExtend = malloc(sizeof(MenuButtonExtend));
    MenuButton *button = malloc(sizeof(MenuButton));

    button->color = ORANGE_TRANSPARENT;
    button->rect.x = 600;
    button->rect.y = 350;
    button->rect.width = 1300;
    button->rect.height = 100;
    button->textPos = (Vector2) {600 + 20, 350 + 20};
    button->font = GetFontDefault(); // Use a custom font later, smth like roboto or smth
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

MenuButtonExtend *createSettingsButton() {
    MenuButtonExtend *menuButtonExtend = malloc(sizeof(MenuButtonExtend));
    MenuButton *button = malloc(sizeof(MenuButton));

    button->color = DARKGRAY_TRANSPARENT;
    button->rect.x = 600;
    button->rect.y = 500;
    button->rect.width = 1300;
    button->rect.height = 100;
    button->textPos = (Vector2) {600 + 20, 500 + 20};
    button->font = GetFontDefault(); // Use a custom font later, smth like roboto or smth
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
    MenuButton *button = malloc(sizeof(MenuButton));

    button->color = BLUE_TRANSPARENT;
    button->rect.x = 160;
    button->rect.y = 50;
    button->rect.width = 150;
    button->rect.height = 50;
    button->textPos = (Vector2) {160 + 20, 50 + 15};
    button->font = GetFontDefault(); // Use a custom font later, smth like roboto or smth
    button->fontSize = 20;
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
    MenuButton *button = malloc(sizeof(MenuButton));

    button->color = DARKPURPLE_TRANSPARENT;
    button->rect.x = 600;
    button->rect.y = 350;
    button->rect.width = 1300;
    button->rect.height = 100;
    button->textPos = (Vector2) {600 + 20, 350 + 20};
    button->font = GetFontDefault(); // Use a custom font later, smth like roboto or smth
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
    MenuButton *button = malloc(sizeof(MenuButton));

    button->color = ORANGE_TRANSPARENT;
    button->rect.x = 600;
    button->rect.y = 500;
    button->rect.width = 1300;
    button->rect.height = 100;
    button->textPos = (Vector2) {600 + 20, 500 + 20};
    button->font = GetFontDefault(); // Use a custom font later, smth like roboto or smth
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

MenuButton *createStartButton() {
    MenuButton *button = malloc(sizeof(MenuButton));
    button->color = MAROON_TRANSPARENT;
    button->rect.x = (float) 1600/2 + 100;
    button->rect.y = (float) 900/2 + 150;
    button->rect.width = (float) 1600/2 - 200;
    button->rect.height = (float) 900/2 - 200;
    button->textPos = (Vector2) {(float) 1600/2 + 100 +20, (float) 900/2 + 150 + 20};
    button->font = GetFontDefault(); // Use a custom font later, smth like roboto or smth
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

bool isMouseOnTop(MenuButton *button) {
    if(
        GetMouseX() > button->rect.x &&
        GetMouseX() < button->rect.x + button->rect.width &&
        GetMouseY() > button->rect.y &&
        GetMouseY() < button->rect.y + button->rect.height
    ) return true;
    return false;
}

void highlightButton(MenuButton *button) {
    if(button->isMouseOnTop(button)) DrawRectangleRec(button->rect, TRANSPARENT_WHITE);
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
    Color color = ColorAlpha(YELLOW, alpha);
    Font font = gameState->menuState->settingsMenu->smallFont;
    DrawTextEx(font, gameState->actionText,
        (Vector2){ settings->StartX - 260, settings->StartY + 160 }, 30, 1, color);
}

void drawDeathPopup(GameState *gameState) {
    Settings *settings = gameState->settings;
    Rectangle panel = { settings->StartX - 40, settings->StartY + 200, 380, 160 };
    DrawRectangleRec(panel, (Color){20, 20, 30, 245});
    DrawRectangleLinesEx(panel, 3, RED);
    DrawText("GAME OVER", panel.x + 60, panel.y + 30, 40, RED);
    DrawText("click anywhere or press Enter to restart", panel.x + 20, panel.y + 95, 18, LIGHTGRAY);
}

void promptBindingListen(MenuState *menuState) {
    if(!menuState->listeningForBind) return;

    Rectangle rec = {(float)1600/2 - 150, (float)900/2 - 150, 300, 200};
    DrawRectangleRec(rec, (Color){0, 60, 140, 255});
    DrawRectangleLinesEx(rec, 1.5, SKYBLUE);
    DrawText("Enter a key...", 1600/2 - 150 + 20, 900/2 - 150 + 10, 40, SKYBLUE);

    int key = GetKeyPressed();
    if(key == KEY_ESCAPE) menuState->listeningForBind = false;
    if(key != 0) {
        *menuState->bindTarget = key;
        menuState->listeningForBind = false;
    }
}

void promptHost(MenuState *menuState) {
    if(!menuState->promptHost) return;
    menuState->gameState->networkState->hostUsername = menuState->onlineMenu->username;

    Rectangle rec = {(float)1600/2 - 300, (float)900/2 - 150, 600, 200};
    DrawRectangleRec(rec, DARKPURPLE_TRANSPARENT);
    DrawRectangleLinesEx(rec, 1.5, PURPLE);

    char hostname[128];
    char hostnameString[128] = "Hosting at: ";
    char hostIp[20];
    
    gethostname(hostname, sizeof(hostname));
    strcat(hostnameString, hostname);

    ENetAddress addr;
    
    enet_address_set_host(&addr, hostname);
    enet_address_get_host_ip(&addr, hostIp, 20);

    DrawText(hostnameString, 1600/2 - 300 + 20, 900/2 - 150 + 10, 40, PURPLE);
    DrawText(hostIp, 1600/2 - 300 + 20, 900/2 - 100 + 10, 40, PURPLE);

    int key = GetKeyPressed();
    if(key == KEY_ESCAPE) menuState->promptHost = false;
}

void promptJoin(MenuState *menuState) {
    if(!menuState->promptJoin) return;

    Rectangle rec = {(float)1600/2 - 300, (float)900/2 - 150, 600, 200};

    DrawRectangleRec(rec, ORANGE_TRANSPARENT);
    DrawRectangleLinesEx(rec, 1.5, YELLOW);

    DrawText("Enter Host IP: ", 1600/2 - 300 + 20, 900/2 - 150 + 10, 40, YELLOW);
    DrawText(menuState->joinIpBuffer, 1600/2 - 300 + 20, 900/2 - 150 + 60, 40, YELLOW);

    int ch = GetCharPressed();
    while (ch > 0) {
        // Only allow digits and '.' — valid IPv4 characters
        if ((ch >= '0' && ch <= '9') || ch == '.') {
            if (menuState->joinIpLength < 15) { // leave room for null terminator
                menuState->joinIpBuffer[menuState->joinIpLength] = (char)ch;
                menuState->joinIpLength++;
                menuState->joinIpBuffer[menuState->joinIpLength] = '\0';
            }
        }
        ch = GetCharPressed(); // check for more characters typed this frame
    }

    // Backspace support
    if (IsKeyPressed(KEY_BACKSPACE) && menuState->joinIpLength > 0) {
        menuState->joinIpLength--;
        menuState->joinIpBuffer[menuState->joinIpLength] = '\0';
    }

    // Submit on Enter
    if (IsKeyPressed(KEY_ENTER) && menuState->joinIpLength > 0) {
        NetworkState *network = menuState->gameState->networkState;
        createClient(network, menuState->joinIpBuffer);
        menuState->promptJoin = false;
        menuState->whichMenu = lobbyMenu;
        
        network->clientUsername = menuState->onlineMenu->username;
        //send(network->socket, network->clientUsername, strlen(network->clientUsername), 0);
    }

    if(IsKeyPressed(KEY_ESCAPE)) menuState->promptJoin = false;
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

    DrawText("testr", 100+20, 150+10, 30, SKYBLUE);
    DrawText("tost", (float) 1600/2 + 100+20, 150+10, 30, YELLOW);
}

void getUsername(MenuState *menu) {
    if(!menu->getUser) return;
    char *username = menu->onlineMenu->username;
    int *length = &menu->onlineMenu->userLen;

    Rectangle rec = {(float)1600/2 - 300, (float)900/2 - 150, 600, 200};

    DrawRectangleRec(rec, ORANGE_TRANSPARENT);
    DrawRectangleLinesEx(rec, 1.5, YELLOW);

    DrawText("Enter username: ", 1600/2 - 300 + 20, 900/2 - 150 + 10, 40, YELLOW);
    DrawText(menu->onlineMenu->username, 1600/2 - 300 + 20, 900/2 - 150 + 60, 40, YELLOW);

    int ch = GetCharPressed();
    while (ch > 0) {
        if (*length < 15) { // leave room for null terminator
            username[*length] = (char)ch;
            (*length)++;
            username[*length] = '\0';
        }
        ch = GetCharPressed(); // check for more characters typed this frame
    }

    // Backspace support
    if (IsKeyPressed(KEY_BACKSPACE) && length > 0) {
        length--;
        username[*length] = '\0';
    }

    // Submit on Enter
    if (IsKeyPressed(KEY_ENTER) && length > 0) {
        menu->getUser = false;
    }

    if (IsKeyPressed(KEY_ESCAPE)) menu->getUser = false;
}
