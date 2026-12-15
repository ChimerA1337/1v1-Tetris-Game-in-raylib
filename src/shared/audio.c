#include "shared/audio.h"
#include "raylib.h"
#include <string.h>
#include <stdio.h>
static Sound sounds[SFX_NUM];
static bool audioReady = false;
static float sfxVolume = 1.0f;
static float voiceVolume = 1.0f;
static const char *soundFiles[SFX_NUM] = {
    "data/sounds/hover.wav",
    "data/sounds/click.wav",
    "data/sounds/line.wav",
    "data/sounds/tetris.wav",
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
    "data/sounds/parry.wav",
    "data/sounds/parrywhiff.wav",
    "data/sounds/heartbeat.wav",
    "data/sounds/laststand.wav",
    "data/sounds/garbage_siren.wav",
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
static const char *musicFiles[MUSIC_COUNT] = {
    "data/music/title.wav",
    "data/music/battle.wav",
    "data/music/story.wav",
    "data/music/victory.wav",
    "data/music/defeat.wav",
    "data/music/laststand.wav"
};
static Music music[MUSIC_COUNT];
static bool musicLoaded[MUSIC_COUNT];
static int currentMusic = -1;
static bool currentLoop = false;
static float musicVolume = 1.0f;
void initMusic(void) {
    if (!audioReady) return;
    for (int i = 0; i < MUSIC_COUNT; i++) musicLoaded[i] = false;
    currentMusic = -1;
}
static void ensureMusic(int id) {
    if (!audioReady || musicLoaded[id]) return;
    music[id] = LoadMusicStream(musicFiles[id]);
    if (IsMusicValid(music[id])) {
        musicLoaded[id] = true;
        SetMusicVolume(music[id], musicVolume);
    }
}
void playMusic(MusicId id, bool loop) {
    if (!audioReady || id < 0 || id >= MUSIC_COUNT) return;
    if (currentMusic == (int)id) {
        if (currentLoop == loop &&
            (loop || (musicLoaded[id] && IsMusicValid(music[id]) && IsMusicStreamPlaying(music[id]))))
            return;
        currentLoop = loop;
    } else {
        stopMusic();
        currentMusic = (int)id;
        currentLoop = loop;
    }
    ensureMusic((int)id);
    if (musicLoaded[id] && IsMusicValid(music[id])) {
        music[id].looping = loop;
        PlayMusicStream(music[id]);
    }
}
void stopMusic(void) {
    if (currentMusic >= 0 && currentMusic < MUSIC_COUNT &&
        musicLoaded[currentMusic] && IsMusicValid(music[currentMusic]))
        StopMusicStream(music[currentMusic]);
    currentMusic = -1;
}
void updateMusic(void) {
    if (!audioReady) return;
    if (currentMusic >= 0 && currentMusic < MUSIC_COUNT &&
        musicLoaded[currentMusic] && IsMusicValid(music[currentMusic]))
        UpdateMusicStream(music[currentMusic]);
}
void setMusicVolume(float volume) {
    if (volume < 0.0f) volume = 0.0f;
    if (volume > 1.0f) volume = 1.0f;
    musicVolume = volume;
    if (!audioReady) return;
    for (int i = 0; i < MUSIC_COUNT; i++)
        if (musicLoaded[i] && IsMusicValid(music[i]))
            SetMusicVolume(music[i], musicVolume);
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
float getMusicVolume(void) { return musicVolume; }
float getSfxVolume(void) { return sfxVolume; }
float getVoiceVolume(void) { return voiceVolume; }
void freeMusic(void) {
    if (!audioReady) return;
    for (int i = 0; i < MUSIC_COUNT; i++)
        if (musicLoaded[i] && IsMusicValid(music[i])) UnloadMusicStream(music[i]);
    currentMusic = -1;
}
void freeAudio(void) {
    if (!audioReady) return;
    freeSpellSfx();
    freeMusic();
    for (int i = 0; i < SFX_NUM; i++)
        if (IsSoundValid(sounds[i])) UnloadSound(sounds[i]);
    CloseAudioDevice();
    audioReady = false;
}
void playSfx(SfxId id) {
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
