#include <stdio.h>
#ifdef WEB_BUILD
#include <emscripten.h>
#include <string.h>
EM_JS(char*, webLoadFile, (const char *path), {
    const s = localStorage.getItem("tetorisu:" + UTF8ToString(path));
    if (!s) return 0;
    const b = lengthBytesUTF8(s) + 1;
    const p = _malloc(b);
    stringToUTF8(s, p, b);
    return p;
});
EM_JS(void, webSaveFileStr, (const char *path, const char *data), {
    localStorage.setItem("tetorisu:" + UTF8ToString(path), UTF8ToString(data));
});
#endif
#include <stdlib.h>
#include "raylib.h"
#include "shared/settings.h"
#include "shared/definitions.h"
#include "model/minos.h"
typedef struct Settings Settings;
Settings *createSettingsStruct() {
    Settings *settings = malloc(sizeof(Settings));
    return settings;
}
void freeSettings(Settings *settings) {
    free(settings);
}

static int clampi(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }
static float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
void loadSettings(Settings *settings, const char *filename) {
    setDefaultSettings(settings);
#ifdef WEB_BUILD
    char *webData = webLoadFile(filename);
    FILE *file = webData ? fmemopen(webData, strlen(webData), "r") : NULL;
#else
    FILE *file = fopen(filename, "r");
#endif
    if (!file) {
        setDefaultSettings(settings);
#ifdef WEB_BUILD
        applyGraphicsPreset(settings, 0);
#endif
        return;
    }
    char key[64];
    float value;
    while(fscanf(file, "%63[^=]=%f\n", key, &value) == 2) {
        if(strcmp(key, "StartX") == 0) settings->StartX = (int)value;
        else if(strcmp(key, "StartY") == 0) settings->StartY = (int)value;
        else if(strcmp(key, "OpponentStartX") == 0) settings->OpponentStartX = (int)value;
        else if(strcmp(key, "ScreenWidth") == 0) settings->ScreenWidth = (int)value;
        else if(strcmp(key, "ScreenHeight") == 0) settings->ScreenHeight = (int)value;
        else if(strcmp(key, "FrameRate") == 0) settings->FrameRate = (int)value;
        else if(strcmp(key, "GridWidth") == 0) settings->GridWidth = (int)value;
        else if(strcmp(key, "GridHeight") == 0) settings->GridHeight = (int)value;
        else if(strcmp(key, "PreviewMinoCount") == 0) settings->PreviewMinoCount = (int)value;
        else if(strcmp(key, "BoardOutlineThickness") == 0) settings->OutlineThickness = value;
        else if(strcmp(key, "BoardlineThickness") == 0) settings->BoardlineThickness = value;
        else if(strcmp(key, "BlockSize") == 0) settings->BlockSize = (int)value;
        else if(strcmp(key, "BoardColorR") == 0) settings->BoardColor.r = (int)value;
        else if(strcmp(key, "BoardColorG") == 0) settings->BoardColor.g = (int)value;
        else if(strcmp(key, "BoardColorB") == 0) settings->BoardColor.b = (int)value;
        else if(strcmp(key, "BoardColorA") == 0) settings->BoardColor.a = (int)value;
        else if(strcmp(key, "TopRowsColorR") == 0) settings->TopRowsColor.r = (int)value;
        else if(strcmp(key, "TopRowsColorG") == 0) settings->TopRowsColor.g = (int)value;
        else if(strcmp(key, "TopRowsColorB") == 0) settings->TopRowsColor.b = (int)value;
        else if(strcmp(key, "TopRowsColorA") == 0) settings->TopRowsColor.a = (int)value;
        else if(strcmp(key, "OutlineColorR") == 0) settings->OutlineColor.r = (int)value;
        else if(strcmp(key, "OutlineColorG") == 0) settings->OutlineColor.g = (int)value;
        else if(strcmp(key, "OutlineColorB") == 0) settings->OutlineColor.b = (int)value;
        else if(strcmp(key, "OutlineColorA") == 0) settings->OutlineColor.a = (int)value;
        else if(strcmp(key, "BoardEdgeColorR") == 0) settings->BoardEdgeColor.r = (int)value;
        else if(strcmp(key, "BoardEdgeColorG") == 0) settings->BoardEdgeColor.g = (int)value;
        else if(strcmp(key, "BoardEdgeColorB") == 0) settings->BoardEdgeColor.b = (int)value;
        else if(strcmp(key, "BoardEdgeColorA") == 0) settings->BoardEdgeColor.a = (int)value;
        else if(strcmp(key, "GarbageColorR") == 0) settings->GarbageColor.r = (int)value;
        else if(strcmp(key, "GarbageColorG") == 0) settings->GarbageColor.g = (int)value;
        else if(strcmp(key, "GarbageColorB") == 0) settings->GarbageColor.b = (int)value;
        else if(strcmp(key, "GarbageColorA") == 0) settings->GarbageColor.a = (int)value;
        else if(strcmp(key, "MinoColorIR") == 0) settings->MinoColors[MinoI].r = (int)value;
        else if(strcmp(key, "MinoColorIG") == 0) settings->MinoColors[MinoI].g = (int)value;
        else if(strcmp(key, "MinoColorIB") == 0) settings->MinoColors[MinoI].b = (int)value;
        else if(strcmp(key, "MinoColorIA") == 0) settings->MinoColors[MinoI].a = (int)value;
        else if(strcmp(key, "MinoColorOR") == 0) settings->MinoColors[MinoO].r = (int)value;
        else if(strcmp(key, "MinoColorOG") == 0) settings->MinoColors[MinoO].g = (int)value;
        else if(strcmp(key, "MinoColorOB") == 0) settings->MinoColors[MinoO].b = (int)value;
        else if(strcmp(key, "MinoColorOA") == 0) settings->MinoColors[MinoO].a = (int)value;
        else if(strcmp(key, "MinoColorTR") == 0) settings->MinoColors[MinoT].r = (int)value;
        else if(strcmp(key, "MinoColorTG") == 0) settings->MinoColors[MinoT].g = (int)value;
        else if(strcmp(key, "MinoColorTB") == 0) settings->MinoColors[MinoT].b = (int)value;
        else if(strcmp(key, "MinoColorTA") == 0) settings->MinoColors[MinoT].a = (int)value;
        else if(strcmp(key, "MinoColorLR") == 0) settings->MinoColors[MinoL].r = (int)value;
        else if(strcmp(key, "MinoColorLG") == 0) settings->MinoColors[MinoL].g = (int)value;
        else if(strcmp(key, "MinoColorLB") == 0) settings->MinoColors[MinoL].b = (int)value;
        else if(strcmp(key, "MinoColorLA") == 0) settings->MinoColors[MinoL].a = (int)value;
        else if(strcmp(key, "MinoColorJR") == 0) settings->MinoColors[MinoJ].r = (int)value;
        else if(strcmp(key, "MinoColorJG") == 0) settings->MinoColors[MinoJ].g = (int)value;
        else if(strcmp(key, "MinoColorJB") == 0) settings->MinoColors[MinoJ].b = (int)value;
        else if(strcmp(key, "MinoColorJA") == 0) settings->MinoColors[MinoJ].a = (int)value;
        else if(strcmp(key, "MinoColorSR") == 0) settings->MinoColors[MinoS].r = (int)value;
        else if(strcmp(key, "MinoColorSG") == 0) settings->MinoColors[MinoS].g = (int)value;
        else if(strcmp(key, "MinoColorSB") == 0) settings->MinoColors[MinoS].b = (int)value;
        else if(strcmp(key, "MinoColorSA") == 0) settings->MinoColors[MinoS].a = (int)value;
        else if(strcmp(key, "MinoColorZR") == 0) settings->MinoColors[MinoZ].r = (int)value;
        else if(strcmp(key, "MinoColorZG") == 0) settings->MinoColors[MinoZ].g = (int)value;
        else if(strcmp(key, "MinoColorZB") == 0) settings->MinoColors[MinoZ].b = (int)value;
        else if(strcmp(key, "MinoColorZA") == 0) settings->MinoColors[MinoZ].a = (int)value;
        else if(strcmp(key, "GhostMinoAlpha") == 0) settings->GhostMinoAlpha = value;
        else if(strcmp(key, "Das") == 0) settings->Das = value;
        else if(strcmp(key, "Arr") == 0) settings->Arr = value;
        else if(strcmp(key, "GarbageWarning") == 0) settings->GarbageWarning = (int)value;
        else if(strcmp(key, "FinesseSound") == 0) settings->FinesseSound = (int)value;
        else if(strcmp(key, "MusicVolume") == 0) settings->MusicVolume = value;
        else if(strcmp(key, "VoiceVolume") == 0) settings->VoiceVolume = value;
        else if(strcmp(key, "SfxVolume") == 0) settings->SfxVolume = value;
        else if(strcmp(key, "GlowEnabled") == 0) settings->GlowEnabled = (int)value;
        else if(strcmp(key, "BloomScale") == 0) settings->BloomScale = value;
        else if(strcmp(key, "Vignette") == 0) settings->VignetteStrength = value;
        else if(strcmp(key, "ShakeEnabled") == 0) settings->ShakeEnabled = (int)value;
        else if(strcmp(key, "ShakeScale") == 0) settings->ShakeScale = value;
        else if(strcmp(key, "ParticlesEnabled") == 0) settings->ParticlesEnabled = (int)value;
        else if(strcmp(key, "ParticleScale") == 0) settings->ParticleScale = value;
        else if(strcmp(key, "GraphicsPreset") == 0) settings->GraphicsPreset = (int)value;
        else if(strcmp(key, "Advanced") == 0) settings->Advanced = (int)value;
        else if(strcmp(key, "BackgroundsEnabled") == 0) settings->BackgroundsEnabled = (int)value;
        else if(strcmp(key, "BotEnabled") == 0) settings->BotEnabled = (int)value;
        else if(strcmp(key, "HardDrop") == 0) settings->HardDrop = (int)value;
        else if(strcmp(key, "SoftDrop") == 0) settings->SoftDrop = (int)value;
        else if(strcmp(key, "MoveLeft") == 0) settings->MoveLeft = (int)value;
        else if(strcmp(key, "MoveRight") == 0) settings->MoveRight = (int)value;
        else if(strcmp(key, "RotateLeft") == 0) settings->RotateLeft = (int)value;
        else if(strcmp(key, "RotateRight") == 0) settings->RotateRight = (int)value;
        else if(strcmp(key, "Rotate180") == 0) settings->Rotate180 = (int)value;
        else if(strcmp(key, "Hold") == 0) settings->Hold = (int)value;
        else if(strcmp(key, "Parry") == 0) settings->Parry = (int)value;
    }
    fclose(file);
#ifdef WEB_BUILD
    free(webData);
#endif
    settings->GridWidth = clampi(settings->GridWidth, 4, 40);
    settings->GridHeight = clampi(settings->GridHeight, 4, 40);
    settings->BlockSize = clampi(settings->BlockSize, 5, 100);
    settings->PreviewMinoCount = clampi(settings->PreviewMinoCount, 1, 8);
    settings->ScreenWidth = clampi(settings->ScreenWidth, 320, 7680);
    settings->ScreenHeight = clampi(settings->ScreenHeight, 240, 4320);
    settings->BloomScale = clampf(settings->BloomScale, 0.0f, 2.0f);
    settings->MusicVolume = clampf(settings->MusicVolume, 0.0f, 1.0f);
    settings->VoiceVolume = clampf(settings->VoiceVolume, 0.0f, 1.0f);
    settings->SfxVolume = clampf(settings->SfxVolume, 0.0f, 1.0f);
    settings->ShakeScale = clampf(settings->ShakeScale, 0.0f, 2.0f);
    settings->VignetteStrength = clampf(settings->VignetteStrength, 0.0f, 1.0f);
    settings->ParticleScale = clampf(settings->ParticleScale, 0.0f, 2.0f);
    printf("\nSettings loaded from %s\n", filename);
}
void saveSettings(Settings *settings, const char *filename) {
#ifdef WEB_BUILD
    char *memBuf = NULL;
    size_t memSize = 0;
    FILE *file = open_memstream(&memBuf, &memSize);
#else
    FILE *file = fopen(filename, "w");
#endif
    if (!file) {
        printf("Failed to open settings file for writing: %s\n", filename);
        return;
    }
    fprintf(file, "StartX=%d\n", settings->StartX);
    fprintf(file, "StartY=%d\n", settings->StartY);
    fprintf(file, "OpponentStartX=%d\n", settings->OpponentStartX);
    fprintf(file, "ScreenWidth=%d\n", settings->ScreenWidth);
    fprintf(file, "ScreenHeight=%d\n", settings->ScreenHeight);
    fprintf(file, "FrameRate=%d\n", settings->FrameRate);
    fprintf(file, "GridWidth=%d\n", settings->GridWidth);
    fprintf(file, "GridHeight=%d\n", settings->GridHeight);
    fprintf(file, "PreviewMinoCount=%d\n", settings->PreviewMinoCount);
    fprintf(file, "BoardOutlineThickness=%.2f\n", settings->OutlineThickness);
    fprintf(file, "BoardlineThickness=%.2f\n", settings->BoardlineThickness);
    fprintf(file, "BlockSize=%d\n", settings->BlockSize);
    fprintf(file, "BoardColorR=%d\n", settings->BoardColor.r);
    fprintf(file, "BoardColorG=%d\n", settings->BoardColor.g);
    fprintf(file, "BoardColorB=%d\n", settings->BoardColor.b);
    fprintf(file, "BoardColorA=%d\n", settings->BoardColor.a);
    fprintf(file, "TopRowsColorR=%d\n", settings->TopRowsColor.r);
    fprintf(file, "TopRowsColorG=%d\n", settings->TopRowsColor.g);
    fprintf(file, "TopRowsColorB=%d\n", settings->TopRowsColor.b);
    fprintf(file, "TopRowsColorA=%d\n", settings->TopRowsColor.a);
    fprintf(file, "OutlineColorR=%d\n", settings->OutlineColor.r);
    fprintf(file, "OutlineColorG=%d\n", settings->OutlineColor.g);
    fprintf(file, "OutlineColorB=%d\n", settings->OutlineColor.b);
    fprintf(file, "OutlineColorA=%d\n", settings->OutlineColor.a);
    fprintf(file, "BoardEdgeColorR=%d\n", settings->BoardEdgeColor.r);
    fprintf(file, "BoardEdgeColorG=%d\n", settings->BoardEdgeColor.g);
    fprintf(file, "BoardEdgeColorB=%d\n", settings->BoardEdgeColor.b);
    fprintf(file, "BoardEdgeColorA=%d\n", settings->BoardEdgeColor.a);
    fprintf(file, "GarbageColorR=%d\n", settings->GarbageColor.r);
    fprintf(file, "GarbageColorG=%d\n", settings->GarbageColor.g);
    fprintf(file, "GarbageColorB=%d\n", settings->GarbageColor.b);
    fprintf(file, "GarbageColorA=%d\n", settings->GarbageColor.a);
    fprintf(file, "MinoColorIR=%d\n", settings->MinoColors[MinoI].r);
    fprintf(file, "MinoColorIG=%d\n", settings->MinoColors[MinoI].g);
    fprintf(file, "MinoColorIB=%d\n", settings->MinoColors[MinoI].b);
    fprintf(file, "MinoColorIA=%d\n", settings->MinoColors[MinoI].a);
    fprintf(file, "MinoColorOR=%d\n", settings->MinoColors[MinoO].r);
    fprintf(file, "MinoColorOG=%d\n", settings->MinoColors[MinoO].g);
    fprintf(file, "MinoColorOB=%d\n", settings->MinoColors[MinoO].b);
    fprintf(file, "MinoColorOA=%d\n", settings->MinoColors[MinoO].a);
    fprintf(file, "MinoColorTR=%d\n", settings->MinoColors[MinoT].r);
    fprintf(file, "MinoColorTG=%d\n", settings->MinoColors[MinoT].g);
    fprintf(file, "MinoColorTB=%d\n", settings->MinoColors[MinoT].b);
    fprintf(file, "MinoColorTA=%d\n", settings->MinoColors[MinoT].a);
    fprintf(file, "MinoColorLR=%d\n", settings->MinoColors[MinoL].r);
    fprintf(file, "MinoColorLG=%d\n", settings->MinoColors[MinoL].g);
    fprintf(file, "MinoColorLB=%d\n", settings->MinoColors[MinoL].b);
    fprintf(file, "MinoColorLA=%d\n", settings->MinoColors[MinoL].a);
    fprintf(file, "MinoColorJR=%d\n", settings->MinoColors[MinoJ].r);
    fprintf(file, "MinoColorJG=%d\n", settings->MinoColors[MinoJ].g);
    fprintf(file, "MinoColorJB=%d\n", settings->MinoColors[MinoJ].b);
    fprintf(file, "MinoColorJA=%d\n", settings->MinoColors[MinoJ].a);
    fprintf(file, "MinoColorSR=%d\n", settings->MinoColors[MinoS].r);
    fprintf(file, "MinoColorSG=%d\n", settings->MinoColors[MinoS].g);
    fprintf(file, "MinoColorSB=%d\n", settings->MinoColors[MinoS].b);
    fprintf(file, "MinoColorSA=%d\n", settings->MinoColors[MinoS].a);
    fprintf(file, "MinoColorZR=%d\n", settings->MinoColors[MinoZ].r);
    fprintf(file, "MinoColorZG=%d\n", settings->MinoColors[MinoZ].g);
    fprintf(file, "MinoColorZB=%d\n", settings->MinoColors[MinoZ].b);
    fprintf(file, "MinoColorZA=%d\n", settings->MinoColors[MinoZ].a);
    fprintf(file, "GhostMinoAlpha=%.2f\n", settings->GhostMinoAlpha);
    fprintf(file, "Das=%.4f\n", settings->Das);
    fprintf(file, "Arr=%.4f\n", settings->Arr);
    fprintf(file, "GarbageWarning=%d\n", settings->GarbageWarning);
    fprintf(file, "FinesseSound=%d\n", settings->FinesseSound);
    fprintf(file, "MusicVolume=%.4f\n", settings->MusicVolume);
    fprintf(file, "VoiceVolume=%.4f\n", settings->VoiceVolume);
    fprintf(file, "SfxVolume=%.4f\n", settings->SfxVolume);
    fprintf(file, "GlowEnabled=%d\n", settings->GlowEnabled);
    fprintf(file, "BloomScale=%.4f\n", settings->BloomScale);
    fprintf(file, "Vignette=%.4f\n", settings->VignetteStrength);
    fprintf(file, "ShakeEnabled=%d\n", settings->ShakeEnabled);
    fprintf(file, "ShakeScale=%.4f\n", settings->ShakeScale);
    fprintf(file, "ParticlesEnabled=%d\n", settings->ParticlesEnabled);
    fprintf(file, "ParticleScale=%.4f\n", settings->ParticleScale);
    fprintf(file, "GraphicsPreset=%d\n", settings->GraphicsPreset);
    fprintf(file, "Advanced=%d\n", settings->Advanced);
    fprintf(file, "BackgroundsEnabled=%d\n", settings->BackgroundsEnabled);
    fprintf(file, "HardDrop=%d\n", settings->HardDrop);
    fprintf(file, "SoftDrop=%d\n", settings->SoftDrop);
    fprintf(file, "MoveLeft=%d\n", settings->MoveLeft);
    fprintf(file, "MoveRight=%d\n", settings->MoveRight);
    fprintf(file, "RotateLeft=%d\n", settings->RotateLeft);
    fprintf(file, "RotateRight=%d\n", settings->RotateRight);
    fprintf(file, "Rotate180=%d\n", settings->Rotate180);
    fprintf(file, "Hold=%d\n", settings->Hold);
    fprintf(file, "Parry=%d\n", settings->Parry);
    fclose(file);
#ifdef WEB_BUILD
    webSaveFileStr(filename, memBuf);
    free(memBuf);
#endif
}
void setDefaultSettings(Settings *settings) {
    settings->StartX = 350;
    settings->StartY = 100;
    settings->OpponentStartX = 1069;
    settings->ScreenWidth = SCREEN_WIDTH;
    settings->ScreenHeight = SCREEN_HEIGHT;
    settings->FrameRate = FRAME_RATE;
    settings->GridWidth = GRID_WIDTH;
    settings->GridHeight = GRID_HEIGHT;
    settings->PreviewMinoCount = PREVIEW_PIECE_COUNT;
    settings->OutlineThickness = OUTLINE_THICKNESS;
    settings->BoardlineThickness = BOARD_OUTLINE_THICKNESS;
    settings->BlockSize = BLOCKSIZE;
    settings->BoardColor = (Color){30, 34, 52, 255};
    settings->TopRowsColor = (Color){48, 56, 88, 255};
    settings->OutlineColor = (Color){90, 100, 140, 255};
    settings->BoardEdgeColor = WHITE;
    settings->GarbageColor = (Color) {220, 220, 220, 255};
    settings->MinoColors[MinoI] = SKYBLUE;
    settings->MinoColors[MinoO] = YELLOW;
    settings->MinoColors[MinoT] = PURPLE;
    settings->MinoColors[MinoL] = ORANGE;
    settings->MinoColors[MinoJ] = DARKBLUE;
    settings->MinoColors[MinoS] = GREEN;
    settings->MinoColors[MinoZ] = RED;
    settings->GhostMinoAlpha = 0.5;
    settings->Das = 0.16;
    settings->Arr = 0.0;
    settings->GarbageWarning = 0;
    settings->FinesseSound = 0;
    settings->MusicVolume = 1.0f;
    settings->VoiceVolume = 1.0f;
    settings->SfxVolume = 1.0f;
    settings->GlowEnabled = 1;
    settings->BloomScale = 1.0f;
    settings->VignetteStrength = 0.32f;
    settings->ShakeEnabled = 1;
    settings->ShakeScale = 0.15f;
    settings->ParticlesEnabled = 1;
    settings->ParticleScale = 1.0f;
    settings->GraphicsPreset = 3;
    settings->Advanced = 0;
    settings->BackgroundsEnabled = 1;
    settings->BotEnabled = 0;
    settings->HardDrop = KEY_SPACE;
    settings->SoftDrop = KEY_DOWN;
    settings->MoveLeft = KEY_LEFT;
    settings->MoveRight = KEY_RIGHT;
    settings->RotateLeft = KEY_Z;
    settings->RotateRight = KEY_X;
    settings->Rotate180 = KEY_V;
    settings->Hold = KEY_C;
    settings->Parry = KEY_B;
}
void applyGraphicsPreset(Settings *settings, int preset) {
    settings->GraphicsPreset = preset;
    switch (preset) {
        case 0:
            settings->GlowEnabled = 0;
            settings->BloomScale = 0.0f;
            settings->VignetteStrength = 0.0f;
            settings->ShakeEnabled = 0;
            settings->ShakeScale = 0.0f;
            settings->ParticlesEnabled = 0;
            settings->ParticleScale = 0.0f;
            settings->FrameRate = 60;
            break;
        case 1:
            settings->GlowEnabled = 1;
            settings->BloomScale = 0.5f;
            settings->VignetteStrength = 0.2f;
            settings->ShakeEnabled = 1;
            settings->ShakeScale = 0.5f;
            settings->ParticlesEnabled = 1;
            settings->ParticleScale = 0.5f;
            settings->FrameRate = 120;
            break;
        case 2:
            settings->GlowEnabled = 1;
            settings->BloomScale = 0.75f;
            settings->VignetteStrength = 0.25f;
            settings->ShakeEnabled = 1;
            settings->ShakeScale = 0.75f;
            settings->ParticlesEnabled = 1;
            settings->ParticleScale = 0.75f;
            settings->FrameRate = 144;
            break;
        case 3:
            settings->GlowEnabled = 1;
            settings->BloomScale = 1.0f;
            settings->VignetteStrength = 0.32f;
            settings->ShakeEnabled = 1;
            settings->ShakeScale = 1.0f;
            settings->ParticlesEnabled = 1;
            settings->ParticleScale = 1.0f;
            settings->FrameRate = 240;
            break;
        default: break;
    }
}
