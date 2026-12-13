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
