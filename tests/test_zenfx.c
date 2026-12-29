// W-302: Jiawei's Zen on screen (view/zenFx.c): the counter, the release's
// fragments under the Particles setting, and the timer bar's place.
#include "test.h"
#include "view/zenFx.h"
#include "view/menu.h"
#include "view/layout.h"
#include "model/abilities.h"
#include "model/tetorisuLogic.h"
#include "shared/characters.h"
#include "shared/settings.h"
#include "shared/definitions.h"
#include "shared/audio.h"
#include "view/meters.h"
#include "view/zenInk.h"
#include "view/fonts.h"
#include "view/hold.h"
#include "view/preview.h"
#include "model/bot.h"
#include <stdio.h>
#include <string.h>
#include <math.h>

static GameState *zenGame(bool particles) {
    GameState *gs = createGameState();
    gs->menuState->whichMenu = gamingMenu;
    gs->characterId = CHARACTER_JIAWEI;
    resetGame(gs);
    gs->countdown = 0;
    gs->settings->ParticlesEnabled = particles ? 1 : 0;
    gs->settings->ParticleScale = 1.0f;
    zenFxReset();
    zenFxFrame(gs, 0.016f);
    return gs;
}
static void step(GameState *gs, float seconds) {
    for (float t = 0; t < seconds; t += 0.016f) zenFxFrame(gs, 0.016f);
}
void test_zenfx_counter_counts_up_as_rows_land(void) {
    GameState *gs = zenGame(true);
    zenFxTestHook(gs, 1);
    CHECK(gs->zoneActive);
    step(gs, 0.6f);
    CHECK(zenFxInk(0) > 0.95f);
    CHECK(zenFxPaper() > 0.95f);
    zenFxTestHook(gs, 3);
    zenFxTestHook(gs, 3);
    CHECK(gs->zoneLines == 2);
    zenFxFrame(gs, 0.0f);
    CHECK(zenFxShownLines(0) < 2);   // the rows are still flying down
    step(gs, 0.5f);
    CHECK(zenFxShownLines(0) == 2);
    zenFxTestHook(gs, 2);             // release
    zenFxFrame(gs, 0.016f);
    CHECK(!gs->zoneActive);
    CHECK(zenFxShownLines(0) == 0);
    step(gs, 1.0f);
    CHECK(zenFxInk(0) < 0.05f);
    freeGameState(gs);
}
void test_zenfx_release_fragments_follow_the_particles_setting(void) {
    GameState *gs = zenGame(true);
    zenFxTestHook(gs, 4);
    zenFxTestHook(gs, 1);
    zenFxTestHook(gs, 3);
    step(gs, 0.3f);
    zenFxTestHook(gs, 2);
    zenFxFrame(gs, 0.016f);
    int withParticles = zenFxFragmentCount();
    CHECK(withParticles > 20);
    step(gs, 2.0f);
    CHECK(zenFxFragmentCount() == 0);   // they fade
    freeGameState(gs);

    gs = zenGame(false);
    zenFxTestHook(gs, 4);
    zenFxTestHook(gs, 1);
    zenFxTestHook(gs, 3);
    step(gs, 0.3f);
    zenFxTestHook(gs, 2);
    zenFxFrame(gs, 0.016f);
    CHECK(zenFxFragmentCount() == 0);
    freeGameState(gs);
}
void test_zenfx_tier_hook_reaches_eight_lines(void) {
    GameState *gs = zenGame(true);
    zenFxTestHook(gs, 1);
    zenFxTestHook(gs, 5);
    zenFxTestHook(gs, 5);
    CHECK(gs->zoneLines >= ZEN_TIER_LINES);
    CHECK(zenIntensified(gs));
    freeGameState(gs);
}
void test_zen_timer_bar_sits_above_the_board(void) {
    bool outside = false;
    Rectangle r = zenTimerBarRect(400, 100, 10, 30, &outside);
    CHECK(outside);
    CHECK(r.y + r.height <= 100);
    CHECK(r.y >= 4);
    CHECK(r.x >= 400 && r.x + r.width <= 700);
    CHECK(r.height >= 14);
    // too close to the top of the screen: inside the board's buffer row instead
    r = zenTimerBarRect(400, 10, 10, 30, &outside);
    CHECK(!outside);
    CHECK(r.y >= 10 && r.y + r.height <= 10 + 30);
    // the layout registers it for Jiawei, with no overlap (the sweep checks that)
    GameState *gs = createGameState();
    gs->menuState->whichMenu = gamingMenu;
    gs->characterId = CHARACTER_JIAWEI;
    resetGame(gs);
    LayoutElement els[160];
    int n = collectLayoutElements(gs, els, 160);
    bool found = false;
    for (int i = 0; i < n; i++)
        if (strcmp(els[i].name, "zen timer") == 0) found = true;
    CHECK(found);
    CHECK(checkLayoutOverlaps(gs) == 0);
    freeGameState(gs);
}
// Merge with the cut-ins (W-293): a clear during Zen sends nothing, so it
// raises no attack event (no cut-in) and plays the zen notes rather than the
// clear sound; the release is one attack event with its raw lines.
void test_zen_attack_events_for_cutins(void) {
    GameState *gs = zenGame(true);
    gs->linesToRecieve = 0;
    zenFxTestHook(gs, 1);
    int seq = gs->attackSeq, notes = zenNoteRequestCount();
    zenFxTestHook(gs, 5);   // banks 4 lines in one clear
    CHECK(gs->zoneLines == 4);
    CHECK(gs->attackSeq == seq);
    CHECK(zenNoteRequestCount() > notes);
    zenFxTestHook(gs, 5);
    CHECK(gs->zoneLines == ZEN_TIER_LINES);
    CHECK(gs->attackSeq == seq);
    int sent0 = gs->linesSent;
    gs->linesToRecieve = 2;
    zenFxTestHook(gs, 2);
    CHECK(gs->attackSeq == seq + 1);
    int raw = (int)lround(ZEN_TIER_LINES * gs->damageMultiplier);
    CHECK(raw >= 4);
    CHECK(gs->lastAttackRaw == raw);
    CHECK(gs->lastAttackSent == raw - 2);   // 2 cancelled
    CHECK(gs->linesSent - sent0 == raw - 2);
    if (gs->lastAttackRaw != raw) printf("release raw %d, expected %d (mult %.2f)\n", gs->lastAttackRaw, raw, gs->damageMultiplier);
    freeGameState(gs);
}
// W-310 / W-315: the Zen style setting: Ink (blended) by default, saved and
// loaded, a Graphics-tab row; an old file without it, or a bad value, reads
// as Ink.
void test_zen_style_setting(void) {
    Settings *s = createSettingsStruct();
    setDefaultSettings(s);
    CHECK(s->ZenStyle == ZEN_STYLE_INK);
    s->ZenStyle = ZEN_STYLE_CLASSIC;
    saveSettings(s, "/tmp/tetorisu_test_zenstyle.txt");
    Settings *t = createSettingsStruct();
    loadSettings(t, "/tmp/tetorisu_test_zenstyle.txt");
    CHECK(t->ZenStyle == ZEN_STYLE_CLASSIC);
    FILE *f = fopen("/tmp/tetorisu_test_zenstyle.txt", "w");
    fprintf(f, "BlockSize=30\nZenStyle=7\n");
    fclose(f);
    loadSettings(t, "/tmp/tetorisu_test_zenstyle.txt");
    CHECK(t->ZenStyle == ZEN_STYLE_INK);
    f = fopen("/tmp/tetorisu_test_zenstyle.txt", "w");
    fprintf(f, "BlockSize=30\n");
    fclose(f);
    t->ZenStyle = ZEN_STYLE_CLASSIC;
    loadSettings(t, "/tmp/tetorisu_test_zenstyle.txt");
    CHECK(t->ZenStyle == ZEN_STYLE_INK);
    remove("/tmp/tetorisu_test_zenstyle.txt");
    SettingsMenu *menu = createSettingsMenu(s, NULL);
    bool found = false;
    for (int i = 0; i < menu->fieldCount; i++)
        if (strcmp(menu->fields[i].label, "Zen style") == 0) {
            found = true;
            CHECK(settingsFieldTab(&menu->fields[i]) == SETTINGS_TAB_GRAPHICS);
            CHECK(menu->fields[i].type == SETTING_ZEN_STYLE);
            CHECK(menu->fields[i].target == &s->ZenStyle);
        }
    CHECK(found);
    freeSettingsMenu(menu);
    freeSettings(t);
    freeSettings(s);
}
// W-311 (art review): the release burst, the activation flicks and the landing
// splashes stay in their own board and the meters' column beside it, never
// over a next queue or a hold, never across the screen's centre line or into
// the other board, and they are gone 600 ms after the release. Every
// resolution, both Zen styles, both sides in Zen at once, at double particles.
static Rectangle zenBoardRect(const Board *b, float bs) {
    return (Rectangle){ (float)b->startX, (float)b->startY, b->xBlocks * bs, b->yBlocks * bs };
}
static int splashViolations(GameState *gs, const char *label) {
    static Rectangle boxes[2048];
    static int sides[2048];
    int n = zenFxFragmentBoxes(boxes, sides, 2048);
    float bs = (float)gs->settings->BlockSize;
    float mid = gs->settings->ScreenWidth / 2.0f;
    GameState *own[2] = { gs, gs->botState };
    int bad = 0;
    for (int i = 0; i < n; i++) {
        Rectangle a = boxes[i];
        int k = sides[i];
        Rectangle B = zenBoardRect(own[k]->boards->leftBoard, bs);
        Rectangle O = zenBoardRect(own[1 - k]->boards->leftBoard, bs);
        bool ok = a.x >= B.x - METER_COLUMN_W - 0.01f && a.x + a.width <= B.x + B.width + 0.01f &&
                  a.y >= B.y - 0.01f && a.y + a.height <= B.y + B.height + 4.01f;
        ok &= k == 0 ? a.x + a.width <= mid + 0.01f : a.x >= mid - 0.01f;
        ok &= !CheckCollisionRecs(a, O);
        for (int g = 0; g < 2; g++) {
            ok &= !CheckCollisionRecs(a, own[g]->hold->rect);
            for (int p = 0; p < own[g]->previewCol->size; p++) ok &= !CheckCollisionRecs(a, own[g]->previewCol->previews[p].rect);
        }
        if (!ok) {
            if (bad < 3)
                printf("[zen splash] %s side %d: fragment %.1f,%.1f %.1fx%.1f outside board %.0f,%.0f %.0fx%.0f (mid %.0f)\n",
                       label, k, a.x, a.y, a.width, a.height, B.x, B.y, B.width, B.height, mid);
            bad++;
        }
    }
    return bad;
}
static int stepChecked(GameState *gs, float seconds, const char *label, int *peak) {
    int bad = 0;
    for (float t = 0; t < seconds; t += 1.0f / 60.0f) {
        zenFxFrame(gs, 1.0f / 60.0f);
        bad += splashViolations(gs, label);
        if (zenFxFragmentOldest() > 0.6f + 1e-4f) {
            printf("[zen splash] %s: a fragment is %.3f s old\n", label, zenFxFragmentOldest());
            bad++;
        }
        if (peak && zenFxFragmentCount() > *peak) *peak = zenFxFragmentCount();
    }
    return bad;
}
void test_zenfx_splash_stays_in_its_side(void) {
    GameState *gs = createGameState();
    Settings *s = gs->settings;
    CharacterDef jw;
    getPredefinedCharacter(CHARACTER_JIAWEI, &jw);
    int runs = 0;
    for (int r = 0; r < RESOLUTION_COUNT; r++)
        for (int style = ZEN_STYLE_CLASSIC; style <= ZEN_STYLE_INK; style++) {
            setDefaultSettings(s);
            applyResolution(s, r);
            s->ZenStyle = style;
            s->ParticlesEnabled = 1;
            s->ParticleScale = 2.0f;
            rebuildBoardLayouts(gs);
            resetGame(gs);
            startVsAiGame(gs);
            gs->menuState->whichMenu = gamingMenu;
            applyCharacter(gs, &jw);
            applyCharacter(gs->botState, &jw);
            gs->countdown = gs->botState->countdown = 0;
            char label[48];
            snprintf(label, sizeof(label), "%dx%d %s", s->ScreenWidth, s->ScreenHeight, style ? "ink" : "classic");
            zenFxReset();
            zenFxFrame(gs, 0.0f);
            int bad = 0;
            for (int side = 0; side < 2; side++) {
                zenFxTestHook(gs, 4 + 10 * side);
                zenFxTestHook(gs, 1 + 10 * side);
            }
            CHECK(gs->zoneActive && gs->botState->zoneActive);
            bad += stepChecked(gs, 0.4f, label, NULL);
            for (int k = 0; k < 2; k++)
                for (int side = 0; side < 2; side++) {
                    zenFxTestHook(gs, 5 + 10 * side);
                    bad += stepChecked(gs, 0.25f, label, NULL);
                }
            zenFxTestHook(gs, 3);
            zenFxTestHook(gs, 13);
            bad += stepChecked(gs, 0.4f, label, NULL);
            CHECK(gs->zoneLines >= ZEN_TIER_LINES && gs->botState->zoneLines >= ZEN_TIER_LINES);
            zenFxTestHook(gs, 2);
            zenFxTestHook(gs, 12);
            int peak = 0;
            bad += stepChecked(gs, 0.3f, label, &peak);
            CHECK(peak > 40);
            bad += stepChecked(gs, 0.32f, label, NULL);
            // Classic is gone 600 ms after the burst; Ink's end seal throws a
            // few flicks of its own when it lands (0.27 s), gone 600 ms later
            if (style == ZEN_STYLE_INK) bad += stepChecked(gs, 0.3f, label, NULL);
            if (zenFxFragmentCount() != 0) printf("[zen splash] %s: %d fragments left after the release\n", label, zenFxFragmentCount());
            CHECK(zenFxFragmentCount() == 0);
            CHECK(bad == 0);
            stopVsAiGame(gs);
            runs++;
        }
    CHECK(runs == 2 * RESOLUTION_COUNT);
    zenFxReset();
    freeGameState(gs);
}
// W-312: the Ink style's baked stamps. The display font carries 静, the seal
// has a red border and glyph with clear corners and uneven ink; the hanko is
// a red box with clear corners.
static bool isSealRed(Color c) { return c.a > 120 && c.r > 150 && c.g < 90 && c.b < 80; }
void test_zen_ink_stamps_bake(void) {
    CHECK(fontsLoadMetrics());
    CHECK(uiHasGlyph(FACE_DISPLAY, 0x9759));
    bool glyph = false;
    Image seal = zenInkBakeSeal(192, &glyph);
    CHECK(glyph);
    CHECK(seal.width == 192 && seal.height == 192 && seal.format == PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    Color *px = (Color *)seal.data;
    CHECK(px[0].a == 0 && px[191].a == 0 && px[191 * 192].a == 0 && px[192 * 192 - 1].a == 0);
    int border = 0, centre = 0, faint = 0;
    for (int y = 0; y < 192; y++)
        for (int x = 0; x < 192; x++) {
            Color c = px[y * 192 + x];
            bool inBorder = (x >= 14 && x <= 22) || (x >= 170 && x <= 178) || (y >= 14 && y <= 22) || (y >= 170 && y <= 178);
            bool inGlyph = x > 50 && x < 142 && y > 50 && y < 142;
            if (inBorder && isSealRed(c)) border++;
            if (inGlyph && isSealRed(c)) centre++;
            if (c.a > 0 && c.a < 200) faint++;
        }
    CHECK(border > 2000);       // most of the ring is inked
    CHECK(centre > 1200);       // the glyph is there
    CHECK(faint > 300);         // and the ink is not flat
    UnloadImage(seal);
    Image hanko = zenInkBakeHanko(288, 176);
    CHECK(hanko.width == 288 && hanko.height == 176);
    px = (Color *)hanko.data;
    CHECK(px[0].a == 0 && px[287].a == 0);
    int red = 0;
    for (int y = 40; y < 136; y++)
        for (int x = 40; x < 248; x++) red += isSealRed(px[y * 288 + x]);
    CHECK(red > 208 * 96 * 8 / 10);
    UnloadImage(hanko);
}
// W-312 / W-315: Ink (blended) releases exactly half Classic cubes, half ink,
// washi and jade (kept in the board, see the splash test), hides the small
// "zen" label, and Classic keeps it.
void test_zen_ink_style_swaps(void) {
    GameState *gs = zenGame(true);
    gs->settings->ZenStyle = ZEN_STYLE_INK;
    zenFxTestHook(gs, 4);
    zenFxTestHook(gs, 1);
    CHECK(strcmp(gs->actionText, "zen") == 0);
    CHECK(zenFxHidesActionText(gs));
    gs->settings->ZenStyle = ZEN_STYLE_CLASSIC;
    CHECK(!zenFxHidesActionText(gs));
    zenFxTestHook(gs, 7);
    CHECK(gs->settings->ZenStyle == ZEN_STYLE_INK);
    step(gs, 0.3f);
    zenFxTestHook(gs, 5);
    step(gs, 1.0f);                     // the landing splashes are gone
    CHECK(zenFxFragmentCount() == 0);
    zenFxTestHook(gs, 2);
    zenFxFrame(gs, 0.016f);
    int n = zenFxFragmentCount(), blocks = zenFxFragmentBlocks();
    CHECK(n > 20);
    CHECK(n % 2 == 0 && blocks * 2 == n);
    step(gs, 0.95f);
    CHECK(zenFxFragmentCount() == 0);
    // Classic: all cubes
    zenFxTestHook(gs, 6);
    zenFxTestHook(gs, 4);
    zenFxTestHook(gs, 1);
    zenFxTestHook(gs, 5);
    step(gs, 1.0f);
    zenFxTestHook(gs, 2);
    zenFxFrame(gs, 0.016f);
    CHECK(zenFxFragmentCount() > 20 && zenFxFragmentBlocks() == zenFxFragmentCount());
    step(gs, 0.62f);
    CHECK(zenFxFragmentCount() == 0);
    zenFxTestHook(gs, 6);
    CHECK(gs->settings->ZenStyle == ZEN_STYLE_CLASSIC);
    freeGameState(gs);
}
// W-316: the release sound grows with the bank, takes the place of the cancel
// chime, and in Ink each seal landing plays the stamp's thump.
void test_zen_release_sound(void) {
    static const int sizes[][2] = { { 1, 0 }, { 4, 0 }, { 5, 1 }, { 7, 1 }, { 8, 2 }, { 15, 2 }, { 16, 3 }, { 20, 3 } };
    for (int i = 0; i < 8; i++) CHECK(zenReleaseSize(sizes[i][0]) == sizes[i][1]);
    for (int style = ZEN_STYLE_CLASSIC; style <= ZEN_STYLE_INK; style++) {
        GameState *gs = zenGame(true);
        gs->settings->ZenStyle = style;
        bool ink = style == ZEN_STYLE_INK;
        int stamps = zenStampRequestCount();
        zenFxTestHook(gs, 4);
        zenFxTestHook(gs, 1);
        step(gs, 0.3f);
        CHECK(zenStampRequestCount() == stamps + (ink ? 1 : 0));   // the start seal
        zenFxTestHook(gs, 5);
        zenFxTestHook(gs, 5);
        step(gs, 1.0f);
        CHECK(gs->zoneLines >= ZEN_TIER_LINES);
        gs->linesToRecieve = 2;
        int size = zenReleaseSize(gs->zoneLines), played = zenReleaseRequestCount(size);
        int cancels = sfxRequestCount(SFX_CANCEL);
        stamps = zenStampRequestCount();
        zenFxTestHook(gs, 2);
        zenFxFrame(gs, 0.016f);
        CHECK(size >= 2 && zenReleaseRequestCount(size) == played + 1);
        CHECK(gs->linesToRecieve == 0 && sfxRequestCount(SFX_CANCEL) == cancels);
        step(gs, 0.2f);
        CHECK(zenStampRequestCount() == stamps);
        step(gs, 0.1f);    // the end seal lands with the firework's boom
        CHECK(zenStampRequestCount() == stamps + (ink ? 1 : 0));
        step(gs, 0.35f);   // then the hanko
        CHECK(zenStampRequestCount() == stamps + (ink ? 2 : 0));
        freeGameState(gs);
    }
}
