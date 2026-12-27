#include "model/pcsolver.h"
#include "model/minos.h"
#include "model/rotation.h"
#include "view/block.h"
#include "shared/definitions.h"
#include <stdlib.h>
#include <string.h>

/* Perfect-clear solver (W-170). See pcsolver.h for the API and conventions.
 *
 * Layout of this file:
 *   1. piece shapes + rotation displacements, derived from the game's own
 *      spawn/rotate functions (so they cannot drift from the real minos)
 *   2. placement generation: an exact reachability search over (x, y, rot)
 *      from the game's spawn cell, using the game's moves and kick tables
 *   3. line-clear model identical to clearLines()
 *   4. pruning (cell/row counts, hold availability, closed regions)
 *   5. DFS with a failed-state memo, iterated over the exact piece count k
 */

#define PW 10
#define PH 24
#define FULL_ROW 0x3FFu
#define MAX_PLACES 128
#define MAX_QUEUE 32
#define MEMO_BITS 17
#define MEMO_SIZE (1u << MEMO_BITS)
#define PCACHE_BITS 13
#define PCACHE_SIZE (1u << PCACHE_BITS)
#define PCACHE_MAXP 56

typedef struct { uint16_t r[PH]; } B24; /* r[y] bit x = cell (x, y) occupied, y 0 = top */

/* ---------------------------------------------------------------- shapes */

static Block g_scratch[PW * PH];
static Board g_scratchBoard;
static bool g_ready;
static int g_cells[7][4][4][2];          /* [type][rot][block] = {dx, dy} from the anchor */
static int g_rotD[7][3][4][2];           /* [type][0 cw / 1 ccw / 2 180][from rot] anchor displacement of the basic rotation */
static int g_spawn[7][2];
static int g_minDy[7][4], g_maxDy[7][4];
static uint16_t g_emptyLegal[7][4][PH];  /* legal anchor-x masks on an empty field */
static uint16_t g_emptyReach[7][4][PH];  /* states reachable from spawn on an empty field */
/* I/S/Z rot 2 (3) cover the same cells as rot 0 (1) shifted by (tx, ty) */
static int g_eqTx[7][4], g_eqTy[7][4];
static bool g_eq[7][4];

static Mino *spawnByType(int t, Board *b) {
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
static void rotByType(Mino *m, bool clockwise) {
    switch (m->minoType) {
        case MinoJ: clockwise ? rotateRightMinoJ(m) : rotateLeftMinoJ(m); break;
        case MinoL: clockwise ? rotateRightMinoL(m) : rotateLeftMinoL(m); break;
        case MinoT: clockwise ? rotateRightMinoT(m) : rotateLeftMinoT(m); break;
        case MinoS: clockwise ? rotateRightMinoS(m) : rotateLeftMinoS(m); break;
        case MinoZ: clockwise ? rotateRightMinoZ(m) : rotateLeftMinoZ(m); break;
        case MinoI: clockwise ? rotateRightMinoI(m) : rotateLeftMinoI(m); break;
        default: break; /* the game never rotates the O */
    }
}
/* a fresh mino of type t turned (with the real basic rotations) into rotation `rot` */
static Mino *minoAtRot(int t, int rot) {
    Mino *m = spawnByType(t, &g_scratchBoard);
    for (int i = 0; i < rot; i++) { rotByType(m, true); m->rotation = (Rotation)(i + 1); }
    return m;
}
static void recordCells(int t, int rot, const Mino *m) {
    const Block *bl[4] = { m->anchor, m->block1, m->block2, m->block3 };
    for (int i = 0; i < 4; i++) {
        g_cells[t][rot][i][0] = bl[i]->x - m->anchor->x;
        g_cells[t][rot][i][1] = bl[i]->y - m->anchor->y;
    }
}

static void closure(int t, int rots, uint16_t legal[4][PH], uint16_t reach[4][PH], uint16_t done[4][PH], int yStart);

static uint16_t legalMask(const B24 *b, int t, int rot, int y) {
    uint16_t res = FULL_ROW;
    for (int i = 0; i < 4; i++) {
        int yy = y + g_cells[t][rot][i][1], dx = g_cells[t][rot][i][0];
        if (yy < 0 || yy >= PH) return 0;
        uint16_t e = (uint16_t)(~b->r[yy] & FULL_ROW);
        res &= dx >= 0 ? (uint16_t)(e >> dx) : (uint16_t)((e << -dx) & FULL_ROW);
    }
    return res;
}

static void initShapes(void) {
    if (g_ready) return;
    for (int i = 0; i < PW * PH; i++) { g_scratch[i].x = i % PW; g_scratch[i].y = i / PW; }
    g_scratchBoard.xBlocks = PW;
    g_scratchBoard.yBlocks = PH;
    g_scratchBoard.blocks = g_scratch;
    for (int t = 0; t < 7; t++) {
        for (int r = 0; r < 4; r++) {
            Mino *m = minoAtRot(t, r);
            if (r == 0) { g_spawn[t][0] = m->anchor->x; g_spawn[t][1] = m->anchor->y; }
            recordCells(t, r, m);
            freeMino(m);
            if (t == MinoO) continue;
            for (int op = 0; op < 3; op++) {
                Mino *m2 = minoAtRot(t, r);
                int px = m2->anchor->x, py = m2->anchor->y;
                if (op == 0) rotByType(m2, true);
                else if (op == 1) rotByType(m2, false);
                else { /* 180: two basic clockwise turns, as rotate180() does */
                    rotByType(m2, true);
                    m2->rotation = (Rotation)((r + 1) & 3);
                    rotByType(m2, true);
                }
                g_rotD[t][op][r][0] = m2->anchor->x - px;
                g_rotD[t][op][r][1] = m2->anchor->y - py;
                freeMino(m2);
            }
        }
        for (int r = 0; r < 4; r++) {
            int mn = 0, mx = 0;
            for (int i = 0; i < 4; i++) {
                int d = g_cells[t][r][i][1];
                if (d < mn) mn = d;
                if (d > mx) mx = d;
            }
            g_minDy[t][r] = mn;
            g_maxDy[t][r] = mx;
        }
        /* rot r and r-2 identical up to translation (I, S, Z): dedupe lock positions */
        for (int r = 2; r < 4 && t != MinoO; r++) {
            int ax = 99, ay = 99, bx = 99, by = 99;
            for (int i = 0; i < 4; i++) {
                if (g_cells[t][r][i][0] < ax) ax = g_cells[t][r][i][0];
                if (g_cells[t][r][i][1] < ay) ay = g_cells[t][r][i][1];
                if (g_cells[t][r - 2][i][0] < bx) bx = g_cells[t][r - 2][i][0];
                if (g_cells[t][r - 2][i][1] < by) by = g_cells[t][r - 2][i][1];
            }
            int tx = bx - ax, ty = by - ay, same = 0;
            for (int i = 0; i < 4; i++) {
                bool hit = false;
                for (int j = 0; j < 4; j++)
                    if (g_cells[t][r][i][0] + tx == g_cells[t][r - 2][j][0] &&
                        g_cells[t][r][i][1] + ty == g_cells[t][r - 2][j][1]) hit = true;
                same += hit;
            }
            g_eq[t][r] = same == 4;
            g_eqTx[t][r] = tx;
            g_eqTy[t][r] = ty;
        }
    }
    B24 empty;
    memset(&empty, 0, sizeof empty);
    for (int t = 0; t < 7; t++)
        for (int r = 0; r < 4; r++)
            for (int y = 0; y < PH; y++) g_emptyLegal[t][r][y] = legalMask(&empty, t, r, y);
    g_ready = true; /* closure() below only needs the tables above */
    for (int t = 0; t < 7; t++) {
        uint16_t done[4][PH];
        memset(done, 0, sizeof done);
        g_emptyReach[t][0][g_spawn[t][1]] = (uint16_t)(1u << g_spawn[t][0]);
        closure(t, t == MinoO ? 1 : 4, g_emptyLegal[t], g_emptyReach[t], done, 0);
    }
}

/* ------------------------------------------------------------ placements */

typedef struct { int8_t rot, ax, ay; } Place;

static int topRow(const B24 *b) {
    for (int y = 0; y < PH; y++) if (b->r[y]) return y;
    return PH;
}

static inline uint16_t shiftUp(uint16_t m, int d) { /* x -> x + d */
    return d >= 0 ? (uint16_t)(m << d) : (uint16_t)(m >> -d);
}
static inline uint16_t shiftBack(uint16_t m, int d) { /* bit x = m bit (x + d) */
    return d >= 0 ? (uint16_t)(m >> d) : (uint16_t)((m << -d) & FULL_ROW);
}

/* Exact reachability from the game's spawn: the state set (x, y, rot) is closed
 * under move left, move right, soft drop one row, and 90 CW / 90 CCW / 180
 * rotations with the game's kick tables (first legal kick wins, as in
 * tryRotateSRS / rotate180). Row masks make each transition one shift-and-mask.
 * A lock position is a reachable state whose soft drop is blocked.
 *
 * `reach` / `done` are in-out: states already in `reach` count as reachable and
 * rows below yStart are not swept; `done` marks states whose rotations were
 * already expanded. */
static void closure(int t, int rots, uint16_t legal[4][PH], uint16_t reach[4][PH], uint16_t done[4][PH], int yStart) {
    bool changed;
    do {
        changed = false;
        for (int y = yStart; y < PH; y++) {
            for (int r = 0; r < rots; r++) {
                uint16_t m = reach[r][y];
                if (!m) continue;
                uint16_t lg = legal[r][y];
                for (;;) {
                    uint16_t n = (uint16_t)((m | (m << 1) | (m >> 1)) & lg);
                    if (n == m) break;
                    m = n;
                }
                if (m != reach[r][y]) { reach[r][y] = m; changed = true; }
                if (y + 1 < PH) {
                    uint16_t d = m & legal[r][y + 1];
                    if (d & ~reach[r][y + 1]) { reach[r][y + 1] |= d; changed = true; }
                }
                uint16_t nw = m & ~done[r][y];
                if (!nw || t == MinoO) continue;
                done[r][y] |= nw;
                for (int op = 0; op < 3; op++) {
                    int to = op == 0 ? ((r + 1) & 3) : op == 1 ? ((r + 3) & 3) : ((r + 2) & 3);
                    const int (*k)[2] = op == 2 ? (t == MinoI ? KICKS_180_I : KICKS_180_JLSTZ)[r]
                                                : (t == MinoI ? KICKS_I : KICKS_JLSTZ)[r][to];
                    uint16_t rem = nw;
                    for (int i = 0; i < 5 && rem; i++) {
                        int dx = g_rotD[t][op][r][0] + k[i][0];
                        int ny = y + g_rotD[t][op][r][1] - k[i][1];
                        if (ny < 0 || ny >= PH) continue;
                        uint16_t ok = (uint16_t)(shiftBack(legal[to][ny], dx) & rem);
                        if (!ok) continue;
                        uint16_t tg = shiftUp(ok, dx);
                        if (tg & ~reach[to][ny]) { reach[to][ny] |= tg; changed = true; }
                        rem &= (uint16_t)~ok; /* these states took this kick */
                    }
                }
            }
        }
    } while (changed);
}

/* Free-air margin: a state whose cells (and every kick target within 4 rows)
 * lie above the topmost block behaves exactly like on an empty field, so the
 * empty-field closure is used there instead of re-deriving it for every board. */
#ifndef AIR_MARGIN
#define AIR_MARGIN 8
#endif

static int enumeratePlaces(const B24 *b, int t, Place *out, int max) {
    uint16_t legal[4][PH];
    uint16_t reach[4][PH], done[4][PH];
    int rots = (t == MinoO) ? 1 : 4;
    int top = topRow(b);
    for (int r = 0; r < rots; r++)
        for (int y = 0; y < PH; y++)
            legal[r][y] = (y + g_maxDy[t][r] < top) ? g_emptyLegal[t][r][y] : legalMask(b, t, r, y);
    memset(reach, 0, sizeof reach);
    memset(done, 0, sizeof done);
    int sx = g_spawn[t][0], sy = g_spawn[t][1];
    if (!((legal[0][sy] >> sx) & 1)) return 0;
    int yStart = PH; /* sweep from the lowest 'last seeded row' of any rotation */
    for (int r = 0; r < rots; r++) {
        int last = -1;
        for (int y = 0; y + g_maxDy[t][r] + AIR_MARGIN < top && y < PH; y++) {
            reach[r][y] = g_emptyReach[t][r][y];
            done[r][y] = g_emptyReach[t][r][y];
            last = y;
        }
        if (last + 1 < yStart) yStart = last + 1;
    }
    reach[0][sy] |= (uint16_t)(1u << sx);
    if (yStart > 0) yStart--;
    if (yStart > sy) yStart = sy;
    closure(t, rots, legal, reach, done, yStart);
    int n = 0;
    for (int r = 0; r < rots; r++) {
        for (int y = 0; y < PH; y++) {
            uint16_t lk = reach[r][y];
            if (y + 1 < PH) lk &= (uint16_t)~legal[r][y + 1];
            while (lk) {
                int x = __builtin_ctz(lk);
                lk &= (uint16_t)(lk - 1);
                if (r >= 2 && g_eq[t][r]) { /* same cells as an equally reachable rot r-2 state */
                    int ex = x - g_eqTx[t][r], ey = y - g_eqTy[t][r];
                    if (ex >= 0 && ex < PW && ey >= 0 && ey < PH && ((reach[r - 2][ey] >> ex) & 1)) continue;
                }
                if (n < max) out[n++] = (Place){ (int8_t)r, (int8_t)x, (int8_t)y };
            }
        }
    }
    return n;
}

/* Place cache: the DFS reaches the same board with the same piece at different
 * queue positions. Unfiltered lists only; entries with too many places are not cached. */
typedef struct { uint64_t key; uint32_t gen; uint8_t n; uint16_t p[PCACHE_MAXP]; } PCacheEntry;
static PCacheEntry g_pcache[PCACHE_SIZE];
static uint32_t g_pcacheGen = 1;

static uint64_t boardHash(const B24 *b) {
    uint64_t h = 1469598103934665603ull;
    for (int y = 0; y < PH; y++) { h ^= b->r[y]; h *= 1099511628211ull; }
    return h;
}
static int cachedPlaces(const B24 *b, uint64_t bh, int t, Place *out) {
    uint64_t key = (bh ^ ((uint64_t)(t + 1) * 0x9E3779B97F4A7C15ull)) | 1;
    size_t i = (size_t)((key >> 3) & (PCACHE_SIZE - 1));
    for (int probe = 0; probe < 4; probe++) {
        PCacheEntry *e = &g_pcache[(i + probe) & (PCACHE_SIZE - 1)];
        if (e->gen != g_pcacheGen) break;
        if (e->key == key) {
            for (int k = 0; k < e->n; k++)
                out[k] = (Place){ (int8_t)(e->p[k] & 3), (int8_t)((e->p[k] >> 2) & 15), (int8_t)(e->p[k] >> 6) };
            return e->n;
        }
    }
    int n = enumeratePlaces(b, t, out, MAX_PLACES);
    if (n <= PCACHE_MAXP) {
        for (int probe = 0; probe < 4; probe++) {
            PCacheEntry *e = &g_pcache[(i + probe) & (PCACHE_SIZE - 1)];
            if (e->gen != g_pcacheGen || probe == 3) {
                e->gen = g_pcacheGen;
                e->key = key;
                e->n = (uint8_t)n;
                for (int k = 0; k < n; k++)
                    e->p[k] = (uint16_t)(out[k].rot | (out[k].ax << 2) | (out[k].ay << 6));
                break;
            }
        }
    }
    return n;
}

/* ------------------------------------------------------------ line clears */

/* Lock a piece and clear full rows exactly like clearLines()/clearLine():
 * rows BUFFER_ROWS..PH-1 only, scanned top to bottom, every cleared row pulls
 * the rows above it down one. Returns the number of lines cleared. */
static int applyPlace(B24 *b, int t, const Place *p) {
    for (int i = 0; i < 4; i++)
        b->r[p->ay + g_cells[t][p->rot][i][1]] |= (uint16_t)(1u << (p->ax + g_cells[t][p->rot][i][0]));
    int lines = 0;
    for (int r = BUFFER_ROWS; r < PH; r++) {
        if (b->r[r] == FULL_ROW) {
            lines++;
            for (int rr = r; rr > 0; rr--) b->r[rr] = b->r[rr - 1];
            b->r[0] = 0;
        }
    }
    return lines;
}
static int popcountBoard(const B24 *b) {
    int occ = 0;
    for (int y = 0; y < PH; y++) occ += __builtin_popcount(b->r[y]);
    return occ;
}

/* ---------------------------------------------------------------- pruning */

static unsigned g_prune = PC_PRUNE_DEFAULT;
static bool g_truncated;
static long g_lastNodes;
static long g_budget = PC_NODE_BUDGET;

/* Closed-region rule: every piece fills 4 cells of one 4-connected area of
 * empty cells, so an area that is closed off from the open space above the
 * stack must have a size divisible by 4. This is the standard PC pruning and a
 * heuristic, not a theorem: a line clear above a buried area can still open it
 * later, and such solutions are lost. dfs() therefore applies it only while at
 * least PC_REGION_MIN_PIECES pieces remain (the last few pieces are searched
 * exhaustively, which is cheap), and PC_PRUNE_REGIONS left out is exhaustive. */
#define PC_REGION_MIN_PIECES 5
static bool regionsOk(const B24 *b, int top) {
    int row0 = top > 0 ? top - 1 : 0; /* rows above row0 are empty; row0 is open when top > 0 */
    uint8_t seen[PH][PW];
    int stack[PH * PW];
    memset(seen, 0, sizeof seen);
    for (int y = row0; y < PH; y++) {
        for (int x = 0; x < PW; x++) {
            if (((b->r[y] >> x) & 1) || seen[y][x]) continue;
            int sp = 0, cnt = 0, open = 0;
            stack[sp++] = y * PW + x;
            seen[y][x] = 1;
            while (sp > 0) {
                int c = stack[--sp];
                int cx = c % PW, cy = c / PW;
                cnt++;
                if (cy == row0 && top > 0) open = 1;
                static const int ddx[4] = { -1, 1, 0, 0 };
                static const int ddy[4] = { 0, 0, -1, 1 };
                for (int d = 0; d < 4; d++) {
                    int nx = cx + ddx[d], ny = cy + ddy[d];
                    if (nx < 0 || nx >= PW || ny < row0 || ny >= PH) continue;
                    if (((b->r[ny] >> nx) & 1) || seen[ny][nx]) continue;
                    seen[ny][nx] = 1;
                    stack[sp++] = ny * PW + nx;
                }
            }
            if (!open && cnt % 4) return false;
        }
    }
    return true;
}

/* ------------------------------------------------------------- the search */

typedef struct { uint64_t key; uint32_t gen; } MemoEntry;
static MemoEntry g_memo[MEMO_SIZE];
static uint32_t g_memoGen = 1;

static uint64_t hashState(uint64_t bh, int qi, int hold, int canHold, int cur, int depth) {
    uint64_t h = bh;
    h ^= (uint64_t)(unsigned)(qi | ((hold + 1) << 6) | (canHold << 9) | (cur << 10) | (depth << 14));
    h *= 0x9E3779B97F4A7C15ull;
    h ^= h >> 29;
    return h | 1;
}
static bool memoSeen(uint64_t k) {
    size_t i = (size_t)((k >> 7) & (MEMO_SIZE - 1));
    for (int p = 0; p < 16; p++) {
        const MemoEntry *e = &g_memo[(i + p) & (MEMO_SIZE - 1)];
        if (e->gen != g_memoGen) return false;
        if (e->key == k) return true;
    }
    return false;
}
static void memoAdd(uint64_t k) {
    size_t i = (size_t)((k >> 7) & (MEMO_SIZE - 1));
    for (int p = 0; p < 16; p++) {
        MemoEntry *e = &g_memo[(i + p) & (MEMO_SIZE - 1)];
        if (e->gen != g_memoGen || e->key == k) { e->gen = g_memoGen; e->key = k; return; }
    }
    g_memo[i].gen = g_memoGen; /* bucket full: evict, only costs a re-search */
    g_memo[i].key = k;
}

typedef struct {
    const int *queue;
    int qn;
    int k;            /* exact number of pieces to place */
    PcMove path[17];
    int lines[17];
    bool pendingHold[17];
    int sufI[MAX_QUEUE + 1], sufLJT[MAX_QUEUE + 1]; /* counts in queue[i..] */
    long nodes;
    int totalLines;
} Ctx;

static Place g_pl[17][MAX_PLACES];

/* Column-parity bound (sound). Colour the columns alternately. A full row has
 * 5 cells of each colour, so line clears keep the imbalance of the remaining
 * cells; O, S, Z, horizontal I and upright-or-flat T cover 2+2, while L and J
 * always cover 3+1 (+-2), a vertical T +-2 and a vertical I +-4. The cells
 * left on the board plus the cells of the placed pieces must balance to 0, so
 * the imbalance D of the board cannot exceed what the pieces still to be placed
 * can offer: the best `prem` of the pieces in hand, hold and queue. */
static bool columnParityOk(const Ctx *c, const B24 *b, int qi, int hold, int cur, int prem) {
    int d = 0;
    for (int y = 0; y < PH; y++) {
        unsigned m = b->r[y];
        d += __builtin_popcount(m & 0x155u) - __builtin_popcount(m & 0x2AAu);
    }
    if (d < 0) d = -d;
    if (d == 0) return true;
    int n4 = 0, n2 = 0;
    int pieces[2] = { cur, hold };
    for (int i = 0; i < 2; i++) {
        if (pieces[i] == MinoI) n4++;
        else if (pieces[i] == MinoL || pieces[i] == MinoJ || pieces[i] == MinoT) n2++;
    }
    n4 += c->sufI[qi];
    n2 += c->sufLJT[qi];
    int take4 = prem < n4 ? prem : n4;
    int take2 = prem - take4 < n2 ? prem - take4 : n2;
    return d <= 4 * take4 + 2 * take2;
}

static bool dfs(Ctx *c, const B24 *b, int occ, int qi, int hold, bool canHold, int cur, int depth) {
    if (g_truncated) return false;
    if (++c->nodes > g_budget) { g_truncated = true; return false; }
    int prem = c->k - depth; /* pieces still to place, this one included */
    if (1 + (c->qn - qi) + (hold >= 0 ? 1 : 0) < prem) return false;
    /* exactly prem pieces remain, so exactly (occ + 4 prem) / 10 more rows will be
     * cleared and every cell must end up in one of them: the stack cannot be taller */
    int rowsLeft = (occ + 4 * prem) / 10;
    int top = topRow(b);
    int yMin = PH - rowsLeft;
    if (yMin < BUFFER_ROWS) yMin = BUFFER_ROWS;
    if ((g_prune & PC_PRUNE_HEIGHT) && top < yMin) return false;
    if ((g_prune & PC_PRUNE_REGIONS) && prem >= PC_REGION_MIN_PIECES && !regionsOk(b, top)) return false;
    if ((g_prune & PC_PRUNE_COLUMNS) && !columnParityOk(c, b, qi, hold, cur, prem)) return false;
    uint64_t bh = boardHash(b);
    uint64_t key = hashState(bh, qi, hold, canHold, cur, depth);
    if (memoSeen(key)) return false;

    Place *pl = g_pl[depth];
    int n = cachedPlaces(b, bh, cur, pl);
    int ord[MAX_PLACES];
    {
        int score[MAX_PLACES];
        for (int i = 0; i < n; i++) {
            ord[i] = i;
            /* lowest bottom row first, then rightmost: floor-first filling finds a PC sooner */
            score[i] = (pl[i].ay + g_maxDy[cur][pl[i].rot]) * 16 + pl[i].ax;
        }
        for (int i = 1; i < n; i++) { /* insertion sort, high score first */
            int v = ord[i], sv = score[v], j = i - 1;
            while (j >= 0 && score[ord[j]] < sv) { ord[j + 1] = ord[j]; j--; }
            ord[j + 1] = v;
        }
    }
    for (int ii = 0; ii < n; ii++) {
        const Place *p = &pl[ord[ii]];
        if ((g_prune & PC_PRUNE_HEIGHT) && p->ay + g_minDy[cur][p->rot] < yMin) continue;
        B24 b2 = *b;
        int lines = applyPlace(&b2, cur, p);
        int occ2 = occ + 4 - 10 * lines;
        c->path[depth] = (PcMove){ cur, p->rot, p->ax, p->ay, c->pendingHold[depth] };
        c->lines[depth] = lines;
        if (depth + 1 == c->k) {
            if (occ2 == 0) {
                c->totalLines = 0;
                for (int d = 0; d <= depth; d++) c->totalLines += c->lines[d];
                return true;
            }
            continue;
        }
        if (qi >= c->qn) continue; /* nothing left in hand for the next piece */
        bool saved = c->pendingHold[depth];
        c->pendingHold[depth + 1] = false;
        if (dfs(c, &b2, occ2, qi + 1, hold, true, c->queue[qi], depth + 1)) return true;
        c->pendingHold[depth] = saved;
        if (g_truncated) return false;
    }
    /* hold swap: play the held piece, or stash this one and draw the next queue piece */
    if (canHold) {
        int newCur = -1, newQi = qi;
        if (hold >= 0) { if (hold != cur) newCur = hold; }
        else if (qi < c->qn) { newCur = c->queue[qi]; newQi = qi + 1; }
        if (newCur >= 0) {
            bool saved = c->pendingHold[depth];
            c->pendingHold[depth] = true;
            if (dfs(c, b, occ, newQi, cur, false, newCur, depth)) return true;
            c->pendingHold[depth] = saved;
        }
    }
    if (!g_truncated) memoAdd(key);
    return false;
}

/* ------------------------------------------------------------------- API */

unsigned pcSetPruning(unsigned mask) {
    unsigned old = g_prune;
    g_prune = mask;
    return old;
}
long pcSetNodeBudget(long nodes) {
    long old = g_budget;
    g_budget = nodes > 0 ? nodes : PC_NODE_BUDGET;
    return old;
}
bool pcLastTruncated(void) { return g_truncated; }
long pcLastNodes(void) { return g_lastNodes; }

static bool loadBoard(const uint16_t *rows, int height, B24 *b) {
    memset(b, 0, sizeof *b);
    if (height < 0) height = 0;
    if (height > PH) height = PH;
    if (height > 0 && !rows) return false;
    int w = 0;
    for (int i = 0; i < height; i++) {
        uint16_t m = rows[i] & FULL_ROW;
        if (m == FULL_ROW) continue; /* a full row is already gone as far as the game is concerned */
        b->r[PH - 1 - w++] = m;
    }
    return true;
}

int pcPlacements(const uint16_t *rows, int height, int type, PcMove *out, int maxOut) {
    initShapes();
    B24 b;
    if (type < 0 || type > 6 || !loadBoard(rows, height, &b)) return 0;
    Place pl[MAX_PLACES];
    int n = enumeratePlaces(&b, type, pl, MAX_PLACES);
    if (out)
        for (int i = 0; i < n && i < maxOut; i++)
            out[i] = (PcMove){ type, pl[i].rot, pl[i].ax, pl[i].ay, false };
    return n;
}

bool pcSolve(const uint16_t *rows, int height, int current, const int *queue, int queueLen,
             int hold, bool canHold, int maxPieces, PcSolution *out) {
    initShapes();
    g_truncated = false;
    g_lastNodes = 0;
    if (out) memset(out, 0, sizeof *out);
    B24 b;
    if (!loadBoard(rows, height, &b)) return false;
    int occ = popcountBoard(&b);
    if (queueLen < 0) queueLen = 0;
    if (queueLen > MAX_QUEUE) queueLen = MAX_QUEUE;
    if (queueLen > 0 && !queue) return false;
    if (current < 0) return occ == 0; /* nothing in hand: only an already-empty field */
    if (current > 6 || hold < -1 || hold > 6) return false;
    for (int i = 0; i < queueLen; i++)
        if (queue[i] < 0 || queue[i] > 6) return false;
    if (maxPieces > 16) maxPieces = 16;
    if (maxPieces < 1) return false;
    /* every piece adds 4 cells and every cleared row removes 10: the cell count
     * stays even, and the piece count k must satisfy occ + 4k = 10 * rows */
    if (occ & 1) return false;
    int avail = 1 + queueLen + (hold >= 0 ? 1 : 0);
    int kmax = maxPieces < avail ? maxPieces : avail;
    Ctx c;
    for (int k = 1; k <= kmax; k++) {
        if ((occ + 4 * k) % 10 != 0) continue;
        memset(&c, 0, sizeof c);
        c.queue = queue;
        c.qn = queueLen;
        c.k = k;
        for (int i = queueLen - 1; i >= 0; i--) {
            c.sufI[i] = c.sufI[i + 1] + (queue[i] == MinoI);
            c.sufLJT[i] = c.sufLJT[i + 1] + (queue[i] == MinoL || queue[i] == MinoJ || queue[i] == MinoT);
        }
        g_memoGen++;
        bool ok = dfs(&c, &b, occ, 0, hold, canHold, current, 0);
        g_lastNodes += c.nodes;
        if (ok) {
            if (out) {
                out->count = k;
                out->linesCleared = c.totalLines;
                for (int i = 0; i < k; i++) out->moves[i] = c.path[i];
            }
            return true;
        }
        if (g_truncated) return false;
    }
    return false;
}

bool pcPossible(const uint16_t *rows, int height, int current, const int *queue, int queueLen,
                int hold, bool canHold, int maxPieces) {
    return pcSolve(rows, height, current, queue, queueLen, hold, canHold, maxPieces, NULL);
}
