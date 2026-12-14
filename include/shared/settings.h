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
    Color MinoColors[7]; // indexed by MinoType (I,O,T,L,J,S,Z)
    float GhostMinoAlpha;
    float Das;
    float Arr;          // seconds between DAS repeats after the initial DAS; 0 = fire once, fly to the edge
    int GarbageWarning; // 0 = line at post-garbage stack height, 1 = also blinking red tint
    int FinesseSound;   // 1 = play the whistle on finesse errors, 0 = silent (default)
    int GlowEnabled;    // 1 = bloom/glow post-process shader, 0 = raw render (default 1)
    float BloomScale;   // multiplier on the glow contribution of the post shader (default 1)
    float VignetteStrength; // 0..1 vignette strength in the post shader
    int ShakeEnabled;   // 1 = screen shake on big clears (default 1)
    float ShakeScale;   // multiplier on shake magnitude (default 1)
    int ParticlesEnabled; // 1 = particle bursts on line clears (default 1)
    float ParticleScale;  // 0..2 multiplier on burst particle count (default 1)
    int GraphicsPreset;   // 0=Minimal 1=Low 2=Medium 3=High 4=Custom (default High)
    int BotEnabled;
    int HardDrop;
    int SoftDrop;
    int MoveLeft;
    int MoveRight;
    int RotateLeft;
    int RotateRight;
    int Rotate180;
    int Hold;
}Settings;

Settings *createSettingsStruct();
void loadSettings(Settings *settings, const char *filename);
void saveSettings(Settings *settings, const char *filename);
void setDefaultSettings(Settings *settings);
void printSettings(Settings *settings);
void freeSettings(Settings *settings);

void editHardDropBind(Settings *settings, int binding);
// Applies a graphics preset (0=Minimal 1=Low 2=Medium 3=High); 4=Custom touches nothing.
void applyGraphicsPreset(Settings *settings, int preset);

#endif