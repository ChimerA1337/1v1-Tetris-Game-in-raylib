#include "test.h"
#include "view/menu.h"
#include "shared/settings.h"

void test_settings_menu_covers_all_sections(void) {
    Settings *s = createSettingsStruct();
    loadSettings(s, "data/settings.txt");
    // gameState is only used for the live preview drawing, not by this test
    SettingsMenu *menu = createSettingsMenu(s, NULL);
    CHECK(menu->fieldCount == 35);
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
