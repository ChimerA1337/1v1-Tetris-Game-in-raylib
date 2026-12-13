#ifndef AUDIO_H
#define AUDIO_H

// Sound effects via raylib's audio module. All play functions are safe to
// call when no audio device is available (headless runs, tests): they no-op.

typedef enum SfxId {
    SFX_HOVER = 0,
    SFX_CLICK,
    SFX_LINE,
    SFX_TETRIS,
    SFX_TSPIN,
    SFX_PLACE,
    SFX_SPIN,
    SFX_GARBAGE,
    SFX_ALARM,   // quiet alarm while garbage is about to land
    SFX_CANCEL,  // all incoming garbage canceled by a clear
    SFX_COUNT,
    SFX_GO,
    SFX_PERFECT_CLEAR, // triumphant fanfare when a perfect clear lands
    SFX_FINESSE,       // understated descending whistle on a finesse error
    SFX_ZEN_START,     // zen zone activation: rising shimmer
    SFX_ZEN_SHATTER,   // zen zone detonation: glass shattering
    SFX_HOLD,          // piece swapped into the hold box
    SFX_UNDO,          // undo ability: magical rewind sweep
    SFX_NUM
} SfxId;

void initAudio(void);   // call once after InitWindow; safe if no audio device
void freeAudio(void);   // call before CloseWindow
void playSfx(SfxId id); // no-op when audio is not initialized

#endif
