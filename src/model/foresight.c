#include "model/foresight.h"
#include "model/bot.h"
#include "model/minos.h"
#include "model/board.h"
#include "model/randomizer.h"
#include "view/block.h"
#include "shared/definitions.h"
#include <string.h>
typedef struct FBest {
    bool found;
    int rank;
    int depth;
    int lines;
    int rot[FORESIGHT_MAX_PIECES];
    int col[FORESIGHT_MAX_PIECES];
    int types[FORESIGHT_MAX_PIECES];
    int cells[FORESIGHT_MAX_PIECES][4][2];
} FBest;
typedef struct FNode {
    bool sim[10][24];
    double score;
    int depth;
    int rot[FORESIGHT_MAX_PIECES];
    int col[FORESIGHT_MAX_PIECES];
    int types[FORESIGHT_MAX_PIECES];
    int cells[FORESIGHT_MAX_PIECES][4][2];
} FNode;
typedef struct FCtx {
    const int *pieces;
    int npieces;
    int width;
    int height;
    int allCells[FORESIGHT_MAX_PIECES][4][4][2];
    FBest *best;
} FCtx;
static const BotWeights FORESIGHT_WEIGHTS = {
    .landingHeight = -2.0, .linesCleared = 6.0, .rowTransitions = -2.0,
    .colTransitions = -4.0, .holes = -8.0, .wellSums = 4.0,
    .bumpiness = -1.0, .tSpin = 10.0, .tetorisu = 4.0, .perfectClear = 6.0,
    .combo = 0.0, .lookahead = 1, .pps = 0.0f, .allowHold = 0,
    .staminaMax = 0.0, .staminaRegen = 0.0, .garbageInterval = 0.0,
    .garbageDrainInterval = 0.0, .damageMultiplier = 1.0, .defenceMultiplier = 1.0,
    .parry = 0.0
};
static void foresightExpand(FCtx *ctx, const FNode *node, int depth, FNode *children, int *n) {
    int type = ctx->pieces[depth];
    int width = ctx->width, height = ctx->height;
    FBest *best = ctx->best;
    for (int r = 0; r < 4; r++) {
        const int (*cells)[2] = ctx->allCells[depth][r];
        for (int c = 0; c < width; c++) {
            if (*n >= FORESIGHT_BEAM * 40) return;
            bool sim[10][24];
            memcpy(sim, node->sim, sizeof(sim));
            int lines = 0, landing = 0, restY = 0;
            bool tSpin = false;
            if (!botSimulatePlacement(sim, width, height, cells, c, type == MinoT,
                                      &lines, &landing, &tSpin, &restY)) continue;
            FNode *child = &children[(*n)++];
            *child = *node;
            memcpy(child->sim, sim, sizeof(sim));
            child->depth = depth + 1;
            child->rot[depth] = r;
            child->col[depth] = c;
            child->types[depth] = type;
            for (int i = 0; i < 4; i++) {
                child->cells[depth][i][0] = c + cells[i][0];
                child->cells[depth][i][1] = restY + cells[i][1];
            }
            child->score = botEvaluateGrid(sim, width, height, lines, landing, tSpin, 0,
                                           &FORESIGHT_WEIGHTS);
            if (tSpin && lines > 0) {
                int rank = (lines >= 2 ? 1000 : 500) - (depth + 1) * 10;
                if (!best->found || rank > best->rank) {
                    best->found = true;
                    best->rank = rank;
                    best->depth = depth + 1;
                    best->lines = lines;
                    memcpy(best->rot, child->rot, sizeof(best->rot));
                    memcpy(best->col, child->col, sizeof(best->col));
                    memcpy(best->types, child->types, sizeof(best->types));
                    memcpy(best->cells, child->cells, sizeof(best->cells));
                }
            }
        }
    }
}
static void foresightBeam(FCtx *ctx, GameState *gameState) {
    static FNode frontier[FORESIGHT_BEAM];
    static FNode children[FORESIGHT_BEAM * 40];
    int nf = 1;
    memset(&frontier[0], 0, sizeof(FNode));
    Board *board = gameState->boards->leftBoard;
    for (int x = 0; x < ctx->width; x++)
        for (int y = 0; y < ctx->height; y++)
            frontier[0].sim[x][y] = getBlock(board, x, y)->occupied;
    for (int depth = 0; depth < ctx->npieces && depth < FORESIGHT_MAX_PIECES && nf > 0; depth++) {
        int n = 0;
        for (int f = 0; f < nf; f++)
            foresightExpand(ctx, &frontier[f], depth, children, &n);
        for (int i = 0; i < n; i++)
            for (int j = i + 1; j < n; j++)
                if (children[j].score > children[i].score) {
                    FNode t = children[i];
                    children[i] = children[j];
                    children[j] = t;
                }
        int keep = n < FORESIGHT_BEAM ? n : FORESIGHT_BEAM;
        memcpy(frontier, children, (size_t)keep * sizeof(FNode));
        nf = keep;
    }
}
bool foresightSearch(GameState *gameState, ForesightSolution *sol) {
    memset(sol, 0, sizeof(*sol));
    if (gameState == NULL || gameState->boards == NULL || gameState->bags == NULL) return false;
    Board *board = gameState->boards->leftBoard;
    int width = gameState->settings->GridWidth;
    int height = gameState->settings->GridHeight;
    if (width > 10) width = 10;
    if (height > 24) height = 24;
    if (width <= 0 || height <= 0) return false;
    int pieces[FORESIGHT_MAX_PIECES];
    int npieces = 0;
    int first = gameState->mino != NULL ? gameState->mino->minoType : peekBag(gameState->bags, 0);
    pieces[npieces++] = first;
    for (int i = 0; i < FORESIGHT_MAX_PIECES - 1; i++) {
        int t = peekBag(gameState->bags, i);
        if (t < MinoI || t > MinoZ) break;
        pieces[npieces++] = t;
    }
    FCtx ctx;
    ctx.pieces = pieces;
    ctx.npieces = npieces;
    ctx.width = width;
    ctx.height = height;
    for (int d = 0; d < npieces; d++)
        for (int r = 0; r < 4; r++)
            botPieceCells(gameState, (MinoType)pieces[d], r, ctx.allCells[d][r]);
    FBest best;
    memset(&best, 0, sizeof(best));
    ctx.best = &best;
    foresightBeam(&ctx, gameState);
    if (!best.found) return false;
    sol->found = true;
    sol->depth = best.depth;
    sol->lines = best.lines;
    memcpy(sol->rot, best.rot, sizeof(sol->rot));
    memcpy(sol->col, best.col, sizeof(sol->col));
    memcpy(sol->types, best.types, sizeof(sol->types));
    memcpy(sol->cells, best.cells, sizeof(sol->cells));
    return true;
}
