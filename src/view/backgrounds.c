#include "view/backgrounds.h"
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static Texture2D bgTex[MAX_BACKGROUNDS];
static int bgCount = 0;
static int bgIndex = 0;
static bool bgLoaded = false;
static int cmpName(const void *a, const void *b) {
    return strcmp((const char *)a, (const char *)b);
}
void backgroundsLoad(void) {
    if (bgLoaded) return;
    bgLoaded = true;
    bgCount = 0;
    if (!IsWindowReady()) return;
    DIR *d = opendir("data/backgrounds");
    if (d == NULL) return;
    static char names[MAX_BACKGROUNDS][128];
    struct dirent *e;
    while ((e = readdir(d)) != NULL && bgCount < MAX_BACKGROUNDS) {
        size_t l = strlen(e->d_name);
        if (l < 5 || l >= sizeof(names[0]) || strcmp(e->d_name + l - 4, ".png") != 0) continue;
        memcpy(names[bgCount], e->d_name, l + 1);
        bgCount++;
    }
    closedir(d);
    qsort(names, (size_t)bgCount, sizeof(names[0]), cmpName);
    int valid = 0;
    for (int i = 0; i < bgCount; i++) {
        char path[160];
        snprintf(path, sizeof(path), "data/backgrounds/%s", names[i]);
        Texture2D t = LoadTexture(path);
        if (t.id != 0) {
            bgTex[valid++] = t;
        }
    }
    bgCount = valid;
    bgIndex = 0;
}
void backgroundsFree(void) {
    if (!bgLoaded) return;
    for (int i = 0; i < bgCount; i++)
        if (bgTex[i].id != 0) UnloadTexture(bgTex[i]);
    bgCount = 0;
    bgIndex = 0;
    bgLoaded = false;
}
int backgroundsCount(void) { return bgCount; }
void backgroundsAdvance(void) {
    if (bgCount > 0) bgIndex = (bgIndex + 1) % bgCount;
}
void drawBackgroundIfEnabled(Settings *settings, int screenW, int screenH) {
    if (settings == NULL || !settings->BackgroundsEnabled) return;
    if (bgCount == 0 || bgIndex < 0 || bgIndex >= bgCount) return;
    Texture2D t = bgTex[bgIndex];
    if (t.id == 0) return;
    float scale = (float)screenW / (float)t.width;
    if ((float)screenH / (float)t.height > scale) scale = (float)screenH / (float)t.height;
    Rectangle dest = { ((float)screenW - t.width * scale) / 2.0f,
                       ((float)screenH - t.height * scale) / 2.0f,
                       t.width * scale, t.height * scale };
    DrawTexturePro(t, (Rectangle){ 0, 0, (float)t.width, (float)t.height },
                   dest, (Vector2){ 0, 0 }, 0.0f, WHITE);
}
