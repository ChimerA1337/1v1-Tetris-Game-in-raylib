#ifndef AUDIO_H
#define AUDIO_H
#include <stdbool.h>
typedef enum SfxId {
    SFX_HOVER = 0,
    SFX_CLICK,
    SFX_LINE,
    SFX_TETRIS,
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
    SFX_PARRY,
    SFX_PARRY_WHIFF,
    SFX_HEARTBEAT,
    SFX_LASTSTAND,
    SFX_GARBAGE_SIREN,
    SFX_NUM
} SfxId;
typedef enum MusicId {
    MUSIC_TITLE = 0,
    MUSIC_BATTLE,
    MUSIC_STORY,
    MUSIC_VICTORY,
    MUSIC_DEFEAT,
    MUSIC_LASTSTAND,
    MUSIC_COUNT
} MusicId;
void initAudio(void);
void freeAudio(void);
void playSfx(SfxId id);
void playComboSfx(int combo);
void playSpellSfx(const char *filename);
void initMusic(void);
void freeMusic(void);
void playMusic(MusicId id, bool loop);
void stopMusic(void);
void updateMusic(void);
void setMusicVolume(float volume);
void setSfxVolume(float volume);
void setVoiceVolume(float volume);
float getMusicVolume(void);
float getSfxVolume(void);
float getVoiceVolume(void);
#endif
