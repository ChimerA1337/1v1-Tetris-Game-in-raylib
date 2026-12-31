// W-410: the menu theme. The fades and gains are pure; these run without an
// audio device.
#include "test.h"
#include "shared/music.h"
#include "shared/settings.h"
#include "view/menu.h"
#include "raylib.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static bool near(float a, float b) { return fabsf(a - b) < 1e-4f; }
// runs the fader for `seconds` in 1/120 s frames; returns how many START/RESTART
static int runFader(MusicFader *f, int menu, float level, float seconds, MusicCmd *last) {
    int starts = 0;
    int frames = (int)lroundf(seconds * 120.0f);
    for (int i = 0; i < frames; i++) {
        MusicCmd c = musicFaderStep(f, menu, level, 1.0f / 120.0f, true);
        if (c == MUSIC_CMD_START || c == MUSIC_CMD_RESTART) starts++;
        if (c != MUSIC_CMD_NONE && last) *last = c;
    }
    return starts;
}

void test_music_plays_on_menus_only(void) {
    const int menus[] = { mainMenu, soloMenu, botMenu, onlineMenu, lobbyMenu, settingsMenu,
                          charMenu, createMenu, mpCharMenu, loginMenu, profileMenu };
    for (size_t i = 0; i < sizeof(menus) / sizeof(menus[0]); i++) {
        CHECK(musicScreenIsMenu(menus[i]));
        CHECK(near(musicTargetGain(menus[i], 60), 0.50f * 0.60f));
    }
    // the match screens hold the countdown, the round end and the results card
    CHECK(!musicScreenIsMenu(gamingMenu) && !musicScreenIsMenu(multiplayerMenu));
    CHECK(musicTargetGain(gamingMenu, 100) == 0.0f);
    CHECK(musicTargetGain(multiplayerMenu, 60) == 0.0f);
    // the gain scale: 0.50 x level/100, so 60 (0.30) still sits under the 1.0 SFX
    CHECK(near(musicLevelGain(100), MUSIC_GAIN_SCALE));
    CHECK(near(musicLevelGain(60), 0.30f));
    CHECK(musicLevelGain(60) < 0.5f);
    CHECK(musicLevelGain(0) == 0.0f && musicLevelGain(-5) == 0.0f);
    CHECK(near(musicLevelGain(400), MUSIC_GAIN_SCALE));
    CHECK(musicLevelGain(NAN) == 0.0f);
}

void test_music_fade_durations(void) {
    CHECK(near(MUSIC_FADE_OUT_S, 0.6f) && near(MUSIC_FADE_IN_S, 1.0f));
    CHECK(near(musicFadeStep(0.0f, true, 0.5f), 0.5f));
    CHECK(near(musicFadeStep(0.0f, true, 1.0f), 1.0f));
    CHECK(near(musicFadeStep(0.9f, true, 1.0f), 1.0f));       // held at 1
    CHECK(near(musicFadeStep(1.0f, false, 0.3f), 0.5f));
    CHECK(musicFadeStep(1.0f, false, 0.6f) == 0.0f);
    CHECK(musicFadeStep(0.2f, false, 5.0f) == 0.0f);          // held at 0
    CHECK(near(musicFadeStep(0.4f, true, -1.0f), 0.4f));      // a negative dt is no time
    // boot on the main menu: START, then it reaches full gain at 1.0 s, not before
    MusicFader f = { 0 };
    MusicCmd last = MUSIC_CMD_NONE;
    CHECK(runFader(&f, mainMenu, 60, 0.5f, &last) == 1 && last == MUSIC_CMD_START);
    CHECK(f.streaming && f.envelope > 0.45f && f.envelope < 0.55f);
    runFader(&f, mainMenu, 60, 0.5f, NULL);
    CHECK(near(f.envelope, 1.0f));
    CHECK(near(musicFaderGain(&f, 60), 0.30f));
    // the match starts: silent 0.6 s later, and the stream stops there
    last = MUSIC_CMD_NONE;
    runFader(&f, gamingMenu, 60, 0.3f, &last);
    CHECK(f.streaming && f.envelope > 0.45f && f.envelope < 0.55f && last == MUSIC_CMD_NONE);
    runFader(&f, gamingMenu, 60, 0.3f, &last);
    CHECK(!f.streaming && f.envelope == 0.0f && last == MUSIC_CMD_STOP);
    CHECK(musicFaderGain(&f, 60) == 0.0f);
    CHECK(musicFaderStep(&f, gamingMenu, 60, 0.01f, true) == MUSIC_CMD_NONE);   // stays off
}

void test_music_menu_hops_never_restart_or_duck(void) {
    MusicFader f = { 0 };
    runFader(&f, mainMenu, 60, 2.0f, NULL);
    const int hops[] = { soloMenu, charMenu, mainMenu, botMenu, settingsMenu, onlineMenu,
                         lobbyMenu, mpCharMenu, profileMenu, mainMenu };
    for (size_t i = 0; i < sizeof(hops) / sizeof(hops[0]); i++) {
        CHECK(musicFaderStep(&f, hops[i], 60, 1.0f / 120.0f, true) == MUSIC_CMD_NONE);
        CHECK(near(f.envelope, 1.0f) && f.streaming);
    }
}

void test_music_restarts_from_zero_after_a_match(void) {
    MusicFader f = { 0 };
    MusicCmd last = MUSIC_CMD_NONE;
    runFader(&f, mainMenu, 60, 2.0f, NULL);
    runFader(&f, gamingMenu, 60, 3.0f, &last);               // a full fade-out: stopped
    CHECK(last == MUSIC_CMD_STOP && !f.streaming);
    last = MUSIC_CMD_NONE;
    CHECK(runFader(&f, mainMenu, 60, 0.5f, &last) == 1 && last == MUSIC_CMD_START);
    CHECK(f.envelope > 0.45f && f.envelope < 0.55f);          // fading in again over 1.0 s
    // quit within the fade-out (still streaming): the track still restarts
    runFader(&f, mainMenu, 60, 1.0f, NULL);
    runFader(&f, multiplayerMenu, 60, 0.2f, NULL);
    CHECK(f.streaming && f.envelope > 0.0f && f.envelope < 1.0f);
    CHECK(musicFaderStep(&f, lobbyMenu, 60, 0.0f, true) == MUSIC_CMD_RESTART);
    CHECK(f.envelope == 0.0f && f.streaming);
    CHECK(runFader(&f, lobbyMenu, 60, 1.0f, NULL) == 0);
    CHECK(near(f.envelope, 1.0f));
    // the browser's audio is locked until a gesture: the fade-in waits for it
    MusicFader w = { 0 };
    CHECK(musicFaderStep(&w, mainMenu, 60, 0.5f, false) == MUSIC_CMD_START);
    CHECK(w.streaming && w.envelope == 0.0f);
    musicFaderStep(&w, mainMenu, 60, 0.5f, true);
    CHECK(near(w.envelope, 0.5f));
}

void test_music_level_zero_streams_nothing(void) {
    MusicFader f = { 0 };
    MusicCmd last = MUSIC_CMD_NONE;
    CHECK(runFader(&f, mainMenu, 0, 1.0f, &last) == 0);
    CHECK(!f.streaming && last == MUSIC_CMD_NONE && musicFaderGain(&f, 0) == 0.0f);
    runFader(&f, settingsMenu, 60, 1.0f, NULL);
    CHECK(f.streaming);
    CHECK(musicFaderStep(&f, settingsMenu, 0, 0.01f, true) == MUSIC_CMD_STOP);  // dragged to 0
    CHECK(!f.streaming && f.envelope == 0.0f);
    CHECK(musicFaderStep(&f, settingsMenu, 0, 0.01f, true) == MUSIC_CMD_NONE);
    CHECK(musicFaderStep(&f, settingsMenu, 40, 0.01f, true) == MUSIC_CMD_START);  // back up
    // the device side without a device: the fader still runs, nothing loads
    int before = musicStartCount();
    musicFrame(mainMenu, 0, 0.01f);
    CHECK(!musicFader()->streaming && musicStartCount() == before);
    musicUnload();
}

void test_music_setting_default_round_trip_and_clamp(void) {
    Settings *s = createSettingsStruct();
    setDefaultSettings(s);
    CHECK(s->MusicLevel == 60.0f && MUSIC_LEVEL_DEFAULT == 60);
    // a file from before W-410 (with the old music's 0..1 MusicVolume) keeps the default
    FILE *f = fopen("/tmp/test_music_old.txt", "w");
    fprintf(f, "MusicVolume=1.0000\nSfxVolume=0.80\n");
    fclose(f);
    loadSettings(s, "/tmp/test_music_old.txt");
    CHECK(s->MusicLevel == 60.0f);
    CHECK(s->SfxVolume > 0.79f && s->SfxVolume < 0.81f);
    s->MusicLevel = 37.4f;
    saveSettings(s, "/tmp/test_music_rt.txt");
    Settings *s2 = createSettingsStruct();
    loadSettings(s2, "/tmp/test_music_rt.txt");
    CHECK(s2->MusicLevel == 37.0f);
    char line[64];
    bool saw = false;
    f = fopen("/tmp/test_music_rt.txt", "r");
    while (f && fgets(line, sizeof(line), f)) if (strcmp(line, "MusicLevel=37\n") == 0) saw = true;
    if (f) fclose(f);
    CHECK(saw);
    s2->MusicLevel = 0.0f;
    saveSettings(s2, "/tmp/test_music_rt.txt");
    loadSettings(s, "/tmp/test_music_rt.txt");
    CHECK(s->MusicLevel == 0.0f);
    f = fopen("/tmp/test_music_bad.txt", "w");
    fprintf(f, "MusicLevel=250\n");
    fclose(f);
    loadSettings(s, "/tmp/test_music_bad.txt");
    CHECK(s->MusicLevel == 100.0f);
    f = fopen("/tmp/test_music_bad.txt", "w");
    fprintf(f, "MusicLevel=-3\n");
    fclose(f);
    loadSettings(s, "/tmp/test_music_bad.txt");
    CHECK(s->MusicLevel == 0.0f);
    // the shipped settings file carries the default
    loadSettings(s, "data/settings.txt");
    CHECK(s->MusicLevel == 60.0f);
    freeSettings(s);
    freeSettings(s2);
}

void test_music_settings_row(void) {
    Settings *s = createSettingsStruct();
    setDefaultSettings(s);
    SettingsMenu *menu = createSettingsMenu(s, NULL);
    int sfx = -1, music = -1;
    for (int i = 0; i < menu->fieldCount; i++) {
        if (strcmp(menu->fields[i].label, "Sfx volume") == 0) sfx = i;
        if (strcmp(menu->fields[i].label, "Music volume") == 0) music = i;
    }
    CHECK(sfx >= 0 && music == sfx + 1);   // right under the SFX volume
    if (music >= 0) {
        SettingField *m = &menu->fields[music];
        CHECK(m->type == SETTING_SLIDER && m->target == &s->MusicLevel);
        CHECK(m->minValue == 0.0f && m->maxValue == 100.0f);
        CHECK(settingsFieldTab(m) == SETTINGS_TAB_SOUND);
        CHECK(strcmp(m->section, "Sound") == 0);
    }
    freeSettingsMenu(menu);
    freeSettings(s);
}

// The shipped track: OGG Vorbis, 87.771 s, decodes with raylib's own OGG
// support (no device needed for a wave).
void test_music_asset_decodes(void) {
    CHECK(FileExists(MUSIC_FILE));
    Wave w = LoadWave(MUSIC_FILE);
    CHECK(IsWaveValid(w));
    if (IsWaveValid(w)) {
        float seconds = (float)w.frameCount / (float)w.sampleRate;
        CHECK(seconds > 87.70f && seconds < 87.85f);
        UnloadWave(w);
    }
}
