#ifndef AUDIO_H
#define AUDIO_H
#include <stdbool.h>
typedef enum SfxId {
    SFX_HOVER = 0,
    SFX_CLICK,
    SFX_LINE,
    SFX_TETORISU,
    SFX_TSPIN,
    SFX_PLACE,
    SFX_SPIN,
    SFX_GARBAGE,
    SFX_ALARM,
    SFX_CANCEL,
    SFX_COUNT,
    SFX_GO,
    SFX_PERFECT_CLEAR,
    SFX_FINESSE,
    SFX_ZEN_START,
    SFX_ZEN_SHATTER,
    SFX_HOLD,
    SFX_UNDO,
    SFX_COMBO0,
    SFX_COMBO1, SFX_COMBO2, SFX_COMBO3, SFX_COMBO4, SFX_COMBO5, SFX_COMBO6,
    SFX_COMBO7, SFX_COMBO8, SFX_COMBO9, SFX_COMBO10, SFX_COMBO11, SFX_COMBO12,
    SFX_COMBO13, SFX_COMBO14, SFX_COMBO15,
    SFX_THUNDER,
    SFX_WHIFF,
    SFX_GARBAGE_SIREN,
    SFX_MOVE,
    SFX_ROTATE,
    SFX_HOLD_TICK1,     // W-260 hold-to-restart ticks at 0.5 / 1.0 / 1.5 s
    SFX_HOLD_TICK2,
    SFX_HOLD_TICK3,
    SFX_HOLD_CONFIRM,   // ...and the clack when it fires at 2.0 s
    SFX_TSPIN_SINGLE,   // full T-spin clears; SFX_TSPIN is any other spin clear
    SFX_TSPIN_DOUBLE,
    SFX_TSPIN_TRIPLE,
    SFX_BIG_ATTACK,     // W-330: the accent on any clear worth 4+ lines (layers on the clear)
    SFX_SURGE_TIER1,    // the B2B lantern reaches a tier (x4 / x8 / x12 / x24)
    SFX_SURGE_TIER2,
    SFX_SURGE_TIER3,
    SFX_SURGE_TIER4,
    SFX_SURGE_LAUNCH,   // one per surge comet as it leaves the lantern
    SFX_SURGE_BURST,    // a surge comet reaches the opponent's lantern
    SFX_SURGE_FIZZLE,   // a streak of x1-x3 breaks (no surge)
    SFX_LINE_DOUBLE,    // W-331: plain doubles and triples (SFX_LINE is the single)
    SFX_LINE_TRIPLE,
    SFX_NUM
} SfxId;
void initAudio(void);
void freeAudio(void);
void playSfx(SfxId id);
int sfxRequestCount(SfxId id);
void playComboSfx(int combo);
void playSpellSfx(const char *filename);
void setSfxVolume(float volume);
void setVoiceVolume(float volume);
// W-275: Settings → Spell voices. Off by default; spellYell plays the voice
// wav only when it is on (the spell name still shows either way).
void setSpellVoices(bool on);
bool spellVoicesOn(void);
int spellVoiceRequestCount(void);  // playSpellSfx calls so far (tests)
float getSfxVolume(void);
// W-300 Zen: one note per zen line banked, up the zither's pentatonic scale.
#define ZEN_NOTE_STEPS 8
int zenNoteStep(int bankedCount);     // step for the bankedCount-th line (held at the top)
int zenNoteSemitone(int step);        // semitones above the first note
float zenNoteVolume(int step);        // 1 for the first note, softer going up
int zenBankChord(int before, int after, int steps[3]);
void playZenBankSfx(int before, int after);
int zenNoteRequestCount(void);        // notes played so far (tests)
// W-330: the B2B lantern's tick, a woodblock one semitone up per step
// (surge_tick0..12.wav: step = B2B count - 1, held at 12).
#define SURGE_TICK_STEPS 13
int surgeTickStep(int b2b);
void playSurgeTickSfx(int b2b);
int surgeTickRequestCount(void);
// Plays a sound at a volume relative to the SFX volume (layered cues).
void playSfxAt(SfxId id, float gain, float pitch);
void playSurgeVoice(SfxId id, int voice, float pitch);
float getVoiceVolume(void);
#endif
