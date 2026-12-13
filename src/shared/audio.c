#include "shared/audio.h"
#include "raylib.h"

static Sound sounds[SFX_NUM];
static bool audioReady = false;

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
};

void initAudio(void) {
    if (audioReady) return;
    InitAudioDevice();
    if (!IsAudioDeviceReady()) return; // headless / no audio device: stay silent
    for (int i = 0; i < SFX_NUM; i++) {
        sounds[i] = LoadSound(soundFiles[i]);
        if (!IsSoundValid(sounds[i])) {
            // missing file: leave the slot empty, playSfx will skip it
        }
    }
    audioReady = true;
}

void freeAudio(void) {
    if (!audioReady) return;
    for (int i = 0; i < SFX_NUM; i++)
        if (IsSoundValid(sounds[i])) UnloadSound(sounds[i]);
    CloseAudioDevice();
    audioReady = false;
}

void playSfx(SfxId id) {
    if (!audioReady || id < 0 || id >= SFX_NUM) return;
    if (IsSoundValid(sounds[id])) PlaySound(sounds[id]);
}

// Combo x2 -> C4, x3 -> D4, ... ascending the C major scale (clamped at the top).
void playComboSfx(int combo) {
    int idx = combo - 2;
    if (idx < 0) idx = 0;
    if (idx > SFX_COMBO15 - SFX_COMBO0) idx = SFX_COMBO15 - SFX_COMBO0;
    playSfx(SFX_COMBO0 + idx);
}
