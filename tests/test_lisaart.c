// W-290..296: character art, the cut-in bands and their volley, the
// character wells, and the clear sounds.
#include "test.h"
#include "view/charArt.h"
#include "view/duelFx.h"
#include "view/charSelect.h"
#include "view/stats.h"
#include "view/meters.h"
#include "view/preview.h"
#include "view/menu.h"
#include "model/bot.h"
#include "model/board.h"
#include "view/block.h"
#include "view/theme.h"
#include "view/backgrounds.h"
#include "model/tetorisuLogic.h"
#include "model/minos.h"
#include "model/lineSends.h"
#include "model/surge.h"
#include "model/finale.h"
#include "net/network.h"
#include "shared/audio.h"
#include "shared/characters.h"
#include "shared/definitions.h"
#include "shared/settings.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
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
    int bare[] = { 0, CHARACTER_BLANK, -1, CHAR_ART_MAX_ID + 3 };
    for (int i = 0; i < (int)(sizeof(bare) / sizeof(bare[0])); i++) {
        CHECK(charArtInfo(bare[i]) == NULL);
        CHECK(!charArtHasSprites(bare[i]));
        CHECK(!charArtHasCutins(bare[i]));
    }
    // the full-body sheet is a 3 x 2 grid: neutral attack hurt / danger ko win
    const CharArtSheet *sh = &a->full;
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
    CHECK(charArtFrameRect(sh, EXPR_WIN).x == 2 * sh->frameW);
    CHECK(charArtFrameRect(sh, EXPR_KO).y == sh->frameH);
    CHECK(charArtFrameRect(sh, EXPR_COUNT).width == 0);
    // GPU memory: the in-game sheet is pre-shrunk (1152 px a side)
    CHECK(sh->frameW <= 384);
    CHECK(sh->top >= 0 && sh->feet > sh->top && sh->feet <= sh->frameH);
    // every file the manifest names exists; no unused bust sheet ships
    const char *files[] = { a->cutinAttack, a->cutinHurt, a->projectile, a->trail, a->impact, a->sparkle };
    for (int i = 0; i < 6; i++) {
        snprintf(path, sizeof(path), "%s/%s", a->dir, files[i]);
        CHECK(pngSize(path, &w, &h) && w > 0 && h > 0 && w <= 512 && h <= 512);
    }
    snprintf(path, sizeof(path), "%s/bust.png", a->dir);
    CHECK(!pngSize(path, &w, &h));
    CHECK(a->launch.x > 0.5f && a->launch.x < 1.0f);
    CHECK(a->hasBandColors);
    // headless: no textures, and drawing is a safe no-op
    CHECK(charArtTextures(CHARACTER_LISA) == NULL);
    Rectangle box = { 100, 100, 300, 420 };
    Rectangle d = charArtFullDest(CHARACTER_LISA, box);
    // the figure stands on the box's bottom edge, hat tip to feet = the box's height
    float scale = d.height / a->full.frameH;
    CHECK(fabsf(d.y + a->full.feet * scale - (box.y + box.height)) < 0.5f);
    CHECK(fabsf((a->full.feet - a->full.top) * scale - box.height) < 0.5f);
    CHECK(fabsf(d.x + d.width / 2 - (box.x + box.width / 2)) < 0.5f);
    charArtDrawFull(CHARACTER_LISA, EXPR_WIN, box, WHITE);
    CHECK(charArtFullDest(CHARACTER_BLANK, box).width == 0);
}
void test_char_art_parse(void) {
    CharArtInfo info;
    const char *ok = "# comment\nfull=f.png\r\nfull_frame=10 20\nfull_cols=3\nfull_top=2\nfull_feet=18\n"
                     "cutin_attack=a.png\ncutin_hurt=h.png\n"
                     "cutin_launch=0.8 0.5\nband_top=5C3A96\nband_bottom=281A48\nunknown=1\n";
    CHECK(charArtParse(ok, &info));
    CHECK(strcmp(info.full.file, "f.png") == 0);
    CHECK(info.full.frameW == 10 && info.full.frameH == 20 && info.full.cols == 3);
    CHECK(info.full.top == 2 && info.full.feet == 18);
    CHECK(fabsf(info.launch.x - 0.8f) < 1e-5f);
    CHECK(info.hasBandColors && info.bandTop.r == 0x5C && info.bandBottom.b == 0x48);
    CHECK(info.projectile[0] == '\0');  // no projectile: no cut-ins for it
    // a bad feet line falls back to the whole frame
    CHECK(charArtParse("full=f.png\nfull_frame=10 20\nfull_cols=3\nfull_feet=40\n", &info));
    CHECK(info.full.top == 0 && info.full.feet == 20);
    // the sheet missing or malformed: no art
    CHECK(!charArtParse("full_frame=10 20\nfull_cols=3\n", &info));
    CHECK(!charArtParse("full=f.png\nfull_frame=0 20\nfull_cols=3\n", &info));
    CHECK(!charArtParse("", &info));
}
// A clear's attack event, as clearLines records it.
static void attackEvent(GameState *gs, int raw, int sent) {
    gs->attackSeq++;
    gs->lastAttackRaw = raw;
    gs->lastAttackSent = sent;
}
static void runFrames(GameState *gs, float seconds) {
    for (float t = 0.0f; t < seconds; t += 1.0f / 60.0f) duelFxFrame(gs, 1.0f / 60.0f);
}
void test_cutin_triggers(void) {
    // ATTACK: 4+ lines before cancelling; HURT: 4+ received
    CHECK(!cutinAttackTriggered(CHARACTER_LISA, 3));
    CHECK(cutinAttackTriggered(CHARACTER_LISA, 4));
    CHECK(cutinAttackTriggered(CHARACTER_LISA, 10));
    CHECK(!cutinHurtTriggered(CHARACTER_LISA, 3));
    CHECK(cutinHurtTriggered(CHARACTER_LISA, 4));
    // a perfect clear always qualifies: even a single sends 4+
    CHECK(attackLines(1, SPIN_NONE, true, 1, 1.0) >= CUTIN_ATTACK_LINES);
    CHECK(attackLines(3, SPIN_NONE, false, 1, 1.0) < CUTIN_ATTACK_LINES);  // a plain triple does not
    // no cut-in assets: never
    int bare[] = { 0, CHARACTER_BLANK };
    for (int i = 0; i < (int)(sizeof(bare) / sizeof(bare[0])); i++) {
        CHECK(!cutinAttackTriggered(bare[i], 10));
        CHECK(!cutinHurtTriggered(bare[i], 10));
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
    duelFxPollAttacks(gs);  // the first poll only reads the counters
    CHECK(duelFxCharacter(0) == CHARACTER_LISA && duelFxCharacter(1) == CHARACTER_LISA);
    CHECK(duelFxBandKind(0) == CUTIN_NONE && duelFxFace(0) == EXPR_NEUTRAL);
    // 3 raw lines: nothing
    attackEvent(gs, 3, 3);
    duelFxPollAttacks(gs);
    CHECK(duelFxBandKind(0) == CUTIN_NONE);
    // 4 raw: the attack band; its volley flies to the bot, which waits to be hit
    attackEvent(gs, 4, 4);
    duelFxPollAttacks(gs);
    duelFxHit(1, 4);
    CHECK(duelFxBandKind(0) == CUTIN_ATTACK && duelFxVolleyTarget(0) == 1);
    CHECK(duelFxBandKind(1) == CUTIN_NONE && duelFxHurtPending(1));
    float t = 0.0f;
    int maxVolley = 0;
    float hurtAt = -1.0f, lastLand = -1.0f;
    bool closedEarly = false;
    while (t < 1.4f) {
        duelFxFrame(gs, 1.0f / 120.0f);
        t += 1.0f / 120.0f;
        int n = duelFxProjectiles();
        if (n > maxVolley) maxVolley = n;
        if (hurtAt < 0 && duelFxBandKind(1) == CUTIN_HURT) hurtAt = t;
        if (n > 0) lastLand = t;
        // the attack band holds to 1.10 s (CUTIN_SPEC), gone by 1.28 s
        if (t < CUTIN_ATTACK_CLOSE && duelFxBandKind(0) != CUTIN_ATTACK) closedEarly = true;
    }
    CHECK(!closedEarly);
    CHECK(duelFxBandKind(0) == CUTIN_NONE);
    // the hurt band waits for the first piece: 350 ms + a 360 ms flight
    CHECK(fabsf(hurtAt - (CUTIN_VOLLEY_START + CUTIN_VOLLEY_FLIGHT)) < 0.03f);
    // the last piece lands at 950 ms
    CHECK(fabsf(lastLand - 0.95f) < 0.03f);
    CHECK(maxVolley >= 4 && maxVolley <= CUTIN_VOLLEY_COUNT);
    runFrames(gs, 2.0f);
    CHECK(duelFxImpacts() == 0 && duelFxProjectiles() == 0);
    // a repeat while the band is up restarts the hold, no new wipe
    attackEvent(gs, 6, 6);
    duelFxPollAttacks(gs);
    runFrames(gs, 0.5f);
    attackEvent(gs, 4, 4);
    duelFxPollAttacks(gs);
    CHECK(duelFxBandKind(0) == CUTIN_ATTACK && fabsf(duelFxBandTime(0) - 0.30f) < 1e-4f);
    runFrames(gs, 2.0f);
    // blocked: 4+ raw, everything cancelled: the band plays, the volley lands
    // on the player's own lantern, and the bot gets no hurt band
    attackEvent(gs, 5, 0);
    duelFxPollAttacks(gs);
    CHECK(duelFxBandKind(0) == CUTIN_ATTACK && duelFxVolleyTarget(0) == 0);
    bool sawImpact = false;
    for (int i = 0; i < 120; i++) {
        duelFxFrame(gs, 1.0f / 60.0f);
        if (duelFxImpacts() > 0) sawImpact = true;
    }
    CHECK(sawImpact);
    CHECK(duelFxBandKind(1) == CUTIN_NONE);
    runFrames(gs, 2.0f);
    // the bot's clear, polled the same way
    attackEvent(gs->botState, 8, 8);
    duelFxPollAttacks(gs);
    CHECK(duelFxBandKind(1) == CUTIN_ATTACK && duelFxVolleyTarget(1) == 0);
    runFrames(gs, 2.0f);
    // a big hit with no volley on its way: the hurt band starts at once; 3 lines: none
    duelFxHit(0, 3);
    CHECK(duelFxBandKind(0) == CUTIN_NONE);
    duelFxHit(0, 5);
    CHECK(duelFxBandKind(0) == CUTIN_HURT && !duelFxHurtPending(0));
    runFrames(gs, 2.0f);
    // the setting off: nothing
    gs->settings->CutinsEnabled = 0;
    duelFxFrame(gs, 0.0f);
    attackEvent(gs, 8, 8);
    duelFxPollAttacks(gs);
    duelFxHit(1, 8);
    CHECK(duelFxBandKind(0) == CUTIN_NONE && duelFxBandKind(1) == CUTIN_NONE && !duelFxHurtPending(1));
    gs->settings->CutinsEnabled = 1;
    // characters without cut-in assets: nothing
    int bareIds[] = { 0, CHARACTER_BLANK };
    for (int k = 0; k < 2; k++) {
        gs->characterId = bareIds[k];
        gs->botState->characterId = bareIds[k];
        runFrames(gs, 0.1f);
        attackEvent(gs, 8, 8);
        duelFxPollAttacks(gs);
        duelFxHit(1, 8);
        CHECK(duelFxBandKind(0) == CUTIN_NONE && duelFxBandKind(1) == CUTIN_NONE);
        CHECK(!duelFxHurtPending(1) && duelFxProjectiles() == 0);
    }
    // Lisa against Blank: her attack band fires, Blank (no art) has no hurt band
    gs->characterId = CHARACTER_LISA;
    gs->botState->characterId = CHARACTER_BLANK;
    runFrames(gs, 0.1f);
    attackEvent(gs, 4, 4);
    duelFxPollAttacks(gs);
    duelFxHit(1, 4);
    CHECK(duelFxBandKind(0) == CUTIN_ATTACK && !duelFxHurtPending(1));
    runFrames(gs, 2.0f);
    CHECK(duelFxBandKind(1) == CUTIN_NONE);
    // results: KO and WIN stick
    gs->botState->dead = true;
    duelFxFrame(gs, 0.0f);
    CHECK(duelFxFace(0) == EXPR_WIN && duelFxFace(1) == EXPR_KO);
    // solo: no opponent, so no cut-ins
    duelFxReset();
    stopVsAiGame(gs);
    resetGame(gs);
    gs->menuState->whichMenu = gamingMenu;
    gs->characterId = CHARACTER_LISA;
    duelFxFrame(gs, 0.0f);
    duelFxPollAttacks(gs);
    attackEvent(gs, 8, 8);
    duelFxPollAttacks(gs);
    CHECK(duelFxBandKind(0) == CUTIN_NONE);
    duelFxReset();
    freeGameState(gs);
}
// A real clear records its attack before and after cancelling.
void test_clear_records_raw_and_sent_attack(void) {
    GameState *gs = createGameState();
    resetGame(gs);
    Board *b = gs->boards->leftBoard;
    int h = b->yBlocks;
    for (int y = h - 4; y < h; y++)
        for (int x = 0; x < b->xBlocks; x++) getBlock(b, x, y)->occupied = true;
    getBlock(b, 0, h - 5)->occupied = true;  // not a perfect clear
    gs->piecesPlaced = 1;
    gs->pendingSpinType = -1;
    gs->linesToRecieve = 10;  // more than the tetorisu sends: all of it cancels
    int seq = gs->attackSeq;
    int before = sfxRequestCount(SFX_TETORISU), lineBefore = sfxRequestCount(SFX_LINE);
    clearLines(gs);
    CHECK(gs->attackSeq == seq + 1);
    CHECK(gs->lastAttackRaw == attackLines(4, SPIN_NONE, false, 1, gs->damageMultiplier));
    CHECK(gs->lastAttackRaw >= CUTIN_ATTACK_LINES);
    CHECK(gs->lastAttackSent == 0);  // blocked
    // one clear sound, not stacked on the line clear's
    CHECK(sfxRequestCount(SFX_TETORISU) == before + 1);
    CHECK(sfxRequestCount(SFX_LINE) == lineBefore);
    freeGameState(gs);
}
// A real clear of `rows` full rows (one stray cell above, so never a PC).
static int clearRows(GameState *gs, int rows) {
    Board *b = gs->boards->leftBoard;
    int h = b->yBlocks;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < b->xBlocks; x++) {
            getBlock(b, x, y)->occupied = false;
            getBlock(b, x, y)->color = THEME_PIECE_I;   // no garbage cells: no garbage-clear halving
        }
    for (int y = h - rows; y < h; y++)
        for (int x = 0; x < b->xBlocks; x++) getBlock(b, x, y)->occupied = true;
    getBlock(b, 0, h - rows - 1)->occupied = true;
    gs->piecesPlaced = 1;
    gs->pendingSpinType = -1;
    gs->linesToRecieve = 0;
    int before = gs->linesSent;
    clearLines(gs);
    return gs->linesSent - before;
}
// A tetorisu that keeps the queue (clearRows empties it): its attack cancels.
static void clearRows4Keep(GameState *gs) {
    Board *b = gs->boards->leftBoard;
    int h = b->yBlocks;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < b->xBlocks; x++) {
            getBlock(b, x, y)->occupied = false;
            getBlock(b, x, y)->color = THEME_PIECE_I;   // no garbage cells: no garbage-clear halving
        }
    for (int y = h - 4; y < h; y++)
        for (int x = 0; x < b->xBlocks; x++) getBlock(b, x, y)->occupied = true;
    getBlock(b, 0, h - 5)->occupied = true;
    gs->piecesPlaced = 1;
    gs->pendingSpinType = -1;
    clearLines(gs);
}
// W-295: an attack cut-in's volley replaces that clear's comet; smaller clears
// keep the comet and get no band. Both sides, vs bot; online's remote side
// goes through duelFxAttack's result the same way.
void test_cutin_volley_replaces_comet(void) {
    GameState *gs = createGameState();
    resetGame(gs);
    startVsAiGame(gs);
    gs->menuState->whichMenu = gamingMenu;
    gs->countdown = 0;
    gs->characterId = CHARACTER_LISA;
    gs->botState->characterId = CHARACTER_LISA;
    gs->settings->CutinsEnabled = 1;
    GameState *bot = gs->botState;
    Board *pb = gs->boards->leftBoard, *bb = bot->boards->leftBoard;
    duelFxReset();
    clearComets();
    duelFxFrame(gs, 0.0f);
    duelFxPollAttacks(gs);
    // the player's tetorisu: a volley, no comet; the bot's hurt band waits for it
    int d = clearRows(gs, 4);
    int carried = duelFxPollAttacks(gs);
    CHECK(d >= CUTIN_ATTACK_LINES);
    CHECK(carried == 1);
    duelFxSend(0, d, carried & 1, pb, bb, d, gs->characterId, gs->settings);
    CHECK(activeCometCount() == 0);
    CHECK(duelFxBandKind(0) == CUTIN_ATTACK && duelFxVolleyTarget(0) == 1);
    // W-390: sent is only queued: no hurt band yet
    CHECK(duelFxBandKind(1) == CUTIN_NONE && !duelFxHurtPending(1));
    // it lands at once (a drained timer): the hurt band waits for the volley
    garbageAdd(bot, d);
    recieveLines(bot);
    duelFxFrame(gs, 0.0f);
    CHECK(duelFxBandKind(1) == CUTIN_NONE && duelFxHurtPending(1));
    int maxVolley = 0;
    float hurtAt = -1.0f;
    for (float t = 0.0f; t < 1.4f; t += 1.0f / 120.0f) {
        duelFxFrame(gs, 1.0f / 120.0f);
        if (duelFxProjectiles() > maxVolley) maxVolley = duelFxProjectiles();
        if (hurtAt < 0 && duelFxBandKind(1) == CUTIN_HURT) hurtAt = t;
    }
    CHECK(maxVolley > 0);
    CHECK(activeCometCount() == 0);
    // the hurt band on the volley's first landing, not a comet's
    CHECK(fabsf(hurtAt - (CUTIN_VOLLEY_START + CUTIN_VOLLEY_FLIGHT)) < 0.03f);
    runFrames(gs, 2.0f);
    // the player's double: a comet, no band, no volley
    d = clearRows(gs, 2);
    carried = duelFxPollAttacks(gs);
    CHECK(d > 0 && d < CUTIN_ATTACK_LINES);
    CHECK(carried == 0);
    duelFxSend(0, d, carried & 1, pb, bb, d, gs->characterId, gs->settings);
    CHECK(activeCometCount() == 1);
    runFrames(gs, 0.6f);
    CHECK(duelFxBandKind(0) == CUTIN_NONE && duelFxBandKind(1) == CUTIN_NONE);
    CHECK(duelFxProjectiles() == 0 && !duelFxHurtPending(1));
    runFrames(gs, 2.0f);
    clearComets();
    // the bot's side the same way
    d = clearRows(bot, 4);
    carried = duelFxPollAttacks(gs);
    CHECK(carried == 2);
    duelFxSend(1, d, carried & 2, bb, pb, d, bot->characterId, gs->settings);
    CHECK(activeCometCount() == 0 && duelFxBandKind(1) == CUTIN_ATTACK && !duelFxHurtPending(0));
    runFrames(gs, 2.0f);
    d = clearRows(bot, 2);
    carried = duelFxPollAttacks(gs);
    CHECK(carried == 0);
    duelFxSend(1, d, carried & 2, bb, pb, d, bot->characterId, gs->settings);
    CHECK(activeCometCount() == 1 && duelFxBandKind(1) == CUTIN_NONE);
    runFrames(gs, 2.0f);
    clearComets();
    // online's remote side: its sent-lines delta decides through duelFxAttack
    CHECK(duelFxAttack(1, 4, 4));
    CHECK(!duelFxAttack(1, 2, 2));
    runFrames(gs, 2.0f);
    // cut-ins off: no band carries anything, every send keeps its comet
    gs->settings->CutinsEnabled = 0;
    duelFxFrame(gs, 0.0f);
    d = clearRows(gs, 4);
    carried = duelFxPollAttacks(gs);
    CHECK(carried == 0 && !duelFxAttack(1, 4, 4));
    duelFxSend(0, d, carried & 1, pb, bb, d, gs->characterId, gs->settings);
    CHECK(activeCometCount() == 1 && duelFxBandKind(0) == CUTIN_NONE);
    clearComets();
    duelFxReset();
    freeGameState(gs);
}
// W-390: the hurt band fires when garbage really lands on that side's board:
// never on sending or queueing, never for a fully cancelled attack or the
// finale's rising rows; 4+ rows landed after the defence divide. Both sides
// vs bot, and online from the peer's landing bytes (never its queue).
static void settleBands(GameState *gs) {
    runFrames(gs, 1.5f);
    duelFxReset();
    duelFxFrame(gs, 0.0f);
}
void test_hurt_cutin_fires_only_when_garbage_lands(void) {
    GameState *gs = createGameState();
    resetGame(gs);
    startVsAiGame(gs);
    gs->menuState->whichMenu = gamingMenu;
    gs->countdown = 0;
    gs->characterId = CHARACTER_LISA;
    gs->botState->characterId = CHARACTER_LISA;
    gs->settings->CutinsEnabled = 1;
    GameState *bot = gs->botState;
    gs->defenceMultiplier = bot->defenceMultiplier = 1.0f;
    duelFxReset();
    duelFxFrame(gs, 0.0f);   // the first poll only reads the counters
    CHECK(duelFxBandKind(0) == CUTIN_NONE && duelFxBandKind(1) == CUTIN_NONE);
    // queued, the timer still running: nothing, however long it waits
    garbageAdd(gs, 6);
    int serial = gs->garbageLandSerial;
    runFrames(gs, 0.5f);
    CHECK(duelFxBandKind(0) == CUTIN_NONE && !duelFxHurtPending(0));
    // it lands: the band, the frame it lands
    recieveLines(gs);
    CHECK(gs->garbageLandSerial == serial + 1 && gs->garbageLandLines == 6);
    duelFxFrame(gs, 0.0f);
    CHECK(duelFxBandKind(0) == CUTIN_HURT);
    CHECK(duelFxBandKind(1) == CUTIN_NONE);
    settleBands(gs);
    // 3 rows land: under the threshold
    garbageAdd(gs, 3);
    recieveLines(gs);
    duelFxFrame(gs, 0.0f);
    CHECK(gs->garbageLandLines == 3 && duelFxBandKind(0) == CUTIN_NONE);
    settleBands(gs);
    // fully cancelled: the queue never lands, so no band and no landing
    resetGame(gs);
    gs->countdown = 0;
    duelFxReset();
    duelFxFrame(gs, 0.0f);
    garbageAdd(gs, 4);
    serial = gs->garbageLandSerial;
    clearRows4Keep(gs);
    CHECK(gs->linesToRecieve == 0);
    recieveLines(gs);
    runFrames(gs, 0.2f);
    CHECK(gs->garbageLandSerial == serial && duelFxBandKind(0) == CUTIN_NONE);
    // partly cancelled: what is left lands, and counts as landed
    garbageAdd(gs, 9);
    clearRows4Keep(gs);
    CHECK(gs->linesToRecieve > 0 && gs->linesToRecieve < 9);
    int left = gs->linesToRecieve;
    recieveLines(gs);
    CHECK(gs->garbageLandLines == left);
    duelFxFrame(gs, 0.0f);
    CHECK(duelFxBandKind(0) == (left >= CUTIN_HURT_LINES ? CUTIN_HURT : CUTIN_NONE));
    settleBands(gs);
    resetGame(gs);
    gs->countdown = 0;
    duelFxReset();
    duelFxFrame(gs, 0.0f);
    // the defence divides what lands: 6 queued at x2 is 3 rows, no band
    gs->defenceMultiplier = 2.0f;
    garbageAdd(gs, 6);
    recieveLines(gs);
    duelFxFrame(gs, 0.0f);
    CHECK(gs->garbageLandLines == 3 && duelFxBandKind(0) == CUTIN_NONE);
    gs->defenceMultiplier = 1.0f;
    settleBands(gs);
    // the finale's rising rows, one at a time, never count
    serial = gs->garbageLandSerial;
    for (int i = 0; i < 6; i++) {
        finaleRiseRow(gs);
        duelFxFrame(gs, 1.0f / 60.0f);
    }
    CHECK(gs->garbageLandSerial == serial && duelFxBandKind(0) == CUTIN_NONE);
    resetGame(gs);
    gs->countdown = 0;
    duelFxReset();
    duelFxFrame(gs, 0.0f);
    // the bot's side the same way
    garbageAdd(bot, 5);
    runFrames(gs, 0.3f);
    CHECK(duelFxBandKind(1) == CUTIN_NONE);
    recieveLines(bot);
    duelFxFrame(gs, 0.0f);
    CHECK(duelFxBandKind(1) == CUTIN_HURT && duelFxBandKind(0) == CUTIN_NONE);
    settleBands(gs);
    stopVsAiGame(gs);
    // online: the peer's queue (its meter) never fires it; its landing bytes do
    gs->menuState->whichMenu = multiplayerMenu;
    gs->menuState->mpCharMenu->peerChar = CHARACTER_LISA;
    gs->countdown = 0;
    duelFxReset();
    StateUpdate st;
    memset(&st, 0, sizeof(st));
    GameState *peer = createGameState();
    peer->garbageLandSerial = 250;   // wraps mod 256 on the wire
    netEncodeLand(peer, &st);
    netDecodeLand(gs, &st, true);
    duelFxFrame(gs, 0.0f);   // reads it
    gs->remoteMeterKnown = true;
    gs->remoteIncoming = 12;
    runFrames(gs, 0.3f);
    CHECK(duelFxBandKind(1) == CUTIN_NONE && !duelFxHurtPending(1));
    for (int k = 0; k < 8; k++) {   // across the wrap
        garbageAdd(peer, k == 7 ? 8 : 2);
        recieveLines(peer);
        netEncodeLand(peer, &st);
        netDecodeLand(gs, &st, true);
        duelFxFrame(gs, 0.0f);
        CHECK(duelFxBandKind(1) == (k == 7 ? CUTIN_HURT : CUTIN_NONE));
    }
    CHECK(st.landLines == 8);
    settleBands(gs);
    // an older build sends no landing bytes: no hurt band for its side at all
    garbageAdd(peer, 8);
    recieveLines(peer);
    netEncodeLand(peer, &st);
    netDecodeLand(gs, &st, false);
    runFrames(gs, 0.3f);
    CHECK(!gs->remoteLandKnown && duelFxBandKind(1) == CUTIN_NONE);
    // and the bytes coming back resync without firing on the old landing
    netDecodeLand(gs, &st, true);
    duelFxFrame(gs, 0.0f);
    CHECK(duelFxBandKind(1) == CUTIN_NONE);
    duelFxReset();
    freeGameState(peer);
    freeGameState(gs);
}
void test_clear_sfx_per_clear_type(void) {
    CHECK(clearSfx(1, -1, 0) == SFX_LINE);
    CHECK(clearSfx(2, -1, 0) == SFX_LINE_DOUBLE);
    CHECK(clearSfx(3, -1, 0) == SFX_LINE_TRIPLE);
    CHECK(clearSfx(4, -1, 0) == SFX_TETORISU);
    CHECK(clearSfx(1, MinoT, 0) == SFX_TSPIN_SINGLE);
    CHECK(clearSfx(2, MinoT, 0) == SFX_TSPIN_DOUBLE);
    CHECK(clearSfx(3, MinoT, 0) == SFX_TSPIN_TRIPLE);
    CHECK(clearSfx(2, MinoT, 2) == SFX_TSPIN_DOUBLE);  // any full tier
    // T minis and the all-mini spins: the lighter spin clear
    CHECK(clearSfx(1, MinoT, 1) == SFX_TSPIN);
    CHECK(clearSfx(2, MinoT, 1) == SFX_TSPIN);
    int others[] = { MinoS, MinoZ, MinoL, MinoJ, MinoI };
    for (int i = 0; i < 5; i++) {
        CHECK(clearSfx(1, others[i], 0) == SFX_TSPIN);
        CHECK(clearSfx(2, others[i], 0) == SFX_TSPIN);
    }
    CHECK(clearSfx(4, MinoI, 0) == SFX_TETORISU);  // an I-spin quad is still a tetorisu
    // eight different sounds, eight different files (W-331: plain doubles
    // and triples have their own), plus the 4+ accent that layers on top
    int ids[] = { SFX_LINE, SFX_TETORISU, SFX_TSPIN, SFX_TSPIN_SINGLE, SFX_TSPIN_DOUBLE, SFX_TSPIN_TRIPLE,
                  SFX_LINE_DOUBLE, SFX_LINE_TRIPLE, SFX_BIG_ATTACK };
    for (int i = 0; i < 9; i++)
        for (int j = i + 1; j < 9; j++) CHECK(ids[i] != ids[j]);
    const char *files[] = { "line", "tetorisu", "tspin", "tspin_single", "tspin_double", "tspin_triple",
                            "line_double", "line_triple", "bigattack" };
    long sizes[9];
    for (int i = 0; i < 9; i++) {
        char path[64];
        snprintf(path, sizeof(path), "data/sounds/%s.wav", files[i]);
        FILE *f = fopen(path, "rb");
        CHECK(f != NULL);
        sizes[i] = -1;
        if (f != NULL) {
            fseek(f, 0, SEEK_END);
            sizes[i] = ftell(f);
            fclose(f);
        }
        CHECK(sizes[i] > 1000);
    }
    // no two files the same (same length is fine: compare the bytes then)
    for (int i = 0; i < 9; i++)
        for (int j = i + 1; j < 9; j++) {
            if (sizes[i] != sizes[j]) continue;
            char pa[64], pb[64];
            snprintf(pa, sizeof(pa), "data/sounds/%s.wav", files[i]);
            snprintf(pb, sizeof(pb), "data/sounds/%s.wav", files[j]);
            FILE *fa = fopen(pa, "rb"), *fb = fopen(pb, "rb");
            bool same = fa != NULL && fb != NULL;
            while (same) {
                int ca = fgetc(fa), cb = fgetc(fb);
                if (ca != cb) same = false;
                if (ca == EOF || cb == EOF) break;
            }
            if (fa) fclose(fa);
            if (fb) fclose(fb);
            CHECK(!same);
        }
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
// Every band shape on this screen stays clear of both wells (buffer rows
// included), the stats, the callouts and the meters.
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
        for (float open = 0.0f; open <= 1.0f; open += 0.125f) {
            Vector2 c[4];
            cutinBandShape(slot, g[side].outerLeft, open, c);
            ok &= shapeInside(c, slot);
        }
        if (gs->previewCol != NULL) ok &= !rectsOverlap(slot, previewPanelRect(gs->previewCol));
        if (gs->botState != NULL && gs->botState->previewCol != NULL)
            ok &= !rectsOverlap(slot, previewPanelRect(gs->botState->previewCol));
        if (!ok)
            printf("[duel %s side %d] slot %.0f,%.0f %.0fx%.0f\n", label, side, slot.x, slot.y, slot.width, slot.height);
        CHECK(ok);
    }
    Rectangle fig = resultsFigureBox(gs);
    if (fig.height > 0) {
        CHECK(!rectsOverlap(fig, g[0].board));
        CHECK(!rectsOverlap(fig, statsPanelRect(g[0].board.x, s)));
    }
    return valid;
}
static bool insideRect(Vector2 p, Rectangle r) {
    return p.x > r.x && p.x < r.x + r.width && p.y > r.y && p.y < r.y + r.height;
}
// Samples every volley this screen can fly (both ways, and blocked on either
// side) every 2 px: none may enter either board (its well or buffer rows).
static int checkVolleys(GameState *gs, const char *label) {
    DuelGeom g[2];
    for (int side = 0; side < 2; side++) duelGeom(gs, side, &g[side]);
    if (!g[0].valid) return 0;
    int flown = 0;
    float bs = (float)gs->settings->BlockSize;
    int rows = gs->boards->leftBoard->yBlocks;
    for (int from = 0; from < 2; from++) {
        if (!g[from].valid) continue;
        for (int to = 0; to < 2; to++) {
            if (!g[to].valid) continue;
            int fills[] = { 0, 1, 6, 12, rows };
            for (int f = 0; f < 5; f++) {
                Vector2 book = { g[from].slot.x + g[from].slot.width * (g[from].outerLeft ? 0.75f : 0.85f),
                                 g[from].slot.y + g[from].slot.height * 0.55f };
                Vector2 land = garbageMeterImpact(g[to].meter, fills[f], bs);
                float size = 30.0f;
                float cruise = volleyCruiseY(&g[from], g[1 - from].valid ? &g[1 - from] : NULL);
                Vector2 pts[64];
                int n = volleyPath(&g[from], &g[to], book, land, cruise, pts, 64);
                bool ok = n >= 2 && fabsf(pts[0].x - book.x) < 0.5f && fabsf(pts[n - 1].y - land.y) < 0.5f &&
                          fabsf(pts[n - 1].x - land.x) < 0.5f;
                bool high = false;
                for (int i = 0; i + 1 < n && ok; i++) {
                    float len = sqrtf((pts[i + 1].x - pts[i].x) * (pts[i + 1].x - pts[i].x) +
                                      (pts[i + 1].y - pts[i].y) * (pts[i + 1].y - pts[i].y));
                    int steps = 1 + (int)(len / 2.0f);
                    for (int k = 0; k <= steps; k++) {
                        float u = (float)k / steps;
                        Vector2 p = { pts[i].x + (pts[i + 1].x - pts[i].x) * u, pts[i].y + (pts[i + 1].y - pts[i].y) * u };
                        for (int b = 0; b < 2; b++) {
                            if (g[b].board.width <= 0) continue;
                            if (insideRect(p, g[b].well) || insideRect(p, g[b].board)) ok = false;
                        }
                        if (p.y <= cruise + 0.5f) high = true;
                    }
                }
                // over the top when it crosses sides; a short hop when blocked
                ok &= from == to ? !high : high;
                ok &= cruise >= 0.0f && cruise < g[0].board.y;
                // the shrunk cruising piece clears the hold and next tops (3 px above the boards)
                float half = size * volleyPieceScale(cruise, cruise, size) / 2.0f;
                for (int b = 0; b < 2; b++)
                    if (g[b].board.width > 0) ok &= cruise + half <= g[b].board.y - 3.0f;
                if (!ok)
                    printf("[volley %s %d->%d fill %d] enters a board (or misses its ends)\n", label, from, to, fills[f]);
                CHECK(ok);
                flown++;
            }
        }
    }
    return flown;
}
void test_cutin_band_and_volley_never_cover_a_well(void) {
    GameState *gs = createGameState();
    Settings *s = gs->settings;
    int checked = 0, flown = 0;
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
            flown += checkVolleys(gs, label);
            stopVsAiGame(gs);
            // online
            gs->menuState->whichMenu = multiplayerMenu;
            checked += checkDuelLayout(gs, label);
            flown += checkVolleys(gs, label);
            // solo: the player's column only
            gs->menuState->whichMenu = gamingMenu;
            DuelGeom g1;
            CHECK(!duelGeom(gs, 1, &g1));
            checked += checkDuelLayout(gs, label);
        }
    }
    CHECK(checked >= 20);
    CHECK(flown >= 100);
    // the band's slant: "/" on both sides, the bottom short on the outer-left one
    Rectangle band = { 0, 600, 340, 200 };
    Vector2 c[4];
    cutinBandShape(band, true, 1.0f, c);
    CHECK(c[1].x == 340.0f && c[2].x < c[1].x && c[0].x == 0.0f && c[3].x == 0.0f);
    cutinBandShape(band, false, 1.0f, c);
    CHECK(c[0].x > 0.0f && c[3].x == 0.0f && c[1].x == 340.0f && c[2].x == 340.0f);
    cutinBandShape(band, true, 0.0f, c);
    CHECK(c[1].x == 0.0f && c[2].x == 0.0f);
    freeGameState(gs);
}
// The volley the runtime actually flies stays out of both wells too.
void test_runtime_volley_path(void) {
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
    duelFxPollAttacks(gs);
    for (int side = 0; side < 2; side++) {
        GameState *src = side == 0 ? gs : gs->botState;
        attackEvent(src, 4, 4);
        duelFxPollAttacks(gs);
        runFrames(gs, CUTIN_VOLLEY_START + 0.02f);
        Vector2 pts[64];
        int n = duelFxProjectilePath(pts, 64);
        CHECK(n >= 16);
        DuelGeom g[2];
        duelGeom(gs, 0, &g[0]);
        duelGeom(gs, 1, &g[1]);
        bool ok = true;
        for (int i = 0; i < n; i++)
            for (int b = 0; b < 2; b++) ok &= !insideRect(pts[i], g[b].board);
        CHECK(ok);
        // it ends on the other side's lantern
        Rectangle m = g[1 - side].meter;
        CHECK(n > 0 && fabsf(pts[n - 1].x - (m.x + m.width / 2)) < 0.5f);
        runFrames(gs, 2.0f);
    }
    duelFxReset();
    stopVsAiGame(gs);
    freeGameState(gs);
}
void test_cutins_setting_round_trip(void) {
    Settings *s = createSettingsStruct();
    setDefaultSettings(s);
    CHECK(s->CutinsEnabled == 1 && s->CharacterInBoard == 1);
    s->CutinsEnabled = 0;
    s->CharacterInBoard = 0;
    saveSettings(s, "/tmp/tetorisu_test_cutins.txt");
    Settings *t = createSettingsStruct();
    loadSettings(t, "/tmp/tetorisu_test_cutins.txt");
    CHECK(t->CutinsEnabled == 0 && t->CharacterInBoard == 0);
    freeSettings(t);
    freeSettings(s);
    remove("/tmp/tetorisu_test_cutins.txt");
}
void test_well_tint_and_watermark(void) {
    Settings *s = createSettingsStruct();
    setDefaultSettings(s);
    unsigned char a = (unsigned char)(WELL_TINT_ALPHA * 255.0f);
    // Lisa: a faint #B36BE6 wash and her watermark
    Color lisa = wellTint(s, CHARACTER_LISA);
    CHECK(lisa.r == 0xB3 && lisa.g == 0x6B && lisa.b == 0xE6);
    CHECK(lisa.a > 0 && abs((int)lisa.a - (int)a) <= 1 && lisa.a < 40);
    CHECK(wellHasWatermark(s, CHARACTER_LISA));
    // Jiawei: his jade wash and, with his art, his watermark
    Color jw = wellTint(s, CHARACTER_JIAWEI);
    CHECK(jw.r == 0x3F && jw.g == 0xC1 && jw.b == 0xB0 && jw.a == lisa.a);
    CHECK(wellHasWatermark(s, CHARACTER_JIAWEI));
    // None and Blank: the plain well
    int plain[] = { 0, CHARACTER_BLANK, -1, 99 };
    for (int i = 0; i < 4; i++) {
        CHECK(wellTint(s, plain[i]).a == 0);
        CHECK(!wellHasWatermark(s, plain[i]));
    }
    // the toggle turns both off for everyone
    s->CharacterInBoard = 0;
    CHECK(wellTint(s, CHARACTER_LISA).a == 0 && wellTint(s, CHARACTER_JIAWEI).a == 0);
    CHECK(!wellHasWatermark(s, CHARACTER_LISA));
    CHECK(wellTint(NULL, CHARACTER_LISA).a == 0);
    // headless drawing is safe
    s->CharacterInBoard = 1;
    drawWellCharacter((Rectangle){ 0, 0, 300, 600 }, CHARACTER_LISA, s);
    // a new board belongs to no one
    GameState *gs = createGameState();
    CHECK(gs->boards->leftBoard->character == 0 && gs->boards->rightBoard->character == 0);
    freeGameState(gs);
    freeSettings(s);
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
    CharacterDef jiawei, blank;
    getPredefinedCharacter(CHARACTER_JIAWEI, &jiawei);
    getPredefinedCharacter(CHARACTER_BLANK, &blank);
    CHECK(charCardHasArt(&jiawei, charCardRect(0, 3)));   // his art landed
    CHECK(!charCardHasArt(&blank, charCardRect(0, 3)));
}// The volley's lane under the lanterns: the bodies hang to ~y 83 at rest and
// the holds start at ~97, so a full-size piece cannot pass under them. Shrunk
// to VOLLEY_CRUISE_PX it clears every lantern body at rest and grazes at most
// the bottom few px of one at the far end of a swing.
void test_volley_lane_under_lanterns(void) {
    Settings *s = calloc(1, sizeof(Settings));
    for (int r = 0; r < RESOLUTION_COUNT; r++) {
        setDefaultSettings(s);
        applyResolution(s, r);
        int w = s->ScreenWidth, h = s->ScreenHeight;
        DuelGeom a = { 0 };
        a.board = (Rectangle){ 0, (float)s->StartY, 10, 10 };
        for (int k = 0; k < 2; k++) {
            float size = k == 0 ? 22.0f : 34.0f;
            float cruise = volleyCruiseY(&a, NULL);
            float top = cruise - size * volleyPieceScale(cruise, cruise, size) / 2.0f;
            CHECK(fabsf(size * volleyPieceScale(cruise, cruise, size) - VOLLEY_CRUISE_PX) < 0.01f);
            CHECK(fabsf(volleyPieceScale(cruise + 48.0f, cruise, size) - 1.0f) < 0.001f);
            float worstRest = 0.0f, worstSwing = 0.0f;
            FestivalLantern L[64];
            for (float t = 0.0f; t < 4.0f; t += 0.05f) {
                int n = festivalLanterns(w, h, t, NULL, 0, L, 64);
                for (int i = 0; i < n; i++) {
                    float bottom = L[i].center.y + L[i].ry;
                    if (bottom > worstSwing) worstSwing = bottom;
                }
            }
            worstRest = worstSwing - 5.4f;  // less the string's vertical sway
            if (r == 1 && k == 0)
                printf("[volley lane] cruise %.1f, piece top %.1f; lantern bottoms <= %.1f at rest, %.1f swinging\n",
                       cruise, top, worstRest, worstSwing);
            CHECK(top >= worstRest);
            CHECK(top >= worstSwing - 6.0f);
        }
    }
    free(s);
}
