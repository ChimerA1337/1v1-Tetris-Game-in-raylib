#include "shared/audio.h"
#include "shared/music.h"
#include "shared/definitions.h"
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
    "data/sounds/bigattack.wav",
    "data/sounds/surge_tier1.wav",
    "data/sounds/surge_tier2.wav",
    "data/sounds/surge_tier3.wav",
    "data/sounds/surge_tier4.wav",
    "data/sounds/surge_launch.wav",
    "data/sounds/surge_burst.wav",
    "data/sounds/surge_fizzle.wav",
    "data/sounds/line_double.wav",
    "data/sounds/line_triple.wav",
    "data/sounds/fuse_tick.wav",
    "data/sounds/taiko_roll.wav",
    "data/sounds/roundend_don.wav",
    "data/sounds/roundend_launch.wav",
    "data/sounds/roundend_burst.wav",
    "data/sounds/roundend_sweep.wav",
    "data/sounds/roundend_ko.wav",
    "data/sounds/roundend_stamp.wav",
    "data/sounds/roundend_win.wav",
    "data/sounds/roundend_pop.wav",
    "data/sounds/slowland.wav",
    "data/sounds/nostamina.wav",
};
// W-300: the zen-line notes, one zither pluck per step of the zither's own
// pentatonic scale (tools/audio/gen_festival.py renders zenbank0..7.wav).
static Sound zenNotes[ZEN_NOTE_STEPS];
// W-366: the slow-drop beads, slowdrop0 (lowest) .. slowdrop9 (highest).
static Sound slowDropNotes[SLOW_DROP_STEPS];
static Sound surgeTicks[SURGE_TICK_STEPS];
// W-332: the three release comets launch and land 100 ms apart; each plays on
// its own alias so the next one does not cut the last off.
#define SURGE_VOICES 3
static Sound surgeLaunchVoices[SURGE_VOICES], surgeBurstVoices[SURGE_VOICES];
// W-316: the Zen release sizes and the ink seal's thump.
static Sound zenReleases[ZEN_RELEASE_SIZES];
static Sound zenStamp;
// W-317: Forget the Theory's crashes.
static Sound theoryCrashes[THEORY_CRASH_SOUNDS];
void initAudio(void) {
    if (audioReady) return;
    InitAudioDevice();
    if (!IsAudioDeviceReady()) return;
    for (int i = 0; i < SFX_NUM; i++) {
        sounds[i] = LoadSound(soundFiles[i]);
        if (!IsSoundValid(sounds[i])) {
        }
    }
    for (int i = 0; i < SURGE_VOICES; i++) {
        if (IsSoundValid(sounds[SFX_SURGE_LAUNCH])) surgeLaunchVoices[i] = LoadSoundAlias(sounds[SFX_SURGE_LAUNCH]);
        if (IsSoundValid(sounds[SFX_SURGE_BURST])) surgeBurstVoices[i] = LoadSoundAlias(sounds[SFX_SURGE_BURST]);
    }
    for (int i = 0; i < ZEN_NOTE_STEPS; i++) {
        char path[64];
        snprintf(path, sizeof(path), "data/sounds/zenbank%d.wav", i);
        zenNotes[i] = LoadSound(path);
    }
    for (int i = 0; i < SURGE_TICK_STEPS; i++) {
        char path[64];
        snprintf(path, sizeof(path), "data/sounds/surge_tick%d.wav", i);
        surgeTicks[i] = LoadSound(path);
    }
    for (int i = 0; i < ZEN_RELEASE_SIZES; i++) {
        char path[64];
        snprintf(path, sizeof(path), "data/sounds/zenrelease%d.wav", i + 1);
        zenReleases[i] = LoadSound(path);
    }
    zenStamp = LoadSound("data/sounds/zenstamp.wav");
    for (int i = 0; i < SLOW_DROP_STEPS; i++) {
        char path[64];
        snprintf(path, sizeof(path), "data/sounds/slowdrop%d.wav", i);
        slowDropNotes[i] = LoadSound(path);
    }
    for (int i = 0; i < THEORY_CRASH_SOUNDS; i++) {
        char path[64];
        snprintf(path, sizeof(path), "data/sounds/theorycrash%d.wav", i + 1);
        theoryCrashes[i] = LoadSound(path);
    }
    musicLoad();   // W-410: the menu theme's stream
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
    musicUnload();
    freeSpellSfx();
    for (int i = 0; i < SURGE_VOICES; i++) {
        if (IsSoundValid(surgeLaunchVoices[i])) UnloadSoundAlias(surgeLaunchVoices[i]);
        if (IsSoundValid(surgeBurstVoices[i])) UnloadSoundAlias(surgeBurstVoices[i]);
    }
    for (int i = 0; i < SFX_NUM; i++)
        if (IsSoundValid(sounds[i])) UnloadSound(sounds[i]);
    for (int i = 0; i < ZEN_NOTE_STEPS; i++)
        if (IsSoundValid(zenNotes[i])) UnloadSound(zenNotes[i]);
    for (int i = 0; i < SURGE_TICK_STEPS; i++)
        if (IsSoundValid(surgeTicks[i])) UnloadSound(surgeTicks[i]);
    for (int i = 0; i < ZEN_RELEASE_SIZES; i++)
        if (IsSoundValid(zenReleases[i])) UnloadSound(zenReleases[i]);
    if (IsSoundValid(zenStamp)) UnloadSound(zenStamp);
    for (int i = 0; i < SLOW_DROP_STEPS; i++)
        if (IsSoundValid(slowDropNotes[i])) UnloadSound(slowDropNotes[i]);
    for (int i = 0; i < THEORY_CRASH_SOUNDS; i++)
        if (IsSoundValid(theoryCrashes[i])) UnloadSound(theoryCrashes[i]);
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
        SetSoundPitch(sounds[id], 1.0f);
        PlaySound(sounds[id]);
    }
}
void playComboSfx(int combo) {
    int idx = combo - 2;
    if (idx < 0) idx = 0;
    if (idx > SFX_COMBO15 - SFX_COMBO0) idx = SFX_COMBO15 - SFX_COMBO0;
    playSfx(SFX_COMBO0 + idx);
}
// W-300: each zen line banked plays the next note up the zither's pentatonic
// scale; from the 8th line on the top note holds (17 semitones, about 1.4
// octaves up). Higher notes play a little softer so they never pierce.
static const int ZEN_SCALE[5] = { 0, 2, 5, 7, 9 };
int zenNoteStep(int bankedCount) {
    int i = bankedCount - 1;
    if (i < 0) i = 0;
    if (i > ZEN_NOTE_STEPS - 1) i = ZEN_NOTE_STEPS - 1;
    return i;
}
int zenNoteSemitone(int step) {
    if (step < 0) step = 0;
    if (step > ZEN_NOTE_STEPS - 1) step = ZEN_NOTE_STEPS - 1;
    return ZEN_SCALE[step % 5] + 12 * (step / 5);
}
float zenNoteVolume(int step) {
    return 1.0f - 0.022f * (float)zenNoteSemitone(step);
}
// A clear that banks several lines plays one chord: the note of the top new
// line, with the lowest new one under it (and the middle for 3+), each
// distinct, never stacked copies. Returns the voice count, steps high to low.
int zenBankChord(int before, int after, int steps[3]) {
    if (after <= before) return 0;
    int n = 0;
    int top = zenNoteStep(after), low = zenNoteStep(before + 1);
    steps[n++] = top;
    if (after - before >= 3) {
        int mid = zenNoteStep((before + 1 + after) / 2);
        if (mid != top && mid != low) steps[n++] = mid;
    }
    if (low != top) steps[n++] = low;
    return n;
}
static int zenNoteRequests = 0;
int zenNoteRequestCount(void) { return zenNoteRequests; }
void playZenBankSfx(int before, int after) {
    int steps[3];
    int n = zenBankChord(before, after, steps);
    for (int i = 0; i < n; i++) {
        zenNoteRequests++;
        if (!audioReady || !IsSoundValid(zenNotes[steps[i]])) continue;
        float under = i == 0 ? 1.0f : 0.6f;   // the lower voices sit under the top note
        SetSoundVolume(zenNotes[steps[i]], sfxVolume * zenNoteVolume(steps[i]) * under);
        PlaySound(zenNotes[steps[i]]);
    }
}
int surgeTickStep(int b2b) {
    int i = b2b - 1;
    if (i < 0) i = 0;
    if (i > SURGE_TICK_STEPS - 1) i = SURGE_TICK_STEPS - 1;
    return i;
}
static int surgeTickRequests = 0;
int surgeTickRequestCount(void) { return surgeTickRequests; }
void playSurgeTickSfx(int b2b) {
    surgeTickRequests++;
    int i = surgeTickStep(b2b);
    if (!audioReady || !IsSoundValid(surgeTicks[i])) return;
    SetSoundVolume(surgeTicks[i], sfxVolume);
    PlaySound(surgeTicks[i]);
}
void playSfxAt(SfxId id, float gain, float pitch) {
    if (id >= 0 && id < SFX_NUM) sfxRequests[id]++;
    if (!audioReady || id < 0 || id >= SFX_NUM || !IsSoundValid(sounds[id])) return;
    SetSoundVolume(sounds[id], sfxVolume * gain);
    SetSoundPitch(sounds[id], pitch);
    PlaySound(sounds[id]);
}
// W-332: one release comet's launch (voice 0-2, pitched up per comet) or landing.
void playSurgeVoice(SfxId id, int voice, float pitch) {
    if (id >= 0 && id < SFX_NUM) sfxRequests[id]++;
    if (!audioReady || (id != SFX_SURGE_LAUNCH && id != SFX_SURGE_BURST)) return;
    Sound *v = id == SFX_SURGE_LAUNCH ? surgeLaunchVoices : surgeBurstVoices;
    Sound snd = v[(voice % SURGE_VOICES + SURGE_VOICES) % SURGE_VOICES];
    if (!IsSoundValid(snd)) return;
    SetSoundVolume(snd, sfxVolume);
    SetSoundPitch(snd, pitch);
    PlaySound(snd);
}
// W-316: the release grows with the bank: modest under 5 lines, the firework
// from 5, big from the zen tier (8) and huge from twice that.
int zenReleaseSize(int lines) {
    if (lines >= 2 * ZEN_TIER_LINES) return 3;
    if (lines >= ZEN_TIER_LINES) return 2;
    return lines >= 5 ? 1 : 0;
}
static int zenReleaseRequests[ZEN_RELEASE_SIZES];
int zenReleaseRequestCount(int size) {
    return size >= 0 && size < ZEN_RELEASE_SIZES ? zenReleaseRequests[size] : 0;
}
void playZenReleaseSfx(int lines) {
    int size = zenReleaseSize(lines);
    zenReleaseRequests[size]++;
    if (!audioReady || !IsSoundValid(zenReleases[size])) return;
    SetSoundVolume(zenReleases[size], sfxVolume);
    PlaySound(zenReleases[size]);
}
static int zenStampRequests = 0;
int zenStampRequestCount(void) { return zenStampRequests; }
void playZenStampSfx(float gain) {
    zenStampRequests++;
    if (!audioReady || !IsSoundValid(zenStamp)) return;
    if (gain < 0.0f) gain = 0.0f;
    if (gain > 1.0f) gain = 1.0f;
    SetSoundVolume(zenStamp, sfxVolume * gain);
    PlaySound(zenStamp);
}
static int theoryCrashRequests = 0;
int theoryCrashRequestCount(void) { return theoryCrashRequests; }
void playTheoryCrashSfx(int nth) {
    theoryCrashRequests++;
    if (nth < 0) nth = 0;
    if (nth > THEORY_CRASH_SOUNDS - 1) nth = THEORY_CRASH_SOUNDS - 1;
    if (!audioReady || !IsSoundValid(theoryCrashes[nth])) return;
    SetSoundVolume(theoryCrashes[nth], sfxVolume);
    PlaySound(theoryCrashes[nth]);
}
// W-366: the slow drop's bead for a piece whose top is `row` rows down a
// field of `rows` rows: 9 at the top, 0 near the floor, so the notes descend.
int slowDropStep(int row, int rows) {
    if (rows <= 0) return 0;
    int n = 9 - row * 10 / rows;
    return n < 0 ? 0 : (n > SLOW_DROP_STEPS - 1 ? SLOW_DROP_STEPS - 1 : n);
}
static int slowDropRequests = 0;
int slowDropRequestCount(void) { return slowDropRequests; }
void playSlowDropSfx(int step) {
    slowDropRequests++;
    if (step < 0) step = 0;
    if (step > SLOW_DROP_STEPS - 1) step = SLOW_DROP_STEPS - 1;
    if (!audioReady || !IsSoundValid(slowDropNotes[step])) return;
    SetSoundVolume(slowDropNotes[step], sfxVolume);
    PlaySound(slowDropNotes[step]);
}
