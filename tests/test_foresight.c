#include "test.h"
#include "view/theme.h"
#include "model/gameState.h"
#include "model/tetorisuLogic.h"
#include "model/abilities.h"
#include "model/foresight.h"
#include "model/bot.h"
#include "model/minos.h"
#include "model/board.h"
#include "view/block.h"
#include "model/randomizer.h"
#include "shared/characters.h"
#include "shared/definitions.h"
#include <string.h>
#include <stdlib.h>
#include <time.h>
#include <pthread.h>
static Mino *spawnOfType(Board *board, int type) {
    switch (type) {
        case MinoI: return spawnI(board);
        case MinoO: return spawnO(board);
        case MinoT: return spawnT(board);
        case MinoL: return spawnL(board);
        case MinoJ: return spawnJ(board);
        case MinoS: return spawnS(board);
        default: return spawnZ(board);
    }
}
static GameState *makeLisaGame(void) {
    GameState *gs = createGameState();
    CharacterDef lisa;
    getPredefinedCharacter(CHARACTER_LISA, &lisa);
    applyCharacter(gs, &lisa);
    resetGame(gs);
    return gs;
}
static void setQueue(GameState *gs, const int *types, int n) {
    for (int i = 0; i < gs->bags->size; i++) {
        gs->bags->bag1[i] = 0;
        gs->bags->bag2[i] = 0;
    }
    for (int i = 0; i < n && i < gs->bags->size; i++) gs->bags->bag1[i] = types[i] + 1;
}
static void setMino(GameState *gs, int type) {
    if (gs->mino != NULL) freeMino(gs->mino);
    gs->mino = spawnOfType(gs->boards->leftBoard, type);
    if (gs->ghostMino != NULL) freeMino(gs->ghostMino);
    gs->ghostMino = copyMino(gs->mino);
}
static void occupy(GameState *gs, int x, int y) {
    Block *b = getBlock(gs->boards->leftBoard, x, y);
    b->occupied = true;
    b->color = THEME_GARBAGE;
}
static void buildTsdBoard(GameState *gs) {
    for (int x = 0; x < 10; x++) {
        if (x != 4) occupy(gs, x, 23);
        if (x != 4 && x != 5) occupy(gs, x, 22);
    }
    occupy(gs, 3, 21);
}
static bool hasCell(const GameState *gs, int x, int y) {
    for (int i = 0; i < gs->foresightCellCount; i++)
        if (gs->foresightCells[i][0] == x && gs->foresightCells[i][1] == y) return true;
    return false;
}
void test_foresight_finds_tspin_double_and_outlines(void) {
    GameState *gs = makeLisaGame();
    buildTsdBoard(gs);
    setMino(gs, MinoT);
    int q[5] = { MinoI, MinoO, MinoI, MinoO, MinoI };
    setQueue(gs, q, 5);
    ForesightSolution sol;
    CHECK(foresightSearch(gs, &sol));
    CHECK(sol.found);
    CHECK(sol.lines == 2);
    CHECK(sol.depth == 1);
    bool occ[10][24] = {{false}};
    Board *b = gs->boards->leftBoard;
    for (int x = 0; x < 10; x++)
        for (int y = 0; y < 24; y++) occ[x][y] = getBlock(b, x, y)->occupied;
    int cells[4][2];
    botPieceCells(gs, MinoT, sol.rot[0], cells);
    int lines = 0, landing = 0, restY = 0;
    bool tspin = false;
    CHECK(botSimulatePlacement(occ, 10, 24, cells, sol.col[0], true,
                               &lines, &landing, &tspin, &restY));
    CHECK(tspin);
    CHECK(lines == 2);
    gs->abilityCharge = 100;
    gs->cooldownA = 0;
    CHECK(tryAbility(gs, 0));
    CHECK(gs->foresightActive);
    CHECK(gs->foresightCellCount == 4);
    CHECK(gs->foresightLines == 2);
    CHECK(hasCell(gs, 4, 21) && hasCell(gs, 4, 22) && hasCell(gs, 5, 22) && hasCell(gs, 4, 23));
    CHECK(gs->abilityCharge == 100 - FORESIGHT_COST);
    CHECK(gs->cooldownA == FORESIGHT_COOLDOWN);
    freeGameState(gs);
}
void test_foresight_fizzle_no_tspin_no_charge(void) {
    GameState *gs = makeLisaGame();
    setMino(gs, MinoI);
    int q[5] = { MinoO, MinoO, MinoO, MinoO, MinoO };
    setQueue(gs, q, 5);
    gs->abilityCharge = 100;
    gs->cooldownA = 0;
    ForesightSolution sol;
    CHECK(!foresightSearch(gs, &sol));
    CHECK(!tryAbility(gs, 0));
    CHECK(gs->abilityCharge == 100);
    CHECK(gs->cooldownA == 0);
    CHECK(!gs->foresightActive);
    CHECK(strstr(gs->actionText, "no t-spin") != NULL);
    freeGameState(gs);
}
void test_foresight_cost_and_cooldown_enforced(void) {
    GameState *gs = makeLisaGame();
    buildTsdBoard(gs);
    setMino(gs, MinoT);
    int q[5] = { MinoI, MinoO, MinoI, MinoO, MinoI };
    setQueue(gs, q, 5);
    gs->abilityCharge = FORESIGHT_COST - 1.0f;
    gs->cooldownA = 0;
    CHECK(!tryAbility(gs, 0));
    CHECK(gs->abilityCharge == FORESIGHT_COST - 1.0f);
    CHECK(!gs->foresightActive);
    gs->abilityCharge = 100;
    gs->cooldownA = 10.0f;
    CHECK(!tryAbility(gs, 0));
    CHECK(gs->cooldownA == 10.0f);
    CHECK(!gs->foresightActive);
    gs->cooldownA = 0;
    CHECK(tryAbility(gs, 0));
    CHECK(gs->abilityCharge == 100 - FORESIGHT_COST);
    CHECK(gs->cooldownA == FORESIGHT_COOLDOWN);
    CHECK(gs->foresightActive);
    CHECK(!tryAbility(gs, 0));
    freeGameState(gs);
}
void test_foresight_outline_cleared_on_reset(void) {
    GameState *gs = makeLisaGame();
    buildTsdBoard(gs);
    setMino(gs, MinoT);
    int q[5] = { MinoI, MinoO, MinoI, MinoO, MinoI };
    setQueue(gs, q, 5);
    gs->abilityCharge = 100;
    CHECK(tryAbility(gs, 0));
    CHECK(gs->foresightActive);
    resetGame(gs);
    CHECK(!gs->foresightActive);
    CHECK(gs->foresightCellCount == 0);
    freeGameState(gs);
}
void test_foresight_search_time_bounded(void) {
    GameState *gs = makeLisaGame();
    setMino(gs, MinoT);
    int q[5] = { MinoT, MinoT, MinoI, MinoT, MinoS };
    setQueue(gs, q, 5);
    ForesightSolution sol;
    clock_t t0 = clock();
    bool found = foresightSearch(gs, &sol);
    double ms = 1000.0 * (double)(clock() - t0) / (double)CLOCKS_PER_SEC;
    printf("foresight search (worst case, empty board, 6 pieces): %.2f ms, found=%d\n", ms, (int)found);
    CHECK(ms < 50.0);
    freeGameState(gs);
}
// W-350: bots never cast Foresight, even with a T-spin route on the board
// (they still cast Spike for the T in hand).
void test_bot_lisa_never_casts_foresight(void) {
    GameState *gs = makeLisaGame();
    buildTsdBoard(gs);
    for (int y = 19; y < 24; y++) {
        occupy(gs, 7, y);
        occupy(gs, 9, y);
    }
    setMino(gs, MinoT);
    int q[5] = { MinoI, MinoO, MinoI, MinoO, MinoI };
    setQueue(gs, q, 5);
    gs->abilityCharge = 100;
    gs->cooldownA = 0;
    gs->cooldownS = 0;
    gs->cooldownD = 0;
    ForesightSolution sol;
    CHECK(foresightSearch(gs, &sol));   // a route is there for a human to see
    botUseAbilities(gs);
    CHECK(!gs->foresightActive);
    CHECK(gs->foresightCellCount == 0);
    CHECK(gs->cooldownA == 0);
    CHECK(gs->abilityCharge == 100 - SPIKE_COST);
    freeGameState(gs);
}
static unsigned int frand(unsigned int *st) {
    *st = *st * 1664525u + 1013904223u;
    return (*st >> 16) & 0x7FFF;
}
void test_foresight_cast_bounds_on_adversarial_boards(void) {
    GameState *gs = makeLisaGame();
    Board *board = gs->boards->leftBoard;
    unsigned int st = 12345;
    int bad = 0;
    for (int iter = 0; iter < 300; iter++) {
        int dens = (iter * 37) % 100;
        resetGame(gs);
        for (int x = 0; x < board->xBlocks; x++)
            for (int y = 0; y < board->yBlocks; y++)
                getBlock(board, x, y)->occupied = (frand(&st) % 100) < dens;
        if (iter % 5 == 4)
            for (int x = 0; x < board->xBlocks; x++)
                for (int y = 0; y < BUFFER_ROWS; y++)
                    getBlock(board, x, y)->occupied = true;
        gs->abilityCharge = 100;
        gs->cooldownA = 0;
        tryAbility(gs, 0);
        if (gs->foresightCellCount < 0 || gs->foresightCellCount > FORESIGHT_MAX_CELLS) bad++;
        for (int i = 0; i < gs->foresightCellCount; i++) {
            int cx = gs->foresightCells[i][0], cy = gs->foresightCells[i][1];
            if (cx < 0 || cx >= board->xBlocks || cy < 0 || cy >= board->yBlocks) bad++;
            if (gs->foresightCells[i][2] < MinoI || gs->foresightCells[i][2] > MinoZ) bad++;
        }
    }
    CHECK(bad == 0);
    freeGameState(gs);
}
void test_foresight_outline_cell_types_match_solution(void) {
    GameState *gs = makeLisaGame();
    buildTsdBoard(gs);
    setMino(gs, MinoT);
    int q[5] = { MinoI, MinoO, MinoI, MinoO, MinoI };
    setQueue(gs, q, 5);
    ForesightSolution sol;
    CHECK(foresightSearch(gs, &sol));
    CHECK(sol.found);
    gs->abilityCharge = 100;
    gs->cooldownA = 0;
    CHECK(tryAbility(gs, 0));
    CHECK(gs->foresightActive);
    int expectedType[10][24];
    bool seen[10][24] = {{false}};
    memset(expectedType, -1, sizeof(expectedType));
    for (int p = 0; p < sol.depth; p++)
        for (int c = 0; c < 4; c++) {
            int x = sol.cells[p][c][0], y = sol.cells[p][c][1];
            if (x < 0 || x >= 10 || y < 0 || y >= 24) continue;
            if (!seen[x][y]) { seen[x][y] = true; expectedType[x][y] = sol.types[p]; }
        }
    int mismatches = 0;
    for (int i = 0; i < gs->foresightCellCount; i++) {
        int x = gs->foresightCells[i][0], y = gs->foresightCells[i][1];
        int t = gs->foresightCells[i][2];
        if (x < 0 || x >= 10 || y < 0 || y >= 24) { mismatches++; continue; }
        if (t < MinoI || t > MinoZ || expectedType[x][y] != t) mismatches++;
    }
    CHECK(mismatches == 0);
    freeGameState(gs);
}
void test_clearlines_with_clear_resets_foresight(void) {
    GameState *gs = makeLisaGame();
    buildTsdBoard(gs);
    setMino(gs, MinoT);
    int q[5] = { MinoI, MinoO, MinoI, MinoO, MinoI };
    setQueue(gs, q, 5);
    gs->abilityCharge = 100;
    gs->cooldownA = 0;
    CHECK(tryAbility(gs, 0));
    CHECK(gs->foresightActive);
    occupy(gs, 4, 23);
    int n = clearLines(gs);
    CHECK(n > 0);
    CHECK(!gs->foresightActive);
    CHECK(gs->foresightCellCount == 0);
    CHECK(gs->foresightLines == 0);
    freeGameState(gs);
}
void test_clearlines_no_clear_keeps_foresight(void) {
    GameState *gs = makeLisaGame();
    buildTsdBoard(gs);
    setMino(gs, MinoT);
    int q[5] = { MinoI, MinoO, MinoI, MinoO, MinoI };
    setQueue(gs, q, 5);
    gs->abilityCharge = 100;
    gs->cooldownA = 0;
    CHECK(tryAbility(gs, 0));
    CHECK(gs->foresightActive);
    int before = gs->foresightCellCount;
    int n = clearLines(gs);
    CHECK(n == 0);
    CHECK(gs->foresightActive);
    CHECK(gs->foresightCellCount == before);
    CHECK(gs->foresightLines == 2);
    freeGameState(gs);
}
static GameState *g_threadGs;
static volatile int g_threadDone;
static void *castOnSmallStack(void *arg) {
    (void)arg;
    ForesightSolution sol;
    for (int i = 0; i < 50; i++)
        foresightSearch(g_threadGs, &sol);
    g_threadDone = 1;
    return NULL;
}
void test_foresight_fits_small_stack(void) {
    GameState *gs = makeLisaGame();
    Board *board = gs->boards->leftBoard;
    for (int x = 0; x < board->xBlocks; x++)
        for (int y = 8; y < board->yBlocks; y++)
            getBlock(board, x, y)->occupied = ((x + y) % 3) == 0;
    g_threadGs = gs;
    g_threadDone = 0;
    pthread_t th;
    pthread_attr_t attr;
    pthread_attr_init(&attr);
    pthread_attr_setstacksize(&attr, 64 * 1024);
    int rc = pthread_create(&th, &attr, castOnSmallStack, NULL);
    if (rc == 0) pthread_join(th, NULL);
    pthread_attr_destroy(&attr);
    CHECK(rc == 0 && g_threadDone == 1);
    freeGameState(gs);
}
