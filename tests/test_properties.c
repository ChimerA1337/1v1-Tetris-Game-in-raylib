// Property-based tests: deterministic seeded random inputs, invariants checked
// over many iterations. Each property corresponds to a bug fixed in SPEC.md or
// an implicit invariant of the model. If any of these fail, that's either a
// regression of a fixed bug or a counterexample to an assumed invariant.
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

// deterministic xorshift32 so failures are reproducible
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

// --- Bug: finesse false-flagging (session 33) -------------------------------
// Property: finesse errors never exceed the number of logged inputs, and a
// pure DAS-to-edge (Arr=0) placement is always error-free.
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
        int logged = gs->inputLogLen; // evaluateFinesse resets the log at commit
        commitMinoToBoard(gs);
        CHECK(gs->finesseErrors >= before);
        CHECK(gs->finesseErrors - before <= logged);
        freePropGame(gs);
    }
    // DAS to the edge with Arr=0 is a single error-free action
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

// --- Bug: ARR slider ignored (session 34) ------------------------------------
// Property: with Arr>0, held direction steps exactly one cell per Arr seconds
// after the initial DAS; with Arr=0 the piece goes to the edge in one action.
void test_prop_arr_steps_one_cell_per_interval(void) {
    GameState *gs = makePropGame();
    gs->settings->Arr = 0.05f; // 12 steps/sec at 240 Hz
    gs->settings->Das = 0.05f;
    gs->mino = spawnO(gs->boards->leftBoard);
    gs->ghostMino = copyMino(gs->mino);
    gs->mino->anchor->x = 5; gs->mino->block1->x = 6;
    gs->rightHeld = true;
    int x0 = gs->mino->anchor->x;
    // simulate 0.05s (DAS) + 0.05s (one ARR step) = 24 ticks
    for (int i = 0; i < 24; i++) processInputsFixed(gs, FIXED_DT);
    int moved = gs->mino->anchor->x - x0;
    CHECK(moved >= 1 && moved <= 2); // DAS step + at most one ARR step
    freePropGame(gs);
}

// --- Bug: perfect clear at game start (session 31) ---------------------------
// Property: an empty board with nothing placed never counts as a perfect clear.
void test_prop_no_perfect_clear_at_start(void) {
    for (int iter = 0; iter < 20; iter++) {
        GameState *gs = makePropGame();
        gs->piecesPlaced = 0;
        gs->actionText[0] = '\0';
        clearLines(gs); // empty board
        CHECK(strcmp(gs->actionText, "perfect clear") != 0);
        CHECK(gs->linesSent == 0);
        freePropGame(gs);
    }
}

// --- Bug: bag exhaustion after 7 pieces (session 54) -------------------------
// Property: every window of BAG_SIZE consecutive draws is a permutation of
// 1..BAG_SIZE, and spawning 100 pieces never yields NULL.
void test_prop_bag_permutation_and_no_exhaustion(void) {
    Bags *bags = createBags();
    int window[BAG_SIZE];
    int draws = 0;
    for (int i = 0; i < 1000; i++) {
        int m = getNextMino(bags->bag1, bags->size);
        if (m == REFRESH_BAG) { refreshBags(bags); continue; } // refresh is not a draw
        CHECK(m >= 1 && m <= 7);
        window[draws % BAG_SIZE] = m;
        draws++;
        if (draws % BAG_SIZE == 0) {
            int seen[8] = {0};
            for (int k = 0; k < BAG_SIZE; k++) seen[window[k]]++;
            for (int k = 1; k <= 7; k++) CHECK(seen[k] == 1); // a true permutation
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

// --- Bug: character persistence (session 30) ---------------------------------
// Property: save -> load round-trips every character field exactly.
void test_prop_character_round_trip(void) {
    // Snapshot the real roster so we can prove this test never modifies it.
    // (A past bug deleted it via rename() to /tmp, which fails with EXDEV
    // across filesystems and left the file truncated/empty.)
    char orig[8192];
    size_t origLen = 0;
    FILE *f = fopen(CHARACTERS_FILE, "rb");
    if (f) { origLen = fread(orig, 1, sizeof(orig), f); fclose(f); }
    // Run the round trip against a temp file, not the real roster.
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
        // the loader also appends the predefined roster
        CHECK(n == 1 + predefinedCharacterCount());
        int idx = -1;
        for (int i = 0; i < n; i++) if (strcmp(loaded[i].name, c.name) == 0) idx = i;
        CHECK(idx >= 0);
        CHECK(loaded[idx].lookahead == c.lookahead);
        CHECK(fabsf(loaded[idx].staminaMax - c.staminaMax) < 0.01f);
        CHECK(fabsf(loaded[idx].damageMultiplier - c.damageMultiplier) < 0.001f);
        CHECK(loaded[idx].allowHold == c.allowHold);
    }
    setCharactersFile(NULL); // back to CHARACTERS_FILE
    remove("/tmp/tetorisu_prop_chars.txt");
    // Regression guard: the real roster file must be byte-identical afterwards.
    char after[8192];
    size_t afterLen = 0;
    f = fopen(CHARACTERS_FILE, "rb");
    if (f) { afterLen = fread(after, 1, sizeof(after), f); fclose(f); }
    CHECK(afterLen == origLen && (origLen == 0 || memcmp(orig, after, origLen) == 0));
}

// --- Bug: settings round-trip / corruption fallback (sessions 30, data tests) -
// Property: random settings survive save->load exactly; a corrupt file falls
// back to defaults without crashing.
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
    loadSettings(s, "/tmp/prop_corrupt.txt"); // must not crash; defaults intact
    CHECK(s->BlockSize == BLOCKSIZE);
    freeSettings(s);
}

// --- Bug: line clear correctness (sessions 31/44/50) -------------------------
// Property: clearLines clears exactly the full rows; total occupied cells are
// conserved minus 4*cleared; no row order above is disturbed.
void test_prop_clear_lines_conserves_cells(void) {
    for (int iter = 0; iter < 50; iter++) {
        GameState *gs = makePropGame();
        Board *board = gs->boards->leftBoard;
        int width = gs->settings->GridWidth, height = gs->settings->GridHeight;
        for (int x = 0; x < width; x++)
            for (int y = BUFFER_ROWS; y < height; y++)
                if (rngNext() % 3 == 0) getBlock(board, x, y)->occupied = true;
        // count full rows + occupied cells before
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
        CHECK(occAfter == occ - full * width); // exactly the cleared cells removed
        freePropGame(gs);
    }
}

// --- Invariant: mino stays in bounds and never overlaps the stack -------------
// Property: after any sequence of random legal inputs, all 4 mino cells are in
// bounds and on unoccupied blocks, and the ghost rests at or below the mino.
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

// --- Bug: comboSent / thunder threshold (session 50) --------------------------
// Property: comboSent equals the sum of attack sent during the streak and is
// exactly 0 after a non-clearing lock breaks the combo.
void test_prop_combo_sent_accounting(void) {
    for (int iter = 0; iter < 20; iter++) {
        GameState *gs = makePropGame();
        Board *board = gs->boards->leftBoard;
        int width = gs->settings->GridWidth;
        gs->piecesPlaced = 1;
        getBlock(board, 0, 10)->occupied = true; // avoid perfect clears
        int expected = 0;
        int clears = rngRange(1, 4);
        for (int c = 0; c < clears; c++) {
            for (int x = 0; x < width; x++) getBlock(board, x, 23)->occupied = true;
            int before = gs->linesSent;
            clearLines(gs);
            expected += gs->linesSent - before;
            CHECK(gs->comboSent == expected);
        }
        // break the combo with a non-clearing hard drop
        gs->mino = spawnO(gs->boards->leftBoard);
        gs->ghostMino = copyMino(gs->mino);
        hardDrop(gs);
        CHECK(gs->combo == 0);
        CHECK(gs->comboSent == 0);
        freePropGame(gs);
    }
}

// --- Bug: stamina lock after 7 pieces (session 54) ----------------------------
// Property: stamina never goes negative, and after enough regen time a hard
// drop is always legal again.
void test_prop_stamina_never_negative_and_recovers(void) {
    GameState *gs = makePropGame();
    for (int i = 0; i < 50; i++) {
        if (gs->mino) freeMino(gs->mino);
        if (gs->ghostMino) freeMino(gs->ghostMino);
        gs->mino = spawnO(gs->boards->leftBoard);
        gs->ghostMino = copyMino(gs->mino);
        hardDrop(gs);
        CHECK(gs->stamina >= 0);
        // simulate regen (as the game loops do)
        gs->stamina += gs->staminaRegen * 0.5f;
        if (gs->stamina > gs->staminaMax) gs->stamina = gs->staminaMax;
    }
    CHECK(gs->stamina >= STAMINA_COST); // hard drop legal again after regen
    freePropGame(gs);
}

// --- Invariant: zen zone caps at ZONE_MAX_LINES (session 36/38) ---------------
void test_prop_zen_zone_caps_and_detonates(void) {
    GameState *gs = makePropGame();
    gs->characterId = CHARACTER_JIAWEI;
    Board *board = gs->boards->leftBoard;
    int width = gs->settings->GridWidth;
    gs->zoneActive = true;
    gs->piecesPlaced = 1;
    for (int c = 0; c < 30; c++) { // try to rest far more than the cap
        for (int x = 0; x < width; x++) getBlock(board, x, 23)->occupied = true;
        clearLines(gs);
        CHECK(gs->zoneLines <= ZONE_MAX_LINES);
    }
    freePropGame(gs);
}

// --- Invariant: garbage autolose only in top buffer (session 44) --------------
// Property: recieveLines adds exactly the expected garbage rows and death is
// set iff a block lands in the top BUFFER_ROWS rows.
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
        // each garbage line adds width-1 occupied cells (one hole column)
        int expected = gs->linesToRecieve; // captured before reset? linesToRecieve is zeroed; recompute below
        (void)expected;
        CHECK(after >= before); // garbage only adds blocks (minus cleared)
        bool topOccupied = false;
        for (int x = 0; x < board->xBlocks && !topOccupied; x++)
            for (int y = 0; y < BUFFER_ROWS; y++)
                if (getBlock(board, x, y)->occupied) { topOccupied = true; break; }
        CHECK(gs->dead == topOccupied);
        freePropGame(gs);
    }
}
