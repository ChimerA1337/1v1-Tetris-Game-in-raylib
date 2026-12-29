// W-182..W-188: scripted bot play. See include/model/botplan.h.
//
// An opener step is a TARGET: the board the step should produce, before its
// line clears, cell by cell with the piece letter that must fill each cell
// (X = any piece, '#' = already filled). The planner searches the visible
// queue (current piece, hold, preview) for an order of placements that fills
// the target - every placement resting, reachable from spawn through the
// game's SRS kicks, and on cells of its own letter - and plays the first one
// with the game's real move functions. Rows that fill up clear in the target
// exactly as on the board, so pieces may come in any order the queue allows.
// When no order completes the step, the step is abandoned and the bot falls
// back to the beam search (it never gets stuck).
#include "model/botplan.h"
#include "model/bot.h"
#include "model/openers.h"
#include "model/pcsolver.h"
#include "model/minos.h"
#include "model/rotation.h"
#include "model/tetorisuLogic.h"
#include "model/randomizer.h"
#include "model/board.h"
#include "view/block.h"
#include "view/hold.h"
#include "shared/settings.h"
#include "shared/definitions.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define PW 10
#define PH 24

// ---------------------------------------------------------------------------
// Geometry: cell offsets per rotation and the anchor shift of each basic
// rotation, measured from the game's own spawn/rotate functions.
static int g_cells[7][4][4][2];
static int g_cw[7][4][2], g_ccw[7][4][2];
static int g_spawn[7][2];
static bool g_geomReady = false, g_geomOk = true;

static Mino *spawnType(Board *b, int t) {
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
static void basicRotate(Mino *m, bool cw) {
    switch (m->minoType) {
        case MinoJ: cw ? rotateRightMinoJ(m) : rotateLeftMinoJ(m); break;
        case MinoL: cw ? rotateRightMinoL(m) : rotateLeftMinoL(m); break;
        case MinoT: cw ? rotateRightMinoT(m) : rotateLeftMinoT(m); break;
        case MinoS: cw ? rotateRightMinoS(m) : rotateLeftMinoS(m); break;
        case MinoZ: cw ? rotateRightMinoZ(m) : rotateLeftMinoZ(m); break;
        case MinoI: cw ? rotateRightMinoI(m) : rotateLeftMinoI(m); break;
        default: break;
    }
}
static void minoOffsets(const Mino *m, int out[4][2]) {
    const Block *b[4] = { m->anchor, m->block1, m->block2, m->block3 };
    for (int i = 0; i < 4; i++) {
        out[i][0] = b[i]->x - m->anchor->x;
        out[i][1] = b[i]->y - m->anchor->y;
    }
}
static bool sameCellSet(const int a[4][2], const int b[4][2]) {
    for (int i = 0; i < 4; i++) {
        bool found = false;
        for (int j = 0; j < 4 && !found; j++) found = a[i][0] == b[j][0] && a[i][1] == b[j][1];
        if (!found) return false;
    }
    return true;
}
static void initGeometry(GameState *gs) {
    if (g_geomReady) return;
    Board *scratch = createBoard(gs->settings);
    for (int t = 0; t < 7; t++) {
        Mino *m = spawnType(scratch, t);
        g_spawn[t][0] = m->anchor->x;
        g_spawn[t][1] = m->anchor->y;
        for (int r = 0; r < 4; r++) {
            minoOffsets(m, g_cells[t][r]);
            if (t != MinoO) {
                Mino *c = copyMino(m);
                basicRotate(c, true);
                g_cw[t][r][0] = c->anchor->x - m->anchor->x;
                g_cw[t][r][1] = c->anchor->y - m->anchor->y;
                freeMino(c);
                c = copyMino(m);
                basicRotate(c, false);
                g_ccw[t][r][0] = c->anchor->x - m->anchor->x;
                g_ccw[t][r][1] = c->anchor->y - m->anchor->y;
                freeMino(c);
                basicRotate(m, true);
                m->rotation = (Rotation)((r + 1) % 4);
            }
        }
        freeMino(m);
    }
    // Consistency: ccw from r must give rotation r-1's cell set; cw gives r+1's.
    for (int t = 0; t < 7; t++) {
        if (t == MinoO) {
            for (int r = 1; r < 4; r++) memcpy(g_cells[t][r], g_cells[t][0], sizeof(g_cells[t][0]));
            continue;
        }
        for (int r = 0; r < 4; r++) {
            Mino *m = spawnType(scratch, t);
            for (int k = 0; k < r; k++) { basicRotate(m, true); m->rotation = (Rotation)((k + 1) % 4); }
            Mino *c = copyMino(m);
            basicRotate(c, false);
            int off[4][2];
            minoOffsets(c, off);
            if (!sameCellSet(off, g_cells[t][(r + 3) % 4])) g_geomOk = false;
            freeMino(c);
            freeMino(m);
        }
    }
    freeBoard(scratch);
    g_geomReady = true;
}
bool botPlanGeometryOk(GameState *gs) {
    initGeometry(gs);
    return g_geomOk;
}
void botPlanCells(GameState *gs, int type, int rot, int x, int y, int cells[4][2]) {
    initGeometry(gs);
    for (int i = 0; i < 4; i++) {
        cells[i][0] = x + g_cells[type][rot & 3][i][0];
        cells[i][1] = y + g_cells[type][rot & 3][i][1];
    }
}

// ---------------------------------------------------------------------------
// Reachability: BFS over (rotation, anchor x, anchor y) with left, right,
// cw/ccw/180 rotations (the game's kick tables) and soft drop to the floor.
#define SX 3
#define SY 4
#define NX (PW + 6)
#define NY (PH + 8)
#define NSTATE (4 * NX * NY)
typedef struct { signed char rot, x, y; } PState;
static int stIndex(int rot, int x, int y) { return (rot * NX + (x + SX)) * NY + (y + SY); }
static bool fits(const bool occ[PW][PH], int t, int rot, int x, int y) {
    for (int i = 0; i < 4; i++) {
        int cx = x + g_cells[t][rot][i][0], cy = y + g_cells[t][rot][i][1];
        if (cx < 0 || cx >= PW || cy < 0 || cy >= PH || occ[cx][cy]) return false;
    }
    return true;
}
static bool inRange(int x, int y) { return x >= -SX && x < PW + 3 && y >= -SY && y < PH + 4; }
typedef struct {
    int parent[NSTATE];
    signed char move[NSTATE];
    PState states[NSTATE];
    int n;
} Bfs;
// Applies move m to s; returns false when it does nothing.
static bool stepMove(const bool occ[PW][PH], int t, PState s, int m, PState *out) {
    int rot = s.rot, x = s.x, y = s.y;
    if (m == 0 || m == 1) {
        int nx = x + (m == 0 ? -1 : 1);
        if (!fits(occ, t, rot, nx, y)) return false;
        *out = (PState){ (signed char)rot, (signed char)nx, (signed char)y };
        return true;
    }
    if (m == 5) {
        int ny = y;
        while (fits(occ, t, rot, x, ny + 1)) ny++;
        if (ny == y) return false;
        *out = (PState){ (signed char)rot, (signed char)x, (signed char)ny };
        return true;
    }
    if (t == MinoO) return false;
    int r1, bx, by;
    const int (*kicks)[2];
    if (m == 2 || m == 3) {
        bool cw = m == 2;
        r1 = cw ? (rot + 1) % 4 : (rot + 3) % 4;
        bx = x + (cw ? g_cw[t][rot][0] : g_ccw[t][rot][0]);
        by = y + (cw ? g_cw[t][rot][1] : g_ccw[t][rot][1]);
        kicks = t == MinoI ? KICKS_I[rot][r1] : KICKS_JLSTZ[rot][r1];
    } else {
        r1 = (rot + 2) % 4;
        bx = x + g_cw[t][rot][0] + g_cw[t][(rot + 1) % 4][0];
        by = y + g_cw[t][rot][1] + g_cw[t][(rot + 1) % 4][1];
        kicks = t == MinoI ? KICKS_180_I[rot] : KICKS_180_JLSTZ[rot];
    }
    for (int k = 0; k < 5; k++) {
        int nx = bx + kicks[k][0], ny = by - kicks[k][1];
        if (fits(occ, t, r1, nx, ny)) {
            *out = (PState){ (signed char)r1, (signed char)nx, (signed char)ny };
            return true;
        }
    }
    return false;
}
static void bfsRun(const bool occ[PW][PH], int t, PState start, Bfs *b) {
    static unsigned char seen[NSTATE];
    memset(seen, 0, sizeof(seen));
    b->n = 0;
    if (!fits(occ, t, start.rot, start.x, start.y)) return;
    b->states[b->n] = start;
    b->parent[b->n] = -1;
    b->move[b->n] = -1;
    b->n++;
    seen[stIndex(start.rot, start.x, start.y)] = 1;
    for (int head = 0; head < b->n; head++) {
        PState s = b->states[head];
        for (int m = 0; m < 6; m++) {
            PState ns;
            if (!stepMove(occ, t, s, m, &ns) || !inRange(ns.x, ns.y)) continue;
            int id = stIndex(ns.rot, ns.x, ns.y);
            if (seen[id]) continue;
            seen[id] = 1;
            b->states[b->n] = ns;
            b->parent[b->n] = head;
            b->move[b->n] = (signed char)m;
            b->n++;
        }
    }
}
static bool resting(const bool occ[PW][PH], int t, PState s) { return !fits(occ, t, s.rot, s.x, s.y + 1); }
static void stateCells(int t, PState s, int cells[4][2]) {
    for (int i = 0; i < 4; i++) {
        cells[i][0] = s.x + g_cells[t][s.rot][i][0];
        cells[i][1] = s.y + g_cells[t][s.rot][i][1];
    }
}
static int bfsPath(const Bfs *b, int idx, int *moves) {
    int rev[PLAN_MAX_PATH], n = 0;
    while (idx > 0 && n < PLAN_MAX_PATH) { rev[n++] = b->move[idx]; idx = b->parent[idx]; }
    for (int i = 0; i < n; i++) moves[i] = rev[n - 1 - i];
    return n;
}
static Bfs g_bfs;
bool botPlanFindPath(GameState *gs, const bool occ[10][24], int type, int rot, int x, int y,
                     const int cells[4][2], int *moves, int *count) {
    initGeometry(gs);
    bfsRun(occ, type, (PState){ (signed char)rot, (signed char)x, (signed char)y }, &g_bfs);
    for (int i = 0; i < g_bfs.n; i++) {
        if (!resting(occ, type, g_bfs.states[i])) continue;
        int c[4][2];
        stateCells(type, g_bfs.states[i], c);
        if (!sameCellSet(c, cells)) continue;
        *count = bfsPath(&g_bfs, i, moves);
        return true;
    }
    return false;
}
static void readBoard(GameState *gs, bool occ[PW][PH]) {
    Board *b = gs->boards->leftBoard;
    memset(occ, 0, sizeof(bool) * PW * PH);
    for (int x = 0; x < PW && x < b->xBlocks; x++)
        for (int y = 0; y < PH && y < b->yBlocks; y++) occ[x][y] = getBlock(b, x, y)->occupied;
}
static void currentCells(GameState *gs, int cells[4][2]) {
    Mino *m = gs->mino;
    const Block *b[4] = { m->anchor, m->block1, m->block2, m->block3 };
    for (int i = 0; i < 4; i++) { cells[i][0] = b[i]->x; cells[i][1] = b[i]->y; }
}
bool botPlanPlaceCells(GameState *gs, const int cells[4][2]) {
    if (gs->mino == NULL) return false;
    initGeometry(gs);
    bool occ[PW][PH];
    readBoard(gs, occ);
    int moves[PLAN_MAX_PATH], n = 0;
    Mino *m = gs->mino;
    if (!botPlanFindPath(gs, occ, m->minoType, m->rotation, m->anchor->x, m->anchor->y, cells, moves, &n))
        return false;
    for (int i = 0; i < n; i++) {
        switch (moves[i]) {
            case 0: moveLeft(gs); break;
            case 1: moveRight(gs); break;
            case 2: rotateRight(gs); break;
            case 3: rotateLeft(gs); break;
            case 4: rotate180(gs); break;
            default: softDrop(gs); break;
        }
    }
    int now[4][2];
    softDrop(gs);
    currentCells(gs, now);
    bool ok = sameCellSet(now, cells);
    spawnMino(gs);
    return ok;
}

// ---------------------------------------------------------------------------
// Targets.
typedef struct { char c[PW][PH]; } Target;   // 0 = not part of the step
static bool targetComplete(const bool occ[PW][PH], const Target *t) {
    for (int x = 0; x < PW; x++)
        for (int y = 0; y < PH; y++)
            if (t->c[x][y] && !occ[x][y]) return false;
    return true;
}
static int targetRemaining(const bool occ[PW][PH], const Target *t) {
    int n = 0;
    for (int x = 0; x < PW; x++)
        for (int y = 0; y < PH; y++)
            if (t->c[x][y] && !occ[x][y]) n++;
    return n;
}
// Every filled board cell must belong to the target.
static bool targetConsistent(const bool occ[PW][PH], const Target *t) {
    for (int x = 0; x < PW; x++)
        for (int y = 0; y < PH; y++)
            if (occ[x][y] && !t->c[x][y]) return false;
    return true;
}
static bool targetWants(const Target *t, const bool occ[PW][PH], int type) {
    char L = openerPieceLetter(type);
    for (int x = 0; x < PW; x++)
        for (int y = 0; y < PH; y++)
            if (!occ[x][y] && (t->c[x][y] == L || t->c[x][y] == 'X')) return true;
    return false;
}
static bool placementMatches(const Target *t, const bool occ[PW][PH], int type, const int cells[4][2]) {
    char L = openerPieceLetter(type);
    for (int i = 0; i < 4; i++) {
        int x = cells[i][0], y = cells[i][1];
        if (occ[x][y]) return false;
        char c = t->c[x][y];
        if (c != L && c != 'X') return false;
    }
    return true;
}
// Places cells, then clears full rows on the board and in the target alike.
static int placeAndClear(bool occ[PW][PH], Target *t, const int cells[4][2]) {
    for (int i = 0; i < 4; i++) occ[cells[i][0]][cells[i][1]] = true;
    int lines = 0;
    for (int y = 0; y < PH; y++) {
        bool full = true;
        for (int x = 0; x < PW && full; x++) full = occ[x][y];
        if (!full) continue;
        lines++;
        for (int r = y; r > 0; r--)
            for (int x = 0; x < PW; x++) {
                occ[x][r] = occ[x][r - 1];
                if (t) t->c[x][r] = t->c[x][r - 1];
            }
        for (int x = 0; x < PW; x++) { occ[x][0] = false; if (t) t->c[x][0] = 0; }
    }
    return lines;
}
// Builds the target of a step (one or more book blocks in order) on `occ`.
// Placement lists are replayed in order, so their coordinates may follow
// earlier clears; the target is kept in the start board's (pre-clear) rows.
static bool buildTarget(const bool occ0[PW][PH], const int *blocks, int nb, bool mirror, Target *out) {
    bool sim[PW][PH];
    memcpy(sim, occ0, sizeof(sim));
    char tv[PW][2 * PH];   // virtual rows: index v + PH, v = start-board row (may go negative)
    memset(tv, 0, sizeof(tv));
    int vmap[PH];
    for (int y = 0; y < PH; y++) vmap[y] = y;
    int nextTop = -1;
    for (int x = 0; x < PW; x++)
        for (int y = 0; y < PH; y++)
            if (sim[x][y]) tv[x][y + PH] = '#';
    int cleared = 0, claimed = 0;
    for (int k = 0; k < nb; k++) {
        const OpenerBlock *b = openerBookBlock(blocks[k]);
        if (b == NULL || b->unverified) return false;
        claimed += b->clears;
        if (b->nPlace > 0) {
            for (int i = 0; i < b->nPlace; i++) {
                int fc[4][2], cells[4][2];
                openerPlacementCells(&b->place[i], fc);
                char L = openerPieceLetter(b->place[i].type);
                if (mirror) L = openerMirrorLetter(L);
                for (int c = 0; c < 4; c++) {
                    cells[c][0] = mirror ? PW - 1 - fc[c][0] : fc[c][0];
                    cells[c][1] = PH - 1 - fc[c][1];
                    if (cells[c][0] < 0 || cells[c][0] >= PW || cells[c][1] < 0 || cells[c][1] >= PH) return false;
                    if (sim[cells[c][0]][cells[c][1]]) return false;
                }
                bool rest = false;
                for (int c = 0; c < 4 && !rest; c++) {
                    int x = cells[c][0], y = cells[c][1] + 1;
                    if (y >= PH) { rest = true; break; }
                    bool own = false;
                    for (int d = 0; d < 4; d++) own |= cells[d][0] == x && cells[d][1] == y;
                    if (!own && sim[x][y]) rest = true;
                }
                if (!rest) return false;
                for (int c = 0; c < 4; c++) {
                    int v = vmap[cells[c][1]];
                    if (v < -PH + 1) return false;
                    tv[cells[c][0]][v + PH] = L;
                    sim[cells[c][0]][cells[c][1]] = true;
                }
                for (int y = 0; y < PH; y++) {
                    bool full = true;
                    for (int x = 0; x < PW && full; x++) full = sim[x][y];
                    if (!full) continue;
                    cleared++;
                    for (int r = y; r > 0; r--) {
                        for (int x = 0; x < PW; x++) sim[x][r] = sim[x][r - 1];
                        vmap[r] = vmap[r - 1];
                    }
                    for (int x = 0; x < PW; x++) sim[x][0] = false;
                    vmap[0] = nextTop--;
                }
            }
        } else if (b->gridRows > 0) {
            if (k != 0) return false;   // a grid describes the step's start board
            for (int r = 0; r < b->gridRows; r++) {
                int y = PH - b->gridRows + r;
                for (int fx = 0; fx < PW; fx++) {
                    char ch = b->grid[r][fx];
                    int x = mirror ? PW - 1 - fx : fx;
                    if (ch == '.') continue;
                    if (mirror) ch = openerMirrorLetter(ch);
                    if (!sim[x][y]) tv[x][y + PH] = ch;
                }
            }
            for (int x = 0; x < PW; x++)
                for (int y = 0; y < PH; y++)
                    if (sim[x][y]) {
                        int r = y - (PH - b->gridRows);
                        int fx = mirror ? PW - 1 - x : x;
                        if (r < 0 || b->grid[r][fx] == '.') return false;   // board not inside the grid
                    }
        } else {
            return false;
        }
    }
    if (claimed > 0 && nb > 0 && openerBookBlock(blocks[nb - 1])->nPlace > 0 && cleared != claimed) return false;
    memset(out, 0, sizeof(*out));
    bool any = false;
    for (int x = 0; x < PW; x++)
        for (int v = -PH; v < PH; v++) {
            char c = tv[x][v + PH];
            if (!c) continue;
            if (v < 0) return false;
            out->c[x][v] = c;
            if (c != '#') any = true;
        }
    return any;
}

// ---------------------------------------------------------------------------
// The planner: depth-first over the visible queue with one hold.
typedef struct {
    bool hasPlace;
    bool holdFirst;
    int type;
    int cells[4][2];
} PlanMove;
typedef struct {
    int queue[16];
    int qn;
    bool allowHold;
    long nodes, nodeCap;
} PlanCtx;
#define SCORE_DONE 100000
#define SCORE_OPEN 50000
static int planDfs(PlanCtx *c, const bool occ[PW][PH], const Target *t, int cur, int hold, bool canHold,
                   int qi, int depth, PlanMove *first) {
    first->hasPlace = false;
    first->holdFirst = false;
    if (targetComplete(occ, t)) return SCORE_DONE - depth;
    // Queue exhausted: the held piece can still be swapped in (the unknown
    // next piece goes to hold, -2, and cannot come back).
    if (cur < 0 && hold >= 0 && canHold) return planDfs(c, occ, t, hold, -2, false, qi, depth, first) - 1;
    if (cur < 0 || ++c->nodes > c->nodeCap) return SCORE_OPEN - targetRemaining(occ, t);
    int best = -1;
    if (targetWants(t, occ, cur)) {
        Bfs *b = malloc(sizeof(Bfs));
        if (b == NULL) return -1;
        bfsRun(occ, cur, (PState){ 0, (signed char)g_spawn[cur][0], (signed char)g_spawn[cur][1] }, b);
        int seenCells[64][4][2], nSeen = 0;
        for (int i = 0; i < b->n && best < SCORE_DONE - 64; i++) {
            if (!resting(occ, cur, b->states[i])) continue;
            int cells[4][2];
            stateCells(cur, b->states[i], cells);
            if (!placementMatches(t, occ, cur, cells)) continue;
            bool dup = false;
            for (int k = 0; k < nSeen && !dup; k++) dup = sameCellSet(seenCells[k], cells);
            if (dup) continue;
            if (nSeen < 64) memcpy(seenCells[nSeen++], cells, sizeof(cells));
            bool o2[PW][PH];
            Target t2;
            memcpy(o2, occ, sizeof(o2));
            t2 = *t;
            placeAndClear(o2, &t2, cells);
            PlanMove sub;
            int next = qi < c->qn ? c->queue[qi] : -1;
            int sc = planDfs(c, o2, &t2, next, hold, c->allowHold, qi + 1, depth + 1, &sub);
            if (sc > best) {
                best = sc;
                first->hasPlace = true;
                first->holdFirst = false;
                first->type = cur;
                memcpy(first->cells, cells, sizeof(cells));
            }
        }
        free(b);
    }
    if (canHold && best < SCORE_DONE - 64) {
        PlanMove sub;
        int sc = -1;
        if (hold == -1) {
            if (qi < c->qn) sc = planDfs(c, occ, t, c->queue[qi], cur, false, qi + 1, depth, &sub);
            else { sc = SCORE_OPEN - targetRemaining(occ, t) - 1; sub.hasPlace = false; }
        } else if (hold != cur && hold >= 0) {
            sc = planDfs(c, occ, t, hold, cur, false, qi, depth, &sub);
        }
        if (sc > best) {
            best = sc;
            *first = sub;
            first->holdFirst = true;
        }
    }
    return best;
}

// ---------------------------------------------------------------------------
// Plan state.
enum {
    PLAN_IDLE = 0,      // beam search only
    PLAN_STEP,          // executing a book step
    PLAN_PC,            // executing pcSolve's solution
    PLAN_FALLBACK,      // All-rounder until the board is clean again
};
// Programs (one per scripted playstyle).
enum { PROG_NONE = 0, PROG_TKI, PROG_PCO, PROG_SDPC, PROG_SDPC_SPIN, PROG_MS2, PROG_DPC };
#define MAX_CANDS 48
struct BotPlan {
    int strategy;
    int program;
    int stage;
    int mode;
    Target target;
    bool mirror;
    int chosen[4];
    int nChosen;
    char chosenName[96];
    PcSolution sol;
    int solIdx;
    int lastPieces;
    int cellsAfter;
    bool afterValid;        // cellsAfter was measured after the last placement
    bool theoryWasActive;
    bool garbage;           // garbage landed during this cycle (Opener Kid)
    int kidBranch;          // 0 undecided, 1 SDPC then DPC, 2 SDPC-Spin, 3 MS2 then DPC
    bool kidOpenerPc;       // the SDPC/MS2 part ended with a PC
    bool pcHunt;            // Perfectionist: PC hunting active
    bool wasEmpty;
    BotPlanStats stats;
    char state[64];
};
static BotPlan *getPlan(GameState *gs) {
    if (gs->botPlan == NULL) {
        gs->botPlan = calloc(1, sizeof(BotPlan));
        if (gs->botPlan == NULL) return NULL;
        gs->botPlan->lastPieces = -1;
        snprintf(gs->botPlan->state, sizeof(gs->botPlan->state), "-");
    }
    return gs->botPlan;
}
void botPlanFree(GameState *gs) {
    free(gs->botPlan);
    gs->botPlan = NULL;
}
BotPlanStats botPlanStats(GameState *gs) {
    BotPlanStats z;
    memset(&z, 0, sizeof(z));
    return gs->botPlan ? gs->botPlan->stats : z;
}
const char *botPlanStateName(GameState *gs) { return gs->botPlan ? gs->botPlan->state : ""; }
int botPlanPreviewCount(const BotWeights *w) {
    int la = w->lookahead;
    if (la >= 3) return la - 1 > 5 ? la - 1 : 5;
    return la - 1 > 0 ? la - 1 : 0;
}
static int peekType(GameState *gs, int i) {
    int t = peekBag(gs->bags, i);
    return t < MinoI || t > MinoZ ? MinoI : t;
}
int botPlanVisibleQueue(GameState *gs, int *queue, int max) {
    int n = botPlanPreviewCount(&gs->botWeights);
    if (n > max) n = max;
    for (int i = 0; i < n; i++) queue[i] = peekType(gs, i);
    // The last piece of the current bag is known by elimination once the
    // preview shows all the others.
    int left = 0;
    for (int i = 0; i < gs->bags->size; i++) left += gs->bags->bag1[i] != 0;
    if (left == n + 1 && n < max) { queue[n] = peekType(gs, n); n++; }
    return n;
}
static int countCells(const bool occ[PW][PH]) {
    int n = 0;
    for (int x = 0; x < PW; x++)
        for (int y = 0; y < PH; y++) n += occ[x][y];
    return n;
}
static int stackHeight(const bool occ[PW][PH]) {
    for (int y = 0; y < PH; y++)
        for (int x = 0; x < PW; x++)
            if (occ[x][y]) return PH - y;
    return 0;
}
static bool planAllowHold(GameState *gs) { return gs->botWeights.allowHold && gs->allowHold; }

// --- program tables ---------------------------------------------------------
// A candidate is "Block A+Block B" (concatenated placement lists); a leading
// '~' plays the mirror.
static const char *const TKI_STEP[] = {
    "TKI-3 flat top variation (J upside down on Z)", "TKI-3 fonzie variation (J horizontal on S and O)",
    "TKI-3 castle top variation (J vertical on O)", "TKI-3 unnamed variation (kazu)",
    "TKI-3 late-I variant (S left, J bottom left)", NULL };
// The standard builds keep I in hold for the PCO2 solution blocks; the
// alternates (I placed) continue through pcSolve.
static const char *const PCO_STEP1[] = {
    "PCO bag-1 standard (I held)", "PCO bag-1 standard mirror (I held)",
    "PCO bag-1 alt 1 ", "PCO bag-1 alt 2 ", "PCO bag-1 alt 3 ",
    "PCO bag-1 alternate build misc 1", "PCO bag-1 alternate build misc 2", "PCO bag-1 alternate build misc 4",
    "~PCO bag-1 alt 1 ", "~PCO bag-1 alt 2 ", "~PCO bag-1 alt 3 ",
    "~PCO bag-1 alternate build misc 1", "~PCO bag-1 alternate build misc 2", "~PCO bag-1 alternate build misc 4",
    NULL };
static const char *const SDPC_STEP1[] = { "SDPC bag-1 TSS build+SDPC bag-1 TSS", NULL };
static const char *const SDPC_STEP2[] = { "SDPC bag-2 TSD build+SDPC bag-2 TSD", NULL };
static const char *const SPIN_STEP1[] = { "SDPC-Spin First_bag d0 ", "SDPC-Spin First_bag d1 ", NULL };
static const char *const SPIN_STEP2[] = { "SDPC-Spin Second_bag d3 ", NULL };
static const char *const SPIN_STEP3[] = { "SDPC-Spin Third_bag d5 ", "SDPC-Spin Third_bag d6 ", "SDPC-Spin Third_bag d7 ", NULL };
static const char *const MS2_STEP1[] = { "MS2 bag-1 build", "MS2 bag-1 build (mirror)", NULL };
static const char *const MS2_STEP2[] = {
    "MS2 setup A d55 ", "MS2 setup B d60 ", "MS2 setup C d65 ", "MS2 setup D d70 ", "MS2 setup bonus1 d76 ",
    "~MS2 setup A d55 ", "~MS2 setup B d60 ", "~MS2 setup C d65 ", "~MS2 setup D d70 ", "~MS2 setup bonus1 d76 ", NULL };

// Resolves "A+B" into block indices (exact name, or prefix when it ends in a space).
static int resolveCandidate(const char *spec, int *blocks, bool *mirror) {
    *mirror = spec[0] == '~';
    if (*mirror) spec++;
    char buf[256];
    snprintf(buf, sizeof(buf), "%s", spec);
    int n = 0;
    for (char *tok = strtok(buf, "+"); tok != NULL && n < 4; tok = strtok(NULL, "+")) {
        size_t len = strlen(tok);
        int found = -1;
        for (int i = 0; i < openerBookCount() && found < 0; i++) {
            const OpenerBlock *b = openerBookBlock(i);
            if (tok[len - 1] == ' ' ? strncmp(b->name, tok, len) == 0 : strcmp(b->name, tok) == 0) found = i;
        }
        if (found < 0) return 0;
        blocks[n++] = found;
    }
    return n;
}
static void currentPieces(GameState *gs, int *cur, int *hold) {
    *cur = gs->mino ? (int)gs->mino->minoType : -1;
    *hold = gs->hold != NULL && gs->hold->hasMino ? (int)gs->hold->minoType : -1;
}
static int planScore(GameState *gs, const bool occ[PW][PH], const Target *t, PlanMove *mv, long cap) {
    PlanCtx c;
    memset(&c, 0, sizeof(c));
    c.qn = botPlanVisibleQueue(gs, c.queue, 16);
    c.allowHold = planAllowHold(gs);
    c.nodeCap = cap;
    int cur, hold;
    currentPieces(gs, &cur, &hold);
    return planDfs(&c, occ, t, cur, hold, c.allowHold, 0, 0, mv);
}
// Picks the best candidate for a step. Returns false when none can be built.
static bool chooseStep(GameState *gs, BotPlan *p, const bool occ[PW][PH], const char *const *cands,
                       const int *extra, int nExtra) {
    int bestScore = -1;
    Target bestT;
    int bestBlocks[4], bestNb = 0;
    bool bestMirror = false;
    char bestName[96] = "";
    int total = 0;
    while (cands != NULL && cands[total] != NULL) total++;
    for (int k = 0; k < total + nExtra; k++) {
        int blocks[4], nb;
        bool mirror = false;
        if (k < total) nb = resolveCandidate(cands[k], blocks, &mirror);
        else { blocks[0] = extra[k - total]; nb = 1; }
        if (nb == 0) continue;
        Target t;
        if (!buildTarget(occ, blocks, nb, mirror, &t)) continue;
        PlanMove mv;
        int sc = planScore(gs, occ, &t, &mv, 4000);
        if (getenv("BOTPLAN_DEBUG")) fprintf(stderr, "  cand %s%s score %d\n", mirror ? "~" : "", openerBookBlock(blocks[0])->name, sc);
        if (sc > bestScore) {
            bestScore = sc;
            bestT = t;
            memcpy(bestBlocks, blocks, sizeof(blocks));
            bestNb = nb;
            bestMirror = mirror;
            snprintf(bestName, sizeof(bestName), "%s%s", mirror ? "mirror " : "", openerBookBlock(blocks[0])->name);
        }
        if (bestScore >= SCORE_DONE - 64) break;   // completes inside the visible queue
    }
    if (bestScore < 0) return false;
    p->target = bestT;
    memcpy(p->chosen, bestBlocks, sizeof(bestBlocks));
    p->nChosen = bestNb;
    p->mirror = bestMirror;
    snprintf(p->chosenName, sizeof(p->chosenName), "%s", bestName);
    p->mode = PLAN_STEP;
    return true;
}
// Plays one piece of the active step. 1 placed, 0 step complete, -1 failed.
static int playStep(GameState *gs, BotPlan *p) {
    bool occ[PW][PH];
    readBoard(gs, occ);
    if (targetComplete(occ, &p->target)) return 0;
    if (!targetConsistent(occ, &p->target)) return -1;
    PlanMove mv;
    int sc = planScore(gs, occ, &p->target, &mv, 6000);
    if (sc < 0) return -1;
    if (mv.holdFirst) {
        hold(gs);
        if (gs->mino == NULL) return -1;
        if (!mv.hasPlace) {
            // nothing to place yet that the step wants: plan again with the new piece
            sc = planScore(gs, occ, &p->target, &mv, 6000);
            if (sc < 0 || mv.holdFirst || !mv.hasPlace) return -1;
        }
    }
    if (!mv.hasPlace || (int)gs->mino->minoType != mv.type) return -1;
    if (!botPlanPlaceCells(gs, mv.cells)) return -1;
    placeAndClear(occ, &p->target, mv.cells);
    p->stats.plannedPieces++;
    return 1;
}

// --- perfect clears through pcSolve ----------------------------------------
#define BOT_PC_NODE_BUDGET 120000
static bool pcWindow(const bool occ[PW][PH], uint16_t *rows, int *height, int maxH) {
    int cells = countCells(occ), h = stackHeight(occ);
    if (h > maxH) return false;
    for (int H = h < 1 ? 1 : h; H <= maxH; H++) {
        int empty = H * PW - cells;
        if (empty <= 0 || empty % 4 != 0) continue;
        for (int i = 0; i < H; i++) {
            rows[i] = 0;
            for (int x = 0; x < PW; x++) if (occ[x][PH - 1 - i]) rows[i] |= (uint16_t)(1u << x);
        }
        *height = H;
        return true;
    }
    return false;
}
// True when the piece in hand is the first of its bag.
static bool bagAligned(GameState *gs) {
    int left = 0;
    for (int i = 0; i < gs->bags->size; i++) left += gs->bags->bag1[i] != 0;
    int full = 7 + (gs->bags->lisaBag && gs->bags->bagsUsed >= 3 ? 1 : 0);
    return left == full - 1;
}
// A PC from the current board (an empty board too: a fresh 2-line PC).
static bool solvePc(GameState *gs, BotPlan *p, int maxH) {
    bool occ[PW][PH];
    readBoard(gs, occ);
    uint16_t rows[PH];
    int height = 0;
    if (!pcWindow(occ, rows, &height, maxH)) return false;
    int cur, hold;
    currentPieces(gs, &cur, &hold);
    int q[17];
    q[0] = cur;
    int n = 1 + botPlanVisibleQueue(gs, q + 1, 16);
    int need = (height * PW - countCells(occ)) / 4;
    if (need > n + (hold >= 0)) return false;
    // the queue after the piece in hand (pcsolver.h: `current` is not repeated)
    // Cap the search so one unlucky queue can't stall a frame (the bot runs on
    // the main thread in the browser); a truncated search just means "no PC now".
    pcSetNodeBudget(BOT_PC_NODE_BUDGET);
    if (!pcSolve(rows, height, cur, q + 1, n - 1, hold, planAllowHold(gs), need, &p->sol) || p->sol.count <= 0)
        return false;
    p->solIdx = 0;
    p->mode = PLAN_PC;
    return true;
}
// Plays the next move of the cached PC solution. 1 placed, 0 done, -1 failed.
static int playPc(GameState *gs, BotPlan *p) {
    if (p->solIdx >= p->sol.count) return 0;
    const PcMove *m = &p->sol.moves[p->solIdx];
    if (m->useHold) {
        hold(gs);
        if (gs->mino == NULL) return -1;
    }
    if ((int)gs->mino->minoType != m->type) return -1;
    int cells[4][2];
    botPlanCells(gs, m->type, m->rot, m->x, m->y, cells);
    for (int i = 0; i < 4; i++)
        if (cells[i][0] < 0 || cells[i][0] >= PW || cells[i][1] < 0 || cells[i][1] >= PH) return -1;
    if (!botPlanPlaceCells(gs, cells)) return -1;
    p->solIdx++;
    p->stats.plannedPieces++;
    return 1;
}

// --- the per-playstyle state machines --------------------------------------
static void setState(BotPlan *p, const char *fmt, const char *arg) {
    snprintf(p->state, sizeof(p->state), fmt, arg ? arg : "");
}
static bool boardIsEmpty(const bool occ[PW][PH]) { return countCells(occ) == 0; }
static void resetPlan(GameState *gs, BotPlan *p) {
    int strategy = gs->botWeights.strategy;
    BotPlanStats keep = p->stats;
    memset(p, 0, sizeof(*p));
    p->stats = keep;
    p->strategy = strategy;
    p->lastPieces = gs->piecesPlaced;
    p->wasEmpty = true;
    switch (strategy) {
        case BOT_STRATEGY_LST: p->program = PROG_TKI; break;
        case BOT_STRATEGY_PC: p->program = PROG_PCO; p->pcHunt = true; break;
        case BOT_STRATEGY_OPENER_KID: p->program = PROG_NONE; break;
        default: p->program = PROG_NONE; break;
    }
    p->mode = PLAN_IDLE;
    setState(p, "%s", "-");
}
// DPC candidates: every TSD block (its grid includes the build), the S/J
// setups mirrored for a leftover Z/L.
static int dpcCandidates(int *out, bool *mirror, int max) {
    int n = 0;
    for (int i = 0; i < openerBookCount() && n < max; i++) {
        const OpenerBlock *b = openerBookBlock(i);
        if (strcmp(b->family, "dpc") != 0 || b->unverified || b->gridRows == 0) continue;
        size_t len = strlen(b->name);
        if (len < 4 || strcmp(b->name + len - 4, " TSD") != 0) continue;
        out[n] = i; mirror[n] = false; n++;
        if (n < max && (strstr(b->name, "SZ") || strstr(b->name, "LJ"))) { out[n] = i; mirror[n] = true; n++; }
    }
    return n;
}
static bool chooseDpc(GameState *gs, BotPlan *p, const bool occ[PW][PH]) {
    int idx[MAX_CANDS];
    bool mir[MAX_CANDS];
    int n = dpcCandidates(idx, mir, MAX_CANDS);
    int bestScore = -1, bestK = -1;
    Target bestT;
    for (int k = 0; k < n; k++) {
        Target t;
        if (!buildTarget(occ, &idx[k], 1, mir[k], &t)) continue;
        PlanMove mv;
        int sc = planScore(gs, occ, &t, &mv, 3000);
        if (sc > bestScore) { bestScore = sc; bestK = k; bestT = t; }
        if (bestScore >= SCORE_DONE - 64) break;
    }
    if (bestK < 0) return false;
    p->target = bestT;
    p->chosen[0] = idx[bestK];
    p->nChosen = 1;
    p->mirror = mir[bestK];
    snprintf(p->chosenName, sizeof(p->chosenName), "%s%s", mir[bestK] ? "mirror " : "", openerBookBlock(idx[bestK])->name);
    p->mode = PLAN_STEP;
    return true;
}
// PCO bag 2: the solution keyed by the first four bag-2 pieces.
static bool choosePco2(GameState *gs, BotPlan *p, const bool occ[PW][PH]) {
    int cur, hold;
    currentPieces(gs, &cur, &hold);
    int q[16];
    int n = botPlanVisibleQueue(gs, q, 16);
    if (cur < 0 || n < 3) return false;
    char key[5] = { openerPieceLetter(cur), openerPieceLetter(q[0]), openerPieceLetter(q[1]), openerPieceLetter(q[2]), 0 };
    const char *prefix = strstr(p->chosenName, "mirror") ? "PCO2 MIR " : "PCO2 STD ";
    int extra[8], ne = 0;
    for (int i = 0; i < openerBookCount() && ne < 8; i++) {
        const OpenerBlock *b = openerBookBlock(i);
        if (strncmp(b->name, prefix, 9) == 0 && strcmp(b->bag2order, key) == 0 && !b->unverified) extra[ne++] = i;
    }
    return chooseStep(gs, p, occ, NULL, extra, ne);
}
// Starts the step `stage` of the current program. False = the program ends here.
static bool enterStage(GameState *gs, BotPlan *p, const bool occ[PW][PH]) {
    const char *const *cands = NULL;
    if (p->stage == 0 && p->program != PROG_DPC) p->stats.openersStarted++;
    switch (p->program) {
        case PROG_TKI: cands = p->stage == 0 ? TKI_STEP : NULL; break;
        case PROG_PCO:
            if (p->stage == 0) cands = PCO_STEP1;
            else if (p->stage == 1) {
                if (strstr(p->chosenName, "PCO bag-1 standard") != NULL && choosePco2(gs, p, occ)) return true;
                return solvePc(gs, p, 6);
            }
            break;
        case PROG_SDPC:
            if (p->stage == 0) cands = SDPC_STEP1;
            else if (p->stage == 1) cands = SDPC_STEP2;
            else if (p->stage == 2) return solvePc(gs, p, 6);
            break;
        case PROG_SDPC_SPIN:
            if (p->stage == 0) cands = SPIN_STEP1;
            else if (p->stage == 1) cands = SPIN_STEP2;
            else if (p->stage == 2) cands = SPIN_STEP3;
            break;
        case PROG_MS2:
            if (p->stage == 0) cands = MS2_STEP1;
            else if (p->stage == 1) {
                // the mirror build continues with the mirrored setups
                bool mir = strstr(p->chosenName, "mirror") != NULL;
                const char *only[6];
                int k = 0;
                for (int i = 0; MS2_STEP2[i] != NULL; i++)
                    if ((MS2_STEP2[i][0] == '~') == mir && k < 5) only[k++] = MS2_STEP2[i];
                only[k] = NULL;
                return chooseStep(gs, p, occ, only, NULL, 0);
            } else if (p->stage == 2) return solvePc(gs, p, 6);
            break;
        case PROG_DPC:
            if (p->stage == 0) return chooseDpc(gs, p, occ);
            if (p->stage == 1) return solvePc(gs, p, 6);
            break;
        default: break;
    }
    if (cands == NULL) return false;
    return chooseStep(gs, p, occ, cands, NULL, 0);
}
static const char *programName(int prog) {
    switch (prog) {
        case PROG_TKI: return "TKI";
        case PROG_PCO: return "PCO";
        case PROG_SDPC: return "SDPC";
        case PROG_SDPC_SPIN: return "SDPC-Spin";
        case PROG_MS2: return "MS2";
        case PROG_DPC: return "DPC";
        default: return "-";
    }
}
static int programStages(int prog) {
    switch (prog) {
        case PROG_TKI: return 1;
        case PROG_PCO: return 2;
        case PROG_SDPC: return 3;
        case PROG_SDPC_SPIN: return 3;
        case PROG_MS2: return 3;
        case PROG_DPC: return 2;
        default: return 0;
    }
}
// What follows when a program has run all its stages (or gave up).
static void programFinished(GameState *gs, BotPlan *p, bool completed, bool pc) {
    (void)gs;
    int prog = p->program;
    if (completed && prog == PROG_DPC) p->stats.dpcDone++;
    else if (completed && prog != PROG_NONE) p->stats.openersDone++;
    p->program = PROG_NONE;
    p->stage = 0;
    p->mode = PLAN_IDLE;
    if (p->strategy == BOT_STRATEGY_OPENER_KID) {
        if (!completed || p->garbage) { p->mode = PLAN_FALLBACK; return; }
        if (prog == PROG_SDPC || prog == PROG_MS2) {
            p->kidOpenerPc = pc;
            if (pc) { p->program = PROG_DPC; return; }
            p->mode = PLAN_FALLBACK;
        } else if (prog == PROG_DPC) {
            if (pc && p->kidOpenerPc) { p->stats.restarts++; p->kidBranch = 0; p->kidOpenerPc = false; }
            else p->mode = PLAN_FALLBACK;
        } else {
            p->mode = PLAN_FALLBACK;
        }
    }
}
// Opener Kid, on an empty board: SDPC if bag 1 allows it (coin flip SDPC+DPC
// or SDPC-Spin), else MS2.
static void kidDecide(GameState *gs, BotPlan *p, const bool occ[PW][PH]) {
    int blocks[4];
    bool mirror;
    int nb = resolveCandidate(SDPC_STEP1[0], blocks, &mirror);
    bool sdpc = false;
    Target t;
    if (nb > 0 && buildTarget(occ, blocks, nb, false, &t)) {
        PlanMove mv;
        sdpc = planScore(gs, occ, &t, &mv, 4000) >= 0;
    }
    if (sdpc) {
        bool spin = (rand() & 1) != 0;   // the game's rand(): seeded per game, so the harness stays reproducible
        bool spinData = openerBookFind("SDPC-Spin First_bag", 0) >= 0;
        p->kidBranch = spin && spinData ? 2 : 1;
        p->program = p->kidBranch == 2 ? PROG_SDPC_SPIN : PROG_SDPC;
    } else {
        p->kidBranch = 3;
        p->program = openerBookFind("MS2 bag-1 build", 0) >= 0 ? PROG_MS2 : PROG_NONE;
        if (p->program == PROG_NONE) p->mode = PLAN_FALLBACK;
    }
    p->stage = 0;
}
static void updateStateText(BotPlan *p) {
    char buf[64];
    if (p->mode == PLAN_FALLBACK) { snprintf(p->state, sizeof(p->state), "fallback (all-rounder)%s", p->garbage ? ", garbage" : ""); return; }
    if (p->program != PROG_NONE) {
        snprintf(buf, sizeof(buf), "%s %d/%d%s", programName(p->program), p->stage + 1, programStages(p->program),
                 p->mode == PLAN_PC ? " pc-solve" : "");
        snprintf(p->state, sizeof(p->state), "%s", buf);
        return;
    }
    if (p->strategy == BOT_STRATEGY_PC) { snprintf(p->state, sizeof(p->state), p->mode == PLAN_PC ? "pc hunt: solving" : "pc hunt"); return; }
    if (p->strategy == BOT_STRATEGY_LST) { snprintf(p->state, sizeof(p->state), "LST stacking"); return; }
    snprintf(p->state, sizeof(p->state), "-");
}
bool botPlanAbilitiesAllowed(GameState *gs) {
    BotPlan *p = gs->botPlan;
    return p == NULL || (p->mode != PLAN_STEP && p->mode != PLAN_PC && p->program == PROG_NONE);
}
static bool scripted(int strategy) {
    return strategy == BOT_STRATEGY_LST || strategy == BOT_STRATEGY_PC || strategy == BOT_STRATEGY_OPENER_KID;
}
// A step (book or solver) has placed its last piece: count a PC, move to the
// program's next stage or finish it. True when a new stage was entered.
static bool stepDone(GameState *gs, BotPlan *p, const bool occ[PW][PH]) {
    p->mode = PLAN_IDLE;
    if (boardIsEmpty(occ)) p->stats.pcSolved++;   // a book step or a solver PC
    if (p->program == PROG_NONE) return false;
    p->stage++;
    if (p->stage >= programStages(p->program)) {
        programFinished(gs, p, true, boardIsEmpty(occ));
        if (p->program == PROG_NONE) return false;
    }
    if (!enterStage(gs, p, occ)) { p->stats.fallbacks++; programFinished(gs, p, false, false); return false; }
    return true;
}
bool botPlanTick(GameState *gs) {
    if (gs->mino == NULL || gs->dead || !scripted(gs->botWeights.strategy)) return false;
    if (gs->zoneActive) return false;   // W-300: the plain search plays Zen's raised floor
    BotPlan *p = getPlan(gs);
    if (p == NULL) return false;
    openerBookLoad();
    initGeometry(gs);
    if (p->lastPieces < 0 || gs->piecesPlaced < p->lastPieces || p->strategy != gs->botWeights.strategy ||
        (gs->piecesPlaced == 0 && p->lastPieces != 0))
        resetPlan(gs, p);
    p->lastPieces = gs->piecesPlaced;
    bool occ[PW][PH];
    readBoard(gs, occ);
    // Garbage (or a board change the plan did not make) ends a book step.
    int cells = countCells(occ);
    if (p->afterValid && cells > p->cellsAfter && !p->theoryWasActive && !gs->theoryFxActive) {
        p->garbage = true;
        if (p->mode == PLAN_STEP || p->mode == PLAN_PC || p->program != PROG_NONE) {
            p->stats.fallbacks++;
            p->program = PROG_NONE;
            p->mode = p->strategy == BOT_STRATEGY_OPENER_KID ? PLAN_FALLBACK : PLAN_IDLE;
        }
    }
    p->afterValid = false;
    p->theoryWasActive = gs->theoryFxActive;
    if (gs->theoryFxActive) { updateStateText(p); return false; }   // Jiawei's opening pieces still falling
    bool empty = boardIsEmpty(occ);
    // Opener Kid: a clean board starts a new cycle.
    // The books start from a bag's first piece: on a clean board in mid-bag the
    // kid takes 2-line PCs (5 pieces each, so the bag offset moves on) until
    // the queue lines up with a bag again.
    if (p->strategy == BOT_STRATEGY_OPENER_KID && empty && p->program == PROG_NONE &&
        (p->mode == PLAN_IDLE || p->mode == PLAN_FALLBACK)) {
        p->garbage = false;
        p->mode = PLAN_IDLE;
        if (bagAligned(gs)) kidDecide(gs, p, occ);
        else solvePc(gs, p, 2);
    }
    // Opener Kid starting on a dirty board (Jiawei's "Forget the theory"):
    // hunt a PC (like the Perfectionist) while the stack stays low.
    if (p->strategy == BOT_STRATEGY_OPENER_KID && !empty && p->program == PROG_NONE && p->mode == PLAN_IDLE &&
        !p->garbage && stackHeight(occ) <= 6)
        solvePc(gs, p, 6);
    // Perfectionist: hunt PCs whenever the board is clean or low.
    if (p->strategy == BOT_STRATEGY_PC && p->program == PROG_NONE && p->mode == PLAN_IDLE &&
        !empty && stackHeight(occ) <= 6)
        solvePc(gs, p, 6);
    if (p->program != PROG_NONE && p->mode == PLAN_IDLE) {
        if (!enterStage(gs, p, occ)) {
            p->stats.fallbacks++;
            programFinished(gs, p, false, false);
        }
    }
    int r = 0;
    for (int guard = 0; guard < 3; guard++) {
        if (p->mode == PLAN_STEP) r = playStep(gs, p);
        else if (p->mode == PLAN_PC) r = playPc(gs, p);
        else break;
        if (r == 1) break;
        p->mode = PLAN_IDLE;
        if (r == 0) {
            readBoard(gs, occ);
            if (stepDone(gs, p, occ)) continue;
            break;
        }
        // r == -1: the queue or the board ruled the step out
        p->stats.fallbacks++;
        if (p->program != PROG_NONE) programFinished(gs, p, false, false);
        break;
    }
    if (r == 1) {
        readBoard(gs, occ);
        p->cellsAfter = countCells(occ);
        p->afterValid = true;
        p->lastPieces = gs->piecesPlaced;
    }
    updateStateText(p);
    return r == 1;
}
void botPlanAfterTick(GameState *gs) {
    BotPlan *p = gs->botPlan;
    if (p == NULL) return;
    bool occ[PW][PH];
    readBoard(gs, occ);
    p->cellsAfter = countCells(occ);
    p->afterValid = true;
    p->lastPieces = gs->piecesPlaced;
    // Book the step that just placed its last piece now, before any garbage
    // that lands next can make it look abandoned.
    if ((p->mode == PLAN_STEP && targetComplete(occ, &p->target)) ||
        (p->mode == PLAN_PC && p->solIdx >= p->sol.count)) {
        stepDone(gs, p, occ);
        readBoard(gs, occ);
        p->cellsAfter = countCells(occ);
        updateStateText(p);
    }
    // a PC made by the beam search also restarts the Opener Kid's cycle
    if (p->cellsAfter == 0 && p->strategy == BOT_STRATEGY_OPENER_KID && p->mode == PLAN_FALLBACK) p->mode = PLAN_IDLE;
}

// --- replay check (tests) ---------------------------------------------------
int botPlanReplayBlocks(GameState *gs, const int *blocks, int count, bool mirror) {
    initGeometry(gs);
    bool occ[PW][PH];
    memset(occ, 0, sizeof(occ));
    int lines = 0;
    for (int k = 0; k < count; k++) {
        const OpenerBlock *b = openerBookBlock(blocks[k]);
        if (b == NULL || b->nPlace == 0) return -1;
        for (int i = 0; i < b->nPlace; i++) {
            int fc[4][2], cells[4][2];
            openerPlacementCells(&b->place[i], fc);
            int type = b->place[i].type;
            if (mirror) type = openerPieceType(openerMirrorLetter(openerPieceLetter(type)));
            for (int c = 0; c < 4; c++) {
                cells[c][0] = mirror ? PW - 1 - fc[c][0] : fc[c][0];
                cells[c][1] = PH - 1 - fc[c][1];
                if (cells[c][0] < 0 || cells[c][0] >= PW || cells[c][1] < 0 || cells[c][1] >= PH) return -1;
            }
            int moves[PLAN_MAX_PATH], n;
            if (!botPlanFindPath(gs, occ, type, 0, g_spawn[type][0], g_spawn[type][1], cells, moves, &n)) return -1;
            lines += placeAndClear(occ, NULL, cells);
        }
    }
    return lines;
}
