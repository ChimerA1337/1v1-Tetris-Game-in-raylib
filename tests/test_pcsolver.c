#include "test.h"
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "model/pcsolver.h"
#include "model/gameState.h"
#include "model/tetorisuLogic.h"
#include "model/rotation.h"
#include "model/minos.h"
#include "view/block.h"
#include "view/hold.h"
#include "shared/definitions.h"

/* ---- helpers: build a GameState with a given bottom-rows bitmask board ---- */

static Mino *spawnTypeT(GameState *gs, int t) {
    Board *b = gs->boards->leftBoard;
    switch (t) {
        case MinoI: return spawnI(b);
        case MinoO: return spawnO(b);
        case MinoT: return spawnT(b);
        case MinoL: return spawnL(b);
        case MinoJ: return spawnJ(b);
        case MinoS: return spawnS(b);
        default:    return spawnZ(b);
    }
}
static void setMinoT(GameState *gs, Mino *m) {
    if (gs->mino) freeMino(gs->mino);
    gs->mino = m;
    if (gs->ghostMino) freeMino(gs->ghostMino);
    gs->ghostMino = copyMino(m);
}
static GameState *setupBoard(const uint16_t *rows, int height, int holdType) {
    GameState *gs = makeTestGame();
    Board *b = gs->boards->leftBoard;
    for (int y = 0; y < b->yBlocks; y++)
        for (int x = 0; x < b->xBlocks; x++)
            getBlock(b, x, y)->occupied = false;
    for (int i = 0; i < height; i++) {
        int y = b->yBlocks - 1 - i; /* rows[0] = bottom row */
        for (int x = 0; x < b->xBlocks; x++)
            if ((rows[i] >> x) & 1) getBlock(b, x, y)->occupied = true;
    }
    gs->hold->hasMino = holdType >= 0;
    gs->hold->minoType = holdType >= 0 ? (MinoType)holdType : MinoT;
    gs->allowHold = 1;
    gs->linesCleared = 0;
    gs->piecesPlaced = 0;
    gs->dead = false;
    return gs;
}
static bool boardEmptyGs(GameState *gs) {
    Board *b = gs->boards->leftBoard;
    for (int y = 0; y < b->yBlocks; y++)
        for (int x = 0; x < b->xBlocks; x++)
            if (getBlock(b, x, y)->occupied) return false;
    return true;
}
static void extractRows(GameState *gs, int height, uint16_t *out) {
    Board *b = gs->boards->leftBoard;
    for (int i = 0; i < height; i++) {
        int y = b->yBlocks - 1 - i;
        uint16_t m = 0;
        for (int x = 0; x < b->xBlocks; x++)
            if (getBlock(b, x, y)->occupied) m |= (uint16_t)(1u << x);
        out[i] = m;
    }
}

/* ---- drive the active mino to (rot, x, y) with the real game functions ---- */

typedef struct { int x, y, rot, parent, op; Mino *snap; } BfsNode;
#define DN (28 * 22 * 4)
static BfsNode g_nodes[DN];
static uint8_t g_tvis[28][22][4];

static void applyOp(GameState *gs, int op) {
    switch (op) {
        case 0: moveLeft(gs); break;
        case 1: moveRight(gs); break;
        case 2: softDropOne(gs); break;
        case 3: rotateLeft(gs); break;
        case 4: rotateRight(gs); break;
        default: rotate180(gs); break;
    }
}
static bool lockedDown(GameState *gs) {
    moveMinoY(gs->mino, 1);
    bool canDown = isDownLegal(gs);
    moveMinoY(gs->mino, -1);
    return !canDown;
}
/* BFS over (x, y, rot) from the current mino using only real game inputs;
 * returns true with gs->mino at the target state. */
static bool driveTo(GameState *gs, int rot, int x, int y) {
    memset(g_tvis, 0, sizeof g_tvis);
    int nn = 0;
    Mino *m = gs->mino;
    g_nodes[nn] = (BfsNode){ m->anchor->x, m->anchor->y, (int)m->rotation, -1, -1, copyMino(m) };
    g_tvis[m->anchor->y + 2][m->anchor->x + 6][m->rotation] = 1;
    nn++;
    int target = -1;
    for (int head = 0; head < nn && target < 0; head++) {
        for (int op = 0; op < 6 && target < 0; op++) {
            freeMino(gs->mino);
            gs->mino = copyMino(g_nodes[head].snap);
            applyOp(gs, op);
            Mino *nm = gs->mino;
            int nx = nm->anchor->x, ny = nm->anchor->y, nr = (int)nm->rotation;
            if (nx < -6 || nx >= 16 || ny < -2 || ny >= 26) continue;
            if (g_tvis[ny + 2][nx + 6][nr]) continue;
            g_tvis[ny + 2][nx + 6][nr] = 1;
            if (nn >= DN) break;
            g_nodes[nn] = (BfsNode){ nx, ny, nr, head, op, copyMino(nm) };
            if (nx == x && ny == y && nr == rot) target = nn;
            nn++;
        }
    }
    bool ok = false;
    freeMino(gs->mino);
    gs->mino = copyMino(g_nodes[0].snap);
    if (target >= 0) {
        int ops[512];
        int k = 0;
        for (int i = target; i > 0; i = g_nodes[i].parent)
            if (k < 512) ops[k++] = g_nodes[i].op;
        for (int i = k - 1; i >= 0; i--) applyOp(gs, ops[i]);
        Mino *fm = gs->mino;
        ok = fm->anchor->x == x && fm->anchor->y == y && (int)fm->rotation == rot;
    }
    for (int i = 0; i < nn; i++) freeMino(g_nodes[i].snap);
    return ok;
}

/* Every lock position the REAL game can reach for a freshly spawned piece of
 * this type (BFS over the real move / soft drop / rotate functions). Cell keys
 * are the sorted 4 block ids so that rotations covering the same cells compare equal. */
typedef struct { int rot, x, y; unsigned key; } GameLock;
static unsigned cellKey(const Mino *m) {
    int c[4] = { m->anchor->y * 10 + m->anchor->x, m->block1->y * 10 + m->block1->x,
                 m->block2->y * 10 + m->block2->x, m->block3->y * 10 + m->block3->x };
    for (int i = 1; i < 4; i++) {
        int v = c[i], j = i - 1;
        while (j >= 0 && c[j] > v) { c[j + 1] = c[j]; j--; }
        c[j + 1] = v;
    }
    return (unsigned)c[0] | ((unsigned)c[1] << 8) | ((unsigned)c[2] << 16) | ((unsigned)c[3] << 24);
}
static int gameLockPositions(GameState *gs, int type, GameLock *out, int max) {
    memset(g_tvis, 0, sizeof g_tvis);
    setMinoT(gs, spawnTypeT(gs, type));
    int nn = 0, nl = 0;
    Mino *m = gs->mino;
    g_nodes[nn] = (BfsNode){ m->anchor->x, m->anchor->y, (int)m->rotation, -1, -1, copyMino(m) };
    g_tvis[m->anchor->y + 2][m->anchor->x + 6][m->rotation] = 1;
    nn++;
    for (int head = 0; head < nn; head++) {
        freeMino(gs->mino);
        gs->mino = copyMino(g_nodes[head].snap);
        if (lockedDown(gs) && nl < max)
            out[nl++] = (GameLock){ g_nodes[head].rot, g_nodes[head].x, g_nodes[head].y, cellKey(gs->mino) };
        for (int op = 0; op < 6; op++) {
            freeMino(gs->mino);
            gs->mino = copyMino(g_nodes[head].snap);
            applyOp(gs, op);
            Mino *nm = gs->mino;
            int nx = nm->anchor->x, ny = nm->anchor->y, nr = (int)nm->rotation;
            if (nx < -6 || nx >= 16 || ny < -2 || ny >= 26) continue;
            if (g_tvis[ny + 2][nx + 6][nr]) continue;
            g_tvis[ny + 2][nx + 6][nr] = 1;
            if (nn >= DN) break;
            g_nodes[nn] = (BfsNode){ nx, ny, nr, head, op, copyMino(nm) };
            nn++;
        }
    }
    for (int i = 0; i < nn; i++) freeMino(g_nodes[i].snap);
    return nl;
}

/* ---- replay a whole solution through the real game functions ----
 * `queue` holds the pieces AFTER `current` (same as the solver's input).
 * spinOut[i] (optional) is set when move i ended on a rotation input. */
static void replaySolution(GameState *gs, const PcSolution *sol,
                           const int *queue, int queueLen, int current, int holdStart,
                           int maxMoves, bool *spinOut) {
    int qi = 0;
    int hand = current;
    gs->hold->hasMino = holdStart >= 0;
    gs->hold->minoType = holdStart >= 0 ? (MinoType)holdStart : MinoT;
    setMinoT(gs, spawnTypeT(gs, current));
    int limit = sol->count;
    if (maxMoves >= 0 && maxMoves < limit) limit = maxMoves;
    for (int i = 0; i < limit; i++) {
        const PcMove *m = &sol->moves[i];
        if (hand >= 0) setMinoT(gs, spawnTypeT(gs, hand)); /* the hand piece is the active mino */
        if (m->useHold) {
            int newHand;
            if (gs->hold->hasMino) {
                hold(gs); /* the real swap */
                CHECK(gs->mino != NULL);
                newHand = gs->mino ? (int)gs->mino->minoType : -1;
            } else {
                /* holdNoMino draws from the random bag; emulate with our queue */
                CHECK(qi < queueLen);
                newHand = qi < queueLen ? queue[qi] : -1;
                qi++;
                gs->hold->minoType = (MinoType)hand;
                gs->hold->hasMino = true;
            }
            hand = newHand;
        }
        CHECK(m->type == hand);
        setMinoT(gs, spawnTypeT(gs, m->type)); /* real spawn of this piece */
        CHECK(driveTo(gs, m->rot, m->x, m->y));
        CHECK(lockedDown(gs)); /* the target must be a lock position */
        if (spinOut) spinOut[i] = gs->lastActionWasRotation;
        hardDrop(gs); /* real drop + commit + clearLines */
        CHECK(gs->mino->anchor->x == m->x);
        CHECK(gs->mino->anchor->y == m->y);
        CHECK((int)gs->mino->rotation == m->rot);
        CHECK(!gs->dead);
        hand = qi < queueLen ? queue[qi] : -1;
        qi++;
    }
}

static unsigned lcg(unsigned *s) { *s = *s * 1664525u + 1013904223u; return *s >> 8; }

/* ---- tests ---- */

void test_pcsolver_ten_piece_pc_from_empty(void) {
    uint16_t rows[4] = { 0, 0, 0, 0 };
    /* a plain two-bag order I J S O Z T L | T O Z, the kind a bot sees */
    int current = MinoI;
    int queue[9] = { MinoJ, MinoS, MinoO, MinoZ, MinoT, MinoL, MinoT, MinoO, MinoZ };
    PcSolution sol;
    memset(&sol, 0, sizeof sol);
    clock_t t0 = clock();
    bool ok = pcSolve(rows, 4, current, queue, 9, -1, true, 10, &sol);
    double ms = (double)(clock() - t0) * 1000.0 / (double)CLOCKS_PER_SEC;
    printf("pcsolver 10-piece empty-board PC: %.2f ms (found=%d count=%d lines=%d nodes=%ld)\n",
           ms, (int)ok, sol.count, sol.linesCleared, pcLastNodes());
    CHECK(ok);
    CHECK(sol.count == 10); /* 40 cells = exactly ten pieces */
    CHECK(sol.linesCleared == 4);
    CHECK(pcPossible(rows, 4, current, queue, 9, -1, true, 10));
    CHECK(!pcLastTruncated());
    CHECK(ms < 1000.0); /* generous CI bound; ~10-50 ms typical at -O2 */
    GameState *gs = setupBoard(rows, 4, -1);
    replaySolution(gs, &sol, queue, 9, current, -1, -1, NULL);
    CHECK(boardEmptyGs(gs));
    CHECK(gs->linesCleared == sol.linesCleared);
    freeTestGame(gs);
}

void test_pcsolver_impossible_cases(void) {
    PcSolution sol;
    int qo[6] = { MinoO, MinoO, MinoO, MinoO, MinoO, MinoO };
    /* odd cell count: no sequence of 4-cell pieces and 10-cell rows empties it */
    uint16_t odd[4] = { 0x001, 0, 0, 0 };
    CHECK(!pcSolve(odd, 4, MinoI, qo, 6, -1, true, 10, &sol));
    CHECK(sol.count == 0);
    /* an empty 4-row board needs exactly 10 pieces: 6 pieces in total cannot do it */
    uint16_t empty[4] = { 0, 0, 0, 0 };
    int q5[5] = { MinoO, MinoT, MinoL, MinoJ, MinoS };
    CHECK(!pcSolve(empty, 4, MinoI, q5, 5, -1, true, 10, &sol));
    /* maxPieces caps the length: the 10-piece PC does not fit in 9 */
    int q9[9] = { MinoJ, MinoS, MinoO, MinoZ, MinoT, MinoL, MinoT, MinoO, MinoZ };
    CHECK(!pcSolve(empty, 4, MinoI, q9, 9, -1, true, 9, &sol));
    /* a 1x4 gap needs an I: five O's can never fill it ... */
    uint16_t gap[4] = { 0x3F0, 0, 0, 0 };
    CHECK(!pcSolve(gap, 4, MinoO, qo, 5, -1, true, 5, &sol));
    CHECK(!pcLastTruncated());
    /* ... and the same board with an I in hand is a one-piece PC */
    clock_t t0 = clock();
    CHECK(pcSolve(gap, 4, MinoI, qo, 5, -1, true, 5, &sol));
    printf("pcsolver 1x4 gap: %.3f ms\n", (double)(clock() - t0) * 1000.0 / (double)CLOCKS_PER_SEC);
    CHECK(sol.count == 1 && sol.linesCleared == 1);
    CHECK(sol.moves[0].type == MinoI && !sol.moves[0].useHold);
    /* a single-cell pocket under an overhang that no O can ever reach: O cannot
     * cover a 1-wide hole even after the cover row clears, in exact mode too */
    uint16_t pocket[4] = { 0x3FE, 0x001, 0, 0 };
    CHECK(!pcSolve(pocket, 4, MinoO, qo, 5, -1, true, 5, &sol));
    unsigned old = pcSetPruning(PC_PRUNE_EXACT);
    CHECK(!pcSolve(pocket, 4, MinoO, qo, 5, -1, true, 5, &sol));
    CHECK(!pcLastTruncated());
    pcSetPruning(old);
    /* a bad hold swap is not a loophole: 2x2 hole + only T pieces */
    uint16_t hole[2] = { 0x0FF, 0x0FF };
    int qt[1] = { MinoT };
    CHECK(!pcSolve(hole, 2, MinoT, qt, 1, -1, true, 2, &sol));
}

void test_pcsolver_pco_style_partial_board(void) {
    /* The PCO bag-1 board (design-refs/openers/pco.txt, "PCO bag-1 standard"):
     * six pieces placed, I kept in hold. Build it with the opener's own
     * placements through the REAL game, using FORMAT.md's convention
     * (x identical, y_engine = 23 - y_fumen), then solve the bag-2 PC. */
    static const struct { char piece; int rot; int x; int yFumen; } opener[6] = {
        { 'J', ROT_0, 1, 0 }, { 'O', ROT_0, 1, 1 }, { 'L', ROT_2, 1, 3 },
        { 'Z', ROT_0, 7, 0 }, { 'T', ROT_L, 9, 1 }, { 'S', ROT_0, 8, 2 },
    };
    static const char *grid[4] = { "LLL.....SS", "LOO....SST", "JOO...ZZTT", "JJJ....ZZT" };
    uint16_t empty[6] = { 0, 0, 0, 0, 0, 0 };
    GameState *gs = setupBoard(empty, 6, -1);
    for (int i = 0; i < 6; i++) {
        int type = (int)(strchr("IOTLJSZ", opener[i].piece) - "IOTLJSZ");
        int yEng = 23 - opener[i].yFumen;
        uint16_t before[6];
        extractRows(gs, 6, before);
        PcMove pl[128];
        int n = pcPlacements(before, 6, type, pl, 128);
        bool listed = false;
        for (int k = 0; k < n; k++)
            if (pl[k].rot == opener[i].rot && pl[k].x == opener[i].x && pl[k].y == yEng) listed = true;
        CHECK(listed); /* the opener placement is a reachable lock position */
        setMinoT(gs, spawnTypeT(gs, type));
        CHECK(driveTo(gs, opener[i].rot, opener[i].x, yEng));
        hardDrop(gs);
    }
    uint16_t part[6];
    extractRows(gs, 6, part);
    freeTestGame(gs);
    for (int r = 0; r < 4; r++) { /* grid is top-first; rows[0] is the bottom row */
        uint16_t m = 0;
        for (int x = 0; x < 10; x++) if (grid[3 - r][x] != '.') m |= (uint16_t)(1u << x);
        CHECK(part[r] == m);
    }
    CHECK(part[4] == 0 && part[5] == 0);

    /* bag 2 arrives in four different orders, I in hold */
    static const int orders[4][4] = {
        { MinoJ, MinoL, MinoO, MinoT }, { MinoL, MinoT, MinoJ, MinoO },
        { MinoT, MinoJ, MinoL, MinoO }, { MinoO, MinoJ, MinoT, MinoL },
    };
    double worst = 0;
    for (int o = 0; o < 4; o++) {
        PcSolution sol;
        clock_t t0 = clock();
        bool ok = pcSolve(part, 6, orders[o][0], orders[o] + 1, 3, MinoI, true, 10, &sol);
        double ms = (double)(clock() - t0) * 1000.0 / (double)CLOCKS_PER_SEC;
        if (ms > worst) worst = ms;
        CHECK(ok);
        CHECK(sol.count == 4 && sol.linesCleared == 4);
        bool usedHold = false;
        for (int i = 0; i < sol.count; i++) usedHold |= sol.moves[i].useHold;
        CHECK(usedHold); /* the held I is part of every PCO solution */
        GameState *g2 = setupBoard(part, 6, MinoI);
        replaySolution(g2, &sol, orders[o] + 1, 3, orders[o][0], MinoI, -1, NULL);
        CHECK(boardEmptyGs(g2));
        CHECK(g2->linesCleared == 4);
        freeTestGame(g2);
    }
    printf("pcsolver PCO bag-2 solves: worst %.3f ms\n", worst);
}

void test_pcsolver_hold_required(void) {
    /* 2x2 hole at cols 8-9 (rows 22-23) only fits the held O; the current T
     * cannot clear anything, so the PC exists only via a hold swap */
    uint16_t rows[2] = { 0x0FF, 0x0FF };
    PcSolution sol;
    bool ok = pcSolve(rows, 2, MinoT, NULL, 0, MinoO, true, 1, &sol);
    CHECK(ok);
    CHECK(sol.count == 1);
    CHECK(sol.moves[0].useHold);
    CHECK(sol.moves[0].type == MinoO);
    CHECK(sol.moves[0].x == 8 && sol.moves[0].y == 23 && sol.moves[0].rot == ROT_0);
    CHECK(sol.linesCleared == 2);
    GameState *gs = setupBoard(rows, 2, MinoO);
    replaySolution(gs, &sol, NULL, 0, MinoT, MinoO, -1, NULL); /* real hold() swap */
    CHECK(boardEmptyGs(gs));
    CHECK(gs->linesCleared == 2);
    freeTestGame(gs);
    /* without the ability to hold there is no solution */
    CHECK(!pcSolve(rows, 2, MinoT, NULL, 0, MinoO, false, 1, &sol));
    CHECK(!pcPossible(rows, 2, MinoT, NULL, 0, MinoO, false, 1));
    /* hold in the other direction: empty hold, the O is next in the queue, so
     * stash the T and draw the O */
    int q[1] = { MinoO };
    CHECK(pcSolve(rows, 2, MinoT, q, 1, -1, true, 1, &sol));
    CHECK(sol.count == 1 && sol.moves[0].useHold && sol.moves[0].type == MinoO);
    GameState *g2 = setupBoard(rows, 2, -1);
    replaySolution(g2, &sol, q, 1, MinoT, -1, -1, NULL);
    CHECK(boardEmptyGs(g2));
    freeTestGame(g2);
    CHECK(!pcSolve(rows, 2, MinoT, q, 1, -1, false, 1, &sol));
}

void test_pcsolver_tspin_required_pc(void) {
    /* TSD pocket: the T only completes rows 22-23 by rotating to ROT_2 at
     * (4,22) under the overhang; a straight drop leaves (4,23) unfilled and
     * the leftover single cell can never be cleared */
    uint16_t rows[3] = { 0x3EF, 0x3C7, 0x00F }; /* rows[0] = bottom row 23 */
    int queue[4] = { MinoO, MinoI, MinoI, MinoI };
    PcSolution sol;
    clock_t t0 = clock();
    bool ok = pcSolve(rows, 3, MinoT, queue, 4, -1, false, 5, &sol);
    double ms = (double)(clock() - t0) * 1000.0 / (double)CLOCKS_PER_SEC;
    printf("pcsolver T-spin PC: %.2f ms (found=%d count=%d lines=%d)\n",
           ms, (int)ok, sol.count, sol.linesCleared);
    CHECK(ok);
    CHECK(sol.count == 5);
    CHECK(sol.linesCleared == 4);
    /* the pocket cell (4,23) is reachable for the T only by rotating into it */
    PcMove pl[128];
    int n = pcPlacements(rows, 3, MinoT, pl, 128);
    bool spinListed = false, straightListed = false;
    for (int i = 0; i < n; i++) {
        if (pl[i].rot == ROT_2 && pl[i].x == 4 && pl[i].y == 22) spinListed = true;
        if (pl[i].rot == ROT_2 && pl[i].x == 4 && pl[i].y == 21) straightListed = true;
    }
    CHECK(spinListed);
    CHECK(!straightListed); /* (3,21) is filled: the T cannot come down into the pocket */
    bool tSpin = false;
    for (int i = 0; i < sol.count; i++) {
        if (sol.moves[i].type == MinoT) {
            CHECK(sol.moves[i].rot == ROT_2);
            CHECK(sol.moves[i].x == 4 && sol.moves[i].y == 22);
            tSpin = true;
        }
    }
    CHECK(tSpin);
    GameState *gs = setupBoard(rows, 3, -1);
    bool spin[16] = { false };
    replaySolution(gs, &sol, queue, 4, MinoT, -1, -1, spin);
    CHECK(spin[0]); /* the T move ends on a rotation input: a real spin */
    CHECK(boardEmptyGs(gs));
    CHECK(gs->linesCleared == 4);
    freeTestGame(gs);
}

void test_pcsolver_api_edge_cases(void) {
    uint16_t rows[4] = { 0, 0, 0, 0 };
    uint16_t rows24[24] = { 0 };
    int queue[3] = { MinoO, MinoT, MinoL };
    PcSolution sol;
    /* nothing in hand: solvable only if the board is already empty */
    CHECK(pcSolve(rows, 4, -1, queue, 3, -1, true, 3, &sol));
    CHECK(sol.count == 0 && sol.linesCleared == 0);
    uint16_t filled[2] = { 0x3FE, 0x3FE };
    CHECK(!pcSolve(filled, 2, -1, queue, 3, -1, true, 3, &sol));
    /* 4 pieces = 16 cells can never leave an empty field empty */
    CHECK(!pcSolve(rows, 4, MinoI, queue, 3, -1, true, 4, &sol));
    /* height is clamped to the 24-row field, not trusted */
    CHECK(pcSolve(rows24, 99, -1, queue, 0, -1, true, 3, &sol));
    /* invalid piece ids and pointers are rejected */
    int badq[3] = { MinoO, 9, MinoT };
    CHECK(!pcSolve(rows, 4, MinoI, badq, 3, -1, true, 4, &sol));
    CHECK(!pcSolve(rows, 4, 42, queue, 3, -1, true, 4, &sol));
    CHECK(!pcSolve(rows, 4, MinoI, queue, 3, 9, true, 4, &sol));
    CHECK(!pcSolve(rows, 4, MinoI, NULL, 3, -1, true, 4, &sol));
    CHECK(!pcSolve(NULL, 4, MinoI, queue, 3, -1, true, 4, &sol));
    CHECK(!pcSolve(rows, 4, MinoI, queue, 3, -1, true, 0, &sol));
    /* out may be NULL; rows may be NULL when height is 0 */
    CHECK(!pcPossible(NULL, 0, MinoI, queue, 3, -1, true, 4));
    /* maxPieces caps the pieces used: one O cannot clear two rows with a hole each */
    uint16_t two[2] = { 0x3FC, 0x3FC };
    CHECK(pcSolve(two, 2, MinoO, NULL, 0, -1, true, 1, &sol));
    CHECK(sol.count == 1 && sol.linesCleared == 2);
    CHECK(!pcSolve(two, 2, MinoT, NULL, 0, -1, true, 1, &sol));
    /* the node budget is honoured and reported: a starved search says "truncated" */
    int q9[9] = { MinoJ, MinoS, MinoO, MinoZ, MinoT, MinoL, MinoT, MinoO, MinoZ };
    long oldBudget = pcSetNodeBudget(50);
    CHECK(!pcSolve(rows, 4, MinoI, q9, 9, -1, true, 10, &sol));
    CHECK(pcLastTruncated());
    pcSetNodeBudget(oldBudget);
    CHECK(pcSolve(rows, 4, MinoI, q9, 9, -1, true, 10, &sol));
    CHECK(!pcLastTruncated());
    /* a full row in the input is treated as already gone */
    uint16_t withFull[3] = { 0x3FC, 0x3FF, 0x3FC };
    CHECK(pcSolve(withFull, 3, MinoO, NULL, 0, -1, true, 1, &sol));
}

void test_pcsolver_matches_game_reachability(void) {
    /* The solver's lock positions must be exactly the real game's: same
     * moves, soft drop, SRS kicks and 180 kicks, tucks and all. Random boards
     * with overhangs; BFS over the real functions is the reference. */
    unsigned seed = 12345;
    int boards = 14, checked = 0;
    for (int bi = 0; bi < boards; bi++) {
        int height = 2 + (int)(lcg(&seed) % 4);
        int density = 20 + (int)(lcg(&seed) % 40);
        uint16_t rows[6] = { 0 };
        for (int r = 0; r < height; r++) {
            for (int x = 0; x < 10; x++) if ((int)(lcg(&seed) % 100) < density) rows[r] |= (uint16_t)(1u << x);
            if (rows[r] == 0x3FF) rows[r] &= (uint16_t)~(1u << (lcg(&seed) % 10));
        }
        GameState *gs = setupBoard(rows, height, -1);
        for (int t = 0; t < 7; t++) {
            GameLock locks[256];
            int nl = gameLockPositions(gs, t, locks, 256);
            PcMove pl[256];
            int np = pcPlacements(rows, height, t, pl, 256);
            /* every solver placement is a game lock position */
            for (int i = 0; i < np; i++) {
                bool found = false;
                for (int k = 0; k < nl; k++)
                    if (locks[k].rot == pl[i].rot && locks[k].x == pl[i].x && locks[k].y == pl[i].y) found = true;
                CHECK(found);
            }
            /* and every game lock position's cells are covered by a solver placement */
            for (int k = 0; k < nl; k++) {
                bool covered = false;
                for (int i = 0; i < np && !covered; i++) {
                    for (int q = 0; q < nl; q++)
                        if (locks[q].rot == pl[i].rot && locks[q].x == pl[i].x && locks[q].y == pl[i].y &&
                            locks[q].key == locks[k].key) { covered = true; break; }
                }
                CHECK(covered);
            }
            checked += np;
        }
        freeTestGame(gs);
    }
    CHECK(checked > 200);
}

void test_pcsolver_default_pruning_agrees_with_exact(void) {
    /* The default region rule is a heuristic: whatever it finds must be a real
     * PC, and the exhaustive sound-pruning search must find it too. Check the
     * PCO board with a spread of queues, both ways, and replay each answer. */
    uint16_t part[4] = { 0x387, 0x3C7, 0x387, 0x307 };
    unsigned seed = 777;
    int solvedDefault = 0, solvedExact = 0;
    for (int it = 0; it < 40; it++) {
        int pieces[5];
        for (int i = 0; i < 5; i++) pieces[i] = (int)(lcg(&seed) % 7);
        int hold = (lcg(&seed) & 1) ? (int)(lcg(&seed) % 7) : -1;
        bool canHold = (lcg(&seed) & 3) != 0;
        PcSolution a, b;
        unsigned old = pcSetPruning(PC_PRUNE_DEFAULT);
        bool rd = pcSolve(part, 4, pieces[0], pieces + 1, 4, hold, canHold, 4, &a);
        pcSetPruning(PC_PRUNE_EXACT);
        bool re = pcSolve(part, 4, pieces[0], pieces + 1, 4, hold, canHold, 4, &b);
        pcSetPruning(old);
        CHECK(!pcLastTruncated());
        solvedDefault += rd;
        solvedExact += re;
        CHECK(!rd || re); /* default never finds what exact cannot */
        if (re) {
            GameState *gs = setupBoard(part, 4, hold);
            replaySolution(gs, &b, pieces + 1, 4, pieces[0], hold, -1, NULL);
            CHECK(boardEmptyGs(gs));
            freeTestGame(gs);
        }
    }
    CHECK(solvedExact > 0);
    CHECK(solvedDefault <= solvedExact);
    printf("pcsolver pruning check: default solved %d, exact solved %d of 40\n", solvedDefault, solvedExact);
}
