#include "test.h"
#include "view/meters.h"
#include "view/menu.h"
#include "view/charSelect.h"
#include "view/fonts.h"
#include "view/stats.h"
#include "net/network.h"
#include "shared/settings.h"
#include "shared/characters.h"
#include "model/gameState.h"
#include "view/layout.h"
#include "view/block.h"
#include "view/preview.h"
#include "view/hold.h"
#include "model/minos.h"
#include "view/backgrounds.h"
#include "controller/autopilot.h"
#include <stdlib.h>
#include "view/ui.h"
#include "view/theme.h"
#include "shared/definitions.h"
#include "model/board.h"
#include <math.h>
#include "model/bot.h"
#include "model/tetorisuLogic.h"
#include <string.h>
#include <stdio.h>
void test_settings_menu_covers_all_sections(void) {
    Settings *s = createSettingsStruct();
    loadSettings(s, "data/settings.txt");
    SettingsMenu *menu = createSettingsMenu(s, NULL);
    CHECK(menu->fieldCount == 45);
    CHECK(menu->fields[0].type == SETTING_RESOLUTION);
    bool hasKey = false, hasSlider = false, hasInt = false, hasBool = false;
    for (int i = 0; i < menu->fieldCount; i++) {
        if (menu->fields[i].type == SETTING_KEY) hasKey = true;
        if (menu->fields[i].type == SETTING_SLIDER) hasSlider = true;
        if (menu->fields[i].type == SETTING_INT) hasInt = true;
        if (menu->fields[i].type == SETTING_BOOL) hasBool = true;
    }
    CHECK(hasKey && hasSlider && hasInt && hasBool);
    // W-119: colours and outline thickness belong to the theme, not the menu
    for (int i = 0; i < menu->fieldCount; i++) {
        CHECK(strcmp(menu->fields[i].section, "Colors") != 0);
        CHECK(strcmp(menu->fields[i].section, "Mino colors") != 0);
        CHECK(strstr(menu->fields[i].label, "Thickness") == NULL);
    }
    freeSettingsMenu(menu);
    freeSettings(s);
}
// W-151: game over is a seal over the board (vermilion KO ring on the
// desaturated loser, gold WIN ring on the winner), not a modal panel.
void test_end_seal_fits_the_board(void) {
    Settings *s = createSettingsStruct();
    setDefaultSettings(s);
    for (int r = 0; r < RESOLUTION_COUNT; r++) {
        applyResolution(s, r);
        Rectangle board = { (float)s->StartX, (float)s->StartY,
                            s->GridWidth * s->BlockSize, s->GridHeight * s->BlockSize };
        Rectangle seal = endSealRectAt(board.x, board.y, s);
        CHECK(seal.x >= board.x && seal.y >= board.y &&
              seal.x + seal.width <= board.x + board.width &&
              seal.y + seal.height <= board.y + board.height);
        CHECK(seal.width == seal.height);
        CHECK(seal.width >= 0.40f * board.width && seal.width <= 0.50f * board.width);
        // the stamp text is fitted into the ring and stays readable
        float fs = uiFitSize(FACE_DISPLAY, "KO", seal.width * 0.72f, seal.height * 0.40f, 10.0f);
        CHECK(uiTextWidth(FACE_DISPLAY, "KO", fs) <= seal.width * 0.72f + 0.5f);
        CHECK(fs >= 16.0f);
        fs = uiFitSize(FACE_DISPLAY, "WIN", seal.width * 0.72f, seal.height * 0.40f, 10.0f);
        CHECK(uiTextWidth(FACE_DISPLAY, "WIN", fs) <= seal.width * 0.72f + 0.5f);
        CHECK(fs >= 16.0f);
    }
    CHECK(endSealColor(true).r == THEME_VERMILION.r && endSealColor(true).g == THEME_VERMILION.g);
    CHECK(endSealColor(false).r == THEME_GOLD.r && endSealColor(false).b == THEME_GOLD.b);
    freeSettings(s);
}
void test_end_seal_clamped_to_screen(void) {
    Settings *s = createSettingsStruct();
    setDefaultSettings(s);
    s->StartX = s->ScreenWidth - 100;  // the board runs off the right edge
    Rectangle seal = endSealRectAt((float)s->StartX, (float)s->StartY, s);
    CHECK(seal.x >= 0);
    CHECK(seal.x + seal.width <= s->ScreenWidth);
    CHECK(seal.y >= 0 && seal.y + seal.height <= s->ScreenHeight);
    freeSettings(s);
}
// Game-over state: the seals draw safely headless, and the match is dead.
void test_game_over_seals_are_safe_headless(void) {
    GameState *gs = createGameState();
    resetGame(gs);
    gs->menuState->whichMenu = gamingMenu;
    gs->dead = true;
    CHECK(!matchLive(gs));
    drawDeathPopup(gs);  // KO on the loser's board (no winner side solo)
    startVsAiGame(gs);
    gs->menuState->whichMenu = gamingMenu;
    gs->botState->dead = true;
    CHECK(!matchLive(gs));
    drawWinPopup(gs, gs->botState);  // KO on the bot + WIN on the player side
    gs->dead = true;
    drawDeathPopup(gs);             // KO on the player + WIN on the bot side
    gs->dead = false;
    gs->botState->dead = false;
    gs->menuState->whichMenu = multiplayerMenu;
    gs->dead = true;
    drawDeathPopup(gs);             // KO left + WIN right
    stopVsAiGame(gs);
    freeGameState(gs);
}
void test_character_descriptions_exist_and_fit(void) {
    CHECK(characterLore(0) == NULL);
    CHECK(characterAbilityDesc(0, 0) == NULL);
    CHECK(characterAbilityDesc(CHARACTER_LISA, 4) == NULL);
    CHECK(characterAbilityDesc(CHARACTER_LISA, -1) == NULL);
    for (int id = 1; id <= predefinedCharacterCount(); id++) {
        const char *lore = characterLore(id);
        CHECK(lore != NULL && lore[0] != '\0');
        for (const char *q = lore; *q; ) {
            const char *nl = strchr(q, '\n');
            int ll = nl ? (int)(nl - q) : (int)strlen(q);
            CHECK(ll <= 100);
            q = nl ? nl + 1 : q + ll;
        }
        for (int slot = 0; slot < 4; slot++) {
            const char *d = characterAbilityDesc(id, slot);
            CHECK(d != NULL && d[0] != '\0');
            for (const char *q = d; *q; ) {
                const char *nl = strchr(q, '\n');
                int ll = nl ? (int)(nl - q) : (int)strlen(q);
                CHECK(ll <= 100);
                q = nl ? nl + 1 : q + ll;
            }
            if (slot < 3) {
                char marker[4];
                snprintf(marker, sizeof(marker), "%c -", "ASD"[slot]);
                CHECK(strstr(d, marker) != NULL);
            } else {
                CHECK(strstr(d, "Passive") != NULL);
            }
            int wrapped = 0;
            const char *p = d;
            while (*p) {
                const char *nl = strchr(p, '\n');
                int len = nl ? (int)(nl - p) : (int)strlen(p);
                char line[256];
                if (len > 255) len = 255;
                memcpy(line, p, len); line[len] = '\0';
                const char *wp = line;
                while (uiTextWidth(FACE_UI, wp, TYPE_BODY) > 640.0f) {
                    int cut = (int)strlen(wp);
                    while (cut > 0 && wp[cut] != ' ') cut--;
                    if (cut == 0) cut = (int)strlen(wp);
                    wrapped++;
                    wp += cut;
                    while (*wp == ' ') wp++;
                }
                wrapped++;
                p = nl ? nl + 1 : p + len;
            }
            CHECK(wrapped * 24 <= 460);
        }
    }
}
static int sweepMenu(GameState *gs, int whichMenu, bool pairwise) {
    gs->menuState->whichMenu = whichMenu;
    LayoutElement els[160];
    int n = collectLayoutElements(gs, els, 160);
    CHECK(n > 0);
    int bad = 0;
    Settings *s = gs->settings;
    for (int a = 0; a < n; a++) {
        if (els[a].rect.x < 0 || els[a].rect.y < 0 ||
            els[a].rect.x + els[a].rect.width > s->ScreenWidth ||
            els[a].rect.y + els[a].rect.height > s->ScreenHeight) {
            printf("[sweep %d] off screen: %s\n", whichMenu, els[a].name);
            bad++;
        }
        if (els[a].text != NULL) {
            float w = uiTextWidth(els[a].face, els[a].text, els[a].fontSize);
            if (w > els[a].rect.width + 0.5f) {
                printf("[sweep %d] text does not fit: %s (%.1f > %.1f)\n", whichMenu, els[a].name, w, els[a].rect.width);
                bad++;
            }
        }
        if (!pairwise) continue;
        for (int b = a + 1; b < n; b++) {
            Rectangle r1 = els[a].rect, r2 = els[b].rect;
            if (r1.x < r2.x + r2.width && r2.x < r1.x + r1.width &&
                r1.y < r2.y + r2.height && r2.y < r1.y + r1.height) {
                printf("[sweep %d] overlap: %s / %s\n", whichMenu, els[a].name, els[b].name);
                bad++;
            }
        }
    }
    return bad;
}
void test_char_menu_has_no_editor_elements(void) {
    GameState *gs = createGameState();
    gs->menuState->whichMenu = charMenu;
    for (int c = 0; c < gs->menuState->charMenu->charCount; c++)
        if (gs->menuState->charMenu->chars[c].characterId == CHARACTER_JIAWEI)
            gs->menuState->charMenu->selected = c;
    LayoutElement els[160];
    int n = collectLayoutElements(gs, els, 160);
    CHECK(n > 0);
    for (int i = 0; i < n; i++) {
        CHECK(strcmp(els[i].name, "char: edit") != 0);
        CHECK(strcmp(els[i].name, "char: field") != 0);
        CHECK(strcmp(els[i].name, "char: save") != 0);
        CHECK(strcmp(els[i].name, "char: new") != 0);
    }
    int cards = 0;
    bool hasTitle = false;
    for (int i = 0; i < n; i++) {
        if (strcmp(els[i].name, "char: card") == 0) cards++;
        if (strcmp(els[i].name, "char: title") == 0) hasTitle = true;
        CHECK(strcmp(els[i].name, "char: entry") != 0);  // the old list is gone
    }
    CHECK(cards == gs->menuState->charMenu->charCount);
    CHECK(hasTitle);
    freeGameState(gs);
}
void test_backgrounds_module_and_toggle_round_trip(void) {
    Settings *s = createSettingsStruct();
    setDefaultSettings(s);
    CHECK(s->BackgroundsEnabled == 1);
    s->BackgroundsEnabled = 0;
    saveSettings(s, "/tmp/test_bg_settings.txt");
    Settings *s2 = createSettingsStruct();
    loadSettings(s2, "/tmp/test_bg_settings.txt");
    CHECK(s2->BackgroundsEnabled == 0);
    loadSettings(s2, "/tmp/definitely_missing_settings.txt");
    CHECK(s2->BackgroundsEnabled == 1);
    freeSettings(s);
    freeSettings(s2);
    backgroundsLoad();
    CHECK(backgroundsCount() >= 0);
    backgroundsAdvance();
    backgroundsAdvance();
    Settings *s3 = createSettingsStruct();
    setDefaultSettings(s3);
    s3->BackgroundsEnabled = 0;
    drawBackgroundIfEnabled(s3, 1600, 900, true);
    s3->BackgroundsEnabled = 1;
    drawBackgroundIfEnabled(s3, 1600, 900, true);
    backgroundsFree();
    backgroundsLoad();
    backgroundsFree();
    freeSettings(s3);
    GameState *gs = createGameState();
    CHECK(gs->menuState->lobbyMenu->sitLisa.id == 0);
    CHECK(gs->menuState->lobbyMenu->sitJiawei.id == 0);
    for (int i = 0; i < gs->menuState->charMenu->charCount; i++)
        CHECK(gs->menuState->charMenu->charTex[i].id == 0);
    freeGameState(gs);
}
void test_layout_no_overlaps_any_menu(void) {
    GameState *gs = createGameState();
    int menus[] = { mainMenu, soloMenu, botMenu, settingsMenu, gamingMenu,
                    multiplayerMenu, lobbyMenu, onlineMenu, charMenu, createMenu, mpCharMenu,
                    loginMenu, profileMenu };
    int totalBad = 0;
    for (int i = 0; i < 13; i++) {
        if (menus[i] == settingsMenu || menus[i] == gamingMenu) resetGame(gs);
        if (menus[i] == gamingMenu || menus[i] == multiplayerMenu) gs->characterId = 1;
        if (menus[i] == charMenu) {
            for (int c = 0; c < gs->menuState->charMenu->charCount; c++)
                if (gs->menuState->charMenu->chars[c].characterId == CHARACTER_JIAWEI)
                    gs->menuState->charMenu->selected = c;
        }
        totalBad += sweepMenu(gs, menus[i], true);
    }
    gs->menuState->whichMenu = onlineMenu;
    gs->menuState->promptJoin = true;
    totalBad += sweepMenu(gs, onlineMenu, false);
    gs->menuState->promptJoin = false;
    gs->menuState->whichMenu = lobbyMenu;
    gs->menuState->isHosting = true;
    gs->menuState->promptHost = true;
    totalBad += sweepMenu(gs, lobbyMenu, false);
    gs->menuState->isHosting = false;
    gs->menuState->promptHost = false;
    resetGame(gs);
    gs->menuState->listeningForBind = true;
    totalBad += sweepMenu(gs, settingsMenu, false);
    gs->menuState->listeningForBind = false;
    resetGame(gs);
    totalBad += sweepMenu(gs, botMenu, true);
    startVsAiGame(gs);
    gs->menuState->whichMenu = gamingMenu;
    gs->characterId = 1;
    resetGame(gs);
    totalBad += sweepMenu(gs, gamingMenu, true);
    CHECK(totalBad == 0);
    gs->menuState->whichMenu = gamingMenu;
    gs->characterId = 2;
    gs->foresightActive = true;
    gs->foresightCellCount = 4;
    {
        LayoutElement els[160];
        int n = collectLayoutElements(gs, els, 160);
        bool found = false;
        for (int i = 0; i < n; i++)
            if (strcmp(els[i].name, "foresight outline") == 0) found = true;
        CHECK(found);
    }
    gs->foresightActive = false;
    freeGameState(gs);
}
void test_settings_menu_shows_every_field(void) {
    Settings *s = createSettingsStruct();
    setDefaultSettings(s);
    SettingsMenu *menu = createSettingsMenu(s, NULL);
    CHECK(menu->fieldCount == 45);
    CHECK(menu->fields[0].type == SETTING_RESOLUTION);
    // W-274: every field opens in exactly one tab of the rail, and each tab
    // fits the list without scrolling.
    int visible = 0;
    bool das = false, arr = false;
    int seen[SETTINGS_FIELD_MAX] = { 0 };
    Rectangle list = settingsListRect();
    for (int t = 0; t < SETTINGS_TAB_COUNT; t++) {
        settingsSelectTab(menu, t);
        CHECK(menu->tab == t);
        float content = layoutFields(menu);
        CHECK(content <= list.height);
        for (int i = 0; i < menu->fieldCount; i++) {
            CHECK(strcmp(menu->fields[i].label, "Advanced") != 0);
            Rectangle r = menu->fields[i].rect;
            if (r.height <= 0) continue;
            visible++;
            seen[i]++;
            CHECK(settingsFieldTab(&menu->fields[i]) == t);
            CHECK(r.x >= list.x && r.x + r.width <= list.x + list.width);
            CHECK(r.y >= list.y && r.y + r.height <= list.y + list.height);
            if (strcmp(menu->fields[i].label, "Das") == 0) das = t == SETTINGS_TAB_HANDLING;
            if (strcmp(menu->fields[i].label, "Arr") == 0) arr = t == SETTINGS_TAB_HANDLING;
        }
    }
    CHECK(visible == menu->fieldCount);
    for (int i = 0; i < menu->fieldCount; i++) CHECK(seen[i] == 1);
    CHECK(das && arr);
    freeSettingsMenu(menu);
    freeSettings(s);
}
void test_settings_preview_never_overlaps_list(void) {
    Settings *s = createSettingsStruct();
    setDefaultSettings(s);
    CHECK(settingsPreviewX(s) == 1050);
    for (int bs = 5; bs <= 100; bs += 5) {
        s->BlockSize = bs;
        CHECK(settingsPreviewX(s) - 3 * bs - (int)(2 * OUTLINE_THICKNESS) >= 920);
    }
    freeSettings(s);
}
void test_caret_x_matches_measured_width(void) {
    Rectangle field = { 540, 226, 520, 46 };
    const char *text = "alice@example.com";
    float cx = caretX(field, text, 24.0f);
    CHECK(cx == field.x + 12.0f + measureTextWidth(text, 24.0f));
    CHECK(cx == field.x + 12.0f + uiTextWidth(FACE_UI, text, 24.0f));
    CHECK(cx > field.x + 12.0f);
    CHECK(cx < field.x + field.width);
    CHECK(caretX(field, "", 24.0f) == field.x + 12.0f);
}
void test_key_repeat_tick(void) {
    float timer = 0.0f;
    int early = 0;
    for (int i = 0; i < 27; i++)
        if (keyRepeatTick(true, 0.016f, &timer)) early++;
    CHECK(early == 0);
    int total = early;
    for (int i = 0; i < 200; i++)
        if (keyRepeatTick(true, 0.016f, &timer)) total++;
    CHECK(total > 40 && total < 70);
    CHECK(!keyRepeatTick(false, 0.016f, &timer));
    CHECK(timer == 0.0f);
    float t2 = 0.0f;
    CHECK(!keyRepeatTick(true, 0.016f, &t2));
}
void test_bot_menu_always_shows_all_weights(void) {
    GameState *gs = createGameState();
    BotMenu *menu = gs->menuState->botMenu;
    CHECK(menu->fieldCount == 21);
    CHECK(menu->charButtonCount >= 3);
    layoutBotFields(menu);
    int visible = 0;
    for (int i = 0; i < menu->fieldCount; i++)
        if (menu->fields[i].rect.height > 0) visible++;
    CHECK(visible == 21);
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
    CHECK(strcmp(keyDisplayName(KEY_LEFT), "Left") == 0);
    CHECK(strcmp(keyDisplayName(KEY_RIGHT), "Right") == 0);
    CHECK(strcmp(keyDisplayName(KEY_DOWN), "Down") == 0);
    CHECK(strcmp(keyDisplayName(KEY_UP), "Up") == 0);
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

// W-115: bundled fonts load headless (CPU metrics), carry the crest glyphs, and
// digits are drawn into equal cells so a running timer does not jitter.
void test_bundled_fonts_metrics_and_tabular_digits(void) {
    CHECK(fontsLoadMetrics());
    CHECK(fontsHaveMetrics());
    CHECK(!fontsHaveAtlases());
    for (int f = 0; f < FACE_COUNT; f++) {
        CHECK(uiHasGlyph((FontFace)f, 'A'));
        CHECK(uiHasGlyph((FontFace)f, '0'));
        CHECK(uiHasGlyph((FontFace)f, 0x9759));
        CHECK(uiHasGlyph((FontFace)f, 0x5146));
        CHECK(uiHasGlyph((FontFace)f, 0x2190));
    }
    CHECK(uiTextWidth(FACE_UI, "1", TYPE_BODY) < uiTextWidth(FACE_UI, "0", TYPE_BODY));
    float a = uiTabularWidth(FACE_DISPLAY, "00:00", TYPE_HEADING);
    CHECK(a > 0.0f);
    CHECK(uiTabularWidth(FACE_DISPLAY, "11:11", TYPE_HEADING) == a);
    CHECK(uiTabularWidth(FACE_DISPLAY, "71:48", TYPE_HEADING) == a);
    CHECK(uiTabularWidth(FACE_UI_BOLD, "1.11", TYPE_BODY) == uiTabularWidth(FACE_UI_BOLD, "9.08", TYPE_BODY));
    CHECK(uiTextWidth(FACE_UI, "", TYPE_BODY) == 0.0f);
    CHECK(uiTextWidth(FACE_UI, "ab\nabcd", TYPE_BODY) == uiTextWidth(FACE_UI, "abcd", TYPE_BODY));
    float big = uiTextWidth(FACE_UI, "Settings", TYPE_HEADING);
    float small = uiTextWidth(FACE_UI, "Settings", TYPE_CAPTION);
    CHECK(big > small * 1.5f);
    CHECK(uiFitSize(FACE_UI, "2560x1440", 94.0f, TYPE_BODY, 10.0f) <= TYPE_BODY);
    CHECK(uiTextWidth(FACE_UI, "2560x1440", uiFitSize(FACE_UI, "2560x1440", 94.0f, TYPE_BODY, 10.0f)) <= 94.0f);
    Font f = uiFont(FACE_DISPLAY, TYPE_LOGO);
    CHECK(f.texture.id == 0);
}
// W-116: garbage is recognised by colour (own slate, or any colourless cell from
// an opponent / the old white default) and never by a piece hue; the hold and
// next panels keep clear of the board frame.
void test_garbage_cells_and_side_panels(void) {
    GameState *gs = createGameState();
    Settings *s = gs->settings;
    setDefaultSettings(s);
    CHECK(isGarbageColor(THEME_GARBAGE));
    CHECK(isGarbageColor((Color){ 220, 220, 220, 255 }));
    CHECK(isGarbageColor((Color){ 120, 120, 130, 255 }));
    for (int t = MinoI; t <= MinoZ; t++) CHECK(!isGarbageColor(getMinoColor((MinoType)t)));
    layoutPreviewCol(gs->previewCol, s);
    layoutHold(gs->hold, s);
    float boardW = s->GridWidth * s->BlockSize;
    Rectangle next = previewPanelRect(gs->previewCol);
    CHECK(next.x >= s->StartX + boardW + BOARD_OUTLINE_THICKNESS);
    CHECK(next.height >= gs->previewCol->size * 3 * s->BlockSize);
    Rectangle held = holdPanelRect(gs->hold->rect);
    CHECK(held.x + held.width <= s->StartX - BOARD_OUTLINE_THICKNESS);
    CHECK(held.width >= 4 * s->BlockSize * 0.62f);
    freeGameState(gs);
}
void test_festival_background_stays_above_the_boards(void) {
    Settings *s = createSettingsStruct();
    setDefaultSettings(s);
    for (int p = 0; p <= 3; p++) {
        applyGraphicsPreset(s, p);
        CHECK(backgroundDetail(s) == p);
    }
    CHECK(backgroundDetail(NULL) == 0);
    FestivalLantern a[FESTIVAL_MAX_LANTERNS], b[FESTIVAL_MAX_LANTERNS];
    int n = festivalLanterns(1600, 900, 0.0f, NULL, 0, a, FESTIVAL_MAX_LANTERNS);
    CHECK(n == 14);  // 1600x900: 6 + 8, as designed
    CHECK(festivalLanterns(1600, 900, 1.0f, NULL, 0, b, FESTIVAL_MAX_LANTERNS) == n);
    // The UI is fixed-pixel from the top-left at every resolution, the timer is
    // centred on the screen and menu titles on x = 800. Sweep every resolution
    // Settings offers.
    float boardTop = (float)s->StartY;
    Rectangle back = { 20, 18, 168, 40 };
    for (int r = 0; r < RESOLUTION_COUNT; r++) {
        int w = RESOLUTIONS[r][0], h = RESOLUTIONS[r][1];
        int nr = festivalLanterns(w, h, 0.0f, NULL, 0, a, FESTIVAL_MAX_LANTERNS);
        CHECK(nr >= 4 && nr <= FESTIVAL_MAX_LANTERNS);
        bool moved = false, above = true, clearCentre = true, clearBack = true, bounded = true;
        for (float t = 0.0f; t < 8.0f; t += 0.25f) {
            CHECK(festivalLanterns(w, h, t, NULL, 0, b, FESTIVAL_MAX_LANTERNS) == nr);
            for (int i = 0; i < nr; i++) {
                if (b[i].center.y + b[i].ry + 8.0f > boardTop) above = false;
                if (fabsf(b[i].center.x - w / 2.0f) < 128.0f || fabsf(b[i].center.x - 800.0f) < 128.0f)
                    clearCentre = false;
                if (b[i].center.x - b[i].rx < back.x + back.width + 2.0f) clearBack = false;
                if (fabsf(b[i].center.x - a[i].center.x) > 12.0f) bounded = false;
                if (fabsf(b[i].center.x - a[i].center.x) > 0.5f) moved = true;
            }
        }
        if (!above || !clearCentre || !clearBack) printf("[lanterns %dx%d] above=%d centre=%d back=%d\n", w, h, above, clearCentre, clearBack);
        CHECK(above);        // above the boards (buffer rows included)
        CHECK(clearCentre);  // clear of the timer (w/2) and the menu titles (x 800)
        CHECK(clearBack);    // clear of the top-left Back button
        CHECK(bounded);      // slow, small sway
        CHECK(moved);
    }
    drawBackgroundIfEnabled(s, 1600, 900, true);  // headless: no window, must be a safe no-op
    CHECK(uiCharacterColor(CHARACTER_JIAWEI, BLACK).r == 0x3F);
    Color lisa = uiCharacterColor(CHARACTER_LISA, BLACK);  // W-276: T-piece purple #B36BE6
    CHECK(lisa.r == 0xB3 && lisa.g == 0x6B && lisa.b == 0xE6);
    CHECK(lisa.r == THEME_PIECE_T.r && lisa.g == THEME_PIECE_T.g && lisa.b == THEME_PIECE_T.b);
    CHECK(uiCharacterColor(0, THEME_FRAME).b == THEME_FRAME.b);
    CHECK(uiCharacterColor(CHARACTER_BLANK, BLACK).r == THEME_MUTED.r);  // slate
    freeSettings(s);
}
static void scenarioKey(GameState *gs, const char *key) {
    FILE *f = fopen("/tmp/tetorisu_test_keys.txt", "w");
    fprintf(f, "0 key %s\n", key);
    fclose(f);
    setenv("TETORISU_SCENARIO", "/tmp/tetorisu_test_keys.txt", 1);
    apInit();
    apPoll(gs);
}
void test_column_menus_component_keyboard_and_esc(void) {
    GameState *gs = createGameState();
    MenuState *m = gs->menuState;
    MainMenu *mm = m->mainMenu;
    MenuButtonExtend *items[3] = { mm->solo, mm->online, mm->settings };
    for (int i = 0; i < 3; i++) {
        Rectangle r = items[i]->button->rect;
        CHECK(r.x == MENU_COL_X && r.width == MENU_BTN_W && r.height == MENU_BTN_H);
        if (i > 0) CHECK(r.y - items[i - 1]->button->rect.y == MENU_BTN_H + MENU_BTN_GAP);
    }
    CHECK(mm->exit->style == UI_BTN_GHOST && strcmp(mm->exit->text, "Quit") == 0);
    CHECK(m->soloMenu->exit->style == UI_BTN_GHOST && strstr(m->soloMenu->exit->text, "Esc") != NULL);
    CHECK(m->soloMenu->exit->rect.x < 40 && m->soloMenu->exit->rect.y < 40);  // top-left
    CHECK(m->botMenu->start->style == UI_BTN_PRIMARY);
    CHECK(m->lobbyMenu->start->style == UI_BTN_PRIMARY);
    CHECK(m->settingsMenu->save->button->style == UI_BTN_PRIMARY);
    CHECK(m->charMenu->play->style == UI_BTN_PRIMARY);
    // red is for danger only: no default button is DANGER except "Log out"
    CHECK(m->profileMenu->logout->style == UI_BTN_DANGER);
    CHECK(m->botMenu->exit->style != UI_BTN_DANGER && m->gamingMenu->exit->style != UI_BTN_DANGER);
    // keyboard path through the main column (autopilot virtual keys)
    CHECK(mm->focus == -1);
    scenarioKey(gs, "DOWN");
    CHECK(menuColumnInput(items, 3, &mm->focus) == -1 && mm->focus == 0 && mm->solo->button->focused);
    scenarioKey(gs, "S");
    CHECK(menuColumnInput(items, 3, &mm->focus) == -1 && mm->focus == 1);
    scenarioKey(gs, "DOWN");
    CHECK(menuColumnInput(items, 3, &mm->focus) == -1 && mm->focus == 2);
    scenarioKey(gs, "DOWN");
    CHECK(menuColumnInput(items, 3, &mm->focus) == -1 && mm->focus == 0);  // wraps
    scenarioKey(gs, "UP");
    CHECK(menuColumnInput(items, 3, &mm->focus) == -1 && mm->focus == 2 && !mm->solo->button->focused);
    scenarioKey(gs, "W");
    CHECK(menuColumnInput(items, 3, &mm->focus) == -1 && mm->focus == 1);
    scenarioKey(gs, "DOWN");
    CHECK(menuColumnInput(items, 3, &mm->focus) == -1 && mm->focus == 2);
    scenarioKey(gs, "ENTER");
    CHECK(menuColumnInput(items, 3, &mm->focus) == 2);
    apShutdown();
    unsetenv("TETORISU_SCENARIO");
    // Esc = Back everywhere except main (Quit), login (own Esc) and an online match
    m->whichMenu = mainMenu;
    CHECK(!menuEscBack(m, true));
    int backs[] = { soloMenu, botMenu, settingsMenu, gamingMenu, charMenu, createMenu, onlineMenu, lobbyMenu, mpCharMenu, profileMenu };
    for (int i = 0; i < 10; i++) {
        m->whichMenu = backs[i];
        CHECK(menuEscBack(m, true));
        CHECK(!menuEscBack(m, false));
    }
    m->whichMenu = loginMenu;
    CHECK(!menuEscBack(m, true));
    m->whichMenu = multiplayerMenu;
    CHECK(!menuEscBack(m, true));
    // an open field/prompt/picker keeps Esc for itself
    m->whichMenu = settingsMenu;
    m->settingsMenu->editingField = 3;
    CHECK(!menuEscBack(m, true));
    m->settingsMenu->editingField = -1;
    m->whichMenu = onlineMenu;
    m->promptJoin = true;
    CHECK(!menuEscBack(m, true));
    m->promptJoin = false;
    m->whichMenu = botMenu;
    m->botMenu->editingField = 0;
    CHECK(!menuEscBack(m, true));
    m->botMenu->editingField = -1;
    freeGameState(gs);
}
void test_piece_symbols_toggle(void) {
    Settings *s = createSettingsStruct();
    setDefaultSettings(s);
    CHECK(s->PieceSymbols == 0);  // default off
    float bs = (float)s->BlockSize;
    for (int t = MinoI; t <= MinoZ; t++) CHECK(pieceSymbolType(getMinoColor((MinoType)t), s, bs, false) == -1);
    s->PieceSymbols = 1;
    for (int t = MinoI; t <= MinoZ; t++) CHECK(pieceSymbolType(getMinoColor((MinoType)t), s, bs, false) == t);
    CHECK(pieceSymbolType(THEME_GARBAGE, s, bs, true) == -1);                          // garbage: no symbol
    CHECK(pieceSymbolType(THEME_GARBAGE, s, bs, false) == -1);                         // not a piece colour
    CHECK(pieceSymbolType(ColorAlpha(getMinoColor(MinoT), 0.5f), s, bs, false) == -1); // ghost: none
    CHECK(pieceSymbolType(getMinoColor(MinoT), s, PIECE_SYMBOL_MIN_CELL - 1, false) == -1);  // too small
    CHECK(pieceSymbolType(getMinoColor(MinoT), s, PIECE_SYMBOL_MIN_CELL, false) == MinoT);
    CHECK(pieceSymbolType(getMinoColor(MinoT), NULL, bs, false) == -1);
    // the hold piece and the first next piece are drawn large enough for a symbol
    CHECK(bs * 0.62f >= PIECE_SYMBOL_MIN_CELL);
    CHECK(bs * PREVIEW_FIRST_CELL >= PIECE_SYMBOL_MIN_CELL);
    CHECK(fabsf(PREVIEW_FIRST_CELL / PREVIEW_REST_CELL - 1.3f) < 0.01f);  // W-155: first next ~1.3x the rest
    // saved like the other toggles; old files without the key keep it off
    saveSettings(s, "/tmp/test_piece_symbols.txt");
    Settings *s2 = createSettingsStruct();
    loadSettings(s2, "/tmp/test_piece_symbols.txt");
    CHECK(s2->PieceSymbols == 1);
    FILE *f = fopen("/tmp/test_piece_symbols_old.txt", "w");
    fprintf(f, "BlockSize=30\nFinesseSound=1\n");
    fclose(f);
    loadSettings(s2, "/tmp/test_piece_symbols_old.txt");
    CHECK(s2->PieceSymbols == 0);
    SettingsMenu *menu = createSettingsMenu(s, NULL);
    bool found = false;
    for (int i = 0; i < menu->fieldCount; i++)
        if (strcmp(menu->fields[i].label, "Piece symbols") == 0) {
            found = true;
            CHECK(strcmp(menu->fields[i].section, "Colours") == 0);
            CHECK(settingsFieldTab(&menu->fields[i]) == SETTINGS_TAB_COLOURS);
            CHECK(menu->fields[i].type == SETTING_BOOL);
            CHECK(menu->fields[i].target == &s->PieceSymbols);
        }
    CHECK(found);
    freeSettingsMenu(menu);
    freeSettings(s);
    freeSettings(s2);
}
void test_char_cards_fit_and_keyboard(void) {
    CHECK(fontsLoadMetrics());
    GameState *gs = createGameState();
    MenuState *m = gs->menuState;
    CharMenu *cm = m->charMenu;
    CHECK(cm->charCount == 3);  // Jiawei, Lisa, Blank
    CHECK(cm->chars[2].characterId == CHARACTER_BLANK);
    CHECK(cm->selected == 0);  // a card is always picked
    // two cards, side by side, centred, inside the screen and above Play
    Rectangle a = charCardRect(0, 2), b = charCardRect(1, 2);
    CHECK(a.width == CHAR_CARD_W && b.x - (a.x + a.width) == CHAR_CARD_GAP);
    CHECK(fabsf((a.x + b.x + b.width) / 2.0f - 800.0f) < 0.5f);
    CHECK(a.y - CHAR_CARD_LIFT > CHAR_TITLE_Y + uiCapHeight(FACE_DISPLAY, TYPE_HEADING));
    CHECK(a.y + a.height < cm->play->rect.y && cm->play->rect.y + cm->play->rect.height < CHAR_HINT_Y);
    // three cards: tighter gap, centred, inside the screen, each still wide enough to read
    Rectangle t0 = charCardRect(0, 3), t1 = charCardRect(1, 3), t2 = charCardRect(2, 3);
    CHECK(t0.width == t1.width && t1.width == t2.width && t0.width >= 460.0f);
    CHECK(t1.x - (t0.x + t0.width) == CHAR_CARD_GAP_TIGHT && t2.x - (t1.x + t1.width) == CHAR_CARD_GAP_TIGHT);
    CHECK(fabsf((t0.x + t2.x + t2.width) / 2.0f - 800.0f) < 0.5f);
    CHECK(t0.x >= 40.0f && t2.x + t2.width <= 1560.5f);
    // every text piece on every card fits its slot, with the real font metrics
    char buf[8];
    for (int i = 0; i < cm->charCount; i++) {
        CharacterDef *c = &cm->chars[i];
        CHECK(charCardOverflow(c, charCardRect(i, cm->charCount)) == 0);
        const char *crest = charCardCrest(c, buf, sizeof(buf));
        int bytes = 0;
        int cp = GetCodepointNext(crest, &bytes);
        if (c->characterId == CHARACTER_BLANK) {
            CHECK(crest[0] == '\0');  // an empty ring, no glyph
        } else {
            CHECK(cp == (c->characterId == CHARACTER_JIAWEI ? 0x9759 : 0x5146));
            CHECK(uiHasGlyph(FACE_DISPLAY, cp));
        }
        for (int slot = 0; slot < 3; slot++) {
            char name[64], meta[64];
            const char *effect = NULL;
            CHECK(abilityDescParts(characterAbilityDesc(c->characterId, slot), name, sizeof(name), meta, sizeof(meta), &effect));
            CHECK(name[0] != '\0' && effect != NULL && effect[0] != '\0');
            int cost = abilityBaseCost(c->characterId, slot);
            char want[16];
            snprintf(want, sizeof(want), "%d charge", cost);
            if (cost > 0) CHECK(strstr(meta, want) != NULL);  // the card shows the real cost
            else CHECK(strstr(meta, "free") != NULL || strcmp(meta, "passive") == 0);
        }
        char line[256];
        CHECK(characterPassiveLine(c->characterId, 0, line, sizeof(line)));
        CHECK(strncmp(line, "Passive", 7) != 0);
    }
    // a narrow card does overflow, so the check is real
    Rectangle narrow = charCardRect(0, 2);
    narrow.width = 300;
    CHECK(charCardOverflow(&cm->chars[1], narrow) > 0);
    // wrap helper: lines never exceed the width unless one word is wider
    UiLine lines[8];
    const char *txt = "one two three four five six seven eight nine ten";
    int nl = uiWrapText(FACE_UI, txt, TYPE_BODY, 120, lines, 8);
    CHECK(nl > 1 && nl <= 8);
    for (int i = 0; i < nl; i++) {
        char part[64];
        snprintf(part, sizeof(part), "%.*s", lines[i].len, txt + lines[i].start);
        CHECK(uiTextWidth(FACE_UI, part, TYPE_BODY) <= 120.5f);
    }
    CHECK(uiWrapText(FACE_UI, "a\nb", TYPE_BODY, 500, lines, 8) == 2);
    // keyboard: Right/D and Left/A switch (wrapping), Enter plays the selected card
    m->whichMenu = charMenu;
    m->pendingAction = 1;
    scenarioKey(gs, "RIGHT");
    handleCharMenuInput(m);
    CHECK(cm->selected == 1);
    scenarioKey(gs, "D");
    handleCharMenuInput(m);
    CHECK(cm->selected == 2);
    scenarioKey(gs, "D");
    handleCharMenuInput(m);
    CHECK(cm->selected == 0);  // wraps
    scenarioKey(gs, "A");
    handleCharMenuInput(m);
    CHECK(cm->selected == 2);  // wraps back
    scenarioKey(gs, "LEFT");
    handleCharMenuInput(m);
    CHECK(cm->selected == 1);
    scenarioKey(gs, "A");
    handleCharMenuInput(m);
    CHECK(cm->selected == 0);
    scenarioKey(gs, "RIGHT");
    handleCharMenuInput(m);
    int lisa = cm->chars[cm->selected].characterId;
    scenarioKey(gs, "ENTER");
    handleCharMenuInput(m);
    CHECK(m->whichMenu == gamingMenu);
    CHECK(m->pendingAction == 0);
    CHECK(gs->characterId == lisa && lisa == CHARACTER_LISA);
    apShutdown();
    unsetenv("TETORISU_SCENARIO");
    // browsing (no pending match): Enter does not start anything
    m->whichMenu = charMenu;
    scenarioKey(gs, "ENTER");
    handleCharMenuInput(m);
    CHECK(m->whichMenu == charMenu);
    apShutdown();
    unsetenv("TETORISU_SCENARIO");
    freeGameState(gs);
}
static void scenarioLines(GameState *gs, const char *lines) {
    FILE *f = fopen("/tmp/tetorisu_test_keys.txt", "w");
    fputs(lines, f);
    fclose(f);
    setenv("TETORISU_SCENARIO", "/tmp/tetorisu_test_keys.txt", 1);
    apInit();
    apPoll(gs);
}
// W-230: Blank is a third card; picking it (arrow keys, or a click on its card)
// and pressing Play starts the match with Blank's stamina and nothing else.
void test_char_select_can_pick_blank(void) {
    CHECK(fontsLoadMetrics());
    GameState *gs = createGameState();
    MenuState *m = gs->menuState;
    CharMenu *cm = m->charMenu;
    int blank = -1;
    for (int i = 0; i < cm->charCount; i++) if (cm->chars[i].characterId == CHARACTER_BLANK) blank = i;
    CHECK(blank == 2);
    m->whichMenu = charMenu;
    m->pendingAction = 1;
    // a click on the Blank card selects it
    Rectangle r = charCardRect(blank, cm->charCount);
    CHECK(r.x > charCardRect(1, 3).x);
    FILE *f = fopen("/tmp/tetorisu_test_keys.txt", "w");
    fprintf(f, "0 click %d %d\n", (int)(r.x + r.width / 2), (int)(r.y + r.height / 2));
    fclose(f);
    setenv("TETORISU_SCENARIO", "/tmp/tetorisu_test_keys.txt", 1);
    apInit();
    apPoll(gs);
    handleCharMenuInput(m);
    CHECK(cm->selected == blank);
    apShutdown();
    unsetenv("TETORISU_SCENARIO");
    // arrow keys: Left from Jiawei wraps to Blank
    cm->selected = 0;
    scenarioKey(gs, "LEFT");
    handleCharMenuInput(m);
    CHECK(cm->selected == blank);
    scenarioKey(gs, "ENTER");
    handleCharMenuInput(m);
    CHECK(m->whichMenu == gamingMenu && m->pendingAction == 0);
    CHECK(gs->characterId == CHARACTER_BLANK);
    CHECK(gs->staminaMax == BLANK_STAMINA_MAX && gs->staminaRegen == BLANK_STAMINA_REGEN);
    CHECK(gs->damageMultiplier == 1.0f && gs->defenceMultiplier == 1.0f);
    CHECK(gs->stamina == gs->staminaMax);
    apShutdown();
    unsetenv("TETORISU_SCENARIO");
    freeGameState(gs);
}
void test_profile_username_esc_cancels_edit(void) {
    GameState *gs = createGameState();
    MenuState *m = gs->menuState;
    ProfileMenu *pm = m->profileMenu;
    snprintf(pm->username, sizeof(pm->username), "alice");
    pm->usernameLen = 5;
    m->whichMenu = profileMenu;
    profileBeginEdit(pm);
    CHECK(pm->editing);
    CHECK(menuEscBack(m, true) == false);  // Esc belongs to the field while editing
    scenarioLines(gs, "0 type Bob\n");
    profileEditInput(pm);
    CHECK(strcmp(pm->username, "alicebob") == 0);
    profileBeginEdit(pm);  // clicking the field again keeps the original
    scenarioKey(gs, "ESC");
    profileEditInput(pm);
    CHECK(!pm->editing);
    CHECK(strcmp(pm->username, "alice") == 0 && pm->usernameLen == 5);  // Esc restored it
    CHECK(m->whichMenu == profileMenu);
    // Enter keeps the edit
    profileBeginEdit(pm);
    scenarioLines(gs, "0 type x\n");
    profileEditInput(pm);
    scenarioKey(gs, "ENTER");
    profileEditInput(pm);
    CHECK(!pm->editing && strcmp(pm->username, "alicex") == 0);
    // with the field closed, Esc is Back again
    CHECK(menuEscBack(m, true));
    apShutdown();
    unsetenv("TETORISU_SCENARIO");
    freeGameState(gs);
}
void test_text_drawing_without_window_is_a_no_op(void) {
    // Headless (no window, no atlases): every text draw must return quietly,
    // never reach DrawTextEx without a GL context.
    CHECK(!IsWindowReady());
    CHECK(!fontsHaveAtlases());
    uiDrawText(FACE_UI, "hello", (Vector2){ 10, 10 }, TYPE_BODY, WHITE);
    uiDrawText(FACE_DISPLAY, "\u9759", (Vector2){ 10, 10 }, TYPE_HEADING, WHITE);
    uiDrawTextCentered(FACE_UI_BOLD, "Play", (Rectangle){ 0, 0, 300, 64 }, TYPE_HEADING, WHITE);
    uiDrawTabular(FACE_DISPLAY, "00:11", (Vector2){ 0, 0 }, TYPE_HEADING, WHITE);
    uiDrawTabularRight(FACE_UI, "1234", 200, 0, TYPE_BODY, WHITE);
    CHECK(uiTextWidth(FACE_UI, "hello", TYPE_BODY) > 0.0f);  // measuring still works
}
void test_leaving_a_screen_closes_its_prompts(void) {
    GameState *gs = createGameState();
    MenuState *m = gs->menuState;
    // repro: Online -> Join prompt -> Back -> Play Solo -> Esc must work
    m->whichMenu = onlineMenu;
    menuTrackScreen(m);
    m->promptJoin = true;
    CHECK(!menuEscBack(m, true));  // the prompt owns Esc while it is open
    m->whichMenu = mainMenu;       // Back clicked
    menuTrackScreen(m);
    CHECK(!m->promptJoin);
    m->whichMenu = soloMenu;
    menuTrackScreen(m);
    CHECK(menuEscBack(m, true));
    // Host opens the lobby with its prompt in the same click: it must survive
    m->whichMenu = onlineMenu;
    menuTrackScreen(m);
    m->promptHost = true;
    m->whichMenu = lobbyMenu;
    menuTrackScreen(m);
    CHECK(m->promptHost);
    m->whichMenu = onlineMenu;     // leaving the lobby closes it
    menuTrackScreen(m);
    CHECK(!m->promptHost);
    // settings: an open number field or key-bind listen
    m->whichMenu = settingsMenu;
    menuTrackScreen(m);
    m->settingsMenu->editingField = 2;
    m->listeningForBind = true;
    m->whichMenu = mainMenu;
    menuTrackScreen(m);
    CHECK(m->settingsMenu->editingField == -1 && !m->listeningForBind && m->bindTarget == NULL);
    // bot menu number field
    m->whichMenu = botMenu;
    menuTrackScreen(m);
    m->botMenu->editingField = 1;
    m->whichMenu = soloMenu;
    menuTrackScreen(m);
    CHECK(m->botMenu->editingField == -1);
    // profile username edit is cancelled (name restored)
    ProfileMenu *pm = m->profileMenu;
    snprintf(pm->username, sizeof(pm->username), "alice");
    pm->usernameLen = 5;
    m->whichMenu = profileMenu;
    menuTrackScreen(m);
    profileBeginEdit(pm);
    snprintf(pm->username, sizeof(pm->username), "alicezz");
    pm->usernameLen = 7;
    m->whichMenu = onlineMenu;
    menuTrackScreen(m);
    CHECK(!pm->editing && strcmp(pm->username, "alice") == 0 && pm->usernameLen == 5);
    m->whichMenu = soloMenu;
    menuTrackScreen(m);
    CHECK(menuEscBack(m, true));  // nothing stale left anywhere
    freeGameState(gs);
}
void test_esc_mid_match_pauses_instead_of_quitting(void) {
    GameState *gs = createGameState();
    MenuState *m = gs->menuState;
    resetGame(gs);
    m->whichMenu = gamingMenu;
    CHECK(!gs->paused);
    CHECK(!gamingMenuInput(m, false));            // nothing pressed: keep playing
    CHECK(gamingMenuInput(m, true));              // Esc / Back during a live match: pause
    CHECK(gs->paused && m->whichMenu == gamingMenu && m->gamingMenu->pauseFocus == 0);
    scenarioKey(gs, "ESC");
    CHECK(!gamingMenuInput(m, true));             // Esc again resumes (it does not quit)
    CHECK(!gs->paused && m->whichMenu == gamingMenu);
    CHECK(gamingMenuInput(m, true));
    scenarioKey(gs, "ENTER");
    CHECK(!gamingMenuInput(m, false));            // Enter on Resume
    CHECK(!gs->paused && m->whichMenu == gamingMenu);
    // vs bot: pause, Down to "Quit to menu", Enter leaves and stops the bot
    startVsAiGame(gs);
    m->whichMenu = gamingMenu;
    CHECK(gs->botState != NULL);
    CHECK(gamingMenuInput(m, true));
    scenarioKey(gs, "DOWN");
    CHECK(gamingMenuInput(m, false) && m->gamingMenu->pauseFocus == 1 && m->gamingMenu->quit->focused);
    scenarioKey(gs, "ENTER");
    CHECK(!gamingMenuInput(m, false));
    CHECK(m->whichMenu == mainMenu && !gs->paused && gs->botState == NULL);
    apShutdown();
    unsetenv("TETORISU_SCENARIO");
    // after a game over, Back / Esc still leave straight away
    resetGame(gs);
    m->whichMenu = gamingMenu;
    gs->dead = true;
    CHECK(!gamingMenuInput(m, true));
    CHECK(m->whichMenu == mainMenu && !gs->paused);
    // a new game never starts paused
    gs->paused = true;
    resetGame(gs);
    CHECK(!gs->paused);
    // online matches keep Esc disabled
    m->whichMenu = multiplayerMenu;
    CHECK(!menuEscBack(m, true));
    freeGameState(gs);
}
void test_key_bind_esc_cancels_and_is_never_bound(void) {
    GameState *gs = createGameState();
    MenuState *m = gs->menuState;
    m->whichMenu = settingsMenu;
    int bound = KEY_SPACE;
    m->listeningForBind = true;
    m->bindTarget = &bound;
    CHECK(!menuEscBack(m, true));  // Esc goes to the bind prompt, not Back
    scenarioKey(gs, "ESC");
    bindListenInput(m);
    CHECK(bound == KEY_SPACE);     // unchanged: Esc only cancels
    CHECK(!m->listeningForBind && m->bindTarget == NULL);
    m->listeningForBind = true;
    m->bindTarget = &bound;
    scenarioKey(gs, "C");
    bindListenInput(m);
    CHECK(bound == KEY_C && !m->listeningForBind);
    apShutdown();
    unsetenv("TETORISU_SCENARIO");
    freeGameState(gs);
}
static int lanternHudHits(GameState *gs, int w, int h, int *kept) {
    Rectangle keep[FESTIVAL_MAX_AVOID];
    int nk = lanternKeepOut(gs, keep, FESTIVAL_MAX_AVOID);
    FestivalLantern ls[FESTIVAL_MAX_LANTERNS];
    int hits = 0;
    *kept = festivalLanterns(w, h, 0.0f, keep, nk, ls, FESTIVAL_MAX_LANTERNS);
    for (float t = 0.0f; t < 8.0f; t += 0.25f) {
        int n = festivalLanterns(w, h, t, keep, nk, ls, FESTIVAL_MAX_LANTERNS);
        if (n != *kept) hits++;  // lanterns never pop in or out while swinging
        for (int i = 0; i < n; i++) {
            Rectangle body = { ls[i].center.x - ls[i].rx, ls[i].center.y - ls[i].ry, 2 * ls[i].rx, 2 * ls[i].ry };
            for (int k = 0; k < nk; k++)
                if (CheckCollisionRecs(body, keep[k])) hits++;
        }
    }
    // W-150: the keep-out decision uses the full swept reach (rest pose + sway
    // margin), so even the swing envelope of a kept lantern clears the HUD
    int n0 = festivalLanterns(w, h, 0.0f, keep, nk, ls, FESTIVAL_MAX_LANTERNS);
    for (int i = 0; i < n0; i++)
        for (int k = 0; k < nk; k++)
            if (CheckCollisionRecs(festivalLanternReach(&ls[i]), keep[k])) hits++;
    return hits;
}
void test_lanterns_avoid_the_hud(void) {
    GameState *gs = createGameState();
    MenuState *m = gs->menuState;
    Settings *s = gs->settings;
    // vs bot at 1600x900: without keep-outs some lantern hangs over a stamina/garbage bar
    startVsAiGame(gs);
    m->whichMenu = gamingMenu;
    resetGame(gs);
    Rectangle keep[FESTIVAL_MAX_AVOID];
    int nk = lanternKeepOut(gs, keep, FESTIVAL_MAX_AVOID);
    CHECK(nk >= 4);  // Back, timer, two board columns
    Rectangle bars = { (float)s->StartX, s->StartY - 36.0f, s->GridWidth * s->BlockSize, 24 };
    FestivalLantern ls[FESTIVAL_MAX_LANTERNS];
    int all = festivalLanterns(1600, 900, 0.0f, NULL, 0, ls, FESTIVAL_MAX_LANTERNS);
    bool overBars = false;
    for (int i = 0; i < all; i++)
        if (CheckCollisionRecs(festivalLanternReach(&ls[i]), bars)) overBars = true;
    CHECK(overBars);  // the bug-finder's case is real
    int kept = 0;
    // every screen that shows lanterns, at every resolution: no lantern touches the HUD
    // (W-148 adds the online and lobby screens to that set)
    int screens[] = { gamingMenu, multiplayerMenu, charMenu, mainMenu, soloMenu, onlineMenu, lobbyMenu };
    for (int r = 0; r < RESOLUTION_COUNT; r++) {
        s->ScreenWidth = RESOLUTIONS[r][0];
        s->ScreenHeight = RESOLUTIONS[r][1];
        for (int k = 0; k < 7; k++) {
            m->whichMenu = screens[k];
            int hits = lanternHudHits(gs, RESOLUTIONS[r][0], RESOLUTIONS[r][1], &kept);
            if (hits) printf("[lantern hud] %dx%d screen %d: %d hits\n", RESOLUTIONS[r][0], RESOLUTIONS[r][1], screens[k], hits);
            CHECK(hits == 0);
            // an online match fills the top with two boards, the ticker and the duel
            // record, so it may keep few or none; everywhere else it is still a festival
            if (screens[k] != multiplayerMenu) CHECK(kept >= 2);
        }
    }
    // solo (no bot)
    stopVsAiGame(gs);
    s->ScreenWidth = 1600;
    s->ScreenHeight = 900;
    m->whichMenu = gamingMenu;
    CHECK(lanternHudHits(gs, 1600, 900, &kept) == 0 && kept >= 4);
    freeGameState(gs);
}
void test_join_and_host_prompts_are_modal_for_clicks(void) {
    GameState *gs = createGameState();
    MenuState *m = gs->menuState;
    m->whichMenu = onlineMenu;
    // the leaderboard panel lies partly under the Join prompt: that click must not scroll it
    CHECK(CheckCollisionRecs(onlineLeaderboardRect(), PROMPT_PANEL_RECT));
    m->promptJoin = true;
    scenarioLines(gs, "0 click 800 400\n");      // inside the panel
    CHECK(promptOwnsClicks(m, &m->promptJoin));  // the prompt takes it...
    CHECK(m->promptJoin && m->whichMenu == onlineMenu);  // ...and stays open; nothing under it is hit
    scenarioLines(gs, "0 click 1400 420\n");     // outside the panel, over the leaderboard
    CHECK(promptOwnsClicks(m, &m->promptJoin));
    CHECK(!m->promptJoin && m->whichMenu == onlineMenu);  // closes the prompt, nothing else
    scenarioLines(gs, "0 click 1400 420\n");
    CHECK(!promptOwnsClicks(m, &m->promptJoin));  // closed: clicks go to the screen again
    // Host prompt in the lobby: same rule (the copy button is inside the panel)
    m->whichMenu = lobbyMenu;
    m->promptHost = true;
    CHECK(CheckCollisionRecs(lobbyCodeCopyRect(m), PROMPT_PANEL_RECT));
    scenarioLines(gs, "0 click 1200 650\n");
    CHECK(promptOwnsClicks(m, &m->promptHost) && !m->promptHost);
    apShutdown();
    unsetenv("TETORISU_SCENARIO");
    freeGameState(gs);
}
static bool boardFitsWindow(const Settings *s) {
    return s->StartY + s->GridHeight * s->BlockSize + 62 <= s->ScreenHeight;
}
void test_board_always_fits_the_window(void) {
    Settings *s = createSettingsStruct();
    setDefaultSettings(s);
    CHECK(fitBlockSize(s) == 30);  // defaults are untouched
    CHECK(boardFitsWindow(s));
    // 1080x720 with the 10x24 board used to run off the bottom
    applyResolution(s, 0);
    CHECK(s->ScreenWidth == 1080 && s->ScreenHeight == 720);
    CHECK(s->BlockSize < 30 && boardFitsWindow(s));
    applyResolution(s, 1);
    CHECK(s->BlockSize == fitBlockSize(s) && boardFitsWindow(s));  // it never grows back on its own
    // every resolution x a big grid: board, vs-bot row and settings preview all fit
    for (int r = 0; r < RESOLUTION_COUNT; r++) {
        setDefaultSettings(s);
        s->GridWidth = 16;
        s->BlockSize = 40;
        applyResolution(s, r);
        CHECK(boardFitsWindow(s));
        CHECK(settingsPreviewX(s) + s->GridWidth * s->BlockSize + 3 * s->BlockSize + 2 * OUTLINE_THICKNESS + 8 <= 1600);
        CHECK(2 * 260 + 140 + 2 * s->GridWidth * s->BlockSize + 3 * s->BlockSize + 2 * OUTLINE_THICKNESS <= s->ScreenWidth);
    }
    // a hand-edited settings file is clamped on load
    FILE *f = fopen("/tmp/test_fit_settings.txt", "w");
    fprintf(f, "GridWidth=16\nBlockSize=40\n");
    fclose(f);
    loadSettings(s, "/tmp/test_fit_settings.txt");
    CHECK(s->GridWidth == 16 && s->BlockSize == fitBlockSize(s) && s->BlockSize < 40);
    freeSettings(s);
    // the real vs-bot layout at 1600x900 with GridWidth 16: nothing overlaps
    GameState *gs = createGameState();
    Settings *gset = gs->settings;
    gset->GridWidth = 16;
    gset->BlockSize = 40;
    gset->BlockSize = fitBlockSize(gset);
    rebuildBoardLayouts(gs);
    startVsAiGame(gs);
    Rectangle playerNext = previewPanelRect(gs->previewCol);
    Rectangle botHold = holdPanelRect(gs->botState->hold->rect);
    Rectangle botNext = previewPanelRect(gs->botState->previewCol);
    CHECK(gset->StartX - 260 >= 0);
    CHECK(playerNext.x + playerNext.width <= botHold.x);
    CHECK(botNext.x + botNext.width <= gset->ScreenWidth);
    stopVsAiGame(gs);
    freeGameState(gs);
}
void test_login_fields_scroll_and_password_dots_fit(void) {
    CHECK(fontsLoadMetrics());
    GameState *gs = createGameState();
    LoginMenu *lm = gs->menuState->loginMenu;
    float innerW = lm->emailRect.width - 24;
    CHECK(textFieldVisibleStart("alice@example.com", TYPE_BODY, innerW) == 0);  // short: all shown
    const char *longMail = "a.really.long.address.for.testing.overflow.of.the.login.field@example-domain.com";
    CHECK(uiTextWidth(FACE_UI, longMail, TYPE_BODY) > innerW);  // the bug-finder's case
    int start = textFieldVisibleStart(longMail, TYPE_BODY, innerW);
    CHECK(start > 0);
    CHECK(uiTextWidth(FACE_UI, longMail + start, TYPE_BODY) <= innerW);       // the tail fits...
    CHECK(uiTextWidth(FACE_UI, longMail + start - 1, TYPE_BODY) > innerW);    // ...and is as long as can fit
    CHECK(caretX(lm->emailRect, longMail + start, TYPE_BODY) <= lm->emailRect.x + lm->emailRect.width - 12);
    // password: dots, never past the field, caret right after the last dot
    Rectangle pr = lm->passwordRect;
    CHECK(secretDotsX(pr, 0) == pr.x + 12);
    CHECK(secretDotsX(pr, 3) > secretDotsX(pr, 2));
    CHECK(secretDotsX(pr, LOGIN_PASSWORD_MAX - 1) <= pr.x + pr.width - 12);
    freeGameState(gs);
}
void test_match_stops_when_either_side_is_out(void) {
    GameState *gs = createGameState();
    resetGame(gs);
    CHECK(matchLive(gs));                 // solo, alive
    gs->dead = true;
    CHECK(!matchLive(gs));
    startVsAiGame(gs);                    // resets both sides
    CHECK(matchLive(gs));
    gs->dead = true;                      // the player tops out: the bot's clock must stop too
    CHECK(!matchLive(gs));
    gs->dead = false;
    gs->botState->dead = true;            // the bot tops out: the player's clock stops
    CHECK(!matchLive(gs));
    stopVsAiGame(gs);
    CHECK(gs->botState == NULL && matchLive(gs));
    freeGameState(gs);
}
void test_lobby_start_needs_a_peer(void) {
    GameState *gs = createGameState();
    MenuState *m = gs->menuState;
    NetworkState *net = gs->networkState;
    m->whichMenu = lobbyMenu;
    m->isHosting = true;
    net->peerConnected = false;
    CHECK(!lobbyCanStart(m));   // empty lobby: Start is disabled
    net->peerConnected = true;
    CHECK(lobbyCanStart(m));
    m->isHosting = false;       // a joining client never has Start
    CHECK(!lobbyCanStart(m));
    net->peerConnected = false;
    // W-153: the Start button's disabled flag follows lobbyCanStart (draw is a headless no-op)
    m->isHosting = true;
    net->peerConnected = false;
    handleLobbyMenu(m);
    CHECK(m->lobbyMenu->start->disabled);
    net->peerConnected = true;
    handleLobbyMenu(m);
    CHECK(!m->lobbyMenu->start->disabled);
    net->peerConnected = false;
    // the profile Save button is disabled while the username is not 3-16 chars
    ProfileMenu *pm = m->profileMenu;
    pm->usernameLen = 2;
    CHECK(!profileSaveEnabled(pm));
    pm->usernameLen = 5;
    CHECK(profileSaveEnabled(pm));
    pm->usernameLen = PROFILE_USERNAME_MAX + 1;
    CHECK(!profileSaveEnabled(pm));
    freeGameState(gs);
}
static bool rectInside(Rectangle in, Rectangle out) {
    return in.x >= out.x && in.y >= out.y && in.x + in.width <= out.x + out.width && in.y + in.height <= out.y + out.height;
}
// W-146: lanterns are lit, not unlit grey — cream paper bodies (vermilion
// keeps red), a gold additive glow, and a slow +-3 degree pendulum sway.
void test_lanterns_are_lit(void) {
    CHECK(festivalLanternBody(0).r == THEME_VERMILION.r && festivalLanternBody(0).g == THEME_VERMILION.g);
    CHECK(festivalLanternBody(1).r == THEME_GOLD.r && festivalLanternBody(1).b == THEME_GOLD.b);
    CHECK(festivalLanternBody(2).r == THEME_CREAM.r && festivalLanternBody(2).g == THEME_CREAM.g &&
          festivalLanternBody(2).b == THEME_CREAM.b);  // cream paper core, full alpha
    CHECK(festivalLanternBody(2).a == 255);
    CHECK(festivalLanternGlow(0).r == THEME_VERMILION.r);          // red lanterns keep vermilion glow
    CHECK(festivalLanternGlow(1).r == THEME_GOLD.r && festivalLanternGlow(1).b == THEME_GOLD.b);
    CHECK(festivalLanternGlow(2).r == THEME_GOLD.r && festivalLanternGlow(2).b == THEME_GOLD.b);
    // the sway is a slow pendulum of about +-3 degrees: over a full period the
    // body swings only a couple of px sideways
    FestivalLantern a[FESTIVAL_MAX_LANTERNS], b[FESTIVAL_MAX_LANTERNS];
    int n = festivalLanterns(1600, 900, 0.0f, NULL, 0, a, FESTIVAL_MAX_LANTERNS);
    CHECK(n == 14);
    bool moved = false;
    for (float t = 0.0f; t < 8.0f; t += 0.1f) {
        int m = festivalLanterns(1600, 900, t, NULL, 0, b, FESTIVAL_MAX_LANTERNS);
        CHECK(m == n);
        for (int i = 0; i < n; i++) {
            float dx = b[i].center.x - a[i].center.x;
            if (fabsf(dx) > 0.5f) moved = true;
            float cord = b[i].center.y - b[i].hang.y;
            CHECK(fabsf(dx) <= 0.11f * cord + 0.5f);  // +-3 degrees each way vs the t=0 pose
        }
    }
    CHECK(moved);
}
// W-147: the sky gradient tops out at the spec #0E1430 and a plum-indigo glow
// (#2A1E3F) sits just above the rooftops.
void test_sky_palette_matches_visual_direction(void) {
    CHECK(THEME_SKY.r == 0x0E && THEME_SKY.g == 0x14 && THEME_SKY.b == 0x30);
    CHECK(THEME_PLUM_GLOW.r == 0x2A && THEME_PLUM_GLOW.g == 0x1E && THEME_PLUM_GLOW.b == 0x3F);
    CHECK(THEME_SKY_LOW.r < THEME_SKY.r);  // the gradient darkens toward the horizon
    drawFestivalSky(1600, 900);            // headless: safe no-op
}
void test_restyled_screens_fit_and_ghost_reads(void) {
    GameState *gs = createGameState();
    MenuState *m = gs->menuState;
    Rectangle screen = { 0, 0, 1600, 900 };
    // every leaderboard row fits in its panel
    for (int i = 0; i < LEADERBOARD_MAX; i++)
        CHECK(rectInside(leaderboardRowRect(i), onlineLeaderboardRect()));
    // the join code slots sit inside the prompt, side by side, clear of the caption line
    Rectangle prompt = PROMPT_PANEL_RECT;
    for (int i = 0; i < JOIN_CODE_LEN; i++) {
        Rectangle slot = joinCodeSlotRect(i);
        CHECK(rectInside(slot, prompt));
        CHECK(slot.y + slot.height <= prompt.y + prompt.height - 40);
        if (i > 0) CHECK(!CheckCollisionRecs(slot, joinCodeSlotRect(i - 1)));
    }
    // the lobby seats: on screen, apart, and clear of Back and Start
    m->isHosting = true;
    for (int i = 0; i < 2; i++) {
        Rectangle card = lobbyCardRect(i);
        CHECK(rectInside(card, screen));
        CHECK(!CheckCollisionRecs(card, m->lobbyMenu->start->rect));
        CHECK(!CheckCollisionRecs(card, m->lobbyMenu->exit->rect));
    }
    CHECK(!CheckCollisionRecs(lobbyCardRect(0), lobbyCardRect(1)));
    // the key-bind modal is centred
    Rectangle bind = BIND_PANEL_RECT;
    CHECK(rectInside(bind, screen) && fabsf(bind.x + bind.width / 2 - 800) < 0.5f);
    // ghost: the rim reads at the default alpha, the slider still scales it, 0 hides it
    Color piece = THEME_PIECE_T;
    CHECK(ghostOutlineColor(ColorAlpha(piece, 0.0f)).a == 0 && ghostFillColor(ColorAlpha(piece, 0.0f)).a == 0);
    Color rim = ghostOutlineColor(ColorAlpha(piece, 0.5f));
    CHECK(rim.a >= 200);
    CHECK(rim.r >= piece.r && rim.g >= piece.g && rim.b >= piece.b);  // lifted toward white
    int lastA = -1;
    for (int k = 0; k <= 10; k++) {
        Color a = ColorAlpha(piece, k / 10.0f);
        CHECK(ghostOutlineColor(a).a >= lastA);
        CHECK(ghostOutlineColor(a).a >= ghostFillColor(a).a);
        lastA = ghostOutlineColor(a).a;
    }
    freeGameState(gs);
}
// W-148: the online menu uses the same left column as the other menus; the
// account strip and the leaderboard are panels on the right, clear of it.
void test_online_menu_uses_left_column(void) {
    GameState *gs = createGameState();
    MenuState *m = gs->menuState;
    OnlineMenu *om = m->onlineMenu;
    CHECK(om->focus == -1);
    MenuButtonExtend *items[3] = { om->host, om->join, om->profile };
    const char *names[3] = { "Host", "Join", "Profile" };
    for (int i = 0; i < 3; i++) {
        Rectangle r = items[i]->button->rect;
        CHECK(r.x == MENU_COL_X && r.width == MENU_BTN_W && r.height == MENU_BTN_H);
        if (i > 0) CHECK(r.y - items[i - 1]->button->rect.y == MENU_BTN_H + MENU_BTN_GAP);
        CHECK(strcmp(items[i]->button->text, names[i]) == 0);
    }
    Rectangle acc = onlineAccountRect(), board = onlineLeaderboardRect();
    for (int i = 0; i < 3; i++)
        CHECK(!CheckCollisionRecs(items[i]->button->rect, acc) &&
              !CheckCollisionRecs(items[i]->button->rect, board));
    CHECK(!CheckCollisionRecs(acc, board));
    CHECK(acc.x + acc.width <= 1600 && board.x + board.width <= 1600 &&
          board.y + board.height <= 900);
    // keyboard: Down moves the column focus, Enter on Join opens the prompt
    m->whichMenu = onlineMenu;
    scenarioKey(gs, "DOWN");
    CHECK(menuColumnInput(items, 3, &om->focus) == -1 && om->focus == 0);
    scenarioKey(gs, "DOWN");
    CHECK(menuColumnInput(items, 3, &om->focus) == -1 && om->focus == 1);
    scenarioKey(gs, "ENTER");
    CHECK(menuColumnInput(items, 3, &om->focus) == 1);
    apShutdown();
    unsetenv("TETORISU_SCENARIO");
    freeGameState(gs);
}
// W-149: the match stats panel is trimmed to PPS, SENT, COMBO, placed 16-24 px
// from the board; the removed stats (TIME/PIECES/LINES/FINESSE/CHARGE) live on
// in the F3 debug overlay in main.c.
void test_stats_panel_trimmed_to_pps_sent_combo(void) {
    GameState *gs = createGameState();
    Settings *s = gs->settings;
    setDefaultSettings(s);
    CHECK(statsPanelFieldCount() == 3);
    CHECK(strcmp(statsPanelFieldLabel(0), "PPS") == 0);
    CHECK(strcmp(statsPanelFieldLabel(1), "SENT") == 0);
    CHECK(strcmp(statsPanelFieldLabel(2), "COMBO") == 0);
    CHECK(strcmp(statsPanelFieldLabel(3), "") == 0);
    for (int i = 0; i < statsPanelFieldCount(); i++) {
        const char *l = statsPanelFieldLabel(i);
        CHECK(strcmp(l, "TIME") != 0 && strcmp(l, "PIECES") != 0 && strcmp(l, "LINES") != 0 &&
              strcmp(l, "FINESSE") != 0 && strcmp(l, "CHARGE") != 0);
    }
    Rectangle r = statsPanelRect(s->StartX, s);
    float boardW = s->GridWidth * s->BlockSize;
    Rectangle board = { (float)s->StartX, (float)s->StartY, boardW, s->GridHeight * s->BlockSize };
    // W-272: 16-24 px from the lantern meters, which sit between it and the board
    Rectangle candle = staminaMeterRect(s->StartX, s->StartY, s->GridHeight, s);
    float gap = (candle.x - 3.0f) - (r.x + r.width);
    CHECK(gap >= 16.0f && gap <= 24.0f);
    CHECK(s->StartX - (r.x + r.width) <= 24.0f + METER_COLUMN_W);
    CHECK(!CheckCollisionRecs(r, board));
    CHECK(r.x >= 0 && r.y >= 0 && r.x + r.width <= s->ScreenWidth && r.y + r.height <= s->ScreenHeight);
    layoutHold(gs->hold, s);
    layoutPreviewCol(gs->previewCol, s);
    CHECK(!CheckCollisionRecs(r, holdPanelRect(gs->hold->rect)));
    CHECK(!CheckCollisionRecs(r, previewPanelRect(gs->previewCol)));
    // the layout checker uses the same rect for all three panels
    gs->menuState->whichMenu = gamingMenu;
    LayoutElement els[160];
    int n = collectLayoutElements(gs, els, 160);
    int found = 0;
    for (int i = 0; i < n; i++)
        if (strcmp(els[i].name, "player stats") == 0) {
            found++;
            CHECK(CheckCollisionRecs(els[i].rect, r) ||
                  (els[i].rect.x == r.x && els[i].rect.y == r.y &&
                   els[i].rect.width == r.width && els[i].rect.height == r.height));
        }
    CHECK(found == 1);
    freeGameState(gs);
}
// W-152: the match timer's digits sit in fixed-width (tabular) cells, so the
// MM:SS readout never jitters as the seconds tick over.
void test_timer_digits_are_tabular(void) {
    CHECK(fontsLoadMetrics());
    const char *vals[] = { "00:00", "00:01", "09:59", "10:00", "59:59" };
    float w0 = uiTabularWidth(FACE_DISPLAY, vals[0], TYPE_HEADING);
    CHECK(w0 > 0.0f);
    for (int i = 1; i < 5; i++)
        CHECK(uiTabularWidth(FACE_DISPLAY, vals[i], TYPE_HEADING) == w0);
    float cell = uiTabularWidth(FACE_DISPLAY, "0", TYPE_HEADING);
    CHECK(cell > 0.0f);
    CHECK(fabsf(uiTabularWidth(FACE_DISPLAY, "00:00", TYPE_HEADING) -
                (4.0f * cell + uiTabularWidth(FACE_DISPLAY, ":", TYPE_HEADING))) < 0.01f);
    // the timer itself draws through the tabular path (safe headless)
    GameState *gs = createGameState();
    resetGame(gs);
    gs->elapsedTime = 61.0f;
    drawGameTimer(gs);
    freeGameState(gs);
}
// W-153: a disabled button is a desaturated slate with muted cream text, not a
// muddy gold; drawing it headless is a no-op.
void test_disabled_button_look(void) {
    Color fill, line, text;
    uiDisabledButtonColors(&fill, &line, &text);
    int hi = fill.r > fill.g ? (fill.r > fill.b ? fill.r : fill.b) : (fill.g > fill.b ? fill.g : fill.b);
    int lo = fill.r < fill.g ? (fill.r < fill.b ? fill.r : fill.b) : (fill.g < fill.b ? fill.g : fill.b);
    CHECK(hi - lo <= 60);                                   // slate, not saturated gold/brown
    CHECK(!(fill.r > 200 && fill.g > 140 && fill.b < 130)); // not gold
    CHECK(text.r == THEME_CREAM.r && text.g == THEME_CREAM.g && text.b == THEME_CREAM.b);
    CHECK(text.a == (unsigned char)(255 * 0.40f));          // cream at 40%
    CHECK(line.r == THEME_PANEL_LINE.r && line.b == THEME_PANEL_LINE.b);
    GameState *gs = createGameState();
    MenuButton *b = gs->menuState->mainMenu->exit;
    b->disabled = true;
    drawButton(b);  // headless: no draw calls
    CHECK(b->disabled);
    b->disabled = false;
    drawButton(b);
    freeGameState(gs);
}
// W-154: settings key labels and key names are words, not camelCase.
void test_control_labels_are_words(void) {
    Settings *s = createSettingsStruct();
    setDefaultSettings(s);
    SettingsMenu *menu = createSettingsMenu(s, NULL);
    bool sawKey = false;
    for (int i = 0; i < menu->fieldCount; i++) {
        SettingField *f = &menu->fields[i];
        if (f->type != SETTING_KEY) continue;
        sawKey = true;
        for (const char *p = f->label + 1; *p; p++)
            CHECK(!(*p >= 'A' && *p <= 'Z'));  // no camelCase humps after the first letter
    }
    CHECK(sawKey);
    // the Controls rows read as words
    struct { void *target; const char *want; } keys[] = {
        { &s->HardDrop, "Hard drop" }, { &s->SoftDrop, "Soft drop" },
        { &s->MoveLeft, "Move left" }, { &s->MoveRight, "Move right" },
        { &s->RotateLeft, "Rotate left" }, { &s->RotateRight, "Rotate right" },
        { &s->Rotate180, "Rotate 180\u00B0" }, { &s->Hold, "Hold" },
    };
    for (int k = 0; k < 8; k++) {
        bool found = false;
        for (int i = 0; i < menu->fieldCount; i++)
            if (menu->fields[i].type == SETTING_KEY && menu->fields[i].target == keys[k].target) {
                found = true;
                CHECK(strcmp(menu->fields[i].label, keys[k].want) == 0);
            }
        CHECK(found);
    }
    // the bound keys themselves show as words ("Left", not "ArrowLeft")
    CHECK(strcmp(keyDisplayName(s->MoveLeft), "Left") == 0);
    CHECK(strcmp(keyDisplayName(s->MoveRight), "Right") == 0);
    freeSettingsMenu(menu);
    freeSettings(s);
}
// W-156: the red wash over the lower board rows signalled the garbage landing
// zone (danger), so it is kept but subtle — never a strong tint behind the cells.
void test_garbage_wash_is_subtle(void) {
    CHECK(GARBAGE_WASH_ALPHA <= 12);   // subtle danger wash, not a red wash
    CHECK(GARBAGE_WASH_ALPHA > 0);      // still visible as a hint
}

// W-274: the settings tab rail. Display, Graphics, Sound (W-410), Handling, Controls,
// Colours down the left; any key binding opens under Controls, so a row
// added to the bindings block shows up there with no tab code to touch.
void test_settings_tab_rail(void) {
    CHECK(fontsLoadMetrics());
    Settings *s = createSettingsStruct();
    setDefaultSettings(s);
    SettingsMenu *menu = createSettingsMenu(s, NULL);
    const char *want[SETTINGS_TAB_COUNT] = { "Display", "Graphics", "Sound", "Handling", "Controls", "Colours" };
    Rectangle list = settingsListRect();
    for (int t = 0; t < SETTINGS_TAB_COUNT; t++) {
        CHECK(strcmp(settingsTabName(t), want[t]) == 0);
        Rectangle r = settingsTabRect(t);
        CHECK(r.x >= 40 && r.x + r.width < list.x);              // the rail sits left of the list
        CHECK(r.y >= list.y && r.y + r.height <= list.y + list.height);
        if (t > 0) CHECK(r.y >= settingsTabRect(t - 1).y + settingsTabRect(t - 1).height);
        CHECK(uiTextWidth(FACE_UI_BOLD, want[t], TYPE_BODY) <= r.width - 24);
    }
    CHECK(menu->tab == SETTINGS_TAB_DISPLAY);
    // which tab holds what
    struct { const char *label; int tab; } where[] = {
        { "Resolution", SETTINGS_TAB_DISPLAY }, { "Block size", SETTINGS_TAB_DISPLAY },
        { "Voice volume", SETTINGS_TAB_SOUND }, { "Spell voices", SETTINGS_TAB_SOUND },
        { "Sfx volume", SETTINGS_TAB_SOUND }, { "Music volume", SETTINGS_TAB_SOUND },
        { "Preset", SETTINGS_TAB_GRAPHICS }, { "Particle amount", SETTINGS_TAB_GRAPHICS },
        { "Backgrounds", SETTINGS_TAB_GRAPHICS },
        { "Das", SETTINGS_TAB_HANDLING }, { "Arr", SETTINGS_TAB_HANDLING }, { "Finesse sound", SETTINGS_TAB_HANDLING },
        { "Hard drop", SETTINGS_TAB_CONTROLS }, { "Hold", SETTINGS_TAB_CONTROLS },
        { "Ghost alpha", SETTINGS_TAB_COLOURS }, { "Piece symbols", SETTINGS_TAB_COLOURS },
        { "Garbage blink", SETTINGS_TAB_COLOURS },
    };
    for (size_t k = 0; k < sizeof(where) / sizeof(where[0]); k++) {
        bool found = false;
        for (int i = 0; i < menu->fieldCount; i++)
            if (strcmp(menu->fields[i].label, where[k].label) == 0) {
                found = true;
                CHECK(settingsFieldTab(&menu->fields[i]) == where[k].tab);
            }
        CHECK(found);
    }
    // every key binding lands under Controls, whatever its section says
    SettingField probe = { .label = "Restart", .section = "Gameplay", .type = SETTING_KEY, .target = &s->Hold };
    CHECK(settingsFieldTab(&probe) == SETTINGS_TAB_CONTROLS);
    probe.type = SETTING_BOOL;
    probe.section = "Something new";
    CHECK(settingsFieldTab(&probe) == SETTINGS_TAB_DISPLAY);  // unknown sections still show
    // a new binding row appended after createSettingsMenu shows in Controls
    int n = menu->fieldCount;
    CHECK(n < SETTINGS_FIELD_MAX);
    menu->fields[n] = (SettingField){ .label = "New binding", .section = "Controls", .type = SETTING_KEY, .target = &s->Hold };
    menu->fieldCount = n + 1;
    settingsSelectTab(menu, SETTINGS_TAB_CONTROLS);
    layoutFields(menu);
    CHECK(menu->fields[n].rect.height > 0);
    CHECK(menu->fields[n].rect.y + menu->fields[n].rect.height <= list.y + list.height);
    CHECK(menu->fields[n].rect.y > menu->fields[n - 1].rect.y);
    menu->fieldCount = n;
    // section titles: only inside a tab with several sections
    settingsSelectTab(menu, SETTINGS_TAB_DISPLAY);
    int headers = 0;
    for (int i = 0; i < menu->fieldCount; i++)
        if (settingsFieldHasHeader(menu, i)) {
            headers++;
            CHECK(strcmp(menu->fields[i].label, "Resolution") == 0 || strcmp(menu->fields[i].label, "Start X") == 0);
        }
    CHECK(headers == 2);
    settingsSelectTab(menu, SETTINGS_TAB_CONTROLS);
    for (int i = 0; i < menu->fieldCount; i++) CHECK(!settingsFieldHasHeader(menu, i));
    settingsSelectTab(menu, SETTINGS_TAB_SOUND);   // W-410: Sound under Sound needs no title
    for (int i = 0; i < menu->fieldCount; i++) CHECK(!settingsFieldHasHeader(menu, i));
    // Shift+Tab from Display wraps to Colours; each tab keeps its scroll
    settingsSelectTab(menu, SETTINGS_TAB_DISPLAY);
    menu->scroll = 12;
    settingsSelectTab(menu, SETTINGS_TAB_DISPLAY - 1);
    CHECK(menu->tab == SETTINGS_TAB_COLOURS);
    CHECK(menu->scroll == 0);
    settingsSelectTab(menu, SETTINGS_TAB_COLOURS + 1);
    CHECK(menu->tab == SETTINGS_TAB_DISPLAY);
    CHECK(menu->scroll == 12);
    freeSettingsMenu(menu);
    freeSettings(s);
}
