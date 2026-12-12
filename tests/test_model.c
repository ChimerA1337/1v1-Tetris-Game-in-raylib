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
#include <stdlib.h>
#include <string.h>
#include "model/rotation.h"
#include "model/bot.h"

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
    gs->botWeights.combo = 0.0;
    gs->botWeights.lookahead = 1;
    gs->botWeights.pps = 1.0f;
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
    gs->dead = false;
    gs->elapsedTime = 0;
    gs->piecesPlaced = 0;
    gs->linesCleared = 0;
    gs->linesSent = 0;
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
    clearLines(gs);
    CHECK(strcmp(gs->actionText, "perfect clear") == 0);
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
    CHECK(gs->elapsedTime == 0);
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
    CHECK(gs->botWeights.combo == 0.0);
    CHECK(gs->botWeights.pps == 1.0f);
    CHECK(gs->botWeights.lookahead == 1);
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
