#include "raylib.h"
#include "view/layout.h"
#include "view/menu.h"
#include "view/preview.h"
#include "view/hold.h"
#include "shared/settings.h"
#include "shared/characters.h"
#include "view/stats.h"
#include "net/network.h"
#include <stdio.h>
#define STATS_PANEL_W 260
#define STATS_PANEL_H 270
static int addElement(LayoutElement *out, int count, int max, Rectangle rect, const char *name) {
    if (count >= max) {
        fprintf(stderr, "layout: element '%s' dropped, buffer full (%d)\n", name, max);
        return count;
    }
    out[count].rect = rect;
    out[count].name = name;
    out[count].text = NULL;
    out[count].fontSize = 0.0f;
    out[count].face = FACE_UI;
    return count + 1;
}
static int addTextElement(LayoutElement *out, int count, int max, Rectangle rect, const char *name, const char *text, float fontSize) {
    count = addElement(out, count, max, rect, name);
    if (count > 0 && out[count - 1].name == name) {
        out[count - 1].text = text;
        out[count - 1].fontSize = fontSize;
    }
    return count;
}
static int addFaceText(LayoutElement *out, int count, int max, Rectangle rect, const char *name,
                       const char *text, float fontSize, FontFace face) {
    count = addTextElement(out, count, max, rect, name, text, fontSize);
    if (count > 0 && out[count - 1].name == name) out[count - 1].face = face;
    return count;
}
static int addButton(LayoutElement *out, int count, int max, MenuButton *button, const char *name) {
    count = addElement(out, count, max, button->rect, name);
    if (count > 0 && out[count - 1].name == name) {
        out[count - 1].text = button->text;
        out[count - 1].fontSize = button->fontSize;
        out[count - 1].face = FACE_UI_BOLD;
    }
    return count;
}
static int addExtendButton(LayoutElement *out, int count, int max, MenuButtonExtend *button, const char *name) {
    return addButton(out, count, max, button->button, name);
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
            count = addButton(out, count, maxElements, menu->mainMenu->exit, "main: quit");
            count = addFaceText(out, count, maxElements, (Rectangle){ MENU_COL_X + 40, MENU_LOGO_Y - 8, MENU_BTN_W - 40, 60 },
                                "main: logo", "tetorisu", TYPE_LOGO, FACE_DISPLAY);
            count = addExtendButton(out, count, maxElements, menu->mainMenu->solo, "main: solo");
            count = addExtendButton(out, count, maxElements, menu->mainMenu->online, "main: online");
            count = addExtendButton(out, count, maxElements, menu->mainMenu->settings, "main: settings");
            return count;
        case createMenu:
            count = addButton(out, count, maxElements, menu->createMenu->exit, "create: back");
            count = addExtendButton(out, count, maxElements, menu->createMenu->botBtn, "create: bot");
            count = addExtendButton(out, count, maxElements, menu->createMenu->charBtn, "create: characters");
            return count;
        case soloMenu:
            count = addButton(out, count, maxElements, menu->soloMenu->exit, "solo: back");
            count = addFaceText(out, count, maxElements, (Rectangle){ MENU_COL_X + 40, MENU_LOGO_Y - 8, MENU_BTN_W - 40, 60 },
                                "solo: logo", "tetorisu", TYPE_LOGO, FACE_DISPLAY);
            count = addFaceText(out, count, maxElements, (Rectangle){ MENU_COL_X, MENU_COL_Y - 36, 120, 20 },
                                "solo: section", "SOLO", TYPE_CAPTION, FACE_UI_BOLD);
            count = addExtendButton(out, count, maxElements, menu->soloMenu->justMe, "solo: just me");
            count = addExtendButton(out, count, maxElements, menu->soloMenu->vsBot, "solo: vs bot");
            return count;
        case botMenu:
            count = addButton(out, count, maxElements, menu->botMenu->exit, "bot: back");
            if (menu->botMenu->returnMenu != createMenu)
                count = addButton(out, count, maxElements, menu->botMenu->start, "bot: start");
            layoutBotFields(menu->botMenu);
            for (int i = 0; i < menu->botMenu->fieldCount; i++)
                if (menu->botMenu->fields[i].rect.height > 0)
                    count = addTextElement(out, count, maxElements, menu->botMenu->fields[i].rect,
                                           menu->botMenu->fields[i].label, menu->botMenu->fields[i].label, 18.0f);
            for (int p = 0; p < BOT_PRESET_COUNT; p++)
                count = addButton(out, count, maxElements, menu->botMenu->presetButtons[p], "bot: preset");
            for (int c = 0; c < menu->botMenu->charButtonCount; c++)
                count = addButton(out, count, maxElements, menu->botMenu->charButtons[c], "bot: character");
            return count;
        case onlineMenu:
            count = addButton(out, count, maxElements, menu->onlineMenu->exit, "online: back");
            count = addExtendButton(out, count, maxElements, menu->onlineMenu->host, "online: host");
            count = addExtendButton(out, count, maxElements, menu->onlineMenu->join, "online: join");
            count = addExtendButton(out, count, maxElements, menu->onlineMenu->profile, "online: profile");
            count = addElement(out, count, maxElements, onlineAccountRect(), "online: account info");
            count = addElement(out, count, maxElements, onlineLeaderboardRect(), "online: leaderboard");
            if (menu->promptJoin)
                count = addElement(out, count, maxElements,
                    (Rectangle){ 1600/2.0f - 300, 900/2.0f - 150, 600, 200 }, "online: join prompt");
            return count;
        case loginMenu:
            count = addButton(out, count, maxElements, menu->loginMenu->exit, "login: back");
            count = addButton(out, count, maxElements, menu->loginMenu->login, "login: login");
            count = addButton(out, count, maxElements, menu->loginMenu->signup, "login: sign up");
            count = addButton(out, count, maxElements, menu->loginMenu->guest, "login: guest");
            count = addTextElement(out, count, maxElements, (Rectangle){ 540, 126, 440, 40 }, "login: title", "tetorisu online", 36.0f);
            count = addTextElement(out, count, maxElements, (Rectangle){ 540, 172, 520, 22 }, "login: subtitle", "email + password - no code needed", 18.0f);
            count = addTextElement(out, count, maxElements, (Rectangle){ 540, 200, 120, 20 }, "login: email label", "Email", 18.0f);
            count = addElement(out, count, maxElements, menu->loginMenu->emailRect, "login: email field");
            count = addTextElement(out, count, maxElements, (Rectangle){ 540, 282, 160, 20 }, "login: password label", "Password", 18.0f);
            count = addElement(out, count, maxElements, menu->loginMenu->passwordRect, "login: password field");
            count = addElement(out, count, maxElements, (Rectangle){ 540, 510, 520, 28 }, "login: error line");
            count = addTextElement(out, count, maxElements, (Rectangle){ 540, 552, 520, 22 }, "login: hint", "Enter: login / sign up - Esc: back", 18.0f);
            return count;
        case profileMenu:
            count = addButton(out, count, maxElements, menu->profileMenu->exit, "profile: back");
            count = addButton(out, count, maxElements, menu->profileMenu->save, "profile: save");
            count = addButton(out, count, maxElements, menu->profileMenu->logout, "profile: logout");
            count = addTextElement(out, count, maxElements, (Rectangle){ 500, 146, 300, 44 }, "profile: title", "Profile", 40.0f);
            count = addElement(out, count, maxElements, menu->profileMenu->statsRect, "profile: stats");
            count = addTextElement(out, count, maxElements, (Rectangle){ 500, 302, 340, 22 }, "profile: username label", "Username (3-16 chars)", 18.0f);
            count = addElement(out, count, maxElements, menu->profileMenu->usernameRect, "profile: username field");
            count = addElement(out, count, maxElements, (Rectangle){ 500, 494, 600, 32 }, "profile: status line");
            return count;
        case lobbyMenu:
            count = addButton(out, count, maxElements, menu->lobbyMenu->exit, "lobby: back");
            if (menu->isHosting)
                count = addButton(out, count, maxElements, menu->lobbyMenu->start, "lobby: start");
            count = addElement(out, count, maxElements, (Rectangle){ 100, 150, 1600/2.0f - 200, 900/2.0f - 200 }, "lobby: host panel");
            count = addElement(out, count, maxElements, (Rectangle){ 1600/2.0f + 100, 150, 1600/2.0f - 200, 900/2.0f - 200 }, "lobby: client panel");
            count = addElement(out, count, maxElements, (Rectangle){ 100, 900/2.0f + 150, 1600.0f - 100, 900/2.0f - 200 }, "lobby: chat");
            if (menu->lobbyMenu->sitJiawei.id != 0)
                count = addElement(out, count, maxElements, (Rectangle){ 20, 640, 220, 240 }, "lobby: jiawei sprite");
            if (menu->lobbyMenu->sitLisa.id != 0)
                count = addElement(out, count, maxElements, (Rectangle){ 1600 - 240, 640, 220, 240 }, "lobby: lisa sprite");
            if (menu->promptHost) {
                count = addElement(out, count, maxElements,
                    (Rectangle){ 1600/2.0f - 300, 900/2.0f - 150, 600, 200 }, "lobby: host prompt");
                count = addElement(out, count, maxElements, lobbyCodeCopyRect(menu), "lobby: copy code");
            }
            return count;
        case settingsMenu: {
            count = addButton(out, count, maxElements, menu->settingsMenu->exit, "settings: back");
            count = addExtendButton(out, count, maxElements, menu->settingsMenu->save, "settings: save");
            if (menu->settingsMenu->colorPickerOpen) {
                count = addElement(out, count, maxElements, menu->settingsMenu->panelRect, "settings: color picker");
            } else {
                layoutFields(menu->settingsMenu);
                Rectangle visible = { 40, 170, 880, 510 };
                for (int i = 0; i < menu->settingsMenu->fieldCount; i++) {
                    Rectangle r = menu->settingsMenu->fields[i].rect;
                    float x2 = r.x + r.width < visible.x + visible.width ? r.x + r.width : visible.x + visible.width;
                    float y2 = r.y + r.height < visible.y + visible.height ? r.y + r.height : visible.y + visible.height;
                    r.width = x2 - r.x;
                    r.height = y2 - r.y;
                    if (r.width > 0 && r.height > 0)
                        count = addTextElement(out, count, maxElements, r, menu->settingsMenu->fields[i].label,
                                               menu->settingsMenu->fields[i].label, 18.0f);

                }
                int px = settingsPreviewX(settings);
                count = addElement(out, count, maxElements,
                    (Rectangle){ px, settings->StartY, boardW, boardH }, "settings: preview board");
                int outline = (int)(2 * settings->OutlineThickness);
                count = addElement(out, count, maxElements,
                    (Rectangle){ px - 3 * settings->BlockSize - outline, settings->StartY - outline,
                                  3 * settings->BlockSize, 3 * settings->BlockSize }, "settings: preview hold");
                count = addElement(out, count, maxElements,
                    (Rectangle){ px + boardW + outline, settings->StartY,
                                  3 * settings->BlockSize,
                                  menu->gameState->previewCol->size * (3 * settings->BlockSize + outline) },
                    "settings: preview col");
            }
            if (menu->listeningForBind)
                count = addElement(out, count, maxElements,
                    (Rectangle){ 1600/2.0f - 150, 900/2.0f - 150, 300, 200 }, "settings: bind prompt");
            return count;
        }
        case charMenu: {
            CharMenu *cm = menu->charMenu;
            count = addButton(out, count, maxElements, cm->exit, "char: back");
            count = addButton(out, count, maxElements, cm->play, "char: play");
            for (int i = 0; i < cm->charCount; i++)
                count = addButton(out, count, maxElements, cm->charButton[i], "char: entry");
            if (cm->selected >= 0 && cm->selected < cm->charCount) {
                for (int i = 0; i < 4; i++)
                    count = addElement(out, count, maxElements, cm->abilityBox[i], "char: ability box");
                count = addElement(out, count, maxElements, (Rectangle){ 420, 340, 640, 460 }, "char: ability text");
                if (cm->charTex[cm->selected].id != 0)
                    count = addElement(out, count, maxElements, (Rectangle){ 1100, 160, 420, 420 }, "char: sprite");
            }
            return count;
        }
        case mpCharMenu: {
            MpCharMenu *mcm = menu->mpCharMenu;
            count = addButton(out, count, maxElements, mcm->exit, "mpchar: back");
            count = addButton(out, count, maxElements, mcm->lisa, "mpchar: lisa");
            count = addButton(out, count, maxElements, mcm->jiawei, "mpchar: jiawei");
            count = addButton(out, count, maxElements, mcm->ready, "mpchar: ready");
            count = addButton(out, count, maxElements, mcm->bo3, "mpchar: bo3");
            count = addButton(out, count, maxElements, mcm->bo5, "mpchar: bo5");
            return count;
        }
        case gamingMenu:
        case multiplayerMenu:
            break;
    }
    Rectangle back = multiplayer ? menu->multiplayerMenu->exit->rect
                                 : menu->gamingMenu->exit->rect;
    count = addElement(out, count, maxElements, back, "back button");
    if (gameState->allowHold)
        count = addElement(out, count, maxElements, gameState->hold->rect, "hold");
    for (int i = 0; i < gameState->previewCol->size; i++)
        count = addElement(out, count, maxElements, gameState->previewCol->previews[i].rect, "preview");
    count = addElement(out, count, maxElements,
        (Rectangle){ settings->StartX, settings->StartY, boardW, boardH }, "player board");
    if (gameState->foresightActive)
        count = addElement(out, count, maxElements,
            (Rectangle){ settings->StartX, settings->StartY, boardW, boardH }, "foresight outline");
    if (gameState->garbageEdgeGlow)
        count = addElement(out, count, maxElements,
            (Rectangle){ settings->StartX - 5, settings->StartY - 5, boardW + 10, boardH + 10 },
            "garbage edge glow");
    count = addElement(out, count, maxElements,
        (Rectangle){ settings->StartX, settings->StartY - 36, boardW, 12 }, "stamina bar");
    count = addElement(out, count, maxElements,
        (Rectangle){ settings->StartX, settings->StartY - 22, boardW, 10 }, "garbage timer bar");
    count = addElement(out, count, maxElements,
        (Rectangle){ settings->StartX - STATS_PANEL_W, settings->StartY + 230, STATS_PANEL_W, STATS_PANEL_H },
        "player stats");
    if (gameState->characterId != 0) {
        float barBox = 52, barGap = 12;
        float barW = 3 * barBox + 2 * barGap;
        count = addElement(out, count, maxElements,
            (Rectangle){ settings->StartX + boardW / 2 - barW / 2,
                         settings->StartY + boardH + 10, barW, barBox },
            "ability bar");
    }
    count = addElement(out, count, maxElements,
        (Rectangle){ settings->ScreenWidth / 2.0f - 70, 8, 140, 50 }, "timer");
    if (gameState->parryFlashTimer > 0)
        count = addElement(out, count, maxElements,
            (Rectangle){ 0, 0, settings->ScreenWidth, settings->ScreenHeight }, "parry flash");
    if (gameState->lastStandActive)
        count = addElement(out, count, maxElements,
            (Rectangle){ 0, 0, settings->ScreenWidth, settings->ScreenHeight }, "last stand vignette");
    if (vsMode) {
        GameState *bot = gameState->botState;
        int botStartX = bot->settings->StartX;
        count = addElement(out, count, maxElements,
            (Rectangle){ botStartX, settings->StartY, boardW, boardH }, "bot board");
        count = addElement(out, count, maxElements,
            (Rectangle){ botStartX - STATS_PANEL_W, settings->StartY + 230, STATS_PANEL_W, STATS_PANEL_H },
            "bot stats");
        if (bot->botWeights.allowHold)
            count = addElement(out, count, maxElements, bot->hold->rect, "bot hold");
        count = addElement(out, count, maxElements,
            (Rectangle){ botStartX, settings->StartY - 36, boardW, 12 }, "bot stamina bar");
        count = addElement(out, count, maxElements,
            (Rectangle){ botStartX, settings->StartY - 22, boardW, 10 }, "bot garbage timer bar");
        for (int i = 0; i < bot->previewCol->size; i++)
            count = addElement(out, count, maxElements, bot->previewCol->previews[i].rect, "bot preview");
    }
    if (multiplayer) {
        int rightX = gameState->boards->rightBoard->startX;
        Rectangle rightHoldRect = gameState->rightHold->rect;
        rightHoldRect.x += 800;
        count = addElement(out, count, maxElements, rightHoldRect, "right hold");
        for (int i = 0; i < gameState->rightPreviewCol->size; i++) {
            count = addElement(out, count, maxElements, gameState->rightPreviewCol->previews[i].rect, "right preview");
        }
        count = addElement(out, count, maxElements,
            (Rectangle){ rightX, settings->StartY, boardW, boardH }, "opponent board");
        count = addElement(out, count, maxElements,
            (Rectangle){ rightX - STATS_PANEL_W, settings->StartY + 230, STATS_PANEL_W, STATS_PANEL_H },
            "opponent stats");
        count = addButton(out, count, maxElements, menu->multiplayerMenu->rematchAccept, "mp: rematch");
        count = addButton(out, count, maxElements, menu->multiplayerMenu->rematchDecline, "mp: good duel");
        const char *tickText = gameState->combatTickerCount > 0 ? gameState->combatTicker[0]
                                                                : "WWWWWWWWWWWWWWWWWWWWWWWW";
        count = addTextElement(out, count, maxElements, combatTickerRect(), "mp: combat ticker", tickText, TYPE_CAPTION);
        out[count - 1].face = FACE_UI_BOLD;
        if (gameState->networkState != NULL && gameState->networkState->inSeries) {
            count = addTextElement(out, count, maxElements, duelRecordRect(), "mp: duel record", "9 - 9  Bo5", TYPE_BODY);
            out[count - 1].face = FACE_UI_BOLD;
        }
    }
    return count;
}
int checkLayoutOverlaps(GameState *gameState) {
    LayoutElement elements[160];
    int count = collectLayoutElements(gameState, elements, 160);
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
