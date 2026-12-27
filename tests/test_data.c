#include "test.h"
#include <math.h>
#include "shared/settings.h"
#include "shared/characters.h"
#include <stdio.h>
#include <string.h>
#include <stdbool.h>
void test_committed_characters_file_is_roster_only(void) {
    CharacterDef chars[MAX_CHARACTERS];
    int n = loadCharacters(chars, MAX_CHARACTERS);
    CHECK(n == predefinedCharacterCount());
    for (int i = 0; i < n; i++)
        CHECK(chars[i].characterId > 0);
}
void test_settings_round_trip(void) {
    Settings *s = createSettingsStruct();
    loadSettings(s, "data/settings.txt");
    CHECK(s->GridWidth == 10);
    CHECK(s->GridHeight == 24);
    CHECK(s->Hold == 67);
    s->BlockSize = 27;  // must fit the window, or load clamps it (W-140)
    s->GhostMinoAlpha = 0.37f;
    saveSettings(s, "/tmp/test_settings_out.txt");
    Settings *s2 = createSettingsStruct();
    loadSettings(s2, "/tmp/test_settings_out.txt");
    CHECK(s2->BlockSize == 27);
    CHECK(fabsf(s2->GhostMinoAlpha - 0.37f) < 0.001f);
    freeSettings(s);
    freeSettings(s2);
}
void test_missing_file_falls_back_to_defaults(void) {
    Settings *s = createSettingsStruct();
    loadSettings(s, "/tmp/definitely_missing_settings.txt");
    Settings *d = createSettingsStruct();
    setDefaultSettings(d);
    CHECK(s->BlockSize == d->BlockSize);
    CHECK(s->Hold == d->Hold);
    CHECK(s->GridHeight == d->GridHeight);
    freeSettings(s);
    freeSettings(d);
}
void test_corrupt_file_falls_back_to_defaults(void) {
    FILE *f = fopen("/tmp/corrupt_settings.txt", "w");
    fprintf(f, "this is not = valid\n@@@\nGridWidth=banana\n");
    fclose(f);
    Settings *s = createSettingsStruct();
    loadSettings(s, "/tmp/corrupt_settings.txt");
    Settings *d = createSettingsStruct();
    setDefaultSettings(d);
    CHECK(s->GridHeight == d->GridHeight);
    CHECK(s->Hold == d->Hold);
    freeSettings(s);
    freeSettings(d);
}
/* Reads a shader and keeps only its body: GLSL 330 and GLSL ES 100 differ only
 * in the header lines and in texture()/texture2D() and finalColor/gl_FragColor. */
static int shaderBody(const char *path, char *out, int outSize) {
    FILE *f = fopen(path, "r");
    if (f == NULL) return 0;
    char line[512];
    int n = 0;
    out[0] = '\0';
    while (fgets(line, sizeof(line), f)) {
        const char *skip[] = { "#version", "precision", "in ", "varying ", "out vec4", "\n" };
        bool header = false;
        for (int i = 0; i < (int)(sizeof(skip) / sizeof(skip[0])); i++)
            if (strncmp(line, skip[i], strlen(skip[i])) == 0) header = true;
        if (header) continue;
        for (const char *p = line; *p && n < outSize - 1; ) {
            if (strncmp(p, "texture2D(", 10) == 0) { n += snprintf(out + n, outSize - n, "texture("); p += 10; }
            else if (strncmp(p, "gl_FragColor", 12) == 0) { n += snprintf(out + n, outSize - n, "finalColor"); p += 12; }
            else out[n++] = *p++;
        }
        out[n] = '\0';
    }
    fclose(f);
    return 1;
}
void test_bloom_keeps_gold_hue_on_desktop_and_web(void) {
    /* W-144: gold turned lemon under bloom because the post pass clipped each
     * channel at 1. The clamp now scales the colour down instead, and the web
     * (ES) shaders must stay the same program as the desktop ones. */
    const char *pairs[][2] = {
        { "data/shaders/bloom.fs", "data/shaders/bloom_es.fs" },
        { "data/shaders/blur.fs", "data/shaders/blur_es.fs" },
    };
    static char a[8192], b[8192];
    for (int i = 0; i < 2; i++) {
        CHECK(shaderBody(pairs[i][0], a, sizeof(a)));
        CHECK(shaderBody(pairs[i][1], b, sizeof(b)));
        CHECK(strcmp(a, b) == 0);
    }
    CHECK(shaderBody("data/shaders/bloom.fs", a, sizeof(a)));
    const char *clamp = strstr(a, "col /= max(1.0, max(col.r, max(col.g, col.b)));");
    const char *boost = strstr(a, "col *= 1.15");
    /* The clamp runs after the boost, so it sees the final colour. */
    CHECK(clamp != NULL && boost != NULL && clamp > boost);
}
