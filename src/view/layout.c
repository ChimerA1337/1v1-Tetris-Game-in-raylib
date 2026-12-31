#include "raylib.h"
#include "shared/definitions.h"
#include "view/layout.h"
#include "view/menu.h"
#include "view/charSelect.h"
#include "view/preview.h"
#include "view/surgeFx.h"
#include "view/hold.h"
#include "shared/settings.h"
#include "shared/characters.h"
#include "view/stats.h"
#include "view/meters.h"
#include "view/duelFx.h"
#include "view/zenFx.h"
#include "net/network.h"
#include "view/chatView.h"
#include "view/finaleFx.h"
#include "view/scoreCard.h"
#include "model/botSeries.h"
#include <stdio.h>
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
// W-300: Jiawei's incense-stick Zen timer above his board (when it fits there).
static int addZenTimer(LayoutElement *out, int count, int max, int character, int boardX,
                       const Settings *settings, const char *name) {
    if (character != CHARACTER_JIAWEI) return count;
    bool outside = false;
    Rectangle r = zenTimerBarRect((float)boardX, (float)settings->StartY, settings->GridWidth,
                                  (float)settings->BlockSize, &outside);
    return outside ? addElement(out, count, max, r, name) : count;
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
            count = addElement(out, count, maxElements, botDifficultyMinusRect(), "bot: difficulty -");
            count = addElement(out, count, maxElements, botDifficultyLabelRect(), "bot: difficulty");
            count = addElement(out, count, maxElements, botDifficultyPlusRect(), "bot: difficulty +");
            count = addTextElement(out, count, maxElements, botSeriesTitleRect(), "bot: series", "Series", TYPE_BODY);
            out[count - 1].face = FACE_UI_BOLD;
            count = addElement(out, count, maxElements, botSeriesMinusRect(), "bot: series -");
            count = addTextElement(out, count, maxElements, botSeriesLabelRect(), "bot: series value",
                                   "Best of 7  -  first to 4", TYPE_BODY);
            count = addElement(out, count, maxElements, botSeriesPlusRect(), "bot: series +");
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
                count = addElement(out, count, maxElements, PROMPT_PANEL_RECT, "online: join prompt");
            return count;
        case loginMenu:
            count = addButton(out, count, maxElements, menu->loginMenu->exit, "login: back");
            count = addButton(out, count, maxElements, menu->loginMenu->login, "login: login");
            count = addButton(out, count, maxElements, menu->loginMenu->signup, "login: sign up");
            count = addButton(out, count, maxElements, menu->loginMenu->guest, "login: guest");
            count = addTextElement(out, count, maxElements, (Rectangle){ 540, 126, 440, 40 }, "login: title", "tetorisu online", 36.0f);
            count = addTextElement(out, count, maxElements, (Rectangle){ 540, 172, 520, 22 }, "login: subtitle", "sign up with email + password (6+ characters)", 18.0f);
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
            count = addElement(out, count, maxElements, (Rectangle){ 100, 82, 120, 30 }, "lobby: title");
            count = addElement(out, count, maxElements, lobbyCardRect(0), "lobby: host card");
            count = addElement(out, count, maxElements, lobbyCardRect(1), "lobby: challenger card");
            count = addElement(out, count, maxElements, chatLobbyPanelRect(), "lobby: chat panel");
            if (lobbyChipVisible(gameState)) {
                count = addElement(out, count, maxElements, lobbyCodeChipRect(), "lobby: room code chip");
                if (lobbyCopiedVisible(gameState))
                    count = addElement(out, count, maxElements, lobbyCopiedToastRect(), "lobby: copied toast");
            }
            if (menu->lobbyMenu->sitLisa.id != 0)
                count = addElement(out, count, maxElements, (Rectangle){ 1600 - 240, 640, 220, 240 }, "lobby: lisa sprite");
            if (menu->promptHost) {
                count = addElement(out, count, maxElements, PROMPT_PANEL_RECT, "lobby: host prompt");
                count = addElement(out, count, maxElements, lobbyCodeCopyRect(menu), "lobby: copy code");
            }
            return count;
        case settingsMenu: {
            count = addButton(out, count, maxElements, menu->settingsMenu->exit, "settings: back");
            count = addExtendButton(out, count, maxElements, menu->settingsMenu->save, "settings: save");
            layoutFields(menu->settingsMenu);
            static const char *TAB_ELEMENTS[SETTINGS_TAB_COUNT] = {
                "settings: tab Display", "settings: tab Graphics", "settings: tab Sound", "settings: tab Handling",
                "settings: tab Controls", "settings: tab Colours" };
            for (int t = 0; t < SETTINGS_TAB_COUNT; t++)
                count = addTextElement(out, count, maxElements, settingsTabRect(t), TAB_ELEMENTS[t],
                                       settingsTabName(t), 18.0f);
            Rectangle visible = settingsListRect();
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
            int outline = (int)(2 * OUTLINE_THICKNESS);
            count = addElement(out, count, maxElements,
                (Rectangle){ px - 3 * settings->BlockSize - outline, settings->StartY - outline,
                              3 * settings->BlockSize, 3 * settings->BlockSize }, "settings: preview hold");
            count = addElement(out, count, maxElements,
                (Rectangle){ px + boardW + outline, settings->StartY,
                              3 * settings->BlockSize,
                              menu->gameState->previewCol->size * (3 * settings->BlockSize + outline) },
                "settings: preview col");
            if (menu->listeningForBind)
                count = addElement(out, count, maxElements,
                    (Rectangle){ 1600/2.0f - 150, 900/2.0f - 150, 300, 200 }, "settings: bind prompt");
            return count;
        }
        case charMenu: {
            CharMenu *cm = menu->charMenu;
            count = addButton(out, count, maxElements, cm->exit, "char: back");
            if (menu->pendingAction != 0)
                count = addButton(out, count, maxElements, cm->play, "char: play");
            const char *title = menu->pendingAction != 0 ? "Choose your duelist" : "Characters";
            float tw = uiTextWidth(FACE_DISPLAY, title, TYPE_HEADING);
            count = addElement(out, count, maxElements,
                (Rectangle){ 800 - tw / 2, CHAR_TITLE_Y, tw, uiCapHeight(FACE_DISPLAY, TYPE_HEADING) }, "char: title");
            for (int i = 0; i < cm->charCount; i++) {
                Rectangle r = charCardRect(i, cm->charCount);
                r.y -= CHAR_CARD_LIFT;
                r.height += CHAR_CARD_LIFT;
                count = addElement(out, count, maxElements, r, "char: card");
            }
            return count;
        }
        case mpCharMenu: {
            MpCharMenu *mcm = menu->mpCharMenu;
            count = addButton(out, count, maxElements, mcm->exit, "mpchar: back");
            for (int i = 0; i < mcm->charCount; i++) {
                Rectangle r = mpCharCardRect(i);
                r.y -= CHAR_CARD_LIFT + 14;  // lifted, with its pick chip on the top edge
                r.height += CHAR_CARD_LIFT + 14;
                count = addElement(out, count, maxElements, r, "mpchar: card");
            }
            count = addElement(out, count, maxElements, mpOpponentPanelRect(), "mpchar: opponent");
            count = addButton(out, count, maxElements, mcm->ready, "mpchar: ready");
            count = addButton(out, count, maxElements, mcm->bo1, "mpchar: bo1");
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
    {
        int rows = gameState->boards->leftBoard->yBlocks;
        Rectangle g = garbageMeterRect(settings->StartX, settings->StartY, rows, settings);
        Vector2 dial = garbageDialCenter(g);
        count = addElement(out, count, maxElements, g, "garbage lantern");
        count = addElement(out, count, maxElements,
            (Rectangle){ dial.x - METER_DIAL_R, dial.y - METER_DIAL_R, 2 * METER_DIAL_R, 2 * METER_DIAL_R }, "garbage dial");
        count = addElement(out, count, maxElements, staminaMeterRect(settings->StartX, settings->StartY, rows, settings),
            "stamina candle");
        if (gameState->fuse.enabled)
            count = addElement(out, count, maxElements, fuseStickRect(settings->StartX, settings->StartY, rows, settings),
                "fuse stick");
    }
    count = addElement(out, count, maxElements, statsPanelRect(settings->StartX, settings),
        "player stats");
    count = addElement(out, count, maxElements, calloutRect(settings->StartX, settings), "clear callout");
    count = addZenTimer(out, count, maxElements, gameState->characterId, settings->StartX, settings, "zen timer");
    if (characterHasAbilities(gameState->characterId)) {
        float barBox = 52, barGap = 12;
        float barW = 3 * barBox + 2 * barGap;
        count = addElement(out, count, maxElements,
            (Rectangle){ settings->StartX + boardW / 2 - barW / 2,
                         settings->StartY + boardH + 10, barW, barBox },
            "ability bar");
    }
    count = addElement(out, count, maxElements,
        (Rectangle){ settings->ScreenWidth / 2.0f - 70, 8, 140, 50 }, "timer");
    if (finaleChipVisible(gameState))
        count = addElement(out, count, maxElements, finaleChipRect(settings), "finale chip");
    if (vsMode) {
        GameState *bot = gameState->botState;
        int botStartX = bot->settings->StartX;
        count = addElement(out, count, maxElements,
            (Rectangle){ botStartX, settings->StartY, boardW, boardH }, "bot board");
        count = addElement(out, count, maxElements, statsPanelRect(botStartX, settings),
            "bot stats");
        count = addElement(out, count, maxElements, calloutRect(botStartX, settings), "bot clear callout");
        count = addZenTimer(out, count, maxElements, bot->characterId, botStartX, settings, "bot zen timer");
        if (bot->botWeights.allowHold)
            count = addElement(out, count, maxElements, bot->hold->rect, "bot hold");
        {
            int rows = bot->boards->leftBoard->yBlocks;
            count = addElement(out, count, maxElements, garbageMeterRect(botStartX, settings->StartY, rows, settings),
                "bot garbage lantern");
            count = addElement(out, count, maxElements, staminaMeterRect(botStartX, settings->StartY, rows, settings),
                "bot stamina candle");
            if (bot->fuse.enabled)
                count = addElement(out, count, maxElements, fuseStickRect(botStartX, settings->StartY, rows, settings),
                    "bot fuse stick");
        }
        for (int i = 0; i < bot->previewCol->size; i++)
            count = addElement(out, count, maxElements, bot->previewCol->previews[i].rect, "bot preview");
        if (botSeriesActive(gameState)) {  // W-370: "2 - 1  Bo5" right of the timer
            count = addTextElement(out, count, maxElements, botSeriesRecordRect(settings), "bot series record",
                                   "9 - 9  Bo7", TYPE_BODY);
            out[count - 1].face = FACE_UI_BOLD;
        }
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
        count = addElement(out, count, maxElements, statsPanelRect(rightX, settings),
            "opponent stats");
        count = addZenTimer(out, count, maxElements, menu->mpCharMenu->peerChar, rightX, settings, "opponent zen timer");
        {
            int rows = gameState->boards->rightBoard->yBlocks;
            count = addElement(out, count, maxElements, garbageMeterRect(rightX, settings->StartY, rows, settings),
                "opponent garbage lantern");
            count = addElement(out, count, maxElements, staminaMeterRect(rightX, settings->StartY, rows, settings),
                "opponent stamina candle");
            count = addElement(out, count, maxElements, fuseStickRect(rightX, settings->StartY, rows, settings),
                "opponent fuse stick");
        }
        const char *tickText = gameState->combatTickerCount > 0 ? gameState->combatTicker[0]
                                                                : "WWWWWWWWWWWWWWWWWWWWWWWW";
        count = addTextElement(out, count, maxElements, combatTickerRect(), "mp: combat ticker", tickText, TYPE_CAPTION);
        out[count - 1].face = FACE_UI_BOLD;
        if (gameState->networkState != NULL && gameState->networkState->series.format > 1) {
            count = addTextElement(out, count, maxElements, duelRecordRect(), "mp: duel record", "9 - 9  Bo5", TYPE_BODY);
            out[count - 1].face = FACE_UI_BOLD;
        }
    }
    // W-332: each side's B2B lantern slot under its next queue, or the
    // compact chip on its stats header when the lantern does not fit
    static const char *SURGE_SLOT_NAMES[2][2] = {
        { "surge lantern", "surge chip" },
        { "bot surge lantern", "bot surge chip" } };
    for (int side = 0; side < SURGEFX_SIDES; side++) {
        Rectangle slot, chip;
        if (!surgeSlotRect(gameState, side, &slot)) continue;
        bool fits = surgeLanternFits(gameState, side, NULL, &chip);
        const char *name = SURGE_SLOT_NAMES[side][fits ? 0 : 1];
        if (side == 1 && multiplayer) name = fits ? "opponent surge lantern" : "opponent surge chip";
        count = addElement(out, count, maxElements, fits ? slot : chip, name);
    }
    // W-321: the chat column at the left edge, while it shows
    if (chatColumnVisible(gameState)) {
        Rectangle col;
        chatColumnRect(gameState, &col);
        count = addElement(out, count, maxElements, col, "chat column");
    }
    // W-290: each side's cut-in band
    static const char *DUEL_SLOT_NAMES[DUEL_SIDES] = { "player cut-in band", "opponent cut-in band" };
    for (int side = 0; side < DUEL_SIDES; side++) {
        DuelGeom g;
        if (duelGeom(gameState, side, &g))
            count = addElement(out, count, maxElements, g.slot, DUEL_SLOT_NAMES[side]);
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
