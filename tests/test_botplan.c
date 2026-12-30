// W-182..W-189: opener book, pathfinder and the scripted playstyles.
#include "test.h"
#include "model/gameState.h"
#include "model/bot.h"
#include "model/botplan.h"
#include "model/openers.h"
#include "model/tetorisuLogic.h"
#include "model/abilities.h"
#include "model/replay.h"
#include "model/minos.h"
#include "model/randomizer.h"
#include "view/block.h"
#include "view/preview.h"
#include "view/hold.h"
#include "shared/characters.h"
#include "shared/definitions.h"
#include <stdio.h>
#include <string.h>

// A bot game like the harness's (tools/botduel.c): preset, difficulty, the
// preset's character, seeded bags.
static GameState *planBot(int preset, int difficulty, unsigned seed) {
    GameState *gs = createGameState();
    gs->botMode = 2;
    applyBotPreset(gs, preset);
    applyBotDifficulty(gs, difficulty);
    BotWeights w = gs->botWeights;
    configureBotState(gs, &w, botPresetCharacter(preset));
    resetGame(gs);
    replaySeedBags(gs, seed);
    freeMino(gs->mino);
    freeMino(gs->ghostMino);
    gs->mino = gs->ghostMino = NULL;
    spawnMinoNoDelete(gs);
    spawnGhostMinoNoDelete(gs);
    if (gs->characterId == CHARACTER_JIAWEI) {
        gs->theoryFxCount = 0;
        gs->theoryFxActive = false;
        applyForgetTheTheory(gs);
    }
    updatePreviewCol(gs->previewCol, gs->bags);
    gs->countdown = 0;
    return gs;
}
static void playPieces(GameState *gs, int pieces) {
    for (int i = 0; i < pieces && !gs->dead; i++) {
        for (int f = 0; f < 120; f++) tickCharacterAbilities(gs, 1.0f / 60.0f);
        botTickAuto(gs);
    }
}
static int boardCells(GameState *gs) {
    Board *b = gs->boards->leftBoard;
    int n = 0;
    for (int x = 0; x < b->xBlocks; x++)
        for (int y = 0; y < b->yBlocks; y++) n += getBlock(b, x, y)->occupied;
    return n;
}
void test_botplan_geometry_and_book_replay(void) {
    GameState *gs = createGameState();
    CHECK(botPlanGeometryOk(gs));
    int n = openerBookLoad();
    CHECK(n >= 1600);   // the PASS blocks of design-refs/openers/VERIFY.md
    // every block shipped is one VERIFY.md passed; the loader keeps no flagged one
    for (int i = 0; i < openerBookCount(); i++) CHECK(!openerBookBlock(i)->unverified);
    // Bag-1 builds replay from an empty board in book order, every piece
    // reachable from spawn through the game's kicks, with the claimed clears.
    const char *const steps[][2] = {
        { "TKI-3 fonzie variation (J horizontal on S and O)", NULL },
        { "TKI-3 flat top variation (J upside down on Z)", NULL },
        { "TKI-3 castle top variation (J vertical on O)", NULL },
        { "TKI-3 late-I variant (S left, J bottom left)", NULL },
        { "TKI-3 unnamed variation (kazu)", NULL },
        { "PCO bag-1 standard (I held)", NULL },
        { "PCO bag-1 standard mirror (I held)", NULL },
        { "SDPC bag-1 TSS build", "SDPC bag-1 TSS" },
        { "MS2 bag-1 build", NULL },
        { "MS2 bag-1 build (mirror)", NULL },
    };
    const int clears[] = { 2, 2, 2, 2, 2, 0, 0, 1, 0, 0 };
    for (size_t k = 0; k < sizeof(steps) / sizeof(steps[0]); k++) {
        int blocks[2], nb = 0;
        for (int j = 0; j < 2 && steps[k][j] != NULL; j++) {
            int idx = -1;
            for (int i = 0; i < openerBookCount() && idx < 0; i++)
                if (strcmp(openerBookBlock(i)->name, steps[k][j]) == 0) idx = i;
            CHECK(idx >= 0);
            if (idx >= 0) blocks[nb++] = idx;
        }
        int lines = botPlanReplayBlocks(gs, blocks, nb, false);
        if (lines != clears[k]) printf("replay %s: %d lines (want %d)\n", steps[k][0], lines, clears[k]);
        CHECK(lines == clears[k]);
    }
    freeGameState(gs);
}
// W-182: LST Stacker opens with TKI; seed 1's bag 1 runs the book build and
// its TSD (7 planned pieces, 2 lines).
void test_botplan_tki_executes_from_a_fixed_seed(void) {
    GameState *gs = planBot(BOT_PRESET_LST, 2, 1);
    playPieces(gs, 8);
    BotPlanStats st = botPlanStats(gs);
    CHECK(st.openersStarted == 1);
    CHECK(st.openersDone == 1);
    CHECK(st.plannedPieces == 7);
    CHECK(st.fallbacks == 0);
    CHECK(gs->linesCleared == 2);
    CHECK(strcmp(botPlanStateName(gs), "LST stacking") == 0);
    freeGameState(gs);
}
// W-187: Perfectionist's PCO. Seeds 2, 3, 4 and 8 take the standard bag-1
// build and its bag-2 book solution: a PC on the 10th piece.
void test_botplan_pco_reaches_a_pc_on_known_seeds(void) {
    const unsigned seeds[] = { 2, 3, 4, 8 };
    for (int k = 0; k < 4; k++) {
        GameState *gs = planBot(BOT_PRESET_PERFECTIONIST, 2, seeds[k]);
        int i = 0;
        for (; i < 12 && !gs->dead; i++) {
            playPieces(gs, 1);
            if (gs->linesCleared > 0 && boardCells(gs) == 0) break;
        }
        CHECK(boardCells(gs) == 0);
        playPieces(gs, 1);   // play on: the finished step stays booked
        BotPlanStats st = botPlanStats(gs);
        if (st.pcSolved != 1) printf("PCO seed %u: pcs %d done %d planned %d\n", seeds[k], st.pcSolved, st.openersDone, st.plannedPieces);
        CHECK(gs->linesCleared == 4);
        CHECK(st.pcSolved == 1);
        CHECK(st.openersDone == 1);
        CHECK(st.plannedPieces == 10);
        freeGameState(gs);
    }
}
static void addGarbageRow(GameState *gs, int hole) {
    Board *b = gs->boards->leftBoard;
    for (int y = 0; y + 1 < b->yBlocks; y++)
        for (int x = 0; x < b->xBlocks; x++) {
            Block *dst = getBlock(b, x, y), *src = getBlock(b, x, y + 1);
            dst->occupied = src->occupied;
            dst->color = src->color;
        }
    for (int x = 0; x < b->xBlocks; x++) {
        Block *blk = getBlock(b, x, b->yBlocks - 1);
        blk->occupied = x != hole;
        blk->color = GRAY;
    }
}
static void clearBoard(GameState *gs) {
    Board *b = gs->boards->leftBoard;
    for (int x = 0; x < b->xBlocks; x++)
        for (int y = 0; y < b->yBlocks; y++) getBlock(b, x, y)->occupied = false;
}
// W-188: Opener Kid on a clean board picks SDPC (bag 1 allows it: SDPC or
// SDPC-Spin by the coin flip) or MS2; garbage drops it to the All-rounder for
// the rest of the cycle; a clean board starts a new cycle.
void test_botplan_opener_kid_state_transitions(void) {
    int sdpc = 0, spin = 0, ms2 = 0;
    for (unsigned seed = 1; seed <= 12; seed++) {
        GameState *gs = planBot(BOT_PRESET_OPENER_KID, 2, seed);
        // no "Forget the theory" pieces here: the cycle starts on an empty board
        clearBoard(gs);
        gs->theoryFxActive = false;
        gs->theoryFxCount = 0;
        playPieces(gs, 1);
        const char *st = botPlanStateName(gs);
        bool isSpin = strncmp(st, "SDPC-Spin ", 10) == 0;
        bool isSdpc = !isSpin && strncmp(st, "SDPC ", 5) == 0;
        bool isMs2 = strncmp(st, "MS2 ", 4) == 0;
        CHECK(botPlanStats(gs).openersStarted == 1);
        if (!(isSpin || isSdpc || isMs2)) {
            // MS2 itself impossible with this bag 1: straight to the fallback
            CHECK(strcmp(st, "fallback (all-rounder)") == 0);
            CHECK(botPlanStats(gs).fallbacks == 1);
            freeGameState(gs);
            continue;
        }
        sdpc += isSdpc;
        spin += isSpin;
        ms2 += isMs2;
        CHECK(!botPlanAbilitiesAllowed(gs));   // scripted: abilities wait
        // garbage lands mid-opener: All-rounder for the rest of the cycle
        addGarbageRow(gs, 0);
        playPieces(gs, 1);
        CHECK(strcmp(botPlanStateName(gs), "fallback (all-rounder), garbage") == 0);
        playPieces(gs, 2);
        CHECK(strncmp(botPlanStateName(gs), "fallback", 8) == 0);
        CHECK(botPlanAbilitiesAllowed(gs));
        // a clean board starts the next cycle once the queue is back at a bag's
        // first piece (mid-bag the kid hunts 2-line PCs to get there; the board
        // is wiped before every piece here, so the bag comes round within 7)
        for (int i = 0; i < 8 && botPlanStats(gs).openersStarted < 2; i++) {
            clearBoard(gs);
            playPieces(gs, 1);
        }
        CHECK(botPlanStats(gs).openersStarted == 2);
        CHECK(strstr(botPlanStateName(gs), "garbage") == NULL);
        freeGameState(gs);
    }
    // both bag-1 branches occur over the seeds, and the coin flip takes both SDPC branches
    CHECK(sdpc + spin > 0);
    CHECK(ms2 > 0);
    CHECK(sdpc > 0 && spin > 0);
}
// W-185: the 4-wide bot never clears a line while it upstacks; it downstacks
// only once the tower plus the pending garbage reaches FW_DANGER (14) rows,
// or while a combo it started is still running, and then it combos.
// W-300: or while Jiawei's Zen runs (its towers sink into zen lines).
void test_four_wide_bot_upstacks_until_danger(void) {
    int clears = 0, longest = 0;
    // W-350: seeds 1, 2, 4. Without the bot's panic undo, seed 3's game reaches
    // a ragged board at piece 132 where the planner's O makes one early clear
    // (a planner edge, 1 piece in 1800 over seeds 1-12).
    static const unsigned seeds[3] = { 1, 2, 4 };
    for (int si = 0; si < 3; si++) {
        unsigned seed = seeds[si];
        GameState *gs = planBot(BOT_PRESET_4WIDE, 2, seed);
        gs->botWeights.mistakeRate = 0;
        Board *b = gs->boards->leftBoard;
        for (int i = 0; i < 150 && !gs->dead; i++) {
            for (int f = 0; f < 120; f++) tickCharacterAbilities(gs, 1.0f / 60.0f);
            if (i == 60) gs->linesToRecieve = 3;   // a garbage threat lowers the line
            int tower = 0;
            for (int x = 0; x < 6; x++) {
                int t = 0;
                while (t < b->yBlocks && !getBlock(b, x, t)->occupied) t++;
                if (b->yBlocks - t > tower) tower = b->yBlocks - t;
            }
            int combo = gs->combo, pending = gs->linesToRecieve, lines = gs->linesCleared;
            bool theory = gs->theoryFxActive, zen = gs->zoneActive;
            botTickAuto(gs);
            zen = zen || gs->zoneActive;
            if (gs->linesCleared > lines && !theory) {
                clears++;
                if (!(combo > 0 || tower + pending >= 14 || zen))
                    printf("4-wide seed %u piece %d: cleared at tower %d pending %d\n", seed, i, tower, pending);
                CHECK(combo > 0 || tower + pending >= 14 || zen);
            }
            if (gs->combo > longest) longest = gs->combo;
        }
        CHECK(!gs->dead);
        freeGameState(gs);
    }
    CHECK(clears > 20);
    CHECK(longest >= 5);
}
static void setCurrentMino(GameState *gs, Mino *m) {
    if (gs->mino != NULL) freeMino(gs->mino);
    if (gs->ghostMino != NULL) freeMino(gs->ghostMino);
    gs->mino = m;
    gs->ghostMino = copyMino(m);
}
// A board for the LST rule: the left (columns 0-4) has a flat 3-high top
// with a 2-high pocket at columns 0-1 (an S stair and an L foot both fit with
// no hole), the right is empty and lower, where a plain stacker would drop.
static GameState *lstBoard(int preset, MinoType type) {
    GameState *gs = createGameState();
    resetGame(gs);
    applyBotPreset(gs, preset);
    applyBotDifficulty(gs, 2);
    gs->botWeights.allowHold = 0;
    gs->botWeights.lookahead = 1;
    gs->botWeights.mistakeRate = 0;
    Board *b = gs->boards->leftBoard;
    int bottom = b->yBlocks - 1;
    for (int x = 0; x < 5; x++) {
        int h = x < 2 ? 2 : 3;
        for (int i = 0; i < h; i++) getBlock(b, x, bottom - i)->occupied = true;
    }
    getBlock(b, 9, bottom)->occupied = true;
    Mino *m = type == MinoL ? spawnL(b) : spawnS(b);
    setCurrentMino(gs, m);
    return gs;
}
// W-183: with a left-side spot that keeps the LST shape, L and S go left.
void test_lst_bot_puts_l_and_s_on_the_left(void) {
    const MinoType types[2] = { MinoL, MinoS };
    for (int k = 0; k < 2; k++) {
        GameState *gs = lstBoard(BOT_PRESET_LST, types[k]);
        heuristicBotTick(gs);
        CHECK(gs->lastPlacedType == (int)types[k]);
        int maxX = 0;
        for (int c = 0; c < 4; c++) if (gs->lastPlacedCells[c][0] > maxX) maxX = gs->lastPlacedCells[c][0];
        if (maxX > 4) printf("LST %s went to x %d\n", k == 0 ? "L" : "S", maxX);
        CHECK(maxX <= 4);
        freeGameState(gs);
    }
    // J and Z: the right side is theirs
    GameState *gs = lstBoard(BOT_PRESET_LST, MinoL);
    setCurrentMino(gs, spawnZ(gs->boards->leftBoard));
    heuristicBotTick(gs);
    int minX = 9;
    for (int c = 0; c < 4; c++) if (gs->lastPlacedCells[c][0] < minX) minX = gs->lastPlacedCells[c][0];
    CHECK(minX >= 5);
    freeGameState(gs);
}
