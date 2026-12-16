#include "test.h"
#include <stdlib.h>
#include <string.h>
#include "model/gameState.h"
#include "model/tetorisuLogic.h"
#include "model/rotation.h"
#include "model/minos.h"
#include "model/replay.h"
#include "view/block.h"
#include "controller/input.h"
#include "shared/definitions.h"
#include "shared/settings.h"

static const int K90_JLSTZ[4][4][5][2] = {
    [0][1] = {{0,0},{-1,0},{-1,1},{0,-2},{-1,-2}},
    [0][3] = {{0,0},{1,0},{1,1},{0,-2},{1,-2}},
    [1][0] = {{0,0},{1,0},{1,-1},{0,2},{1,2}},
    [1][2] = {{0,0},{1,0},{1,-1},{0,2},{1,2}},
    [2][1] = {{0,0},{-1,0},{-1,1},{0,-2},{-1,-2}},
    [2][3] = {{0,0},{1,0},{1,1},{0,-2},{1,-2}},
    [3][0] = {{0,0},{-1,0},{-1,-1},{0,2},{-1,2}},
    [3][2] = {{0,0},{-1,0},{-1,-1},{0,2},{-1,2}},
};
static const int K90_I[4][4][5][2] = {
    [0][1] = {{0,0},{-2,0},{1,0},{-2,-1},{1,2}},
    [0][3] = {{0,0},{-1,0},{2,0},{-1,2},{2,-1}},
    [1][0] = {{0,0},{2,0},{-1,0},{2,1},{-1,-2}},
    [1][2] = {{0,0},{-1,0},{2,0},{-1,2},{2,-1}},
    [2][1] = {{0,0},{1,0},{-2,0},{1,-2},{-2,1}},
    [2][3] = {{0,0},{2,0},{-1,0},{2,1},{-1,-2}},
    [3][0] = {{0,0},{1,0},{-2,0},{1,-2},{-2,1}},
    [3][2] = {{0,0},{-2,0},{1,0},{-2,-1},{1,2}},
};
static const int K180_JLSTZ[4][5][2] = {
    {{0,0},{-1,0},{-1,-1},{0,2},{-1,2}},
    {{0,0},{1,0},{1,-1},{0,2},{1,2}},
    {{0,0},{1,0},{1,1},{0,-2},{1,-2}},
    {{0,0},{-1,0},{-1,1},{0,-2},{-1,-2}},
};
static const int K180_I[4][5][2] = {
    {{0,0},{-2,0},{1,0},{-2,1},{1,-2}},
    {{0,0},{2,0},{-1,0},{2,1},{-1,-2}},
    {{0,0},{2,0},{-1,0},{2,-1},{-1,2}},
    {{0,0},{-2,0},{1,0},{-2,-1},{1,2}},
};

static void clearBoard(GameState *gs) {
    Board *b = gs->boards->leftBoard;
    for (int y = 0; y < b->yBlocks; y++)
        for (int x = 0; x < b->xBlocks; x++)
            getBlock(b, x, y)->occupied = false;
}
static void fillRect(GameState *gs, int x0, int y0, int x1, int y1) {
    Board *b = gs->boards->leftBoard;
    for (int y = y0; y <= y1; y++)
        for (int x = x0; x <= x1; x++)
            getBlock(b, x, y)->occupied = true;
}
static Mino *spawnType(GameState *gs, int t) {
    Board *b = gs->boards->leftBoard;
    switch (t) {
        case MinoI: return spawnI(b);
        case MinoO: return spawnO(b);
        case MinoT: return spawnT(b);
        case MinoL: return spawnL(b);
        case MinoJ: return spawnJ(b);
        case MinoS: return spawnS(b);
        default: return spawnZ(b);
    }
}
static void setMino(GameState *gs, Mino *m) {
    if (gs->mino) freeMino(gs->mino);
    gs->mino = m;
    if (gs->ghostMino) freeMino(gs->ghostMino);
    gs->ghostMino = copyMino(m);
}
static bool minosEqual(Mino *a, Mino *b) {
    return a->minoType == b->minoType && a->rotation == b->rotation &&
        a->anchor->x == b->anchor->x && a->anchor->y == b->anchor->y &&
        a->block1->x == b->block1->x && a->block1->y == b->block1->y &&
        a->block2->x == b->block2->x && a->block2->y == b->block2->y &&
        a->block3->x == b->block3->x && a->block3->y == b->block3->y;
}
static void runOp(GameState *gs, int op) {
    gs->lastActionWasRotation = false;
    gs->lastKickTest = -1;
    if (op == 0) rotateLeft(gs);
    else if (op == 1) rotateRight(gs);
    else rotate180(gs);
}
static const int (*kickTable(int type, int from, int op))[2] {
    if (op == 2) return (type == MinoI) ? K180_I[from] : K180_JLSTZ[from];
    int to = op == 1 ? (from + 1) % 4 : (from + 3) % 4;
    return (type == MinoI) ? K90_I[from][to] : K90_JLSTZ[from][to];
}
static int expectedFirstKick(GameState *gs, GameState *twin, Mino *snapshot, int op) {
    int type = snapshot->minoType;
    int from = snapshot->rotation;
    clearBoard(twin);
    setMino(twin, copyMino(snapshot));
    moveMinoX(twin->mino, 4 - twin->mino->anchor->x);
    int preX = twin->mino->anchor->x;
    int preY = twin->mino->anchor->y;
    runOp(twin, op);
    if (!twin->lastActionWasRotation || twin->lastKickTest != 0) return -1;
    const int (*kicks)[2] = kickTable(type, from, op);
    int dx = snapshot->anchor->x - preX;
    int dy = snapshot->anchor->y - preY;
    Mino *saved = gs->mino;
    int expected = -1;
    for (int t = 0; t < 5; t++) {
        Mino *cand = copyMino(twin->mino);
        moveMinoX(cand, dx + kicks[t][0]);
        moveMinoY(cand, dy - kicks[t][1]);
        gs->mino = cand;
        bool legal = isLocationLegal(gs);
        gs->mino = saved;
        freeMino(cand);
        if (legal) { expected = t; break; }
    }
    return expected;
}

#define NBOARDS 10
static void buildBoard(GameState *gs, int id) {
    Board *b = gs->boards->leftBoard;
    int W = b->xBlocks, H = b->yBlocks;
    switch (id) {
        case 0: break;
        case 1: fillRect(gs, 0, H-1, W-1, H-1); break;
        case 2: fillRect(gs, 0, H-8, 0, H-1); break;
        case 3: fillRect(gs, W-1, H-8, W-1, H-1); break;
        case 4: fillRect(gs, 0, H-8, 0, H-1); fillRect(gs, W-1, H-8, W-1, H-1); break;
        case 5: fillRect(gs, 1, H-3, 3, H-1); fillRect(gs, 0, H-2, 0, H-1); break;
        case 6: fillRect(gs, 0, H-1, 3, H-1); fillRect(gs, 5, H-1, W-1, H-1);
                fillRect(gs, 0, H-2, 2, H-2); fillRect(gs, 6, H-2, W-1, H-2); break;
        case 7: fillRect(gs, 0, H-1, 3, H-1); fillRect(gs, 5, H-1, W-1, H-1); break;
        case 8: fillRect(gs, 0, H-6, 3, H-1); fillRect(gs, 5, H-6, W-1, H-1); break;
        case 9: fillRect(gs, 0, H-8, 3, H-1); fillRect(gs, 5, H-8, W-1, H-1); break;
    }
}

void test_srs180_exhaustive_battery(void) {
    GameState *gs = makeTestGame();
    GameState *twin = makeTestGame();
    Board *b = gs->boards->leftBoard;
    int W = b->xBlocks, H = b->yBlocks;
    int types[6] = {MinoI, MinoT, MinoL, MinoJ, MinoS, MinoZ};
    int xs[6] = {1, 3, 4, 5, 6, 8};
    int ys[3] = {6, H-8, H-4};
    int sawKick3 = 0, successes = 0, failures = 0, cases = 0;
    for (int t = 0; t < 6; t++)
    for (int r = 0; r < 4; r++)
    for (int bd = 0; bd < NBOARDS; bd++)
    for (int op = 0; op < 3; op++) {
        clearBoard(gs);
        setMino(gs, spawnType(gs, types[t]));
        for (int i = 0; i < r; i++) rotateRight(gs);
        buildBoard(gs, bd);
        bool placed = false;
        int nx = bd == 9 ? 1 : 6, ny = bd == 9 ? 1 : 3;
        int bx = bd == 9 ? 4 : 0, by = bd == 9 ? H-4 : 0;
        for (int xi = 0; xi < nx && !placed; xi++)
        for (int yi = 0; yi < ny && !placed; yi++) {
            int tx = bd == 9 ? bx : xs[xi];
            int ty = bd == 9 ? by : ys[yi];
            Mino *m = copyMino(gs->mino);
            moveMinoX(m, tx - m->anchor->x);
            moveMinoY(m, ty - m->anchor->y);
            setMino(gs, m);
            if (isLocationLegal(gs)) placed = true;
        }
        if (!placed) { freeMino(gs->mino); gs->mino = NULL; continue; }
        cases++;
        Mino *snapshot = copyMino(gs->mino);
        int from = gs->mino->rotation;
        int to = op == 1 ? (from+1)%4 : op == 0 ? (from+3)%4 : (from+2)%4;
        int expected = expectedFirstKick(gs, twin, snapshot, op);
        runOp(gs, op);
        bool success = gs->lastActionWasRotation;
        CHECK(success == (expected >= 0));
        if (success) {
            successes++;
            CHECK(gs->lastKickTest == expected);
            CHECK(gs->mino->rotation == to);
            CHECK(isLocationLegal(gs));
            if (op == 2 && gs->lastKickTest == 3) sawKick3 = 1;
        } else {
            failures++;
            CHECK(minosEqual(gs->mino, snapshot));
        }
        freeMino(snapshot);
    }
    CHECK(cases > 400);
    CHECK(successes > 100);
    CHECK(failures > 0);
    freeTestGame(gs);
    freeTestGame(twin);
}

void test_srs180_kick3_only_case(void) {
    GameState *gs = makeTestGame();
    GameState *twin = makeTestGame();
    Board *b = gs->boards->leftBoard;
    int W = b->xBlocks, H = b->yBlocks;
    clearBoard(gs);
    fillRect(gs, 0, H-5, W-1, H-5);
    setMino(gs, spawnI(b));
    moveMinoX(gs->mino, 3 - gs->mino->anchor->x);
    moveMinoY(gs->mino, H-6 - gs->mino->anchor->y);
    CHECK(isLocationLegal(gs));
    Mino *snapshot = copyMino(gs->mino);
    int expected = expectedFirstKick(gs, twin, snapshot, 2);
    CHECK(expected == 3);
    runOp(gs, 2);
    CHECK(gs->lastActionWasRotation);
    CHECK(gs->lastKickTest == 3);
    CHECK(gs->mino->rotation == ROT_2);
    CHECK(isLocationLegal(gs));
    freeMino(snapshot);
    freeTestGame(gs);
    freeTestGame(twin);
}

void test_srs180_failure_restores_mino_exactly(void) {
    GameState *gs = makeTestGame();
    Board *b = gs->boards->leftBoard;
    int W = b->xBlocks, H = b->yBlocks;
    clearBoard(gs);
    fillRect(gs, 0, H-4, 3, H-1);
    fillRect(gs, 5, H-4, W-1, H-1);
    setMino(gs, spawnI(b));
    rotateRight(gs);
    moveMinoX(gs->mino, 4 - gs->mino->anchor->x);
    moveMinoY(gs->mino, H-3 - gs->mino->anchor->y);
    CHECK(isLocationLegal(gs));
    Mino *before = copyMino(gs->mino);
    runOp(gs, 2);
    CHECK(!gs->lastActionWasRotation);
    CHECK(minosEqual(gs->mino, before));
    freeMino(before);
    freeTestGame(gs);
}

static void setupTSpinPocket(GameState *gs) {
    Board *b = gs->boards->leftBoard;
    clearBoard(gs);
    getBlock(b, 0, 19)->occupied = true;
    getBlock(b, 2, 19)->occupied = true;
    getBlock(b, 0, 21)->occupied = true;
    getBlock(b, 2, 21)->occupied = true;
    setMino(gs, spawnT(b));
    gs->mino->anchor->x = 1; gs->mino->anchor->y = 20;
    gs->mino->block1->x = 0; gs->mino->block1->y = 20;
    gs->mino->block2->x = 2; gs->mino->block2->y = 20;
    gs->mino->block3->x = 1; gs->mino->block3->y = 19;
    if (gs->ghostMino) freeMino(gs->ghostMino);
    gs->ghostMino = copyMino(gs->mino);
    gs->actionText[0] = '\0';
    gs->pendingSpinType = -1;
}
void test_tspin_registers_on_180(void) {
    GameState *gs = makeTestGame();
    setupTSpinPocket(gs);
    rotate180(gs);
    hardDrop(gs);
    CHECK(gs->pendingSpinType == MinoT);
    CHECK(gs->spinTier >= 1);
    freeTestGame(gs);
}
void test_tspin_registers_on_left_and_right_in_pocket(void) {
    GameState *gs = makeTestGame();
    setupTSpinPocket(gs);
    rotateLeft(gs);
    hardDrop(gs);
    CHECK(gs->pendingSpinType == MinoT);
    freeTestGame(gs);
    gs = makeTestGame();
    setupTSpinPocket(gs);
    rotateRight(gs);
    hardDrop(gs);
    CHECK(gs->pendingSpinType == MinoT);
    freeTestGame(gs);
}

void test_crazy_spins_hammer(void) {
    GameState *gs = makeTestGame();
    Board *b = gs->boards->leftBoard;
    int W = b->xBlocks, H = b->yBlocks;
    int types[7] = {MinoI, MinoO, MinoT, MinoL, MinoJ, MinoS, MinoZ};
    unsigned rng = 12345u;
    int rotations = 0;
    for (int step = 0; step < 400; step++) {
        if (step % 40 == 0) {
            resetGame(gs);
            replayReset(gs, rng + step);
            clearBoard(gs);
            fillRect(gs, 0, H-1, W-1, H-1);
            fillRect(gs, 0, H-2, 2, H-2);
            fillRect(gs, 6, H-2, W-1, H-2);
        }
        rng = rng * 1103515245u + 12345u;
        if (gs->mino == NULL || gs->dead) {
            setMino(gs, spawnType(gs, types[(rng >> 16) % 7]));
            gs->stamina = gs->staminaMax;
        }
        gs->frameIndex = step;
        int op = (rng >> 8) % 5;
        bool wasLegal = gs->mino != NULL && !gs->dead && isLocationLegal(gs);
        switch (op) {
            case 0: applyInputAction(gs, INPUT_ROTATE_LEFT); break;
            case 1: applyInputAction(gs, INPUT_ROTATE_RIGHT); break;
            case 2: applyInputAction(gs, INPUT_ROTATE_180); break;
            case 3: applyInputAction(gs, (rng & 2) ? INPUT_MOVE_LEFT : INPUT_MOVE_RIGHT); break;
            default: applyInputAction(gs, INPUT_HARD_DROP); gs->stamina = gs->staminaMax; break;
        }
        if (gs->lastActionWasRotation) rotations++;
        processInputsFixed(gs, FIXED_DT);
        if (op <= 2 && wasLegal && gs->mino != NULL) CHECK(isLocationLegal(gs));
    }
    CHECK(rotations > 50);
    freeTestGame(gs);
}
