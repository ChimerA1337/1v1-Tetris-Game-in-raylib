#include "raylib.h"
#include "view/layout.h"
#include "view/menu.h"
#include "view/preview.h"
#include "view/hold.h"
#include "shared/settings.h"
#include <stdio.h>

#define STATS_PANEL_W 260
#define STATS_PANEL_H 210

static int addElement(LayoutElement *out, int count, int max, Rectangle rect, const char *name) {
    if (count >= max) return count;
    out[count].rect = rect;
    out[count].name = name;
    return count + 1;
}

static int addButton(LayoutElement *out, int count, int max, MenuButton *button, const char *name) {
    return addElement(out, count, max, button->rect, name);
}

static int addExtendButton(LayoutElement *out, int count, int max, MenuButtonExtend *button, const char *name) {
    return addElement(out, count, max, button->button->rect, name);
}

int collectLayoutElements(GameState *gameState, LayoutElement *out, int maxElements) {
    Settings *settings = gameState->settings;
    MenuState *menu = gameState->menuState;
    int count = 0;
    int boardW = settings->GridWidth * settings->BlockSize;
    int boardH = settings->GridHeight * settings->BlockSize;

    bool vsMode = gameState->botState != NULL;
    bool multiplayer = menu->whichMenu == multiplayerMenu;

    switch (menu->whichMenu) {
        case mainMenu:
            count = addButton(out, count, maxElements, menu->mainMenu->exit, "main: back");
            count = addExtendButton(out, count, maxElements, menu->mainMenu->solo, "main: solo");
            count = addExtendButton(out, count, maxElements, menu->mainMenu->online, "main: online");
            count = addExtendButton(out, count, maxElements, menu->mainMenu->settings, "main: settings");
            return count;
        case soloMenu:
            count = addButton(out, count, maxElements, menu->soloMenu->exit, "solo: back");
            count = addExtendButton(out, count, maxElements, menu->soloMenu->justMe, "solo: just me");
            count = addExtendButton(out, count, maxElements, menu->soloMenu->vsBot, "solo: vs bot");
            return count;
        case botMenu:
            count = addButton(out, count, maxElements, menu->botMenu->exit, "bot: back");
            count = addButton(out, count, maxElements, menu->botMenu->start, "bot: start");
            layoutBotFields(menu->botMenu);
            for (int i = 0; i < menu->botMenu->fieldCount; i++)
                count = addElement(out, count, maxElements, menu->botMenu->fields[i].rect, menu->botMenu->fields[i].label);
            return count;
        case onlineMenu:
            count = addButton(out, count, maxElements, menu->onlineMenu->exit, "online: back");
            count = addExtendButton(out, count, maxElements, menu->onlineMenu->host, "online: host");
            count = addExtendButton(out, count, maxElements, menu->onlineMenu->join, "online: join");
            if (menu->getUser)
                count = addElement(out, count, maxElements,
                    (Rectangle){ 1600/2.0f - 300, 900/2.0f - 150, 600, 200 }, "online: username prompt");
            if (menu->promptJoin)
                count = addElement(out, count, maxElements,
                    (Rectangle){ 1600/2.0f - 300, 900/2.0f - 150, 600, 200 }, "online: join prompt");
            return count;
        case lobbyMenu:
            count = addButton(out, count, maxElements, menu->lobbyMenu->exit, "lobby: back");
            if (menu->isHosting)
                count = addButton(out, count, maxElements, menu->lobbyMenu->start, "lobby: start");
            count = addElement(out, count, maxElements, (Rectangle){ 100, 150, 1600/2.0f - 200, 900/2.0f - 200 }, "lobby: host panel");
            count = addElement(out, count, maxElements, (Rectangle){ 1600/2.0f + 100, 150, 1600/2.0f - 200, 900/2.0f - 200 }, "lobby: client panel");
            count = addElement(out, count, maxElements, (Rectangle){ 100, 900/2.0f + 150, 1600.0f - 100, 900/2.0f - 200 }, "lobby: chat");
            if (menu->promptHost)
                count = addElement(out, count, maxElements,
                    (Rectangle){ 1600/2.0f - 300, 900/2.0f - 150, 600, 200 }, "lobby: host prompt");
            return count;
        case settingsMenu: {
            count = addButton(out, count, maxElements, menu->settingsMenu->exit, "settings: back");
            count = addExtendButton(out, count, maxElements, menu->settingsMenu->save, "settings: save");
            layoutFields(menu->settingsMenu);
            for (int i = 0; i < menu->settingsMenu->fieldCount; i++)
                count = addElement(out, count, maxElements, menu->settingsMenu->fields[i].rect, menu->settingsMenu->fields[i].label);
            if (menu->settingsMenu->colorPickerOpen)
                count = addElement(out, count, maxElements, menu->settingsMenu->panelRect, "settings: color picker");
            if (menu->listeningForBind)
                count = addElement(out, count, maxElements,
                    (Rectangle){ 1600/2.0f - 150, 900/2.0f - 150, 300, 200 }, "settings: bind prompt");
            return count;
        }
        case gamingMenu:
        case multiplayerMenu:
            break;
    }

    Rectangle back = multiplayer ? menu->multiplayerMenu->exit->rect
                                 : menu->gamingMenu->exit->rect;
    count = addElement(out, count, maxElements, back, "back button");
    count = addElement(out, count, maxElements, gameState->hold->rect, "hold");
    for (int i = 0; i < gameState->previewCol->size; i++)
        count = addElement(out, count, maxElements, gameState->previewCol->previews[i].rect, "preview");
    count = addElement(out, count, maxElements,
        (Rectangle){ settings->StartX, settings->StartY, boardW, boardH }, "player board");
    count = addElement(out, count, maxElements,
        (Rectangle){ settings->StartX - STATS_PANEL_W, settings->StartY + 230, STATS_PANEL_W, STATS_PANEL_H },
        "player stats");
    count = addElement(out, count, maxElements,
        (Rectangle){ settings->ScreenWidth / 2.0f - 70, 8, 140, 50 }, "timer");

    if (vsMode) {
        GameState *bot = gameState->botState;
        int botStartX = bot->settings->StartX;
        count = addElement(out, count, maxElements,
            (Rectangle){ botStartX, settings->StartY, boardW, boardH }, "bot board");
        count = addElement(out, count, maxElements,
            (Rectangle){ botStartX - STATS_PANEL_W, settings->StartY + 230, STATS_PANEL_W, STATS_PANEL_H },
            "bot stats");
        count = addElement(out, count, maxElements, bot->hold->rect, "bot hold");
        for (int i = 0; i < bot->previewCol->size; i++)
            count = addElement(out, count, maxElements, bot->previewCol->previews[i].rect, "bot preview");
    }
    if (multiplayer) {
        int rightX = gameState->boards->rightBoard->startX;
        Rectangle rightHoldRect = gameState->rightHold->rect;
        rightHoldRect.x += 800; // drawRightHold draws at +800
        count = addElement(out, count, maxElements, rightHoldRect, "right hold");
        for (int i = 0; i < gameState->rightPreviewCol->size; i++) {
            Rectangle r = gameState->rightPreviewCol->previews[i].rect;
            r.x += 800; // drawRightPreview draws at +800
            count = addElement(out, count, maxElements, r, "right preview");
        }
        count = addElement(out, count, maxElements,
            (Rectangle){ rightX, settings->StartY, boardW, boardH }, "opponent board");
        count = addElement(out, count, maxElements,
            (Rectangle){ rightX - STATS_PANEL_W, settings->StartY + 230, STATS_PANEL_W, STATS_PANEL_H },
            "opponent stats");
    }
    return count;
}

int checkLayoutOverlaps(GameState *gameState) {
    LayoutElement elements[32];
    int count = collectLayoutElements(gameState, elements, 32);
    int overlaps = 0;
    for (int i = 0; i < count; i++) {
        for (int j = i + 1; j < count; j++) {
            if (CheckCollisionRecs(elements[i].rect, elements[j].rect)) {
                printf("[layout] OVERLAP: '%s' overlaps '%s'\n", elements[i].name, elements[j].name);
                overlaps++;
            }
        }
    }
    if (overlaps == 0) printf("[layout] no overlaps among %d elements\n", count);
    return overlaps;
}
