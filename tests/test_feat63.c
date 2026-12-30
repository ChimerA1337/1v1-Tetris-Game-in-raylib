// W-250/W-251: the 6-3 Learned feature evaluator, its weight files and the bot.
#include "test.h"
#include "model/feat63.h"
#include "model/bot.h"
#include "model/botplan.h"
#include "model/gameState.h"
#include "model/tetorisuLogic.h"
#include "model/replay.h"
#include "model/minos.h"
#include "view/preview.h"
#include "shared/definitions.h"
#include <stdio.h>
#include <string.h>
#include <math.h>

// Bottom rows of the board, top to bottom: '#' filled.
static void rows(bool occ[10][24], const char *const *r, int n) {
    memset(occ, 0, sizeof(bool) * 10 * 24);
    for (int i = 0; i < n; i++)
        for (int x = 0; x < 10 && r[i][x]; x++) occ[x][24 - n + i] = r[i][x] == '#';
}
static void heights(bool occ[10][24], const int h[10]) {
    memset(occ, 0, sizeof(bool) * 10 * 24);
    for (int x = 0; x < 10; x++)
        for (int k = 0; k < h[x]; k++) occ[x][23 - k] = true;
}
static void feats(bool occ[10][24], double f[F63_COUNT]) {
    feat63Compute((const bool (*)[24])occ, NULL, f);
}

void test_feat63_holes_and_overhangs(void) {
    bool occ[10][24];
    const char *r[] = {
        ".#......#.",
        "#.#.......",
        "###.......",
    };
    rows(occ, r, 3);
    double f[F63_COUNT];
    feats(occ, f);
    CHECK(f[F63_HOLES] == 1);       // (1,22): walled in on all four sides
    CHECK(f[F63_OVERHANGS] == 2);   // (8,22) and (8,23): covered, but open to the sky through column 9
    const char *clean[] = { "##########" };
    rows(occ, clean, 1);
    feats(occ, f);
    CHECK(f[F63_HOLES] == 0 && f[F63_OVERHANGS] == 0);
    // A covered region of two cells is two hole cells.
    const char *two[] = { "###.......", "#..#......", "####......" };
    rows(occ, two, 3);
    feats(occ, f);
    CHECK(f[F63_HOLES] == 2 && f[F63_OVERHANGS] == 0);
}
void test_feat63_bumpiness_stairs_and_dependencies(void) {
    bool occ[10][24];
    double f[F63_COUNT];
    const int h[10] = { 0, 1, 3, 3, 2, 2, 0, 1, 4, 4 };
    heights(occ, h);
    feats(occ, f);
    CHECK(f[F63_BUMP_LEFT] == 4);    // 1 + 2 + 0 + 1 + 0
    CHECK(f[F63_BUMP_RIGHT] == 3);   // 3 + 0, the well edges excluded
    CHECK(f[F63_STAIRS] == 2);       // 0-1 and 3-2 on the left
    CHECK(f[F63_I_DEPS] == 1);       // column 8: the well counts as a tall wall, 3 below column 9
    CHECK(f[F63_JLI_DEPS] == 0);
    CHECK(f[F63_MAX_HEIGHT] == 4 && f[F63_DANGER] == 0);
    const int h2[10] = { 2, 0, 2, 2, 2, 2, 0, 2, 2, 0 };
    heights(occ, h2);
    feats(occ, f);
    CHECK(f[F63_JLI_DEPS] == 2);     // column 2 between two 2s, column 10 against the wall
    CHECK(f[F63_I_DEPS] == 0);
    // Column 1 against the wall, column 8 against the well: walls count as tall.
    const int h3[10] = { 0, 5, 5, 5, 5, 5, 0, 1, 5, 5 };
    heights(occ, h3);
    feats(occ, f);
    CHECK(f[F63_I_DEPS] == 2);
}
void test_feat63_fillability(void) {
    bool occ[10][24];
    double f[F63_COUNT];
    memset(occ, 0, sizeof(occ));
    feats(occ, f);
    CHECK(f[F63_FILLABLE] == 5);   // S and Z need a step: on a flat floor they always leave a hole
    // 1-wide, 3-deep gaps everywhere: only a vertical I lands flush.
    const int h[10] = { 0, 3, 0, 3, 0, 3, 0, 0, 3, 0 };
    heights(occ, h);
    feats(occ, f);
    CHECK(f[F63_FILLABLE] == 1);
    // Flat spots that need the well column (O on columns 6-7, T on 6-8) do not count.
    const int h2[10] = { 0, 3, 0, 3, 0, 3, 3, 3, 0, 3 };
    heights(occ, h2);
    feats(occ, f);
    CHECK(f[F63_FILLABLE] == 1);
    // ...but a 2-wide flat spot on the right takes O, and with a step of 1 also S/Z.
    const int h3[10] = { 0, 3, 0, 3, 0, 3, 0, 4, 4, 5 };
    heights(occ, h3);
    feats(occ, f);
    CHECK(f[F63_FILLABLE] >= 2);
}
void test_feat63_height_and_danger(void) {
    bool occ[10][24];
    double f[F63_COUNT];
    const int h[10] = { 15, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
    heights(occ, h);
    feats(occ, f);
    CHECK(f[F63_MAX_HEIGHT] == 15);
    CHECK(f[F63_DANGER] == 9);
}
void test_feat63_transitions(void) {
    bool occ[10][24];
    double f[F63_COUNT];
    const char *r[] = { "#########." };
    rows(occ, r, 1);
    feats(occ, f);
    CHECK(f[F63_ROW_TRANS] == 2);    // filled -> empty at column 10, empty -> wall
    CHECK(f[F63_COL_TRANS] == 10);   // one per column (sky to block, or sky to floor)
    const char *r2[] = { "#.........", "..........", "#........." };
    rows(occ, r2, 3);
    feats(occ, f);
    // column 1: sky->#, #->., .->#; others 1 each
    CHECK(f[F63_COL_TRANS] == 3 + 9);
    // rows 21..23: row 21 "#........." = 1 (#->.) + 1 (.->wall) = 2; row 22 empty = 2; row 23 = 2
    CHECK(f[F63_ROW_TRANS] == 6);
}
void test_feat63_tetris_ready_and_well_blocked(void) {
    bool occ[10][24];
    double f[F63_COUNT];
    const char *r[] = {
        "#####.....",
        "#####..###",
        "######.###",
        "######.###",
        "######.###",
        "######.###",
    };
    rows(occ, r, 6);
    feats(occ, f);
    CHECK(f[F63_TETRIS_READY] == 4);
    CHECK(f[F63_WELL_BLOCKED] == 0);
    const char *b[] = {
        "######.###",
        "######.###",
        "#######...",
        "######.###",
        "######.###",
    };
    rows(occ, b, 5);
    feats(occ, f);
    CHECK(f[F63_WELL_BLOCKED] == 1);
    CHECK(f[F63_TETRIS_READY] == 4);
}
void test_feat63_context_features(void) {
    bool occ[10][24];
    memset(occ, 0, sizeof(occ));
    int q[3] = { MinoI, MinoO, MinoI };
    Feat63Ctx ctx = { .placedType = MinoT, .linesCleared = 4, .queue = q, .queueLen = 3, .holdType = MinoI };
    double f[F63_COUNT];
    feat63Compute((const bool (*)[24])occ, &ctx, f);
    CHECK(f[F63_I_VISIBLE] == 3);
    CHECK(f[F63_CLEAR_TETRIS] == 1 && f[F63_CLEAR_NONTETRIS] == 0);
    CHECK(f[F63_BOX_BONUS] == 0);   // no `before` board
    ctx.linesCleared = 2;
    ctx.holdType = -1;
    feat63Compute((const bool (*)[24])occ, &ctx, f);
    CHECK(f[F63_CLEAR_TETRIS] == 0 && f[F63_CLEAR_NONTETRIS] == 2);
    CHECK(f[F63_I_VISIBLE] == 2);
    double w[F63_COUNT];
    feat63DefaultWeights(w);
    CHECK(feat63RewardDot(w, f) == w[F63_CLEAR_NONTETRIS] * 2);
    CHECK(feat63IsReward(F63_BOX_BONUS) && feat63IsReward(F63_CLEAR_TETRIS) && !feat63IsReward(F63_HOLES));
}
void test_feat63_well_rule(void) {
    const int vI[4][2] = { { 6, 20 }, { 6, 21 }, { 6, 22 }, { 6, 23 } };
    const int hI[4][2] = { { 3, 23 }, { 4, 23 }, { 5, 23 }, { 6, 23 } };
    const int o[4][2] = { { 5, 22 }, { 6, 22 }, { 5, 23 }, { 6, 23 } };
    const int t[4][2] = { { 7, 23 }, { 8, 23 }, { 9, 23 }, { 8, 22 } };
    CHECK(feat63PlacementLegal(vI, MinoI));
    CHECK(!feat63PlacementLegal(vI, MinoL));
    CHECK(!feat63PlacementLegal(hI, MinoI));
    CHECK(!feat63PlacementLegal(o, MinoO));
    CHECK(feat63PlacementLegal(t, MinoT));
}
// Places `type` by straight drops at every rotation/column of the right block
// and reports whether any of them earns the box bonus with `next` coming.
static bool anyBoxBonus(GameState *gs, int type, int n1, int n2, bool rightOnly, bool *anyLeft) {
    bool found = false;
    *anyLeft = false;
    for (int r = 0; r < 4; r++)
        for (int ax = 0; ax < 10; ax++) {
            bool before[10][24], after[10][24];
            memset(before, 0, sizeof(before));
            memcpy(after, before, sizeof(after));
            int cells[4][2], lines, landing, restY;
            bool tspin;
            botPieceCells(gs, (MinoType)type, r, cells);
            if (!botSimulatePlacement(after, 10, 24, cells, ax, false, &lines, &landing, &tspin, &restY)) continue;
            Feat63Ctx ctx = { .before = (const bool (*)[24])before, .placedType = type, .linesCleared = lines,
                              .queue = (int[]){ n1, n2 }, .queueLen = 2, .holdType = -1 };
            int minX = 9;
            for (int i = 0; i < 4; i++) {
                ctx.placed[i][0] = ax + cells[i][0];
                ctx.placed[i][1] = restY + cells[i][1];
                if (ctx.placed[i][0] < minX) minX = ctx.placed[i][0];
            }
            double f[F63_COUNT];
            feat63Compute((const bool (*)[24])after, &ctx, f);
            if (f[F63_BOX_BONUS] > 0) {
                if (minX >= 7) found = true;
                else *anyLeft = true;
            }
        }
    (void)rightOnly;
    return found;
}
void test_feat63_box_bonus(void) {
    GameState *gs = makeTestGame();
    bool left;
    CHECK(anyBoxBonus(gs, MinoJ, MinoO, MinoL, true, &left));   // JOL
    CHECK(!left);
    CHECK(anyBoxBonus(gs, MinoI, MinoO, MinoO, true, &left));   // IOO: vertical I + two O
    CHECK(!anyBoxBonus(gs, MinoT, MinoO, MinoL, true, &left));  // not on the list
    CHECK(!anyBoxBonus(gs, MinoJ, MinoL, MinoO, true, &left));  // JLO: listed only as JOL/LOJ
    CHECK(feat63BoxListed(MinoJ, MinoS, MinoL) && !feat63BoxListed(MinoL, MinoS, MinoJ));
    freeTestGame(gs);
}
// The user's list, checked two ways: plain hard drops into the box, and any
// SRS-reachable resting placement (the game's own BFS, botplan.c) on a board
// whose left block is flat at the box's height, the well empty.
static bool srsBoxFill(GameState *gs, bool occ[10][24], const int *types, int n) {
    if (n == 0) {
        for (int x = 7; x < 10; x++)
            for (int y = 20; y < 24; y++) if (!occ[x][y]) return false;
        return true;
    }
    for (int r = 0; r < 4; r++)
        for (int x = 5; x < 12; x++)
            for (int y = 16; y < 27; y++) {
                int c[4][2];
                botPlanCells(gs, types[0], r, x, y, c);
                bool inBox = true, below = false;
                for (int i = 0; i < 4 && inBox; i++) {
                    inBox = c[i][0] >= 7 && c[i][0] <= 9 && c[i][1] >= 20 && c[i][1] <= 23 && !occ[c[i][0]][c[i][1]];
                }
                if (!inBox) continue;
                for (int i = 0; i < 4; i++) below |= c[i][1] == 23 || occ[c[i][0]][c[i][1] + 1];
                if (!below) continue;
                int moves[PLAN_MAX_PATH], cnt = 0;
                int spawnY = types[0] == MinoI ? 1 : 2;
                if (!botPlanFindPath(gs, (const bool (*)[24])occ, types[0], 0, 4, spawnY, c, moves, &cnt)) continue;
                for (int i = 0; i < 4; i++) occ[c[i][0]][c[i][1]] = true;
                bool ok = srsBoxFill(gs, occ, types + 1, n - 1);
                for (int i = 0; i < 4; i++) occ[c[i][0]][c[i][1]] = false;
                if (ok) return true;
            }
    return false;
}
void test_feat63_box_list_verification(void) {
    static const char *const LIST[] = { "JSL", "LZJ", "LOJ", "JOL", "LSL", "JZJ", "JJO", "LLO", "IOO", "IJJ", "ILL" };
    GameState *gs = makeTestGame();
    char drop[128] = "", srs[128] = "", none[128] = "";
    for (int i = 0; i < 11; i++) {
        int t[3];
        for (int k = 0; k < 3; k++) t[k] = (int)(strchr("IOTLJSZ", LIST[i][k]) - "IOTLJSZ");
        CHECK(feat63BoxListed(t[0], t[1], t[2]));
        bool d = feat63BoxStraightDrop(t[0], t[1], t[2]);
        bool occ[10][24];
        memset(occ, 0, sizeof(occ));
        for (int x = 0; x < 6; x++)
            for (int y = 20; y < 24; y++) occ[x][y] = true;
        bool s = srsBoxFill(gs, occ, t, 3);
        CHECK(!d || s);   // a hard drop is always SRS-reachable
        strcat(d ? drop : s ? srs : none, LIST[i]);
        strcat(d ? drop : s ? srs : none, " ");
    }
    printf("  box combos by hard drop: %s| SRS only: %s| impossible: %s\n", drop, srs, none);
    freeTestGame(gs);
}
void test_feat63_weight_files(void) {
    double w[F63_COUNT], d[F63_COUNT];
    feat63DefaultWeights(d);
    memcpy(w, d, sizeof(w));
    int unknown = 0;
    int n = feat63ParseWeights("# comment\nholes -12.5  # trailing\n\nbogus 3\nclear_tetris 20\n", w, &unknown);
    CHECK(n == 2 && unknown == 1);
    CHECK(w[F63_HOLES] == -12.5 && w[F63_CLEAR_TETRIS] == 20 && w[F63_STAIRS] == d[F63_STAIRS]);
    const char *path = "/tmp/tetorisu_test_feat63_weights.txt";
    CHECK(feat63SaveWeights(path, w, "line one\nline two"));
    double back[F63_COUNT];
    memset(back, 0, sizeof(back));
    CHECK(feat63LoadWeights(path, back) == F63_COUNT);
    for (int i = 0; i < F63_COUNT; i++) CHECK(fabs(back[i] - w[i]) < 1e-9 * (1 + fabs(w[i])));
    remove(path);
    CHECK(feat63LoadWeights("/tmp/tetorisu_no_such_weights.txt", back) == -1);
    // the shipped file names every feature
    double shipped[F63_COUNT];
    CHECK(feat63LoadWeights(F63_WEIGHTS_PATH, shipped) == F63_COUNT);
    for (int i = 0; i < F63_COUNT; i++) CHECK(strcmp(feat63Name(i), "?") != 0);
}
// The learned bot plays a seeded game: no non-I piece ever touches the well,
// it never tops out in 150 pieces, and it scores Tetrises.
void test_feat63_learned_bot_plays_by_the_well_rule(void) {
    GameState *gs = makeTestGame();
    gs->botMode = 2;
    applyBotPreset(gs, BOT_PRESET_SIX_THREE_LEARNED);
    CHECK(gs->botWeights.strategy == BOT_STRATEGY_SIX_THREE_LEARNED);
    CHECK(gs->botCharacterId == 0);
    CHECK(strcmp(botPresetName(BOT_PRESET_SIX_THREE_LEARNED), "6-3 Learned") == 0);
    CHECK(botPresetCount() == 7);   // not in the menu roster
    CHECK(BOT_PRESET_SIX_THREE_LEARNED >= botPresetCount());
    applyBotDifficulty(gs, 4);
    gs->botWeights.mistakeRate = 0;
    double w[F63_COUNT];
    feat63DefaultWeights(w);
    feat63SetActiveWeights(w);
    resetGame(gs);
    replaySeedBags(gs, 4242);
    freeMino(gs->mino);
    freeMino(gs->ghostMino);
    gs->mino = NULL;
    gs->ghostMino = NULL;
    spawnMinoNoDelete(gs);
    spawnGhostMinoNoDelete(gs);
    updatePreviewCol(gs->previewCol, gs->bags);
    gs->countdown = 0;
    int violations = 0, tetrises = 0;
    for (int i = 0; i < 150 && !gs->dead; i++) {
        int placed = gs->piecesPlaced, lines = gs->linesCleared;
        heuristicBotTick(gs);
        if (gs->piecesPlaced == placed) continue;
        if (gs->linesCleared - lines == 4) tetrises++;
        bool inWell = false;
        for (int c = 0; c < 4; c++) inWell |= gs->lastPlacedCells[c][0] == 6;
        if (inWell && gs->lastPlacedType != MinoI) violations++;
    }
    CHECK(!gs->dead);
    CHECK(violations == 0);
    CHECK(tetrises >= 5);
    freeTestGame(gs);
}
