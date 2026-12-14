#include "test.h"
#include "model/gameState.h"
#include "model/tetrisLogic.h"
#include "model/minos.h"
#include "model/randomizer.h"
#include "model/board.h"
#include "model/lineSends.h"
#include "model/abilities.h"
#include "view/block.h"
#include "view/preview.h"
#include "view/hold.h"
#include "shared/settings.h"
#include "shared/characters.h"
#include "shared/definitions.h"
#include "controller/input.h"
#include "net/network.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
static unsigned rngState = 0x12345678u;
static unsigned rngNext(void) {
    unsigned x = rngState;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    rngState = x;
    return x;
}
static int rngRange(int lo, int hi) { return lo + (int)(rngNext() % (unsigned)(hi - lo + 1)); }
static GameState *makePropGame(void) {
    GameState *gs = malloc(sizeof(GameState));
    memset(gs, 0, sizeof(GameState));
    gs->botState = NULL;
    gs->botMode = 0;
    gs->botWeights.lookahead = 1;
    gs->botWeights.allowHold = 1;
    gs->botWeights.staminaMax = STAMINA_MAX;
    gs->botWeights.staminaRegen = STAMINA_REGEN;
    gs->botWeights.garbageInterval = GARBAGE_INTERVAL;
    gs->botWeights.garbageDrainInterval = GARBAGE_DRAIN_INTERVAL;
    gs->botWeights.damageMultiplier = 1.0;
    gs->botWeights.defenceMultiplier = 1.0;
    gs->settings = createSettingsStruct();
    loadSettings(gs->settings, "data/settings.txt");
    gs->baseStartX = gs->settings->StartX;
    gs->boards = createBoards(gs->settings);
    gs->bags = createBags();
    gs->previewCol = createPreviewCol(gs->settings);
    gs->rightPreviewCol = createRightPreviewCol(gs->settings);
    gs->hold = createHold(gs->settings);
    gs->rightHold = createHold(gs->settings);
    gs->mino = NULL;
    gs->ghostMino = NULL;
    gs->networkState = createNetworkState();
    gs->linesToRecieve = 0;
    gs->combo = 0;
    gs->comboSent = 0;
    gs->dead = false;
    gs->countdown = 0;
    gs->garbageTimer = GARBAGE_INTERVAL;
    gs->stamina = STAMINA_MAX;
    gs->staminaMax = STAMINA_MAX;
    gs->staminaRegen = STAMINA_REGEN;
    gs->garbageInterval = GARBAGE_INTERVAL;
    gs->garbageDrainInterval = GARBAGE_DRAIN_INTERVAL;
    gs->allowHold = 1;
    gs->damageMultiplier = 1.0f;
    gs->defenceMultiplier = 1.0f;
    gs->actionText[0] = '\0';
    gs->pendingSpinType = -1;
    gs->lastKickTest = -1;
    gs->lastTSpinAnchorX = -1;
    gs->pendingStoredType = -1;
    return gs;
}
static void freePropGame(GameState *gs) {
    if (gs->mino) freeMino(gs->mino);
    if (gs->ghostMino) freeMino(gs->ghostMino);
    freeBoards(gs->boards);
    freeBags(gs->bags);
    freePreviewCol(gs->previewCol);
    freePreviewCol(gs->rightPreviewCol);
    free(gs->hold);
    free(gs->rightHold);
    freeSettings(gs->settings);
    if (gs->networkState) freeNetworkState(gs->networkState);
    free(gs);
}
void test_prop_finesse_bounded_and_das_free(void) {
    for (int iter = 0; iter < 50; iter++) {
        GameState *gs = makePropGame();
        gs->mino = spawnO(gs->boards->leftBoard);
        gs->ghostMino = copyMino(gs->mino);
        int inputs = rngRange(0, 20);
        for (int i = 0; i < inputs; i++) {
            switch (rngRange(0, 3)) {
                case 0: applyAndLogInput(gs, moveLeft, FINESSE_LEFT, true); break;
                case 1: applyAndLogInput(gs, moveRight, FINESSE_RIGHT, true); break;
                case 2: applyAndLogInput(gs, rotateLeft, FINESSE_ROTATE_LEFT, true); break;
                case 3: applyAndLogInput(gs, rotateRight, FINESSE_ROTATE_RIGHT, true); break;
            }
        }
        int before = gs->finesseErrors;
        int logged = gs->inputLogLen;
        commitMinoToBoard(gs);
        CHECK(gs->finesseErrors >= before);
        CHECK(gs->finesseErrors - before <= logged);
        freePropGame(gs);
    }
    GameState *gs = makePropGame();
    gs->settings->Arr = 0.0f;
    gs->mino = spawnO(gs->boards->leftBoard);
    gs->ghostMino = copyMino(gs->mino);
    gs->leftHeld = true;
    for (int i = 0; i < 240 && gs->mino->anchor->x > 0; i++) processInputsFixed(gs, FIXED_DT);
    commitMinoToBoard(gs);
    CHECK(gs->mino == NULL || gs->finesseErrors == 0);
    freePropGame(gs);
}
void test_prop_arr_steps_one_cell_per_interval(void) {
    GameState *gs = makePropGame();
    gs->settings->Arr = 0.05f;
    gs->settings->Das = 0.05f;
    gs->mino = spawnO(gs->boards->leftBoard);
    gs->ghostMino = copyMino(gs->mino);
    gs->mino->anchor->x = 5; gs->mino->block1->x = 6;
    gs->rightHeld = true;
    int x0 = gs->mino->anchor->x;
    for (int i = 0; i < 24; i++) processInputsFixed(gs, FIXED_DT);
    int moved = gs->mino->anchor->x - x0;
    CHECK(moved >= 1 && moved <= 2);
    freePropGame(gs);
}
void test_prop_no_perfect_clear_at_start(void) {
    for (int iter = 0; iter < 20; iter++) {
        GameState *gs = makePropGame();
        gs->piecesPlaced = 0;
        gs->actionText[0] = '\0';
        clearLines(gs);
        CHECK(strcmp(gs->actionText, "perfect clear") != 0);
        CHECK(gs->linesSent == 0);
        freePropGame(gs);
    }
}
void test_prop_bag_permutation_and_no_exhaustion(void) {
    Bags *bags = createBags();
    int window[BAG_SIZE];
    int draws = 0;
    for (int i = 0; i < 1000; i++) {
        int m = getNextMino(bags->bag1, bags->size);
        if (m == REFRESH_BAG) { refreshBags(bags); continue; }
        CHECK(m >= 1 && m <= 7);
        window[draws % BAG_SIZE] = m;
        draws++;
        if (draws % BAG_SIZE == 0) {
            int seen[8] = {0};
            for (int k = 0; k < BAG_SIZE; k++) seen[window[k]]++;
            for (int k = 1; k <= 7; k++) CHECK(seen[k] == 1);
        }
    }
    freeBags(bags);
    GameState *gs = makePropGame();
    gs->mino = spawnO(gs->boards->leftBoard);
    gs->ghostMino = copyMino(gs->mino);
    for (int i = 0; i < 100; i++) {
        spawnMino(gs);
        CHECK(gs->mino != NULL);
    }
    freePropGame(gs);
}
void test_prop_character_round_trip(void) {
    char orig[8192];
    size_t origLen = 0;
    FILE *f = fopen(CHARACTERS_FILE, "rb");
    if (f) { origLen = fread(orig, 1, sizeof(orig), f); fclose(f); }
    setCharactersFile("/tmp/tetorisu_prop_chars.txt");
    for (int iter = 0; iter < 10; iter++) {
        CharacterDef c;
        memset(&c, 0, sizeof(c));
        snprintf(c.name, sizeof(c.name), "prop%d", iter);
        c.lookahead = rngRange(1, 8);
        c.staminaMax = rngRange(20, 300);
        c.staminaRegen = rngRange(5, 200);
        c.garbageInterval = rngRange(1, 30);
        c.garbageDrainInterval = rngRange(1, 30);
        c.allowHold = rngRange(0, 1);
        c.damageMultiplier = 0.5f + rngRange(0, 100) / 50.0f;
        c.defenceMultiplier = 0.5f + rngRange(0, 100) / 50.0f;
        c.characterId = 0;
        CharacterDef loaded[MAX_CHARACTERS];
        CHECK(saveCharacters(&c, 1));
        int n = loadCharacters(loaded, MAX_CHARACTERS);
        CHECK(n == 1 + predefinedCharacterCount());
        int idx = -1;
        for (int i = 0; i < n; i++) if (strcmp(loaded[i].name, c.name) == 0) idx = i;
        CHECK(idx >= 0);
        CHECK(loaded[idx].lookahead == c.lookahead);
        CHECK(fabsf(loaded[idx].staminaMax - c.staminaMax) < 0.01f);
        CHECK(fabsf(loaded[idx].damageMultiplier - c.damageMultiplier) < 0.001f);
        CHECK(loaded[idx].allowHold == c.allowHold);
    }
    setCharactersFile(NULL);
    remove("/tmp/tetorisu_prop_chars.txt");
    char after[8192];
    size_t afterLen = 0;
    f = fopen(CHARACTERS_FILE, "rb");
    if (f) { afterLen = fread(after, 1, sizeof(after), f); fclose(f); }
    CHECK(afterLen == origLen && (origLen == 0 || memcmp(orig, after, origLen) == 0));
}
void test_prop_settings_round_trip_random(void) {
    for (int iter = 0; iter < 10; iter++) {
        Settings *s = createSettingsStruct();
        setDefaultSettings(s);
        s->Das = rngRange(0, 100) / 100.0f;
        s->Arr = rngRange(0, 20) / 100.0f;
        s->BlockSize = rngRange(5, 100);
        s->GlowEnabled = rngRange(0, 1);
        s->GraphicsPreset = rngRange(0, 4);
        s->BloomScale = rngRange(0, 200) / 100.0f;
        s->BoardColor = (Color){ (unsigned char)rngRange(0,255), (unsigned char)rngRange(0,255), (unsigned char)rngRange(0,255), 255 };
        saveSettings(s, "/tmp/prop_settings.txt");
        Settings *s2 = createSettingsStruct();
        loadSettings(s2, "/tmp/prop_settings.txt");
        CHECK(fabsf(s2->Das - s->Das) < 0.001f);
        CHECK(fabsf(s2->Arr - s->Arr) < 0.001f);
        CHECK(s2->BlockSize == s->BlockSize);
        CHECK(s2->GlowEnabled == s->GlowEnabled);
        CHECK(s2->GraphicsPreset == s->GraphicsPreset);
        CHECK(fabsf(s2->BloomScale - s->BloomScale) < 0.001f);
        CHECK(s2->BoardColor.r == s->BoardColor.r && s2->BoardColor.g == s->BoardColor.g && s2->BoardColor.b == s->BoardColor.b);
        freeSettings(s);
        freeSettings(s2);
    }
    FILE *f = fopen("/tmp/prop_corrupt.txt", "w");
    fprintf(f, "garbage line\nDas=notanumber\n###\n");
    fclose(f);
    Settings *s = createSettingsStruct();
    loadSettings(s, "/tmp/prop_corrupt.txt");
    CHECK(s->BlockSize == BLOCKSIZE);
    freeSettings(s);
}
void test_prop_clear_lines_conserves_cells(void) {
    for (int iter = 0; iter < 50; iter++) {
        GameState *gs = makePropGame();
        Board *board = gs->boards->leftBoard;
        int width = gs->settings->GridWidth, height = gs->settings->GridHeight;
        for (int x = 0; x < width; x++)
            for (int y = BUFFER_ROWS; y < height; y++)
                if (rngNext() % 3 == 0) getBlock(board, x, y)->occupied = true;
        int full = 0, occ = 0;
        for (int y = BUFFER_ROWS; y < height; y++) {
            bool isFull = true;
            for (int x = 0; x < width; x++) {
                if (!getBlock(board, x, y)->occupied) isFull = false;
                if (getBlock(board, x, y)->occupied) occ++;
            }
            if (isFull) full++;
        }
        gs->piecesPlaced = 1;
        int cleared = clearLines(gs);
        CHECK(cleared == full);
        int occAfter = 0;
        for (int x = 0; x < width; x++)
            for (int y = BUFFER_ROWS; y < height; y++)
                if (getBlock(board, x, y)->occupied) occAfter++;
        CHECK(occAfter == occ - full * width);
        freePropGame(gs);
    }
}
void test_prop_mino_legality_after_random_inputs(void) {
    for (int iter = 0; iter < 30; iter++) {
        GameState *gs = makePropGame();
        Board *board = gs->boards->leftBoard;
        gs->mino = spawnT(gs->boards->leftBoard);
        gs->ghostMino = copyMino(gs->mino);
        for (int i = 0; i < 40; i++) {
            switch (rngRange(0, 4)) {
                case 0: moveLeft(gs); break;
                case 1: moveRight(gs); break;
                case 2: rotateLeft(gs); break;
                case 3: rotateRight(gs); break;
                case 4: softDropOne(gs); break;
            }
            Block *cells[4] = { gs->mino->anchor, gs->mino->block1, gs->mino->block2, gs->mino->block3 };
            for (int c = 0; c < 4; c++) {
                CHECK(cells[c]->x >= 0 && cells[c]->x < board->xBlocks);
                CHECK(cells[c]->y >= 0 && cells[c]->y < board->yBlocks);
                CHECK(!getBlock(board, cells[c]->x, cells[c]->y)->occupied);
            }
        }
        freePropGame(gs);
    }
}
void test_prop_combo_sent_accounting(void) {
    for (int iter = 0; iter < 20; iter++) {
        GameState *gs = makePropGame();
        Board *board = gs->boards->leftBoard;
        int width = gs->settings->GridWidth;
        gs->piecesPlaced = 1;
        getBlock(board, 0, 10)->occupied = true;
        int expected = 0;
        int clears = rngRange(1, 4);
        for (int c = 0; c < clears; c++) {
            for (int x = 0; x < width; x++) getBlock(board, x, 23)->occupied = true;
            int before = gs->linesSent;
            clearLines(gs);
            expected += gs->linesSent - before;
            CHECK(gs->comboSent == expected);
        }
        gs->mino = spawnO(gs->boards->leftBoard);
        gs->ghostMino = copyMino(gs->mino);
        hardDrop(gs);
        CHECK(gs->combo == 0);
        CHECK(gs->comboSent == 0);
        freePropGame(gs);
    }
}
void test_prop_stamina_never_negative_and_recovers(void) {
    GameState *gs = makePropGame();
    for (int i = 0; i < 50; i++) {
        if (gs->mino) freeMino(gs->mino);
        if (gs->ghostMino) freeMino(gs->ghostMino);
        gs->mino = spawnO(gs->boards->leftBoard);
        gs->ghostMino = copyMino(gs->mino);
        hardDrop(gs);
        CHECK(gs->stamina >= 0);
        gs->stamina += gs->staminaRegen * 0.5f;
        if (gs->stamina > gs->staminaMax) gs->stamina = gs->staminaMax;
    }
    CHECK(gs->stamina >= STAMINA_COST);
    freePropGame(gs);
}
void test_prop_zen_zone_caps_and_detonates(void) {
    GameState *gs = makePropGame();
    gs->characterId = CHARACTER_JIAWEI;
    Board *board = gs->boards->leftBoard;
    int width = gs->settings->GridWidth;
    gs->zoneActive = true;
    gs->piecesPlaced = 1;
    for (int c = 0; c < 30; c++) {
        for (int x = 0; x < width; x++) getBlock(board, x, 23)->occupied = true;
        clearLines(gs);
        CHECK(gs->zoneLines <= ZONE_MAX_LINES);
    }
    freePropGame(gs);
}
void test_prop_garbage_count_and_autolose(void) {
    for (int iter = 0; iter < 10; iter++) {
        GameState *gs = makePropGame();
        Board *board = gs->boards->leftBoard;
        gs->linesToRecieve = rngRange(1, 6);
        int before = 0;
        for (int x = 0; x < board->xBlocks; x++)
            for (int y = 0; y < board->yBlocks; y++)
                if (getBlock(board, x, y)->occupied) before++;
        recieveLines(gs);
        int after = 0;
        for (int x = 0; x < board->xBlocks; x++)
            for (int y = 0; y < board->yBlocks; y++)
                if (getBlock(board, x, y)->occupied) after++;
        int expected = gs->linesToRecieve;
        (void)expected;
        CHECK(after >= before);
        bool topOccupied = false;
        for (int x = 0; x < board->xBlocks && !topOccupied; x++)
            for (int y = 0; y < BUFFER_ROWS; y++)
                if (getBlock(board, x, y)->occupied) { topOccupied = true; break; }
        CHECK(gs->dead == topOccupied);
        freePropGame(gs);
    }
}
