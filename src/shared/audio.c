#include "shared/audio.h"
#include "raylib.h"
#include <string.h>
#include <stdio.h>
static Sound sounds[SFX_NUM];
static bool audioReady = false;
static float sfxVolume = 1.0f;
static float voiceVolume = 1.0f;
static bool spellVoices = false;
static int spellVoiceRequests = 0;
void setSpellVoices(bool on) { spellVoices = on; }
bool spellVoicesOn(void) { return spellVoices; }
int spellVoiceRequestCount(void) { return spellVoiceRequests; }
static const char *soundFiles[SFX_NUM] = {
    "data/sounds/hover.wav",
    "data/sounds/click.wav",
    "data/sounds/line.wav",
    "data/sounds/tetorisu.wav",
    "data/sounds/tspin.wav",
    "data/sounds/place.wav",
    "data/sounds/spin.wav",
    "data/sounds/garbage.wav",
    "data/sounds/alarm.wav",
    "data/sounds/cancel.wav",
    "data/sounds/count.wav",
    "data/sounds/go.wav",
    "data/sounds/perfectclear.wav",
    "data/sounds/finesse.wav",
    "data/sounds/zenstart.wav",
    "data/sounds/zenshatter.wav",
    "data/sounds/hold.wav",
    "data/sounds/undo.wav",
    "data/sounds/combo0.wav", "data/sounds/combo1.wav", "data/sounds/combo2.wav",
    "data/sounds/combo3.wav", "data/sounds/combo4.wav", "data/sounds/combo5.wav",
    "data/sounds/combo6.wav", "data/sounds/combo7.wav", "data/sounds/combo8.wav",
    "data/sounds/combo9.wav", "data/sounds/combo10.wav", "data/sounds/combo11.wav",
    "data/sounds/combo12.wav", "data/sounds/combo13.wav", "data/sounds/combo14.wav",
    "data/sounds/combo15.wav",
    "data/sounds/thunder.wav",
    "data/sounds/whiff.wav",
    "data/sounds/garbage_siren.wav",
    "data/sounds/move.wav",
    "data/sounds/rotate.wav",
    "data/sounds/holdtick1.wav",
    "data/sounds/holdtick2.wav",
    "data/sounds/holdtick3.wav",
    "data/sounds/holdconfirm.wav",
    "data/sounds/tspin_single.wav",
    "data/sounds/tspin_double.wav",
    "data/sounds/tspin_triple.wav",
};
void initAudio(void) {
    if (audioReady) return;
    InitAudioDevice();
    if (!IsAudioDeviceReady()) return;
    for (int i = 0; i < SFX_NUM; i++) {
        sounds[i] = LoadSound(soundFiles[i]);
        if (!IsSoundValid(sounds[i])) {
        }
    }
    audioReady = true;
}
#define SPELL_SFX_CACHE 24
static Sound spellSounds[SPELL_SFX_CACHE];
static char spellNames[SPELL_SFX_CACHE][64];
static int spellCount = 0;
void playSpellSfx(const char *filename) {
    spellVoiceRequests++;
    if (!audioReady || filename == NULL || filename[0] == '\0') return;
    if (strchr(filename, '/') != NULL || strstr(filename, "..") != NULL) return;
    int slot = -1;
    for (int i = 0; i < spellCount; i++)
        if (strcmp(spellNames[i], filename) == 0) { slot = i; break; }
    if (slot < 0) {
        char path[128];
        snprintf(path, sizeof(path), "data/sounds/%s", filename);
        Sound s = LoadSound(path);
        if (!IsSoundValid(s)) return;
        if (spellCount < SPELL_SFX_CACHE) {
            slot = spellCount++;
        } else {
            slot = SPELL_SFX_CACHE - 1;
            if (IsSoundValid(spellSounds[slot])) UnloadSound(spellSounds[slot]);
        }
        spellSounds[slot] = s;
        snprintf(spellNames[slot], sizeof(spellNames[slot]), "%s", filename);
    }
    SetSoundVolume(spellSounds[slot], voiceVolume);
    PlaySound(spellSounds[slot]);
}
static void freeSpellSfx(void) {
    if (!audioReady) return;
    for (int i = 0; i < spellCount; i++)
        if (IsSoundValid(spellSounds[i])) UnloadSound(spellSounds[i]);
    spellCount = 0;
}
void setSfxVolume(float volume) {
    if (volume < 0.0f) volume = 0.0f;
    if (volume > 1.0f) volume = 1.0f;
    sfxVolume = volume;
    if (!audioReady) return;
    for (int i = 0; i < SFX_NUM; i++)
        if (IsSoundValid(sounds[i]))
            SetSoundVolume(sounds[i], sfxVolume);
}
void setVoiceVolume(float volume) {
    if (volume < 0.0f) volume = 0.0f;
    if (volume > 1.0f) volume = 1.0f;
    voiceVolume = volume;
    if (!audioReady) return;
    for (int i = 0; i < spellCount; i++)
        if (IsSoundValid(spellSounds[i]))
            SetSoundVolume(spellSounds[i], voiceVolume);
}
float getSfxVolume(void) { return sfxVolume; }
float getVoiceVolume(void) { return voiceVolume; }
void freeAudio(void) {
    if (!audioReady) return;
    freeSpellSfx();
    for (int i = 0; i < SFX_NUM; i++)
        if (IsSoundValid(sounds[i])) UnloadSound(sounds[i]);
    CloseAudioDevice();
    audioReady = false;
}
static int sfxRequests[SFX_NUM];
int sfxRequestCount(SfxId id) { return id >= 0 && id < SFX_NUM ? sfxRequests[id] : 0; }
void playSfx(SfxId id) {
    if (id >= 0 && id < SFX_NUM) sfxRequests[id]++;
    if (!audioReady || id < 0 || id >= SFX_NUM) return;
    if (IsSoundValid(sounds[id])) {
        SetSoundVolume(sounds[id], sfxVolume);
        PlaySound(sounds[id]);
    }
}
void playComboSfx(int combo) {
    int idx = combo - 2;
    if (idx < 0) idx = 0;
    if (idx > SFX_COMBO15 - SFX_COMBO0) idx = SFX_COMBO15 - SFX_COMBO0;
    playSfx(SFX_COMBO0 + idx);
}
