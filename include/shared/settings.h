#ifndef SETTINGS_H
#define SETTINGS_H
#include <string.h>
#include "raylib.h"
typedef struct Settings {
    int StartX;
    int StartY;
    int OpponentStartX;
    int ScreenWidth;
    int ScreenHeight;
    int FrameRate;
    int GridWidth;
    int GridHeight;
    int PreviewMinoCount;
    int BlockSize;
    float GhostMinoAlpha;
    float Das;
    float Arr;
    int GarbageWarning;
    int FinesseSound;
    int PieceSymbols;  // colour-blind aid: a faint per-type mark on each mino cell
    float VoiceVolume;
    int SpellVoices;   // W-275: play the spell voice wavs (off by default); the callouts always show
    float SfxVolume;
    float MusicLevel;  // W-410: the menu theme, 0..100 (MusicLevel=60); 0 streams nothing
    int GlowEnabled;
    float BloomScale;
    float VignetteStrength;
    int ShakeEnabled;
    float ShakeScale;
    int ParticlesEnabled;
    float ParticleScale;
    int GraphicsPreset;
    int BackgroundsEnabled;
    int CutinsEnabled;  // character cut-in bands in a match (VISUAL_DIRECTION 6, CUTIN_SPEC)
    int CharacterInBoard;  // each well tinted in its character's colour, with a faint watermark of them
    int ZenStyle;  // W-310: how Jiawei's Zen looks: ZEN_STYLE_INK (default, W-315) or ZEN_STYLE_CLASSIC
    int BotEnabled;
    int HardDrop;
    int SoftDrop;
    int MoveLeft;
    int MoveRight;
    int RotateLeft;
    int RotateRight;
    int Rotate180;
    int Hold;
    int Ability1;  // W-460: the three ability keys (A / S / D by default)
    int Ability2;
    int Ability3;
    int SlowDrop;  // W-460: held with Soft drop for the slow drop (Left Shift by default)
    int Restart;   // W-260: hold to restart (solo) / forfeit (vs bot, online)
    int ChatKey;   // W-321: opens the chat in a match (default T; "/" opens it in command mode)
    int ChatMuted; // W-321: hide the opponent's chat messages
    int BotDifficulty;
    int BotPreset;
    int BotSeries; // W-370: vs bot 1 (single game), 3, 5 or 7 (best of)
}Settings;
#define ZEN_STYLE_CLASSIC 0
#define ZEN_STYLE_INK 1
Settings *createSettingsStruct();
void loadSettings(Settings *settings, const char *filename);
// BlockSize clamped so the board, the vs-bot layout and the settings preview fit.
int fitBlockSize(const Settings *settings);
void saveSettings(Settings *settings, const char *filename);
void setDefaultSettings(Settings *settings);
void freeSettings(Settings *settings);
void editHardDropBind(Settings *settings, int binding);
// W-460: every key bind in Settings, in the Controls order. settingsBind(s, i)
// is the i-th bind's slot (NULL past the end).
#define SETTINGS_BIND_COUNT 14
int *settingsBind(Settings *settings, int i);
// The ability key of slot 0..2 (Ability1..3).
int abilityKey(const Settings *settings, int slot);
void applyGraphicsPreset(Settings *settings, int preset);
// Writes only BotDifficulty/BotPreset into the file, keeping every other saved
// value (unsaved settings-menu edits in memory are not written).
void saveBotChoice(const char *filename, int difficulty, int preset);
// W-370: the same for BotSeries.
void saveBotSeries(const char *filename, int format);
#endif
