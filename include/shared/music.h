#ifndef MUSIC_H
#define MUSIC_H
#include <stdbool.h>
// W-410: the menu theme (data/music/menu.ogg, a seamless 87.8 s loop). It plays
// on every menu screen and never in a match: it fades out over 0.6 s when a
// match starts, fades back in over 1.0 s on the way back, and a return from a
// match restarts it from 0. Moving between menu screens leaves it alone.
#define MUSIC_FILE "data/music/menu.ogg"
#define MUSIC_LEVEL_DEFAULT 60        // Settings -> Music volume, 0..100
#define MUSIC_GAIN_SCALE 0.35f        // gain at level 100; the SFX run at 1.0
#define MUSIC_FADE_OUT_S 0.6f
#define MUSIC_FADE_IN_S 1.0f

// The pure part: no audio device needed.
bool musicScreenIsMenu(int whichMenu);           // a WhichMenu: not gamingMenu / multiplayerMenu
float musicLevelGain(float level);               // 0.35 x level/100, clamped
float musicTargetGain(int whichMenu, float level);  // what the fades head for: 0 in a match
float musicFadeStep(float envelope, bool up, float dt);  // 0..1, in over 1.0 s, out over 0.6 s

typedef enum MusicCmd {
    MUSIC_CMD_NONE = 0,
    MUSIC_CMD_START,    // play from 0
    MUSIC_CMD_RESTART,  // back from a match: seek to 0 and fade in again
    MUSIC_CMD_STOP,     // faded out, or the level is 0: stop streaming
} MusicCmd;
typedef struct MusicFader {
    float envelope;     // 0..1, times musicLevelGain gives the stream volume
    bool streaming;     // the stream is playing and updated each frame
    bool leftMenu;      // a match started since the track last (re)started
} MusicFader;
// One frame. outputLive is false while the browser still holds the audio
// context suspended (no user gesture yet): the fade-in waits for it.
MusicCmd musicFaderStep(MusicFader *f, int whichMenu, float level, float dt, bool outputLive);
float musicFaderGain(const MusicFader *f, float level);

// The device part. initAudio/freeAudio call musicLoad/musicUnload.
void musicLoad(void);
void musicUnload(void);
void musicFrame(int whichMenu, float level, float dt);
const MusicFader *musicFader(void);
// W-420: where the menu theme is in its loop (seconds, 0..87.8), or -1 when it
// is not audibly playing: level 0, not streaming (the fade gap, a match), no
// audio device or file, or the browser still holding the audio suspended. The
// menu scene's moments follow it. The pure rule: musicPlayingPosition.
float musicPositionSeconds(void);
float musicPlayingPosition(bool loaded, bool streaming, bool live, bool playing, float played);
int musicStartCount(void);   // START + RESTART commands so far (tests)
#endif
