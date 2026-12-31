// The menu background: the clock it shares with the menu theme (W-420) and
// the overlays on the painted plate (W-470, view/menuFx.h). Everything here
// is pure (no window), so it runs headless; the cut-out is CPU only.
#include "test.h"
#include "view/menuScene.h"
#include "view/menuFx.h"
#include "shared/music.h"
#include "raylib.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static bool near(float a, float b, float eps) { return fabsf(a - b) < eps; }
// the supported resolutions, ultrawide, 16:10, near-square, small and portrait
static const int SIZES[][2] = { { 1080, 720 }, { 1600, 900 }, { 1920, 1080 }, { 2560, 1440 }, { 3440, 1440 },
                                { 2560, 1080 }, { 1920, 1200 }, { 1280, 1024 }, { 800, 600 }, { 3840, 1600 },
                                { 900, 1600 }, { 1080, 1920 } };
#define NSIZES ((int)(sizeof(SIZES) / sizeof(SIZES[0])))
static bool inRect(Vector2 p, Rectangle r) { return p.x >= r.x && p.x <= r.x + r.width && p.y >= r.y && p.y <= r.y + r.height; }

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

void test_menufx_view_covers_every_resolution(void) {
    for (int i = 0; i < NSIZES; i++) {
        int w = SIZES[i][0], h = SIZES[i][1];
        MenuFxView v = menuFxView(w, h);
        Rectangle plate = menuFxScreenRect(&v, (Rectangle){ 0, 0, MENUFX_PLATE_W, MENUFX_PLATE_H });
        // cover-fit: the plate fills the screen, cropped on one axis only, centred
        CHECK(plate.x <= 0.01f && plate.y <= 0.01f && plate.x + plate.width >= w - 0.01f && plate.y + plate.height >= h - 0.01f);
        CHECK(near(plate.width, (float)w, 0.5f) || near(plate.height, (float)h, 0.5f));
        CHECK(near(plate.x + plate.width / 2, w / 2.0f, 0.5f) && near(plate.y + plate.height / 2, h / 2.0f, 0.5f));
        CHECK(near(menuFxPlateX(&v, menuFxScreen(&v, (Vector2){ 1234, 567 }).x), 1234.0f, 0.01f));
        CHECK(near(v.calmX, 560.0f * fmaxf(1.0f, fminf(h / 900.0f, w / 1600.0f)), 0.01f));
    }
    MenuFxView v = menuFxView(1600, 900);   // 16:9 is the plate's own shape at 0.8
    CHECK(near(v.s, 0.8f, 1e-5f) && near(v.ox, 0.0f, 1e-3f) && near(v.oy, 0.0f, 1e-3f));
    MenuFxView z = menuFxView(0, -5);       // never a zero or negative scale
    CHECK(z.w == 1 && z.h == 1 && z.s > 0.0f);
}

void test_menufx_detail_gating(void) {
    MenuFxFeatures f0 = menuFxFeatures(0), f1 = menuFxFeatures(1), f2 = menuFxFeatures(2), f3 = menuFxFeatures(3);
    CHECK(!f0.animate && !f0.water && !f0.lanterns && !f0.mist && !f0.sparkles && !f0.fireworks && !f0.painted && !f0.clouds);
    CHECK(f1.animate && f1.water && f1.lanterns && f1.mist && !f1.sparkles && !f1.fireworks && !f1.painted && !f1.clouds);
    CHECK(f2.animate && f2.water && f2.lanterns && f2.mist && f2.sparkles && f2.fireworks && f2.painted && f2.clouds);
    CHECK(memcmp(&f2, &f3, sizeof(f2)) == 0);
    static MenuFxRect r[8192];
    MenuFxView v = menuFxView(1600, 900);
    bool still = true, lowHasNoSky = true, highHasMore = true;
    for (int k = 0; k < 200; k++) {
        float t = 3.0f + k * 0.437f;
        if (menuFxAnimatedRects(&v, f0, t, menuSceneWrap(t), 0, r, 8192) != 0) still = false;   // the plate alone
        int n1 = menuFxAnimatedRects(&v, f1, t, menuSceneWrap(t), 0, r, 8192);
        for (int i = 0; i < n1 && i < 8192; i++)   // Low: no fireworks, clouds or twinkles in the sky, only lantern glows
            if (r[i].region == MENUFX_REGION_SKY && !(r[i].screen.width < 60.0f && r[i].screen.height < 60.0f) && !near(r[i].screen.width, r[i].screen.height, 0.01f))
                lowHasNoSky = false;
        int n2 = menuFxAnimatedRects(&v, f2, t, menuSceneWrap(t), 0, r, 8192);
        if (n2 <= n1) highHasMore = false;
    }
    CHECK(still && lowHasNoSky && highHasMore);
    // the Low set is exactly water + lanterns + mist (and the moon's breath)
    MenuFxFeatures only = { 0 };
    only.animate = only.water = only.lanterns = only.mist = true;
    CHECK(menuFxAnimatedRects(&v, f1, 12.0f, 12.0f, 0, r, 8192) == menuFxAnimatedRects(&v, only, 12.0f, 12.0f, 0, r, 8192));
    MenuFxFeatures noFw = f2;
    noFw.fireworks = false;
    float busy = menuFxScheduleTime(4) + 0.2f;   // just after a burst: the fireworks add rects
    CHECK(menuFxAnimatedRects(&v, f2, 5.0f, busy, 0, r, 8192) > menuFxAnimatedRects(&v, noFw, 5.0f, busy, 0, r, 8192) + 100);
}

void test_menufx_calm_column_and_regions(void) {
    static MenuFxRect r[8192];
    MenuFxFeatures f = menuFxFeatures(3);
    Rectangle sky = menuFxSkyBounds(), lake = menuFxLakeBounds();
    for (int i = 0; i < NSIZES; i++) {
        int w = SIZES[i][0], h = SIZES[i][1];
        MenuFxView v = menuFxView(w, h);
        Rectangle plate = menuFxScreenRect(&v, (Rectangle){ 0, 0, MENUFX_PLATE_W, MENUFX_PLATE_H });
        bool calm = true, onPlate = true, regions = true, mistFaint = true, overflow = false;
        int seen = 0;
        for (int k = 0; k < 260; k++) {
            float T = 1.0f + k * 0.3377f;   // a whole loop and a bit, ambient and scene together
            int n = menuFxAnimatedRects(&v, f, T * 1.37f, menuSceneWrap(T), (unsigned)(T / MENU_SCENE_PERIOD), r, 8192);
            if (n > 8192) overflow = true;
            for (int j = 0; j < n && j < 8192; j++) {
                Rectangle s = r[j].screen;
                seen++;
                if (r[j].region == MENUFX_REGION_MIST) {
                    // mist may reach 40 plate px into the column, at the very start of its fade
                    if (s.x < v.calmX - 40.0f * v.s - 0.5f) mistFaint = false;
                    if (!inRect(r[j].plate, sky) && !inRect(r[j].plate, lake)) regions = false;
                    continue;
                }
                if (s.x < v.calmX - 0.01f) calm = false;
                if (s.x < plate.x - 0.5f || s.y < plate.y - 0.5f || s.x + s.width > plate.x + plate.width + 0.5f ||
                    s.y + s.height > plate.y + plate.height + 0.5f)
                    onPlate = false;
                if (r[j].region == MENUFX_REGION_LAKE && !menuFxInLake(r[j].plate)) regions = false;
                if (r[j].region == MENUFX_REGION_SKY && !inRect(r[j].plate, sky)) regions = false;
            }
        }
        if (!(calm && onPlate && regions && mistFaint && !overflow && seen > 0))
            printf("  menufx %dx%d: calm %d onPlate %d regions %d mist %d overflow %d seen %d\n", w, h, calm, onPlate, regions,
                   mistFaint, overflow, seen);
        CHECK(calm && onPlate && regions && mistFaint && !overflow && seen > 0);
    }
}

void test_menufx_fireworks_schedule_pool_and_wrap(void) {
    int n = menuFxScheduleCount();
    CHECK(n >= 35 && n <= MENUFX_SCHEDULE_MAX);
    float beat = MENU_SCENE_BEAT;
    bool onBeat = true, rising = true, paced = true;
    int doubles = 0, lulls = 0;
    for (int i = 0; i < n; i++) {
        float b = menuFxScheduleTime(i) / beat;
        if (fabsf(b * 2.0f - roundf(b * 2.0f)) > 1e-3f) onBeat = false;   // on a beat or half a beat (a double)
        if (i > 0) {
            float gap = b - menuFxScheduleTime(i - 1) / beat;
            if (gap <= 0.0f) rising = false;
            if (near(gap, 0.5f, 1e-3f)) doubles++;
            else if (gap >= 4.5f) lulls++;
            if (!(near(gap, 0.5f, 1e-3f) || (gap >= 1.5f - 1e-3f && gap <= 5.0f + 1e-3f))) paced = false;
        }
    }
    CHECK(onBeat && rising && paced);
    CHECK(doubles >= 2 && lulls >= 1);
    CHECK(menuFxScheduleTime(0) - MENUFX_RISE_S > -1.0f && menuFxScheduleTime(n - 1) < MENU_SCENE_PERIOD);
    CHECK(menuFxScheduleTime(-1) < 0.0f && menuFxScheduleTime(n) < 0.0f);
    // the pool: never more in the air than MENUFX_MAX_BURSTS; quiet moments exist
    MenuFxView v = menuFxView(1600, 900);
    MenuFxBurst b[MENUFX_MAX_BURSTS];
    int most = 0, quiet = 0;
    for (float t = 0.0f; t < MENU_SCENE_PERIOD; t += 0.01f) {
        int a = menuFxActiveBursts(&v, t, 0, b, MENUFX_MAX_BURSTS);
        if (a > most) most = a;
        if (a == 0) quiet++;
    }
    CHECK(most <= MENUFX_MAX_BURSTS && most >= 2);
    CHECK(quiet > 0);
    // a truncated write never overruns, and still counts them all
    int all = menuFxActiveBursts(&v, menuFxScheduleTime(5), 0, b, 1);
    CHECK(all >= 1);
    // across the loop seam each burst carries on smoothly in its own loop:
    // age == T - (its loop's start + when - rise), whichever side of the seam
    bool smooth = true, crossed = false;
    for (int lp = 0; lp < 3; lp++) {
        double seam = (lp + 1) * (double)MENU_SCENE_PERIOD;
        for (double T = seam - 4.0; T < seam + 4.0; T += 0.01) {
            float sceneT = menuSceneWrap(T);   // the loop as the clock counts it (a wrap to 0 starts the next)
            unsigned loop = (unsigned)floor((T - sceneT) / MENU_SCENE_PERIOD + 0.5);
            int a = menuFxActiveBursts(&v, sceneT, loop, b, MENUFX_MAX_BURSTS);
            for (int j = 0; j < a && j < MENUFX_MAX_BURSTS; j++) {
                double start = b[j].loop * (double)MENU_SCENE_PERIOD + menuFxScheduleTime(b[j].entry) - MENUFX_RISE_S;
                if (fabs((T - start) - b[j].age) > 2e-3) smooth = false;
                if (b[j].loop != loop) crossed = true;
                if (b[j].age < 0.0f || b[j].age >= MENUFX_LIFE_S) smooth = false;
            }
        }
    }
    CHECK(smooth && crossed);
    // the dots of any burst fit their buffer; katamono about 1 in 4, each in a piece colour
    MenuFxDot dots[MENUFX_MAX_DOTS];
    bool fits = true, pieces = true;
    int kata = 0, total = 0, sameSpot = 0, kataRun = 0;
    for (unsigned loop = 0; loop < 24; loop++) {
        Vector2 prev = { -1, -1 };
        bool prevKata = false;
        for (int i = 0; i < n; i++) {
            float t = menuFxScheduleTime(i) + 0.3f;
            int a = menuFxActiveBursts(&v, t, loop, b, MENUFX_MAX_BURSTS);
            for (int j = 0; j < a && j < MENUFX_MAX_BURSTS; j++) {
                if (b[j].entry != i) continue;
                total++;
                if (b[j].style == MENUFX_KATAMONO) {
                    kata++;
                    if (b[j].piece < 0 || b[j].piece > 6) pieces = false;
                } else if (b[j].piece != -1) pieces = false;
                for (float age = 0.0f; age < MENUFX_LIFE_S; age += 0.05f) {
                    MenuFxBurst B = b[j];
                    B.age = age;
                    if (menuFxBurstDots(&B, dots, MENUFX_MAX_DOTS) >= MENUFX_MAX_DOTS) fits = false;
                }
                if (b[j].centre.x == prev.x && b[j].centre.y == prev.y) sameSpot++;
                if (b[j].style == MENUFX_KATAMONO && prevKata) kataRun++;
                prev = b[j].centre;
                prevKata = b[j].style == MENUFX_KATAMONO;
            }
        }
    }
    CHECK(fits && pieces);
    CHECK(total > 24 * 30 && kata * 100 > total * 12 && kata * 100 < total * 34);
    CHECK(sameSpot == 0 && kataRun == 0);   // two bursts in a row never share a spot, nor are both katamono
}

void test_menufx_spots_and_reflections(void) {
    const MenuFxSpot *sp = menuFxSpots();
    const MenuFxPainted *pf = menuFxPainted();
    Rectangle sky = menuFxSkyBounds();
    // the eaves' lanterns and the fūrin on the right, measured on the plate
    static const Rectangle EAVES[] = { { 1052, 40, 46, 70 }, { 1166, 60, 46, 70 }, { 1278, 70, 46, 70 }, { 1398, 60, 46, 70 },
                                       { 1522, 40, 46, 70 }, { 1636, 10, 50, 75 }, { 1712, 25, 56, 185 } };
    bool inSky = true, clearOfEaves = true, apart = true;
    for (int i = 0; i < MENUFX_SPOTS; i++) {
        Rectangle reach = menuFxBurstReach((Vector2){ sp[i].x, sp[i].y }, sp[i].r);
        if (reach.x < sky.x || reach.y < sky.y || reach.x + reach.width > sky.x + sky.width || reach.y + reach.height > sky.y + sky.height)
            inSky = false;
        Rectangle core = { sp[i].x - sp[i].r, sp[i].y - sp[i].r, 2 * sp[i].r, 2 * sp[i].r };
        for (int e = 0; e < (int)(sizeof(EAVES) / sizeof(EAVES[0])); e++)
            if (CheckCollisionRecs(core, EAVES[e])) clearOfEaves = false;
        for (int p = 0; p < menuFxPaintedCount(); p++) {
            float d = hypotf(sp[i].x - pf[p].x, sp[i].y - pf[p].y);
            if (d < 0.9f * (sp[i].r + pf[p].r)) apart = false;   // they rarely overlap the painted bursts
        }
    }
    CHECK(inSky && clearOfEaves && apart);
    // the reflection: mirrored round the far shore, squashed, rippling a few px
    Vector2 q;
    CHECK(menuFxReflect((Vector2){ 1080, 350 }, 0.0f, &q) && near(q.y, MENUFX_HORIZON_Y + 350 * 0.33f, 0.01f) && fabsf(q.x - 1080) < 5.0f);
    CHECK(menuFxInLake(q));
    CHECK(!menuFxReflect((Vector2){ 300, 350 }, 0.0f, &q));    // under the inn: no water there
    CHECK(!menuFxReflect((Vector2){ 1080, -400 }, 0.0f, &q));  // too high: past the railing's foot
    // the painted T (y 250) mirrors where the painter put its reflection (~850)
    CHECK(near(MENUFX_HORIZON_Y + (MENUFX_HORIZON_Y - pf[0].y) * 0.33f, 850.0f, 6.0f));
    // the lake outline: water inside, the inn, the shore and the floor outside
    CHECK(menuFxInLake((Vector2){ 1000, 730 }) && menuFxInLake((Vector2){ 1200, 850 }));
    CHECK(!menuFxInLake((Vector2){ 500, 700 }) && !menuFxInLake((Vector2){ 1000, 650 }) && !menuFxInLake((Vector2){ 1000, 1000 }) &&
          !menuFxInLake((Vector2){ 1800, 800 }));
}

void test_menufx_cutout_keeps_the_railing(void) {
    Image out;
    Rectangle where;
    CHECK(!menuFxBuildCutout(NULL, &out, &where) && out.data == NULL);
    Image bad = { 0 };
    CHECK(!menuFxBuildCutout(&bad, &out, &where) && out.data == NULL);
    Image plate = LoadImage("data/menu/menu_plate.png");
    CHECK(plate.data != NULL && plate.width == 2000 && plate.height == 1125);
    if (plate.data == NULL) return;
    bool ok = menuFxBuildCutout(&plate, &out, &where);
    CHECK(ok && out.data != NULL && out.format == PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    if (ok) {
        Rectangle lake = menuFxLakeBounds();
        CHECK(where.x <= lake.x && where.y <= lake.y && where.x + where.width >= lake.x + lake.width &&
              where.y + where.height >= lake.y + lake.height && out.width == (int)where.width && out.height == (int)where.height);
        const unsigned char *px = out.data;
#define ALPHA(X, Y) px[(((Y) - (int)where.y) * out.width + ((X) - (int)where.x)) * 4 + 3]
        CHECK(ALPHA(900, 803) == 255 && ALPHA(1065, 860) == 255 && ALPHA(1000, 880) == 255);   // rails and a bar
        CHECK(ALPHA(1500, 800) == 255);   // the bushes
        CHECK(ALPHA(630, 700) == 255);    // outside the water: the inn's stilts
        CHECK(ALPHA(1000, 730) < 20 && ALPHA(1300, 745) < 20 && ALPHA(1190, 790) < 20);   // open water, the glitter path
        // its colours are the plate's own, so where it is opaque nothing changes
        const unsigned char *pp = plate.data;
        int bpp = plate.format == PIXELFORMAT_UNCOMPRESSED_R8G8B8 ? 3 : 4;
        CHECK(px[((797 - (int)where.y) * out.width + (900 - (int)where.x)) * 4] == pp[(797 * 2000 + 900) * bpp]);
#undef ALPHA
        UnloadImage(out);
    }
    UnloadImage(plate);
}

void test_menufx_textures_made_on_the_cpu(void) {
    Image d = menuFxMakeImage(MENUFX_IMAGE_DOT), c = menuFxMakeImage(MENUFX_IMAGE_CLOUDS), m = menuFxMakeImage(MENUFX_IMAGE_MIST);
    CHECK(d.data && d.width == 64 && d.height == 64 && d.format == PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    CHECK(c.data && c.width == 256 && c.height == 256 && m.data && m.width == 512 && m.height == 64);
    CHECK(menuFxMakeImage(99).data == NULL);
    if (d.data && c.data && m.data) {
        const unsigned char *dp = d.data, *cp = c.data, *mp = m.data;
        CHECK(dp[(32 * 64 + 32) * 4 + 3] > 240 && dp[3] == 0 && dp[(63 * 64 + 63) * 4 + 3] == 0);   // bright core, clear corners
        int edge = 0, body = 0;
        for (int x = 0; x < 256; x++) { edge += cp[x * 4 + 3] + cp[(255 * 256 + x) * 4 + 3]; body = cp[(96 * 256 + x) * 4 + 3] > body ? cp[(96 * 256 + x) * 4 + 3] : body; }
        CHECK(edge == 0 && body > 150);   // the wisps fade out before the texture's edge
        int seam = 0, inside = 0;
        for (int y = 0; y < 64; y++) {   // the mist wraps: its last column meets its first like any neighbours
            seam += abs(mp[(y * 512 + 511) * 4 + 3] - mp[(y * 512) * 4 + 3]);
            inside += abs(mp[(y * 512 + 256) * 4 + 3] - mp[(y * 512 + 255) * 4 + 3]);
        }
        CHECK(seam <= inside + 64);
    }
    UnloadImage(d);
    UnloadImage(c);
    UnloadImage(m);
}
