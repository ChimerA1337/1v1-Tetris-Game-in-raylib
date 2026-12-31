// W-460: rebindable ability keys (Ability1..3), the slow-soft-drop bind,
// swap-on-conflict in the bind prompt and the labels that show the bound keys.
#include "test.h"
#include "raylib.h"
#include "shared/settings.h"
#include "shared/characters.h"
#include "shared/audio.h"
#include "shared/definitions.h"
#include "controller/input.h"
#include "controller/autopilot.h"
#include "model/gameState.h"
#include "model/tetorisuLogic.h"
#include "model/minos.h"
#include "view/block.h"
#include "view/menu.h"
#include "view/stats.h"
#include "view/fonts.h"
#include <stdio.h>
#include <string.h>

#define AK_SCENARIO "/tmp/tetorisu_test_abilitykeys.txt"
static void akScenario(GameState *gs, const char *lines) {
    FILE *f = fopen(AK_SCENARIO, "w");
    fputs(lines, f);
    fclose(f);
    setenv("TETORISU_SCENARIO", AK_SCENARIO, 1);
    apInit();
    apPoll(gs);
    uiNewFrame();
}
static void akScenarioEnd(void) {
    apShutdown();
    unsetenv("TETORISU_SCENARIO");
    remove(AK_SCENARIO);
}
static int queued(GameState *gs, InputAction a) {
    int n = 0;
    for (int i = 0; i < gs->inputQueueLen; i++) n += gs->inputQueue[i] == a;
    return n;
}

void test_ability_binds_defaults_and_round_trip(void) {
    Settings *s = createSettingsStruct();
    setDefaultSettings(s);
    CHECK(s->Ability1 == KEY_A && s->Ability2 == KEY_S && s->Ability3 == KEY_D);
    CHECK(s->SlowDrop == KEY_LEFT_SHIFT);
    CHECK(abilityKey(s, 0) == KEY_A && abilityKey(s, 1) == KEY_S && abilityKey(s, 2) == KEY_D);
    // the committed settings file carries the defaults
    Settings *c = createSettingsStruct();
    loadSettings(c, "data/settings.txt");
    CHECK(c->Ability1 == KEY_A && c->Ability2 == KEY_S && c->Ability3 == KEY_D && c->SlowDrop == KEY_LEFT_SHIFT);
    freeSettings(c);
    // save / load keeps remapped keys
    const char *path = "/tmp/tetorisu_test_abilitykeys_settings.txt";
    s->Ability1 = KEY_Q;
    s->Ability2 = KEY_W;
    s->Ability3 = KEY_E;
    s->SlowDrop = KEY_LEFT_CONTROL;
    saveSettings(s, path);
    Settings *t = createSettingsStruct();
    loadSettings(t, path);
    CHECK(t->Ability1 == KEY_Q && t->Ability2 == KEY_W && t->Ability3 == KEY_E);
    CHECK(t->SlowDrop == KEY_LEFT_CONTROL);
    CHECK(t->HardDrop == s->HardDrop && t->Hold == s->Hold);
    // an old file without the new keys reads the defaults, other keys intact
    FILE *f = fopen(path, "w");
    fputs("HardDrop=265\nHold=88\nRotateRight=67\n", f);
    fclose(f);
    loadSettings(t, path);
    CHECK(t->Ability1 == KEY_A && t->Ability2 == KEY_S && t->Ability3 == KEY_D);
    CHECK(t->SlowDrop == KEY_LEFT_SHIFT);
    CHECK(t->Hold == KEY_X && t->RotateRight == KEY_C);
    remove(path);
    // settingsBind lists every key row of the Controls tab, once
    SettingsMenu *menu = createSettingsMenu(s, NULL);
    int keyRows = 0;
    for (int i = 0; i < menu->fieldCount; i++) {
        if (menu->fields[i].type != SETTING_KEY) continue;
        int hits = 0;
        for (int b = 0; b < SETTINGS_BIND_COUNT; b++) hits += settingsBind(s, b) == menu->fields[i].target;
        CHECK(hits == 1);
        keyRows++;
    }
    CHECK(keyRows == SETTINGS_BIND_COUNT);
    CHECK(settingsBind(s, SETTINGS_BIND_COUNT) == NULL && settingsBind(s, -1) == NULL);
    freeSettingsMenu(menu);
    freeSettings(t);
    freeSettings(s);
}

// the Controls rows: Ability 1..3 right after Rotate 180, Slow soft drop after Soft drop
void test_ability_bind_rows_in_controls(void) {
    Settings *s = createSettingsStruct();
    setDefaultSettings(s);
    SettingsMenu *menu = createSettingsMenu(s, NULL);
    int rot = -1, a1 = -1, a2 = -1, a3 = -1, soft = -1, slow = -1;
    for (int i = 0; i < menu->fieldCount; i++) {
        SettingField *f = &menu->fields[i];
        if (f->target == &s->Rotate180) rot = i;
        if (f->target == &s->Ability1) a1 = i;
        if (f->target == &s->Ability2) a2 = i;
        if (f->target == &s->Ability3) a3 = i;
        if (f->target == &s->SoftDrop) soft = i;
        if (f->target == &s->SlowDrop) slow = i;
    }
    CHECK(rot >= 0 && a1 == rot + 1 && a2 == rot + 2 && a3 == rot + 3);
    CHECK(soft >= 0 && slow == soft + 1);
    CHECK(strcmp(menu->fields[a1].label, "Ability 1") == 0);
    CHECK(strcmp(menu->fields[a2].label, "Ability 2") == 0);
    CHECK(strcmp(menu->fields[a3].label, "Ability 3") == 0);
    CHECK(strcmp(menu->fields[slow].label, "Slow soft drop") == 0);
    int rows[] = { a1, a2, a3, slow };
    for (int k = 0; k < 4; k++) {
        CHECK(menu->fields[rows[k]].type == SETTING_KEY);
        CHECK(strcmp(menu->fields[rows[k]].section, "Controls") == 0);
        CHECK(settingsFieldTab(&menu->fields[rows[k]]) == SETTINGS_TAB_CONTROLS);
    }
    freeSettingsMenu(menu);
    freeSettings(s);
}

// The Controls tab fits its list at every resolution Settings offers (the UI is
// fixed-pixel from the top-left), rows stay readable, labels and key names fit.
void test_controls_tab_fits_every_resolution(void) {
    CHECK(fontsLoadMetrics());
    Settings *s = createSettingsStruct();
    setDefaultSettings(s);
    SettingsMenu *menu = createSettingsMenu(s, NULL);
    Rectangle list = settingsListRect();
    const char *longest[] = { "Num Enter", "Backspace", "R Super", "R Shift", "Space" };
    for (int r = 0; r < RESOLUTION_COUNT; r++) {
        applyResolution(s, r);
        CHECK(list.y + list.height <= (float)s->ScreenHeight);
        CHECK(list.x + list.width <= (float)s->ScreenWidth);
        Rectangle bind = BIND_PANEL_RECT;
        CHECK(bind.y + bind.height <= (float)s->ScreenHeight && bind.x + bind.width <= (float)s->ScreenWidth);
        settingsSelectTab(menu, SETTINGS_TAB_CONTROLS);
        menu->scroll = 0;
        float content = layoutFields(menu);
        CHECK(content <= list.height);
        int shown = 0;
        float lastBottom = list.y;
        for (int i = 0; i < menu->fieldCount; i++) {
            Rectangle fr = menu->fields[i].rect;
            if (fr.height <= 0) continue;
            shown++;
            CHECK(fr.y >= list.y && fr.y + fr.height <= list.y + list.height);
            CHECK(fr.x >= list.x && fr.x + fr.width <= list.x + list.width);
            CHECK(fr.height >= SETTINGS_ROW_H_MIN && fr.height >= TYPE_BODY + 8);
            CHECK(fr.y >= lastBottom - 0.01f);   // rows never overlap
            lastBottom = fr.y + fr.height;
            // the label ends before the value column; the longest key names fit the row
            CHECK(10 + uiTextWidth(FACE_UI, menu->fields[i].label, TYPE_BODY) < 250 - 8);
            if (menu->fields[i].type == SETTING_KEY)
                for (int k = 0; k < 5; k++) CHECK(250 + uiTextWidth(FACE_UI, longest[k], TYPE_BODY) < fr.width);
        }
        CHECK(shown == 15);   // 14 key binds and Mute opponent chat
    }
    // the other tabs keep their full row height
    settingsSelectTab(menu, SETTINGS_TAB_HANDLING);
    layoutFields(menu);
    for (int i = 0; i < menu->fieldCount; i++)
        if (menu->fields[i].rect.height > 0) CHECK(menu->fields[i].rect.height == 34.0f);
    freeSettingsMenu(menu);
    freeSettings(s);
}

void test_ability_input_uses_bound_keys(void) {
    GameState *gs = createGameState();
    resetGame(gs);
    gs->menuState->whichMenu = gamingMenu;
    gs->characterId = CHARACTER_LISA;
    CHECK(characterHasAbilities(gs->characterId));
    gs->countdown = 0;
    Settings *s = gs->settings;
    akScenario(gs, "");
    // the defaults: A / S / D
    gs->inputQueueLen = 0;
    akScenario(gs, "0 key A\n0 key S\n0 key D\n");
    pollInputEvents(gs);
    CHECK(queued(gs, INPUT_ABILITY_A) == 1 && queued(gs, INPUT_ABILITY_S) == 1 && queued(gs, INPUT_ABILITY_D) == 1);
    // remapped: Q / W / E fire them, A / S / D no longer do
    s->Ability1 = KEY_Q;
    s->Ability2 = KEY_W;
    s->Ability3 = KEY_E;
    gs->inputQueueLen = 0;
    akScenario(gs, "0 key A\n0 key S\n0 key D\n");
    pollInputEvents(gs);
    CHECK(gs->inputQueueLen == 0);
    akScenario(gs, "0 key E\n");
    pollInputEvents(gs);
    CHECK(gs->inputQueueLen == 1 && gs->inputQueue[0] == INPUT_ABILITY_D);
    gs->inputQueueLen = 0;
    akScenario(gs, "0 key Q\n0 key W\n");
    pollInputEvents(gs);
    CHECK(queued(gs, INPUT_ABILITY_A) == 1 && queued(gs, INPUT_ABILITY_S) == 1 && gs->inputQueueLen == 2);
    // a freed letter can be a move key: A moves left and fires nothing else
    s->MoveLeft = KEY_A;
    gs->inputQueueLen = 0;
    akScenario(gs, "0 key A\n");
    pollInputEvents(gs);
    CHECK(gs->inputQueueLen == 1 && gs->inputQueue[0] == INPUT_MOVE_LEFT);
    s->MoveLeft = KEY_LEFT;
    // the gates are unchanged: no abilities in the countdown, when dead, or for a character without any
    gs->inputQueueLen = 0;
    gs->countdown = 1.0f;
    akScenario(gs, "0 key Q\n");
    pollInputEvents(gs);
    CHECK(gs->inputQueueLen == 0);
    gs->countdown = 0;
    gs->characterId = CHARACTER_BLANK;
    if (!characterHasAbilities(gs->characterId)) {
        akScenario(gs, "0 key Q\n");
        pollInputEvents(gs);
        CHECK(gs->inputQueueLen == 0);
    }
    // the queued ability goes through applyInputAction like before (cooldown starts)
    gs->characterId = CHARACTER_LISA;
    gs->abilityCharge = 1000.0f;
    gs->cooldownS = 0;
    gs->inputQueueLen = 0;
    akScenario(gs, "0 key W\n");
    pollInputEvents(gs);
    processInputsFixed(gs, FIXED_DT);
    CHECK(gs->inputQueueLen == 0);
    CHECK(gs->cooldownS > 0);
    akScenarioEnd();
    freeGameState(gs);
}

void test_slow_drop_bind(void) {
    GameState *gs = createGameState();
    resetGame(gs);
    gs->menuState->whichMenu = gamingMenu;
    gs->countdown = 0;
    Settings *s = gs->settings;
    akScenario(gs, "");
    // default Left Shift; the right Shift works too while nothing else holds it
    akScenario(gs, "0 keydown LSHIFT\n0 keydown DOWN\n");
    pollInputEvents(gs);
    CHECK(gs->shiftHeld && gs->softHeld);
    CHECK(queued(gs, INPUT_SOFT_DROP) == 0);   // the held slow drop does not snap the piece down
    akScenario(gs, "0 keyup LSHIFT\n0 keyup DOWN\n0 keydown RSHIFT\n");
    pollInputEvents(gs);
    CHECK(gs->shiftHeld);
    s->Hold = KEY_RIGHT_SHIFT;                  // ...but not once it is bound to something else
    pollInputEvents(gs);
    CHECK(!gs->shiftHeld);
    s->Hold = KEY_C;
    akScenario(gs, "0 keyup RSHIFT\n");
    pollInputEvents(gs);
    CHECK(!gs->shiftHeld);
    // rebound to Ctrl: Shift no longer slow-drops, Ctrl does
    s->SlowDrop = KEY_LEFT_CONTROL;
    akScenario(gs, "0 keydown LSHIFT\n");
    pollInputEvents(gs);
    CHECK(!gs->shiftHeld);
    gs->inputQueueLen = 0;
    akScenario(gs, "0 keyup LSHIFT\n0 keydown LCTRL\n0 keydown DOWN\n0 key DOWN\n");
    pollInputEvents(gs);
    CHECK(gs->shiftHeld && gs->softHeld);
    CHECK(queued(gs, INPUT_SOFT_DROP) == 0);
    // the slow drop itself is unchanged: SLOW_DROP_RATE rows a second, one bead each
    int y0 = gs->mino->anchor->y;
    int beads = slowDropRequestCount();
    processInputsFixed(gs, 0.5f / SLOW_DROP_RATE);
    CHECK(gs->mino->anchor->y == y0);
    processInputsFixed(gs, 0.5f / SLOW_DROP_RATE + 0.0001f);
    CHECK(gs->mino->anchor->y == y0 + 1);
    CHECK(slowDropRequestCount() == beads + 1);
    processInputsFixed(gs, 2.0f / SLOW_DROP_RATE);
    CHECK(gs->mino->anchor->y == y0 + 3);
    CHECK(slowDropRequestCount() == beads + 3);
    // the autopilot reads the same bind
    akScenario(gs, "0 keyup LCTRL\n0 keyup DOWN\n0 keydown LSHIFT\n");
    CHECK(!gs->shiftHeld);
    akScenario(gs, "0 keyup LSHIFT\n0 keydown LCTRL\n");
    CHECK(gs->shiftHeld);
    akScenario(gs, "0 keyup LCTRL\n");   // the autopilot's held keys outlive the scenario
    CHECK(!gs->shiftHeld && !apHeld(KEY_LEFT_CONTROL));
    akScenarioEnd();
    freeGameState(gs);
}

// a key already bound elsewhere swaps; both rows flash; Esc still cancels
void test_bind_swap_on_conflict(void) {
    GameState *gs = createGameState();
    MenuState *m = gs->menuState;
    SettingsMenu *menu = m->settingsMenu;
    Settings *s = menu->settings;
    setDefaultSettings(s);
    int a1 = -1, rl = -1, hd = -1, hold = -1, chat = -1;
    for (int i = 0; i < menu->fieldCount; i++) {
        if (menu->fields[i].target == &s->Ability1) a1 = i;
        if (menu->fields[i].target == &s->RotateLeft) rl = i;
        if (menu->fields[i].target == &s->HardDrop) hd = i;
        if (menu->fields[i].target == &s->Hold) hold = i;
        if (menu->fields[i].target == &s->ChatKey) chat = i;
    }
    CHECK(a1 >= 0 && rl >= 0 && hd >= 0 && hold >= 0 && chat >= 0);
    // Ability 1 takes Z from Rotate left, which gets A
    CHECK(settingsBindKey(menu, &s->Ability1, KEY_Z) == 1);
    CHECK(s->Ability1 == KEY_Z && s->RotateLeft == KEY_A);
    CHECK(menu->bindFlash[a1] > 0 && menu->bindFlash[rl] > 0);
    for (int i = 0; i < menu->fieldCount; i++)
        if (i != a1 && i != rl) CHECK(menu->bindFlash[i] == 0);
    // the flash fades out
    settingsBindFlashStep(menu, BIND_SWAP_FLASH / 2);
    CHECK(menu->bindFlash[a1] > 0 && menu->bindFlash[a1] < BIND_SWAP_FLASH);
    settingsBindFlashStep(menu, BIND_SWAP_FLASH);
    CHECK(menu->bindFlash[a1] == 0 && menu->bindFlash[rl] == 0);
    // the screenshot pose: a swap's flash starts that old and holds
    settingsBindFlashPose(300);
    CHECK(settingsBindKey(menu, &s->Ability1, KEY_A) == 1);   // back: Rotate left gets Z again
    CHECK(s->Ability1 == KEY_A && s->RotateLeft == KEY_Z);
    CHECK(menu->bindFlash[a1] > BIND_SWAP_FLASH - 0.31f && menu->bindFlash[a1] < BIND_SWAP_FLASH - 0.29f);
    settingsBindFlashStep(menu, 5.0f);
    CHECK(menu->bindFlash[a1] > 0 && menu->bindFlash[rl] > 0);
    settingsBindFlashPose(-1);
    settingsBindFlashStep(menu, 5.0f);
    CHECK(menu->bindFlash[a1] == 0 && menu->bindFlash[rl] == 0);
    // not only abilities: Hard drop takes C from Hold
    CHECK(settingsBindKey(menu, &s->HardDrop, KEY_C) == 1);
    CHECK(s->HardDrop == KEY_C && s->Hold == KEY_SPACE);
    CHECK(menu->bindFlash[hd] > 0 && menu->bindFlash[hold] > 0);
    settingsBindFlashStep(menu, 10.0f);
    // a free key just binds, no flash; the same key again changes nothing
    CHECK(settingsBindKey(menu, &s->ChatKey, KEY_Y) == 0);
    CHECK(s->ChatKey == KEY_Y && menu->bindFlash[chat] == 0);
    CHECK(settingsBindKey(menu, &s->ChatKey, KEY_Y) == 0 && menu->bindFlash[chat] == 0);
    // any sequence of binds keeps every key unique (old file duplicates resolve too)
    s->Ability2 = s->MoveLeft;   // a duplicate, as an old file could carry
    settingsBindKey(menu, &s->MoveLeft, KEY_Q);
    CHECK(s->MoveLeft == KEY_Q && s->Ability2 == KEY_LEFT);
    int keys[] = { KEY_A, KEY_S, KEY_D, KEY_Z, KEY_X, KEY_LEFT, KEY_SPACE, KEY_C, KEY_V, KEY_LEFT_SHIFT };
    for (int step = 0; step < 60; step++) {
        int b = (step * 7) % SETTINGS_BIND_COUNT;
        settingsBindKey(menu, settingsBind(s, b), keys[(step * 3) % 10]);
        for (int i = 0; i < SETTINGS_BIND_COUNT; i++)
            for (int j = i + 1; j < SETTINGS_BIND_COUNT; j++)
                CHECK(*settingsBind(s, i) != *settingsBind(s, j));
    }
    // through the bind prompt: a taken key swaps, Esc cancels and swaps nothing
    setDefaultSettings(s);
    settingsBindFlashStep(menu, 10.0f);
    m->whichMenu = settingsMenu;
    m->listeningForBind = true;
    m->bindTarget = &s->Ability3;
    akScenario(gs, "0 key X\n");
    bindListenInput(m);
    CHECK(s->Ability3 == KEY_X && s->RotateRight == KEY_D);
    CHECK(!m->listeningForBind && m->bindTarget == NULL);
    m->listeningForBind = true;
    m->bindTarget = &s->Ability3;
    akScenario(gs, "0 key ESC\n");
    bindListenInput(m);
    CHECK(s->Ability3 == KEY_X && s->RotateRight == KEY_D);
    CHECK(!m->listeningForBind && m->bindTarget == NULL);
    // no settings menu (a bare slot): the key is just set
    int bare = KEY_SPACE;
    CHECK(settingsBindKey(NULL, &bare, KEY_C) == 0 && bare == KEY_C);
    CHECK(settingsBindKey(menu, NULL, KEY_C) == 0);
    akScenarioEnd();
    freeGameState(gs);
}

// the ability bar and the character cards show the bound key's name
void test_ability_labels_show_bound_key(void) {
    CHECK(fontsLoadMetrics());
    Settings *s = createSettingsStruct();
    setDefaultSettings(s);
    CHECK(strcmp(abilityKeyLabel(NULL, 0), "A") == 0);
    CHECK(strcmp(abilityKeyLabel(NULL, 1), "S") == 0);
    CHECK(strcmp(abilityKeyLabel(NULL, 2), "D") == 0);
    CHECK(strcmp(abilityKeyLabel(s, 0), "A") == 0 && strcmp(abilityKeyLabel(s, 2), "D") == 0);
    s->Ability1 = KEY_Q;
    s->Ability2 = KEY_SPACE;
    s->Ability3 = KEY_F5;
    CHECK(strcmp(abilityKeyLabel(s, 0), "Q") == 0);
    CHECK(strcmp(abilityKeyLabel(s, 1), "Space") == 0);
    CHECK(strcmp(abilityKeyLabel(s, 2), "F5") == 0);
    s->Ability3 = KEY_KP_3;
    CHECK(strcmp(abilityKeyLabel(s, 2), "Num 3") == 0);
    CHECK(strcmp(keyDisplayName(KEY_LEFT_SHIFT), "Shift") == 0);
    CHECK(strcmp(keyDisplayName(KEY_RIGHT_SHIFT), "R Shift") == 0);
    CHECK(strcmp(keyDisplayName(KEY_COMMA), ",") == 0);
    s->Ability1 = KEY_BACKSPACE;   // the box corner shortens the longest names
    CHECK(strcmp(abilityKeyLabel(s, 0), "Bksp") == 0 && strcmp(keyDisplayName(KEY_BACKSPACE), "Backspace") == 0);
    // every key raylib knows has a non-empty name (no NULL from GetKeyName, nothing blank on the web)
    for (int k = 1; k <= KEY_KB_MENU; k++) {
        const char *n = keyDisplayName(k);
        CHECK(n != NULL && n[0] != '\0');
    }
    // in the ability bar (also Jiawei's A box, up to its undo count) and on the
    // character cards: a letter keeps its old spot and size; any name fits
    // inside the box, and one wider than a letter stays above the icon
    Rectangle box = { 100, 200, 52, 52 };
    Rectangle icon = abilityIconBounds(box);
    float undoX = 52 - 6 - uiTextWidth(FACE_UI_BOLD, "3", 12.0f);
    float size;
    Rectangle a = abilityKeyLabelRect(box, "A", ABILITY_KEY_INSET_BAR, 0, &size);
    CHECK(a.x == box.x + 8 && a.y == box.y + 7 && size == TYPE_CAPTION);
    a = abilityKeyLabelRect(box, "A", ABILITY_KEY_INSET_CARD, 0, &size);
    CHECK(a.x == box.x + 5 && a.y == box.y + 4 && size == TYPE_CAPTION);
    for (int k = 1; k <= KEY_KB_MENU; k++) {
        s->Ability1 = k;
        const char *n = abilityKeyLabel(s, 0);
        CHECK(n != NULL && n[0] != '\0');
        if (strncmp(n, "Key ", 4) == 0) continue;   // unnamed codes: no real key sends them
        for (int j = 0; j < 3; j++) {
            Vector2 inset = j == 2 ? ABILITY_KEY_INSET_CARD : ABILITY_KEY_INSET_BAR;
            float limit = j == 1 ? undoX : 0;
            Rectangle lr = abilityKeyLabelRect(box, n, inset, limit, &size);
            CHECK(size >= ABILITY_KEY_MIN_SIZE && size <= TYPE_CAPTION);
            CHECK(lr.x >= box.x + 2 && lr.y >= box.y + 2);
            float right = limit > 0 ? box.x + limit - 3 : box.x + box.width - inset.x;
            if (lr.x + lr.width > right + 0.5f) printf("[ability key] %s too wide (%d)\n", n, j);
            CHECK(lr.x + lr.width <= right + 0.5f);
            bool overIcon = lr.x + lr.width > box.x + box.width / 2 - 6;
            if (overIcon && lr.y + lr.height > icon.y - 0.5f) printf("[ability key] %s over the icon (%d)\n", n, j);
            if (overIcon) CHECK(lr.y + lr.height <= icon.y - 0.5f);
        }
    }
    freeSettings(s);
}
