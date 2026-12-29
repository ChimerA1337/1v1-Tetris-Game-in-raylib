// W-250: the "6-3 Learned" feature evaluator (see include/model/feat63.h and
// tools/TUNE63.md). Everything here is a pure function of its arguments except
// the active weight vector at the bottom.
#include "model/feat63.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *const NAMES[F63_COUNT] = {
    "holes", "overhangs", "bump_left", "bump_right", "i_deps", "jli_deps", "stairs",
    "fillable", "max_height", "danger", "row_trans", "col_trans", "tetris_ready",
    "well_blocked", "i_visible", "box_bonus", "clear_tetris", "clear_nontetris",
};
const char *feat63Name(int i) { return i >= 0 && i < F63_COUNT ? NAMES[i] : "?"; }
bool feat63IsReward(int i) {
    return i == F63_BOX_BONUS || i == F63_CLEAR_TETRIS || i == F63_CLEAR_NONTETRIS;
}

// ---------------------------------------------------------------------------
// Piece shapes (shape only: x right, y down, normalised to start at 0). The
// game's own rotation centres do not matter for "can it land flat here".
typedef struct { int n; int c[4][4][2]; int w[4]; int lowOff[4][4]; } Shapes;
static Shapes g_shapes[7];
static bool g_shapesReady;
static void buildShapes(void) {
    static const int BASE[7][4][2] = {
        { {0,0},{1,0},{2,0},{3,0} },   // I
        { {0,0},{1,0},{0,1},{1,1} },   // O
        { {1,0},{0,1},{1,1},{2,1} },   // T
        { {2,0},{0,1},{1,1},{2,1} },   // L
        { {0,0},{0,1},{1,1},{2,1} },   // J
        { {1,0},{2,0},{0,1},{1,1} },   // S
        { {0,0},{1,0},{1,1},{2,1} },   // Z
    };
    for (int t = 0; t < 7; t++) {
        Shapes *s = &g_shapes[t];
        s->n = 0;
        int cur[4][2];
        memcpy(cur, BASE[t], sizeof(cur));
        for (int r = 0; r < 4; r++) {
            int minx = 99, miny = 99, maxx = 0;
            for (int i = 0; i < 4; i++) {
                if (cur[i][0] < minx) minx = cur[i][0];
                if (cur[i][1] < miny) miny = cur[i][1];
            }
            int norm[4][2];
            for (int i = 0; i < 4; i++) {
                norm[i][0] = cur[i][0] - minx;
                norm[i][1] = cur[i][1] - miny;
                if (norm[i][0] > maxx) maxx = norm[i][0];
            }
            bool dup = false;
            for (int k = 0; k < s->n && !dup; k++) {
                int same = 0;
                for (int i = 0; i < 4; i++)
                    for (int j = 0; j < 4; j++)
                        same += s->c[k][i][0] == norm[j][0] && s->c[k][i][1] == norm[j][1];
                dup = same == 4;
            }
            if (!dup) {
                memcpy(s->c[s->n], norm, sizeof(norm));
                s->w[s->n] = maxx + 1;
                int maxy = 0;
                for (int i = 0; i < 4; i++) if (norm[i][1] > maxy) maxy = norm[i][1];
                for (int x = 0; x <= maxx; x++) {
                    int low = -1;
                    for (int i = 0; i < 4; i++) if (norm[i][0] == x && norm[i][1] > low) low = norm[i][1];
                    s->lowOff[s->n][x] = maxy - low;   // rows the column's lowest cell sits above the piece bottom
                }
                s->n++;
            }
            for (int i = 0; i < 4; i++) {   // rotate 90 degrees clockwise: (x, y) -> (-y, x)
                int x = cur[i][0], y = cur[i][1];
                cur[i][0] = -y;
                cur[i][1] = x;
            }
        }
    }
    g_shapesReady = true;
}

// ---------------------------------------------------------------------------
// The box bonus: a 3-wide, 4-deep box (cols 8-10) on a flat floor.
// Box coordinates: bx 0..2, by 0..3 with by = 3 the bottom row.
static bool boxDrop(bool box[3][4], const int c[4][2], int w, int x0, int outCells[4][2]) {
    if (x0 < 0 || x0 + w > 3) return false;
    int maxy = 0;
    for (int i = 0; i < 4; i++) if (c[i][1] > maxy) maxy = c[i][1];
    // Start above the box and fall while every cell stays free (rows above the box are free).
    int top = -maxy - 1;   // every cell above row 0
    for (;;) {
        bool ok = true;
        for (int i = 0; i < 4 && ok; i++) {
            int y = top + 1 + c[i][1];
            if (y > 3) ok = false;
            else if (y >= 0 && box[x0 + c[i][0]][y]) ok = false;
        }
        if (!ok) break;
        top++;
    }
    for (int i = 0; i < 4; i++) {
        int y = top + c[i][1];
        if (y < 0) return false;   // sticks out of the box
        outCells[i][0] = x0 + c[i][0];
        outCells[i][1] = y;
    }
    return true;
}
static bool boxFull(bool box[3][4]) {
    for (int x = 0; x < 3; x++)
        for (int y = 0; y < 4; y++)
            if (!box[x][y]) return false;
    return true;
}
static bool boxSolve(bool box[3][4], const int *types, int n) {
    if (n == 0) return boxFull(box);
    const Shapes *s = &g_shapes[types[0]];
    for (int r = 0; r < s->n; r++)
        for (int x0 = 0; x0 + s->w[r] <= 3; x0++) {
            int cells[4][2];
            if (!boxDrop(box, s->c[r], s->w[r], x0, cells)) continue;
            for (int i = 0; i < 4; i++) box[cells[i][0]][cells[i][1]] = true;
            bool ok = boxSolve(box, types + 1, n - 1);
            for (int i = 0; i < 4; i++) box[cells[i][0]][cells[i][1]] = false;
            if (ok) return true;
        }
    return false;
}
bool feat63BoxStraightDrop(int a, int b, int c) {
    if (!g_shapesReady) buildShapes();
    if (a < 0 || a > 6 || b < 0 || b > 6 || c < 0 || c > 6) return false;
    bool box[3][4] = {{false}};
    int t[3] = { a, b, c };
    return boxSolve(box, t, 3);
}
// The user's list, in queue order (I O T L J S Z = 0..6).
static const char *const BOX_LIST[] = {
    "JSL", "LZJ", "LOJ", "JOL", "LSL", "JZJ", "JJO", "LLO", "IOO", "IJJ", "ILL",
};
static int letterType(char ch) {
    const char *p = strchr("IOTLJSZ", ch);
    return p ? (int)(p - "IOTLJSZ") : -1;
}
bool feat63BoxListed(int a, int b, int c) {
    for (size_t i = 0; i < sizeof(BOX_LIST) / sizeof(BOX_LIST[0]); i++)
        if (letterType(BOX_LIST[i][0]) == a && letterType(BOX_LIST[i][1]) == b && letterType(BOX_LIST[i][2]) == c)
            return true;
    return false;
}
static double boxBonus(const Feat63Ctx *ctx) {
    if (ctx->before == NULL || ctx->queue == NULL || ctx->queueLen < 2 || ctx->placedType < 0) return 0.0;
    if (!feat63BoxListed(ctx->placedType, ctx->queue[0], ctx->queue[1])) return 0.0;
    int h[3];
    for (int i = 0; i < 3; i++) {
        int y = 0;
        while (y < F63_H && !ctx->before[7 + i][y]) y++;
        h[i] = y;   // first filled row (F63_H = empty column)
    }
    if (h[0] != h[1] || h[1] != h[2]) return 0.0;
    int boxTop = h[0] - 4;
    if (boxTop < 0) return 0.0;
    bool box[3][4] = {{false}};
    for (int i = 0; i < 4; i++) {
        int bx = ctx->placed[i][0] - 7, by = ctx->placed[i][1] - boxTop;
        if (bx < 0 || bx > 2 || by < 0 || by > 3) return 0.0;
        box[bx][by] = true;
    }
    int rest[2] = { ctx->queue[0], ctx->queue[1] };
    return boxSolve(box, rest, 2) ? 1.0 : 0.0;
}

// ---------------------------------------------------------------------------
bool feat63PlacementLegal(const int cells[4][2], int type) {
    int inWell = 0;
    for (int i = 0; i < 4; i++) inWell += cells[i][0] == F63_WELL;
    if (inWell == 0) return true;
    return type == 0 && inWell == 4;   // MinoI, vertical, inside the well
}

void feat63Compute(const bool occ[F63_W][F63_H], const Feat63Ctx *ctx, double out[F63_COUNT]) {
    if (!g_shapesReady) buildShapes();
    memset(out, 0, sizeof(double) * F63_COUNT);
    int top[F63_W], h[F63_W], maxH = 0, stackTop = F63_H;
    for (int x = 0; x < F63_W; x++) {
        int y = 0;
        while (y < F63_H && !occ[x][y]) y++;
        top[x] = y;
        h[x] = F63_H - y;
        if (h[x] > maxH) maxH = h[x];
        if (y < stackTop) stackTop = y;
    }
    // Holes vs overhangs: flood fill the empty cells reachable from the top row.
    bool reach[F63_W][F63_H];
    memset(reach, 0, sizeof(reach));
    int stack[F63_W * F63_H][2], sp = 0;
    for (int x = 0; x < F63_W; x++)
        if (!occ[x][0]) { reach[x][0] = true; stack[sp][0] = x; stack[sp][1] = 0; sp++; }
    while (sp > 0) {
        sp--;
        int x = stack[sp][0], y = stack[sp][1];
        static const int D[4][2] = { {1,0},{-1,0},{0,1},{0,-1} };
        for (int d = 0; d < 4; d++) {
            int nx = x + D[d][0], ny = y + D[d][1];
            if (nx < 0 || nx >= F63_W || ny < 0 || ny >= F63_H || occ[nx][ny] || reach[nx][ny]) continue;
            reach[nx][ny] = true;
            stack[sp][0] = nx; stack[sp][1] = ny; sp++;
        }
    }
    int holes = 0, overhangs = 0;
    for (int x = 0; x < F63_W; x++)
        for (int y = top[x] + 1; y < F63_H; y++) {
            if (occ[x][y]) continue;
            if (!reach[x][y]) holes++;
            else overhangs++;
        }
    // Holes above a column's top cannot exist (they are open sky), so the scan
    // from top[x] + 1 sees every enclosed cell.
    out[F63_HOLES] = holes;
    out[F63_OVERHANGS] = overhangs;

    int bl = 0, br = 0, stairs = 0;
    for (int x = 0; x < 5; x++) {
        int d = abs(h[x] - h[x + 1]);
        bl += d;
        stairs += d == 1;
    }
    for (int x = 7; x < 9; x++) {
        int d = abs(h[x] - h[x + 1]);
        br += d;
        stairs += d == 1;
    }
    out[F63_BUMP_LEFT] = bl;
    out[F63_BUMP_RIGHT] = br;
    out[F63_STAIRS] = stairs;

    int ideps = 0, jli = 0;
    for (int x = 0; x < F63_W; x++) {
        if (x == F63_WELL) continue;
        int lh = (x == 0 || x - 1 == F63_WELL) ? 1000 : h[x - 1];
        int rh = (x == F63_W - 1 || x + 1 == F63_WELL) ? 1000 : h[x + 1];
        int d = (lh < rh ? lh : rh) - h[x];
        if (d >= 3) ideps++;
        else if (d == 2) jli++;
    }
    out[F63_I_DEPS] = ideps;
    out[F63_JLI_DEPS] = jli;

    // Fillability: a straight drop whose every column lands flush on the surface.
    int fillable = 0;
    for (int t = 0; t < 7; t++) {
        const Shapes *s = &g_shapes[t];
        bool ok = false;
        for (int r = 0; r < s->n && !ok; r++)
            for (int x0 = 0; x0 + s->w[r] <= F63_W && !ok; x0++) {
                if (x0 <= F63_WELL && x0 + s->w[r] > F63_WELL) continue;   // would touch the well
                int base = -1000;
                for (int i = 0; i < s->w[r]; i++) {
                    int b = h[x0 + i] - s->lowOff[r][i];
                    if (b > base) base = b;
                }
                bool flush = true;
                for (int i = 0; i < s->w[r] && flush; i++) flush = h[x0 + i] - s->lowOff[r][i] == base;
                ok = flush;
            }
        fillable += ok;
    }
    out[F63_FILLABLE] = fillable;
    out[F63_MAX_HEIGHT] = maxH;
    out[F63_DANGER] = maxH > 12 ? (double)(maxH - 12) * (maxH - 12) : 0.0;

    // Dellacherie transitions. Rows: walls count as filled, only rows at or
    // below the stack top (empty rows above would add a constant 2 each).
    int rt = 0;
    for (int y = stackTop; y < F63_H; y++) {
        bool prev = true;
        for (int x = 0; x < F63_W; x++) {
            if (occ[x][y] != prev) rt++;
            prev = occ[x][y];
        }
        if (!prev) rt++;
    }
    int ct = 0;
    for (int x = 0; x < F63_W; x++) {
        bool prev = false;   // open sky above
        for (int y = 0; y < F63_H; y++) {
            if (occ[x][y] != prev) ct++;
            prev = occ[x][y];
        }
        if (!prev) ct++;     // the floor is filled
    }
    out[F63_ROW_TRANS] = rt;
    out[F63_COL_TRANS] = ct;

    int ready = 0;
    for (int y = 0; y < F63_H; y++) {
        if (occ[F63_WELL][y]) continue;
        bool full = true;
        for (int x = 0; x < F63_W && full; x++) if (x != F63_WELL) full = occ[x][y];
        ready += full;
    }
    out[F63_TETRIS_READY] = ready;

    int lowestEmpty = -1;
    for (int y = F63_H - 1; y >= 0; y--) if (!occ[F63_WELL][y]) { lowestEmpty = y; break; }
    bool blocked = false;
    for (int y = 0; y < lowestEmpty && !blocked; y++) blocked = occ[F63_WELL][y];
    out[F63_WELL_BLOCKED] = blocked;

    if (ctx != NULL) {
        int iv = ctx->holdType == 0;
        for (int i = 0; i < ctx->queueLen && ctx->queue != NULL; i++) iv += ctx->queue[i] == 0;
        out[F63_I_VISIBLE] = iv;
        out[F63_BOX_BONUS] = boxBonus(ctx);
        out[F63_CLEAR_TETRIS] = ctx->linesCleared == 4;
        out[F63_CLEAR_NONTETRIS] = ctx->linesCleared >= 1 && ctx->linesCleared <= 3 ? ctx->linesCleared : 0;
    }
}

double feat63Dot(const double *w, const double *f) {
    double s = 0;
    for (int i = 0; i < F63_COUNT; i++) s += w[i] * f[i];
    return s;
}
double feat63RewardDot(const double *w, const double *f) {
    return w[F63_BOX_BONUS] * f[F63_BOX_BONUS] + w[F63_CLEAR_TETRIS] * f[F63_CLEAR_TETRIS]
         + w[F63_CLEAR_NONTETRIS] * f[F63_CLEAR_NONTETRIS];
}

// ---------------------------------------------------------------------------
// Weights.
void feat63DefaultWeights(double w[F63_COUNT]) {
    static const double D[F63_COUNT] = {
        [F63_HOLES] = -8.0, [F63_OVERHANGS] = -3.0, [F63_BUMP_LEFT] = -0.6, [F63_BUMP_RIGHT] = -1.0,
        [F63_I_DEPS] = -6.0, [F63_JLI_DEPS] = -2.0, [F63_STAIRS] = 0.3, [F63_FILLABLE] = 1.0,
        [F63_MAX_HEIGHT] = -0.3, [F63_DANGER] = -1.5, [F63_ROW_TRANS] = -0.8, [F63_COL_TRANS] = -1.5,
        [F63_TETRIS_READY] = 1.0, [F63_WELL_BLOCKED] = -20.0, [F63_I_VISIBLE] = 0.5,
        [F63_BOX_BONUS] = 2.0, [F63_CLEAR_TETRIS] = 15.0, [F63_CLEAR_NONTETRIS] = -4.0,
    };
    memcpy(w, D, sizeof(D));
}
int feat63ParseWeights(const char *text, double w[F63_COUNT], int *unknown) {
    int read = 0;
    if (unknown) *unknown = 0;
    const char *p = text;
    while (p && *p) {
        const char *end = strchr(p, '\n');
        size_t len = end ? (size_t)(end - p) : strlen(p);
        char line[256];
        if (len >= sizeof(line)) len = sizeof(line) - 1;
        memcpy(line, p, len);
        line[len] = '\0';
        char *hash = strchr(line, '#');
        if (hash) *hash = '\0';
        char name[64];
        double v;
        if (sscanf(line, "%63s %lf", name, &v) == 2) {
            int i = 0;
            while (i < F63_COUNT && strcmp(name, NAMES[i]) != 0) i++;
            if (i < F63_COUNT) { w[i] = v; read++; }
            else if (unknown) (*unknown)++;
        }
        p = end ? end + 1 : NULL;
    }
    return read;
}
int feat63LoadWeights(const char *path, double w[F63_COUNT]) {
    FILE *f = fopen(path, "rb");
    if (f == NULL) return -1;
    char buf[8192];
    size_t n = fread(buf, 1, sizeof(buf) - 1, f);
    fclose(f);
    buf[n] = '\0';
    return feat63ParseWeights(buf, w, NULL);
}
bool feat63SaveWeights(const char *path, const double w[F63_COUNT], const char *header) {
    char tmp[512];
    snprintf(tmp, sizeof(tmp), "%s.tmp", path);
    FILE *f = fopen(tmp, "w");
    if (f == NULL) return false;
    if (header) {
        const char *p = header;
        while (*p) {
            const char *end = strchr(p, '\n');
            size_t len = end ? (size_t)(end - p) : strlen(p);
            fprintf(f, "# %.*s\n", (int)len, p);
            p = end ? end + 1 : p + len;
        }
    }
    for (int i = 0; i < F63_COUNT; i++) fprintf(f, "%-16s %.6g\n", NAMES[i], w[i]);
    bool ok = fclose(f) == 0;
    return ok && rename(tmp, path) == 0;
}
static double g_active[F63_COUNT];
static bool g_activeReady;
const double *feat63ActiveWeights(void) {
    if (!g_activeReady) {
        feat63DefaultWeights(g_active);
        feat63LoadWeights(F63_WEIGHTS_PATH, g_active);
        g_activeReady = true;
    }
    return g_active;
}
void feat63SetActiveWeights(const double w[F63_COUNT]) {
    memcpy(g_active, w, sizeof(g_active));
    g_activeReady = true;
}
