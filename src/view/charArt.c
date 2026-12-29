// Character art: manifests, frame rects and lazily loaded textures (see
// include/view/charArt.h).
#include "view/charArt.h"
#include "shared/characters.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef struct ArtSlot {
    bool tried;           // manifest looked up
    bool present;         // manifest parsed
    CharArtInfo info;
    bool texTried;
    bool texLoaded;
    CharArtTextures tex;
} ArtSlot;
static ArtSlot g_art[CHAR_ART_MAX_ID];
static void copyField(char *dst, const char *src) {
    snprintf(dst, CHAR_ART_FILE, "%s", src);
}
static bool parseHex(const char *s, Color *out) {
    unsigned v;
    if (strlen(s) < 6 || sscanf(s, "%6x", &v) != 1) return false;
    *out = (Color){ (unsigned char)(v >> 16), (unsigned char)(v >> 8), (unsigned char)v, 255 };
    return true;
}
bool charArtParse(const char *text, CharArtInfo *out) {
    memset(out, 0, sizeof(*out));
    const char *p = text;
    char line[256];
    while (p != NULL && *p) {
        const char *nl = strchr(p, '\n');
        size_t len = nl ? (size_t)(nl - p) : strlen(p);
        if (len >= sizeof(line)) len = sizeof(line) - 1;
        memcpy(line, p, len);
        line[len] = '\0';
        p = nl ? nl + 1 : NULL;
        while (len > 0 && (line[len - 1] == '\r' || line[len - 1] == ' ')) line[--len] = '\0';
        if (line[0] == '#' || line[0] == '\0') continue;
        char *eq = strchr(line, '=');
        if (eq == NULL) continue;
        *eq = '\0';
        const char *key = line, *val = eq + 1;
        if (strcmp(key, "full") == 0) copyField(out->full.file, val);
        else if (strcmp(key, "full_frame") == 0) sscanf(val, "%d %d", &out->full.frameW, &out->full.frameH);
        else if (strcmp(key, "full_cols") == 0) out->full.cols = atoi(val);
        else if (strcmp(key, "full_top") == 0) out->full.top = atoi(val);
        else if (strcmp(key, "full_feet") == 0) out->full.feet = atoi(val);
        else if (strcmp(key, "bust") == 0) copyField(out->bust.file, val);
        else if (strcmp(key, "bust_frame") == 0) sscanf(val, "%d %d", &out->bust.frameW, &out->bust.frameH);
        else if (strcmp(key, "bust_cols") == 0) out->bust.cols = atoi(val);
        else if (strcmp(key, "cutin_attack") == 0) copyField(out->cutinAttack, val);
        else if (strcmp(key, "cutin_hurt") == 0) copyField(out->cutinHurt, val);
        else if (strcmp(key, "cutin_launch") == 0) sscanf(val, "%f %f", &out->launch.x, &out->launch.y);
        else if (strcmp(key, "cutin_face") == 0) sscanf(val, "%f %f", &out->face.x, &out->face.y);
        else if (strcmp(key, "projectile") == 0) copyField(out->projectile, val);
        else if (strcmp(key, "trail") == 0) copyField(out->trail, val);
        else if (strcmp(key, "impact") == 0) copyField(out->impact, val);
        else if (strcmp(key, "sparkle") == 0) copyField(out->sparkle, val);
        else if (strcmp(key, "band_top") == 0) out->hasBandColors = parseHex(val, &out->bandTop);
        else if (strcmp(key, "band_bottom") == 0) out->hasBandColors = out->hasBandColors && parseHex(val, &out->bandBottom);
    }
    const CharArtSheet *sheets[2] = { &out->full, &out->bust };
    for (int i = 0; i < 2; i++) {
        const CharArtSheet *s = sheets[i];
        if (s->file[0] == '\0' || s->frameW <= 0 || s->frameH <= 0 || s->cols <= 0) return false;
    }
    if (out->full.feet <= out->full.top || out->full.feet > out->full.frameH) {
        out->full.top = 0;
        out->full.feet = out->full.frameH;
    }
    return true;
}
// Folder of a roster character: its name in lower case ("lisa").
static bool artFolder(int characterId, char *out, size_t outSize) {
    if (characterId <= 0 || characterId >= CHAR_ART_MAX_ID) return false;
    CharacterDef def;
    getPredefinedCharacter(characterId, &def);
    if (def.characterId != characterId || def.name[0] == '\0' || def.name[0] == '?') return false;
    size_t n = 0;
    for (const char *c = def.name; *c && n + 1 < outSize; c++)
        out[n++] = (char)tolower((unsigned char)*c);
    out[n] = '\0';
    return n > 0;
}
const CharArtInfo *charArtInfo(int characterId) {
    if (characterId <= 0 || characterId >= CHAR_ART_MAX_ID) return NULL;
    ArtSlot *slot = &g_art[characterId];
    if (!slot->tried) {
        slot->tried = true;
        char folder[32];
        if (!artFolder(characterId, folder, sizeof(folder))) return NULL;
        char path[160];
        snprintf(path, sizeof(path), "%s/%s/art.txt", CHAR_ART_ROOT, folder);
        FILE *f = fopen(path, "rb");
        if (f == NULL) return NULL;
        char text[4096];
        size_t n = fread(text, 1, sizeof(text) - 1, f);
        fclose(f);
        text[n] = '\0';
        if (charArtParse(text, &slot->info)) {
            snprintf(slot->info.dir, sizeof(slot->info.dir), "%s/%s", CHAR_ART_ROOT, folder);
            slot->present = true;
        }
    }
    return slot->present ? &slot->info : NULL;
}
bool charArtHasSprites(int characterId) {
    return charArtInfo(characterId) != NULL;
}
bool charArtHasCutins(int characterId) {
    const CharArtInfo *a = charArtInfo(characterId);
    return a != NULL && a->cutinAttack[0] && a->cutinHurt[0] && a->projectile[0];
}
Rectangle charArtFrameRect(const CharArtSheet *sheet, int expr) {
    if (sheet == NULL || sheet->cols <= 0 || expr < 0 || expr >= EXPR_COUNT) return (Rectangle){ 0 };
    return (Rectangle){ (float)((expr % sheet->cols) * sheet->frameW), (float)((expr / sheet->cols) * sheet->frameH),
                        (float)sheet->frameW, (float)sheet->frameH };
}
static Texture2D loadArt(const char *dir, const char *file) {
    if (file[0] == '\0') return (Texture2D){ 0 };
    char path[160];
    snprintf(path, sizeof(path), "%s/%s", dir, file);
    if (!FileExists(path)) return (Texture2D){ 0 };
    Texture2D t = LoadTexture(path);
    if (t.id == 0) return t;
    GenTextureMipmaps(&t);
    SetTextureFilter(t, t.mipmaps > 1 ? TEXTURE_FILTER_TRILINEAR : TEXTURE_FILTER_BILINEAR);
    return t;
}
const CharArtTextures *charArtTextures(int characterId) {
    const CharArtInfo *a = charArtInfo(characterId);
    if (a == NULL || !IsWindowReady()) return NULL;
    ArtSlot *slot = &g_art[characterId];
    if (!slot->texTried) {
        slot->texTried = true;
        CharArtTextures *t = &slot->tex;
        t->full = loadArt(a->dir, a->full.file);
        t->bust = loadArt(a->dir, a->bust.file);
        t->cutinAttack = loadArt(a->dir, a->cutinAttack);
        t->cutinHurt = loadArt(a->dir, a->cutinHurt);
        t->projectile = loadArt(a->dir, a->projectile);
        t->trail = loadArt(a->dir, a->trail);
        t->impact = loadArt(a->dir, a->impact);
        t->sparkle = loadArt(a->dir, a->sparkle);
        slot->texLoaded = t->full.id != 0 && t->bust.id != 0;
    }
    return slot->texLoaded ? &slot->tex : NULL;
}
void charArtUnloadAll(void) {
    for (int i = 0; i < CHAR_ART_MAX_ID; i++) {
        ArtSlot *slot = &g_art[i];
        if (slot->texTried) {
            Texture2D *all[8] = { &slot->tex.full, &slot->tex.bust, &slot->tex.cutinAttack, &slot->tex.cutinHurt,
                                  &slot->tex.projectile, &slot->tex.trail, &slot->tex.impact, &slot->tex.sparkle };
            for (int k = 0; k < 8; k++)
                if (all[k]->id != 0) UnloadTexture(*all[k]);
        }
        slot->texTried = slot->texLoaded = false;
        memset(&slot->tex, 0, sizeof(slot->tex));
    }
}
Rectangle charArtFullDest(int characterId, Rectangle box) {
    const CharArtInfo *a = charArtInfo(characterId);
    if (a == NULL || box.height <= 0) return (Rectangle){ 0 };
    const CharArtSheet *s = &a->full;
    float k = box.height / (float)(s->feet - s->top);
    float w = s->frameW * k, h = s->frameH * k;
    return (Rectangle){ box.x + box.width / 2 - w / 2, box.y + box.height - s->feet * k, w, h };
}
Rectangle charArtDrawFull(int characterId, int expr, Rectangle box, Color tint) {
    const CharArtTextures *t = charArtTextures(characterId);
    Rectangle dest = charArtFullDest(characterId, box);
    if (t == NULL || dest.width <= 0) return (Rectangle){ 0 };
    DrawTexturePro(t->full, charArtFrameRect(&charArtInfo(characterId)->full, expr), dest, (Vector2){ 0, 0 }, 0.0f, tint);
    return dest;
}
void charArtDrawBust(int characterId, int expr, Rectangle dest, Color tint) {
    const CharArtTextures *t = charArtTextures(characterId);
    if (t == NULL || dest.width <= 0 || dest.height <= 0) return;
    DrawTexturePro(t->bust, charArtFrameRect(&charArtInfo(characterId)->bust, expr), dest, (Vector2){ 0, 0 }, 0.0f, tint);
}
