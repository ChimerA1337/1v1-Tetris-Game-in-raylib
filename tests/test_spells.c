#include "test.h"
#include "shared/spells.h"
#include "shared/characters.h"
#include "shared/settings.h"
#include "shared/audio.h"
#include "model/gameState.h"
#include "model/tetrisLogic.h"
#include <string.h>
void test_spells_parse_round_trip(void) {
    SpellDef table[MAX_SPELLS];
    int n = loadSpells(table, MAX_SPELLS);
    CHECK(n == 17);
    SpellDef s;
    CHECK(findSpell(CHARACTER_JIAWEI, "tetris", &s));
    CHECK(strcmp(s.spellName, "Skyfall Mantra") == 0);
    CHECK(strcmp(s.rarity, "epic") == 0);
    CHECK(strcmp(s.sfx, "spell_c1_tetris.wav") == 0);
    CHECK(findSpell(CHARACTER_LISA, "ult", &s));
    CHECK(strcmp(s.spellName, "Arcane Reset") == 0);
    CHECK(findSpell(CHARACTER_JIAWEI, "single", &s));
    CHECK(strcmp(s.spellName, "Gale Sigil") == 0);
    CHECK(findSpell(CHARACTER_LISA, "perfect_clear", &s));
    CHECK(strcmp(s.spellName, "Starfall Cascade") == 0);
    CHECK(findSpell(CHARACTER_JIAWEI, "tspin_mini", &s));
    CHECK(strcmp(s.spellName, "Cyclone Palm") == 0);
    CHECK(!findSpell(CHARACTER_JIAWEI, "mystery", &s));
    CHECK(!findSpell(0, "tetris", &s));
    setSpellsFile("/tmp/test_spells_rt.txt");
    CHECK(saveSpells(table, n));
    SpellDef table2[MAX_SPELLS];
    int n2 = loadSpells(table2, MAX_SPELLS);
    CHECK(n2 == n);
    int same = 1;
    for (int i = 0; i < n; i++) {
        if (table2[i].characterId != table[i].characterId ||
            strcmp(table2[i].event, table[i].event) != 0 ||
            strcmp(table2[i].spellName, table[i].spellName) != 0 ||
            strcmp(table2[i].rarity, table[i].rarity) != 0 ||
            strcmp(table2[i].sfx, table[i].sfx) != 0) same = 0;
    }
    CHECK(same);
    table[n].characterId = 0;
    snprintf(table[n].event, sizeof(table[n].event), "*");
    snprintf(table[n].spellName, sizeof(table[n].spellName), "Generic Yell");
    snprintf(table[n].rarity, sizeof(table[n].rarity), "common");
    snprintf(table[n].sfx, sizeof(table[n].sfx), "emote.wav");
    CHECK(saveSpells(table, n + 1));
    SpellDef generic;
    CHECK(findSpell(CHARACTER_JIAWEI, "mystery", &generic));
    CHECK(strcmp(generic.spellName, "Generic Yell") == 0);
    CHECK(findSpell(9, "tetris", &generic));
    CHECK(strcmp(generic.spellName, "Generic Yell") == 0);
    setSpellsFile(NULL);
}
void test_spell_event_for_clear_and_rarity(void) {
    CHECK(strcmp(spellEventForClear(1, false, false, false), "single") == 0);
    CHECK(strcmp(spellEventForClear(2, false, false, false), "double") == 0);
    CHECK(strcmp(spellEventForClear(3, false, false, false), "triple") == 0);
    CHECK(strcmp(spellEventForClear(4, false, false, false), "tetris") == 0);
    CHECK(strcmp(spellEventForClear(2, true, false, false), "tspin") == 0);
    CHECK(strcmp(spellEventForClear(1, true, true, false), "tspin_mini") == 0);
    CHECK(strcmp(spellEventForClear(1, false, false, true), "perfect_clear") == 0);
    CHECK(strcmp(spellEventForClear(4, true, false, true), "perfect_clear") == 0);
    CHECK(spellRarityIndex("common") == 0);
    CHECK(spellRarityIndex("rare") == 1);
    CHECK(spellRarityIndex("epic") == 2);
    CHECK(spellRarityIndex("legendary") == 3);
    CHECK(spellRarityIndex("bogus") == 0);
    CHECK(spellRarityIndex(NULL) == 0);
}
void test_spell_yell_sets_action_text(void) {
    GameState *gs = createGameState();
    CharacterDef jw;
    getPredefinedCharacter(CHARACTER_JIAWEI, &jw);
    applyCharacter(gs, &jw);
    spellYell(gs, "tetris");
    CHECK(strcmp(gs->actionText, "Skyfall Mantra") == 0);
    CHECK(gs->actionTextRarity == 2);
    spellYell(gs, "mystery");
    CHECK(strcmp(gs->actionText, "Skyfall Mantra") == 0);
    gs->characterId = 0;
    spellYell(gs, "tetris");
    CHECK(strcmp(gs->actionText, "Skyfall Mantra") == 0);
    setActionText(gs, "single");
    CHECK(gs->actionTextRarity == 0);
    freeGameState(gs);
}
void test_music_volume_setting_round_trip(void) {
    Settings *s = createSettingsStruct();
    setDefaultSettings(s);
    CHECK(s->MusicVolume == 1.0f);
    s->MusicVolume = 0.4f;
    saveSettings(s, "/tmp/test_musicvol_settings.txt");
    Settings *s2 = createSettingsStruct();
    loadSettings(s2, "/tmp/test_musicvol_settings.txt");
    CHECK(s2->MusicVolume > 0.39f && s2->MusicVolume < 0.41f);
    loadSettings(s2, "/tmp/definitely_missing_settings.txt");
    CHECK(s2->MusicVolume == 1.0f);
    freeSettings(s);
    freeSettings(s2);
}
void test_volume_settings_round_trip_and_clamp(void) {
    Settings *s = createSettingsStruct();
    setDefaultSettings(s);
    CHECK(s->MusicVolume == 1.0f && s->VoiceVolume == 1.0f && s->SfxVolume == 1.0f);
    s->MusicVolume = 0.3f;
    s->VoiceVolume = 0.5f;
    s->SfxVolume = 0.7f;
    saveSettings(s, "/tmp/test_volumes_settings.txt");
    Settings *s2 = createSettingsStruct();
    loadSettings(s2, "/tmp/test_volumes_settings.txt");
    CHECK(s2->MusicVolume > 0.29f && s2->MusicVolume < 0.31f);
    CHECK(s2->VoiceVolume > 0.49f && s2->VoiceVolume < 0.51f);
    CHECK(s2->SfxVolume > 0.69f && s2->SfxVolume < 0.71f);
    s2->MusicVolume = 5.0f;
    s2->VoiceVolume = -2.0f;
    s2->SfxVolume = 100.0f;
    saveSettings(s2, "/tmp/test_volumes_clamp.txt");
    Settings *s3 = createSettingsStruct();
    loadSettings(s3, "/tmp/test_volumes_clamp.txt");
    CHECK(s3->MusicVolume == 1.0f);
    CHECK(s3->VoiceVolume == 0.0f);
    CHECK(s3->SfxVolume == 1.0f);
    freeSettings(s);
    freeSettings(s2);
    freeSettings(s3);
}
void test_audio_channel_volumes_map_independently(void) {
    setMusicVolume(1.0f);
    setSfxVolume(1.0f);
    setVoiceVolume(1.0f);
    CHECK(getMusicVolume() == 1.0f && getSfxVolume() == 1.0f && getVoiceVolume() == 1.0f);
    setMusicVolume(0.25f);
    setSfxVolume(0.5f);
    setVoiceVolume(0.75f);
    CHECK(getMusicVolume() == 0.25f);
    CHECK(getSfxVolume() == 0.5f);
    CHECK(getVoiceVolume() == 0.75f);
    setSfxVolume(9.0f);
    setVoiceVolume(-1.0f);
    CHECK(getSfxVolume() == 1.0f);
    CHECK(getVoiceVolume() == 0.0f);
    CHECK(getMusicVolume() == 0.25f);
    setMusicVolume(1.0f);
    setSfxVolume(1.0f);
    setVoiceVolume(1.0f);
}
