// W-290: character art (expression sheets, portraits) and the cut-in bands.
#include "test.h"
#include "view/charArt.h"
#include "view/duelFx.h"
#include "view/charSelect.h"
#include "view/stats.h"
#include "view/meters.h"
#include "view/preview.h"
#include "view/hold.h"
#include "view/menu.h"
#include "model/bot.h"
#include "model/board.h"
#include "view/block.h"
#include "model/tetorisuLogic.h"
#include "shared/characters.h"
#include "shared/settings.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
// width and height from a PNG's IHDR
static bool pngSize(const char *path, int *w, int *h) {
    FILE *f = fopen(path, "rb");
    if (f == NULL) return false;
    unsigned char b[24];
    bool ok = fread(b, 1, 24, f) == 24 && memcmp(b + 12, "IHDR", 4) == 0;
    fclose(f);
    if (!ok) return false;
    *w = (b[16] << 24) | (b[17] << 16) | (b[18] << 8) | b[19];
    *h = (b[20] << 24) | (b[21] << 16) | (b[22] << 8) | b[23];
    return true;
}
void test_char_art_manifest_and_frame_rects(void) {
    const CharArtInfo *a = charArtInfo(CHARACTER_LISA);
    CHECK(a != NULL);
    if (a == NULL) return;
    CHECK(charArtHasSprites(CHARACTER_LISA));
    CHECK(charArtHasCutins(CHARACTER_LISA));
    // no art yet: the crest stays (and the cut-ins never fire)
    int bare[] = { 0, CHARACTER_JIAWEI, CHARACTER_BLANK, -1, CHAR_ART_MAX_ID + 3 };
    for (int i = 0; i < 5; i++) {
        CHECK(charArtInfo(bare[i]) == NULL);
        CHECK(!charArtHasSprites(bare[i]));
        CHECK(!charArtHasCutins(bare[i]));
    }
    // both sheets are 3 x 2 grids: neutral attack hurt / danger ko win
    const CharArtSheet *sheets[2] = { &a->full, &a->bust };
    for (int s = 0; s < 2; s++) {
        const CharArtSheet *sh = sheets[s];
        CHECK(sh->cols == 3);
        char path[160];
        snprintf(path, sizeof(path), "%s/%s", a->dir, sh->file);
        int w = 0, h = 0;
        CHECK(pngSize(path, &w, &h));
        CHECK(w == sh->cols * sh->frameW);
        CHECK(h == 2 * sh->frameH);
        for (int e = 0; e < EXPR_COUNT; e++) {
            Rectangle r = charArtFrameRect(sh, e);
            CHECK(r.x == (e % 3) * sh->frameW && r.y == (e / 3) * sh->frameH);
            CHECK(r.width == sh->frameW && r.height == sh->frameH);
            CHECK(r.x + r.width <= w && r.y + r.height <= h);
        }
    }
    CHECK(charArtFrameRect(&a->full, EXPR_WIN).x == 2 * a->full.frameW);
    CHECK(charArtFrameRect(&a->full, EXPR_DANGER).y == a->full.frameH);
    // GPU memory: the in-game sheets are pre-shrunk (at most 1152 px a side)
    CHECK(a->full.frameW <= 384 && a->bust.frameW <= 320);
    CHECK(a->full.top >= 0 && a->full.feet > a->full.top && a->full.feet <= a->full.frameH);
    // every file the manifest names exists
    const char *files[] = { a->cutinAttack, a->cutinHurt, a->projectile, a->trail, a->impact, a->sparkle };
    for (int i = 0; i < 6; i++) {
        char path[160];
        snprintf(path, sizeof(path), "%s/%s", a->dir, files[i]);
        int w = 0, h = 0;
        CHECK(pngSize(path, &w, &h) && w > 0 && h > 0 && w <= 512 && h <= 512);
    }
    CHECK(a->launch.x > 0.5f && a->launch.x < 1.0f);
    CHECK(a->hasBandColors);
    // headless: no textures, and drawing is a safe no-op
    CHECK(charArtTextures(CHARACTER_LISA) == NULL);
    Rectangle box = { 100, 100, 300, 420 };
    Rectangle d = charArtFullDest(CHARACTER_LISA, box);
    // the figure stands on the box's bottom edge, hat tip to feet = the box's height
    float scale = d.height / a->full.frameH;
    CHECK(fabsf(d.y + a->full.feet * scale - (box.y + box.height)) < 0.5f);
    CHECK(fabsf((a->full.feet - a->full.top) * scale - box.height) < 0.5f || d.width <= box.width + 0.5f);
    CHECK(fabsf(d.x + d.width / 2 - (box.x + box.width / 2)) < 0.5f);
    charArtDrawFull(CHARACTER_LISA, EXPR_WIN, box, WHITE);
    charArtDrawBust(CHARACTER_LISA, EXPR_HURT, box, WHITE);
    CHECK(charArtFullDest(CHARACTER_JIAWEI, box).width == 0);
}
void test_char_art_parse(void) {
    CharArtInfo info;
    const char *ok = "# comment\nfull=f.png\nfull_frame=10 20\nfull_cols=3\nfull_top=2\nfull_feet=18\n"
                     "bust=b.png\r\nbust_frame=8 8\nbust_cols=3\ncutin_attack=a.png\ncutin_hurt=h.png\n"
                     "cutin_launch=0.8 0.5\nband_top=5C3A96\nband_bottom=281A48\nunknown=1\n";
    CHECK(charArtParse(ok, &info));
    CHECK(strcmp(info.full.file, "f.png") == 0 && strcmp(info.bust.file, "b.png") == 0);
    CHECK(info.full.frameW == 10 && info.full.frameH == 20 && info.full.cols == 3);
    CHECK(info.full.top == 2 && info.full.feet == 18);
    CHECK(info.bust.frameW == 8 && info.bust.cols == 3);
    CHECK(fabsf(info.launch.x - 0.8f) < 1e-5f);
    CHECK(info.hasBandColors && info.bandTop.r == 0x5C && info.bandBottom.b == 0x48);
    CHECK(info.projectile[0] == '\0');  // no projectile: no cut-ins for it
    // a bad feet line falls back to the whole frame
    CHECK(charArtParse("full=f.png\nfull_frame=10 20\nfull_cols=3\nfull_feet=40\nbust=b.png\nbust_frame=8 8\nbust_cols=3\n", &info));
    CHECK(info.full.top == 0 && info.full.feet == 20);
    // a sheet missing or malformed: no art
    CHECK(!charArtParse("full=f.png\nfull_frame=10 20\nfull_cols=3\n", &info));
    CHECK(!charArtParse("full=f.png\nfull_frame=0 20\nfull_cols=3\nbust=b.png\nbust_frame=8 8\nbust_cols=3\n", &info));
    CHECK(!charArtParse("", &info));
}
void test_portrait_expression_state_machine(void) {
    Portrait p;
    portraitReset(&p);
    CHECK(portraitFace(&p) == EXPR_NEUTRAL);
    float sq, lift;
    portraitBounce(&p, &sq, &lift);
    CHECK(sq == 0.0f && lift == 0.0f);  // no bounce until a face changes
    // attack: the face swaps with a 4 px squash and bounce over 120 ms
    portraitTrigger(&p, EXPR_ATTACK);
    CHECK(portraitFace(&p) == EXPR_ATTACK);
    float maxSq = 0, maxLift = 0;
    for (int i = 0; i < 12; i++) {
        portraitTick(&p, 0.01f);
        portraitBounce(&p, &sq, &lift);
        if (sq > maxSq) maxSq = sq;
        if (lift > maxLift) maxLift = lift;
        CHECK(sq <= PORTRAIT_SQUASH_PX + 1e-4f && lift <= PORTRAIT_SQUASH_PX + 1e-4f);
    }
    CHECK(maxSq > 2.0f && maxLift > 2.0f);
    portraitTick(&p, 0.01f);
    portraitBounce(&p, &sq, &lift);
    CHECK(sq == 0.0f && lift == 0.0f);  // settled after 120 ms
    // the attack face times out back to neutral
    portraitTick(&p, PORTRAIT_ATTACK_HOLD - 0.2f);
    CHECK(portraitFace(&p) == EXPR_ATTACK);
    portraitTick(&p, 0.1f);
    CHECK(portraitFace(&p) == EXPR_NEUTRAL);
    // a hit: hurt for PORTRAIT_HURT_HOLD, a later hit restarts it
    portraitTrigger(&p, EXPR_HURT);
    CHECK(portraitFace(&p) == EXPR_HURT);
    portraitTick(&p, PORTRAIT_HURT_HOLD - 0.1f);
    portraitTrigger(&p, EXPR_HURT);
    portraitTick(&p, 0.5f);
    CHECK(portraitFace(&p) == EXPR_HURT);
    portraitTick(&p, PORTRAIT_HURT_HOLD);
    CHECK(portraitFace(&p) == EXPR_NEUTRAL);
    // danger is the resting face while it lasts; timed faces win over it
    portraitSetDanger(&p, true);
    CHECK(portraitFace(&p) == EXPR_DANGER);
    CHECK(p.swapAge == 0.0f);
    portraitTrigger(&p, EXPR_ATTACK);
    CHECK(portraitFace(&p) == EXPR_ATTACK);
    portraitTick(&p, PORTRAIT_ATTACK_HOLD + 0.05f);
    CHECK(portraitFace(&p) == EXPR_DANGER);
    portraitSetDanger(&p, false);
    CHECK(portraitFace(&p) == EXPR_NEUTRAL);
    // KO / win stick over everything until the reset
    portraitTrigger(&p, EXPR_KO);
    CHECK(portraitFace(&p) == EXPR_KO);
    portraitTrigger(&p, EXPR_HURT);
    portraitSetDanger(&p, true);
    portraitTick(&p, 5.0f);
    CHECK(portraitFace(&p) == EXPR_KO);
    portraitReset(&p);
    CHECK(portraitFace(&p) == EXPR_NEUTRAL && p.final < 0);
    portraitTrigger(&p, EXPR_WIN);
    CHECK(portraitFace(&p) == EXPR_WIN);
    // the same face again does not bounce again
    portraitTick(&p, 1.0f);
    portraitTrigger(&p, EXPR_WIN);
    CHECK(p.swapAge >= 1.0f);
}
void test_board_danger_rows(void) {
    GameState *gs = createGameState();
    Board *b = gs->boards->leftBoard;
    CHECK(!boardInDanger(b));
    CHECK(!boardInDanger(NULL));
    // a block just under the danger rows: calm
    int buf = b->yBlocks > BUFFER_ROWS ? BUFFER_ROWS : 0;
    getBlock(b, 3, buf + DANGER_ROWS)->occupied = true;
    CHECK(!boardInDanger(b));
    getBlock(b, 3, buf + DANGER_ROWS - 1)->occupied = true;
    CHECK(boardInDanger(b));
    getBlock(b, 3, buf + DANGER_ROWS - 1)->occupied = false;
    getBlock(b, 0, 0)->occupied = true;  // in the buffer rows: danger too
    CHECK(boardInDanger(b));
    freeGameState(gs);
}
void test_cutin_triggers(void) {
    // ATTACK: 4+ lines sent, a perfect clear or a spell; HURT: 4+ lines received
    CHECK(!cutinAttackTriggered(CHARACTER_LISA, 3, false, false));
    CHECK(cutinAttackTriggered(CHARACTER_LISA, 4, false, false));
    CHECK(cutinAttackTriggered(CHARACTER_LISA, 10, false, false));
    CHECK(cutinAttackTriggered(CHARACTER_LISA, 0, true, false));
    CHECK(cutinAttackTriggered(CHARACTER_LISA, 0, false, true));
    CHECK(!cutinHurtTriggered(CHARACTER_LISA, 3));
    CHECK(cutinHurtTriggered(CHARACTER_LISA, 4));
    // no cut-in assets: never
    int bare[] = { 0, CHARACTER_JIAWEI, CHARACTER_BLANK };
    for (int i = 0; i < 3; i++) {
        CHECK(!cutinAttackTriggered(bare[i], 8, true, true));
        CHECK(!cutinHurtTriggered(bare[i], 8));
    }
    // the runtime, vs bot: Lisa vs Lisa
    GameState *gs = createGameState();
    resetGame(gs);
    startVsAiGame(gs);
    gs->menuState->whichMenu = gamingMenu;
    gs->countdown = 0;
    gs->characterId = CHARACTER_LISA;
    gs->botState->characterId = CHARACTER_LISA;
    gs->settings->CutinsEnabled = 1;
    duelFxReset();
    duelFxFrame(gs, 0.0f);
    CHECK(duelFxCharacter(0) == CHARACTER_LISA && duelFxCharacter(1) == CHARACTER_LISA);
    CHECK(duelFxFace(0) == EXPR_NEUTRAL && duelFxBandKind(0) == CUTIN_NONE);
    // 3 lines: the attack face, no band
    duelFxSent(0, 3);
    CHECK(duelFxBandKind(0) == CUTIN_NONE);
    duelFxSent(0, 4);
    CHECK(duelFxBandKind(0) == CUTIN_ATTACK && duelFxFace(0) == EXPR_ATTACK);
    // the bot is hit by 4: hurt face now, its band waits for the volley
    duelFxHit(1, 4);
    CHECK(duelFxFace(1) == EXPR_HURT);
    CHECK(duelFxBandKind(1) == CUTIN_NONE && duelFxHurtPending(1));
    float t = 0.0f;
    int maxVolley = 0;
    while (t < 2.0f && duelFxBandKind(1) != CUTIN_HURT) {
        duelFxFrame(gs, 1.0f / 60.0f);
        t += 1.0f / 60.0f;
        if (duelFxProjectiles() > maxVolley) maxVolley = duelFxProjectiles();
    }
    CHECK(duelFxBandKind(1) == CUTIN_HURT);
    // the first piece leaves at 350 ms and flies 450 ms
    CHECK(t > CUTIN_VOLLEY_START + CUTIN_VOLLEY_FLIGHT - 0.05f && t < CUTIN_VOLLEY_START + CUTIN_VOLLEY_FLIGHT + 0.05f);
    CHECK(maxVolley >= 4 && maxVolley <= CUTIN_VOLLEY_COUNT);
    // a second 4-line attack while the band is up restarts the hold, no new wipe
    duelFxSent(0, 4);
    CHECK(duelFxBandKind(0) == CUTIN_ATTACK && duelFxBandTime(0) >= 0.3f - 1e-4f);
    // everything closes; the faces fall back to neutral
    for (int i = 0; i < 60 * 5; i++) duelFxFrame(gs, 1.0f / 60.0f);
    CHECK(duelFxBandKind(0) == CUTIN_NONE && duelFxBandKind(1) == CUTIN_NONE && duelFxProjectiles() == 0);
    CHECK(duelFxFace(0) == EXPR_NEUTRAL && duelFxFace(1) == EXPR_NEUTRAL);
    // a spell and a perfect clear (read from the counters) fire the attack band
    gs->spellCasts++;
    duelFxFrame(gs, 0.0f);
    CHECK(duelFxBandKind(0) == CUTIN_ATTACK);
    for (int i = 0; i < 60 * 3; i++) duelFxFrame(gs, 1.0f / 60.0f);
    gs->botState->perfectClears++;
    duelFxFrame(gs, 0.0f);
    CHECK(duelFxBandKind(1) == CUTIN_ATTACK);
    for (int i = 0; i < 60 * 3; i++) duelFxFrame(gs, 1.0f / 60.0f);
    // a big hit with no volley on its way: the hurt band starts at once
    duelFxHit(0, 5);
    CHECK(duelFxBandKind(0) == CUTIN_HURT && !duelFxHurtPending(0));
    for (int i = 0; i < 60 * 3; i++) duelFxFrame(gs, 1.0f / 60.0f);
    // the setting off: faces only
    gs->settings->CutinsEnabled = 0;
    duelFxFrame(gs, 0.0f);
    duelFxSent(0, 8);
    duelFxHit(1, 8);
    CHECK(duelFxBandKind(0) == CUTIN_NONE && duelFxBandKind(1) == CUTIN_NONE && !duelFxHurtPending(1));
    CHECK(duelFxFace(0) == EXPR_ATTACK && duelFxFace(1) == EXPR_HURT);
    gs->settings->CutinsEnabled = 1;
    // characters without cut-in assets: faces only
    int bareIds[] = { CHARACTER_JIAWEI, CHARACTER_BLANK };
    for (int k = 0; k < 2; k++) {
        gs->characterId = bareIds[k];
        gs->botState->characterId = bareIds[k];
        for (int i = 0; i < 60 * 3; i++) duelFxFrame(gs, 1.0f / 60.0f);
        duelFxSent(0, 8);
        duelFxHit(1, 8);
        gs->spellCasts++;
        duelFxFrame(gs, 0.0f);
        CHECK(duelFxBandKind(0) == CUTIN_NONE && duelFxBandKind(1) == CUTIN_NONE);
        CHECK(!duelFxHurtPending(1) && duelFxProjectiles() == 0);
    }
    // Lisa against Jiawei: her attack band fires, his hurt band does not
    gs->characterId = CHARACTER_LISA;
    gs->botState->characterId = CHARACTER_JIAWEI;
    for (int i = 0; i < 60 * 3; i++) duelFxFrame(gs, 1.0f / 60.0f);
    duelFxSent(0, 4);
    duelFxHit(1, 4);
    CHECK(duelFxBandKind(0) == CUTIN_ATTACK && !duelFxHurtPending(1));
    for (int i = 0; i < 60 * 2; i++) duelFxFrame(gs, 1.0f / 60.0f);
    CHECK(duelFxBandKind(1) == CUTIN_NONE);
    // results: KO and WIN stick
    gs->botState->dead = true;
    duelFxFrame(gs, 0.0f);
    CHECK(duelFxFace(0) == EXPR_WIN && duelFxFace(1) == EXPR_KO);
    // solo: no opponent, so no cut-ins (the portrait still reacts)
    duelFxReset();
    stopVsAiGame(gs);
    resetGame(gs);
    gs->menuState->whichMenu = gamingMenu;
    gs->characterId = CHARACTER_LISA;
    duelFxFrame(gs, 0.0f);
    duelFxSent(0, 4);
    CHECK(duelFxBandKind(0) == CUTIN_NONE && duelFxFace(0) == EXPR_ATTACK);
    duelFxReset();
    freeGameState(gs);
}
static bool rectsOverlap(Rectangle a, Rectangle b) {
    return a.x < b.x + b.width && b.x < a.x + a.width && a.y < b.y + b.height && b.y < a.y + a.height;
}
static bool shapeInside(const Vector2 *c, Rectangle r) {
    for (int k = 0; k < 4; k++)
        if (c[k].x < r.x - 0.01f || c[k].x > r.x + r.width + 0.01f || c[k].y < r.y - 0.01f || c[k].y > r.y + r.height + 0.01f)
            return false;
    return true;
}
// Every band shape, portrait and volley path on this screen stays clear of
// both wells (buffer rows included), the stats, the callouts and the meters.
static int checkDuelLayout(GameState *gs, const char *label) {
    int valid = 0;
    const Settings *s = gs->settings;
    DuelGeom g[2];
    for (int side = 0; side < 2; side++) duelGeom(gs, side, &g[side]);
    for (int side = 0; side < 2; side++) {
        if (!g[side].valid) continue;
        valid++;
        Rectangle slot = g[side].slot;
        bool ok = true;
        // on screen
        ok &= slot.x >= 0 && slot.y >= 0 && slot.x + slot.width <= s->ScreenWidth + 0.01f &&
              slot.y + slot.height <= s->ScreenHeight + 0.01f;
        for (int o = 0; o < 2; o++) {
            if (g[o].board.width <= 0) continue;  // solo: no second board
            Rectangle board = g[o].board;
            ok &= !rectsOverlap(slot, board);
            ok &= !rectsOverlap(slot, g[o].well);
            Rectangle meters = { board.x - METER_COLUMN_W, board.y, METER_COLUMN_W, board.height };
            ok &= !rectsOverlap(slot, meters);
            ok &= !rectsOverlap(slot, statsPanelRect(board.x, s));
            ok &= !rectsOverlap(slot, calloutRect(board.x, s));
        }
        ok &= !rectsOverlap(g[side].portrait, g[side].board);
        ok &= g[side].portrait.x >= slot.x - 0.01f && g[side].portrait.y >= slot.y - 0.01f &&
              g[side].portrait.x + g[side].portrait.width <= slot.x + slot.width + 0.01f &&
              g[side].portrait.y + g[side].portrait.height <= slot.y + slot.height + 0.01f;
        // the band at every opening stays inside the slot
        for (float open = 0.0f; open <= 1.0f; open += 0.125f) {
            Vector2 c[4];
            cutinBandShape(slot, g[side].outerLeft, open, c);
            ok &= shapeInside(c, slot);
        }
        // the player's previews and hold are not covered either
        if (gs->previewCol != NULL) ok &= !rectsOverlap(slot, previewPanelRect(gs->previewCol));
        if (gs->botState != NULL && gs->botState->previewCol != NULL)
            ok &= !rectsOverlap(slot, previewPanelRect(gs->botState->previewCol));
        if (!ok)
            printf("[duel %s side %d] slot %.0f,%.0f %.0fx%.0f\n", label, side, slot.x, slot.y, slot.width, slot.height);
        CHECK(ok);
    }
    // the results figure: under the stats, beside the board
    Rectangle fig = resultsFigureBox(gs);
    if (fig.height > 0) {
        CHECK(!rectsOverlap(fig, g[0].board));
        CHECK(!rectsOverlap(fig, statsPanelRect(g[0].board.x, s)));
    }
    return valid;
}
void test_cutin_band_never_covers_a_well(void) {
    GameState *gs = createGameState();
    Settings *s = gs->settings;
    int checked = 0;
    for (int r = 0; r < RESOLUTION_COUNT; r++) {
        // the fitted block size, plus the smallest common one (14)
        for (int pass = 0; pass < 2; pass++) {
            setDefaultSettings(s);
            applyResolution(s, r);
            if (pass == 1) s->BlockSize = 14;
            char label[48];
            snprintf(label, sizeof(label), "%dx%d bs%d", s->ScreenWidth, s->ScreenHeight, s->BlockSize);
            rebuildBoardLayouts(gs);
            // vs bot
            startVsAiGame(gs);
            gs->menuState->whichMenu = gamingMenu;
            int v = checkDuelLayout(gs, label);
            CHECK(v == 2 || (r == 0 && v >= 1));
            if (r == 1 && pass == 0) CHECK(v == 2);  // the web canvas always has both
            checked += v;
            stopVsAiGame(gs);
            // online
            gs->menuState->whichMenu = multiplayerMenu;
            checked += checkDuelLayout(gs, label);
            // solo: the player's column only
            gs->menuState->whichMenu = gamingMenu;
            DuelGeom g1;
            CHECK(!duelGeom(gs, 1, &g1));
            checked += checkDuelLayout(gs, label);
        }
    }
    CHECK(checked >= 20);
    // the band's slant: "/" on both sides, the bottom short on the outer-left one
    Rectangle band = { 0, 600, 340, 200 };
    Vector2 c[4];
    cutinBandShape(band, true, 1.0f, c);
    CHECK(c[1].x == 340.0f && c[2].x < c[1].x && c[0].x == 0.0f && c[3].x == 0.0f);
    cutinBandShape(band, false, 1.0f, c);
    CHECK(c[0].x > 0.0f && c[3].x == 0.0f && c[1].x == 340.0f && c[2].x == 340.0f);
    cutinBandShape(band, true, 0.0f, c);
    CHECK(c[1].x == 0.0f && c[2].x == 0.0f);
    // the volley: a shallow arc from the book to the other band
    Vector2 pts[32];
    int n = volleyPath((Vector2){ 300, 700 }, (Vector2){ 960, 720 }, pts, 32);
    CHECK(n == 32);
    CHECK(pts[0].x == 300 && pts[0].y == 700 && pts[n - 1].x == 960 && pts[n - 1].y == 720);
    float top = 1e9f;
    for (int i = 0; i < n; i++) top = fminf(top, pts[i].y);
    CHECK(top < 700 && top > 700 - 120);  // shallow
    CHECK(volleyPath(pts[0], pts[1], pts, 1) == 0);
    freeGameState(gs);
}
void test_cutins_setting_round_trip(void) {
    Settings *s = createSettingsStruct();
    setDefaultSettings(s);
    CHECK(s->CutinsEnabled == 1);
    s->CutinsEnabled = 0;
    saveSettings(s, "/tmp/tetorisu_test_cutins.txt");
    Settings *t = createSettingsStruct();
    loadSettings(t, "/tmp/tetorisu_test_cutins.txt");
    CHECK(t->CutinsEnabled == 0);
    freeSettings(t);
    freeSettings(s);
    remove("/tmp/tetorisu_test_cutins.txt");
}
void test_char_card_art_layout(void) {
    CharacterDef lisa;
    getPredefinedCharacter(CHARACTER_LISA, &lisa);
    for (int count = 2; count <= 3; count++) {
        for (int i = 0; i < count; i++) {
            Rectangle r = charCardRect(i, count);
            CHECK(charCardOverflow(&lisa, r) == 0);
            if (!charCardHasArt(&lisa, r)) continue;
            Rectangle fig = charCardFigureBox(r);
            // inside the card, standing above the passive section
            CHECK(fig.x >= r.x && fig.x + fig.width <= r.x + r.width);
            CHECK(fig.y >= r.y && fig.y + fig.height <= r.y + r.height);
            Rectangle d = charArtFullDest(CHARACTER_LISA, fig);
            CHECK(d.width > 0);
        }
    }
    CharacterDef jiawei;
    getPredefinedCharacter(CHARACTER_JIAWEI, &jiawei);
    CHECK(!charCardHasArt(&jiawei, charCardRect(0, 3)));
}
