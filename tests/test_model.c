#include "test.h"
#include "model/gameState.h"
#include "model/tetrisLogic.h"
#include "model/minos.h"
#include "model/randomizer.h"
#include "model/board.h"
#include "view/block.h"
#include "view/preview.h"
#include "view/hold.h"
#include "shared/settings.h"
#include "shared/definitions.h"
#include "shared/characters.h"
#include "model/abilities.h"
#include "model/lineSends.h"
#include "controller/input.h"
#include "net/network.h"
#include "view/particles.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "model/rotation.h"
#include "model/bot.h"
#include "shared/audio.h"
#include "shared/characters.h"

static GameState *makeGame(void) {
    GameState *gs = malloc(sizeof(GameState));
    gs->botState = NULL;
    gs->botMode = 0;
    gs->botWeights.landingHeight = -4.500158825;
    gs->botWeights.linesCleared = 3.418126810;
    gs->botWeights.rowTransitions = -3.217888286;
    gs->botWeights.colTransitions = -9.348695305;
    gs->botWeights.holes = -7.898265927;
    gs->botWeights.wellSums = -3.385597224;
    gs->botWeights.bumpiness = -0.36;
    gs->botWeights.tSpin = 2.0;
    gs->botWeights.tetris = 3.0;
    gs->botWeights.perfectClear = 5.0;
    gs->botWeights.combo = 1.0;
    gs->botWeights.lookahead = 5;
    gs->botWeights.pps = 1.0f;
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
    gs->linesToRecieve = 0;
    gs->combo = 0;
    gs->comboSent = 0;
    gs->networkState = createNetworkState();
    gs->inputQueueLen = 0;
    gs->inputBufferLen = 0;
    gs->leftHeld = gs->rightHeld = gs->softHeld = gs->shiftHeld = false;
    gs->dead = false;
    gs->actionText[0] = '\0';
    gs->actionTextAge = 0;
    gs->lockFxActive = false;
    gs->lockFxTimer = 0;
    memset(gs->lockFxCells, 0, sizeof(gs->lockFxCells));
    gs->clearFxCount = 0;
    gs->clearFxTimer = 0;
    memset(gs->clearFxRows, 0, sizeof(gs->clearFxRows));
    gs->holdFxTimer = 0;
    gs->pendingSpinType = -1;
    gs->lastActionWasRotation = false;
    gs->lastKickTest = -1;
    gs->spinTier = 0;
    gs->countdown = 0;
    gs->countdownStage = 0;
    gs->garbageTimer = GARBAGE_INTERVAL;
    gs->garbageAlarmStage = 0;
    gs->stamina = STAMINA_MAX;
    gs->staminaMax = STAMINA_MAX;
    gs->staminaRegen = STAMINA_REGEN;
    gs->garbageInterval = GARBAGE_INTERVAL;
    gs->garbageDrainInterval = GARBAGE_DRAIN_INTERVAL;
    gs->allowHold = 1;
    gs->damageMultiplier = 1.0f;
    gs->defenceMultiplier = 1.0f;
    gs->elapsedTime = 0;
    gs->piecesPlaced = 0;
    gs->linesCleared = 0;
    gs->linesSent = 0;
    gs->finesseErrors = 0;
    gs->inputLogLen = 0;
    gs->spawnAnchorX = 0;
    gs->spawnRotation = 0;
    gs->dasFired = false;
    gs->slowDropTimer = 0;
    gs->DAStimer = 0;
    gs->characterId = 0;
    gs->abilityCharge = 0;
    gs->undoCooldown = 0;
    gs->undoFxActive = false;
    gs->undoFxTimer = 0;
    gs->hasLastPlaced = false;
    gs->zoneActive = false;
    gs->zoneTimer = 0;
    gs->zoneLines = 0;
    gs->zoneRestRowCount = 0;
    gs->zenFlashTimer = 0;
    gs->zenTimer = 0;
    gs->theoryFxActive = false;
    gs->theoryFxTimer = 0;
    gs->theoryFxCount = 0;
    gs->doubleTBag = false;
    gs->cooldownA = gs->cooldownS = gs->cooldownD = 0;
    gs->spikeTimer = 0;
    gs->tSwapActive = false;
    gs->tSwapStoredType = -1;
    gs->pendingStoredType = -1;
    gs->lastTSpinAnchorX = -1;
    return gs;
}

static void freeGame(GameState *gs) {
    if (gs->botState) freeGameState(gs->botState);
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

void test_bag_contains_all_seven_minos(void) {
    Bags *bags = createBags();
    int seen[8] = {0};
    for (int i = 0; i < BAG_SIZE; i++) seen[peekBag(bags, i)] = 1;
    for (int m = 0; m < 7; m++) CHECK(seen[m] == 1);
    freeBags(bags);
}

void test_board_has_buffer_rows(void) {
    GameState *gs = makeGame();
    CHECK(gs->settings->GridHeight == 24);
    CHECK(gs->boards->leftBoard->yBlocks == 24);
    CHECK(getBlock(gs->boards->leftBoard, 0, 0)->color.r == gs->settings->TopRowsColor.r);
    CHECK(getBlock(gs->boards->leftBoard, 0, BUFFER_ROWS)->color.r == gs->settings->BoardColor.r);
    freeGame(gs);
}

void test_clear_lines_only_below_buffer(void) {
    GameState *gs = makeGame();
    Board *board = gs->boards->leftBoard;
    int width = gs->settings->GridWidth;
    for (int x = 0; x < width; x++) getBlock(board, x, 10)->occupied = true;
    CHECK(clearLines(gs) == 1);
    CHECK(isLineFull(board, width, 10) == false);
    for (int x = 0; x < width; x++) getBlock(board, x, 0)->occupied = true;
    CHECK(clearLines(gs) == 0);
    CHECK(isLineFull(board, width, 0) == true);
    freeGame(gs);
}

void test_death_on_buffer_lock(void) {
    GameState *gs = makeGame();
    gs->mino = spawnI(gs->boards->leftBoard);
    CHECK(gs->mino->anchor->y < BUFFER_ROWS);
    commitMinoToBoard(gs);
    CHECK(gs->dead == true);
    freeGame(gs);
}

void test_no_death_below_buffer(void) {
    GameState *gs = makeGame();
    gs->mino = spawnO(gs->boards->leftBoard);
    gs->mino->anchor->y = 20;
    gs->mino->block1->y = 20; gs->mino->block1->x = 5;
    gs->mino->block2->y = 21; gs->mino->block2->x = 4;
    gs->mino->block3->y = 21; gs->mino->block3->x = 5;
    commitMinoToBoard(gs);
    CHECK(gs->dead == false);
    freeGame(gs);
}

void test_reset_game_clears_board(void) {
    GameState *gs = makeGame();
    gs->mino = spawnI(gs->boards->leftBoard);
    commitMinoToBoard(gs);
    CHECK(gs->dead == true);
    resetGame(gs);
    CHECK(gs->dead == false);
    Board *board = gs->boards->leftBoard;
    bool anyOccupied = false;
    for (int x = 0; x < board->xBlocks; x++)
        for (int y = 0; y < board->yBlocks; y++)
            if (getBlock(board, x, y)->occupied) anyOccupied = true;
    CHECK(anyOccupied == false);
    CHECK(gs->mino != NULL);
    freeGame(gs);
}

void test_move_left_blocked_at_wall(void) {
    GameState *gs = makeGame();
    gs->mino = spawnO(gs->boards->leftBoard);
    gs->mino->anchor->x = 0; gs->mino->anchor->y = 20;
    gs->mino->block1->x = 1; gs->mino->block1->y = 20;
    gs->mino->block2->x = 0; gs->mino->block2->y = 21;
    gs->mino->block3->x = 1; gs->mino->block3->y = 21;
    gs->ghostMino = copyMino(gs->mino);
    moveLeft(gs);
    CHECK(gs->mino->anchor->x == 0);
    freeGame(gs);
}

void test_buffer_tint_not_duplicated_after_clear(void) {
    GameState *gs = makeGame();
    Board *board = gs->boards->leftBoard;
    Settings *settings = gs->settings;
    int width = settings->GridWidth;
    for (int x = 0; x < width; x++) {
        getBlock(board, x, 10)->occupied = true;
        getBlock(board, x, 10)->color = (Color){200, 50, 50, 255};
    }
    for (int x = 0; x < width; x++) {
        getBlock(board, x, 5)->color = settings->TopRowsColor;
    }
    clearLines(gs);
    for (int x = 0; x < width; x++) {
        for (int y = 0; y < board->yBlocks; y++) {
            Block *b = getBlock(board, x, y);
            if (b->occupied) continue;
            if (y < BUFFER_ROWS) CHECK(b->color.r == settings->TopRowsColor.r);
            else CHECK(b->color.r == settings->BoardColor.r);
        }
    }
    freeGame(gs);
}

void test_free_rotation_then_move_is_not_a_spin(void) {
    GameState *gs = makeGame();
    gs->actionText[0] = '\0'; gs->actionTextAge = 0; gs->pendingSpinType = -1;
    gs->mino = spawnT(gs->boards->leftBoard);
    gs->ghostMino = copyMino(gs->mino);
    rotateRight(gs);
    CHECK(gs->mino->rotation == 1);
    moveLeft(gs);
    commitMinoToBoard(gs);
    CHECK(gs->pendingSpinType == -1);
    freeGame(gs);
}

void test_rotate_then_hard_drop_is_a_spin(void) {
    GameState *gs = makeGame();
    gs->actionText[0] = '\0'; gs->actionTextAge = 0; gs->pendingSpinType = -1;
    Board *board = gs->boards->leftBoard;
    getBlock(board, 2, 19)->occupied = true;
    getBlock(board, 2, 21)->occupied = true;
    getBlock(board, 0, 19)->occupied = true;
    gs->mino = spawnT(board);
    gs->mino->anchor->x = 1; gs->mino->anchor->y = 20;
    gs->mino->block1->x = 0; gs->mino->block1->y = 20;
    gs->mino->block2->x = 2; gs->mino->block2->y = 20;
    gs->mino->block3->x = 1; gs->mino->block3->y = 19;
    gs->ghostMino = copyMino(gs->mino);
    rotateRight(gs);
    hardDrop(gs);
    CHECK(gs->pendingSpinType == MinoT || gs->actionText[0] != 0);
    freeGame(gs);
}

void test_wall_kick_rotation_lock_is_a_spin(void) {
    GameState *gs = makeGame();
    gs->actionText[0] = '\0'; gs->actionTextAge = 0; gs->pendingSpinType = -1;
    Board *board = gs->boards->leftBoard;
    getBlock(board, 2, 19)->occupied = true;
    getBlock(board, 2, 21)->occupied = true;
    getBlock(board, 0, 19)->occupied = true;
    gs->mino = spawnT(board);
    gs->mino->anchor->x = 1; gs->mino->anchor->y = 20;
    gs->mino->block1->x = 0; gs->mino->block1->y = 20;
    gs->mino->block2->x = 2; gs->mino->block2->y = 20;
    gs->mino->block3->x = 1; gs->mino->block3->y = 19;
    gs->ghostMino = copyMino(gs->mino);
    rotateRight(gs);
    CHECK(gs->mino->rotation == 1);
    commitMinoToBoard(gs);
    CHECK(gs->pendingSpinType == MinoT);
    CHECK(gs->spinTier == 2 || gs->spinTier == 1);
    CHECK(strncmp(gs->actionText, "t-spin", 6) == 0);
    freeGame(gs);
}

void test_spin_combines_with_clear_text(void) {
    GameState *gs = makeGame();
    gs->actionText[0] = '\0'; gs->actionTextAge = 0; gs->pendingSpinType = -1;
    Board *board = gs->boards->leftBoard;
    int width = gs->settings->GridWidth;
    getBlock(board, 2, 19)->occupied = true;
    getBlock(board, 2, 21)->occupied = true;
    getBlock(board, 0, 19)->occupied = true;
    gs->mino = spawnT(board);
    gs->mino->anchor->x = 1; gs->mino->anchor->y = 20;
    gs->mino->block1->x = 0; gs->mino->block1->y = 20;
    gs->mino->block2->x = 2; gs->mino->block2->y = 20;
    gs->mino->block3->x = 1; gs->mino->block3->y = 19;
    gs->ghostMino = copyMino(gs->mino);
    rotateRight(gs);
    commitMinoToBoard(gs);
    for (int x = 0; x < width; x++)
        for (int y = 20; y < 24; y++)
            getBlock(board, x, y)->occupied = true;
    clearLines(gs);
    CHECK(strncmp(gs->actionText, "t-spin", 6) == 0);
    CHECK(strstr(gs->actionText, "tetorisu") != NULL);
    CHECK(gs->pendingSpinType == -1);
    freeGame(gs);
}

void test_perfect_clear_detected(void) {
    GameState *gs = makeGame();
    gs->actionText[0] = '\0'; gs->actionTextAge = 0; gs->pendingSpinType = -1;
    Board *board = gs->boards->leftBoard;
    int width = gs->settings->GridWidth;
    for (int x = 0; x < width; x++) getBlock(board, x, 23)->occupied = true;
    gs->piecesPlaced = 1; // a perfect clear requires something placed this game
    clearLines(gs);
    CHECK(strcmp(gs->actionText, "perfect clear") == 0);
    freeGame(gs);
}

void test_perfect_clear_sends_eight_lines(void) {
    GameState *gs = makeGame();
    resetGame(gs);
    Board *board = gs->boards->leftBoard;
    int width = gs->settings->GridWidth;
    for (int r = 20; r < 24; r++)
        for (int x = 0; x < width; x++) getBlock(board, x, r)->occupied = true;
    gs->piecesPlaced = 1;
    clearLines(gs);
    CHECK(gs->linesCleared == 4);
    CHECK(gs->linesSent == 8); // perfect clear base, combo 1x, damage 1x
    freeGame(gs);
}

void test_no_perfect_clear_at_game_start(void) {
    GameState *gs = makeGame();
    resetGame(gs); // piecesPlaced == 0
    Board *board = gs->boards->leftBoard;
    int width = gs->settings->GridWidth;
    for (int x = 0; x < width; x++) getBlock(board, x, 23)->occupied = true;
    clearLines(gs);
    CHECK(strcmp(gs->actionText, "single") == 0); // not a perfect clear
    CHECK(gs->linesSent == 1); // not 8
    freeGame(gs);
}

void test_no_perfect_clear_when_blocks_remain(void) {
    GameState *gs = makeGame();
    gs->actionText[0] = '\0'; gs->actionTextAge = 0; gs->pendingSpinType = -1;
    Board *board = gs->boards->leftBoard;
    int width = gs->settings->GridWidth;
    getBlock(board, 0, 10)->occupied = true;
    for (int x = 0; x < width; x++) getBlock(board, x, 23)->occupied = true;
    clearLines(gs);
    CHECK(strcmp(gs->actionText, "single") == 0);
    freeGame(gs);
}

void test_stats_tracking(void) {
    GameState *gs = makeGame();
    gs->mino = spawnO(gs->boards->leftBoard);
    commitMinoToBoard(gs);
    CHECK(gs->piecesPlaced == 1);
    Board *board = gs->boards->leftBoard;
    int width = gs->settings->GridWidth;
    for (int x = 0; x < width; x++) getBlock(board, x, 23)->occupied = true;
    CHECK(clearLines(gs) == 1);
    CHECK(gs->linesCleared == 1);
    CHECK(gs->linesSent == 1);
    resetGame(gs);
    CHECK(gs->piecesPlaced == 0);
    CHECK(gs->linesCleared == 0);
    CHECK(gs->linesSent == 0);
    CHECK(gs->finesseErrors == 0);
    CHECK(gs->elapsedTime == 0);
    freeGame(gs);
}

// O piece helper: 2x2 block, easy to place deterministically
static void setupO(GameState *gs) {
    gs->mino = spawnO(gs->boards->leftBoard);
    gs->ghostMino = copyMino(gs->mino);
    beginMinoTracking(gs);
}

void test_finesse_optimal_inputs_no_errors(void) {
    GameState *gs = makeGame();
    setupO(gs);
    applyAndLogInput(gs, moveLeft, FINESSE_LEFT, true);
    applyAndLogInput(gs, moveLeft, FINESSE_LEFT, true);
    // nothing is judged until the mino is actually placed
    CHECK(gs->finesseErrors == 0);
    CHECK(gs->inputLogLen == 2);
    commitMinoToBoard(gs);
    CHECK(gs->finesseErrors == 0); // 2 effective inputs, optimal = 2
    CHECK(gs->inputLogLen == 0);   // log cleared after placement
    freeGame(gs);
}

void test_finesse_noop_input_counted_at_placement(void) {
    GameState *gs = makeGame();
    setupO(gs);
    // push the O against the left wall so moveLeft does nothing
    gs->mino->anchor->x = 0; gs->mino->anchor->y = 20;
    gs->mino->block1->x = 1; gs->mino->block1->y = 20;
    gs->mino->block2->x = 0; gs->mino->block2->y = 21;
    gs->mino->block3->x = 1; gs->mino->block3->y = 21;
    applyAndLogInput(gs, moveLeft, FINESSE_LEFT, true); // no-op at the wall
    CHECK(gs->inputLogLen == 1);
    CHECK(gs->inputLogEffective[0] == 0);
    CHECK(gs->finesseErrors == 0); // still not judged mid-piece
    commitMinoToBoard(gs);
    CHECK(gs->finesseErrors == 1); // one no-op input = one error
    freeGame(gs);
}

void test_finesse_extra_inputs_counted(void) {
    GameState *gs = makeGame();
    setupO(gs);
    // left 3 then right 1: 4 effective inputs but only 2 were needed (net -2)
    applyAndLogInput(gs, moveLeft, FINESSE_LEFT, true);
    applyAndLogInput(gs, moveLeft, FINESSE_LEFT, true);
    applyAndLogInput(gs, moveLeft, FINESSE_LEFT, true);
    applyAndLogInput(gs, moveRight, FINESSE_RIGHT, true);
    commitMinoToBoard(gs);
    CHECK(gs->finesseErrors == 2);
    freeGame(gs);
}

void test_finesse_das_to_edge_is_not_an_error(void) {
    GameState *gs = makeGame();
    setupO(gs);
    // one DAS that flies the piece all the way to the wall: 1 effective
    // input, which is never more than the optimal tap count
    applyAndLogInput(gs, dasLeftToEdge, FINESSE_DAS_LEFT, false);
    CHECK(gs->mino->anchor->x == 0);
    commitMinoToBoard(gs);
    CHECK(gs->finesseErrors == 0);
    freeGame(gs);
}

void test_finesse_rotation_optimal_and_suboptimal(void) {
    GameState *gs = makeGame();
    gs->mino = spawnT(gs->boards->leftBoard);
    gs->ghostMino = copyMino(gs->mino);
    beginMinoTracking(gs);
    applyAndLogInput(gs, rotateRight, FINESSE_ROTATE_RIGHT, true); // 1 rot, optimal 1
    commitMinoToBoard(gs);
    CHECK(gs->finesseErrors == 0);
    // three clockwise rotations = net 3, but one counter-clockwise would do
    freeMino(gs->mino);
    gs->mino = spawnT(gs->boards->leftBoard);
    freeMino(gs->ghostMino);
    gs->ghostMino = copyMino(gs->mino);
    beginMinoTracking(gs);
    applyAndLogInput(gs, rotateRight, FINESSE_ROTATE_RIGHT, true);
    applyAndLogInput(gs, rotateRight, FINESSE_ROTATE_RIGHT, true);
    applyAndLogInput(gs, rotateRight, FINESSE_ROTATE_RIGHT, true);
    commitMinoToBoard(gs);
    CHECK(gs->finesseErrors == 2); // 3 effective, optimal 1
    freeGame(gs);
}

void test_finesse_o_rotation_is_noop_error(void) {
    GameState *gs = makeGame();
    setupO(gs);
    applyAndLogInput(gs, rotateRight, FINESSE_ROTATE_RIGHT, true); // O cannot rotate
    CHECK(gs->inputLogEffective[0] == 0);
    commitMinoToBoard(gs);
    CHECK(gs->finesseErrors == 1);
    freeGame(gs);
}

void test_arr_default_zero_and_round_trip(void) {
    Settings *s = createSettingsStruct();
    setDefaultSettings(s);
    CHECK(s->Arr == 0.0f); // default: DAS flies to the edge instantly, no repeats
    CHECK(s->FinesseSound == 0); // finesse whistle is off by default
    s->Arr = 0.05f;
    s->FinesseSound = 1;
    saveSettings(s, "/tmp/test_arr_settings.txt");
    Settings *s2 = createSettingsStruct();
    loadSettings(s2, "/tmp/test_arr_settings.txt");
    CHECK(s2->Arr > 0.049f && s2->Arr < 0.051f);
    CHECK(s2->FinesseSound == 1);
    freeSettings(s);
    freeSettings(s2);
}

void test_das_arr_zero_flies_to_edge_once(void) {
    GameState *gs = makeGame();
    gs->settings->Das = 0.5f;   // exact in binary with 0.125 ticks
    gs->settings->Arr = 0.0f;
    // before the DAS delay: nothing happens
    for (int i = 0; i < 3; i++) CHECK(updateDas(gs, 0.125f) == DAS_NONE);
    CHECK(updateDas(gs, 0.125f) == DAS_EDGE); // DAS fires: fly to the edge
    // with Arr=0 there are no repeats afterwards
    for (int i = 0; i < 8; i++) CHECK(updateDas(gs, 0.125f) == DAS_NONE);
    resetDas(gs);
    CHECK(updateDas(gs, 0.125f) == DAS_NONE); // timer restarted from zero
    freeGame(gs);
}

void test_das_arr_positive_steps_one_cell_per_arr(void) {
    GameState *gs = makeGame();
    gs->settings->Das = 0.5f;
    gs->settings->Arr = 0.25f;
    for (int i = 0; i < 3; i++) CHECK(updateDas(gs, 0.125f) == DAS_NONE);
    CHECK(updateDas(gs, 0.125f) == DAS_STEP); // initial DAS: one cell only
    // repeats every Arr seconds, one cell each
    CHECK(updateDas(gs, 0.125f) == DAS_NONE);
    CHECK(updateDas(gs, 0.125f) == DAS_STEP);
    CHECK(updateDas(gs, 0.25f) == DAS_STEP);
    resetDas(gs);
    for (int i = 0; i < 3; i++) CHECK(updateDas(gs, 0.125f) == DAS_NONE);
    CHECK(updateDas(gs, 0.125f) == DAS_STEP);
    freeGame(gs);
}

void test_das_to_edge_moves_piece_all_the_way(void) {
    GameState *gs = makeGame();
    setupO(gs);
    dasLeftToEdge(gs);
    CHECK(gs->mino->anchor->x == 0);
    dasRightToEdge(gs);
    int width = gs->settings->GridWidth;
    CHECK(gs->mino->anchor->x == width - 2); // O is 2 wide
    freeGame(gs);
}

void test_soft_drop_one_moves_a_single_cell(void) {
    GameState *gs = makeGame();
    setupO(gs);
    int y0 = gs->mino->anchor->y;
    softDropOne(gs);
    CHECK(gs->mino->anchor->y == y0 + 1);
    softDropOne(gs);
    CHECK(gs->mino->anchor->y == y0 + 2);
    // resting on an occupied floor: no further movement
    Board *board = gs->boards->leftBoard;
    int floor = board->yBlocks - 1;
    for (int x = 0; x < board->xBlocks; x++) getBlock(board, x, floor)->occupied = true;
    gs->mino->anchor->y = floor - 2; gs->mino->block1->y = floor - 2;
    gs->mino->block2->y = floor - 1; gs->mino->block3->y = floor - 1;
    gs->mino->block2->x = gs->mino->anchor->x; gs->mino->block3->x = gs->mino->block1->x;
    softDropOne(gs);
    CHECK(gs->mino->anchor->y == floor - 2);
    freeGame(gs);
}

void test_finesse_whistle_setting_off_by_default(void) {
    GameState *gs = makeGame();
    CHECK(gs->settings->FinesseSound == 0);
    setupO(gs);
    applyAndLogInput(gs, rotateRight, FINESSE_ROTATE_RIGHT, true); // no-op on O
    commitMinoToBoard(gs);
    CHECK(gs->finesseErrors == 1); // error still counted, just not sounded
    freeGame(gs);
}


void test_mino_colors_default_and_round_trip(void) {
    Settings *s = createSettingsStruct();
    setDefaultSettings(s);
    // defaults match the previous hardcoded colors
    CHECK(s->MinoColors[MinoI].r == SKYBLUE.r && s->MinoColors[MinoI].g == SKYBLUE.g);
    CHECK(s->MinoColors[MinoO].r == YELLOW.r);
    CHECK(s->MinoColors[MinoT].r == PURPLE.r);
    CHECK(s->MinoColors[MinoL].r == ORANGE.r);
    CHECK(s->MinoColors[MinoJ].r == DARKBLUE.r);
    CHECK(s->MinoColors[MinoS].r == GREEN.r);
    CHECK(s->MinoColors[MinoZ].r == RED.r);
    CHECK(getMinoColor(s, MinoI).b == SKYBLUE.b);
    s->MinoColors[MinoI] = (Color){ 12, 34, 56, 255 };
    saveSettings(s, "/tmp/test_minocolor_settings.txt");
    Settings *s2 = createSettingsStruct();
    loadSettings(s2, "/tmp/test_minocolor_settings.txt");
    CHECK(s2->MinoColors[MinoI].r == 12 && s2->MinoColors[MinoI].g == 34 && s2->MinoColors[MinoI].b == 56);
    CHECK(getMinoColor(s2, MinoI).r == 12);
    freeSettings(s);
    freeSettings(s2);
}

static int countOccupied(Board *board) {
    int n = 0;
    for (int x = 0; x < board->xBlocks; x++)
        for (int y = 0; y < board->yBlocks; y++)
            if (getBlock(board, x, y)->occupied) n++;
    return n;
}

void test_predefined_jiawei_roster(void) {
    CHECK(predefinedCharacterCount() >= 1);
    CharacterDef j;
    getPredefinedCharacter(CHARACTER_JIAWEI, &j);
    CHECK(strcmp(j.name, "Jiawei") == 0);
    CHECK(j.characterId == CHARACTER_JIAWEI);
    CHECK(j.lookahead == 5 && j.allowHold == 1);
    CHECK(fabsf(j.defenceMultiplier - 1.2f) < 0.001f);
    CHECK(fabsf(j.damageMultiplier - 0.8f) < 0.001f);
    CHECK(fabsf(j.staminaMax - 60.0f) < 0.001f && fabsf(j.staminaRegen - 60.0f) < 0.001f);
    CHECK(fabsf(j.garbageInterval - 5.0f) < 0.001f && fabsf(j.garbageDrainInterval - 2.5f) < 0.001f);
    // loading the character file always includes the predefined roster
    CharacterDef chars[MAX_CHARACTERS];
    int n = loadCharacters(chars, MAX_CHARACTERS);
    bool found = false;
    for (int i = 0; i < n; i++) if (chars[i].characterId == CHARACTER_JIAWEI) found = true;
    CHECK(found);
}

void test_forget_the_theory_places_three_pieces_per_board(void) {
    GameState *gs = makeGame();
    gs->characterId = CHARACTER_JIAWEI;
    resetGame(gs);
    // pieces drop in over THEORY_FX_DURATION instead of appearing instantly
    CHECK(gs->theoryFxActive);
    CHECK(gs->theoryFxCount == FORGET_THEORY_PIECES * 2); // own + opponent (right board)
    CHECK(countOccupied(gs->boards->leftBoard) == 0);   // not committed yet
    tickCharacterAbilities(gs, THEORY_FX_DURATION / 2);
    CHECK(gs->theoryFxActive);                           // still dropping
    CHECK(countOccupied(gs->boards->leftBoard) == 0);
    tickCharacterAbilities(gs, THEORY_FX_DURATION);
    CHECK(!gs->theoryFxActive);                          // landed
    CHECK(countOccupied(gs->boards->leftBoard) == FORGET_THEORY_PIECES * 4);
    CHECK(countOccupied(gs->boards->rightBoard) == FORGET_THEORY_PIECES * 4);
    freeGame(gs);
    // custom characters get no starting pieces
    gs = makeGame();
    resetGame(gs);
    CHECK(!gs->theoryFxActive);
    tickCharacterAbilities(gs, THEORY_FX_DURATION);
    CHECK(countOccupied(gs->boards->leftBoard) == 0);
    freeGame(gs);
}

void test_undo_can_remove_last_theory_piece_at_game_start(void) {
    GameState *gs = makeGame();
    gs->characterId = CHARACTER_JIAWEI;
    resetGame(gs);
    tickCharacterAbilities(gs, THEORY_FX_DURATION + 0.01f); // theory pieces land
    CHECK(gs->hasLastPlaced); // the last (third) theory piece is undoable
    int lastType = gs->lastPlacedType;
    CHECK(countOccupied(gs->boards->leftBoard) == FORGET_THEORY_PIECES * 4);
    CHECK(tryUndo(gs)); // usable at game start, free
    CHECK(countOccupied(gs->boards->leftBoard) == (FORGET_THEORY_PIECES - 1) * 4);
    CHECK(gs->mino != NULL && gs->mino->minoType == lastType); // piece came back
    CHECK(gs->undoCooldown == UNDO_COOLDOWN);
    freeGame(gs);
}

void test_undo_ability_reverts_last_piece(void) {
    GameState *gs = makeGame();
    gs->characterId = CHARACTER_JIAWEI;
    gs->mino = spawnT(gs->boards->leftBoard);
    gs->ghostMino = copyMino(gs->mino);
    commitMinoToBoard(gs);
    CHECK(gs->hasLastPlaced);
    CHECK(countOccupied(gs->boards->leftBoard) == 4);
    CHECK(tryUndo(gs)); // free — no charge needed
    CHECK(countOccupied(gs->boards->leftBoard) == 0);
    CHECK(gs->mino != NULL && gs->mino->minoType == MinoT); // piece came back
    CHECK(gs->undoCooldown == UNDO_COOLDOWN); // but now on cooldown
    CHECK(!gs->hasLastPlaced);
    // fanfare: removed cells blink white then ease out
    CHECK(gs->undoFxActive);
    CHECK(gs->undoFxTimer == UNDO_FX_DURATION);
    for (int i = 0; i < 4; i++) {
        CHECK(gs->undoFxCells[i][0] == gs->lastPlacedCells[i][0]);
        CHECK(gs->undoFxCells[i][1] == gs->lastPlacedCells[i][1]);
    }
    tickCharacterAbilities(gs, UNDO_FX_DURATION / 2);
    CHECK(gs->undoFxActive); // still fading
    tickCharacterAbilities(gs, UNDO_FX_DURATION);
    CHECK(!gs->undoFxActive); // fanfare over
    // still on cooldown -> fails even with a placed piece
    freeMino(gs->mino);
    gs->mino = spawnO(gs->boards->leftBoard);
    commitMinoToBoard(gs);
    CHECK(!tryUndo(gs));
    CHECK(countOccupied(gs->boards->leftBoard) == 4);
    // cooldown runs off over time (fx ticks above already consumed some of it)
    float remaining = gs->undoCooldown;
    tickCharacterAbilities(gs, remaining - 0.5f);
    CHECK(!tryUndo(gs));
    tickCharacterAbilities(gs, 0.5f);
    CHECK(gs->undoCooldown == 0.0f);
    CHECK(tryUndo(gs));
    CHECK(countOccupied(gs->boards->leftBoard) == 0);
    freeGame(gs);
}

void test_charge_builds_from_attack_sent_not_lines_cleared(void) {
    GameState *gs = makeGame();
    gs->damageMultiplier = 1.0f;
    Board *board = gs->boards->leftBoard;
    int width = gs->settings->GridWidth;
    // tetris at 1.0x sends 4 -> charge 4
    for (int y = 20; y < 24; y++)
        for (int x = 0; x < width; x++) getBlock(board, x, y)->occupied = true;
    clearLines(gs);
    CHECK(gs->linesSent == 4);
    CHECK(gs->abilityCharge == 4.0f);
    // tetris at 0.8x sends lround(3.2)=3 -> charge 3, not 4 (reset combo to isolate damage)
    gs->damageMultiplier = 0.8f;
    gs->combo = 0;
    gs->comboSent = 0;
    for (int y = 20; y < 24; y++)
        for (int x = 0; x < width; x++) getBlock(board, x, y)->occupied = true;
    clearLines(gs);
    CHECK(gs->linesSent == 4 + 3);
    CHECK(gs->abilityCharge == 7.0f);
    freeGame(gs);
}

void test_zen_zone_stores_then_detonates(void) {
    GameState *gs = makeGame();
    gs->characterId = CHARACTER_JIAWEI;
    gs->damageMultiplier = 0.8f;
    gs->abilityCharge = ZEN_COST;
    CHECK(tryZen(gs));
    CHECK(gs->zoneActive && gs->zoneTimer == ZONE_DURATION && gs->abilityCharge == 0.0f);
    // clear one line while zoned: stored, not sent
    Board *board = gs->boards->leftBoard;
    int width = gs->settings->GridWidth;
    for (int x = 0; x < width; x++) getBlock(board, x, 23)->occupied = true;
    int sentBefore = gs->linesSent;
    CHECK(gs->zenFlashTimer == ZEN_FLASH_DURATION); // pieces flash white on activation
    CHECK(clearLines(gs) == 1);
    CHECK(gs->zoneLines == 1);
    CHECK(gs->zoneRestRowCount == 1 && gs->zoneRestRows[0] == 23);
    CHECK(countOccupied(board) == width); // the cleared row rests, not disappears
    CHECK(gs->linesSent == sentBefore); // nothing sent yet
    CHECK(gs->abilityCharge == 0.0f);   // charge builds only when lines are sent
    // a resting row is not counted again on the next clear check
    CHECK(clearLines(gs) == 0);
    CHECK(gs->zoneLines == 1);
    // reactivation detonates: resting rows clear and all lines sent at once
    CHECK(tryZen(gs));
    CHECK(!gs->zoneActive && gs->zoneLines == 0 && gs->zoneRestRowCount == 0);
    CHECK(countOccupied(board) == 0); // resting row finally cleared
    CHECK(gs->linesSent == sentBefore + (int)lround(1 * 0.8));
    CHECK(gs->abilityCharge == (float)lround(1 * 0.8)); // sent attack charges
    CHECK(strstr(gs->actionText, "zen") != NULL);
    freeGame(gs);
}

void test_slow_drop_rate_is_12_per_second(void) {
    CHECK(SLOW_DROP_RATE == 12.0f);
}

void test_zen_flash_expires(void) {
    GameState *gs = makeGame();
    gs->characterId = CHARACTER_JIAWEI;
    gs->abilityCharge = ZEN_COST;
    CHECK(tryZen(gs));
    CHECK(gs->zenFlashTimer == ZEN_FLASH_DURATION);
    tickCharacterAbilities(gs, ZEN_FLASH_DURATION / 2);
    CHECK(gs->zenFlashTimer > 0);
    tickCharacterAbilities(gs, ZEN_FLASH_DURATION);
    CHECK(gs->zenFlashTimer == 0.0f);
    freeGame(gs);
}

void test_zen_zone_caps_at_max_lines(void) {
    GameState *gs = makeGame();
    gs->characterId = CHARACTER_JIAWEI;
    gs->zoneActive = true;
    gs->zoneLines = ZONE_MAX_LINES - 2;
    Board *board = gs->boards->leftBoard;
    int width = gs->settings->GridWidth;
    for (int x = 0; x < width; x++) getBlock(board, x, 23)->occupied = true;
    clearLines(gs); // clears 1... fill 4 rows for a tetris
    CHECK(gs->zoneLines == ZONE_MAX_LINES - 1);
    for (int y = 20; y < 24; y++)
        for (int x = 0; x < width; x++) getBlock(board, x, y)->occupied = true;
    clearLines(gs); // tetris: +4, capped at 20
    CHECK(gs->zoneLines == ZONE_MAX_LINES);
    freeGame(gs);
}

void test_zen_zone_timer_detonates(void) {
    GameState *gs = makeGame();
    gs->characterId = CHARACTER_JIAWEI;
    gs->damageMultiplier = 1.0f;
    gs->zoneActive = true;
    gs->zoneTimer = 0.5f;
    gs->zoneLines = 4;
    int sentBefore = gs->linesSent;
    tickCharacterAbilities(gs, 0.4f);
    CHECK(gs->zoneActive); // still running
    tickCharacterAbilities(gs, 0.2f);
    CHECK(!gs->zoneActive); // timer expired -> detonated
    CHECK(gs->linesSent == sentBefore + 4);
    freeGame(gs);
}

void test_zen_state_passive_stacks_every_30s(void) {
    GameState *gs = makeGame();
    gs->characterId = CHARACTER_JIAWEI;
    gs->damageMultiplier = 0.8f;
    gs->defenceMultiplier = 1.2f;
    tickCharacterAbilities(gs, 29.0f);
    CHECK(fabsf(gs->damageMultiplier - 0.8f) < 0.0001f); // not yet
    tickCharacterAbilities(gs, 1.0f);
    CHECK(fabsf(gs->damageMultiplier - 0.85f) < 0.0001f);
    CHECK(fabsf(gs->defenceMultiplier - 1.25f) < 0.0001f);
    tickCharacterAbilities(gs, 30.0f);
    CHECK(fabsf(gs->damageMultiplier - 0.90f) < 0.0001f);
    CHECK(fabsf(gs->defenceMultiplier - 1.30f) < 0.0001f);
    freeGame(gs);
}

void test_abilities_ignored_for_custom_characters(void) {
    GameState *gs = makeGame(); // characterId == 0
    gs->abilityCharge = 1000.0f;
    CHECK(!tryZen(gs));
    CHECK(!tryUndo(gs));
    tickCharacterAbilities(gs, 60.0f); // no zen passive
    CHECK(fabsf(gs->damageMultiplier - 1.0f) < 0.0001f);
    freeGame(gs);
}


void test_predefined_lisa_roster(void) {
    CHECK(predefinedCharacterCount() >= 2);
    CharacterDef l;
    getPredefinedCharacter(CHARACTER_LISA, &l);
    CHECK(strcmp(l.name, "Lisa") == 0);
    CHECK(l.characterId == CHARACTER_LISA);
    CHECK(l.lookahead == 6 && l.allowHold == 1);
    CHECK(fabsf(l.defenceMultiplier - 0.5f) < 0.001f);
    CHECK(fabsf(l.damageMultiplier - 1.0f) < 0.001f);
    CHECK(fabsf(l.staminaMax - 100.0f) < 0.001f && fabsf(l.staminaRegen - 40.0f) < 0.001f);
    CHECK(fabsf(l.garbageInterval - 7.0f) < 0.001f && fabsf(l.garbageDrainInterval - 5.0f) < 0.001f);
}

void test_lisa_double_t_bag(void) {
    Bags *bags = createBagsDoubleT(true);
    // the first three bags are standard 7-bags...
    CHECK(bags->size == BAG_SIZE);
    CHECK(bags->lisaBag && bags->bagsUsed == 0);
    int refreshes = 0, tEarly = 0;
    while (refreshes < 3) {
        CHECK(bags->size == BAG_SIZE); // still a 7-bag before the 3rd refresh
        int m = getNextMino(bags->bag1, bags->size);
        if (m == 0) { refreshBags(bags); refreshes++; continue; }
        if (m == T_MINO) tEarly++;
    }
    CHECK(tEarly == 3); // exactly one T in each of the 3 standard bags
    // ... then it switches to the 8-bag with a second T
    CHECK(bags->size == BAG_SIZE + 1);
    int tCount = 0;
    for (int i = 0; i < bags->size; i++) if (bags->bag1[i] == T_MINO) tCount++;
    for (int i = 0; i < bags->size; i++) if (bags->bag2[i] == T_MINO) tCount++;
    CHECK(tCount == 4); // two T per bag from now on
    freeBags(bags);
    // normal characters never upgrade
    bags = createBagsDoubleT(false);
    CHECK(bags->size == BAG_SIZE && !bags->lisaBag);
    refreshBags(bags);
    CHECK(bags->size == BAG_SIZE);
    freeBags(bags);
}

void test_lisa_tpiece_swap_and_return(void) {
    GameState *gs = makeGame();
    gs->characterId = CHARACTER_LISA;
    gs->mino = spawnO(gs->boards->leftBoard);
    gs->ghostMino = copyMino(gs->mino);
    gs->abilityCharge = 10.0f;
    CHECK(tryAbility(gs, 0));
    CHECK(gs->mino->minoType == MinoT);
    CHECK(gs->tSwapActive && gs->tSwapStoredType == MinoO);
    CHECK(gs->abilityCharge == 0.0f && gs->cooldownA == TPIECE_COOLDOWN);
    CHECK(!tryAbility(gs, 0)); // on cooldown
    // cannot hold the swapped T
    hold(gs);
    CHECK(!gs->hold->hasMino);
    // placing the T brings the O back as the next spawn
    commitMinoToBoard(gs);
    CHECK(gs->pendingStoredType == MinoO && !gs->tSwapActive);
    freeMino(gs->mino);
    spawnMinoNoDelete(gs);
    CHECK(gs->mino->minoType == MinoO && gs->pendingStoredType == -1);
    freeGame(gs);
}

void test_lisa_spike_boosts_tspin_only(void) {
    GameState *gs = makeGame();
    gs->characterId = CHARACTER_LISA;
    gs->damageMultiplier = 1.0f;
    gs->abilityCharge = 20.0f;
    CHECK(tryAbility(gs, 1));
    CHECK(gs->spikeTimer == SPIKE_DURATION && gs->abilityCharge == 0.0f);
    Board *board = gs->boards->leftBoard;
    int width = gs->settings->GridWidth;
    // t-spin single with spike: 2 base * 1.5 = 3
    gs->pendingSpinType = MinoT;
    for (int x = 0; x < width; x++) getBlock(board, x, 23)->occupied = true;
    clearLines(gs);
    CHECK(gs->linesSent == 3);
    // a normal single clear while spiked is NOT boosted
    gs->pendingSpinType = -1;
    gs->combo = 0;
    gs->comboSent = 0;
    for (int x = 0; x < width; x++) getBlock(board, x, 23)->occupied = true;
    clearLines(gs);
    CHECK(gs->linesSent == 3 + 1);
    // spike expires
    tickCharacterAbilities(gs, SPIKE_DURATION + 0.1f);
    CHECK(gs->spikeTimer == 0.0f);
    freeGame(gs);
}

void test_lisa_clean_stacking_passive_and_ultimate(void) {
    GameState *gs = makeGame();
    gs->characterId = CHARACTER_LISA;
    gs->mino = spawnT(gs->boards->leftBoard);
    gs->ghostMino = copyMino(gs->mino);
    gs->mino->anchor->x = 4;
    Board *board = gs->boards->leftBoard;
    int width = gs->settings->GridWidth;
    // (combo reset before each clear so the sent amount is a flat 2)
    // first t-spin clear in column 4: sets the streak, no streak charge yet
    gs->pendingSpinType = MinoT;
    gs->combo = 0; gs->abilityCharge = 0;
    for (int x = 0; x < width; x++) getBlock(board, x, 23)->occupied = true;
    clearLines(gs);
    CHECK(gs->lastTSpinAnchorX == 4);
    CHECK(gs->abilityCharge == 2.0f); // only the attack sent, no streak bonus yet
    // second consecutive t-spin clear, same anchor column: +3 charge
    gs->pendingSpinType = MinoT;
    gs->combo = 0; gs->abilityCharge = 0;
    for (int x = 0; x < width; x++) getBlock(board, x, 23)->occupied = true;
    clearLines(gs);
    CHECK(gs->abilityCharge == 2.0f + TSPIN_STREAK_CHARGE);
    // different column breaks the streak
    gs->mino->anchor->x = 6;
    gs->pendingSpinType = MinoT;
    gs->combo = 0; gs->abilityCharge = 0;
    for (int x = 0; x < width; x++) getBlock(board, x, 23)->occupied = true;
    clearLines(gs);
    CHECK(gs->abilityCharge == 2.0f); // no bonus
    CHECK(gs->lastTSpinAnchorX == 6);
    // ultimate: reset board + randomizer, first piece is I
    gs->doubleTBag = true;
    for (int x = 0; x < width; x++) getBlock(board, x, 22)->occupied = true; // some stack
    gs->abilityCharge = 50.0f;
    CHECK(countOccupied(board) > 0);
    CHECK(tryAbility(gs, 2));
    CHECK(countOccupied(board) == 0);
    CHECK(gs->abilityCharge == 0.0f && gs->cooldownD == CLEANSTACK_COOLDOWN);
    CHECK(gs->bags->size == BAG_SIZE); // ult restarts with a 7-bag (first 3 bags standard, then 8)
    CHECK(gs->mino != NULL && gs->mino->minoType == MinoI); // forced first piece
    CHECK(!tryAbility(gs, 2)); // on cooldown
    freeGame(gs);
}


void test_autolose_when_garbage_reaches_top_buffer_rows(void) {
    GameState *gs = makeGame();
    Board *board = gs->boards->leftBoard;
    int width = gs->settings->GridWidth;
    // stack just below the buffer: garbage pushes it into the top 4 rows
    for (int x = 0; x < width; x++) getBlock(board, x, BUFFER_ROWS)->occupied = true;
    gs->linesToRecieve = 1;
    CHECK(!gs->dead);
    recieveLines(gs);
    CHECK(gs->dead); // occupied block now in the top BUFFER_ROWS rows
    CHECK(gs->linesToRecieve == 0);
    freeGame(gs);
    // low stack: garbage lands without killing
    gs = makeGame();
    board = gs->boards->leftBoard;
    for (int x = 0; x < width; x++) getBlock(board, x, 23)->occupied = true;
    gs->linesToRecieve = 2;
    recieveLines(gs);
    CHECK(!gs->dead);
    freeGame(gs);
}

void test_vs_ai_setup_creates_bot_board_right_of_player_with_room_for_stats(void) {
    GameState *gs = makeGame();
    startVsAiGame(gs);
    int boardW = gs->settings->GridWidth * gs->settings->BlockSize;
    int playerX = gs->boards->leftBoard->startX;
    int botX = gs->botState->boards->leftBoard->startX;
    CHECK(gs->botState != NULL);
    CHECK(playerX < (gs->settings->ScreenWidth - boardW) / 2); // shifted left, not centered
    CHECK(botX > playerX + boardW);
    CHECK(botX - 260 > playerX + boardW); // bot stats panel clear of player board
    CHECK(botX + boardW <= gs->settings->ScreenWidth);
    CHECK(gs->mino != NULL);
    CHECK(gs->botState->mino != NULL);
    CHECK(gs->piecesPlaced == 0);
    stopVsAiGame(gs);
    CHECK(gs->botState == NULL);
    CHECK(gs->boards->leftBoard->startX == gs->baseStartX);
    freeGame(gs);
}

void test_heuristic_bot_takes_line_clear(void) {
    GameState *gs = makeGame();
    gs->botWeights.lookahead = 1;
    Board *board = gs->boards->leftBoard;
    int width = gs->settings->GridWidth;
    for (int x = 4; x < width; x++) getBlock(board, x, 23)->occupied = true;
    gs->mino = spawnI(board);
    gs->ghostMino = copyMino(gs->mino);
    heuristicBotTick(gs);
    CHECK(gs->linesCleared == 1);
    freeGame(gs);
}

void test_heuristic_bot_creates_no_holes_on_empty_board(void) {
    GameState *gs = makeGame();
    gs->botWeights.lookahead = 1;
    Board *board = gs->boards->leftBoard;
    resetGame(gs);
    freeMino(gs->mino);
    gs->mino = spawnT(board);
    freeMino(gs->ghostMino);
    gs->ghostMino = copyMino(gs->mino);
    heuristicBotTick(gs);
    int holes = 0;
    for (int x = 0; x < board->xBlocks; x++) {
        bool seen = false;
        for (int y = 0; y < board->yBlocks; y++) {
            if (getBlock(board, x, y)->occupied) seen = true;
            else if (seen) holes++;
        }
    }
    CHECK(holes == 0);
    freeGame(gs);
}

void test_heuristic_bot_plays_every_piece_type(void) {
    GameState *gs = makeGame();
    gs->botWeights.lookahead = 1;
    Board *board = gs->boards->leftBoard;
    Mino *(*spawns[7])(Board *) = { spawnI, spawnO, spawnT, spawnL, spawnJ, spawnS, spawnZ };
    for (int t = 0; t < 7; t++) {
        resetGame(gs);
        freeMino(gs->mino);
        gs->mino = spawns[t](board);
        freeMino(gs->ghostMino);
        gs->ghostMino = copyMino(gs->mino);
        int before = gs->piecesPlaced;
        heuristicBotTick(gs);
        CHECK(gs->piecesPlaced == before + 1);
        CHECK(gs->mino != NULL);
    }
    freeGame(gs);
}

void test_heuristic_bot_places_a_piece(void) {
    GameState *gs = makeGame();
    gs->botWeights.lookahead = 1;
    resetGame(gs);
    CHECK(gs->mino != NULL);
    int before = gs->piecesPlaced;
    heuristicBotTick(gs);
    CHECK(gs->piecesPlaced == before + 1);
    CHECK(gs->mino != NULL);
    freeGame(gs);
}

void test_tspin_clear_sends_double_lines(void) {
    GameState *gs = makeGame();
    Board *board = gs->boards->leftBoard;
    int width = gs->settings->GridWidth;
    for (int x = 0; x < width; x++) getBlock(board, x, 23)->occupied = true;
    gs->pendingSpinType = MinoT;
    clearLines(gs);
    CHECK(gs->linesCleared == 1);
    CHECK(gs->linesSent == 2);
    freeGame(gs);
}

void test_normal_clear_sends_single_lines(void) {
    GameState *gs = makeGame();
    Board *board = gs->boards->leftBoard;
    int width = gs->settings->GridWidth;
    for (int x = 0; x < width; x++) getBlock(board, x, 23)->occupied = true;
    gs->pendingSpinType = -1;
    clearLines(gs);
    CHECK(gs->linesSent == 1);
    freeGame(gs);
}

void test_bot_weights_defaults(void) {
    GameState *gs = makeGame();
    CHECK(gs->botWeights.combo == 1.0);
    CHECK(gs->botWeights.pps == 1.0f);
    CHECK(gs->botWeights.lookahead == 5);
    CHECK(gs->botWeights.allowHold == 1);
    freeGame(gs);
}

void test_countdown_set_on_vs_ai_start_and_cleared_on_reset(void) {
    GameState *gs = makeGame();
    CHECK(gs->countdown == 0);
    CHECK(gs->countdownStage == 0);
    startVsAiGame(gs);
    CHECK(gs->countdown == 3.0f);
    CHECK(gs->botState->countdown == 3.0f);
    resetGame(gs);
    CHECK(gs->countdown == 0);
    CHECK(gs->countdownStage == 0);
    stopVsAiGame(gs);
    freeGame(gs);
}

void test_reset_game_fully_clears_state(void) {
    GameState *gs = makeGame();
    resetGame(gs);
    gs->hold->hasMino = true;
    gs->hold->minoType = MinoT;
    gs->rightHold->hasMino = true;
    gs->pendingSpinType = MinoT;
    gs->spinTier = 2;
    gs->lastActionWasRotation = true;
    gs->lastKickTest = 4;
    gs->dead = true;
    snprintf(gs->actionText, sizeof(gs->actionText), "t-spin");
    resetGame(gs);
    CHECK(gs->hold->hasMino == false);
    CHECK(gs->rightHold->hasMino == false);
    CHECK(gs->pendingSpinType == -1);
    CHECK(gs->spinTier == 0);
    CHECK(gs->lastActionWasRotation == false);
    CHECK(gs->lastKickTest == -1);
    CHECK(gs->dead == false);
    CHECK(gs->actionText[0] == '\0');
    CHECK(gs->bags != NULL); // bag fully re-created
    CHECK(gs->piecesPlaced == 0);
    CHECK(gs->mino != NULL);
    freeGame(gs);
}

void test_rotate180_rotates_t_piece(void) {
    GameState *gs = makeGame();
    resetGame(gs);
    gs->mino->minoType = MinoT;
    gs->mino->rotation = ROT_0;
    rotate180(gs);
    CHECK(gs->mino->rotation == ROT_2);
    CHECK(gs->lastActionWasRotation == true);
    freeGame(gs);
}

void test_rotate180_is_atomic_on_failure(void) {
    GameState *gs = makeGame();
    resetGame(gs);
    gs->mino->minoType = MinoT;
    gs->mino->rotation = ROT_0;
    // wall off the piece completely so no rotation (and no kick) is legal
    Board *board = gs->boards->leftBoard;
    for (int x = 0; x < board->xBlocks; x++)
        for (int y = 0; y < board->yBlocks; y++)
            getBlock(board, x, y)->occupied = true;
    rotate180(gs);
    CHECK(gs->mino != NULL);
    CHECK(gs->mino->rotation == ROT_0); // unchanged, not stuck at 90 degrees
    freeGame(gs);
}

void test_stamina_drains_on_placement_and_resets(void) {
    GameState *gs = makeGame();
    resetGame(gs);
    CHECK(gs->stamina == STAMINA_MAX);
    CHECK(gs->garbageTimer == GARBAGE_INTERVAL);
    hardDrop(gs); // places a piece -> drains stamina
    CHECK(gs->stamina == STAMINA_MAX - STAMINA_COST);
    CHECK(gs->piecesPlaced == 1);
    // max sustainable rate is STAMINA_REGEN / STAMINA_COST = 2 pieces/s
    CHECK(STAMINA_REGEN / STAMINA_COST == 2.0f);
    resetGame(gs);
    CHECK(gs->stamina == STAMINA_MAX);
    CHECK(gs->garbageTimer == GARBAGE_INTERVAL);
    freeGame(gs);
}

void test_tetris_cancels_all_pending_garbage(void) {
    GameState *gs = makeGame();
    resetGame(gs);
    Board *board = gs->boards->leftBoard;
    gs->linesToRecieve = 4;
    for (int r = 20; r < 24; r++)
        for (int x = 0; x < gs->settings->GridWidth; x++)
            getBlock(board, x, r)->occupied = true;
    clearLines(gs);
    CHECK(gs->linesCleared == 4);
    CHECK(gs->linesToRecieve == 0); // tetris cancels everything
    freeGame(gs);
}

void test_tspin_single_cancels_two_garbage_lines(void) {
    GameState *gs = makeGame();
    resetGame(gs);
    Board *board = gs->boards->leftBoard;
    gs->linesToRecieve = 4;
    gs->pendingSpinType = MinoT; // t-spin clear
    for (int x = 0; x < gs->settings->GridWidth; x++)
        getBlock(board, x, 23)->occupied = true;
    clearLines(gs);
    CHECK(gs->linesCleared == 1);
    CHECK(gs->linesToRecieve == 2); // t-spin single cancels 2 of 4
    freeGame(gs);
}

void test_normal_clear_cancels_partial_garbage(void) {
    GameState *gs = makeGame();
    resetGame(gs);
    Board *board = gs->boards->leftBoard;
    gs->linesToRecieve = 3;
    for (int x = 0; x < gs->settings->GridWidth; x++)
        getBlock(board, x, 23)->occupied = true;
    clearLines(gs);
    CHECK(gs->linesCleared == 1);
    CHECK(gs->linesToRecieve == 2); // single cancels 1 of 3
    freeGame(gs);
}

void test_garbage_timer_counts_down_when_pending_and_recovers_when_canceled(void) {
    GameState *gs = makeGame();
    resetGame(gs);
    CHECK(gs->garbageTimer == GARBAGE_INTERVAL);
    CHECK(garbageBarFraction(gs) == 0); // empty bar = full time left
    // garbage queued: full-speed countdown, bar fills up
    gs->linesToRecieve = 4;
    tickGarbageTimer(gs, 2.5f);
    CHECK(gs->garbageTimer == 2.5f);
    CHECK(garbageBarFraction(gs) == 0.5f);
    tickGarbageTimer(gs, 2.5f);
    CHECK(gs->garbageTimer == 0);
    CHECK(garbageBarFraction(gs) == 1.0f); // full bar = garbage lands now
    // canceled (nothing queued): bar drains back to empty over garbageDrainInterval
    gs->linesToRecieve = 0;
    tickGarbageTimer(gs, gs->garbageDrainInterval / 2);
    CHECK(garbageBarFraction(gs) == 0.5f);
    tickGarbageTimer(gs, gs->garbageDrainInterval / 2);
    CHECK(gs->garbageTimer == gs->garbageInterval);
    CHECK(garbageBarFraction(gs) == 0);
    tickGarbageTimer(gs, 10.0f); // clamps at full, never above
    CHECK(gs->garbageTimer == gs->garbageInterval);
    freeGame(gs);
}

void test_character_save_load_round_trip(void) {
    // preserve any real characters file: back it up and restore afterwards
    FILE *orig = fopen(CHARACTERS_FILE, "rb");
    char backup[4096];
    size_t backupLen = 0;
    if (orig) {
        backupLen = fread(backup, 1, sizeof(backup), orig);
        fclose(orig);
    }
    CharacterDef chars[2];
    defaultCharacter(&chars[0], "Alpha");
    chars[0].lookahead = 3;
    chars[0].staminaMax = 150;
    chars[0].garbageInterval = 8;
    chars[0].allowHold = 0;
    chars[0].damageMultiplier = 1.5f;
    defaultCharacter(&chars[1], "Beta");
    chars[1].lookahead = 8;
    CHECK(saveCharacters(chars, 2) == true);
    CharacterDef loaded[MAX_CHARACTERS];
    int n = loadCharacters(loaded, MAX_CHARACTERS);
    CHECK(n == 4); // 2 saved customs + predefined Jiawei and Lisa appended by loadCharacters
    CHECK(loaded[2].characterId == CHARACTER_JIAWEI);
    CHECK(loaded[3].characterId == CHARACTER_LISA);
    CHECK(strcmp(loaded[0].name, "Alpha") == 0);
    CHECK(loaded[0].lookahead == 3);
    CHECK(loaded[0].staminaMax == 150.0f);
    CHECK(loaded[0].garbageInterval == 8.0f);
    CHECK(loaded[0].allowHold == 0);
    CHECK(loaded[0].damageMultiplier == 1.5f);
    CHECK(loaded[0].defenceMultiplier == 1.0f); // missing in old saves -> default
    CHECK(loaded[1].lookahead == 8);
    // restore the original file
    FILE *out = fopen(CHARACTERS_FILE, "wb");
    if (out) {
        if (backupLen > 0) fwrite(backup, 1, backupLen, out);
        fclose(out);
    } else {
        remove(CHARACTERS_FILE);
    }
}

void test_apply_character_sets_stats_and_preview_size(void) {
    GameState *gs = makeGame();
    CharacterDef c;
    defaultCharacter(&c, "Test");
    c.lookahead = 3;
    c.staminaMax = 120;
    c.staminaRegen = 60;
    c.garbageInterval = 9;
    c.garbageDrainInterval = 4;
    c.allowHold = 0;
    applyCharacter(gs, &c);
    CHECK(gs->previewCol->size == 3); // preview boxes == lookahead
    CHECK(gs->staminaMax == 120.0f);
    CHECK(gs->staminaRegen == 60.0f);
    CHECK(gs->garbageInterval == 9.0f);
    CHECK(gs->garbageDrainInterval == 4.0f);
    CHECK(gs->allowHold == 0);
    CHECK(gs->stamina == 120.0f);
    CHECK(gs->garbageTimer == 9.0f);
    freeGame(gs);
}

void test_combo_multiplier_scales_lines_sent(void) {
    GameState *gs = makeGame();
    resetGame(gs);
    Board *board = gs->boards->leftBoard;
    int width = gs->settings->GridWidth;
    // first clear: combo 1 -> 1x
    for (int x = 0; x < width; x++) getBlock(board, x, 23)->occupied = true;
    clearLines(gs);
    CHECK(gs->combo == 1);
    CHECK(gs->linesSent == 1);
    // second consecutive clear: combo 2 -> 1.5x, rounded to whole lines
    for (int x = 0; x < width; x++) getBlock(board, x, 23)->occupied = true;
    clearLines(gs);
    CHECK(gs->combo == 2);
    CHECK(gs->linesSent == 1 + (int)lround(1 * 1.5)); // 1 + 2 = 3
    freeGame(gs);
}

void test_damage_multiplier_scales_tetris(void) {
    GameState *gs = makeGame();
    resetGame(gs);
    Board *board = gs->boards->leftBoard;
    int width = gs->settings->GridWidth;
    gs->damageMultiplier = 1.5f;
    for (int r = 20; r < 24; r++)
        for (int x = 0; x < width; x++) getBlock(board, x, r)->occupied = true;
    clearLines(gs);
    CHECK(gs->linesCleared == 4);
    CHECK(gs->linesSent == 6); // 4 * 1.5 rounded
    freeGame(gs);
}

void test_defence_multiplier_divides_incoming_garbage(void) {
    GameState *gs = makeGame();
    resetGame(gs);
    Board *board = gs->boards->leftBoard;
    int width = gs->settings->GridWidth;
    gs->defenceMultiplier = 1.5f;
    gs->linesToRecieve = 6; // t-spin triple worth
    recieveLines(gs);
    // 6 / 1.5 = 4 garbage lines land (each fills a row except one ignored column)
    int occupied = 0;
    for (int r = 20; r < 24; r++)
        for (int x = 0; x < width; x++)
            if (getBlock(board, x, r)->occupied) occupied++;
    CHECK(occupied == 4 * width - 4);
    CHECK(gs->linesToRecieve == 0);
    freeGame(gs);
}

void test_bot_weights_survive_double_slider_writes(void) {
    GameState *gs = makeGame();
    // bot menu sliders write doubles; the character-style fields are double,
    // so writing one must not corrupt its neighbors
    *(double *)&gs->botWeights.staminaMax = 250.0;
    *(double *)&gs->botWeights.damageMultiplier = 2.0;
    CHECK(gs->botWeights.pps == 1.0f);
    CHECK(gs->botWeights.lookahead == 5);
    CHECK(gs->botWeights.allowHold == 1);
    CHECK(gs->botWeights.landingHeight == -4.500158825);
    freeGame(gs);
}

void test_bot_plays_and_receives_garbage(void) {
    GameState *gs = makeGame();
    startVsAiGame(gs);
    GameState *bot = gs->botState;
    bot->botMode = 2;
    bot->botWeights.lookahead = 1;
    for (int i = 0; i < 5; i++) heuristicBotTick(bot);
    CHECK(bot->piecesPlaced > 0);
    bot->linesToRecieve = 2;
    recieveLines(bot);
    Board *board = bot->boards->leftBoard;
    int width = bot->settings->GridWidth;
    int occupied = 0;
    for (int x = 0; x < width; x++)
        if (getBlock(board, x, bot->settings->GridHeight - 1)->occupied) occupied++;
    CHECK(occupied == width - 1); // 2 garbage lines, one ignored column each
    stopVsAiGame(gs);
    freeGame(gs);
}

void test_combo_action_text(void) {
    GameState *gs = makeGame();
    resetGame(gs);
    Board *board = gs->boards->leftBoard;
    int width = gs->settings->GridWidth;
    gs->actionText[0] = '\0';
    for (int x = 0; x < width; x++) getBlock(board, x, 23)->occupied = true;
    clearLines(gs); // combo 1 -> no combo text
    CHECK(strstr(gs->actionText, "combo") == NULL);
    for (int x = 0; x < width; x++) getBlock(board, x, 23)->occupied = true;
    clearLines(gs); // combo 2 -> "combo x2"
    CHECK(strstr(gs->actionText, "combo x2") != NULL);
    freeGame(gs);
}

void test_hold_with_null_mino_is_safe(void) {
    GameState *gs = makeGame();
    gs->mino = NULL;
    gs->ghostMino = NULL;
    hold(gs);          // must no-op, not crash
    holdNoMino(gs);    // must no-op, not crash
    spawnGhostMino(gs); // must no-op, not crash
    freeMino(NULL);    // must no-op
    clearMino(NULL, BLACK);
    CHECK(gs->mino == NULL);
    freeGame(gs);
}

void test_bot_stamina_gate(void) {
    GameState *gs = makeGame();
    resetGame(gs);
    CHECK(botHasStamina(gs) == true);
    gs->stamina = STAMINA_COST - 1;
    CHECK(botHasStamina(gs) == false); // can't afford a placement
    gs->stamina = STAMINA_COST;
    CHECK(botHasStamina(gs) == true);
    freeGame(gs);
}

void test_play_sfx_safe_without_audio_device(void) {
    // headless test run: no audio device initialized, must be a no-op
    playSfx(SFX_HOVER);
    playSfx(SFX_CLICK);
    playSfx(SFX_LINE);
    playSfx(SFX_TETRIS);
    playSfx(SFX_TSPIN);
    playSfx(SFX_PLACE);
    playSfx(SFX_SPIN);
    playSfx(SFX_GARBAGE);
    playSfx(SFX_COUNT);
    playSfx(SFX_GO);
    CHECK(true);
}

void test_vs_ai_bot_inherits_configured_weights(void) {
    GameState *gs = makeGame();
    gs->botWeights.pps = 20.0f;
    gs->botWeights.holes = -12.5;
    gs->botWeights.lookahead = 4;
    startVsAiGame(gs);
    CHECK(gs->botState != NULL);
    CHECK(gs->botState->botWeights.pps == 20.0f);
    CHECK(gs->botState->botWeights.holes == -12.5);
    CHECK(gs->botState->botWeights.lookahead == 4);
    stopVsAiGame(gs);
    freeGame(gs);
}

void test_heuristic_bot_with_lookahead_two(void) {
    GameState *gs = makeGame();
    Board *board = gs->boards->leftBoard;
    gs->botWeights.lookahead = 2;
    resetGame(gs);
    freeMino(gs->mino);
    gs->mino = spawnT(board);
    freeMino(gs->ghostMino);
    gs->ghostMino = copyMino(gs->mino);
    int before = gs->piecesPlaced;
    heuristicBotTick(gs);
    CHECK(gs->piecesPlaced == before + 1);
    freeGame(gs);
}

void test_heuristic_bot_lookahead_bounds(void) {
    GameState *gs = makeGame();
    Board *board = gs->boards->leftBoard;
    for (int la = 0; la <= 10; la += 5) {
        gs->botWeights.lookahead = la;
        resetGame(gs);
        freeMino(gs->mino);
        gs->mino = spawnT(board);
        freeMino(gs->ghostMino);
        gs->ghostMino = copyMino(gs->mino);
        int before = gs->piecesPlaced;
        heuristicBotTick(gs);
        CHECK(gs->piecesPlaced == before + 1);
    }
    freeGame(gs);
}

void test_parse_bot_response(void) {
    int col = -1, rot = -1;
    CHECK(parseBotResponse("{\"choices\":[{\"message\":{\"content\":\"{\\\"column\\\": 4, \\\"rotations\\\": 2}\"}}]}", &col, &rot));
    CHECK(col == 4 && rot == 2);
    CHECK(!parseBotResponse("garbage", &col, &rot));
    CHECK(!parseBotResponse("{\"column\": 99, \"rotations\": 0}", &col, &rot));
}

static void drainParticles(void) {
    for (int i = 0; i < 400 && (activeParticleCount() > 0 || currentShake() > 0); i++)
        updateParticles(0.05f);
}

void test_clear_spawns_particles_and_shake(void) {
    drainParticles();
    GameState *gs = makeGame();
    Board *board = gs->boards->leftBoard;
    int width = gs->settings->GridWidth;
    for (int x = 0; x < width; x++) getBlock(board, x, 23)->occupied = true;
    gs->piecesPlaced = 1;
    clearLines(gs);
    CHECK(activeParticleCount() > 0);
    CHECK(currentShake() > 0);
    freeGame(gs);
}

void test_particles_expire_and_shake_decays(void) {
    drainParticles();
    GameState *gs = makeGame();
    Board *board = gs->boards->leftBoard;
    int width = gs->settings->GridWidth;
    for (int x = 0; x < width; x++) getBlock(board, x, 23)->occupied = true;
    gs->piecesPlaced = 1;
    clearLines(gs);
    CHECK(activeParticleCount() > 0);
    for (int i = 0; i < 40; i++) updateParticles(0.05f); // 2.0s total > max life 1.1s
    CHECK(activeParticleCount() == 0);
    CHECK(currentShake() == 0.0f);
    freeGame(gs);
}

void test_no_particles_without_line_clear(void) {
    drainParticles();
    GameState *gs = makeGame();
    clearLines(gs); // empty board, nothing cleared
    CHECK(activeParticleCount() == 0);
    CHECK(currentShake() == 0.0f);
    freeGame(gs);
}

void test_graphics_settings_defaults_and_round_trip(void) {
    Settings *s = createSettingsStruct();
    setDefaultSettings(s);
    CHECK(s->GlowEnabled == 1);
    CHECK(s->BloomScale == 1.0f);
    CHECK(s->ShakeEnabled == 1);
    CHECK(s->ParticlesEnabled == 1);
    CHECK(s->ShakeScale == 1.0f);
    CHECK(s->ParticleScale == 1.0f);
    CHECK(s->VignetteStrength > 0.0f && s->VignetteStrength <= 1.0f);
    s->GlowEnabled = 0; s->BloomScale = 1.7f; s->VignetteStrength = 0.8f; s->ShakeEnabled = 0;
    s->ShakeScale = 1.5f; s->ParticlesEnabled = 0; s->ParticleScale = 0.5f;
    saveSettings(s, "/tmp/test_graphics_settings.txt");
    Settings *s2 = createSettingsStruct();
    loadSettings(s2, "/tmp/test_graphics_settings.txt");
    CHECK(s2->GlowEnabled == 0);
    CHECK(fabsf(s2->BloomScale - 1.7f) < 0.001f);
    CHECK(fabsf(s2->VignetteStrength - 0.8f) < 0.001f);
    CHECK(s2->ShakeEnabled == 0);
    CHECK(fabsf(s2->ShakeScale - 1.5f) < 0.001f);
    CHECK(s2->ParticlesEnabled == 0);
    CHECK(fabsf(s2->ParticleScale - 0.5f) < 0.001f);
    freeSettings(s);
    freeSettings(s2);
}

void test_particles_disabled_still_shakes(void) {
    drainParticles();
    GameState *gs = makeGame();
    gs->settings->ParticlesEnabled = 0;
    Board *board = gs->boards->leftBoard;
    int width = gs->settings->GridWidth;
    for (int x = 0; x < width; x++) getBlock(board, x, 23)->occupied = true;
    gs->piecesPlaced = 1;
    clearLines(gs);
    CHECK(activeParticleCount() == 0);
    CHECK(currentShake() > 0);
    freeGame(gs);
}

void test_particle_scale_zero_spawns_none(void) {
    drainParticles();
    GameState *gs = makeGame();
    gs->settings->ParticleScale = 0.0f;
    Board *board = gs->boards->leftBoard;
    int width = gs->settings->GridWidth;
    for (int x = 0; x < width; x++) getBlock(board, x, 23)->occupied = true;
    gs->piecesPlaced = 1;
    clearLines(gs);
    CHECK(activeParticleCount() == 0);
    CHECK(currentShake() > 0);
    freeGame(gs);
}

void test_commit_sets_lock_fx(void) {
    GameState *gs = makeGame();
    gs->mino = spawnO(gs->boards->leftBoard);
    gs->mino->anchor->x = 4; gs->mino->anchor->y = 20;
    gs->mino->block1->x = 5; gs->mino->block1->y = 20;
    gs->mino->block2->x = 4; gs->mino->block2->y = 21;
    gs->mino->block3->x = 5; gs->mino->block3->y = 21;
    commitMinoToBoard(gs);
    CHECK(gs->lockFxActive);
    CHECK(gs->lockFxTimer > 0);
    CHECK(gs->lockFxCells[0][0] == 4 && gs->lockFxCells[0][1] == 20);
    tickCharacterAbilities(gs, 1.0f); // fx timers decay
    CHECK(!gs->lockFxActive);
    freeGame(gs);
}

void test_clear_records_flash_rows(void) {
    GameState *gs = makeGame();
    Board *board = gs->boards->leftBoard;
    int width = gs->settings->GridWidth;
    for (int x = 0; x < width; x++) { getBlock(board, x, 23)->occupied = true; getBlock(board, x, 22)->occupied = true; }
    gs->piecesPlaced = 1;
    clearLines(gs);
    CHECK(gs->clearFxCount == 2);
    CHECK(gs->clearFxTimer > 0);
    tickCharacterAbilities(gs, 1.0f);
    CHECK(gs->clearFxCount == 0);
    CHECK(gs->clearFxTimer == 0.0f);
    freeGame(gs);
}

void test_hard_drop_shakes_screen(void) {
    drainParticles();
    GameState *gs = makeGame();
    gs->mino = spawnO(gs->boards->leftBoard);
    gs->ghostMino = copyMino(gs->mino);
    hardDrop(gs);
    CHECK(currentShake() > 0);
    freeGame(gs);
}

void test_recieve_lines_spawns_garbage_puff(void) {
    drainParticles();
    GameState *gs = makeGame();
    gs->linesToRecieve = 3;
    recieveLines(gs);
    CHECK(activeParticleCount() > 0);
    freeGame(gs);
}

void test_combo_sent_accumulates_and_resets_on_break(void) {
    GameState *gs = makeGame();
    Board *board = gs->boards->leftBoard;
    int width = gs->settings->GridWidth;
    gs->piecesPlaced = 1;
    getBlock(board, 0, 10)->occupied = true; // stray block: not a perfect clear
    for (int x = 0; x < width; x++) getBlock(board, x, 23)->occupied = true;
    clearLines(gs); // combo 1, single: sent = 1
    CHECK(gs->comboSent == 1);
    for (int x = 0; x < width; x++) getBlock(board, x, 23)->occupied = true;
    clearLines(gs); // combo 2, sent = lround(1 * 1.5 * 1) = 2
    CHECK(gs->comboSent == 3);
    gs->mino = spawnO(gs->boards->leftBoard); // lock without clearing breaks the combo
    gs->ghostMino = copyMino(gs->mino);
    hardDrop(gs);
    CHECK(gs->combo == 0);
    CHECK(gs->comboSent == 0);
    freeGame(gs);
}

void test_big_combo_sent_exceeds_thunder_threshold(void) {
    GameState *gs = makeGame();
    Board *board = gs->boards->leftBoard;
    int width = gs->settings->GridWidth;
    gs->piecesPlaced = 1;
    getBlock(board, 0, 10)->occupied = true; // stray block: not a perfect clear
    for (int c = 0; c < 3; c++) { // three tetrises: 4 + 6 + 8 = 18 attack in the combo
        for (int y = 20; y < 24; y++)
            for (int x = 0; x < width; x++) getBlock(board, x, y)->occupied = true;
        clearLines(gs);
    }
    CHECK(gs->combo == 3);
    CHECK(gs->comboSent == 18);
    CHECK(gs->comboSent > 10); // thunder would fire when this combo breaks
    freeGame(gs);
}

static void spawnTestO(GameState *gs) {
    gs->mino = spawnO(gs->boards->leftBoard);
    gs->mino->anchor->x = 4; gs->mino->anchor->y = 20;
    gs->mino->block1->x = 5; gs->mino->block1->y = 20;
    gs->mino->block2->x = 4; gs->mino->block2->y = 21;
    gs->mino->block3->x = 5; gs->mino->block3->y = 21;
    gs->ghostMino = copyMino(gs->mino);
}

void test_input_queue_applies_move_and_rotate_same_tick(void) {
    GameState *gs = makeGame();
    spawnTestO(gs);
    gs->inputQueue[0] = INPUT_MOVE_LEFT;
    gs->inputQueue[1] = INPUT_ROTATE_RIGHT;
    gs->inputQueueLen = 2;
    processInputsFixed(gs, FIXED_DT);
    CHECK(gs->mino->anchor->x == 3);       // move applied
    CHECK(gs->inputLogLen == 2);           // both presses logged (rotation included)
    CHECK(gs->inputQueueLen == 0);         // queue drained
    freeGame(gs);
}

void test_hard_drop_buffered_during_countdown_then_fires(void) {
    GameState *gs = makeGame();
    spawnTestO(gs);
    gs->countdown = 1.0f;
    gs->inputQueue[0] = INPUT_HARD_DROP;
    gs->inputQueueLen = 1;
    processInputsFixed(gs, FIXED_DT);
    CHECK(gs->piecesPlaced == 0);          // blocked: buffered, not dropped
    CHECK(gs->inputBufferLen == 1);
    gs->countdown = 0.0f;
    processInputsFixed(gs, FIXED_DT);
    CHECK(gs->piecesPlaced == 1);          // fired once legal
    CHECK(gs->inputBufferLen == 0);
    freeGame(gs);
}

void test_buffered_press_expires(void) {
    GameState *gs = makeGame();
    spawnTestO(gs);
    gs->countdown = 999.0f; // never becomes legal
    gs->inputQueue[0] = INPUT_HARD_DROP;
    gs->inputQueueLen = 1;
    processInputsFixed(gs, FIXED_DT);
    CHECK(gs->inputBufferLen == 1);
    for (int i = 0; i < 60; i++) processInputsFixed(gs, FIXED_DT); // 0.25s > 0.10s buffer
    CHECK(gs->inputBufferLen == 0);
    CHECK(gs->piecesPlaced == 0);
    freeGame(gs);
}

void test_das_runs_at_fixed_step_to_wall(void) {
    GameState *gs = makeGame();
    spawnTestO(gs);
    gs->leftHeld = true;
    for (int i = 0; i < 240; i++) processInputsFixed(gs, FIXED_DT); // 1s of fixed steps
    CHECK(gs->mino->anchor->x == 0); // DAS edge carried it to the wall
    CHECK(gs->dasFired);
    freeGame(gs);
}

void test_graphics_presets_apply_expected_values(void) {
    Settings *s = createSettingsStruct();
    setDefaultSettings(s);
    CHECK(s->GraphicsPreset == 3); // High by default

    applyGraphicsPreset(s, 0); // Minimal
    CHECK(s->GlowEnabled == 0 && s->ParticlesEnabled == 0 && s->ShakeEnabled == 0);
    CHECK(s->BloomScale == 0.0f && s->ParticleScale == 0.0f && s->VignetteStrength == 0.0f);
    CHECK(s->FrameRate == 60);

    applyGraphicsPreset(s, 1); // Low
    CHECK(s->GlowEnabled == 1 && s->ParticlesEnabled == 1 && s->ShakeEnabled == 1);
    CHECK(s->BloomScale == 0.5f && s->ParticleScale == 0.5f);
    CHECK(s->FrameRate == 120);

    applyGraphicsPreset(s, 2); // Medium
    CHECK(s->BloomScale == 0.75f && s->FrameRate == 144);

    applyGraphicsPreset(s, 3); // High
    CHECK(s->GlowEnabled == 1 && s->BloomScale == 1.0f && s->VignetteStrength == 0.32f);
    CHECK(s->ShakeScale == 1.0f && s->ParticleScale == 1.0f && s->FrameRate == 240);

    applyGraphicsPreset(s, 4); // Custom: leaves everything untouched
    applyGraphicsPreset(s, 3);
    applyGraphicsPreset(s, 4);
    CHECK(s->BloomScale == 1.0f && s->FrameRate == 240 && s->GraphicsPreset == 4);

    // persisted
    saveSettings(s, "/tmp/test_preset_settings.txt");
    Settings *s2 = createSettingsStruct();
    loadSettings(s2, "/tmp/test_preset_settings.txt");
    CHECK(s2->GraphicsPreset == 4);
    freeSettings(s);
    freeSettings(s2);
}

void test_bag_refreshes_after_seven_pieces(void) {
    GameState *gs = makeGame();
    spawnTestO(gs);
    for (int i = 0; i < 20; i++) { // well past one 7-bag
        spawnMino(gs); // hard-drops current piece and draws the next
        CHECK(gs->mino != NULL);
    }
    CHECK(gs->piecesPlaced == 20);
    freeGame(gs);
}
