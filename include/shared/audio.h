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
    SFX_BIG_ATTACK,     // the gong: a combo that sent more than 10 lines breaks
    SFX_SURGE_TIER1,    // the B2B lantern reaches a tier (x4 / x8 / x12 / x24)
    SFX_SURGE_TIER2,
    SFX_SURGE_TIER3,
    SFX_SURGE_TIER4,
    SFX_SURGE_LAUNCH,   // one per surge comet as it leaves the lantern
    SFX_SURGE_BURST,    // a surge comet reaches the opponent's lantern
    SFX_SURGE_FIZZLE,   // a streak of x1-x3 breaks (no surge)
    SFX_LINE_DOUBLE,    // W-331: plain doubles and triples (SFX_LINE is the single)
    SFX_LINE_TRIPLE,
    SFX_FUSE_TICK,      // W-360: the incense fuse's last 2 s, a soft tick each half second
    SFX_TAIKO_ROLL,     // W-361: each finale step ("the lanterns burn down")
    SFX_ROUNDEND_DON,   // W-391 the round end (view/roundEnd.c): the KO moment
    SFX_ROUNDEND_LAUNCH,  // the loser's stack goes up as a firework shell
    SFX_ROUNDEND_BURST,   // ... and bursts (its boom lands ZEN_SEAL_HIT into the file)
    SFX_ROUNDEND_SWEEP,   // the winner's field is swept
    SFX_ROUNDEND_KO,      // the KO pose falls in
    SFX_ROUNDEND_STAMP,   // the hanko lands
    SFX_ROUNDEND_WIN,     // the banner drops
    SFX_ROUNDEND_POP,     // a speech bubble pops
    SFX_SLOW_LAND,        // W-366: the Shift + down slow drop reaches the floor
    SFX_NO_STAMINA,       // W-401: a hard drop refused for lack of stamina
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
#define SLOW_DROP_STEPS 10
int slowDropStep(int row, int rows);
int slowDropRequestCount(void);
void playSlowDropSfx(int step);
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
// W-316 Zen release: a glass shatter, a firework boom and its crackle, in
// four sizes picked by the lines released (zenrelease1..4.wav), and the ink
// seal's dull thump (zenstamp.wav). Both follow the SFX volume.
#define ZEN_RELEASE_SIZES 4
int zenReleaseSize(int lines);          // 0: 1-4 lines, 1: 5-7, 2: 8-15, 3: 16+
void playZenReleaseSfx(int lines);
int zenReleaseRequestCount(int size);   // releases played so far, by size (tests)
void playZenStampSfx(float gain);       // gain 0..1, under the SFX volume
int zenStampRequestCount(void);         // thumps played so far (tests)
// W-317 Forget the Theory: one crash per piece, heavier each time
// (theorycrash1..3.wav).
#define THEORY_CRASH_SOUNDS 3
void playTheoryCrashSfx(int nth);       // nth piece down, 0 first (held at the last)
int theoryCrashRequestCount(void);      // crashes played so far (tests)
#endif
