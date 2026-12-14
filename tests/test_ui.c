#include "test.h"
#include "view/menu.h"
#include "shared/settings.h"
#include "shared/characters.h"
#include "model/gameState.h"
#include "view/layout.h"
#include "model/bot.h"
#include "model/tetrisLogic.h"
#include <string.h>
void test_settings_menu_covers_all_sections(void) {
    Settings *s = createSettingsStruct();
    loadSettings(s, "data/settings.txt");
    SettingsMenu *menu = createSettingsMenu(s, NULL);
    CHECK(menu->fieldCount == 43);
    CHECK(menu->fields[0].type == SETTING_RESOLUTION);
    bool hasColor = false, hasKey = false, hasSlider = false, hasInt = false, hasBool = false;
    for (int i = 0; i < menu->fieldCount; i++) {
        if (menu->fields[i].type == SETTING_COLOR) hasColor = true;
        if (menu->fields[i].type == SETTING_KEY) hasKey = true;
        if (menu->fields[i].type == SETTING_SLIDER) hasSlider = true;
        if (menu->fields[i].type == SETTING_INT) hasInt = true;
        if (menu->fields[i].type == SETTING_BOOL) hasBool = true;
    }
    CHECK(hasColor && hasKey && hasSlider && hasInt && hasBool);
    freeSettingsMenu(menu);
    freeSettings(s);
}
static void checkPopupFits(const char *title) {
    Settings *s = createSettingsStruct();
    setDefaultSettings(s);
    const char *sub = "click anywhere or press Enter to restart";
    Rectangle panel = endPopupPanel(s, title, sub);
    CHECK(panel.x >= 0 && panel.x + panel.width <= s->ScreenWidth);
    CHECK(panel.y >= 0 && panel.y + panel.height <= s->ScreenHeight);
    CHECK(textWidthUpper(title, 40.0f) <= panel.width - 80.0f);
    CHECK(textWidthUpper(sub, 18.0f) <= panel.width - 80.0f);
    CHECK(24.0f + 40.0f <= panel.height - 60.0f);
    CHECK(88.0f + 18.0f <= panel.height);
    freeSettings(s);
}
void test_popup_text_fits_panel(void) {
    checkPopupFits("GAME OVER");
    checkPopupFits("YOU WIN!");
}
void test_character_descriptions_exist_and_fit(void) {
    CHECK(characterDescription(0) == NULL);
    for (int id = 1; id <= predefinedCharacterCount(); id++) {
        const char *d = characterDescription(id);
        CHECK(d != NULL && d[0] != '\0');
        int lines = 1;
        float maxw = 0;
        const char *p = d;
        while (*p) {
            const char *nl = strchr(p, '\n');
            int len = nl ? (int)(nl - p) : (int)strlen(p);
            char line[256];
            if (len > 255) len = 255;
            memcpy(line, p, len); line[len] = '\0';
            float w = textWidthUpper(line, 16.0f);
            if (w > maxw) maxw = w;
            if (nl) lines++;
            p = nl ? nl + 1 : p + len;
        }
        CHECK(maxw <= 1040.0f);
        CHECK(lines * 20 <= 150);
    }
}
void test_popup_clamped_to_screen_on_right_board(void) {
    Settings *s = createSettingsStruct();
    setDefaultSettings(s);
    s->StartX = s->ScreenWidth - 100;
    const char *sub = "click anywhere or press Enter to restart";
    Rectangle panel = endPopupPanel(s, "YOU WIN!", sub);
    CHECK(panel.x >= 0);
    CHECK(panel.x + panel.width <= s->ScreenWidth);
    CHECK(panel.x < s->StartX - 40);
    CHECK(panel.x == s->ScreenWidth - panel.width);
    freeSettings(s);
}
static int sweepMenu(GameState *gs, int whichMenu) {
    gs->menuState->whichMenu = whichMenu;
    LayoutElement els[160];
    int n = collectLayoutElements(gs, els, 160);
    int bad = 0;
    Settings *s = gs->settings;
    for (int a = 0; a < n; a++) {
        if (els[a].rect.x < 0 || els[a].rect.y < 0 ||
            els[a].rect.x + els[a].rect.width > s->ScreenWidth ||
            els[a].rect.y + els[a].rect.height > s->ScreenHeight) bad++;
        for (int b = a + 1; b < n; b++) {
            Rectangle r1 = els[a].rect, r2 = els[b].rect;
            if (r1.x < r2.x + r2.width && r2.x < r1.x + r1.width &&
                r1.y < r2.y + r2.height && r2.y < r1.y + r1.height) bad++;
        }
    }
    return bad;
}
void test_layout_no_overlaps_any_menu(void) {
    GameState *gs = createGameState();
    int menus[] = { mainMenu, soloMenu, botMenu, settingsMenu, gamingMenu,
                    multiplayerMenu, lobbyMenu, onlineMenu, charMenu, createMenu };
    int totalBad = 0;
    for (int i = 0; i < 10; i++) {
        if (menus[i] == settingsMenu || menus[i] == gamingMenu) resetGame(gs);
        if (menus[i] == gamingMenu || menus[i] == multiplayerMenu) gs->characterId = 1;
        if (menus[i] == charMenu) {
            for (int c = 0; c < gs->menuState->charMenu->charCount; c++)
                if (gs->menuState->charMenu->chars[c].characterId == CHARACTER_JIAWEI)
                    gs->menuState->charMenu->selected = c;
        }
        totalBad += sweepMenu(gs, menus[i]);
    }
    startVsAiGame(gs);
    gs->menuState->whichMenu = gamingMenu;
    gs->characterId = 1;
    resetGame(gs);
    totalBad += sweepMenu(gs, gamingMenu);
    CHECK(totalBad == 0);
    freeGameState(gs);
}

// Regression: in the wasm build GetKeyName() returns "" for letter keys, which
// made the Controls rows blank. Every default binding must get a real label.
void test_key_display_names_nonempty_for_defaults(void) {
    Settings *s = createSettingsStruct();
    setDefaultSettings(s);
    int bindings[] = { s->HardDrop, s->SoftDrop, s->MoveLeft, s->MoveRight,
                       s->RotateLeft, s->RotateRight, s->Rotate180, s->Hold };
    for (int i = 0; i < 8; i++) {
        const char *name = keyDisplayName(bindings[i]);
        CHECK(name != NULL && name[0] != '\0');
    }
    CHECK(strcmp(keyDisplayName(s->RotateLeft), "Z") == 0);
    CHECK(strcmp(keyDisplayName(s->RotateRight), "X") == 0);
    CHECK(strcmp(keyDisplayName(s->Rotate180), "V") == 0);
    CHECK(strcmp(keyDisplayName(s->Hold), "C") == 0);
    CHECK(strcmp(keyDisplayName(KEY_SPACE), "Space") == 0);
    CHECK(strcmp(keyDisplayName(KEY_LEFT), "ArrowLeft") == 0);
    CHECK(strcmp(keyDisplayName(KEY_RIGHT), "ArrowRight") == 0);
    CHECK(strcmp(keyDisplayName(KEY_DOWN), "ArrowDown") == 0);
    CHECK(strcmp(keyDisplayName(KEY_UP), "ArrowUp") == 0);
    CHECK(strcmp(keyDisplayName(KEY_ENTER), "Enter") == 0);
    CHECK(strcmp(keyDisplayName(KEY_ESCAPE), "Esc") == 0);
    // every letter and digit key has an explicit single-char label
    for (int k = KEY_A; k <= KEY_Z; k++) {
        const char *name = keyDisplayName(k);
        CHECK(name != NULL && name[0] != '\0' && name[1] == '\0');
    }
    for (int k = KEY_ZERO; k <= KEY_NINE; k++) {
        const char *name = keyDisplayName(k);
        CHECK(name != NULL && name[0] != '\0' && name[1] == '\0');
    }
    freeSettings(s);
}
