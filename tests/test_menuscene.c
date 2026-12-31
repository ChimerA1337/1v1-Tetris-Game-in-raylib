// W-420: the menu scene, "Summer night over the river". The schedule, the
// clock, the detail gating, the calm left column and the layout are pure, so
// they run headless; the cast's silhouette bake is CPU-only too.
#include "test.h"
#include "view/menuScene.h"
#include "view/backgrounds.h"
#include "view/charArt.h"
#include "view/menu.h"
#include "shared/characters.h"
#include "shared/music.h"
#include "shared/settings.h"
#include "raylib.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static bool near(float a, float b, float eps) { return fabsf(a - b) < eps; }
static int kindAt(float t, float *local) {
    int m = menuSceneMomentAt(t, local);
    return m < 0 ? -1 : (int)menuSceneMoments()[m].kind;
}
// the supported resolutions plus ultrawide, 16:10 and a near-square screen
static const int SIZES[][2] = { { 1080, 720 }, { 1600, 900 }, { 1920, 1080 }, { 2560, 1440 },
                                { 3440, 1440 }, { 2560, 1080 }, { 1920, 1200 }, { 1280, 1024 } };
#define NSIZES ((int)(sizeof(SIZES) / sizeof(SIZES[0])))

void test_menuscene_schedule_and_wrap(void) {
    const MenuMoment *m = menuSceneMoments();
    // one loop of menu.ogg: 4 passes; the A# minor halves start 10.971 s in
    CHECK(near(MENU_SCENE_PERIOD, 87.771f, 1e-4f) && near(4 * MENU_SCENE_PASS, MENU_SCENE_PERIOD, 0.01f));
    const float starts[MENU_MOMENT_COUNT] = { 5.5f, 10.97f, 17.0f, 32.91f, 39.0f, 54.86f, 61.0f, 66.0f, 76.80f };
    for (int i = 0; i < MENU_MOMENT_COUNT; i++) CHECK(near(m[i].start, starts[i], 0.01f));
    CHECK(near(m[1].start, MENU_SCENE_PASS * 0.5f, 0.01f) && near(m[3].start, MENU_SCENE_PASS * 1.5f, 0.01f) &&
          near(m[5].start, MENU_SCENE_PASS * 2.5f, 0.01f));
    // one at a time, all inside the loop; the line clears end before the next firework
    for (int i = 0; i + 1 < MENU_MOMENT_COUNT; i++) CHECK(m[i].start + m[i].duration <= m[i + 1].start);
    CHECK(m[MENU_MOMENT_COUNT - 1].start + m[MENU_MOMENT_COUNT - 1].duration < MENU_SCENE_PERIOD);
    float local = -1;
    CHECK(kindAt(5.6f, &local) == MOMENT_SHOOTING_STAR && near(local, 0.1f, 1e-3f));
    CHECK(kindAt(11.5f, NULL) == MOMENT_FIREWORK);
    CHECK(kindAt(18.0f, NULL) == MOMENT_FORMATION);
    CHECK(kindAt(33.0f, NULL) == MOMENT_FIREWORK_PAIR);
    CHECK(kindAt(44.0f, NULL) == MOMENT_LINE_CLEAR && m[menuSceneMomentAt(44.0f, NULL)].variant == 0);
    CHECK(kindAt(55.5f, NULL) == MOMENT_TETROMINO);
    CHECK(kindAt(61.5f, NULL) == MOMENT_SHOOTING_STAR && m[menuSceneMomentAt(61.5f, NULL)].variant == 1);
    CHECK(kindAt(70.0f, NULL) == MOMENT_LINE_CLEAR && m[menuSceneMomentAt(70.0f, NULL)].variant == 1);
    CHECK(kindAt(77.5f, NULL) == MOMENT_FINALE);
    CHECK(kindAt(0.0f, &local) == -1 && local == 0.0f);
    CHECK(kindAt(3.0f, NULL) == -1 && kindAt(28.0f, NULL) == -1 && kindAt(85.0f, NULL) == -1);
    // the wrap: 87.771 s is 0 again, and every later loop repeats the first
    CHECK(near(menuSceneWrap(MENU_SCENE_PERIOD), 0.0f, 1e-3f));
    CHECK(near(menuSceneWrap(MENU_SCENE_PERIOD + 5.6), 5.6f, 1e-3f));
    CHECK(near(menuSceneWrap(-1.0), MENU_SCENE_PERIOD - 1.0f, 1e-3f));
    CHECK(menuSceneWrap(NAN) == 0.0f && menuSceneWrap(INFINITY) == 0.0f && menuSceneWrap(-INFINITY) == 0.0f);
    for (int loop = 1; loop < 40; loop++)
        for (float t = 0.0f; t < MENU_SCENE_PERIOD; t += 0.37f) {
            float a, b;
            int ka = menuSceneMomentAt(t, &a), kb = menuSceneMomentAt(t + loop * MENU_SCENE_PERIOD, &b);
            if (ka != kb || !near(a, b, 0.02f)) { CHECK(false); loop = 40; break; }
        }
    CHECK(kindAt(MENU_SCENE_PERIOD - 0.001f, NULL) == -1);   // the loop seam is quiet
    // the rooftop line clear: lights one by one, flashes when full, then all
    // dark together, and the windows are back before its slot ends
    MenuSceneLayout L;
    menuSceneLayout(1600, 900, &L);
    for (int row = 0; row < 2; row++)
        for (unsigned loop = 0; loop < 7; loop++) {
            float maxFill = m[row ? 7 : 4].duration - 1.78f, lit[MENU_SCENE_ROW_MAX], flash;
            float len = menuSceneRowState(&L, row, 0.0f, loop, maxFill, lit, &flash);
            CHECK(len <= m[row ? 7 : 4].duration + 1e-3f && len > 6.0f);
            int litAtStart = 0;
            for (int j = 0; j < L.runSlots; j++) litAtStart += lit[j] > 0.5f;
            CHECK(litAtStart == 2 && flash == 0.0f);
            float fill = len - 1.78f, prevCount = litAtStart;
            bool monotonic = true;
            for (float tau = 0.05f; tau < fill - 0.01f; tau += 0.05f) {
                menuSceneRowState(&L, row, tau, loop, maxFill, lit, &flash);
                int c = 0;
                for (int j = 0; j < L.runSlots; j++) c += lit[j] > 0.5f;
                if (c < prevCount || flash > 0.0f) monotonic = false;
                prevCount = c;
            }
            CHECK(monotonic);
            menuSceneRowState(&L, row, fill + 0.09f, loop, maxFill, lit, &flash);
            bool allOn = flash == 1.0f;
            for (int j = 0; j < L.runSlots; j++) allOn = allOn && lit[j] == 1.0f;
            CHECK(allOn);
            menuSceneRowState(&L, row, fill + 0.5f, loop, maxFill, lit, &flash);
            bool allOff = flash == 0.0f;
            for (int j = 0; j < L.runSlots; j++) allOff = allOff && lit[j] == 0.0f;
            CHECK(allOff);
            menuSceneRowState(&L, row, len + 0.01f, loop, maxFill, lit, &flash);
            int back = 0;
            for (int j = 0; j < L.runSlots; j++) back += lit[j] == 1.0f;
            CHECK(back == 2);
        }
}

void test_menuscene_clock_follows_music_or_falls_back(void) {
    // the getter: only a theme that is audibly playing counts
    CHECK(near(musicPlayingPosition(true, true, true, true, 12.5f), 12.5f, 1e-6f));
    CHECK(musicPlayingPosition(false, true, true, true, 12.5f) < 0.0f);   // no file / no device
    CHECK(musicPlayingPosition(true, false, true, true, 12.5f) < 0.0f);   // level 0, the fade gap
    CHECK(musicPlayingPosition(true, true, false, true, 12.5f) < 0.0f);   // the browser holds audio
    CHECK(musicPlayingPosition(true, true, true, false, 12.5f) < 0.0f);
    CHECK(musicPlayingPosition(true, true, true, true, NAN) < 0.0f);
    CHECK(musicPlayingPosition(true, true, true, true, INFINITY) < 0.0f);
    CHECK(musicPositionSeconds() < 0.0f);   // headless: no audio device
    // fallback from boot: fmod(GetTime(), period)
    MenuSceneClock c = { 0 };
    CHECK(near(menuSceneClockStep(&c, -1.0f, 100.0), fmodf(100.0f, MENU_SCENE_PERIOD), 1e-3f) && !c.music);
    CHECK(c.loops == 1);
    // the music plays: the scene follows its position exactly
    CHECK(near(menuSceneClockStep(&c, 30.0f, 200.0), 30.0f, 1e-4f) && c.music);
    CHECK(near(menuSceneClockStep(&c, 30.5f, 200.5), 30.5f, 1e-4f));
    // the music stops (level 0 / the fade gap): the clock carries on from there
    CHECK(near(menuSceneClockStep(&c, -1.0f, 201.5), 31.5f, 1e-3f) && !c.music);
    CHECK(near(menuSceneClockStep(&c, -1.0f, 210.5), 40.5f, 1e-3f));
    // back from a match the track restarts at 0: a jump, never NaN
    float t = menuSceneClockStep(&c, 0.0f, 220.0);
    CHECK(near(t, 0.0f, 1e-4f));
    // garbage in, a finite time in the loop out
    t = menuSceneClockStep(&c, NAN, NAN);
    CHECK(isfinite(t) && t >= 0.0f && t < MENU_SCENE_PERIOD);
    t = menuSceneClockStep(&c, INFINITY, INFINITY);
    CHECK(isfinite(t) && t >= 0.0f && t < MENU_SCENE_PERIOD);
    t = menuSceneClockStep(&c, 1e9f, 1e12);
    CHECK(isfinite(t) && t >= 0.0f && t < MENU_SCENE_PERIOD);
    // smooth across the switch both ways, and the loop counter ticks at the seam
    MenuSceneClock d = { 0 };
    menuSceneClockStep(&d, 80.0f, 0.0);
    unsigned loops0 = d.loops;
    float prev = 80.0f;
    bool smooth = true;
    for (int f = 1; f <= 1200; f++) {   // 20 s at 60 Hz, the music switching off at 85 s and on later
        double now = f / 60.0;
        float music = 80.0f + (float)now;
        if (music >= 85.0f && music < 92.0f) music = -1.0f;
        else if (music >= 92.0f) music = menuSceneWrap(music);
        float tt = menuSceneClockStep(&d, music, now);
        float step = tt - prev;
        if (step < 0.0f) step += MENU_SCENE_PERIOD;
        if (!(step > 0.0f && step < 0.05f)) smooth = false;
        prev = tt;
    }
    CHECK(smooth);
    CHECK(d.loops == loops0 + 1);
}

void test_menuscene_detail_gating(void) {
    MenuSceneFeatures f0 = menuSceneFeatures(0), f1 = menuSceneFeatures(1), f2 = menuSceneFeatures(2),
                      f3 = menuSceneFeatures(3);
    CHECK(!f0.animate && !f0.ambience && !f0.moments);   // reduced effects: a still scene
    CHECK(f1.animate && f1.ambience && !f1.moments);     // ambience only
    CHECK(f2.animate && f2.ambience && f2.moments);      // everything
    CHECK(f3.animate && f3.ambience && f3.moments);
    // the existing Graphics preset drives it (Minimal, Low, Medium, High)
    Settings *s = createSettingsStruct();
    setDefaultSettings(s);
    for (int p = 0; p <= 3; p++) {
        applyGraphicsPreset(s, p);
        MenuSceneFeatures f = menuSceneFeatures(backgroundDetail(s));
        CHECK(f.moments == (p >= 2) && f.ambience == (p >= 1));
    }
    freeSettings(s);
    MenuSceneLayout L;
    menuSceneLayout(1600, 900, &L);
    Rectangle r[2048];
    // nothing animated at all on Minimal; no moment on Low
    bool still = true;
    for (float t = 0.0f; t < MENU_SCENE_PERIOD; t += 0.5f)
        if (menuSceneAnimatedRects(&L, f0, t, t, 0, r, 2048) != 0) still = false;
    CHECK(still);
    int amb = menuSceneAnimatedRects(&L, f1, 11.8f, 11.8f, 0, r, 2048);   // mid-firework
    int all = menuSceneAnimatedRects(&L, f2, 11.8f, 11.8f, 0, r, 2048);
    CHECK(amb > 0 && all >= amb + 40);
    CHECK(menuSceneAnimatedRects(&L, f1, 3.0f, 3.0f, 0, r, 2048) == menuSceneAnimatedRects(&L, f2, 3.0f, 3.0f, 0, r, 2048));
}

void test_menuscene_left_column_stays_calm(void) {
    // the logo and buttons: MENU_COL_X .. MENU_COL_X + MENU_BTN_W (fixed pixels)
    MenuSceneFeatures all = menuSceneFeatures(2);
    static Rectangle r[4096];
    for (int si = 0; si < NSIZES; si++) {
        int w = SIZES[si][0], h = SIZES[si][1];
        MenuSceneLayout L;
        menuSceneLayout(w, h, &L);
        CHECK(L.calmX >= 560.0f && L.calmX >= MENU_COL_X + MENU_BTN_W + 40.0f - 0.01f);
        CHECK(L.calmX >= 560.0f * fminf(h / 900.0f, w / 1600.0f) - 0.01f);   // 560 at 1600x900, scaled
        CHECK(L.bandL >= L.calmX);
        float minX = 1e9f;
        bool inside = true;
        for (unsigned loop = 0; loop < 7; loop += 3)
            for (float st = 0.0f; st < MENU_SCENE_PERIOD; st += 0.05f) {
                float t = st * 1.37f + loop * 11.0f;   // the ambient clock runs on its own
                int n = menuSceneAnimatedRects(&L, all, t, st, loop, r, 4096);
                for (int i = 0; i < n; i++) {
                    if (r[i].x < minX) minX = r[i].x;
                    if (!(r[i].x >= L.calmX) || !(r[i].x < w + 80.0f * L.k) || !(r[i].y + r[i].height > 0.0f) || !(r[i].y < h)) {
                        if (inside) printf("  rect %d at t %.2f: %.1f %.1f %.1f %.1f\n", i, st, r[i].x, r[i].y, r[i].width, r[i].height);
                        inside = false;
                    }
                }
            }
        if (!inside || minX < L.calmX) printf("[menuscene %dx%d] calm %.0f, leftmost animated %.1f\n", w, h, L.calmX, minX);
        CHECK(inside);
    }
}

void test_menuscene_layout_every_resolution(void) {
    for (int si = 0; si < NSIZES; si++) {
        int w = SIZES[si][0], h = SIZES[si][1];
        MenuSceneLayout L;
        menuSceneLayout(w, h, &L);
        float s = h / 900.0f;
        CHECK(near(L.s, s, 1e-5f) && L.k > 0.0f && L.k <= s + 1e-5f && isfinite(L.k));
        if (fabsf((float)w / h - 16.0f / 9.0f) < 0.01f) CHECK(near(L.k, s, 1e-4f));   // 16:9: one scale
        CHECK(near(L.baseY, 770.0f * s, 0.01f));                                         // the town's base
        CHECK(near(menuSceneX(&L, 1600.0f), (float)w, 0.01f));
        // the moon, the torii and the cast are whole, right of the buttons
        float k = L.k, mx = menuSceneX(&L, 1210.0f), my = menuSceneY(&L, 250.0f);
        CHECK(mx - 64.0f * k >= L.bandL && mx + 64.0f * k <= w && my - 64.0f * k >= 0.0f);
        float tx = menuSceneX(&L, 1340.0f);
        CHECK(tx - 38.0f * k >= L.bandL && tx + 38.0f * k <= w);
        CHECK(menuSceneY(&L, 560.0f) - 66.0f * k > 0.0f);
        CHECK(L.castCount >= 2 && L.castCount <= MENU_SCENE_MAX_CAST);
        CHECK(L.cast[0] == CHARACTER_LISA && L.cast[1] == CHARACTER_JIAWEI);
        for (int i = 0; i < L.castCount; i++) {
            Vector2 feet;
            float hgt;
            menuSceneCastSlot(&L, i, &feet, &hgt);
            CHECK(feet.x - 64.0f * k >= L.bandL && feet.x + 64.0f * k <= w + 0.01f);
            CHECK(feet.y <= h && feet.y > menuSceneY(&L, 862.0f) && feet.y - hgt > 0.0f && hgt >= 100.0f);
        }
        // the line-clear row: 10-14 windows across neighbouring houses where
        // there is room (all 16:9 sizes), never under the buttons or the cast
        if (fabsf((float)w / h - 16.0f / 9.0f) < 0.01f) CHECK(L.runSlots >= 10 && L.runSlots <= 14);
        CHECK(L.runSlots == 0 || (L.runSlots >= 6 && L.runSlots <= MENU_SCENE_ROW_MAX));
        Vector2 lisa;
        float lh;
        menuSceneCastSlot(&L, 0, &lisa, &lh);
        for (int row = 0; row < 2; row++)
            for (int j = 0; j < L.runSlots; j++) {
                Rectangle a = menuSceneRowSlot(&L, row, j);
                CHECK(a.width > 0 && a.x >= L.bandL && a.x + a.width <= lisa.x - 64.0f * k);
                CHECK(a.y + a.height <= L.baseY && a.y > L.baseY - 60.0f * s);
                Rectangle b = menuSceneRowSlot(&L, 1 - row, j);
                CHECK(!CheckCollisionRecs(a, b));
                if (j > 0) CHECK(menuSceneRowSlot(&L, row, j - 1).x < a.x);
            }
        // the houses cover the whole width
        CHECK(L.houses > 3 && L.house[0].x <= 0.0f);
        const MenuSceneHouse *last = &L.house[L.houses - 1];
        CHECK(last->x + last->w >= w * 0.8f);
    }
    // portrait / tiny windows: squeezed, never NaN, nothing off the right edge
    const int odd[][2] = { { 1080, 1920 }, { 640, 360 }, { 400, 900 }, { 1, 1 } };
    for (int i = 0; i < 4; i++) {
        MenuSceneLayout L;
        menuSceneLayout(odd[i][0], odd[i][1], &L);
        CHECK(isfinite(L.k) && L.k > 0.0f && isfinite(L.bandL) && L.bandL < L.w);
        CHECK(menuSceneX(&L, 1210.0f) + 64.0f * L.k <= L.w);
        static Rectangle r[4096];
        int n = menuSceneAnimatedRects(&L, menuSceneFeatures(3), 77.5f, 77.5f, 0, r, 4096);
        bool finite = true;
        for (int j = 0; j < n; j++) finite = finite && isfinite(r[j].x) && isfinite(r[j].y);
        CHECK(finite);
    }
}

void test_menuscene_cast_silhouettes(void) {
    // the silhouette bake is CPU-only: it runs headless
    Image img;
    CHECK(!charArtSilhouetteImage(NULL, &img) && img.data == NULL);
    // a character whose folder has a manifest but no full.png: no crash, no image
    CharArtInfo fake;
    memset(&fake, 0, sizeof(fake));
    CHECK(charArtParse("full=full.png\nfull_frame=384 576\nfull_cols=3\nfull_top=19\nfull_feet=529\n", &fake));
    snprintf(fake.dir, sizeof(fake.dir), "/tmp/tetorisu_no_such_art_dir");
    CHECK(!charArtSilhouetteImage(&fake, &img) && img.data == NULL);
    fake.full.file[0] = '\0';
    CHECK(!charArtSilhouetteImage(&fake, &img) && img.data == NULL);
    // a bad frame (feet above the hat) is refused too
    const CharArtInfo *lisa = charArtInfo(CHARACTER_LISA);
    CHECK(lisa != NULL);
    if (lisa == NULL) return;
    CharArtInfo bad = *lisa;
    bad.full.feet = bad.full.top;
    CHECK(!charArtSilhouetteImage(&bad, &img));
    bad = *lisa;
    bad.full.frameW = 5000;   // past the sheet
    CHECK(!charArtSilhouetteImage(&bad, &img) && img.data == NULL);
    // Lisa: hat to feet, the body kept, her magic wisps cut away
    CHECK(charArtSilhouetteImage(lisa, &img));
    CHECK(img.width == 384 && img.height == lisa->full.feet - lisa->full.top);
    const unsigned char *px = img.data;
    int body = 0, edgeL = 0, legs = 0;
    for (int y = 0; y < img.height; y++)
        for (int x = 0; x < img.width; x++) {
            unsigned char a = px[(y * img.width + x) * 4 + 3];
            if (a < 128) continue;
            body++;
            if (x < 24) edgeL++;                       // the wisps reach the frame's left edge
            if (y > img.height * 85 / 100) legs++;     // the legs and feet survive the opening
        }
    CHECK(body > 30000);
    CHECK(edgeL == 0);
    CHECK(legs > 300);
    CHECK(px[0] == 255 && px[1] == 255 && px[2] == 255);   // white: a tint colours it
    UnloadImage(img);
    // headless there is no texture, and nothing breaks for a character without art
    CHECK(charArtSilhouette(CHARACTER_LISA).id == 0);
    CHECK(charArtSilhouette(CHARACTER_BLANK).id == 0);
    CHECK(charArtSilhouette(0).id == 0 && charArtSilhouette(999).id == 0);
    MenuSceneLayout L;
    menuSceneLayout(1600, 900, &L);
    for (int i = 0; i < L.castCount; i++) CHECK(L.cast[i] != CHARACTER_BLANK && charArtHasSprites(L.cast[i]));
    menuSceneDraw(2, 1600, 900, 1.0f);   // headless: a safe no-op
    charArtUnloadAll();
}
