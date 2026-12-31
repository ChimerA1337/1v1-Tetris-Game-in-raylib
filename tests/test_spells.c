#include "test.h"
#include "shared/spells.h"
#include "shared/characters.h"
#include "shared/settings.h"
#include "shared/audio.h"
#include "view/menu.h"
#include "model/gameState.h"
#include "model/tetorisuLogic.h"
#include <string.h>
#include <stdio.h>
#include <stdbool.h>
void test_spells_parse_round_trip(void) {
    SpellDef table[MAX_SPELLS];
    int n = loadSpells(table, MAX_SPELLS);
    CHECK(n == 17);
    SpellDef s;
    CHECK(findSpell(CHARACTER_JIAWEI, "tetorisu", &s));
    CHECK(strcmp(s.spellName, "Tamaya!") == 0);
    CHECK(strcmp(s.rarity, "epic") == 0);
    CHECK(strcmp(s.sfx, "spell_c1_tetorisu.wav") == 0);
    CHECK(findSpell(CHARACTER_LISA, "ult", &s));
    CHECK(strcmp(s.spellName, "Ult") == 0);
    CHECK(findSpell(CHARACTER_JIAWEI, "single", &s));
    CHECK(strcmp(s.spellName, "Single") == 0);
    CHECK(findSpell(CHARACTER_LISA, "perfect_clear", &s));
    CHECK(strcmp(s.spellName, "Perfect Clear") == 0);
    CHECK(findSpell(CHARACTER_JIAWEI, "tspin_mini", &s));
    CHECK(strcmp(s.spellName, "T-Spin") == 0);
    CHECK(!findSpell(CHARACTER_JIAWEI, "mystery", &s));
    CHECK(!findSpell(0, "tetorisu", &s));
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
    CHECK(findSpell(9, "tetorisu", &generic));
    CHECK(strcmp(generic.spellName, "Generic Yell") == 0);
    setSpellsFile(NULL);
}
void test_spell_event_for_clear_and_rarity(void) {
    CHECK(strcmp(spellEventForClear(1, false, false, false), "single") == 0);
    CHECK(strcmp(spellEventForClear(2, false, false, false), "double") == 0);
    CHECK(strcmp(spellEventForClear(3, false, false, false), "triple") == 0);
    CHECK(strcmp(spellEventForClear(4, false, false, false), "tetorisu") == 0);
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
    spellYell(gs, "tetorisu");
    CHECK(strcmp(gs->actionText, "Tamaya!") == 0);
    CHECK(gs->actionTextRarity == 2);
    spellYell(gs, "mystery");
    CHECK(strcmp(gs->actionText, "Tamaya!") == 0);
    gs->characterId = 0;
    spellYell(gs, "tetorisu");
    CHECK(strcmp(gs->actionText, "Tamaya!") == 0);
    setActionText(gs, "single");
    CHECK(gs->actionTextRarity == 0);
    freeGameState(gs);
}
void test_legacy_settings_with_music_key_still_loads(void) {
    FILE *f = fopen("/tmp/test_legacy_settings.txt", "w");
    fprintf(f, "MusicVolume=0.25\nVoiceVolume=0.60\nSfxVolume=0.80\nAdvanced=1\n");
    fclose(f);
    Settings *s = createSettingsStruct();
    loadSettings(s, "/tmp/test_legacy_settings.txt");
    CHECK(s->VoiceVolume > 0.59f && s->VoiceVolume < 0.61f);
    CHECK(s->SfxVolume > 0.79f && s->SfxVolume < 0.81f);
    freeSettings(s);
}
void test_hand_edited_settings_are_clamped(void) {
    FILE *f = fopen("/tmp/test_bad_settings.txt", "w");
    fprintf(f, "Das=-1\nArr=nan\nStartX=-50\nStartY=99999\nOpponentStartX=-1\n");
    fclose(f);
    Settings *s = createSettingsStruct();
    setDefaultSettings(s);
    loadSettings(s, "/tmp/test_bad_settings.txt");
    CHECK(s->Das == 0.0f);
    CHECK(s->Arr == 0.0f);
    CHECK(s->StartX == 0);
    CHECK(s->StartY == 2000);
    CHECK(s->OpponentStartX == 0);
    freeSettings(s);
}
void test_volume_settings_round_trip_and_clamp(void) {
    Settings *s = createSettingsStruct();
    setDefaultSettings(s);
    CHECK(s->VoiceVolume == 1.0f && s->SfxVolume == 1.0f);
    s->VoiceVolume = 0.5f;
    s->SfxVolume = 0.7f;
    saveSettings(s, "/tmp/test_volumes_settings.txt");
    Settings *s2 = createSettingsStruct();
    loadSettings(s2, "/tmp/test_volumes_settings.txt");
    CHECK(s2->VoiceVolume > 0.49f && s2->VoiceVolume < 0.51f);
    CHECK(s2->SfxVolume > 0.69f && s2->SfxVolume < 0.71f);
    s2->VoiceVolume = -2.0f;
    s2->SfxVolume = 100.0f;
    saveSettings(s2, "/tmp/test_volumes_clamp.txt");
    Settings *s3 = createSettingsStruct();
    loadSettings(s3, "/tmp/test_volumes_clamp.txt");
    CHECK(s3->VoiceVolume == 0.0f);
    CHECK(s3->SfxVolume == 1.0f);
    freeSettings(s);
    freeSettings(s2);
    freeSettings(s3);
}
void test_audio_channel_volumes_map_independently(void) {
    setSfxVolume(1.0f);
    setVoiceVolume(1.0f);
    CHECK(getSfxVolume() == 1.0f && getVoiceVolume() == 1.0f);
    setSfxVolume(0.5f);
    setVoiceVolume(0.75f);
    CHECK(getSfxVolume() == 0.5f);
    CHECK(getVoiceVolume() == 0.75f);
    setSfxVolume(9.0f);
    setVoiceVolume(-1.0f);
    CHECK(getSfxVolume() == 1.0f);
    CHECK(getVoiceVolume() == 0.0f);
    setSfxVolume(1.0f);
    setVoiceVolume(1.0f);
}

// W-275: Settings -> Spell voices. Off by default and persisted like
// VoiceVolume; it gates only the voice wav, never the spell-name callout.
void test_spell_voices_default_off_and_persist(void) {
    Settings *s = createSettingsStruct();
    setDefaultSettings(s);
    CHECK(s->SpellVoices == 0);
    FILE *f = fopen("/tmp/test_spell_voices_old.txt", "w");  // a file from before W-275
    fprintf(f, "VoiceVolume=0.60\nSfxVolume=0.80\n");
    fclose(f);
    loadSettings(s, "/tmp/test_spell_voices_old.txt");
    CHECK(s->SpellVoices == 0);
    s->SpellVoices = 1;
    saveSettings(s, "/tmp/test_spell_voices.txt");
    Settings *s2 = createSettingsStruct();
    loadSettings(s2, "/tmp/test_spell_voices.txt");
    CHECK(s2->SpellVoices == 1);
    s2->SpellVoices = 0;
    saveSettings(s2, "/tmp/test_spell_voices.txt");
    loadSettings(s, "/tmp/test_spell_voices.txt");
    CHECK(s->SpellVoices == 0);
    f = fopen("/tmp/test_spell_voices_odd.txt", "w");  // hand-edited: any non-zero is on
    fprintf(f, "SpellVoices=7\n");
    fclose(f);
    loadSettings(s, "/tmp/test_spell_voices_odd.txt");
    CHECK(s->SpellVoices == 1);
    // the menu row sits right after Voice volume and edits this field
    SettingsMenu *menu = createSettingsMenu(s, NULL);
    int voice = -1, spell = -1;
    for (int i = 0; i < menu->fieldCount; i++) {
        if (strcmp(menu->fields[i].label, "Voice volume") == 0) voice = i;
        if (strcmp(menu->fields[i].label, "Spell voices") == 0) spell = i;
    }
    CHECK(voice >= 0 && spell == voice + 1);
    if (spell >= 0) {
        CHECK(menu->fields[spell].type == SETTING_BOOL);
        CHECK(menu->fields[spell].target == &s->SpellVoices);
        CHECK(strcmp(menu->fields[spell].section, menu->fields[voice].section) == 0);
    }
    freeSettingsMenu(menu);
    freeSettings(s);
    freeSettings(s2);
}
void test_spell_voices_gate_only_the_voice(void) {
    GameState *gs = createGameState();
    CharacterDef jw;
    getPredefinedCharacter(CHARACTER_JIAWEI, &jw);
    applyCharacter(gs, &jw);
    bool was = spellVoicesOn();
    setSpellVoices(false);
    int before = spellVoiceRequestCount();
    setActionText(gs, "");
    spellYell(gs, "tetorisu");
    CHECK(spellVoiceRequestCount() == before);        // silent
    CHECK(strcmp(gs->actionText, "Tamaya!") == 0);   // the callout still shows
    setSpellVoices(true);
    setActionText(gs, "");
    spellYell(gs, "tetorisu");
    CHECK(spellVoiceRequestCount() == before + 1);    // voiced
    CHECK(strcmp(gs->actionText, "Tamaya!") == 0);
    setSpellVoices(was);
    freeGameState(gs);
}

// W-490: an sfx= comma list picks a random variant, never the same twice in a row
void test_spell_voice_variants(void) {
    const char *list = "a.wav, b.wav,c.wav";
    CHECK(spellVariantCount(list) == 3);
    CHECK(spellVariantCount("solo.wav") == 1);
    CHECK(spellVariantCount("") == 0 && spellVariantCount(NULL) == 0);
    char out[64], prev[64] = "";
    int seen[3] = { 0 };
    bool repeat = false;
    for (int i = 0; i < 300; i++) {
        CHECK(spellPickVariant(list, out, sizeof(out)) == 3);
        if (strcmp(out, prev) == 0) repeat = true;
        if (strcmp(out, "a.wav") == 0) seen[0]++;
        else if (strcmp(out, "b.wav") == 0) seen[1]++;
        else if (strcmp(out, "c.wav") == 0) seen[2]++;
        else CHECK(false);
        snprintf(prev, sizeof(prev), "%s", out);
    }
    CHECK(!repeat);
    CHECK(seen[0] > 0 && seen[1] > 0 && seen[2] > 0);
    // a single file always plays itself; an empty list gives ""
    CHECK(spellPickVariant("solo.wav", out, sizeof(out)) == 1 && strcmp(out, "solo.wav") == 0);
    CHECK(spellPickVariant("solo.wav", out, sizeof(out)) == 1 && strcmp(out, "solo.wav") == 0);
    CHECK(spellPickVariant("", out, sizeof(out)) == 0 && out[0] == '\0');
    // Lisa's TAMAYA row names spell_c2_tetorisu.wav; the numbered drop-ins win
    SpellDef s;
    CHECK(findSpell(CHARACTER_LISA, "tetorisu", &s));
    CHECK(strcmp(spellVoicePool(s.sfx), "spell_c2_tetorisu_1.wav,spell_c2_tetorisu_2.wav,spell_c2_tetorisu_3.wav") == 0);
    // no numbered files: the plain file plays; neither on disk: nothing
    CHECK(strcmp(spellVoicePool("spell_c1_tetorisu.wav"), "spell_c1_tetorisu.wav") == 0);
    CHECK(strcmp(spellVoicePool("spell_c9_nothing.wav"), "") == 0);
    CHECK(spellVariantCount(spellVoicePool("spell_c2_hurt.wav")) >= 2);
}

// W-491: voice-only lines (hurt, big_attack): no callout, gated by the toggle
void test_spell_voice_lines(void) {
    GameState *gs = createGameState();
    CharacterDef lisa;
    getPredefinedCharacter(CHARACTER_LISA, &lisa);
    applyCharacter(gs, &lisa);
    bool was = spellVoicesOn();
    setSpellVoices(true);
    setActionText(gs, "keep");
    int before = spellVoiceRequestCount();
    CHECK(spellVoiceLine(gs, "hurt"));
    CHECK(spellVoiceLine(gs, "big_attack"));
    CHECK(spellVoiceRequestCount() == before + 2);
    CHECK(strcmp(gs->actionText, "keep") == 0);            // never a callout
    CHECK(!spellVoiceLine(gs, "no_such_event"));
    CHECK(spellVoiceRequestCount() == before + 2);
    // big_attack swaps the voice, the T-Spin callout stays
    spellYellVoice(gs, "tspin", "big_attack");
    CHECK(strcmp(gs->actionText, "T-Spin") == 0);
    CHECK(spellVoiceRequestCount() == before + 3);
    setSpellVoices(false);
    CHECK(!spellVoiceLine(gs, "hurt"));
    CHECK(spellVoiceRequestCount() == before + 3);
    setSpellVoices(true);
    // Jiawei has no hurt files: nothing plays
    CharacterDef jw;
    getPredefinedCharacter(CHARACTER_JIAWEI, &jw);
    applyCharacter(gs, &jw);
    CHECK(!spellVoiceLine(gs, "hurt"));
    setSpellVoices(was);
    freeGameState(gs);
}
