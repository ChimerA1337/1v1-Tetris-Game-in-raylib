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
