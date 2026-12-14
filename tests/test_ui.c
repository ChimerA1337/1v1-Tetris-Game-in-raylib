#include "test.h"
#include "view/menu.h"
#include "shared/settings.h"
#include "shared/characters.h"
#include <string.h>

void test_settings_menu_covers_all_sections(void) {
    Settings *s = createSettingsStruct();
    loadSettings(s, "data/settings.txt");
    // gameState is only used for the live preview drawing, not by this test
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

// Text-containment regression tests: every popup/label string must fit inside
// its container (measured with the same conservative upper-bound estimator the
// layout code uses). Guards against the "text overflows its box" class of bug.
static void checkPopupFits(const char *title) {
    Settings *s = createSettingsStruct();
    setDefaultSettings(s);
    const char *sub = "click anywhere or press Enter to restart";
    Rectangle panel = endPopupPanel(s, title, sub);
    // panel stays on screen
    CHECK(panel.x >= 0 && panel.x + panel.width <= s->ScreenWidth);
    CHECK(panel.y >= 0 && panel.y + panel.height <= s->ScreenHeight);
    // both text lines fit inside the panel with padding (90px horizontal, 24/88 offsets)
    CHECK(textWidthUpper(title, 40.0f) <= panel.width - 80.0f);
    CHECK(textWidthUpper(sub, 18.0f) <= panel.width - 80.0f);
    CHECK(24.0f + 40.0f <= panel.height - 60.0f); // title row
    CHECK(88.0f + 18.0f <= panel.height);          // sub row
    freeSettings(s);
}

void test_popup_text_fits_panel(void) {
    checkPopupFits("GAME OVER");
    checkPopupFits("YOU WIN!");
}

void test_character_descriptions_exist_and_fit(void) {
    CHECK(characterDescription(0) == NULL); // custom characters have no preset text
    for (int id = 1; id <= predefinedCharacterCount(); id++) {
        const char *d = characterDescription(id);
        CHECK(d != NULL && d[0] != '\0');
        // every line must fit the 1040px description area at 16px, and all
        // lines must fit the 150px-high area (20px per line)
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
