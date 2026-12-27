// W-182: opener book loader (format: design-refs/openers/FORMAT.md, shipped
// copies in data/openers/).
#include "model/openers.h"
#include "model/minos.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

static OpenerBlock *g_blocks = NULL;
static int g_count = 0, g_cap = 0;
static bool g_loaded = false;

int openerPieceType(char letter) {
    switch (letter) {
        case 'I': return MinoI;
        case 'O': return MinoO;
        case 'T': return MinoT;
        case 'L': return MinoL;
        case 'J': return MinoJ;
        case 'S': return MinoS;
        case 'Z': return MinoZ;
        default: return -1;
    }
}
char openerPieceLetter(int type) {
    static const char L[] = "IOTLJSZ";
    return type >= 0 && type < 7 ? L[type] : '?';
}
char openerMirrorLetter(char letter) {
    switch (letter) {
        case 'L': return 'J';
        case 'J': return 'L';
        case 'S': return 'Z';
        case 'Z': return 'S';
        default: return letter;
    }
}
// FORMAT.md spawn offsets (y up), anchor first.
static const int SPAWN[7][4][2] = {
    { { 0, 0 }, { -1, 0 }, { 1, 0 }, { 2, 0 } },   // I
    { { 0, 0 }, { 1, 0 }, { 0, 1 }, { 1, 1 } },    // O
    { { 0, 0 }, { -1, 0 }, { 1, 0 }, { 0, 1 } },   // T
    { { 0, 0 }, { -1, 0 }, { 1, 0 }, { 1, 1 } },   // L
    { { 0, 0 }, { -1, 0 }, { 1, 0 }, { -1, 1 } },  // J
    { { 0, 0 }, { -1, 0 }, { 0, 1 }, { 1, 1 } },   // S
    { { 0, 0 }, { 1, 0 }, { 0, 1 }, { -1, 1 } },   // Z
};
void openerPlacementCells(const OpenerPlacement *p, int cells[4][2]) {
    int t = p->type >= 0 && p->type < 7 ? p->type : 0;
    for (int i = 0; i < 4; i++) {
        int dx = SPAWN[t][i][0], dy = SPAWN[t][i][1];
        for (int r = 0; r < (p->rot & 3); r++) {
            int ndx = dy, ndy = -dx;   // clockwise, y up
            dx = ndx; dy = ndy;
        }
        cells[i][0] = p->x + dx;
        cells[i][1] = p->y + dy;
    }
}
void openerBookClear(void) {
    free(g_blocks);
    g_blocks = NULL;
    g_count = g_cap = 0;
}
static OpenerBlock *newBlock(void) {
    if (g_count == g_cap) {
        int cap = g_cap ? g_cap * 2 : 64;
        OpenerBlock *nb = realloc(g_blocks, sizeof(OpenerBlock) * (size_t)cap);
        if (nb == NULL) return NULL;
        g_blocks = nb;
        g_cap = cap;
    }
    OpenerBlock *b = &g_blocks[g_count++];
    memset(b, 0, sizeof(*b));
    return b;
}
static char *trim(char *s) {
    while (*s == ' ' || *s == '\t') s++;
    char *e = s + strlen(s);
    while (e > s && (e[-1] == '\n' || e[-1] == '\r' || e[-1] == ' ' || e[-1] == '\t')) *--e = '\0';
    return s;
}
static int parseRot(const char *r) {
    if (strcmp(r, "0") == 0) return 0;
    if (strcmp(r, "R") == 0) return 1;
    if (strcmp(r, "2") == 0) return 2;
    if (strcmp(r, "L") == 0) return 3;
    return -1;
}
// One line of a file. mode: 0 outside, 1 header, 2 placements, 3 grid.
static void parseLine(char *raw, const char *family, OpenerBlock **cur, int *mode) {
    char *line = trim(raw);
    if (line[0] == '#' || line[0] == '\0') return;
    char *hash = strstr(line, "  #");
    if (hash != NULL) { *hash = '\0'; line = trim(line); }
    if (strncmp(line, "setup ", 6) == 0) {
        *cur = newBlock();
        if (*cur == NULL) { *mode = 0; return; }
        snprintf((*cur)->name, sizeof((*cur)->name), "%s", line + 6);
        snprintf((*cur)->family, sizeof((*cur)->family), "%s", family);
        *mode = 1;
        return;
    }
    if (*cur == NULL) return;
    OpenerBlock *b = *cur;
    if (strcmp(line, "end") == 0) { *cur = NULL; *mode = 0; return; }
    if (strcmp(line, "placements") == 0) { *mode = 2; return; }
    if (strcmp(line, "grid") == 0) { *mode = 3; return; }
    if (*mode == 2) {
        char p[4], r[4], h[4];
        int x, y;
        if (sscanf(line, "%3s %3s %d %d %3s", p, r, &x, &y, h) == 5 && b->nPlace < OPENER_MAX_PLACEMENTS &&
            openerPieceType(p[0]) >= 0 && parseRot(r) >= 0) {
            OpenerPlacement *pl = &b->place[b->nPlace++];
            pl->type = openerPieceType(p[0]);
            pl->rot = parseRot(r);
            pl->x = x;
            pl->y = y;
            pl->hold = h[0] == 'H';
            return;
        }
        *mode = 1;   // a key line ends the list
    } else if (*mode == 3) {
        if (strlen(line) == 10 && strchr(line, ' ') == NULL && b->gridRows < OPENER_MAX_GRID_ROWS) {
            memcpy(b->grid[b->gridRows++], line, 11);
            return;
        }
        *mode = 1;
    }
    if (strncmp(line, "clears ", 7) == 0) b->clears = atoi(line + 7);
    else if (strncmp(line, "condition bag2order ", 20) == 0)
        snprintf(b->bag2order, sizeof(b->bag2order), "%.4s", line + 20);
    else if (strncmp(line, "condition leftover: ", 20) == 0) b->leftover = line[20];
    else if (strncmp(line, "condition mirror allowed", 24) == 0) b->mirrorAllowed = true;
    else if (strncmp(line, "note UNVERIFIED", 15) == 0) b->unverified = true;
}
int openerBookLoadText(const char *text, const char *family) {
    OpenerBlock *cur = NULL;
    int mode = 0;
    const char *p = text;
    char line[4096];
    while (*p) {
        const char *nl = strchr(p, '\n');
        size_t len = nl ? (size_t)(nl - p) : strlen(p);
        size_t n = len < sizeof(line) - 1 ? len : sizeof(line) - 1;
        memcpy(line, p, n);
        line[n] = '\0';
        parseLine(line, family, &cur, &mode);
        p += len;
        if (*p == '\n') p++;
    }
    g_loaded = true;
    return g_count;
}
static void loadFile(const char *path, const char *family) {
    FILE *f = fopen(path, "r");
    if (f == NULL) return;
    OpenerBlock *cur = NULL;
    int mode = 0;
    char line[4096];
    while (fgets(line, sizeof(line), f)) {
        size_t len = strlen(line);
        if (len == sizeof(line) - 1 && line[len - 1] != '\n') {
            int c;
            while ((c = fgetc(f)) != EOF && c != '\n') {}
        }
        parseLine(line, family, &cur, &mode);
    }
    fclose(f);
}
int openerBookLoad(void) {
    if (g_loaded) return g_count;
    g_loaded = true;
    static const char *const FAMILIES[] = { "tki", "pco", "sdpc", "dpc", "ms2", "sdpc_spin" };
    for (size_t i = 0; i < sizeof(FAMILIES) / sizeof(FAMILIES[0]); i++) {
        char path[64];
        snprintf(path, sizeof(path), "data/openers/%s.txt", FAMILIES[i]);
        loadFile(path, FAMILIES[i]);
    }
    return g_count;
}
int openerBookCount(void) { return g_count; }
const OpenerBlock *openerBookBlock(int index) {
    if (index < 0 || index >= g_count) return NULL;
    return &g_blocks[index];
}
int openerBookFind(const char *prefix, int start) {
    size_t n = strlen(prefix);
    for (int i = start < 0 ? 0 : start; i < g_count; i++)
        if (strncmp(g_blocks[i].name, prefix, n) == 0) return i;
    return -1;
}
