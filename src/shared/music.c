#include "shared/music.h"
#include "view/menu.h"
#include "raylib.h"
#include <math.h>
#ifdef WEB_BUILD
#include <emscripten.h>
// The browser keeps miniaudio's AudioContext suspended until a user gesture
// (web/shell.html resumes it on the first key, miniaudio on the first click).
EM_JS(int, webAudioRunning, (void), {
    try {
        var m = window.miniaudio;
        if (!m || !m.devices) return 0;
        for (var i = 0; i < m.devices.length; i++) {
            var d = m.devices[i];
            if (d && d.webaudio && d.webaudio.state === 'running') return 1;
        }
    } catch (e) {}
    return 0;
});
#endif

bool musicScreenIsMenu(int whichMenu) {
    // the results card and the round end live inside the match screens
    return whichMenu != gamingMenu && whichMenu != multiplayerMenu;
}
float musicLevelGain(float level) {
    if (!(level > 0.0f)) return 0.0f;
    if (level > 100.0f) level = 100.0f;
    return MUSIC_GAIN_SCALE * level / 100.0f;
}
float musicTargetGain(int whichMenu, float level) {
    return musicScreenIsMenu(whichMenu) ? musicLevelGain(level) : 0.0f;
}
float musicFadeStep(float envelope, bool up, float dt) {
    if (dt < 0.0f) dt = 0.0f;
    envelope += up ? dt / MUSIC_FADE_IN_S : -dt / MUSIC_FADE_OUT_S;
    return envelope < 0.0f ? 0.0f : (envelope > 1.0f ? 1.0f : envelope);
}
MusicCmd musicFaderStep(MusicFader *f, int whichMenu, float level, float dt, bool outputLive) {
    if (musicLevelGain(level) <= 0.0f) {   // level 0: no stream at all
        MusicCmd cmd = f->streaming ? MUSIC_CMD_STOP : MUSIC_CMD_NONE;
        f->streaming = false;
        f->leftMenu = false;
        f->envelope = 0.0f;
        return cmd;
    }
    if (musicScreenIsMenu(whichMenu)) {
        MusicCmd cmd = MUSIC_CMD_NONE;
        if (!f->streaming) {
            cmd = MUSIC_CMD_START;
            f->streaming = true;
            f->envelope = 0.0f;
        } else if (f->leftMenu) {      // back from a match before the fade-out ended
            cmd = MUSIC_CMD_RESTART;
            f->envelope = 0.0f;
        }
        f->leftMenu = false;
        if (outputLive) f->envelope = musicFadeStep(f->envelope, true, dt);
        return cmd;
    }
    if (!f->streaming) return MUSIC_CMD_NONE;
    f->leftMenu = true;
    f->envelope = musicFadeStep(f->envelope, false, dt);
    if (f->envelope > 0.0f) return MUSIC_CMD_NONE;
    f->streaming = false;
    f->leftMenu = false;
    return MUSIC_CMD_STOP;
}
float musicFaderGain(const MusicFader *f, float level) {
    return f->envelope * musicLevelGain(level);
}

static Music g_music;
static bool g_musicLoaded = false;
static MusicFader g_fader;
static int g_starts = 0;
static bool g_outputLive = false;
void musicLoad(void) {
    if (g_musicLoaded || !IsAudioDeviceReady() || !FileExists(MUSIC_FILE)) return;
    g_music = LoadMusicStream(MUSIC_FILE);
    if (!IsMusicValid(g_music)) return;
    g_music.looping = true;   // the whole file loops from 0, no intro
    g_musicLoaded = true;
}
void musicUnload(void) {
    if (g_musicLoaded) {
        StopMusicStream(g_music);
        UnloadMusicStream(g_music);
    }
    g_musicLoaded = false;
    g_fader = (MusicFader){ 0 };
}
void musicFrame(int whichMenu, float level, float dt) {
#ifdef WEB_BUILD
    bool live = webAudioRunning() != 0;
#else
    bool live = true;
#endif
    g_outputLive = live;
    if (dt > 0.1f) dt = 0.1f;   // a long load frame never skips a whole fade
    MusicCmd cmd = musicFaderStep(&g_fader, whichMenu, level, dt, live);
    if (cmd == MUSIC_CMD_START || cmd == MUSIC_CMD_RESTART) g_starts++;
    if (!g_musicLoaded) return;
    switch (cmd) {
        case MUSIC_CMD_START:
            PlayMusicStream(g_music);
            break;
        case MUSIC_CMD_RESTART:
            StopMusicStream(g_music);   // rewinds to 0
            PlayMusicStream(g_music);
            break;
        case MUSIC_CMD_STOP:
            StopMusicStream(g_music);
            break;
        default: break;
    }
    if (!g_fader.streaming) return;
    SetMusicVolume(g_music, musicFaderGain(&g_fader, level));
    UpdateMusicStream(g_music);
}
float musicPlayingPosition(bool loaded, bool streaming, bool live, bool playing, float played) {
    if (!loaded || !streaming || !live || !playing || !(played >= 0.0f) || isinf(played)) return -1.0f;
    return played;
}
float musicPositionSeconds(void) {
    bool playing = g_musicLoaded && g_fader.streaming && IsMusicStreamPlaying(g_music);
    return musicPlayingPosition(g_musicLoaded, g_fader.streaming, g_outputLive, playing,
                                playing ? GetMusicTimePlayed(g_music) : -1.0f);
}
const MusicFader *musicFader(void) { return &g_fader; }
int musicStartCount(void) { return g_starts; }
