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
    float OutlineThickness;
    float BoardlineThickness;
    int BlockSize;
    Color BoardColor;
    Color TopRowsColor;
    Color OutlineColor;
    Color BoardEdgeColor;
    Color GarbageColor;
    Color MinoColors[7];
    float GhostMinoAlpha;
    float Das;
    float Arr;
    int GarbageWarning;
    int FinesseSound;
    float MusicVolume;
    float VoiceVolume;
    float SfxVolume;
    int GlowEnabled;
    float BloomScale;
    float VignetteStrength;
    int ShakeEnabled;
    float ShakeScale;
    int ParticlesEnabled;
    float ParticleScale;
    int GraphicsPreset;
    int Advanced;
    int BackgroundsEnabled;
    int BotEnabled;
    int HardDrop;
    int SoftDrop;
    int MoveLeft;
    int MoveRight;
    int RotateLeft;
    int RotateRight;
    int Rotate180;
    int Hold;
    int Parry;
}Settings;
Settings *createSettingsStruct();
void loadSettings(Settings *settings, const char *filename);
void saveSettings(Settings *settings, const char *filename);
void setDefaultSettings(Settings *settings);
void freeSettings(Settings *settings);
void editHardDropBind(Settings *settings, int binding);
void applyGraphicsPreset(Settings *settings, int preset);
#endif
