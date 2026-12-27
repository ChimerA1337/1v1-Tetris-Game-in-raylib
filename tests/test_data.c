#include "test.h"
#include <math.h>
#include "shared/settings.h"
#include "shared/characters.h"
#include <stdio.h>
void test_committed_characters_file_is_roster_only(void) {
    CharacterDef chars[MAX_CHARACTERS];
    int n = loadCharacters(chars, MAX_CHARACTERS);
    CHECK(n == predefinedCharacterCount());
    for (int i = 0; i < n; i++)
        CHECK(chars[i].characterId > 0);
}
void test_settings_round_trip(void) {
    Settings *s = createSettingsStruct();
    loadSettings(s, "data/settings.txt");
    CHECK(s->GridWidth == 10);
    CHECK(s->GridHeight == 24);
    CHECK(s->Hold == 67);
    s->BlockSize = 27;  // must fit the window, or load clamps it (W-140)
    s->GhostMinoAlpha = 0.37f;
    saveSettings(s, "/tmp/test_settings_out.txt");
    Settings *s2 = createSettingsStruct();
    loadSettings(s2, "/tmp/test_settings_out.txt");
    CHECK(s2->BlockSize == 27);
    CHECK(fabsf(s2->GhostMinoAlpha - 0.37f) < 0.001f);
    freeSettings(s);
    freeSettings(s2);
}
void test_missing_file_falls_back_to_defaults(void) {
    Settings *s = createSettingsStruct();
    loadSettings(s, "/tmp/definitely_missing_settings.txt");
    Settings *d = createSettingsStruct();
    setDefaultSettings(d);
    CHECK(s->BlockSize == d->BlockSize);
    CHECK(s->Hold == d->Hold);
    CHECK(s->GridHeight == d->GridHeight);
    freeSettings(s);
    freeSettings(d);
}
void test_corrupt_file_falls_back_to_defaults(void) {
    FILE *f = fopen("/tmp/corrupt_settings.txt", "w");
    fprintf(f, "this is not = valid\n@@@\nGridWidth=banana\n");
    fclose(f);
    Settings *s = createSettingsStruct();
    loadSettings(s, "/tmp/corrupt_settings.txt");
    Settings *d = createSettingsStruct();
    setDefaultSettings(d);
    CHECK(s->GridHeight == d->GridHeight);
    CHECK(s->Hold == d->Hold);
    freeSettings(s);
    freeSettings(d);
}
