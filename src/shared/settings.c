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
#include "shared/music.h"
#include <math.h>
#include "shared/definitions.h"
#include "model/minos.h"
#include "model/bot.h"
#include "net/series.h"
typedef struct Settings Settings;
Settings *createSettingsStruct() {
    Settings *settings = malloc(sizeof(Settings));
    return settings;
}
void freeSettings(Settings *settings) {
    free(settings);
}

static int clampi(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }
static float clampf(float v, float lo, float hi) { return v >= lo ? (v > hi ? hi : v) : lo; }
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
    bool sawRoster = false;
    // Keys of removed settings (Advanced, W-110; the colour and outline keys,
    // W-119) fall through every branch and are ignored.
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
        else if(strcmp(key, "BlockSize") == 0) settings->BlockSize = (int)value;
        else if(strcmp(key, "GhostMinoAlpha") == 0) settings->GhostMinoAlpha = value;
        else if(strcmp(key, "Das") == 0) settings->Das = value;
        else if(strcmp(key, "Arr") == 0) settings->Arr = value;
        else if(strcmp(key, "GarbageWarning") == 0) settings->GarbageWarning = (int)value;
        else if(strcmp(key, "FinesseSound") == 0) settings->FinesseSound = (int)value;
        else if(strcmp(key, "PieceSymbols") == 0) settings->PieceSymbols = (int)value;
        else if(strcmp(key, "VoiceVolume") == 0) settings->VoiceVolume = value;
        else if(strcmp(key, "SpellVoices") == 0) settings->SpellVoices = value != 0.0f;
        else if(strcmp(key, "SfxVolume") == 0) settings->SfxVolume = value;
        // W-410: a new key; the MusicVolume of the old music (0..1, W-100
        // removed it) still sits in old files and is ignored
        else if(strcmp(key, "MusicLevel") == 0) settings->MusicLevel = value;
        else if(strcmp(key, "GlowEnabled") == 0) settings->GlowEnabled = (int)value;
        else if(strcmp(key, "BloomScale") == 0) settings->BloomScale = value;
        else if(strcmp(key, "Vignette") == 0) settings->VignetteStrength = value;
        else if(strcmp(key, "ShakeEnabled") == 0) settings->ShakeEnabled = (int)value;
        else if(strcmp(key, "ShakeScale") == 0) settings->ShakeScale = value;
        else if(strcmp(key, "ParticlesEnabled") == 0) settings->ParticlesEnabled = (int)value;
        else if(strcmp(key, "ParticleScale") == 0) settings->ParticleScale = value;
        else if(strcmp(key, "GraphicsPreset") == 0) settings->GraphicsPreset = (int)value;
        else if(strcmp(key, "BackgroundsEnabled") == 0) settings->BackgroundsEnabled = (int)value;
        else if(strcmp(key, "CutinsEnabled") == 0) settings->CutinsEnabled = (int)value != 0;
        else if(strcmp(key, "CharacterInBoard") == 0) settings->CharacterInBoard = (int)value != 0;
        else if(strcmp(key, "ZenStyle") == 0) settings->ZenStyle = (int)value == ZEN_STYLE_CLASSIC ? ZEN_STYLE_CLASSIC : ZEN_STYLE_INK;
        else if(strcmp(key, "BotEnabled") == 0) settings->BotEnabled = (int)value;
        else if(strcmp(key, "HardDrop") == 0) settings->HardDrop = (int)value;
        else if(strcmp(key, "SoftDrop") == 0) settings->SoftDrop = (int)value;
        else if(strcmp(key, "MoveLeft") == 0) settings->MoveLeft = (int)value;
        else if(strcmp(key, "MoveRight") == 0) settings->MoveRight = (int)value;
        else if(strcmp(key, "RotateLeft") == 0) settings->RotateLeft = (int)value;
        else if(strcmp(key, "RotateRight") == 0) settings->RotateRight = (int)value;
        else if(strcmp(key, "Rotate180") == 0) settings->Rotate180 = (int)value;
        else if(strcmp(key, "Hold") == 0) settings->Hold = (int)value;
        else if(strcmp(key, "Ability1") == 0) settings->Ability1 = (int)value;
        else if(strcmp(key, "Ability2") == 0) settings->Ability2 = (int)value;
        else if(strcmp(key, "Ability3") == 0) settings->Ability3 = (int)value;
        else if(strcmp(key, "SlowDrop") == 0) settings->SlowDrop = (int)value;
        else if(strcmp(key, "Restart") == 0) settings->Restart = (int)value;
        else if(strcmp(key, "ChatKey") == 0) settings->ChatKey = (int)value;
        else if(strcmp(key, "ChatMuted") == 0) settings->ChatMuted = value != 0.0f;
        else if(strcmp(key, "Parry") == 0) { /* W-180: legacy parry key from old settings files, ignored */ }
        else if(strcmp(key, "BotDifficulty") == 0) settings->BotDifficulty = (int)value;
        else if(strcmp(key, "BotPreset") == 0) settings->BotPreset = (int)value;
        else if(strcmp(key, "BotSeries") == 0) settings->BotSeries = (int)value;
        else if(strcmp(key, "BotRoster") == 0) sawRoster = (int)value >= BOT_ROSTER_VERSION;
    }
    // W-181: a file without BotRoster indexes the old six-style roster.
    if (!sawRoster) settings->BotPreset = botPresetFromLegacy(settings->BotPreset);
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
    settings->Das = clampf(settings->Das, 0.0f, 1.0f);
    settings->Arr = clampf(settings->Arr, 0.0f, 0.2f);
    settings->StartX = clampi(settings->StartX, 0, 2000);
    settings->StartY = clampi(settings->StartY, 0, 2000);
    settings->OpponentStartX = clampi(settings->OpponentStartX, 0, 2000);
    settings->VoiceVolume = clampf(settings->VoiceVolume, 0.0f, 1.0f);
    settings->SfxVolume = clampf(settings->SfxVolume, 0.0f, 1.0f);
    settings->MusicLevel = clampf(settings->MusicLevel, 0.0f, 100.0f);
    settings->ShakeScale = clampf(settings->ShakeScale, 0.0f, 2.0f);
    settings->VignetteStrength = clampf(settings->VignetteStrength, 0.0f, 1.0f);
    settings->ParticleScale = clampf(settings->ParticleScale, 0.0f, 2.0f);
#ifdef WEB_BUILD
    // the page scales the fixed 1600x900 canvas to the browser (web/shell.html)
    settings->ScreenWidth = SCREEN_WIDTH;
    settings->ScreenHeight = SCREEN_HEIGHT;
#endif
    settings->BlockSize = fitBlockSize(settings);
    settings->BotDifficulty = clampi(settings->BotDifficulty, 0, BOT_DIFFICULTY_COUNT - 1);
    settings->BotPreset = clampi(settings->BotPreset, 0, BOT_PRESET_COUNT - 1);
    if (!seriesValidLocalFormat(settings->BotSeries)) settings->BotSeries = 1;
    printf("\nSettings loaded from %s\n", filename);
}
int *settingsBind(Settings *settings, int i) {
    int *slots[SETTINGS_BIND_COUNT] = {
        &settings->HardDrop, &settings->SoftDrop, &settings->SlowDrop, &settings->MoveLeft,
        &settings->MoveRight, &settings->RotateLeft, &settings->RotateRight, &settings->Rotate180,
        &settings->Ability1, &settings->Ability2, &settings->Ability3, &settings->Hold,
        &settings->Restart, &settings->ChatKey,
    };
    return (i >= 0 && i < SETTINGS_BIND_COUNT) ? slots[i] : NULL;
}
int abilityKey(const Settings *settings, int slot) {
    if (slot == 1) return settings->Ability2;
    if (slot == 2) return settings->Ability3;
    return settings->Ability1;
}
void saveBotChoice(const char *filename, int difficulty, int preset) {
    Settings *saved = createSettingsStruct();
    loadSettings(saved, filename);
    saved->BotDifficulty = difficulty;
    saved->BotPreset = preset;
    saveSettings(saved, filename);
    freeSettings(saved);
}
void saveBotSeries(const char *filename, int format) {
    Settings *saved = createSettingsStruct();
    loadSettings(saved, filename);
    saved->BotSeries = seriesValidLocalFormat(format) ? format : 1;
    saveSettings(saved, filename);
    freeSettings(saved);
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
    fprintf(file, "BlockSize=%d\n", settings->BlockSize);
    fprintf(file, "GhostMinoAlpha=%.2f\n", settings->GhostMinoAlpha);
    fprintf(file, "Das=%.4f\n", settings->Das);
    fprintf(file, "Arr=%.4f\n", settings->Arr);
    fprintf(file, "GarbageWarning=%d\n", settings->GarbageWarning);
    fprintf(file, "FinesseSound=%d\n", settings->FinesseSound);
    fprintf(file, "PieceSymbols=%d\n", settings->PieceSymbols);
    fprintf(file, "VoiceVolume=%.4f\n", settings->VoiceVolume);
    fprintf(file, "SpellVoices=%d\n", settings->SpellVoices ? 1 : 0);
    fprintf(file, "SfxVolume=%.4f\n", settings->SfxVolume);
    fprintf(file, "MusicLevel=%d\n", (int)lroundf(clampf(settings->MusicLevel, 0.0f, 100.0f)));
    fprintf(file, "GlowEnabled=%d\n", settings->GlowEnabled);
    fprintf(file, "BloomScale=%.4f\n", settings->BloomScale);
    fprintf(file, "Vignette=%.4f\n", settings->VignetteStrength);
    fprintf(file, "ShakeEnabled=%d\n", settings->ShakeEnabled);
    fprintf(file, "ShakeScale=%.4f\n", settings->ShakeScale);
    fprintf(file, "ParticlesEnabled=%d\n", settings->ParticlesEnabled);
    fprintf(file, "ParticleScale=%.4f\n", settings->ParticleScale);
    fprintf(file, "GraphicsPreset=%d\n", settings->GraphicsPreset);
    fprintf(file, "BackgroundsEnabled=%d\n", settings->BackgroundsEnabled);
    fprintf(file, "CutinsEnabled=%d\n", settings->CutinsEnabled);
    fprintf(file, "CharacterInBoard=%d\n", settings->CharacterInBoard);
    fprintf(file, "ZenStyle=%d\n", settings->ZenStyle);
    fprintf(file, "HardDrop=%d\n", settings->HardDrop);
    fprintf(file, "SoftDrop=%d\n", settings->SoftDrop);
    fprintf(file, "MoveLeft=%d\n", settings->MoveLeft);
    fprintf(file, "MoveRight=%d\n", settings->MoveRight);
    fprintf(file, "RotateLeft=%d\n", settings->RotateLeft);
    fprintf(file, "RotateRight=%d\n", settings->RotateRight);
    fprintf(file, "Rotate180=%d\n", settings->Rotate180);
    fprintf(file, "Hold=%d\n", settings->Hold);
    fprintf(file, "Ability1=%d\n", settings->Ability1);
    fprintf(file, "Ability2=%d\n", settings->Ability2);
    fprintf(file, "Ability3=%d\n", settings->Ability3);
    fprintf(file, "SlowDrop=%d\n", settings->SlowDrop);
    fprintf(file, "Restart=%d\n", settings->Restart);
    fprintf(file, "ChatKey=%d\n", settings->ChatKey);
    fprintf(file, "ChatMuted=%d\n", settings->ChatMuted ? 1 : 0);
    fprintf(file, "BotDifficulty=%d\n", settings->BotDifficulty);
    fprintf(file, "BotPreset=%d\n", settings->BotPreset);
    fprintf(file, "BotRoster=%d\n", BOT_ROSTER_VERSION);
    fprintf(file, "BotSeries=%d\n", settings->BotSeries);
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
    settings->BlockSize = BLOCKSIZE;
    settings->GhostMinoAlpha = 0.5;
    settings->Das = 0.16;
    settings->Arr = 0.0;
    settings->GarbageWarning = 0;
    settings->FinesseSound = 0;
    settings->PieceSymbols = 0;
    settings->VoiceVolume = 1.0f;
    settings->SpellVoices = 0;
    settings->SfxVolume = 1.0f;
    settings->MusicLevel = MUSIC_LEVEL_DEFAULT;
    settings->GlowEnabled = 1;
    settings->BloomScale = 1.0f;
    settings->VignetteStrength = 0.32f;
    settings->ShakeEnabled = 1;
    settings->ShakeScale = 0.15f;
    settings->ParticlesEnabled = 1;
    settings->ParticleScale = 1.0f;
    settings->GraphicsPreset = 3;
    settings->BackgroundsEnabled = 1;
    settings->CutinsEnabled = 1;
    settings->CharacterInBoard = 1;
    settings->ZenStyle = ZEN_STYLE_INK;   // W-315: the blended Ink is the default
    settings->BotEnabled = 0;
    settings->HardDrop = KEY_SPACE;
    settings->SoftDrop = KEY_DOWN;
    settings->MoveLeft = KEY_LEFT;
    settings->MoveRight = KEY_RIGHT;
    settings->RotateLeft = KEY_Z;
    settings->RotateRight = KEY_X;
    settings->Rotate180 = KEY_V;
    settings->Hold = KEY_C;
    settings->Ability1 = KEY_A;
    settings->Ability2 = KEY_S;
    settings->Ability3 = KEY_D;
    settings->SlowDrop = KEY_LEFT_SHIFT;
    settings->Restart = KEY_R;
    settings->ChatKey = KEY_T;
    settings->ChatMuted = 0;
    settings->BotDifficulty = BOT_DIFFICULTY_DEFAULT;
    settings->BotPreset = 0;
    settings->BotSeries = 1;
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
// The largest BlockSize (up to the chosen one) at which every board layout fits:
// - height: the board with its buffer rows, plus the ability bar under it
//   (10 + 52 px) and a small margin, inside the window;
// - vs bot (the widest match): player stats, board, next, gap, bot stats, bot
//   board and bot next side by side inside the window (startVsAiGame's layout);
// - the settings preview: board and next panel right of the list, inside the
//   1600-wide menu canvas (settingsPreviewX is 1050 for any size that fits).
int fitBlockSize(const Settings *s) {
    int bs = s->BlockSize;
    int gw = s->GridWidth > 0 ? s->GridWidth : 1, gh = s->GridHeight > 0 ? s->GridHeight : 1;
    int hMax = (s->ScreenHeight - s->StartY - 70) / gh;
    // startVsAiGame centres T = 2*board + next(3bs+3) + 2*260 + 140 and then puts
    // the bot's own next column (3 + 3bs) after the bot board, so the row ends at
    // (W + T) / 2 + 3 + 3bs; that must be <= W.
    int wMax = (s->ScreenWidth - 669) / (2 * gw + 9);
    int pMax = (SCREEN_WIDTH - 1050 - (int)(2 * OUTLINE_THICKNESS) - 8 - 10) / (gw + 3);
    if (hMax < bs) bs = hMax;
    if (wMax < bs) bs = wMax;
    if (pMax < bs) bs = pMax;
    if (bs < 5) bs = 5;
    return bs;
}
