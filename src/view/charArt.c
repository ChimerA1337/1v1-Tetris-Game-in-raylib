// Character art: manifests, frame rects and lazily loaded textures (see
// include/view/charArt.h).
#include "view/charArt.h"
#include "shared/characters.h"
#include "view/theme.h"
#include "view/ui.h"
#include "rlgl.h"
#include <ctype.h>
#include <math.h>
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
    bool silTried;        // W-420: the menu scene's silhouette
    Texture2D silhouette;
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
        else if (strcmp(key, "line_win") == 0) snprintf(out->lineWin, sizeof(out->lineWin), "%s", val);
        else if (strcmp(key, "line_ko") == 0) snprintf(out->lineKo, sizeof(out->lineKo), "%s", val);
        else if (strcmp(key, "cutin_ult") == 0) {
            // up to CHAR_ART_ULT_FRAMES file names, separated by spaces
            out->ultFrames = 0;
            char buf[256];
            snprintf(buf, sizeof(buf), "%s", val);
            for (char *tok = strtok(buf, " \t"); tok != NULL && out->ultFrames < CHAR_ART_ULT_FRAMES;
                 tok = strtok(NULL, " \t"))
                copyField(out->cutinUlt[out->ultFrames++], tok);
        } else if (strcmp(key, "cutin_ult_face") == 0) sscanf(val, "%f %f", &out->ultFace.x, &out->ultFace.y);
        else if (strcmp(key, "ult_full") == 0) copyField(out->ultFull.file, val);
        else if (strcmp(key, "ult_full_top") == 0) out->ultFull.top = atoi(val);
        else if (strcmp(key, "ult_full_feet") == 0) out->ultFull.feet = atoi(val);
        else if (strcmp(key, "ult_bust") == 0) copyField(out->ultBust, val);
        else if (strcmp(key, "ult_bust_face") == 0) sscanf(val, "%f %f", &out->ultBustFace.x, &out->ultBustFace.y);
        else if (strcmp(key, "ult_bust_eyes") == 0)
            out->ultBustHasEyes = sscanf(val, "%f %f %f %f", &out->ultBustEyes[0].x, &out->ultBustEyes[0].y,
                                         &out->ultBustEyes[1].x, &out->ultBustEyes[1].y) == 4;
    }
    if (out->ultFrames > 0 && (out->ultFace.x <= 0.0f || out->ultFace.x >= 1.0f || out->ultFace.y <= 0.0f ||
                               out->ultFace.y >= 1.0f))
        out->ultFace = (Vector2){ 0.5f, 0.42f };
    if (out->ultBust[0] && (out->ultBustFace.x <= 0.0f || out->ultBustFace.x >= 1.0f || out->ultBustFace.y <= 0.0f ||
                            out->ultBustFace.y >= 1.0f))
        out->ultBustFace = (Vector2){ 0.5f, 0.44f };
    for (int k = 0; k < 2 && out->ultBustHasEyes; k++)
        if (out->ultBustEyes[k].x <= 0.0f || out->ultBustEyes[k].x >= 1.0f || out->ultBustEyes[k].y <= 0.0f ||
            out->ultBustEyes[k].y >= 1.0f)
            out->ultBustHasEyes = false;
    if (out->ultBust[0] == '\0') out->ultBustHasEyes = false;
    const CharArtSheet *s = &out->full;
    if (s->file[0] == '\0' || s->frameW <= 0 || s->frameH <= 0 || s->cols <= 0) return false;
    if (out->full.feet <= out->full.top || out->full.feet > out->full.frameH) {
        out->full.top = 0;
        out->full.feet = out->full.frameH;
    }
    // the ultimate's standing pose: one frame the size of the sheet's
    CharArtSheet *u = &out->ultFull;
    u->frameW = s->frameW;
    u->frameH = s->frameH;
    u->cols = 1;
    if (u->feet <= u->top || u->feet > u->frameH) {
        u->top = out->full.top;
        u->feet = out->full.feet;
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
bool charArtHasUltCutin(int characterId) {
    const CharArtInfo *a = charArtInfo(characterId);
    return charArtHasCutins(characterId) && a->ultFrames > 0;
}
bool charArtHasUltBust(int characterId) {
    const CharArtInfo *a = charArtInfo(characterId);
    return a != NULL && a->ultBust[0] != '\0';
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
// The well watermark, baked once when the art loads: the neutral frame from
// hat to feet as a white silhouette whose alpha keeps the drawing's light
// and dark (dark lines show as gaps), so a tint colours it in one draw.
// W-400: `ink` bakes it the other way round for paper (dark lines darkest),
// for the ultimate's pose under Zen's sumi.
static Texture2D bakeMark(const char *dir, const char *file, Rectangle fr, bool ink) {
    if (file[0] == '\0') return (Texture2D){ 0 };
    char path[160];
    snprintf(path, sizeof(path), "%s/%s", dir, file);
    if (!FileExists(path)) return (Texture2D){ 0 };
    Image img = LoadImage(path);
    if (img.data == NULL) return (Texture2D){ 0 };
    if (fr.width <= 0) fr = (Rectangle){ 0, 0, (float)img.width, (float)img.height };   // the whole image
    if (fr.x + fr.width > img.width || fr.y + fr.height > img.height) {
        UnloadImage(img);
        return (Texture2D){ 0 };
    }
    ImageCrop(&img, fr);
    ImageFormat(&img, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    unsigned char *px = img.data;
    for (int i = 0; i < img.width * img.height; i++) {
        unsigned char *p = px + i * 4;
        float l = (0.299f * p[0] + 0.587f * p[1] + 0.114f * p[2]) / 255.0f;
        float al = p[3] / 255.0f * (ink ? 0.30f + 0.70f * (1.0f - l) : 0.35f + 0.65f * l);
        p[0] = p[1] = p[2] = 255;
        p[3] = (unsigned char)(al * 255.0f + 0.5f);
    }
    Texture2D t = LoadTextureFromImage(img);
    UnloadImage(img);
    if (t.id == 0) return t;
    GenTextureMipmaps(&t);
    SetTextureFilter(t, t.mipmaps > 1 ? TEXTURE_FILTER_TRILINEAR : TEXTURE_FILTER_BILINEAR);
    return t;
}
static Texture2D bakeWatermark(const CharArtInfo *a, const CharArtSheet *sheet, int expr, bool ink) {
    Rectangle fr = charArtFrameRect(sheet, expr);
    fr.y += sheet->top;
    fr.height = (float)(sheet->feet - sheet->top);
    if (fr.width <= 0 || fr.height <= 0) return (Texture2D){ 0 };
    return bakeMark(a->dir, sheet->file, fr, ink);
}
const CharArtTextures *charArtTextures(int characterId) {
    const CharArtInfo *a = charArtInfo(characterId);
    if (a == NULL || !IsWindowReady()) return NULL;
    ArtSlot *slot = &g_art[characterId];
    if (!slot->texTried) {
        slot->texTried = true;
        CharArtTextures *t = &slot->tex;
        t->full = loadArt(a->dir, a->full.file);
        t->watermark = bakeWatermark(a, &a->full, EXPR_NEUTRAL, false);
        t->ultMark = bakeWatermark(a, &a->ultFull, 0, true);
        for (int k = 0; k < a->ultFrames; k++) t->cutinUlt[k] = loadArt(a->dir, a->cutinUlt[k]);
        t->ultBust = loadArt(a->dir, a->ultBust);
        t->ultBustMark = bakeMark(a->dir, a->ultBust, (Rectangle){ 0 }, true);
        t->cutinAttack = loadArt(a->dir, a->cutinAttack);
        t->cutinHurt = loadArt(a->dir, a->cutinHurt);
        t->projectile = loadArt(a->dir, a->projectile);
        t->trail = loadArt(a->dir, a->trail);
        t->impact = loadArt(a->dir, a->impact);
        t->sparkle = loadArt(a->dir, a->sparkle);
        slot->texLoaded = t->full.id != 0;
    }
    return slot->texLoaded ? &slot->tex : NULL;
}
// W-420: the menu scene's cast silhouette, from the neutral frame's alpha.
// The drawings carry opaque magic (Lisa's wisps, Jiawei's swirls) that would
// read as blobs in a silhouette, so the mask is opened: eroded by r (thin
// strands vanish), the largest blob kept (the body), grown back by r+1 inside
// the drawing; then the legs (the bottom 30 %, thinner than 2r) are regrown
// from the body through the drawing. The edges keep the drawing's alpha.
static void rangeFilter(unsigned char *dst, const unsigned char *src, unsigned char *tmp, int w, int h, int r, bool grow) {
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            unsigned char v = grow ? 0 : 1;
            for (int k = -r; k <= r; k++) {
                int xx = x + k;
                unsigned char p = xx >= 0 && xx < w ? src[y * w + xx] : 0;
                if (grow ? p : !p) { v = grow ? 1 : 0; break; }
            }
            tmp[y * w + x] = v;
        }
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            unsigned char v = grow ? 0 : 1;
            for (int k = -r; k <= r; k++) {
                int yy = y + k;
                unsigned char p = yy >= 0 && yy < h ? tmp[yy * w + x] : 0;
                if (grow ? p : !p) { v = grow ? 1 : 0; break; }
            }
            dst[y * w + x] = v;
        }
}
// Flood fill from every set pixel of `seed` (at rows >= y0) through `through`,
// marking into seed. stack holds w*h ints.
static void floodFrom(unsigned char *seed, const unsigned char *through, int *stack, int w, int h, int y0) {
    int sp = 0;
    for (int i = y0 * w; i < w * h; i++)
        if (seed[i]) stack[sp++] = i;
    while (sp > 0) {
        int i = stack[--sp], x = i % w, y = i / w;
        const int nb[4] = { x > 0 ? i - 1 : -1, x < w - 1 ? i + 1 : -1, y > y0 ? i - w : -1, y < h - 1 ? i + w : -1 };
        for (int k = 0; k < 4; k++)
            if (nb[k] >= 0 && through[nb[k]] && !seed[nb[k]]) {
                seed[nb[k]] = 1;
                stack[sp++] = nb[k];
            }
    }
}
bool charArtSilhouetteImage(const CharArtInfo *a, Image *out) {
    *out = (Image){ 0 };
    if (a == NULL || a->full.file[0] == '\0' || a->full.feet <= a->full.top) return false;
    char path[160];
    snprintf(path, sizeof(path), "%s/%s", a->dir, a->full.file);
    if (!FileExists(path)) return false;
    Image img = LoadImage(path);
    if (img.data == NULL) return false;
    Rectangle fr = charArtFrameRect(&a->full, EXPR_NEUTRAL);
    fr.y += a->full.top;
    fr.height = (float)(a->full.feet - a->full.top);
    if (fr.width <= 0 || fr.x + fr.width > img.width || fr.y + fr.height > img.height) {
        UnloadImage(img);
        return false;
    }
    ImageCrop(&img, fr);
    ImageFormat(&img, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    int w = img.width, h = img.height, n = w * h;
    unsigned char *buf = calloc((size_t)n, 4);
    int *stack = malloc(sizeof(int) * (size_t)n);
    if (buf == NULL || stack == NULL) {
        free(buf);
        free(stack);
        UnloadImage(img);
        return false;
    }
    unsigned char *mask = buf, *tmp = buf + n, *core = buf + 2 * n, *body = buf + 3 * n;
    unsigned char *px = img.data;
    for (int i = 0; i < n; i++) mask[i] = px[i * 4 + 3] >= 128;
    int r = h / 64 > 2 ? h / 64 : 2;
    rangeFilter(core, mask, tmp, w, h, r, false);
    // the largest blob of the eroded mask (labels in body: 0 none, 1 seen)
    int bestStart = -1, bestSize = 0;
    memset(body, 0, (size_t)n);
    for (int i = 0; i < n; i++) {
        if (!core[i] || body[i]) continue;
        int sp = 0, size = 0;
        stack[sp++] = i;
        body[i] = 1;
        while (sp > 0) {
            int j = stack[--sp], x = j % w;
            size++;
            const int nb[4] = { x > 0 ? j - 1 : -1, x < w - 1 ? j + 1 : -1, j - w, j + w };
            for (int k = 0; k < 4; k++)
                if (nb[k] >= 0 && nb[k] < n && core[nb[k]] && !body[nb[k]]) {
                    body[nb[k]] = 1;
                    stack[sp++] = nb[k];
                }
        }
        if (size > bestSize) { bestSize = size; bestStart = i; }
    }
    memset(body, 0, (size_t)n);
    if (bestStart >= 0) {
        body[bestStart] = 1;
        floodFrom(body, core, stack, w, h, 0);
    }
    rangeFilter(core, body, tmp, w, h, r + 1, true);
    for (int i = 0; i < n; i++) core[i] = core[i] && mask[i];
    floodFrom(core, mask, stack, w, h, h * 7 / 10);
    rangeFilter(body, core, tmp, w, h, 1, true);   // one pixel more, for the drawing's soft edge
    for (int i = 0; i < n; i++) {
        unsigned char al = body[i] ? px[i * 4 + 3] : 0;
        px[i * 4 + 0] = px[i * 4 + 1] = px[i * 4 + 2] = 255;
        px[i * 4 + 3] = al;
    }
    free(buf);
    free(stack);
    *out = img;
    return bestSize > 0;
}
Texture2D charArtSilhouette(int characterId) {
    const CharArtInfo *a = charArtInfo(characterId);
    if (a == NULL || !IsWindowReady()) return (Texture2D){ 0 };
    ArtSlot *slot = &g_art[characterId];
    if (!slot->silTried) {
        slot->silTried = true;
        Image img;
        if (charArtSilhouetteImage(a, &img)) {
            slot->silhouette = LoadTextureFromImage(img);
            if (slot->silhouette.id != 0) {
                GenTextureMipmaps(&slot->silhouette);
                SetTextureFilter(slot->silhouette, slot->silhouette.mipmaps > 1 ? TEXTURE_FILTER_TRILINEAR
                                                                                 : TEXTURE_FILTER_BILINEAR);
            }
        }
        if (img.data != NULL) UnloadImage(img);
    }
    return slot->silhouette;
}
void charArtUnloadAll(void) {
    for (int i = 0; i < CHAR_ART_MAX_ID; i++) {
        ArtSlot *slot = &g_art[i];
        if (slot->silhouette.id != 0) UnloadTexture(slot->silhouette);
        slot->silhouette = (Texture2D){ 0 };
        slot->silTried = false;
        if (slot->texTried) {
            Texture2D *all[14] = { &slot->tex.watermark, &slot->tex.full, &slot->tex.cutinAttack, &slot->tex.cutinHurt,
                                   &slot->tex.projectile, &slot->tex.trail, &slot->tex.impact, &slot->tex.sparkle,
                                   &slot->tex.cutinUlt[0], &slot->tex.cutinUlt[1], &slot->tex.cutinUlt[2],
                                   &slot->tex.ultMark, &slot->tex.ultBust, &slot->tex.ultBustMark };
            for (int k = 0; k < 14; k++)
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
bool charArtDrawFigure(int characterId, int expr, Vector2 feet, float bodyH, float sx, float sy, float rotation,
                       bool flipX, Color tint, Rectangle *bounds) {
    const CharArtInfo *a = charArtInfo(characterId);
    if (bounds != NULL) *bounds = (Rectangle){ 0 };
    if (a == NULL || bodyH <= 0) return false;
    const CharArtSheet *s = &a->full;
    float k = bodyH / (float)(s->feet - s->top);
    float w = s->frameW * k * sx, h = s->frameH * k * sy;
    // the pivot: the body's middle, half the body above the feet
    Vector2 pivot = { feet.x, feet.y - bodyH * sy / 2 };
    Vector2 origin = { w / 2, s->feet * k * sy - bodyH * sy / 2 };
    if (bounds != NULL) {
        float c = cosf(rotation * DEG2RAD), sn = sinf(rotation * DEG2RAD);
        float minX = 1e9f, minY = 1e9f, maxX = -1e9f, maxY = -1e9f;
        const float cx[4] = { 0, w, w, 0 }, cy[4] = { 0, 0, h, h };
        for (int i = 0; i < 4; i++) {
            float lx = cx[i] - origin.x, ly = cy[i] - origin.y;
            float x = pivot.x + lx * c - ly * sn, y = pivot.y + lx * sn + ly * c;
            minX = fminf(minX, x); maxX = fmaxf(maxX, x);
            minY = fminf(minY, y); maxY = fmaxf(maxY, y);
        }
        *bounds = (Rectangle){ minX, minY, maxX - minX, maxY - minY };
    }
    const CharArtTextures *t = charArtTextures(characterId);
    if (t == NULL || t->full.id == 0) return true;
    Rectangle src = charArtFrameRect(s, expr);
    if (flipX) src.width = -src.width;
    DrawTexturePro(t->full, src, (Rectangle){ pivot.x, pivot.y, w, h }, origin, rotation, tint);
    return true;
}
const char *charArtLine(int characterId, bool win) {
    const CharArtInfo *a = charArtInfo(characterId);
    if (a != NULL && (win ? a->lineWin[0] : a->lineKo[0])) return win ? a->lineWin : a->lineKo;
    // characters with no art.txt yet (decision D4: the code's fallback)
    if (characterId == CHARACTER_JIAWEI) return win ? "Breathe." : "\u2026Again.";
    return win ? "Yes!" : "Aww\u2026";
}
Color wellTint(const Settings *s, int characterId) {
    if (s == NULL || !s->CharacterInBoard || characterId <= 0 || characterId == CHARACTER_BLANK) return BLANK;
    Color c = uiCharacterColor(characterId, BLANK);
    if (c.a == 0) return BLANK;
    return ColorAlpha(c, WELL_TINT_ALPHA);
}
bool wellHasWatermark(const Settings *s, int characterId) {
    return wellTint(s, characterId).a > 0 && charArtHasSprites(characterId);
}
void drawWellCharacter(Rectangle well, int characterId, const Settings *s) {
    Color wash = wellTint(s, characterId);
    if (wash.a == 0 || !IsWindowReady()) return;
    DrawRectangleRec(well, wash);
    if (!wellHasWatermark(s, characterId)) return;
    const CharArtTextures *tex = charArtTextures(characterId);
    if (tex == NULL || tex->watermark.id == 0) return;
    Texture2D m = tex->watermark;
    // most of the well's height, centred; the wide sleeves may run past its sides
    float k = fminf(well.height * 0.92f / m.height, well.width * 1.30f / m.width);
    float w = m.width * k, h = m.height * k;
    Rectangle src = { 0, 0, (float)m.width, (float)m.height };
    Rectangle dest = { well.x + (well.width - w) / 2, well.y + (well.height - h) / 2, w, h };
    if (dest.x < well.x) {
        float cut = (well.x - dest.x) / k;
        src.x += cut;
        src.width -= 2 * cut;
        dest.x = well.x;
        dest.width = well.width;
    }
    Color ink = ColorLerp(uiCharacterColor(characterId, WHITE), WHITE, 0.35f);
    DrawTexturePro(m, src, dest, (Vector2){ 0, 0 }, 0.0f, ColorAlpha(ink, WELL_MARK_ALPHA));
}
bool wellHasUltMark(const Settings *s, int characterId) {
    const CharArtInfo *a = charArtInfo(characterId);
    return wellTint(s, characterId).a > 0 && a != NULL && (a->ultFull.file[0] != '\0' || a->ultBust[0] != '\0');
}
Rectangle charArtUltStage(Rectangle well) {
    if (well.width <= 0.0f || well.height <= 0.0f) return (Rectangle){ 0 };
    float side = fminf(well.width, well.height * 0.62f);
    // the face about a third of the way down, above where the stack usually is
    float y = well.y + well.height * 0.35f - ULT_STAGE_FACE_Y * side;
    if (y + side > well.y + well.height) y = well.y + well.height - side;
    if (y < well.y) y = well.y;
    return (Rectangle){ well.x + (well.width - side) / 2.0f, y, side, side };
}
Rectangle charArtUltImage(Rectangle stage, Vector2 face, float scale) {
    float size = stage.width * scale;
    return (Rectangle){ stage.x + ULT_STAGE_FACE_X * stage.width - face.x * size,
                        stage.y + ULT_STAGE_FACE_Y * stage.height - face.y * size, size, size };
}
static void fadeVertex(float x, float y, float u, float v, Color c, float a) {
    rlColor4ub(c.r, c.g, c.b, (unsigned char)(c.a * a));
    rlTexCoord2f(u, v);
    rlVertex2f(x, y);
}
void charArtDrawFadedBust(Texture2D tex, Rectangle d, Color tint) {
    if (tex.id == 0 || d.width <= 0.0f || d.height <= 0.0f || tint.a == 0) return;
    const float f = ULT_STAGE_FADE_FROM;
    float ym = d.y + d.height * f, x1 = d.x + d.width, y1 = d.y + d.height;
    rlSetTexture(tex.id);
    rlBegin(RL_QUADS);
    // raylib's quad order: top-left, bottom-left, bottom-right, top-right
    fadeVertex(d.x, d.y, 0.0f, 0.0f, tint, 1.0f);
    fadeVertex(d.x, ym, 0.0f, f, tint, 1.0f);
    fadeVertex(x1, ym, 1.0f, f, tint, 1.0f);
    fadeVertex(x1, d.y, 1.0f, 0.0f, tint, 1.0f);
    // the lower part, fading to nothing at the cut edge
    fadeVertex(d.x, ym, 0.0f, f, tint, 1.0f);
    fadeVertex(d.x, y1, 0.0f, 1.0f, tint, 0.0f);
    fadeVertex(x1, y1, 1.0f, 1.0f, tint, 0.0f);
    fadeVertex(x1, ym, 1.0f, f, tint, 1.0f);
    rlEnd();
    rlSetTexture(0);
}
#define EYE_GLOW ((Color){ 110, 235, 215, 255 })
void charArtDrawEyeGlow(int characterId, Rectangle dest, float level) {
    const CharArtInfo *a = charArtInfo(characterId);
    if (a == NULL || !a->ultBustHasEyes || level <= 0.0f || !IsWindowReady()) return;
    level = fminf(level, 1.0f);
    // small: a glint on each eye, not a lamp over the mask
    float r = dest.width * 0.034f;
    for (int k = 0; k < 2; k++) {
        Vector2 p = { dest.x + a->ultBustEyes[k].x * dest.width, dest.y + a->ultBustEyes[k].y * dest.height };
        DrawCircleGradient(p, r, ColorAlpha(EYE_GLOW, 0.50f * level), ColorAlpha(EYE_GLOW, 0.0f));
        DrawCircleGradient(p, r * 0.40f, ColorAlpha(WHITE, 0.55f * level), ColorAlpha(WHITE, 0.0f));
    }
}
void drawWellUltFigure(Rectangle well, int characterId, const Settings *s, float ink, float glow) {
    if (ink <= 0.0f || !IsWindowReady() || !wellHasUltMark(s, characterId)) return;
    const CharArtTextures *tex = charArtTextures(characterId);
    if (tex == NULL) return;
    // the character's deep band colour, like coloured ink on washi: a grey wash
    // would vanish under the bloom's lift on the paper, as the red seal does not
    const CharArtInfo *a = charArtInfo(characterId);
    Color ink0 = a->hasBandColors ? a->bandTop : themeScale(uiCharacterColor(characterId, WHITE), 0.5f);
    if (tex->ultBustMark.id != 0) {
        // W-430: the ultimate's face, where its centre cut-in played
        // in the band's deeper ink, so the face's lines hold up on the paper
        Rectangle d = charArtUltImage(charArtUltStage(well), a->ultBustFace, ULT_STAGE_ART_SCALE);
        Color deep = a->hasBandColors ? ColorLerp(a->bandTop, a->bandBottom, 0.6f) : themeScale(ink0, 0.6f);
        charArtDrawFadedBust(tex->ultBustMark, d, ColorAlpha(deep, WELL_ULT_BUST_ALPHA * fminf(ink, 1.0f)));
        charArtDrawEyeGlow(characterId, d, glow * fminf(ink, 1.0f));
        return;
    }
    if (tex->ultMark.id == 0) return;
    Texture2D m = tex->ultMark;
    // fitted like the watermark: most of the well's height, clipped at its sides
    float k = fminf(well.height * 0.92f / m.height, well.width * 1.30f / m.width);
    float w = m.width * k, h = m.height * k;
    Rectangle src = { 0, 0, (float)m.width, (float)m.height };
    Rectangle dest = { well.x + (well.width - w) / 2, well.y + (well.height - h) / 2, w, h };
    if (dest.x < well.x) {
        float cut = (well.x - dest.x) / k;
        src.x += cut;
        src.width -= 2 * cut;
        dest.x = well.x;
        dest.width = well.width;
    }
    DrawTexturePro(m, src, dest, (Vector2){ 0, 0 }, 0.0f, ColorAlpha(ink0, WELL_ULT_MARK_ALPHA * fminf(ink, 1.0f)));
}
