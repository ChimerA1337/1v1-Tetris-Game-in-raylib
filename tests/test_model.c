#include "test.h"
#include "model/surge.h"
#include "view/theme.h"
#include "model/gameState.h"
#include "model/tetorisuLogic.h"
#include "model/minos.h"
#include "model/randomizer.h"
#include "model/board.h"
#include "view/block.h"
#include "view/preview.h"
#include "view/hold.h"
#include "shared/settings.h"
#include "shared/definitions.h"
#include "shared/characters.h"
#include "shared/spells.h"
#include "model/abilities.h"
#include "model/lineSends.h"
#include "controller/input.h"
#include "controller/selfplay.h"
#include "net/network.h"
#include "view/menu.h"
#include "view/particles.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "model/rotation.h"
#include "model/replay.h"
#include "model/bot.h"
#include "shared/audio.h"
#include "shared/characters.h"
static GameState *makeGame(void) {
    GameState *gs = malloc(sizeof(GameState));
    memset(gs, 0, sizeof(GameState));
    surgeReset(gs);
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
    gs->botWeights.tetorisu = 3.0;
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
    gs->actionTextRarity = 0;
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
    gs->frameIndex = 0;
    replayReset(gs, 0);
    gs->spawnAnchorX = 0;
    gs->spawnRotation = 0;
    gs->dasFired = false;
    gs->slowDropTimer = 0;
    gs->DAStimer = 0;
    gs->characterId = 0;
    gs->abilityCharge = 0;
    undoReset(gs);
    gs->undoFxActive = false;
    gs->undoFxTimer = 0;
    gs->zoneActive = false;
    gs->zoneTimer = 0;
    gs->zoneLines = 0;
    gs->zenBankSerial = gs->zenBankCount = 0;
    gs->zenReleaseSerial = gs->zenReleaseLines = gs->zenReleaseSent = 0;
    gs->remoteZenKnown = gs->remoteZenActive = false;
    gs->remoteZenLines = 0;
    gs->remoteZenFrac = 0;
    gs->attackTotal = 0;
    gs->bestClearRank = 0;
    gs->zenFlashTimer = 0;
    gs->zenTimer = 0;
    gs->theoryFxActive = false;
    gs->theoryFxTimer = 0;
    gs->theoryFxCount = 0;
    gs->theoryFxLanded = 0;
    gs->theoryStallTimer = 0;
    gs->doubleTBag = false;
    gs->cooldownA = gs->cooldownS = gs->cooldownD = 0;
    gs->spikeTimer = 0;
    gs->lastTSpinAnchorX = -1;
    gs->menuState = NULL;
    gs->account = NULL;
    gs->botCharacterId = 0;
    gs->botPlan = NULL;
    gs->botWeights.mistakeRate = 0;
    gs->botWeights.garbageReaction = 0;
    gs->botWeights.ignoreStamina = 0;
    gs->botWeights.attack = 0;
    gs->botWeights.strategy = 0;
    gs->botWeights.staminaPace = 0;
    gs->botWeights.thinkJitter = 0;
    gs->botWeights.tSlot = 0;
    gs->botInterval = 0;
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
GameState *makeTestGame(void) { return makeGame(); }
void freeTestGame(GameState *gs) { freeGame(gs); }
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
    CHECK(getBlock(gs->boards->leftBoard, 0, 0)->color.r == THEME_WELL_FADE.r);
    CHECK(getBlock(gs->boards->leftBoard, 0, BUFFER_ROWS)->color.r == THEME_WELL.r);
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
        getBlock(board, x, 5)->color = THEME_WELL_FADE;
    }
    clearLines(gs);
    for (int x = 0; x < width; x++) {
        for (int y = 0; y < board->yBlocks; y += (y < BUFFER_ROWS ? 1 : board->yBlocks)) {
            Block *b = getBlock(board, x, y);
            if (b->occupied) continue;
            if (y < BUFFER_ROWS) CHECK(b->color.r == THEME_WELL_FADE.r);
            else CHECK(b->color.r == THEME_WELL.r);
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
    CHECK(gs->pendingSpinType == MinoT);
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
    CHECK(strstr(gs->actionText, "tamaya") != NULL);
    CHECK(gs->pendingSpinType == -1);
    freeGame(gs);
}
void test_perfect_clear_detected(void) {
    GameState *gs = makeGame();
    gs->actionText[0] = '\0'; gs->actionTextAge = 0; gs->pendingSpinType = -1;
    Board *board = gs->boards->leftBoard;
    int width = gs->settings->GridWidth;
    for (int x = 0; x < width; x++) getBlock(board, x, 23)->occupied = true;
    gs->piecesPlaced = 1;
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
    CHECK(gs->linesSent == 8);
    freeGame(gs);
}
void test_no_perfect_clear_at_game_start(void) {
    GameState *gs = makeGame();
    resetGame(gs);
    Board *board = gs->boards->leftBoard;
    int width = gs->settings->GridWidth;
    for (int x = 0; x < width; x++) getBlock(board, x, 23)->occupied = true;
    clearLines(gs);
    CHECK(strcmp(gs->actionText, "single") == 0);
    CHECK(gs->linesSent == 0);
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
    CHECK(gs->linesSent == 0);
    resetGame(gs);
    CHECK(gs->piecesPlaced == 0);
    CHECK(gs->linesCleared == 0);
    CHECK(gs->linesSent == 0);
    CHECK(gs->finesseErrors == 0);
    CHECK(gs->elapsedTime == 0);
    freeGame(gs);
}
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
    CHECK(gs->finesseErrors == 0);
    CHECK(gs->inputLogLen == 2);
    commitMinoToBoard(gs);
    CHECK(gs->finesseErrors == 0);
    CHECK(gs->inputLogLen == 0);
    freeGame(gs);
}
void test_finesse_noop_input_counted_at_placement(void) {
    GameState *gs = makeGame();
    setupO(gs);
    gs->mino->anchor->x = 0; gs->mino->anchor->y = 20;
    gs->mino->block1->x = 1; gs->mino->block1->y = 20;
    gs->mino->block2->x = 0; gs->mino->block2->y = 21;
    gs->mino->block3->x = 1; gs->mino->block3->y = 21;
    applyAndLogInput(gs, moveLeft, FINESSE_LEFT, true);
    CHECK(gs->inputLogLen == 1);
    CHECK(gs->inputLogEffective[0] == 0);
    CHECK(gs->finesseErrors == 0);
    commitMinoToBoard(gs);
    CHECK(gs->finesseErrors == 1);
    freeGame(gs);
}
void test_finesse_extra_inputs_counted(void) {
    GameState *gs = makeGame();
    setupO(gs);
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
    applyAndLogInput(gs, rotateRight, FINESSE_ROTATE_RIGHT, true);
    commitMinoToBoard(gs);
    CHECK(gs->finesseErrors == 0);
    freeMino(gs->mino);
    gs->mino = spawnT(gs->boards->leftBoard);
    freeMino(gs->ghostMino);
    gs->ghostMino = copyMino(gs->mino);
    beginMinoTracking(gs);
    applyAndLogInput(gs, rotateRight, FINESSE_ROTATE_RIGHT, true);
    applyAndLogInput(gs, rotateRight, FINESSE_ROTATE_RIGHT, true);
    applyAndLogInput(gs, rotateRight, FINESSE_ROTATE_RIGHT, true);
    commitMinoToBoard(gs);
    CHECK(gs->finesseErrors == 2);
    freeGame(gs);
}
void test_finesse_o_rotation_is_noop_error(void) {
    GameState *gs = makeGame();
    setupO(gs);
    applyAndLogInput(gs, rotateRight, FINESSE_ROTATE_RIGHT, true);
    CHECK(gs->inputLogEffective[0] == 0);
    commitMinoToBoard(gs);
    CHECK(gs->finesseErrors == 1);
    freeGame(gs);
}
void test_arr_default_zero_and_round_trip(void) {
    Settings *s = createSettingsStruct();
    setDefaultSettings(s);
    CHECK(s->Arr == 0.0f);
    CHECK(s->FinesseSound == 0);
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
void test_das_arr_zero_stays_edge_while_held(void) {
    GameState *gs = makeGame();
    gs->settings->Das = 0.5f;
    gs->settings->Arr = 0.0f;
    for (int i = 0; i < 3; i++) CHECK(updateDas(gs, 0.125f) == DAS_NONE);
    CHECK(updateDas(gs, 0.125f) == DAS_EDGE);
    for (int i = 0; i < 8; i++) CHECK(updateDas(gs, 0.125f) == DAS_EDGE);
    resetDas(gs);
    CHECK(updateDas(gs, 0.125f) == DAS_NONE);
    freeGame(gs);
}
void test_das_arr_zero_reedges_while_held_after_rotate_and_kick(void) {
    GameState *gs = makeGame();
    gs->settings->Das = 0.0f;
    gs->settings->Arr = 0.0f;
    gs->mino = spawnT(gs->boards->leftBoard);
    gs->ghostMino = copyMino(gs->mino);
    beginMinoTracking(gs);
    gs->rightHeld = true;
    processInputsFixed(gs, FIXED_DT);
    CHECK(gs->dasFired);
    gs->inputQueue[0] = INPUT_ROTATE_RIGHT;
    gs->inputQueueLen = 1;
    processInputsFixed(gs, FIXED_DT);
    int xEdge = gs->mino->anchor->x;
    dasRightToEdge(gs);
    CHECK(gs->mino->anchor->x == xEdge);
    moveMinoX(gs->mino, -2);
    processInputsFixed(gs, FIXED_DT);
    CHECK(gs->mino->anchor->x == xEdge);
    freeGame(gs);
}
void test_das_arr_zero_new_piece_edges_immediately_after_hard_drop(void) {
    GameState *gs = makeGame();
    gs->settings->Das = 0.0f;
    gs->settings->Arr = 0.0f;
    gs->mino = spawnO(gs->boards->leftBoard);
    gs->ghostMino = copyMino(gs->mino);
    beginMinoTracking(gs);
    gs->rightHeld = true;
    processInputsFixed(gs, FIXED_DT);
    int xEdge = gs->mino->anchor->x;
    CHECK(xEdge == gs->settings->GridWidth - 2);
    gs->inputQueue[0] = INPUT_HARD_DROP;
    gs->inputQueueLen = 1;
    processInputsFixed(gs, FIXED_DT);
    CHECK(gs->piecesPlaced == 1);
    CHECK(gs->mino != NULL);
    int xAfter = gs->mino->anchor->x;
    CHECK(xAfter >= gs->settings->GridWidth - 4);
    dasRightToEdge(gs);
    CHECK(gs->mino->anchor->x == xAfter);
    freeGame(gs);
}
void test_das_arr_zero_repeated_edge_not_finesse_error(void) {
    GameState *gs = makeGame();
    gs->settings->Das = 0.0f;
    gs->settings->Arr = 0.0f;
    setupO(gs);
    gs->rightHeld = true;
    for (int i = 0; i < 10; i++) processInputsFixed(gs, FIXED_DT);
    commitMinoToBoard(gs);
    CHECK(gs->finesseErrors == 0);
    freeGame(gs);
}
void test_auto_repeat_move_sound_is_rate_limited(void) {
    GameState *gs = makeGame();
    setupO(gs);
    moveLeft(gs);
    moveLeft(gs);
    int start = sfxRequestCount(SFX_MOVE);
    gs->moveSfxGap = 1.0f;
    applyAndLogInput(gs, moveRight, FINESSE_DAS_RIGHT, true);
    CHECK(sfxRequestCount(SFX_MOVE) == start + 1);
    gs->moveSfxGap += 0.01f;
    applyAndLogInput(gs, moveRight, FINESSE_DAS_RIGHT, true);
    CHECK(sfxRequestCount(SFX_MOVE) == start + 1);
    gs->moveSfxGap += 0.05f;
    applyAndLogInput(gs, moveRight, FINESSE_DAS_RIGHT, true);
    CHECK(sfxRequestCount(SFX_MOVE) == start + 2);
    applyAndLogInput(gs, moveLeft, FINESSE_LEFT, true);
    CHECK(sfxRequestCount(SFX_MOVE) == start + 3);
    int rotates = sfxRequestCount(SFX_ROTATE);
    applyAndLogInput(gs, rotateRight, FINESSE_ROTATE_RIGHT, true);
    CHECK(sfxRequestCount(SFX_ROTATE) == rotates);
    freeGame(gs);
}
void test_das_release_resets_held_das(void) {
    GameState *gs = makeGame();
    gs->settings->Das = 0.0f;
    gs->settings->Arr = 0.0f;
    setupO(gs);
    gs->rightHeld = true;
    processInputsFixed(gs, FIXED_DT);
    CHECK(gs->dasFired);
    gs->rightHeld = false;
    processInputsFixed(gs, FIXED_DT);
    CHECK(!gs->dasFired);
    freeGame(gs);
}
void test_das_arr_positive_steps_one_cell_per_arr(void) {
    GameState *gs = makeGame();
    gs->settings->Das = 0.5f;
    gs->settings->Arr = 0.25f;
    for (int i = 0; i < 3; i++) CHECK(updateDas(gs, 0.125f) == DAS_NONE);
    CHECK(updateDas(gs, 0.125f) == DAS_STEP);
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
    CHECK(gs->mino->anchor->x == width - 2);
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
    applyAndLogInput(gs, rotateRight, FINESSE_ROTATE_RIGHT, true);
    commitMinoToBoard(gs);
    CHECK(gs->finesseErrors == 1);
    freeGame(gs);
}
void test_theme_colors_and_removed_color_keys(void) {
    // W-116 piece hues come from the theme (W-119: not a setting any more)
    CHECK(getMinoColor(MinoI).r == 0x4F && getMinoColor(MinoI).g == 0xD8 && getMinoColor(MinoI).b == 0xF0);
    CHECK(getMinoColor(MinoO).r == 0xF7 && getMinoColor(MinoO).g == 0xD0);
    CHECK(getMinoColor(MinoT).r == 0xB3 && getMinoColor(MinoT).b == 0xE6);
    CHECK(getMinoColor(MinoL).r == 0xF5 && getMinoColor(MinoL).g == 0x9A);
    CHECK(getMinoColor(MinoJ).r == 0x4C && getMinoColor(MinoJ).b == 0xF0);
    CHECK(getMinoColor(MinoS).r == 0x5E && getMinoColor(MinoS).g == 0xD1);
    CHECK(getMinoColor(MinoZ).r == 0xF0 && getMinoColor(MinoZ).g == 0x52);
    CHECK(THEME_GARBAGE.r == 0x4A && THEME_GARBAGE.g == 0x4F && THEME_GARBAGE.b == 0x68);
    // an old settings file with the removed keys still loads; the keys are ignored
    FILE *f = fopen("/tmp/test_old_color_settings.txt", "w");
    fprintf(f, "BlockSize=27\nBoardOutlineThickness=4.00\nBoardlineThickness=7.00\n"
               "BoardColorR=9\nTopRowsColorG=9\nOutlineColorB=9\nBoardEdgeColorA=9\nGarbageColorR=255\n"
               "MinoColorIR=12\nMinoColorZB=34\nAdvanced=1\nDas=0.25\n");
    fclose(f);
    Settings *s = createSettingsStruct();
    loadSettings(s, "/tmp/test_old_color_settings.txt");
    CHECK(s->BlockSize == 27);
    CHECK(fabsf(s->Das - 0.25f) < 0.001f);
    saveSettings(s, "/tmp/test_old_color_settings_out.txt");
    f = fopen("/tmp/test_old_color_settings_out.txt", "r");
    char line[128];
    bool stale = false, hasBlock = false;
    while (f != NULL && fgets(line, sizeof(line), f)) {
        if (strstr(line, "Color") || strstr(line, "Thickness")) stale = true;
        if (strncmp(line, "BlockSize=27", 12) == 0) hasBlock = true;
    }
    if (f != NULL) fclose(f);
    CHECK(!stale);  // removed keys are never written again
    CHECK(hasBlock);
    freeSettings(s);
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
    CHECK(fabsf(j.garbageInterval - 3.0f) < 0.001f && fabsf(j.garbageDrainInterval - 2.5f) < 0.001f);
    CharacterDef chars[MAX_CHARACTERS];
    int n = loadCharacters(chars, MAX_CHARACTERS);
    bool found = false;
    for (int i = 0; i < n; i++) if (chars[i].characterId == CHARACTER_JIAWEI) found = true;
    CHECK(found);
}
void test_forget_the_theory_places_three_pieces_on_own_board_only(void) {
    GameState *gs = makeGame();
    gs->characterId = CHARACTER_JIAWEI;
    resetGame(gs);
    CHECK(gs->theoryFxActive);
    CHECK(gs->theoryFxCount == FORGET_THEORY_PIECES);
    CHECK(countOccupied(gs->boards->leftBoard) == 0);
    tickCharacterAbilities(gs, THEORY_FX_DURATION / 2);
    CHECK(gs->theoryFxActive);
    CHECK(countOccupied(gs->boards->leftBoard) == 0);
    tickCharacterAbilities(gs, THEORY_FX_DURATION);
    CHECK(!gs->theoryFxActive);
    CHECK(countOccupied(gs->boards->leftBoard) == FORGET_THEORY_PIECES * 4);
    CHECK(countOccupied(gs->boards->rightBoard) == 0);
    freeGame(gs);
    gs = makeGame();
    resetGame(gs);
    CHECK(!gs->theoryFxActive);
    tickCharacterAbilities(gs, THEORY_FX_DURATION);
    CHECK(countOccupied(gs->boards->leftBoard) == 0);
    freeGame(gs);
}
// W-350: the undo flash marks where the undone piece sat, then fades.
void test_undo_ability_reverts_last_piece(void) {
    GameState *gs = makeGame();
    gs->characterId = CHARACTER_JIAWEI;
    resetGameSeeded(gs, 21);
    gs->theoryFxActive = false;
    gs->theoryFxCount = 0;
    int type = gs->mino->minoType;
    spawnMino(gs);
    CHECK(countOccupied(gs->boards->leftBoard) == 4);
    int cells[4][2];
    memcpy(cells, gs->lastPlacedCells, sizeof(cells));
    CHECK(tryUndo(gs));
    CHECK(countOccupied(gs->boards->leftBoard) == 0);
    CHECK(gs->mino != NULL && (int)gs->mino->minoType == type);
    CHECK(gs->undoFxActive);
    CHECK(gs->undoFxTimer == UNDO_FX_DURATION);
    for (int i = 0; i < 4; i++) {
        CHECK(gs->undoFxCells[i][0] == cells[i][0]);
        CHECK(gs->undoFxCells[i][1] == cells[i][1]);
    }
    tickCharacterAbilities(gs, UNDO_FX_DURATION / 2);
    CHECK(gs->undoFxActive);
    tickCharacterAbilities(gs, UNDO_FX_DURATION);
    CHECK(!gs->undoFxActive);
    // no cooldown: two locks, two undos back to back
    spawnMino(gs);
    spawnMino(gs);
    CHECK(tryUndo(gs) && tryUndo(gs));
    CHECK(countOccupied(gs->boards->leftBoard) == 0);
    freeGame(gs);
}
void test_charge_builds_from_attack_sent_not_lines_cleared(void) {
    GameState *gs = makeGame();
    gs->damageMultiplier = 1.0f;
    Board *board = gs->boards->leftBoard;
    int width = gs->settings->GridWidth;
    for (int y = 20; y < 24; y++)
        for (int x = 0; x < width; x++) getBlock(board, x, y)->occupied = true;
    clearLines(gs);
    CHECK(gs->linesSent == 4);
    CHECK(gs->abilityCharge == 4.0f);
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
    Board *board = gs->boards->leftBoard;
    int width = gs->settings->GridWidth;
    for (int x = 0; x < width; x++) getBlock(board, x, 23)->occupied = true;
    int sentBefore = gs->linesSent;
    CHECK(gs->zenFlashTimer == ZEN_FLASH_DURATION);
    CHECK(clearLines(gs) == 1);
    CHECK(gs->zoneLines == 1);
    for (int x = 0; x < width; x++) {  // the row sank to the bottom as a zen line
        Color c = getBlock(board, x, 23)->color;
        CHECK(getBlock(board, x, 23)->occupied && c.r == THEME_ZEN_ROW.r && c.g == THEME_ZEN_ROW.g && c.b == THEME_ZEN_ROW.b);
    }
    CHECK(countOccupied(board) == width);
    CHECK(gs->linesSent == sentBefore);
    CHECK(gs->abilityCharge == 0.0f);
    CHECK(clearLines(gs) == 0);
    CHECK(gs->zoneLines == 1);
    CHECK(tryZen(gs));
    CHECK(!gs->zoneActive && gs->zoneLines == 0);
    CHECK(countOccupied(board) == 0);
    CHECK(gs->linesSent == sentBefore + (int)lround(1 * 0.8));
    CHECK(gs->abilityCharge == 0);   // the release adds no charge
    SpellDef ult;
    CHECK(findSpell(CHARACTER_JIAWEI, "ult", &ult));
    CHECK(strcmp(gs->actionText, ult.spellName) == 0);
    freeGame(gs);
}
void test_zen_zone_lines_cancel_then_leave_the_store(void) {
    GameState *gs = makeGame();
    resetGame(gs);
    gs->zoneActive = true;
    gs->zoneLines = 0;
    gs->linesToRecieve = 1;
    Board *board = gs->boards->leftBoard;
    for (int y = 22; y < 24; y++)
        for (int x = 0; x < gs->settings->GridWidth; x++) getBlock(board, x, y)->occupied = true;
    clearLines(gs);
    CHECK(gs->linesToRecieve == 0);
    CHECK(gs->zoneLines == 1);
    CHECK(gs->linesSent == 0);
    freeGame(gs);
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
    gs->zoneTimer = ZONE_DURATION;
    Board *board = gs->boards->leftBoard;
    int width = gs->settings->GridWidth, h = board->yBlocks;
    // 17 zen lines already banked: the field is the 3 visible rows above them
    gs->zoneLines = ZONE_MAX_LINES - 3;
    for (int y = h - gs->zoneLines; y < h; y++)
        for (int x = 0; x < width; x++) { getBlock(board, x, y)->occupied = true; getBlock(board, x, y)->color = THEME_ZEN_ROW; }
    int top = h - gs->zoneLines - 1;
    for (int x = 0; x < width; x++) getBlock(board, x, top)->occupied = true;
    clearLines(gs);
    CHECK(gs->zoneLines == ZONE_MAX_LINES - 2);
    CHECK(gs->zoneActive);
    top = h - gs->zoneLines - 1;
    for (int y = top - 1; y <= top; y++)
        for (int x = 0; x < width; x++) getBlock(board, x, y)->occupied = true;
    int sentBefore = gs->linesSent;
    clearLines(gs);
    // the 20th line fills the field: Zen releases at once with the cap
    CHECK(!gs->zoneActive);
    CHECK(gs->zenReleaseLines == ZONE_MAX_LINES);
    CHECK(gs->linesSent == sentBefore + ZONE_MAX_LINES);
    CHECK(countOccupied(board) == 0);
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
    CHECK(gs->zoneActive);
    tickCharacterAbilities(gs, 0.2f);
    CHECK(!gs->zoneActive);
    CHECK(gs->linesSent == sentBefore + 4);
    freeGame(gs);
}
void test_zen_state_passive_stacks_every_30s(void) {
    GameState *gs = makeGame();
    gs->characterId = CHARACTER_JIAWEI;
    gs->damageMultiplier = 0.8f;
    gs->defenceMultiplier = 1.2f;
    tickCharacterAbilities(gs, 29.0f);
    CHECK(fabsf(gs->damageMultiplier - 0.8f) < 0.0001f);
    tickCharacterAbilities(gs, 1.0f);
    CHECK(fabsf(gs->damageMultiplier - 0.85f) < 0.0001f);
    CHECK(fabsf(gs->defenceMultiplier - 1.25f) < 0.0001f);
    tickCharacterAbilities(gs, 30.0f);
    CHECK(fabsf(gs->damageMultiplier - 0.90f) < 0.0001f);
    CHECK(fabsf(gs->defenceMultiplier - 1.30f) < 0.0001f);
    freeGame(gs);
}
void test_abilities_ignored_for_custom_characters(void) {
    GameState *gs = makeGame();
    gs->abilityCharge = 1000.0f;
    CHECK(!tryZen(gs));
    CHECK(!tryUndo(gs));
    tickCharacterAbilities(gs, 60.0f);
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
    CHECK(fabsf(l.garbageInterval - 3.0f) < 0.001f && fabsf(l.garbageDrainInterval - 5.0f) < 0.001f);
}
void test_lisa_double_t_bag(void) {
    Bags *bags = createBagsDoubleT(true);
    CHECK(bags->size == BAG_SIZE);
    CHECK(bags->lisaBag && bags->bagsUsed == 0);
    int refreshes = 0, tEarly = 0;
    while (refreshes < 3) {
        CHECK(bags->size == BAG_SIZE);
        int m = getNextMino(bags->bag1, bags->size);
        if (m == 0) { refreshBags(bags); refreshes++; continue; }
        if (m == T_MINO) tEarly++;
    }
    CHECK(tEarly == 3);
    CHECK(bags->size == BAG_SIZE + 1);
    int tCount = 0;
    for (int i = 0; i < bags->size; i++) if (bags->bag1[i] == T_MINO) tCount++;
    for (int i = 0; i < bags->size; i++) if (bags->bag2[i] == T_MINO) tCount++;
    CHECK(tCount == 3);
    freeBags(bags);
    bags = createBagsDoubleT(false);
    CHECK(bags->size == BAG_SIZE && !bags->lisaBag);
    refreshBags(bags);
    CHECK(bags->size == BAG_SIZE);
    freeBags(bags);
}
void test_lisa_bag_switch_keeps_preview_queue(void) {
    Bags *bags = createBagsDoubleT(true);
    int refreshes = 0;
    int before[BAG_SIZE];
    while (refreshes < 3) {
        int m = getNextMino(bags->bag1, bags->size);
        if (m == 0) {
            if (refreshes == 2) {
                for (int i = 0; i < BAG_SIZE; i++) before[i] = peekBag(bags, i);
                refreshBags(bags);
                refreshes++;
                CHECK(bags->size == BAG_SIZE + 1);
                int kept = 0;
                for (int i = 0; i < bags->size; i++) if (bags->bag1[i] != 0) kept++;
                CHECK(kept == BAG_SIZE);
                for (int i = 0; i < BAG_SIZE; i++) CHECK(peekBag(bags, i) == before[i]);
                for (int i = 0; i < BAG_SIZE; i++)
                    CHECK(getNextMino(bags->bag1, bags->size) == before[i] + 1);
                break;
            }
            refreshBags(bags);
            refreshes++;
            continue;
        }
    }
    freeBags(bags);
}
void test_lisa_spike_boosts_tspin_only(void) {
    GameState *gs = makeGame();
    gs->characterId = CHARACTER_LISA;
    gs->damageMultiplier = 1.0f;
    gs->abilityCharge = SPIKE_COST;
    CHECK(tryAbility(gs, 1));
    CHECK(gs->spikeTimer == SPIKE_DURATION && gs->abilityCharge == 0.0f);
    Board *board = gs->boards->leftBoard;
    int width = gs->settings->GridWidth;
    gs->pendingSpinType = MinoT;
    for (int x = 0; x < width; x++) getBlock(board, x, 23)->occupied = true;
    clearLines(gs);
    CHECK(gs->linesSent == 3);
    gs->pendingSpinType = -1;
    gs->combo = 0;
    gs->comboSent = 0;
    for (int x = 0; x < width; x++) getBlock(board, x, 23)->occupied = true;
    clearLines(gs);
    CHECK(gs->linesSent == 3 + 0);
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
    gs->pendingSpinType = MinoT;
    gs->combo = 0; gs->abilityCharge = 0;
    for (int x = 0; x < width; x++) getBlock(board, x, 23)->occupied = true;
    clearLines(gs);
    CHECK(gs->lastTSpinAnchorX == 4);
    CHECK(gs->abilityCharge == 2.0f);
    gs->pendingSpinType = MinoT;
    gs->combo = 0; gs->abilityCharge = 0;
    for (int x = 0; x < width; x++) getBlock(board, x, 23)->occupied = true;
    clearLines(gs);
    CHECK(gs->abilityCharge == 2.0f + TSPIN_STREAK_CHARGE);
    gs->mino->anchor->x = 6;
    gs->pendingSpinType = MinoT;
    gs->combo = 0; gs->abilityCharge = 0;
    for (int x = 0; x < width; x++) getBlock(board, x, 23)->occupied = true;
    clearLines(gs);
    CHECK(gs->abilityCharge == 2.0f);
    CHECK(gs->lastTSpinAnchorX == 6);
    gs->doubleTBag = true;
    for (int x = 0; x < width; x++) getBlock(board, x, 22)->occupied = true;
    gs->abilityCharge = CLEANSTACK_COST;
    CHECK(countOccupied(board) > 0);
    CHECK(tryAbility(gs, 2));
    CHECK(countOccupied(board) == 0);
    CHECK(gs->abilityCharge == 0.0f && gs->cooldownD == CLEANSTACK_COOLDOWN);
    CHECK(gs->bags->size == BAG_SIZE);
    CHECK(gs->mino != NULL);
    CHECK(!tryAbility(gs, 2));
    freeGame(gs);
}
void test_lisa_clean_stacking_keeps_queue(void) {
    GameState *gs = makeGame();
    gs->characterId = CHARACTER_LISA;
    gs->mino = spawnT(gs->boards->leftBoard);
    gs->ghostMino = copyMino(gs->mino);
    gs->abilityCharge = 50.0f;
    int before[16];
    for (int i = 0; i < 16; i++) before[i] = peekBag(gs->bags, i);
    Bags *bagsBefore = gs->bags;
    CHECK(tryAbility(gs, 2));
    CHECK(gs->bags == bagsBefore);
    CHECK(gs->bags->size == BAG_SIZE && gs->bags->bagsUsed == 0 && !gs->bags->lisaBag);
    CHECK(gs->mino != NULL && gs->mino->minoType == (MinoType)before[0]);
    for (int i = 0; i < 15; i++) CHECK(peekBag(gs->bags, i) == before[i + 1]);
    freeGame(gs);
}
void test_autolose_when_garbage_reaches_top_buffer_rows(void) {
    GameState *gs = makeGame();
    Board *board = gs->boards->leftBoard;
    int width = gs->settings->GridWidth;
    for (int x = 0; x < width; x++) getBlock(board, x, BUFFER_ROWS)->occupied = true;
    gs->linesToRecieve = 1;
    CHECK(!gs->dead);
    recieveLines(gs);
    CHECK(gs->dead);
    CHECK(gs->linesToRecieve == 0);
    freeGame(gs);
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
    CHECK(playerX < (gs->settings->ScreenWidth - boardW) / 2);
    CHECK(botX > playerX + boardW);
    CHECK(botX - 260 > playerX + boardW);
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
    for (int y = 22; y < 24; y++)
        for (int x = 0; x < width; x++) getBlock(board, x, y)->occupied = true;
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
    CHECK(gs->bags != NULL);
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
    Board *board = gs->boards->leftBoard;
    for (int x = 0; x < board->xBlocks; x++)
        for (int y = 0; y < board->yBlocks; y++)
            getBlock(board, x, y)->occupied = true;
    rotate180(gs);
    CHECK(gs->mino != NULL);
    CHECK(gs->mino->rotation == ROT_0);
    freeGame(gs);
}
void test_stamina_drains_on_placement_and_resets(void) {
    GameState *gs = makeGame();
    resetGame(gs);
    CHECK(gs->stamina == STAMINA_MAX);
    CHECK(gs->garbageTimer == GARBAGE_INTERVAL);
    hardDrop(gs);
    CHECK(gs->stamina == STAMINA_MAX - STAMINA_COST);
    CHECK(gs->piecesPlaced == 1);
    CHECK(STAMINA_REGEN / STAMINA_COST == 2.0f);
    resetGame(gs);
    CHECK(gs->stamina == STAMINA_MAX);
    CHECK(gs->garbageTimer == GARBAGE_INTERVAL);
    freeGame(gs);
}
void test_tetorisu_cancels_one_to_one(void) {
    const int pending[3] = { 6, 4, 3 }, left[3] = { 2, 0, 0 }, sent[3] = { 0, 0, 1 };
    for (int i = 0; i < 3; i++) {
        GameState *gs = makeGame();
        resetGame(gs);
        Board *board = gs->boards->leftBoard;
        getBlock(board, 0, 10)->occupied = true;
        gs->linesToRecieve = pending[i];
        for (int r = 20; r < 24; r++)
            for (int x = 0; x < gs->settings->GridWidth; x++)
                getBlock(board, x, r)->occupied = true;
        clearLines(gs);
        CHECK(gs->linesCleared == 4);
        CHECK(gs->linesToRecieve == left[i]);
        CHECK(gs->linesSent == sent[i]);
        CHECK(gs->comboSent == 4);
        freeGame(gs);
    }
}
void test_tspin_single_cancels_two_garbage_lines(void) {
    GameState *gs = makeGame();
    resetGame(gs);
    Board *board = gs->boards->leftBoard;
    gs->linesToRecieve = 4;
    gs->pendingSpinType = MinoT;
    for (int x = 0; x < gs->settings->GridWidth; x++)
        getBlock(board, x, 23)->occupied = true;
    clearLines(gs);
    CHECK(gs->linesCleared == 1);
    CHECK(gs->linesToRecieve == 2);
    CHECK(gs->linesSent == 0);
    freeGame(gs);
}
void test_normal_clear_cancels_partial_garbage(void) {
    GameState *gs = makeGame();
    resetGame(gs);
    Board *board = gs->boards->leftBoard;
    gs->linesToRecieve = 3;
    for (int y = 22; y < 24; y++)
        for (int x = 0; x < gs->settings->GridWidth; x++)
            getBlock(board, x, y)->occupied = true;
    clearLines(gs);
    CHECK(gs->linesCleared == 2);
    CHECK(gs->linesToRecieve == 2);
    CHECK(gs->linesSent == 0);
    for (int x = 0; x < gs->settings->GridWidth; x++)
        getBlock(board, x, 23)->occupied = true;
    gs->combo = 0;
    clearLines(gs);
    CHECK(gs->linesToRecieve == 2);
    freeGame(gs);
}
void test_garbage_timer_counts_down_when_pending_and_recovers_when_canceled(void) {
    GameState *gs = makeGame();
    resetGame(gs);
    CHECK(gs->garbageTimer == GARBAGE_INTERVAL);
    CHECK(garbageBarFraction(gs) == 0);
    gs->linesToRecieve = 4;
    tickGarbageTimer(gs, 1.5f);
    CHECK(gs->garbageTimer == 1.5f);
    CHECK(garbageBarFraction(gs) == 0.5f);
    tickGarbageTimer(gs, 1.5f);
    CHECK(gs->garbageTimer == 0);
    CHECK(garbageBarFraction(gs) == 1.0f);
    gs->linesToRecieve = 0;
    tickGarbageTimer(gs, gs->garbageDrainInterval / 2);
    CHECK(garbageBarFraction(gs) == 0.5f);
    tickGarbageTimer(gs, gs->garbageDrainInterval / 2);
    CHECK(gs->garbageTimer == gs->garbageInterval);
    CHECK(garbageBarFraction(gs) == 0);
    tickGarbageTimer(gs, 10.0f);
    CHECK(gs->garbageTimer == gs->garbageInterval);
    freeGame(gs);
}
void test_character_save_load_round_trip(void) {
    setCharactersFile("/tmp/tetorisu_test_chars.txt");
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
    // an old roster file knows neither Lisa nor Blank: the predefined ones are appended (W-230)
    CHECK(n == 2 + predefinedCharacterCount());
    CHECK(loaded[2].characterId == CHARACTER_JIAWEI);
    CHECK(loaded[3].characterId == CHARACTER_LISA);
    CHECK(loaded[4].characterId == CHARACTER_BLANK && strcmp(loaded[4].name, "Blank") == 0);
    CHECK(strcmp(loaded[0].name, "Alpha") == 0);
    CHECK(loaded[0].lookahead == 3);
    CHECK(loaded[0].staminaMax == 150.0f);
    CHECK(loaded[0].garbageInterval == 8.0f);
    CHECK(loaded[0].allowHold == 0);
    CHECK(loaded[0].damageMultiplier == 1.5f);
    CHECK(loaded[0].defenceMultiplier == 1.0f);
    CHECK(loaded[1].lookahead == 8);
    setCharactersFile(NULL);
    remove("/tmp/tetorisu_test_chars.txt");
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
    CHECK(gs->previewCol->size == 3);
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
    getBlock(board, 0, 10)->occupied = true;
    for (int y = 20; y < 24; y++)
        for (int x = 0; x < width; x++) getBlock(board, x, y)->occupied = true;
    clearLines(gs);
    CHECK(gs->combo == 1);
    CHECK(gs->linesSent == 4);
    for (int y = 20; y < 24; y++)
        for (int x = 0; x < width; x++) getBlock(board, x, y)->occupied = true;
    clearLines(gs);
    CHECK(gs->combo == 2);
    CHECK(gs->linesSent == 4 + 5);
    freeGame(gs);
}
void test_tetrio_base_table_pinned(void) {
    const int plain[5] = { 0, 0, 1, 2, 4 };
    for (int lines = 1; lines <= 4; lines++) {
        CHECK(attackLines(lines, SPIN_NONE, false, 1, 1.0) == plain[lines]);
        CHECK(attackLines(lines, SPIN_MINI, false, 1, 1.0) == plain[lines]);
    }
    CHECK(attackLines(1, SPIN_FULL, false, 1, 1.0) == 2);
    CHECK(attackLines(2, SPIN_FULL, false, 1, 1.0) == 4);
    CHECK(attackLines(3, SPIN_FULL, false, 1, 1.0) == 6);
    CHECK(attackLines(4, SPIN_NONE, true, 1, 1.0) == 8);
}
void test_non_t_spins_count_as_minis(void) {
    const int types[5] = { MinoS, MinoZ, MinoL, MinoJ, MinoI };
    for (int i = 0; i < 5; i++) {
        GameState *gs = makeGame();
        resetGame(gs);
        Board *board = gs->boards->leftBoard;
        int width = gs->settings->GridWidth;
        getBlock(board, 0, 10)->occupied = true;
        for (int y = 22; y < 24; y++)
            for (int x = 0; x < width; x++) getBlock(board, x, y)->occupied = true;
        gs->pendingSpinType = types[i];
        gs->spinTier = 2;
        clearLines(gs);
        CHECK(gs->linesSent == 1);
        CHECK(strstr(gs->actionText, "-spin double") != NULL);
        freeGame(gs);
    }
    GameState *gs = makeGame();
    resetGame(gs);
    Board *board = gs->boards->leftBoard;
    int width = gs->settings->GridWidth;
    getBlock(board, 0, 10)->occupied = true;
    for (int y = 22; y < 24; y++)
        for (int x = 0; x < width; x++) getBlock(board, x, y)->occupied = true;
    gs->pendingSpinType = MinoT;
    gs->spinTier = 2;
    clearLines(gs);
    CHECK(gs->linesSent == 4);
    for (int y = 22; y < 24; y++)
        for (int x = 0; x < width; x++) getBlock(board, x, y)->occupied = true;
    gs->pendingSpinType = MinoT;
    gs->spinTier = 1;
    gs->combo = 0;
    clearLines(gs);
    CHECK(gs->linesSent == 4 + 1);
    freeGame(gs);
}
void test_perfect_clear_flat_then_blowup(void) {
    CHECK(attackLines(1, SPIN_NONE, true, 1, 1.0) == 8);
    CHECK(attackLines(4, SPIN_NONE, true, 3, 1.0) == 8);
    CHECK(attackLines(2, SPIN_FULL, true, 5, 1.0) == 8);
    CHECK(attackLines(1, SPIN_NONE, true, 6, 1.0) == 28);
    CHECK(attackLines(1, SPIN_NONE, true, 8, 1.0) == 36);
    CHECK(attackLines(1, SPIN_NONE, true, 10, 1.0) == 44);
    CHECK(attackLines(1, SPIN_NONE, true, 6, 0.8) == 22);
    GameState *gs = makeGame();
    resetGame(gs);
    Board *board = gs->boards->leftBoard;
    int width = gs->settings->GridWidth;
    gs->piecesPlaced = 1;
    gs->combo = 5;
    for (int x = 0; x < width; x++) getBlock(board, x, 23)->occupied = true;
    clearLines(gs);
    CHECK(gs->combo == 6);
    CHECK(gs->linesSent == 28);
    freeGame(gs);
}
void test_tetrio_combo_table_pinned(void) {
    GameState *gs = makeGame();
    resetGame(gs);
    Board *board = gs->boards->leftBoard;
    int width = gs->settings->GridWidth;
    getBlock(board, 0, 10)->occupied = true;
    const int singles[11] = { 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 2 };
    for (int x = 0; x <= 10; x++) {
        for (int c = 0; c < width; c++) getBlock(board, c, 23)->occupied = true;
        int before = gs->linesSent;
        clearLines(gs);
        CHECK(gs->combo == x + 1);
        CHECK(gs->linesSent - before == singles[x]);
    }
    CHECK(attackLines(4, SPIN_NONE, false, 5, 1.0) == 8);
    CHECK(attackLines(4, SPIN_NONE, false, 1, 1.0) == 4);
    CHECK(attackLines(2, SPIN_FULL, false, 1, 1.0) == 4);
    CHECK(attackLines(2, SPIN_FULL, false, 3, 1.0) == 6);
    CHECK(attackLines(1, SPIN_NONE, true, 1, 1.0) == 8);
    CHECK(attackLines(2, SPIN_NONE, false, 1, 0.8) == 0);
    CHECK(attackLines(0, SPIN_NONE, false, 7, 1.0) == 0);
    freeGame(gs);
}
void test_damage_multiplier_scales_tetorisu(void) {
    GameState *gs = makeGame();
    resetGame(gs);
    Board *board = gs->boards->leftBoard;
    int width = gs->settings->GridWidth;
    gs->damageMultiplier = 1.5f;
    for (int r = 20; r < 24; r++)
        for (int x = 0; x < width; x++) getBlock(board, x, r)->occupied = true;
    clearLines(gs);
    CHECK(gs->linesCleared == 4);
    CHECK(gs->linesSent == 6);
    freeGame(gs);
}
void test_defence_multiplier_divides_incoming_garbage(void) {
    GameState *gs = makeGame();
    resetGame(gs);
    Board *board = gs->boards->leftBoard;
    int width = gs->settings->GridWidth;
    gs->defenceMultiplier = 1.5f;
    gs->linesToRecieve = 6;
    recieveLines(gs);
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
    CHECK(occupied == width - 1);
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
    clearLines(gs);
    CHECK(strstr(gs->actionText, "combo") == NULL);
    for (int x = 0; x < width; x++) getBlock(board, x, 23)->occupied = true;
    clearLines(gs);
    CHECK(strstr(gs->actionText, "combo x2") != NULL);
    freeGame(gs);
}
void test_hold_with_null_mino_is_safe(void) {
    GameState *gs = makeGame();
    gs->mino = NULL;
    gs->ghostMino = NULL;
    hold(gs);
    holdNoMino(gs);
    spawnGhostMino(gs);
    freeMino(NULL);
    clearMino(NULL, BLACK);
    CHECK(gs->mino == NULL);
    freeGame(gs);
}
void test_bot_stamina_gate(void) {
    GameState *gs = makeGame();
    resetGame(gs);
    CHECK(botHasStamina(gs) == true);
    gs->stamina = STAMINA_COST - 1;
    CHECK(botHasStamina(gs) == false);
    gs->stamina = STAMINA_COST;
    CHECK(botHasStamina(gs) == true);
    freeGame(gs);
}
void test_play_sfx_safe_without_audio_device(void) {
    playSfx(SFX_HOVER);
    playSfx(SFX_CLICK);
    playSfx(SFX_LINE);
    playSfx(SFX_TETORISU);
    playSfx(SFX_TSPIN);
    playSfx(SFX_PLACE);
    playSfx(SFX_SPIN);
    playSfx(SFX_GARBAGE);
    playSfx(SFX_COUNT);
    playSfx(SFX_GO);
    playSfx(SFX_MOVE);
    playSfx(SFX_ROTATE);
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
void test_heuristic_bot_lookahead_bounds(void) {
    GameState *gs = makeGame();
    Board *board = gs->boards->leftBoard;
    for (int la = 0; la <= 10; la += 10) {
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
    for (int i = 0; i < 40; i++) updateParticles(0.05f);
    CHECK(activeParticleCount() == 0);
    CHECK(currentShake() == 0.0f);
    freeGame(gs);
}
void test_no_particles_without_line_clear(void) {
    drainParticles();
    GameState *gs = makeGame();
    clearLines(gs);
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
    CHECK(s->ShakeScale == 0.15f);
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
    tickCharacterAbilities(gs, 1.0f);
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
    getBlock(board, 0, 10)->occupied = true;
    for (int y = 22; y < 24; y++)
        for (int x = 0; x < width; x++) getBlock(board, x, y)->occupied = true;
    clearLines(gs);
    CHECK(gs->comboSent == 1);
    for (int y = 22; y < 24; y++)
        for (int x = 0; x < width; x++) getBlock(board, x, y)->occupied = true;
    clearLines(gs);
    CHECK(gs->comboSent == 2);
    gs->mino = spawnO(gs->boards->leftBoard);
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
    getBlock(board, 0, 10)->occupied = true;
    for (int c = 0; c < 3; c++) {
        for (int y = 20; y < 24; y++)
            for (int x = 0; x < width; x++) getBlock(board, x, y)->occupied = true;
        clearLines(gs);
    }
    CHECK(gs->combo == 3);
    CHECK(gs->comboSent == 4 + 5 + 6);
    CHECK(gs->comboSent > 10);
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
    CHECK(gs->mino->anchor->x == 3);
    CHECK(gs->inputLogLen == 2);
    CHECK(gs->inputQueueLen == 0);
    freeGame(gs);
}
void test_hard_drop_buffered_during_countdown_then_fires(void) {
    GameState *gs = makeGame();
    spawnTestO(gs);
    gs->countdown = 1.0f;
    gs->inputQueue[0] = INPUT_HARD_DROP;
    gs->inputQueueLen = 1;
    processInputsFixed(gs, FIXED_DT);
    CHECK(gs->piecesPlaced == 0);
    CHECK(gs->inputBufferLen == 1);
    gs->countdown = 0.0f;
    processInputsFixed(gs, FIXED_DT);
    CHECK(gs->piecesPlaced == 1);
    CHECK(gs->inputBufferLen == 0);
    freeGame(gs);
}
void test_buffered_press_expires(void) {
    GameState *gs = makeGame();
    spawnTestO(gs);
    gs->countdown = 999.0f;
    gs->inputQueue[0] = INPUT_HARD_DROP;
    gs->inputQueueLen = 1;
    processInputsFixed(gs, FIXED_DT);
    CHECK(gs->inputBufferLen == 1);
    for (int i = 0; i < 60; i++) processInputsFixed(gs, FIXED_DT);
    CHECK(gs->inputBufferLen == 0);
    CHECK(gs->piecesPlaced == 0);
    freeGame(gs);
}
void test_das_runs_at_fixed_step_to_wall(void) {
    GameState *gs = makeGame();
    spawnTestO(gs);
    gs->leftHeld = true;
    for (int i = 0; i < 240; i++) processInputsFixed(gs, FIXED_DT);
    CHECK(gs->mino->anchor->x == 0);
    CHECK(gs->dasFired);
    freeGame(gs);
}
void test_rotate_during_das_applies_within_two_ticks(void) {
    GameState *gs = makeGame();
    gs->settings->Das = 0.16f;
    gs->settings->Arr = 0.0f;
    gs->mino = spawnT(gs->boards->leftBoard);
    gs->ghostMino = copyMino(gs->mino);
    gs->leftHeld = true;
    int T = 10, rotatedAt = -1;
    for (int t = 0; t < 240; t++) {
        if (t == T) queuePress(gs, INPUT_ROTATE_RIGHT);
        processInputsFixed(gs, FIXED_DT);
        if (rotatedAt < 0 && gs->mino->rotation != 0) rotatedAt = t;
    }
    CHECK(rotatedAt >= T && rotatedAt <= T + 2);
    freeGame(gs);
}
void test_rotate_during_soft_drop_applies_same_tick(void) {
    GameState *gs = makeGame();
    gs->mino = spawnT(gs->boards->leftBoard);
    gs->ghostMino = copyMino(gs->mino);
    int yBefore = gs->mino->anchor->y;
    gs->inputQueue[0] = INPUT_SOFT_DROP;
    gs->inputQueue[1] = INPUT_ROTATE_RIGHT;
    gs->inputQueueLen = 2;
    processInputsFixed(gs, FIXED_DT);
    CHECK(gs->mino->rotation == 1);
    CHECK(gs->mino->anchor->y > yBefore);
    freeGame(gs);
}
void test_hold_during_das_applies_within_two_ticks(void) {
    GameState *gs = makeGame();
    gs->settings->Das = 0.16f;
    gs->settings->Arr = 0.0f;
    gs->mino = spawnT(gs->boards->leftBoard);
    gs->ghostMino = copyMino(gs->mino);
    gs->leftHeld = true;
    int T = 10, heldAt = -1;
    for (int t = 0; t < 240; t++) {
        if (t == T) queuePress(gs, INPUT_HOLD);
        processInputsFixed(gs, FIXED_DT);
        if (heldAt < 0 && gs->hold->hasMino) heldAt = t;
    }
    CHECK(heldAt >= T && heldAt <= T + 2);
    freeGame(gs);
}
void test_rotate_during_countdown_is_buffered_then_fires(void) {
    GameState *gs = makeGame();
    gs->mino = spawnT(gs->boards->leftBoard);
    gs->ghostMino = copyMino(gs->mino);
    gs->countdown = 0.05f;
    gs->inputQueue[0] = INPUT_ROTATE_RIGHT;
    gs->inputQueueLen = 1;
    processInputsFixed(gs, FIXED_DT);
    CHECK(gs->mino->rotation == 0);
    CHECK(gs->inputBufferLen == 1);
    for (int i = 0; i < 60 && gs->mino->rotation == 0; i++) {
        gs->countdown = 0.0f;
        processInputsFixed(gs, FIXED_DT);
    }
    CHECK(gs->mino->rotation == 1);
    CHECK(gs->inputBufferLen == 0);
    freeGame(gs);
}
void test_graphics_presets_apply_expected_values(void) {
    Settings *s = createSettingsStruct();
    setDefaultSettings(s);
    CHECK(s->GraphicsPreset == 3);
    applyGraphicsPreset(s, 0);
    CHECK(s->GlowEnabled == 0 && s->ParticlesEnabled == 0 && s->ShakeEnabled == 0);
    CHECK(s->BloomScale == 0.0f && s->ParticleScale == 0.0f && s->VignetteStrength == 0.0f);
    CHECK(s->FrameRate == 60);
    applyGraphicsPreset(s, 1);
    CHECK(s->GlowEnabled == 1 && s->ParticlesEnabled == 1 && s->ShakeEnabled == 1);
    CHECK(s->BloomScale == 0.5f && s->ParticleScale == 0.5f);
    CHECK(s->FrameRate == 120);
    applyGraphicsPreset(s, 2);
    CHECK(s->BloomScale == 0.75f && s->FrameRate == 144);
    applyGraphicsPreset(s, 3);
    CHECK(s->GlowEnabled == 1 && s->BloomScale == 1.0f && s->VignetteStrength == 0.32f);
    CHECK(s->ShakeScale == 1.0f && s->ParticleScale == 1.0f && s->FrameRate == 240);
    applyGraphicsPreset(s, 4);
    applyGraphicsPreset(s, 3);
    applyGraphicsPreset(s, 4);
    CHECK(s->BloomScale == 1.0f && s->FrameRate == 240 && s->GraphicsPreset == 4);
    saveSettings(s, "/tmp/test_preset_settings.txt");
    Settings *s2 = createSettingsStruct();
    loadSettings(s2, "/tmp/test_preset_settings.txt");
    CHECK(s2->GraphicsPreset == 4);
    freeSettings(s);
    freeSettings(s2);
}
void test_remote_lines_sent_delta(void) {
    GameState *gs = makeGame();
    gs->linesToRecieve = 0;
    gs->networkState->lastRemoteLinesSent = 0;
    applyRemoteLinesSent(gs, 4);
    CHECK(gs->linesToRecieve == 4);
    applyRemoteLinesSent(gs, 4);
    CHECK(gs->linesToRecieve == 4);
    applyRemoteLinesSent(gs, 9);
    CHECK(gs->linesToRecieve == 9);
    gs->linesToRecieve = 0;
    gs->networkState->lastRemoteLinesSent = 0;
    gs->networkState->lastRemoteTick = 0;
    gs->networkState->series.phase = MATCH_PLAYING;  // garbage only lands during a round (W-201)
    StateUpdate su;
    memset(&su, 0, sizeof(su));
    NetMessage msg = { MSG_STATE, sizeof(StateUpdate) };
    su.tick = 5; su.linesSent = 5;
    handleNetMessage(gs, &msg, (char *)&su, sizeof(su));
    CHECK(gs->linesToRecieve == 5);
    su.tick = 3; su.linesSent = 3;
    handleNetMessage(gs, &msg, (char *)&su, sizeof(su));
    CHECK(gs->linesToRecieve == 5);
    su.tick = 5; su.linesSent = 5;
    handleNetMessage(gs, &msg, (char *)&su, sizeof(su));
    CHECK(gs->linesToRecieve == 5);
    su.tick = 6; su.linesSent = 7;
    handleNetMessage(gs, &msg, (char *)&su, sizeof(su));
    CHECK(gs->linesToRecieve == 7);
    CHECK(gs->networkState->lastRemoteTick == 6);
    char shortPayload[3] = { 1, 2, 3 };
    NetMessage shortMsg = { MSG_STATE, sizeof(shortPayload) };
    handleNetMessage(gs, &shortMsg, shortPayload, sizeof(shortPayload));
    CHECK(gs->linesToRecieve == 7);
    CHECK(gs->networkState->lastRemoteTick == 6);
    freeGame(gs);
}
// W-277: a new series restarts at round 1, so a late state packet from the
// previous series' round 1 must not land as garbage; the round seed tells them
// apart. Packets from builds without the seed still apply.
void test_stale_state_from_previous_series_is_ignored(void) {
    GameState *gs = makeGame();
    gs->menuState = createMenuState(gs);
    gs->menuState->whichMenu = multiplayerMenu;
    gs->linesToRecieve = 0;
    gs->networkState->lastRemoteLinesSent = 0;
    gs->networkState->lastRemoteTick = 0;
    gs->networkState->series.phase = MATCH_PLAYING;
    gs->networkState->roundSeed = 111;
    StateUpdate su;
    memset(&su, 0, sizeof(su));
    NetMessage msg = { MSG_STATE, sizeof(StateUpdate) };
    su.tick = 900; su.linesSent = 29; su.roundSeed = 222;
    handleNetMessage(gs, &msg, (char *)&su, sizeof(su));
    CHECK(gs->linesToRecieve == 0);
    CHECK(gs->networkState->lastRemoteTick == 0);
    su.tick = 2; su.linesSent = 1; su.roundSeed = 111;
    handleNetMessage(gs, &msg, (char *)&su, sizeof(su));
    CHECK(gs->linesToRecieve == 1);
    su.tick = 3; su.linesSent = 3; su.roundSeed = 999;  // older build: no seed bytes
    NetMessage oldMsg = { MSG_STATE, (uint32_t)STATE_UPDATE_METERS_END };
    handleNetMessage(gs, &oldMsg, (char *)&su, STATE_UPDATE_METERS_END);
    CHECK(gs->linesToRecieve == 3);
    freeMenuState(gs->menuState);
    gs->menuState = NULL;
    freeGame(gs);
}
void test_msg_start_twice_frees_bags_once(void) {
    GameState *gs = makeGame();
    gs->menuState = createMenuState(gs);
    gs->menuState->mpCharMenu->selfChar = CHARACTER_JIAWEI;
    StartPayload seed = { { 0x12, 0x34, 0x06, 0x00 }, 1, 1 };
    NetMessage msg = { MSG_START, sizeof(seed) };
    handleNetMessage(gs, &msg, (char *)&seed, sizeof(seed));
    CHECK(gs->bags != NULL);
    CHECK(gs->menuState->whichMenu == multiplayerMenu);
    CHECK(gs->countdown == 3.0f);
    handleNetMessage(gs, &msg, (char *)&seed, sizeof(seed));
    CHECK(gs->bags != NULL);
    CHECK(gs->menuState->whichMenu == multiplayerMenu);
    CHECK(gs->countdown == 3.0f);
    freeMenuState(gs->menuState);
    freeGame(gs);
}
void test_msg_start_mid_match_frees_mino_and_clears_board(void) {
    GameState *gs = makeGame();
    gs->menuState = createMenuState(gs);
    spawnTestO(gs);
    Board *board = gs->boards->leftBoard;
    for (int x = 0; x < gs->settings->GridWidth; x++)
        getBlock(board, x, gs->settings->GridHeight - 1)->occupied = true;
    CHECK(countOccupied(board) == gs->settings->GridWidth);
    gs->menuState->mpCharMenu->selfChar = CHARACTER_LISA;
    StartPayload seed = { { 0x09, 0x03, 0, 0 }, 1, 1 };
    NetMessage msg = { MSG_START, sizeof(seed) };
    handleNetMessage(gs, &msg, (char *)&seed, sizeof(seed));
    CHECK(gs->mino != NULL);
    CHECK(gs->ghostMino != NULL);
    CHECK(countOccupied(board) == 0);
    CHECK(getBlock(board, 0, 0)->color.r == THEME_WELL_FADE.r);
    CHECK(getBlock(board, 0, BUFFER_ROWS)->color.r == THEME_WELL.r);
    freeMenuState(gs->menuState);
    freeGame(gs);
}
void test_msg_start_truncated_payload_ignored(void) {
    GameState *gs = makeGame();
    gs->menuState = createMenuState(gs);
    Bags *bagsBefore = gs->bags;
    NetMessage msg = { MSG_START, 2 };
    char payload[2] = { 0xAA, 0xBB };
    handleNetMessage(gs, &msg, payload, sizeof(payload));
    CHECK(gs->bags == bagsBefore);
    CHECK(gs->menuState->whichMenu == mainMenu);
    CHECK(gs->countdown == 0.0f);
    freeMenuState(gs->menuState);
    freeGame(gs);
}
void test_lobby_codes_stay_in_alphabet(void) {
    static const char *AL = "ABCDEFGHJKMNPQRSTUVWXYZ23456789";
    char first[8], second[8];
    generateLobbyCode(first, sizeof(first));
    generateLobbyCode(second, sizeof(second));
    CHECK(strcmp(first, second) != 0);
    srand(42);
    int before = rand();
    srand(42);
    char code[8];
    generateLobbyCode(code, sizeof(code));
    CHECK(rand() == before);
    int bad = 0;
    for (int i = 0; i < 2000; i++) {
        generateLobbyCode(code, sizeof(code));
        if (strlen(code) != 4) { bad++; continue; }
        for (int k = 0; k < 4; k++) {
            if (code[k] == '\0' || strchr(AL, code[k]) == NULL) { bad++; break; }
        }
    }
    CHECK(bad == 0);
    char tiny[3];
    generateLobbyCode(tiny, sizeof(tiny));
    CHECK(strlen(tiny) == 2);
    char one[1];
    generateLobbyCode(one, sizeof(one));
    CHECK(one[0] == '\0');
}
void test_msg_ready_duplicate_does_not_resend_start(void) {
    GameState *gs = makeGame();
    gs->menuState = createMenuState(gs);
    gs->networkState->player = server;
    MpCharMenu *mcm = gs->menuState->mpCharMenu;
    gs->menuState->whichMenu = mpCharMenu;
    mcm->selfChar = CHARACTER_JIAWEI;
    mcm->selfReady = true;
    mcm->peerReady = false;
    NetMessage msg = { MSG_READY, 0 };
    handleNetMessage(gs, &msg, NULL, 0);
    CHECK(mcm->peerReady == true);
    CHECK(gs->countdown == 3.0f);
    CHECK(gs->menuState->whichMenu == multiplayerMenu);
    gs->countdown = 0.5f;
    handleNetMessage(gs, &msg, NULL, 0);
    CHECK(mcm->peerReady == true);
    CHECK(gs->countdown == 0.5f);
    freeMenuState(gs->menuState);
    freeGame(gs);
}
// W-300 regression: a full row must never be left on the board after Zen
// starts, ends or resolves its lines. The old zone remembered resting rows by
// index; an earlier-banked lower row shifted the later ones at detonation, and
// garbage moved them, so full rows stayed until the next piece dropped.
static bool zenFullRowLeft(GameState *gs) {
    Board *b = gs->boards->leftBoard;
    int bottom = b->yBlocks - (gs->zoneActive ? gs->zoneLines : 0);
    for (int y = 0; y < bottom; y++)
        if (isLineFull(b, b->xBlocks, y)) return true;
    return false;
}
static void zenFillRow(Board *b, int y, int hole) {
    for (int x = 0; x < b->xBlocks; x++) {
        getBlock(b, x, y)->occupied = x != hole;
        getBlock(b, x, y)->color = THEME_PIECE_J;
    }
}
void test_zen_end_leaves_no_full_row_after_banking_bottom_first(void) {
    GameState *gs = makeGame();
    gs->characterId = CHARACTER_JIAWEI;
    gs->abilityCharge = ZEN_COST;
    gs->piecesPlaced = 1;
    Board *b = gs->boards->leftBoard;
    CHECK(tryZen(gs));
    zenFillRow(b, 23, -1);
    zenFillRow(b, 22, 4);
    clearLines(gs);
    zenFillRow(b, 21, -1);
    zenFillRow(b, 20, 6);
    clearLines(gs);
    CHECK(gs->zoneLines == 2);
    CHECK(gs->abilityCharge == 0);   // Zen clears add no charge
    int sentBefore = gs->linesSent;
    CHECK(tryZen(gs));  // release
    CHECK(!gs->zoneActive);
    CHECK(!zenFullRowLeft(gs));
    CHECK(gs->linesSent > sentBefore);   // the release does send
    CHECK(gs->abilityCharge == 0);       // but adds no charge: no Zen chaining
    freeGame(gs);
}
void test_zen_end_leaves_no_full_row_after_garbage(void) {
    GameState *gs = makeGame();
    gs->characterId = CHARACTER_JIAWEI;
    gs->abilityCharge = ZEN_COST;
    gs->piecesPlaced = 1;
    Board *b = gs->boards->leftBoard;
    CHECK(tryZen(gs));
    zenFillRow(b, 23, -1);
    zenFillRow(b, 22, 3);
    clearLines(gs);
    CHECK(gs->zoneLines == 1);
    gs->linesToRecieve = 2;
    recieveLines(gs);
    CHECK(tryZen(gs));  // release
    CHECK(!zenFullRowLeft(gs));
    // Count rows holding garbage anywhere: the hole column comes from rand(),
    // which an earlier resetGame() seeded from the wall clock, so column 0
    // alone was the hole in some seconds and the test failed then.
    int garbage = 0;
    for (int y = 0; y < b->yBlocks; y++) {
        bool row = false;
        for (int x = 0; x < b->xBlocks; x++)
            row |= getBlock(b, x, y)->occupied && isGarbageColor(getBlock(b, x, y)->color);
        garbage += row;
    }
    CHECK(garbage == 2);  // two garbage rows survive
    freeGame(gs);
}
void test_zen_start_resolves_a_full_row_at_once(void) {
    GameState *gs = makeGame();
    gs->characterId = CHARACTER_JIAWEI;
    gs->abilityCharge = 2 * ZEN_COST;
    gs->piecesPlaced = 1;
    Board *b = gs->boards->leftBoard;
    zenFillRow(b, 23, -1);  // e.g. left by Forget the Theory, which commits without a clear
    zenFillRow(b, 22, 5);
    CHECK(tryZen(gs));
    CHECK(!zenFullRowLeft(gs));
    CHECK(tryZen(gs));      // release
    CHECK(!zenFullRowLeft(gs));
    zenFillRow(b, 23, -1);
    CHECK(tryZen(gs));      // reactivate with a full row waiting
    CHECK(!zenFullRowLeft(gs));
    freeGame(gs);
}
// W-300: a full row sinks to the bottom as a zen line; the rows above it stay
// put, the rows below it move up, so the field shrinks from below.
void test_zen_lines_go_to_the_bottom(void) {
    GameState *gs = makeGame();
    gs->characterId = CHARACTER_JIAWEI;
    gs->abilityCharge = ZEN_COST;
    gs->piecesPlaced = 1;
    Board *b = gs->boards->leftBoard;
    CHECK(tryZen(gs));
    zenFillRow(b, 23, 2);           // a hole in column 2
    zenFillRow(b, 22, -1);          // full
    zenFillRow(b, 21, 7);           // a hole in column 7
    getBlock(b, 5, 20)->occupied = true;
    CHECK(clearLines(gs) == 1);
    CHECK(gs->zoneLines == 1);
    for (int x = 0; x < b->xBlocks; x++) {
        Color c = getBlock(b, x, 23)->color;
        CHECK(getBlock(b, x, 23)->occupied && c.r == THEME_ZEN_ROW.r && c.g == THEME_ZEN_ROW.g);
    }
    CHECK(!getBlock(b, 2, 22)->occupied && getBlock(b, 3, 22)->occupied);   // old row 23, moved up
    CHECK(!getBlock(b, 7, 21)->occupied && getBlock(b, 6, 21)->occupied);   // row 21 stays
    CHECK(getBlock(b, 5, 20)->occupied);                                     // and so does row 20
    CHECK(gs->zenBankSerial == 1 && gs->zenBankCount == 1 && gs->zenBankRows[0] == 22);
    // a second clear stacks on top of the first zen line
    zenFillRow(b, 22, -1);
    CHECK(clearLines(gs) == 1);
    CHECK(gs->zoneLines == 2);
    CHECK(getBlock(b, 0, 22)->color.r == THEME_ZEN_ROW.r && !getBlock(b, 7, 21)->occupied);
    CHECK(gs->linesSent == 0);       // nothing goes out until the release
    freeGame(gs);
}
// W-300: garbage that lands during Zen rises from above the zen lines.
void test_zen_garbage_rises_above_the_zen_lines(void) {
    GameState *gs = makeGame();
    gs->characterId = CHARACTER_JIAWEI;
    gs->abilityCharge = ZEN_COST;
    gs->piecesPlaced = 1;
    Board *b = gs->boards->leftBoard;
    CHECK(tryZen(gs));
    zenFillRow(b, 23, -1);
    zenFillRow(b, 22, -1);
    clearLines(gs);
    CHECK(gs->zoneLines == 2);
    gs->linesToRecieve = 3;
    recieveLines(gs);
    for (int y = 22; y < 24; y++) CHECK(getBlock(b, 0, y)->color.r == THEME_ZEN_ROW.r);
    for (int y = 19; y < 22; y++) {
        int filled = 0;
        for (int x = 0; x < b->xBlocks; x++) filled += getBlock(b, x, y)->occupied;
        CHECK(filled == b->xBlocks - 1);
    }
    freeGame(gs);
}
// W-300: the release clears every zen line at once and sends one line per zen
// line x the damage multiplier, cancelling pending garbage first.
void test_zen_release_clears_all_and_attacks(void) {
    GameState *gs = makeGame();
    gs->characterId = CHARACTER_JIAWEI;
    gs->damageMultiplier = 0.8f;
    gs->abilityCharge = ZEN_COST;
    gs->piecesPlaced = 1;
    Board *b = gs->boards->leftBoard;
    CHECK(tryZen(gs));
    for (int round = 0; round < 3; round++) {
        zenFillRow(b, 23 - gs->zoneLines, -1);
        zenFillRow(b, 22 - gs->zoneLines, -1);
        getBlock(b, 4, 21 - gs->zoneLines)->occupied = true;
        clearLines(gs);
    }
    CHECK(gs->zoneLines == 6);
    int cells = countOccupied(b);
    gs->linesToRecieve = 1;
    int sent = gs->linesSent, release = gs->zenReleaseSerial;
    CHECK(tryZen(gs));
    CHECK(!gs->zoneActive && gs->zoneLines == 0);
    CHECK(gs->zenReleaseSerial == release + 1 && gs->zenReleaseLines == 6);
    CHECK(gs->zenReleaseSent == (int)lround(6 * 0.8));
    CHECK(gs->linesToRecieve == 0);                             // 1 cancelled
    CHECK(gs->linesSent == sent + (int)lround(6 * 0.8) - 1);
    CHECK(gs->abilityCharge == 0);                              // no charge from the release
    CHECK(countOccupied(b) == cells - 6 * b->xBlocks);
    CHECK(getBlock(b, 4, 23)->occupied);                        // the stack dropped to the floor
    CHECK(strcmp(gs->calloutPrefix, "ZEN") == 0 && strcmp(gs->calloutMain, "6 LINES") == 0);
    CHECK(strcmp(gs->bestClearText, "ZEN 6 LINES") == 0);
    freeGame(gs);
}
// W-300: the 8-line tier and the time bar's fraction.
void test_zen_tier_and_time_fraction(void) {
    GameState *gs = makeGame();
    gs->characterId = CHARACTER_JIAWEI;
    gs->abilityCharge = ZEN_COST;
    CHECK(!zenIntensified(gs));
    CHECK(zenTimeFraction(gs) == 0.0f);
    CHECK(tryZen(gs));
    CHECK(zenTimeFraction(gs) == 1.0f);
    gs->zoneLines = ZEN_TIER_LINES - 1;
    CHECK(!zenIntensified(gs));
    gs->zoneLines = ZEN_TIER_LINES;
    CHECK(zenIntensified(gs));
    tickCharacterAbilities(gs, ZONE_DURATION / 2);
    CHECK(fabsf(zenTimeFraction(gs) - 0.5f) < 0.001f);
    tickCharacterAbilities(gs, ZONE_DURATION / 4);
    CHECK(fabsf(zenTimeFraction(gs) - 0.25f) < 0.001f);
    gs->zoneLines = 0;   // (no rows on the board in this test)
    tickCharacterAbilities(gs, ZONE_DURATION);
    CHECK(!gs->zoneActive);
    CHECK(zenTimeFraction(gs) == 0.0f);
    CHECK(!zenIntensified(gs));
    freeGame(gs);
}
// W-300: each zen line plays the next note up the zither's pentatonic scale,
// held at the top from the 8th line; several lines play one chord.
void test_zen_note_steps_and_cap(void) {
    static const int semis[9] = { 0, 2, 5, 7, 9, 12, 14, 17, 17 };
    for (int n = 1; n <= 9; n++) CHECK(zenNoteSemitone(zenNoteStep(n)) == semis[n - 1]);
    for (int n = 9; n <= 40; n++) CHECK(zenNoteStep(n) == ZEN_NOTE_STEPS - 1);
    CHECK(zenNoteSemitone(zenNoteStep(40)) <= 18);              // capped at 1.5 octaves
    for (int s = 1; s < ZEN_NOTE_STEPS; s++) CHECK(zenNoteVolume(s) < zenNoteVolume(s - 1));
    CHECK(zenNoteVolume(ZEN_NOTE_STEPS - 1) > 0.5f);
    int steps[3];
    CHECK(zenBankChord(0, 1, steps) == 1 && steps[0] == 0);
    CHECK(zenBankChord(2, 4, steps) == 2 && steps[0] == 3 && steps[1] == 2);
    CHECK(zenBankChord(4, 8, steps) == 3 && steps[0] == 7 && steps[2] == 4);
    CHECK(zenBankChord(10, 12, steps) == 1 && steps[0] == ZEN_NOTE_STEPS - 1);   // at the cap: one note
    CHECK(zenBankChord(5, 5, steps) == 0);
    // a Zen clear plays the chord instead of the plain clear sound and combo step
    GameState *gs = makeGame();
    gs->characterId = CHARACTER_JIAWEI;
    gs->abilityCharge = ZEN_COST;
    gs->piecesPlaced = 1;
    gs->combo = 3;
    CHECK(tryZen(gs));
    int notes = zenNoteRequestCount(), line = sfxRequestCount(SFX_LINE), combo = sfxRequestCount(SFX_COMBO0 + 2);
    zenFillRow(gs->boards->leftBoard, 23, -1);
    zenFillRow(gs->boards->leftBoard, 22, -1);
    clearLines(gs);
    CHECK(zenNoteRequestCount() == notes + 2);
    CHECK(sfxRequestCount(SFX_LINE) == line);
    CHECK(sfxRequestCount(SFX_COMBO0 + 2) == combo);
    freeGame(gs);
}
// W-317: Forget the Theory's pieces crash one after another, each with its
// own sound, all inside the 0.5 s stall, which waits for GO.
void test_forget_the_theory_crashes_in_turn_inside_the_stall(void) {
    CHECK(THEORY_FX_DURATION < THEORY_STALL);
    GameState *gs = makeGame();
    gs->characterId = CHARACTER_JIAWEI;
    resetGame(gs);
    Board *b = gs->boards->leftBoard;
    gs->countdown = 3.0f;   // the countdown: nothing falls and the stall waits
    tickCharacterAbilities(gs, 1.0f);
    CHECK(countOccupied(b) == 0 && gs->theoryFxActive);
    CHECK(placementStalled(gs) && fabsf(gs->theoryStallTimer - THEORY_STALL) < 1e-6f);
    gs->countdown = 0;     // GO
    int crashes = theoryCrashRequestCount(), landed = 0, cells = 0;
    float landedAt[FORGET_THEORY_PIECES] = { 0 }, freedAt = -1.0f, dt = 1.0f / 240.0f;
    for (int f = 1; f <= 240; f++) {
        tickCharacterAbilities(gs, dt);
        int now = countOccupied(b);
        if (now > cells && landed < FORGET_THEORY_PIECES) landedAt[landed++] = f * dt;
        if (now > cells && landed == 1) CHECK(!tryUndo(gs));   // the others still fall onto it
        if (now > cells) CHECK(now == cells + 4);   // one piece at a time
        cells = now;
        if (!placementStalled(gs) && freedAt < 0) freedAt = f * dt;
    }
    CHECK(landed == FORGET_THEORY_PIECES);
    CHECK(theoryCrashRequestCount() == crashes + FORGET_THEORY_PIECES);
    CHECK(fabsf(landedAt[0] - THEORY_FX_FALL) < 0.01f);
    for (int i = 1; i < FORGET_THEORY_PIECES; i++)
        CHECK(fabsf(landedAt[i] - landedAt[i - 1] - THEORY_FX_STAGGER) < 0.01f);
    CHECK(landedAt[FORGET_THEORY_PIECES - 1] < THEORY_STALL);
    CHECK(fabsf(freedAt - THEORY_STALL) < 0.01f);
    CHECK(!gs->theoryFxActive && undoDepth(gs) == 0);   // W-350: never undo targets
    freeGame(gs);
}
// W-317: during the stall hard and soft drops wait in the input buffer, and
// the bot and the selfplay autoplayer (online's too) place nothing.
void test_forget_the_theory_stall_holds_every_placement(void) {
    GameState *gs = makeGame();
    gs->characterId = CHARACTER_JIAWEI;
    resetGame(gs);
    gs->countdown = 0;
    gs->stamina = gs->staminaMax;
    tickCharacterAbilities(gs, THEORY_STALL - 0.05f);
    CHECK(!gs->theoryFxActive && placementStalled(gs));
    int placed = gs->piecesPlaced, y = gs->mino->anchor->y;
    applyInputAction(gs, INPUT_HARD_DROP);
    applyInputAction(gs, INPUT_SOFT_DROP);
    CHECK(gs->piecesPlaced == placed && gs->mino->anchor->y == y);
    CHECK(gs->inputBufferLen == 2);
    applyInputAction(gs, INPUT_MOVE_LEFT);   // moving is fine
    CHECK(gs->inputBufferLen == 2);
    heuristicBotTick(gs);
    CHECK(gs->piecesPlaced == placed);
    selfplaySet(60.0f);
    selfplayTick(gs, 0.04f);
    CHECK(gs->piecesPlaced == placed);
    tickCharacterAbilities(gs, 0.06f);
    CHECK(!placementStalled(gs));
    processInputsFixed(gs, 1.0f / 60.0f);   // the buffered hard drop lands now
    CHECK(gs->piecesPlaced == placed + 1 && gs->inputBufferLen == 0);
    gs->stamina = gs->staminaMax;
    heuristicBotTick(gs);
    CHECK(gs->piecesPlaced == placed + 2);
    gs->stamina = gs->staminaMax;
    selfplayTick(gs, 0.04f);
    CHECK(gs->piecesPlaced == placed + 3);
    selfplaySet(0.0f);
    // Lisa has no stall
    GameState *l = makeGame();
    l->characterId = CHARACTER_LISA;
    resetGame(l);
    CHECK(!placementStalled(l));
    freeGame(l);
    freeGame(gs);
}
// A soft-dropped piece rides up with landed garbage, by exactly the rows that
// landed, instead of ending up inside the stack (and never above row 0).
void test_garbage_lifts_soft_dropped_piece(void) {
    GameState *gs = makeGame();
    setupO(gs);
    gs->defenceMultiplier = 1.0f;
    softDrop(gs);   // to the floor, not locked
    int y0 = gs->mino->anchor->y, y3 = gs->mino->block3->y;
    gs->linesToRecieve = 6;
    recieveLines(gs);
    CHECK(gs->mino->anchor->y == y0 - 6);
    CHECK(gs->mino->block3->y == y3 - 6);
    CHECK(isLocationLegal(gs));
    CHECK(gs->ghostMino->anchor->y == gs->mino->anchor->y);   // the ghost rests under it again
    // near the top it stops at row 0
    gs->mino->anchor->y = 1; gs->mino->block1->y = 1;
    gs->mino->block2->y = 2; gs->mino->block3->y = 2;
    liftActiveMino(gs, 5);
    CHECK(gs->mino->anchor->y == 0 && gs->mino->block2->y == 1);
    freeGame(gs);
}
// Clean Stacking cast again and again crosses bag boundaries: the spawn must
// refill the bag itself instead of reading the freed piece (ASan catches it).
void test_lisa_clean_stacking_across_bag_refills(void) {
    GameState *gs = makeGame();
    gs->characterId = CHARACTER_LISA;
    for (int i = 0; i < 40; i++) {
        gs->abilityCharge = CLEANSTACK_COST;
        gs->cooldownD = 0;
        CHECK(tryAbility(gs, 2));
        CHECK(gs->mino != NULL);
        CHECK(gs->mino->minoType >= 0 && gs->mino->minoType <= 6);
    }
    freeGame(gs);
}
// W-366: the slow drop clicks one bead per row, lower as the piece falls, and
// pats once when it comes to rest (not again while held on the floor).
void test_slow_drop_beads_and_landing_pat(void) {
    CHECK(slowDropStep(0, 20) == 9 && slowDropStep(19, 20) == 0);
    CHECK(slowDropStep(-3, 20) == 9 && slowDropStep(40, 20) == 0);
    GameState *gs = makeGame();
    setupO(gs);
    int beads = slowDropRequestCount(), pats = sfxRequestCount(SFX_SLOW_LAND);
    int moved = 0, lastStep = 99;
    bool descending = true;
    for (int i = 0; i < 60; i++) {
        int y = gs->mino->anchor->y;
        softDropOne(gs);
        if (gs->mino->anchor->y != y) {
            moved++;
            int top = gs->mino->anchor->y < gs->mino->block1->y ? gs->mino->anchor->y : gs->mino->block1->y;
            int step = slowDropStep(top - BUFFER_ROWS, gs->boards->leftBoard->yBlocks - BUFFER_ROWS);
            if (step > lastStep) descending = false;
            lastStep = step;
        }
    }
    CHECK(moved > 0);
    CHECK(slowDropRequestCount() == beads + moved);    // one bead per row moved
    CHECK(descending);
    CHECK(lastStep == 0);
    CHECK(sfxRequestCount(SFX_SLOW_LAND) == pats + 1); // one pat, however long it is held
    freeGame(gs);
}
// W-401: a hard drop refused for lack of stamina knocks once, spaced by
// NO_STAMINA_SFX_GAP; a refusal for any other reason (countdown) stays silent.
void test_no_stamina_knock(void) {
    GameState *gs = makeGame();
    setupO(gs);
    gs->countdown = 0;
    gs->stamina = 0;
    int knocks = sfxRequestCount(SFX_NO_STAMINA);
    applyInputAction(gs, INPUT_HARD_DROP);
    CHECK(sfxRequestCount(SFX_NO_STAMINA) == knocks + 1);
    applyInputAction(gs, INPUT_HARD_DROP);              // mashed: inside the gap
    CHECK(sfxRequestCount(SFX_NO_STAMINA) == knocks + 1);
    tickCharacterAbilities(gs, NO_STAMINA_SFX_GAP + 0.01f);
    applyInputAction(gs, INPUT_HARD_DROP);
    CHECK(sfxRequestCount(SFX_NO_STAMINA) == knocks + 2);
    tickCharacterAbilities(gs, NO_STAMINA_SFX_GAP + 0.01f);
    gs->countdown = 1.0f;                               // the countdown: no knock
    applyInputAction(gs, INPUT_HARD_DROP);
    CHECK(sfxRequestCount(SFX_NO_STAMINA) == knocks + 2);
    freeGame(gs);
}
// W-491: landed garbage plays Lisa's hurt voice, at most once per cooldown
void test_hurt_voice_on_garbage_land_with_cooldown(void) {
    GameState *gs = makeGame();
    resetGame(gs);
    CharacterDef lisa;
    getPredefinedCharacter(CHARACTER_LISA, &lisa);
    applyCharacter(gs, &lisa);
    bool was = spellVoicesOn();
    setSpellVoices(true);
    gs->hurtVoiceTimer = 0;
    int before = spellVoiceRequestCount();
    gs->linesToRecieve = 1;
    recieveLines(gs);
    CHECK(spellVoiceRequestCount() == before + 1);
    CHECK(gs->hurtVoiceTimer > 0);
    gs->linesToRecieve = 1;
    recieveLines(gs);                                  // inside the cooldown: silent
    CHECK(spellVoiceRequestCount() == before + 1);
    recieveLines(gs);                                  // nothing landed: silent
    CHECK(spellVoiceRequestCount() == before + 1);
    tickCharacterAbilities(gs, HURT_VOICE_COOLDOWN + 0.1f);
    gs->linesToRecieve = 1;
    recieveLines(gs);
    CHECK(spellVoiceRequestCount() == before + 2);
    setSpellVoices(was);
    freeGame(gs);
}
