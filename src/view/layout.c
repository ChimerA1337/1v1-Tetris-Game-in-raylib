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

int collectLayoutElements(GameState *gameState, LayoutElement *out, int maxElements) {
    Settings *settings = gameState->settings;
    MenuState *menu = gameState->menuState;
    int count = 0;
    int boardW = settings->GridWidth * settings->BlockSize;
    int boardH = settings->GridHeight * settings->BlockSize;

    bool vsMode = gameState->botState != NULL;
    bool multiplayer = menu->whichMenu == multiplayerMenu;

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
    }
    if (multiplayer) {
        int rightX = gameState->boards->rightBoard->startX;
        count = addElement(out, count, maxElements, gameState->rightHold->rect, "right hold");
        for (int i = 0; i < gameState->rightPreviewCol->size; i++)
            count = addElement(out, count, maxElements, gameState->rightPreviewCol->previews[i].rect, "right preview");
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

void drawLayoutOutlines(GameState *gameState) {
    LayoutElement elements[32];
    int count = collectLayoutElements(gameState, elements, 32);
    for (int i = 0; i < count; i++)
        DrawRectangleLinesEx(elements[i].rect, 2, (Color){ 255, 0, 255, 180 });
}
