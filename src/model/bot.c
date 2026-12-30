#include "model/bot.h"
#include "model/fuse.h"
#include "model/tetorisuLogic.h"
#include "model/rotation.h"
#include "model/minos.h"
#include "model/randomizer.h"
#include "model/board.h"
#include "view/block.h"
#include "view/preview.h"
#include "view/hold.h"
#include "shared/settings.h"
#include "shared/definitions.h"
#include "shared/characters.h"
#include "model/abilities.h"
#include "model/combat.h"
#include "model/botplan.h"
#include "model/feat63.h"
#include "model/garbageClear.h"
#include "model/surge.h"
#include "model/botSeries.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
// Presets are playstyles: they set only the evaluation weights and the strategy.
// Speed, search depth, mistakes and garbage reaction come from the difficulty
// step (DIFFICULTIES below), and the multipliers stay at 1.0.
static const char *const PRESET_NAMES[BOT_PRESET_COUNT_ALL] = {
    "All-rounder", "LST Stacker", "4-Wide", "Perfectionist", "6-3 Stacker", "Opener Kid", "Downstacker",
    "6-3 Learned"
};
// W-181/W-230: every playstyle but the All-rounder and the Opener Kid always
// plays one character; those two play none (the bot menu's own stamina values).
// W-341: the Downstacker plays none. Its clears are mostly dig clears, already
// sent at half (W-331), and Jiawei's 0.8 damage on top left it far behind on
// attack in botduel (Lisa's 0.5 defence doubles what it has to dig).
static const int PRESET_CHARACTERS[BOT_PRESET_COUNT_ALL] = {
    0, CHARACTER_LISA, CHARACTER_JIAWEI, CHARACTER_LISA, CHARACTER_LISA, 0, 0, 0
};
#define ALLROUNDER_WEIGHTS \
    .landingHeight = -3.5, .linesCleared = -1.0, .rowTransitions = -3.2, \
    .colTransitions = -9.0, .holes = -8.0, .wellSums = -3.0, \
    .bumpiness = -0.5, .tSpin = 4.0, .tetorisu = 3.0, .perfectClear = 5.0, .combo = 1.0, \
    .attack = 3.0, .tSlot = 2.0
static const BotWeights PRESETS[BOT_PRESET_COUNT_ALL] = {
    // All-rounder: flat stacking with a right well, Tetrises, TSDs when offered.
    { ALLROUNDER_WEIGHTS, .strategy = BOT_STRATEGY_STANDARD },
    // LST Stacker: TKI opener, then L/S/T on the left, J/Z on the right (botplan.c).
    { .landingHeight = -3.0, .linesCleared = -1.0, .rowTransitions = -3.0,
      .colTransitions = -8.0, .holes = -8.0, .wellSums = -2.0,
      .bumpiness = -0.6, .tSpin = 6.0, .tetorisu = 1.0, .perfectClear = 3.0, .combo = 0.5,
      .attack = 3.0, .tSlot = 4.0, .strategy = BOT_STRATEGY_LST },
    // 4-Wide: side 6-4 well; upstacks until danger, then runs the longest combo.
    { .landingHeight = -1.0, .linesCleared = 1.0, .rowTransitions = -1.5,
      .colTransitions = -6.0, .holes = -9.0, .wellSums = 0.0,
      .bumpiness = 0.0, .tSpin = 2.0, .tetorisu = 0.0, .perfectClear = 4.0, .combo = 2.0,
      .attack = 3.0, .tSlot = 0.0, .strategy = BOT_STRATEGY_4WIDE_SIDE },
    // Perfectionist: PCO opener, then PCs from the solver; All-rounder between.
    { ALLROUNDER_WEIGHTS, .strategy = BOT_STRATEGY_PC },
    // 6-3 Stacker: well at x = 6, 6-wide left block, 3-wide right block of 3x4 boxes.
    { .landingHeight = -3.0, .linesCleared = -1.0, .rowTransitions = -3.0,
      .colTransitions = -8.0, .holes = -8.0, .wellSums = -1.0,
      .bumpiness = -0.4, .tSpin = 5.0, .tetorisu = 4.0, .perfectClear = 4.0, .combo = 0.5,
      .attack = 3.0, .tSlot = 3.0, .strategy = BOT_STRATEGY_SIX_THREE },
    // Opener Kid: SDPC or MS2, then DPC; All-rounder once garbage lands.
    { ALLROUNDER_WEIGHTS, .strategy = BOT_STRATEGY_OPENER_KID },
    // Downstacker (W-341): low stack, digs garbage and the lowest hole first,
    // takes any clear; no Tetris well, T-slot or combo bonus (downstackTerm).
    { .landingHeight = -5.0, .linesCleared = 3.0, .rowTransitions = -3.0,
      .colTransitions = -9.0, .holes = -12.0, .wellSums = -2.0,
      .bumpiness = -0.8, .tSpin = 0.0, .tetorisu = 0.0, .perfectClear = 5.0, .combo = 0.0,
      .attack = 1.0, .tSlot = 0.0, .strategy = BOT_STRATEGY_DOWNSTACK },
    // 6-3 Learned (W-251): its own search and feature weights (feat63.c); the
    // fields here only keep the generic code paths sane.
    { ALLROUNDER_WEIGHTS, .strategy = BOT_STRATEGY_SIX_THREE_LEARNED },
};
// Difficulty is skill (FOUR_LOL_GUIDE.md section A, PPT pace). Every step but
// Godmode obeys the bot's stamina. Steps 1-6 sit below every character's cap;
// LST Master plays at the cap itself (regen / STAMINA_COST: 2.0 PPS for the
// default and Lisa, 3.0 for Jiawei) by banking stamina and bursting; Godmode
// cheats (no stamina, the whole queue the bags hold).
// The PPS of the pace steps is the burst rate, twice the cap.
static const BotDifficulty DIFFICULTIES[BOT_DIFFICULTY_COUNT] = {
    //  name          PPS    look hold misdrop garbage noSta pace jitter
    { "Apprentice", 0.40f, 1, 0, 0.12,  0.0,  0, 0, 0.2 },
    { "Student",    0.70f, 2, 1, 0.07,  0.25, 0, 0, 0.2 },
    { "Duelist",    1.00f, 3, 1, 0.04,  0.5,  0, 0, 0.2 },
    { "Adept",      1.30f, 4, 1, 0.025, 0.7,  0, 0, 0.0 },
    { "Mage",       1.60f, 5, 1, 0.015, 0.85, 0, 0, 0.0 },
    { "Archmage",   1.85f, 6, 1, 0.007, 1.0,  0, 0, 0.0 },
    { "LST Master", 0.0f,  6, 1, 0.002, 1.0, 0, 1, 0.0 },
    { "Godmode",    4.00f, 7, 1, 0.0,   1.0, 1, 0, 0.0 },
};
int botPresetCount(void) { return BOT_PRESET_COUNT; }
const char *botPresetName(int preset) {
    if (preset < 0 || preset >= BOT_PRESET_COUNT_ALL) return "?";
    return PRESET_NAMES[preset];
}
int botPresetCharacter(int preset) {
    if (preset < 0 || preset >= BOT_PRESET_COUNT_ALL) return 0;
    return PRESET_CHARACTERS[preset];
}
int botPresetFromLegacy(int oldPreset) {
    // W-139 roster: All-rounder, LST Spinner, Combo Rusher, Cheese Tank,
    // Perfectionist, 4-Wide. Removed styles become the All-rounder.
    static const int MAP[6] = { BOT_PRESET_ALLROUNDER, BOT_PRESET_LST, BOT_PRESET_ALLROUNDER,
                                BOT_PRESET_ALLROUNDER, BOT_PRESET_PERFECTIONIST, BOT_PRESET_4WIDE };
    if (oldPreset < 0 || oldPreset >= 6) return BOT_PRESET_ALLROUNDER;
    return MAP[oldPreset];
}
void applyBotPreset(GameState *gameState, int preset) {
    if (preset < 0 || preset >= BOT_PRESET_COUNT_ALL) return;
    const BotWeights *p = &PRESETS[preset];
    BotWeights *w = &gameState->botWeights;
    w->landingHeight = p->landingHeight;
    w->linesCleared = p->linesCleared;
    w->rowTransitions = p->rowTransitions;
    w->colTransitions = p->colTransitions;
    w->holes = p->holes;
    w->wellSums = p->wellSums;
    w->bumpiness = p->bumpiness;
    w->tSpin = p->tSpin;
    w->tetorisu = p->tetorisu;
    w->perfectClear = p->perfectClear;
    w->combo = p->combo;
    w->attack = p->attack;
    w->strategy = p->strategy;
    w->tSlot = p->tSlot;
    w->damageMultiplier = 1.0;
    w->defenceMultiplier = 1.0;
    gameState->botCharacterId = PRESET_CHARACTERS[preset];
}
int botDifficultyCount(void) { return BOT_DIFFICULTY_COUNT; }
const BotDifficulty *botDifficulty(int level) {
    if (level < 0) level = 0;
    if (level >= BOT_DIFFICULTY_COUNT) level = BOT_DIFFICULTY_COUNT - 1;
    return &DIFFICULTIES[level];
}
const char *botDifficultyName(int level) {
    if (level < 0 || level >= BOT_DIFFICULTY_COUNT) return "?";
    return DIFFICULTIES[level].name;
}
void applyBotDifficulty(GameState *gameState, int level) {
    if (level < 0 || level >= BOT_DIFFICULTY_COUNT) return;
    const BotDifficulty *d = &DIFFICULTIES[level];
    BotWeights *w = &gameState->botWeights;
    w->pps = d->pps;
    w->lookahead = d->lookahead;
    w->allowHold = d->allowHold;
    w->mistakeRate = d->mistakeRate;
    w->garbageReaction = d->garbageReaction;
    w->ignoreStamina = d->ignoreStamina;
    w->staminaPace = d->staminaPace;
    w->thinkJitter = d->thinkJitter;
    if (d->staminaPace) w->pps = 2.0f * (float)w->staminaRegen / STAMINA_COST;
}
float botDifficultyPps(int level, float staminaRegen) {
    const BotDifficulty *d = botDifficulty(level);
    return d->staminaPace ? staminaRegen / STAMINA_COST : d->pps;
}
float botPaceInterval(GameState *gameState) {
    if (gameState->botInterval > 0) return gameState->botInterval;
    return 1.0f / gameState->botWeights.pps;
}
// After each piece: the next gap is 1/pps moved by up to +-thinkJitter, so low
// steps pause unevenly like a person while keeping the same average pace.
static void botNextInterval(GameState *gameState) {
    const BotWeights *w = &gameState->botWeights;
    float base = 1.0f / w->pps;
    if (w->thinkJitter <= 0) { gameState->botInterval = 0; return; }
    float j = (float)w->thinkJitter;
    if (j > base * 0.5f) j = base * 0.5f;
    gameState->botInterval = base + j * (2.0f * (rand() / ((float)RAND_MAX + 1.0f)) - 1.0f);
}
static void boardHeights(Board *board, int width, int heights[10], int *topRow) {
    *topRow = board->yBlocks;
    for (int x = 0; x < width; x++) {
        heights[x] = 0;
        for (int y = 0; y < board->yBlocks; y++) {
            if (getBlock(board, x, y)->occupied) {
                heights[x] = board->yBlocks - y;
                if (y < *topRow) *topRow = y;
                break;
            }
        }
    }
}
#define BOT_ZEN_MIN_STACK 6   // rows of stack before the bot starts Zen
void botUseAbilities(GameState *gameState) {
    if (gameState == NULL || !characterHasAbilities(gameState->characterId) || gameState->dead || gameState->countdown > 0 ||
        gameState->abilitiesManual)
        return;
    AbilityPolicy pol;
    getAbilityPolicy(gameState->characterId, &pol);
    Board *board = gameState->boards->leftBoard;
    int width = board->xBlocks;
    if (width > 10) width = 10;
    int heights[10] = {0};
    int topRow = board->yBlocks;
    boardHeights(board, width, heights, &topRow);
    bool danger = topRow < BUFFER_ROWS + pol.dangerRows;
    bool garbageIncoming = gameState->linesToRecieve > 0 &&
                           gameState->garbageTimer <= pol.garbageWindow;
    bool panic = danger || garbageIncoming;
    // W-350: no A for bots: Undo and Foresight are no help to an AI (SPEC, docs/BOTS.md)
    if (pol.useS && gameState->abilityCharge >= abilityBaseCost(gameState->characterId, 1) + pol.chargeS) {
        if (gameState->characterId == CHARACTER_LISA) {
            bool tSoon = gameState->mino != NULL && gameState->mino->minoType == MinoT;
            for (int i = 0; i < 3 && !tSoon; i++)
                if (peekBag(gameState->bags, i) == MinoT) tSoon = true;
            if (tSoon && gameState->cooldownS <= 0) tryAbility(gameState, 1);
        }
    }
    // W-300 Zen: zen lines raise the floor and the stack does not come down
    // while it runs, so the bot banks lines while it is safe and releases when
    // it gets into trouble (or the zen lines take half the field).
    if (gameState->characterId == CHARACTER_JIAWEI && pol.useD) {
        if (gameState->zoneActive) {
            int fieldRows = board->yBlocks - BUFFER_ROWS;
            bool half = gameState->zoneLines * 2 >= fieldRows;
            if ((panic && gameState->zoneLines >= 2) || (danger && gameState->zoneLines >= 1) || half)
                tryAbility(gameState, 2);
        } else if (!panic && gameState->abilityCharge >= ZEN_COST + pol.chargeD &&
                   board->yBlocks - topRow >= BOT_ZEN_MIN_STACK) {
            tryAbility(gameState, 2);   // something to bank, still safe
        }
        return;
    }
    if (pol.useD && gameState->abilityCharge >= abilityBaseCost(gameState->characterId, 2) + pol.chargeD) {
        if (!panic) return;
        if (gameState->characterId == CHARACTER_LISA) tryAbility(gameState, 2);
    }
}
static void computePieceCells(GameState *gameState, MinoType type, int rotation, int cells[4][2]) {
    Board *scratch = createBoard(gameState->settings);
    Mino *m;
    switch (type) {
        case MinoI: m = spawnI(scratch); break;
        case MinoO: m = spawnO(scratch); break;
        case MinoT: m = spawnT(scratch); break;
        case MinoL: m = spawnL(scratch); break;
        case MinoJ: m = spawnJ(scratch); break;
        case MinoS: m = spawnS(scratch); break;
        default:    m = spawnZ(scratch); break;
    }
    for (int i = 0; i < rotation; i++) {
        switch (type) {
            case MinoJ: rotateRightMinoJ(m); break;
            case MinoL: rotateRightMinoL(m); break;
            case MinoT: rotateRightMinoT(m); break;
            case MinoS: rotateRightMinoS(m); break;
            case MinoZ: rotateRightMinoZ(m); break;
            case MinoI: rotateRightMinoI(m); break;
            default: break;
        }
        m->rotation = (Rotation)((m->rotation + 1) % 4);
    }
    Block *blocks[4] = { m->anchor, m->block1, m->block2, m->block3 };
    for (int i = 0; i < 4; i++) {
        cells[i][0] = blocks[i]->x - m->anchor->x;
        cells[i][1] = blocks[i]->y - m->anchor->y;
    }
    freeMino(m);
    freeBoard(scratch);
}
// Shapes are offsets from the anchor, so they never change: build each once.
static int g_pieceCells[7][4][4][2];
static bool g_pieceCellsReady[7];
void botPieceCells(GameState *gameState, MinoType type, int rotation, int cells[4][2]) {
    int t = (type >= MinoI && type <= MinoZ) ? (int)type : (int)MinoZ;
    if (!g_pieceCellsReady[t]) {
        for (int r = 0; r < 4; r++) computePieceCells(gameState, (MinoType)t, r, g_pieceCells[t][r]);
        g_pieceCellsReady[t] = true;
    }
    memcpy(cells, g_pieceCells[t][rotation & 3], sizeof(g_pieceCells[t][0]));
}
// Per-tick strategy context (W-183..W-185), set by heuristicBotTick before
// the search and read by the playstyle terms. One search runs at a time.
static struct {
    int fwCombo;          // 4-wide: 1 = downstack (combo) phase, 0 = upstack
    bool calm;            // stack below the danger line: playstyle rules are strict
    bool lstForced;       // LST: the current L/S has a left-side spot, so no hold
    signed char types[10][24]; // piece type of each cell on the live board, -1 none
    bool garbageRow[24];  // W-331: the live board's garbage rows
} g_ctx = { 0, true, false, {{0}}, {0} };
// The cells of the last simulated placement, before any line clear.
static int g_placed[4][2];
// Strategy hook for 4-wide (W-185): upstack with the 4-column well open until
// the tower plus the pending garbage reaches FW_DANGER rows, then downstack
// for the longest combo (comboSearch below) until the run breaks.
// Upstack: raise the non-well columns evenly, keep at most 3 cells (the combo
// residue) in the well, and never clear. Combo: keep the residue at 3 and
// never overfill the well.
#define FW_DANGER 14
static double fourWideTerm(bool occ[10][24], int width, int height, const int heights[10],
                           int combo, int strategy) {
    if (strategy != BOT_STRATEGY_4WIDE_SIDE && strategy != BOT_STRATEGY_4WIDE_CENTER) return 0.0;
    if (width < 8) return 0.0;
    int wellLeft = strategy == BOT_STRATEGY_4WIDE_CENTER ? (width - 4) / 2 : width - 4;
    int minStack = height, stackBump = 0, prev = -1;
    for (int x = 0; x < width; x++) {
        if (x >= wellLeft && x < wellLeft + 4) { prev = -1; continue; }
        if (heights[x] < minStack) minStack = heights[x];
        if (prev >= 0) stackBump += heights[x] > prev ? heights[x] - prev : prev - heights[x];
        prev = heights[x];
    }
    int stackTop = height - minStack, residue = 0, overflow = 0;
    for (int x = wellLeft; x < wellLeft + 4; x++)
        for (int y = 0; y < height; y++)
            if (occ[x][y]) { if (y >= stackTop) residue++; else overflow++; }
    if (g_ctx.fwCombo) {
        int off = residue - 3;
        if (off < 0) off = -off;
        return -4.0 * off - 8.0 * overflow - 0.5 * stackBump + (combo > 0 ? 6.0 : -10.0);
    }
    int extra = residue + overflow - 3;
    if (extra < 0) extra = 0;
    int missing = 3 - residue < 0 ? 0 : 3 - residue;   // the 3 residuals the first combo piece needs
    return 2.0 * minStack - 6.0 * extra - 2.0 * missing - 1.0 * stackBump - (combo > 0 ? 200.0 : 0.0);
}
static int iabs(int v) { return v < 0 ? -v : v; }
// 6-3 (W-184, STACKING_RULES.md 2): the well is column 6, kept open and up to
// 4 deep; the 3-wide right block stays flat (3x4 boxes); the left block keeps
// within 2 rows of column 5.
static double sixThreeTerm(int width, const int heights[10], int strategy) {
    if (strategy != BOT_STRATEGY_SIX_THREE || width != 10) return 0.0;
    int side = heights[5] < heights[7] ? heights[5] : heights[7];
    int depth = side - heights[6];
    double s = depth >= 0 ? 1.5 * (depth > 4 ? 4 : depth) : 5.0 * depth;
    s -= 1.0 * (iabs(heights[7] - heights[8]) + iabs(heights[8] - heights[9]));
    for (int x = 0; x < 5; x++) {
        int e = iabs(heights[x] - heights[5]) - 2;
        if (e > 0) s -= 1.5 * e;
    }
    return s;
}
// LST (W-183, STACKING_RULES.md 1.2.7): the right side (J/Z) stays flat; a
// step of 3 or more there is the run-killer the guide warns about.
static double lstGridTerm(int width, const int heights[10], int strategy) {
    if (strategy != BOT_STRATEGY_LST || width != 10) return 0.0;
    double s = 0.0;
    for (int x = 5; x < 9; x++) {
        int d = iabs(heights[x + 1] - heights[x]);
        s -= 0.5 * d + (d >= 3 ? 4.0 : 0.0);
    }
    return s;
}
// T-slot setups (FOUR_LOL_GUIDE.md B, "LST Spinner"): a T-down cavity with its
// wings supported, one overhang, the centre column open above and the other
// side open for the tuck. Worth the lines a T-spin there would clear now (0-2);
// the best slot on the board counts.
static int tSlotLines(bool occ[10][24], int width, int height, const int heights[10]) {
    int best = -1;
    for (int y = 1; y + 1 < height; y++) {
        int emptyMid = 0, emptyLow = 0;
        bool rowsCounted = false;
        for (int x = 1; x + 1 < width; x++) {
            if (occ[x][y] || occ[x][y + 1] || occ[x - 1][y] || occ[x + 1][y]) continue;
            if (!occ[x - 1][y + 1] || !occ[x + 1][y + 1]) continue;
            bool ovL = occ[x - 1][y - 1], ovR = occ[x + 1][y - 1];
            if (ovL == ovR) continue;
            int open = ovL ? x + 1 : x - 1;
            if (height - heights[x] < y + 2 || height - heights[open] != y + 1) continue;
            if (!rowsCounted) {
                for (int i = 0; i < width; i++) { emptyMid += !occ[i][y]; emptyLow += !occ[i][y + 1]; }
                rowsCounted = true;
            }
            int lines = (emptyMid == 3) + (emptyLow == 1);
            if (lines > best) best = lines;
        }
    }
    return best;
}
// A recognised slot's overhang covers one empty cell: that hole and its two
// column transitions are the setup, not damage, so their penalty is refunded.
static double tSlotTerm(bool occ[10][24], int width, int height, const int heights[10], const BotWeights *wt) {
    if (wt->tSlot <= 0) return 0.0;
    int lines = tSlotLines(occ, width, height, heights);
    if (lines < 0) return 0.0;
    return wt->tSlot * (1 + lines) - wt->holes - 2.0 * wt->colTransitions;
}
// Downstacker (W-341): the stack's total height costs, every filled cell over
// a hole (its cover) costs, the cover over the lowest hole costs twice, and
// each row with a hole in it costs, so the cheapest boards are low and dug out.
#define DS_HEIGHT_W 0.4
#define DS_COVER_W 1.5
#define DS_LOWEST_COVER_W 1.5
#define DS_HOLE_ROW_W 3.0
static double downstackTerm(bool occ[10][24], int width, int height, const int heights[10], int strategy) {
    if (strategy != BOT_STRATEGY_DOWNSTACK) return 0.0;
    int total = 0, cover = 0, holeRows = 0, lowestRow = -1, lowestCover = 0;
    bool rowHole[24] = { false };
    for (int x = 0; x < width; x++) {
        total += heights[x];
        int above = 0;
        for (int y = height - heights[x]; y < height; y++) {
            if (occ[x][y]) { above++; continue; }
            cover += above;
            rowHole[y] = true;
            if (y > lowestRow || (y == lowestRow && above > lowestCover)) { lowestRow = y; lowestCover = above; }
        }
    }
    for (int y = 0; y < height && y < 24; y++) holeRows += rowHole[y];
    return -DS_HEIGHT_W * total - DS_COVER_W * cover - DS_LOWEST_COVER_W * lowestCover - DS_HOLE_ROW_W * holeRows;
}
double botEvaluateGrid(bool occ[10][24], int width, int height,
                       int linesCleared, int landingHeight, bool tSpin,
                       int combo, const BotWeights *wt) {
    int holes = 0, rowTransitions = 0, colTransitions = 0, wellSums = 0;
    int heights[10] = {0}, maxHeight = 0;
    // Empty cells above a column's top add exactly one column transition, and
    // an empty row adds exactly two row transitions, so only the stack is scanned.
    for (int x = 0; x < width; x++) {
        int top = 0;
        while (top < height && !occ[x][top]) top++;
        heights[x] = height - top;
        if (heights[x] > maxHeight) maxHeight = heights[x];
        bool prev = top == 0;
        if (top > 0) colTransitions++;
        for (int y = top; y < height; y++) {
            if (occ[x][y] != prev) colTransitions++;
            prev = occ[x][y];
            if (!occ[x][y]) holes++;
        }
        if (!occ[x][height - 1]) colTransitions++;
    }
    // The main well: the lowest column (ties to the right). Bumpiness and well
    // sums skip it, and its depth up to 4 counts as Tetris readiness instead.
    int wellCol = 0;
    for (int x = 1; x < width; x++) if (heights[x] <= heights[wellCol]) wellCol = x;
    if (wt->strategy == BOT_STRATEGY_SIX_THREE && width == 10) wellCol = 6;   // W-184
    int wellDepth = 0;
    {
        int l = wellCol > 0 ? heights[wellCol - 1] : height;
        int r = wellCol < width - 1 ? heights[wellCol + 1] : height;
        wellDepth = (l < r ? l : r) - heights[wellCol];
        if (wellDepth > 4) wellDepth = 4;
    }
    int bumpiness = 0;
    for (int x = 1; x < width; x++) {
        if (x == wellCol || x - 1 == wellCol) continue;
        int d = heights[x] - heights[x - 1];
        bumpiness += d < 0 ? -d : d;
    }
    int stackTop = height - maxHeight;
    rowTransitions = 2 * stackTop;
    for (int y = stackTop; y < height; y++) {
        bool prev = true;
        for (int x = 0; x < width; x++) {
            if (x == wellCol) continue;
            if (occ[x][y] != prev) rowTransitions++;
            prev = occ[x][y];
        }
        if (!prev) rowTransitions++;
    }
    for (int x = 0; x < width; x++) {
        int leftH = x > 0 ? heights[x - 1] : 0;
        int rightH = x < width - 1 ? heights[x + 1] : 0;
        int well = heights[x];
        int depth = (leftH > well ? leftH : well) - well;
        if (x != wellCol && x > 0 && x < width - 1 && leftH > well && rightH > well) {
            for (int d = 1; d <= depth; d++) wellSums += d;
        }
    }
    bool perfectClear = linesCleared > 0 && maxHeight == 0;
    // Survival, the same for every playstyle: past half the visible field the
    // stack height costs quadratically, so waiting on an I or a T never tops out.
    // The 4-wide upstack is the exception: it builds to FW_DANGER on purpose.
    int over = maxHeight - (height - BUFFER_ROWS) / 2;
    bool upstack = (wt->strategy == BOT_STRATEGY_4WIDE_SIDE || wt->strategy == BOT_STRATEGY_4WIDE_CENTER)
                   && !g_ctx.fwCombo && maxHeight < FW_DANGER;
    double danger = over > 0 && !upstack ? -1.5 * over * over : 0.0;
    return danger + wt->landingHeight * landingHeight
           + wt->linesCleared * linesCleared
           + wt->rowTransitions * rowTransitions
           + wt->colTransitions * colTransitions
           + wt->holes * holes
           + wt->wellSums * wellSums
           + wt->bumpiness * bumpiness
           + (tSpin ? wt->tSpin * (1 + linesCleared) : 0.0)
           + (linesCleared == 4 ? wt->tetorisu : 0.0)
           + wt->tetorisu * 0.25 * wellDepth
           + (perfectClear ? wt->perfectClear : 0.0)
           + wt->combo * combo
           + wt->attack * attackLines(linesCleared, tSpin ? SPIN_FULL : SPIN_NONE, perfectClear, combo, 1.0)
           + fourWideTerm(occ, width, height, heights, combo, wt->strategy)
           + sixThreeTerm(width, heights, wt->strategy)
           + lstGridTerm(width, heights, wt->strategy)
           + downstackTerm(occ, width, height, heights, wt->strategy)
           + tSlotTerm(occ, width, height, heights, wt);
}
bool botSimulatePlacement(bool occ[10][24], int width, int height,
                         const int cells[4][2], int anchorX, bool isT,
                         int *linesCleared, int *landingHeight, bool *tSpin, int *restYOut) {
    int minY = 0, maxY = 0;
    for (int i = 0; i < 4; i++) {
        if (cells[i][1] < minY) minY = cells[i][1];
        if (cells[i][1] > maxY) maxY = cells[i][1];
    }
    int y = -minY;
    for (int i = 0; i < 4; i++) {
        int x = anchorX + cells[i][0];
        if (x < 0 || x >= width) return false;
    }
    bool canDrop = true;
    while (canDrop) {
        for (int i = 0; i < 4; i++) {
            int x = anchorX + cells[i][0];
            int ny = y + 1 + cells[i][1];
            if (ny >= height || occ[x][ny]) { canDrop = false; break; }
        }
        if (canDrop) y++;
    }
    for (int i = 0; i < 4; i++) {
        int x = anchorX + cells[i][0];
        int ny = y + cells[i][1];
        if (ny < 0 || ny >= height) return false;
        occ[x][ny] = true;
    }
    *landingHeight = height - (y + maxY);
    if (restYOut != NULL) *restYOut = y;
    *tSpin = false;
    if (isT) {
        int dx[4] = {-1, 1, -1, 1}, dy[4] = {-1, -1, 1, 1};
        int corners = 0;
        for (int i = 0; i < 4; i++) {
            int cx = anchorX + dx[i], cy = y + dy[i];
            if (cx < 0 || cx >= width || cy < 0 || cy >= height || occ[cx][cy]) corners++;
        }
        *tSpin = corners >= 3;
    }
    *linesCleared = 0;
    for (int row = BUFFER_ROWS; row < height; row++) {
        bool full = true;
        for (int x = 0; x < width; x++) if (!occ[x][row]) { full = false; break; }
        if (full) {
            (*linesCleared)++;
            for (int r = row; r > 0; r--)
                for (int x = 0; x < width; x++) occ[x][r] = occ[x][r - 1];
            for (int x = 0; x < width; x++) occ[x][0] = false;
        }
    }
    return true;
}
// A move is a column and rotation for a straight drop, or that drop followed by
// one rotation at the bottom (spin = +1 clockwise, -1 counter-clockwise). The
// tuck goes through the same SRS kick table the game uses, and only tucks that
// end as a spin (3 of the 4 corners around the anchor filled) are kept, so the
// bot finds real T-spin doubles. Only the T is tucked: every other spin is a
// mini and sends what a plain clear sends (W-133).
typedef struct { int rot, col, spin; } BotMove;
#define BOT_MAX_DEPTH 8
#define BOT_MAX_MOVES 120
#define BEAM_WIDTH 2
static bool cellsFit(bool occ[10][24], int width, int height, const int cells[4][2], int ax, int ay) {
    for (int i = 0; i < 4; i++) {
        int x = ax + cells[i][0], y = ay + cells[i][1];
        if (x < 0 || x >= width || y < 0 || y >= height || occ[x][y]) return false;
    }
    return true;
}
// A piece dropped from above the stack stops where its first cell meets a
// column's top block, so the rest row needs only the column tops.
static void columnTops(bool occ[10][24], int width, int height, int tops[10]) {
    for (int x = 0; x < width; x++) {
        int y = 0;
        while (y < height && !occ[x][y]) y++;
        tops[x] = y;
    }
}
static bool dropRow(const int tops[10], int width, const int cells[4][2], int ax, int *restY) {
    int y = 1 << 20;
    for (int i = 0; i < 4; i++) {
        int x = ax + cells[i][0];
        if (x < 0 || x >= width) return false;
        int r = tops[x] - 1 - cells[i][1];
        if (r < y) y = r;
    }
    int minY = 0;
    for (int i = 0; i < 4; i++) if (cells[i][1] < minY) minY = cells[i][1];
    if (y < -minY) return false;
    *restY = y;
    return true;
}
static int clearFullRows(bool occ[10][24], int width, int height) {
    int lines = 0;
    for (int row = BUFFER_ROWS; row < height; row++) {
        bool full = true;
        for (int x = 0; x < width; x++) if (!occ[x][row]) { full = false; break; }
        if (!full) continue;
        lines++;
        for (int r = row; r > 0; r--)
            for (int x = 0; x < width; x++) occ[x][r] = occ[x][r - 1];
        for (int x = 0; x < width; x++) occ[x][0] = false;
    }
    return lines;
}
// The game's spin tier (evaluateSpin): full when both front corners are filled
// or the last kick test was used, mini when only one front corner is.
static int tuckSpinKind(const bool corner[4], int rot, int kickTest) {
    static const int FRONT[4][2] = { { 0, 1 }, { 1, 3 }, { 2, 3 }, { 0, 2 } };
    int front = corner[FRONT[rot][0]] + corner[FRONT[rot][1]];
    return kickTest == 4 || front != 1 ? SPIN_FULL : SPIN_MINI;
}
static bool simulateTuck(bool occ[10][24], const int tops[10], int width, int height, int type, BotMove m,
                         int *lines, int *landing, int *spinKind) {
    int from[4][2], to[4][2];
    memcpy(from, g_pieceCells[type][m.rot], sizeof(from));
    int r1 = (m.rot + (m.spin > 0 ? 1 : 3)) % 4;
    memcpy(to, g_pieceCells[type][r1], sizeof(to));
    int y = 0;
    if (!dropRow(tops, width, from, m.col, &y)) return false;
    const int (*kicks)[2] = KICKS_JLSTZ[m.rot][r1];
    int ax = 0, ay = 0, test = 0;
    for (; test < 5; test++) {
        ax = m.col + kicks[test][0];
        ay = y - kicks[test][1];
        if (cellsFit(occ, width, height, to, ax, ay)) break;
    }
    if (test == 5) return false;
    while (cellsFit(occ, width, height, to, ax, ay + 1)) ay++;
    int corners = 0;
    bool corner[4];
    const int dx[4] = { -1, 1, -1, 1 }, dy[4] = { -1, -1, 1, 1 };
    for (int i = 0; i < 4; i++) {
        int cx = ax + dx[i], cy = ay + dy[i];
        corner[i] = cx < 0 || cx >= width || cy < 0 || cy >= height || occ[cx][cy];
        corners += corner[i];
    }
    if (corners < 3) return false;
    *spinKind = tuckSpinKind(corner, r1, test);
    int maxY = 0;
    for (int i = 0; i < 4; i++) {
        occ[ax + to[i][0]][ay + to[i][1]] = true;
        g_placed[i][0] = ax + to[i][0];
        g_placed[i][1] = ay + to[i][1];
        if (to[i][1] > maxY) maxY = to[i][1];
    }
    *landing = height - (ay + maxY);
    *lines = clearFullRows(occ, width, height);
    return true;
}
static bool simulateMove(bool occ[10][24], const int tops[10], int width, int height, int type, BotMove m,
                         int *lines, int *landing, int *spinKind) {
    *spinKind = SPIN_NONE;
    if (m.spin != 0) return simulateTuck(occ, tops, width, height, type, m, lines, landing, spinKind);
    const int (*cells)[2] = g_pieceCells[type][m.rot];
    int y = 0;
    if (!dropRow(tops, width, cells, m.col, &y)) return false;
    int maxY = 0;
    for (int i = 0; i < 4; i++) {
        occ[m.col + cells[i][0]][y + cells[i][1]] = true;
        g_placed[i][0] = m.col + cells[i][0];
        g_placed[i][1] = y + cells[i][1];
        if (cells[i][1] > maxY) maxY = cells[i][1];
    }
    *landing = height - (y + maxY);
    *lines = clearFullRows(occ, width, height);
    return true;
}
// Playstyle rules that depend on which piece went where (g_placed). LST
// (W-183): L and S belong on the left (columns 0-4), J and Z on the right, and
// at the root an S or Z resting on one of its own kind (doubling up) is
// welcome. 6-3 (W-184): T and I never go into the 3-wide right block.
static double placementTerm(int strategy, int type, bool root) {
    int minX = 9, maxX = 0;
    for (int i = 0; i < 4; i++) {
        if (g_placed[i][0] < minX) minX = g_placed[i][0];
        if (g_placed[i][0] > maxX) maxX = g_placed[i][0];
    }
    if (strategy == BOT_STRATEGY_LST) {
        bool left = maxX <= 4, right = minX >= 5;
        double s = 0.0;
        if (type == MinoL || type == MinoS) s += left ? 6.0 : right ? -6.0 : -3.0;
        else if (type == MinoJ || type == MinoZ) s += right ? 3.0 : left ? -3.0 : -1.0;
        if (root && (type == MinoS || type == MinoZ)) {
            for (int i = 0; i < 4; i++) {
                int x = g_placed[i][0], y = g_placed[i][1] + 1;
                bool own = false;
                for (int j = 0; j < 4; j++) own |= g_placed[j][0] == x && g_placed[j][1] == y;
                if (!own && y < 24 && g_ctx.types[x][y] == type) { s += 3.0; break; }
            }
        }
        return s;
    }
    if (strategy == BOT_STRATEGY_SIX_THREE && (type == MinoT || type == MinoI) && maxX >= 7) return -60.0;
    return 0.0;
}
static int countHoles(bool occ[10][24], int width, int height, int heights[10]) {
    int holes = 0;
    for (int x = 0; x < width; x++) {
        int top = 0;
        while (top < height && !occ[x][top]) top++;
        heights[x] = height - top;
        for (int y = top; y < height; y++) holes += !occ[x][y];
    }
    return holes;
}
static int generateMoves(int type, int width, BotMove *out) {
    int n = 0;
    int rotations = type == MinoO ? 1 : 4;
    bool tucks = type == MinoT;
    for (int r = 0; r < rotations; r++)
        for (int c = 0; c < width; c++) {
            out[n++] = (BotMove){ r, c, 0 };
            if (tucks) {
                out[n++] = (BotMove){ r, c, 1 };
                out[n++] = (BotMove){ r, c, -1 };
            }
        }
    return n;
}
typedef struct {
    int queue[BOT_MAX_DEPTH];
    int depth;
    int width, height;
    const BotWeights *wt;
} BotSearch;
// The rows the placement just simulated from `occ` (g_placed) clears among
// the rows marked in rows24 (NULL: the bottom `band` rows).
static int placedRowsCleared(bool occ[10][24], int width, int height, const bool *rows24, int band) {
    int rows = 0;
    for (int i = 0; i < 4; i++) {
        int y = g_placed[i][1];
        if (y < 0 || y >= height || y >= 24) continue;
        if (rows24 != NULL ? !rows24[y] : y < height - band) continue;
        bool seen = false;
        for (int j = 0; j < i; j++) seen |= g_placed[j][1] == y;
        if (seen) continue;
        bool full = true;
        for (int x = 0; x < width && full; x++) {
            bool placed = false;
            for (int j = 0; j < 4; j++) placed |= g_placed[j][0] == x && g_placed[j][1] == y;
            full = occ[x][y] || placed;
        }
        rows += full;
    }
    return rows;
}
// W-341: what the Downstacker gets for each garbage row it clears. Garbage
// rises from the floor and no own row ever goes under it, so on every board of
// the search the garbage is the bottom `garbage` rows: the lookahead counts
// its digs too.
#define DS_DIG_BONUS 6.0
static double beamValue(const BotSearch *s, bool occ[10][24], int depth, int combo, int garbage) {
    if (depth >= s->depth) return 0.0;
    int type = s->queue[depth];
    BotMove moves[BOT_MAX_MOVES];
    int n = generateMoves(type, s->width, moves);
    int tops[10];
    columnTops(occ, s->width, s->height, tops);
    double keptScore[BEAM_WIDTH];
    int keptMove[BEAM_WIDTH], keptCombo[BEAM_WIDTH], keptGarbage[BEAM_WIDTH], kept = 0;
    bool dig = s->wt->strategy == BOT_STRATEGY_DOWNSTACK && garbage > 0;
    for (int i = 0; i < n; i++) {
        bool sim[10][24];
        memcpy(sim, occ, sizeof(sim));
        int lines = 0, landing = 0;
        int spin = SPIN_NONE;
        if (!simulateMove(sim, tops, s->width, s->height, type, moves[i], &lines, &landing, &spin)) continue;
        int comboAfter = lines > 0 ? combo + 1 : 0;
        double score = botEvaluateGrid(sim, s->width, s->height, lines, landing, spin == SPIN_FULL,
                                       comboAfter, s->wt)
                     + placementTerm(s->wt->strategy, type, false);
        int dug = dig && lines > 0 ? placedRowsCleared(occ, s->width, s->height, NULL, garbage) : 0;
        score += DS_DIG_BONUS * dug;
        int slot;
        if (kept < BEAM_WIDTH) slot = kept++;
        else if (score > keptScore[BEAM_WIDTH - 1]) slot = BEAM_WIDTH - 1;
        else continue;
        keptScore[slot] = score;
        keptMove[slot] = i;
        keptCombo[slot] = comboAfter;
        keptGarbage[slot] = garbage - dug;
        for (int k = slot; k > 0 && keptScore[k] > keptScore[k - 1]; k--) {
            double ts = keptScore[k]; keptScore[k] = keptScore[k - 1]; keptScore[k - 1] = ts;
            int tm = keptMove[k]; keptMove[k] = keptMove[k - 1]; keptMove[k - 1] = tm;
            int tc = keptCombo[k]; keptCombo[k] = keptCombo[k - 1]; keptCombo[k - 1] = tc;
            int tg = keptGarbage[k]; keptGarbage[k] = keptGarbage[k - 1]; keptGarbage[k - 1] = tg;
        }
    }
    if (kept == 0) return -1e9;
    double best = -1e18;
    for (int k = 0; k < kept; k++) {
        bool sim[10][24];
        memcpy(sim, occ, sizeof(sim));
        int lines = 0, landing = 0;
        int spin = SPIN_NONE;
        simulateMove(sim, tops, s->width, s->height, type, moves[keptMove[k]], &lines, &landing, &spin);
        double total = keptScore[k] + beamValue(s, sim, depth + 1, keptCombo[k], keptGarbage[k]);
        if (total > best) best = total;
    }
    return best;
}
// Incoming garbage: value the lines a clear cancels (1:1 with its attack,
// W-134) and fear the rows that would push the stack into the buffer once the
// rest lands.
static double garbageTerm(const GameState *gameState, const BotWeights *wt, bool sim[10][24],
                          int width, int height, int lines, int spinKind, int combo, double sendMult,
                          int surge) {
    int pending = gameState->linesToRecieve;
    if (pending <= 0 || wt->garbageReaction <= 0) return 0.0;
    bool pc = false;
    if (lines > 0) {
        pc = true;
        for (int x = 0; x < width && pc; x++) pc = !sim[x][height - 1];
    }
    int cancel = attackLines(lines, spinKind, pc, combo, gameState->damageMultiplier * sendMult)
               + (int)floor(surge * gameState->damageMultiplier + 1e-9);   // a released surge cancels too
    if (cancel > pending) cancel = pending;
    int top = 0;
    for (int x = 0; x < width; x++)
        for (int y = 0; y < height; y++)
            if (sim[x][y]) { if (height - y > top) top = height - y; break; }
    int danger = (pending - cancel) + 2 - ((height - BUFFER_ROWS) - top);
    if (danger < 0) danger = 0;
    return wt->garbageReaction * (2.0 * cancel - 8.0 * danger);
}
// W-331 garbage-clear penalty, at the root only (the lookahead keeps no row
// history): how many garbage rows of the live board does the placement just
// simulated from `occ` (g_placed) clear?
static int rootGarbageRowsCleared(bool occ[10][24], int width, int height) {
    return placedRowsCleared(occ, width, height, g_ctx.garbageRow, 0);
}
// What the penalty takes off the attack term botEvaluateGrid gave the clear.
static double garbageClearLoss(const BotWeights *wt, bool sim[10][24], int width, int height,
                               int lines, int spinKind, int combo) {
    if (lines <= 0 || GARBAGE_CLEAR_MULT >= 1.0) return 0.0;
    bool pc = true;
    for (int x = 0; x < width && pc; x++) pc = !sim[x][height - 1];
    int full = attackLines(lines, spinKind == SPIN_FULL ? SPIN_FULL : SPIN_NONE, pc, combo, 1.0);
    int half = attackLines(lines, spinKind == SPIN_FULL ? SPIN_FULL : SPIN_NONE, pc, combo, GARBAGE_CLEAR_MULT);
    return wt->attack * (full - half);
}
// W-330 back-to-back, at the root: a difficult clear (4+ lines or any spin)
// grows the streak, a plain clear breaks it. A streak of N is worth about N + 1
// lines of future surge, so breaking x1-3 (no surge yet) costs that much and
// breaking x4+ trades it for the surge it releases now (about even: the bot
// releases when the clear is worth it anyway, e.g. to cancel garbage, see
// garbageTerm). The 4-wides break on every combo clear by design: off for them.
// Also the surge a break sends, for the cancel in garbageTerm.
static double b2bTerm(const GameState *gameState, const BotWeights *wt, int lines, int spinKind, bool pc,
                      int *surgeOut) {
    *surgeOut = 0;
    if (lines <= 0 || gameState->zoneActive) return 0.0;
    if (wt->strategy == BOT_STRATEGY_4WIDE_SIDE || wt->strategy == BOT_STRATEGY_4WIDE_CENTER) return 0.0;
    bool broke = false;
    int b2b = gameState->b2b;
    int after = b2bAfterClear(b2b, lines, spinKind != SPIN_NONE, pc, &broke);
    // W-341: the Downstacker never plays for the streak; a single that breaks
    // it is as good as any other (the released surge still counts as a cancel).
    if (wt->strategy == BOT_STRATEGY_DOWNSTACK) {
        if (broke) *surgeOut = surgePower(b2b);
        return 0.0;
    }
    if (!broke) return after > b2b ? 0.5 * wt->attack : 0.0;
    int surge = surgePower(b2b);
    *surgeOut = surge;
    return wt->attack * (surge - (b2b + 1));
}
typedef struct {
    BotMove move;
    int holdMode; // 0 play the current piece, 1 swap with hold, 2 stash current and play next
    double score;
} BotCandidate;
static int compareCandidates(const void *a, const void *b) {
    double sa = ((const BotCandidate *)a)->score, sb = ((const BotCandidate *)b)->score;
    return sa < sb ? 1 : sa > sb ? -1 : 0;
}
#define ROOT_BEAM 8
static int peekType(GameState *gameState, int offset) {
    int t = peekBag(gameState->bags, offset);
    return (t < MinoI || t > MinoZ) ? MinoI : t;
}
static int rootCandidates(GameState *gameState, bool occ[10][24], int width, int height,
                          int holdMode, BotCandidate *out) {
    const BotWeights *wt = &gameState->botWeights;
    BotSearch s;
    s.width = width;
    s.height = height;
    s.wt = wt;
    s.depth = wt->lookahead < 1 ? 1 : (wt->lookahead > BOT_MAX_DEPTH ? BOT_MAX_DEPTH : wt->lookahead);
    int next = holdMode == 2 ? 1 : 0;
    int garbageBand = 0;   // the live board's garbage rows, counted up from the floor
    while (garbageBand < height && height - 1 - garbageBand < 24 && g_ctx.garbageRow[height - 1 - garbageBand])
        garbageBand++;
    s.queue[0] = holdMode == 0 ? (int)gameState->mino->minoType
               : holdMode == 1 ? (int)gameState->hold->minoType : peekType(gameState, 0);
    for (int d = 1; d < s.depth; d++) s.queue[d] = peekType(gameState, next + d - 1);
    BotMove moves[BOT_MAX_MOVES];
    int n = generateMoves(s.queue[0], width, moves), count = 0;
    int tops[10];
    columnTops(occ, width, height, tops);
    // LST (W-183): an L or S with a left-side spot that keeps the shape (no new
    // hole, or the hole is a T-slot under its overhang) must take one of those.
    bool lstRule = wt->strategy == BOT_STRATEGY_LST && g_ctx.calm && width == 10 &&
                   (s.queue[0] == MinoL || s.queue[0] == MinoS);
    int heights[10], holesBefore = lstRule ? countHoles(occ, width, height, heights) : 0;
    bool lstOk[BOT_MAX_MOVES];
    int nOk = 0;
    for (int i = 0; i < n; i++) {
        bool sim[10][24];
        memcpy(sim, occ, sizeof(sim));
        int lines = 0, landing = 0;
        int spin = SPIN_NONE;
        if (!simulateMove(sim, tops, width, height, s.queue[0], moves[i], &lines, &landing, &spin)) continue;
        int comboAfter = lines > 0 ? gameState->combo + 1 : 0;
        int dugRows = lines > 0 ? rootGarbageRowsCleared(occ, width, height) : 0;
        bool dig = dugRows > 0 && !gameState->zoneActive;   // Zen banks at full value
        double sendMult = dig ? GARBAGE_CLEAR_MULT : 1.0;
        bool pcAfter = lines > 0;
        for (int x = 0; x < width && pcAfter; x++) pcAfter = !sim[x][height - 1];
        int surge = 0;
        double streak = b2bTerm(gameState, wt, lines, spin, pcAfter, &surge);
        double score = botEvaluateGrid(sim, width, height, lines, landing, spin == SPIN_FULL, comboAfter, wt)
                     + garbageTerm(gameState, wt, sim, width, height, lines, spin, comboAfter, sendMult, surge)
                     + placementTerm(wt->strategy, s.queue[0], true) + streak;
        if (dig) score -= garbageClearLoss(wt, sim, width, height, lines, spin, comboAfter);
        if (wt->strategy == BOT_STRATEGY_DOWNSTACK) score += DS_DIG_BONUS * dugRows;
        lstOk[count] = false;
        if (lstRule) {
            bool left = true;
            for (int c = 0; c < 4; c++) left &= g_placed[c][0] <= 4;
            if (left) {
                int holesAfter = countHoles(sim, width, height, heights);
                lstOk[count] = holesAfter <= holesBefore || tSlotLines(sim, width, height, heights) >= 0;
            }
            nOk += lstOk[count];
        }
        out[count++] = (BotCandidate){ moves[i], holdMode, score };
    }
    if (nOk > 0) {
        for (int i = 0; i < count; i++) if (!lstOk[i]) out[i].score -= 1e5;
        if (holdMode == 0) g_ctx.lstForced = true;
    }
    // Only the best ROOT_BEAM placements get the (expensive) lookahead.
    qsort(out, count, sizeof(BotCandidate), compareCandidates);
    int expand = count < ROOT_BEAM ? count : ROOT_BEAM;
    if (s.depth > 1) {
        for (int i = 0; i < expand; i++) {
            bool sim[10][24];
            memcpy(sim, occ, sizeof(sim));
            int lines = 0, landing = 0;
            int spin = SPIN_NONE;
            simulateMove(sim, tops, width, height, s.queue[0], out[i].move, &lines, &landing, &spin);
            int dug = lines > 0 ? rootGarbageRowsCleared(occ, width, height) : 0;
            out[i].score += beamValue(&s, sim, 1, lines > 0 ? gameState->combo + 1 : 0, garbageBand - dug);
        }
        for (int i = expand; i < count; i++) out[i].score -= 1e6;
    }
    return count;
}
static double botRandom(void) { return rand() / ((double)RAND_MAX + 1.0); }
// Mistakes: with probability mistakeRate take a good-but-not-best placement
// (rank 2 to 5); a quarter of those mistakes are any legal placement at all.
static int pickCandidate(BotCandidate *c, int n, double mistakeRate) {
    qsort(c, n, sizeof(BotCandidate), compareCandidates);
    if (n <= 1 || mistakeRate <= 0 || botRandom() >= mistakeRate) return 0;
    if (botRandom() < 0.25) return rand() % n;
    int worst = n - 1 < 4 ? n - 1 : 4;
    return 1 + rand() % worst;
}
static void applyMove(GameState *gameState, BotMove m) {
    int guard = 0;
    while ((int)gameState->mino->rotation != m.rot && guard++ < 4) rotateRight(gameState);
    guard = 0;
    while (gameState->mino->anchor->x < m.col && guard++ < 12) moveRight(gameState);
    guard = 0;
    while (gameState->mino->anchor->x > m.col && guard++ < 12) moveLeft(gameState);
    if (m.spin != 0) {
        softDrop(gameState);
        if (m.spin > 0) rotateRight(gameState);
        else rotateLeft(gameState);
    }
    spawnMino(gameState);
}
// 4-wide combo phase (W-185, STACKING_RULES.md 3.4): a depth-first search
// over the visible queue and hold for the longest run of consecutive clears,
// branching on the COMBO_BRANCH best clearing placements at each piece. Ties
// go to the better board at the end of the run. Returns the run length and
// the first move (with its hold mode); 0 when no placement clears.
#define COMBO_BRANCH 3
#define COMBO_MAX_QUEUE 7
typedef struct { int type, nqi, nhold, mode; } ComboOpt;
typedef struct { BotMove move; int opt; double score; } ComboPick;
typedef struct {
    int queue[COMBO_MAX_QUEUE];
    int qlen;
    bool canHold;
    int width, height;
    const BotWeights *wt;
    long nodes;
} ComboSearch;
static int comboDfs(ComboSearch *cs, bool occ[10][24], int qi, int holdT, int combo,
                    double *leafScore, BotCandidate *first) {
    *leafScore = 0.0;
    if (qi >= cs->qlen || cs->nodes > 200000) return 0;
    ComboOpt opt[2];
    int no = 0;
    opt[no++] = (ComboOpt){ cs->queue[qi], qi + 1, holdT, 0 };
    if (cs->canHold) {
        if (holdT >= 0 && holdT != cs->queue[qi]) opt[no++] = (ComboOpt){ holdT, qi + 1, cs->queue[qi], 1 };
        else if (holdT < 0 && qi + 1 < cs->qlen && cs->queue[qi + 1] != cs->queue[qi])
            opt[no++] = (ComboOpt){ cs->queue[qi + 1], qi + 2, cs->queue[qi], 2 };
    }
    ComboPick top[COMBO_BRANCH];
    int kept = 0;
    for (int o = 0; o < no; o++) {
        BotMove moves[BOT_MAX_MOVES];
        int n = generateMoves(opt[o].type, cs->width, moves);
        int tops[10];
        columnTops(occ, cs->width, cs->height, tops);
        for (int i = 0; i < n; i++) {
            bool sim[10][24];
            memcpy(sim, occ, sizeof(sim));
            int lines = 0, landing = 0, spin = SPIN_NONE;
            cs->nodes++;
            if (!simulateMove(sim, tops, cs->width, cs->height, opt[o].type, moves[i], &lines, &landing, &spin)) continue;
            if (lines == 0) continue;
            double sc = botEvaluateGrid(sim, cs->width, cs->height, lines, landing, spin == SPIN_FULL,
                                        combo + 1, cs->wt);
            int slot;
            if (kept < COMBO_BRANCH) slot = kept++;
            else if (sc > top[COMBO_BRANCH - 1].score) slot = COMBO_BRANCH - 1;
            else continue;
            top[slot].move = moves[i]; top[slot].opt = o; top[slot].score = sc;
            for (int k = slot; k > 0 && top[k].score > top[k - 1].score; k--) {
                ComboPick t = top[k]; top[k] = top[k - 1]; top[k - 1] = t;
            }
        }
    }
    int best = 0;
    double bestLeaf = -1e18;
    for (int k = 0; k < kept; k++) {
        bool sim[10][24];
        memcpy(sim, occ, sizeof(sim));
        int tops[10], lines = 0, landing = 0, spin = SPIN_NONE;
        columnTops(sim, cs->width, cs->height, tops);
        const ComboOpt *op = &opt[top[k].opt];
        simulateMove(sim, tops, cs->width, cs->height, op->type, top[k].move, &lines, &landing, &spin);
        double leaf;
        int len = 1 + comboDfs(cs, sim, op->nqi, op->nhold, combo + 1, &leaf, NULL);
        if (len == 1) leaf = top[k].score;
        if (len > best || (len == best && leaf > bestLeaf)) {
            best = len;
            bestLeaf = leaf;
            if (first != NULL) *first = (BotCandidate){ top[k].move, op->mode, leaf };
        }
    }
    *leafScore = bestLeaf;
    return best;
}
static int comboSearch(GameState *gameState, bool occ[10][24], int width, int height, BotCandidate *first) {
    ComboSearch cs = { .width = width, .height = height, .wt = &gameState->botWeights, .nodes = 0 };
    cs.queue[0] = (int)gameState->mino->minoType;
    cs.qlen = 1 + botPlanVisibleQueue(gameState, cs.queue + 1, COMBO_MAX_QUEUE - 1);
    cs.canHold = gameState->botWeights.allowHold && gameState->allowHold;
    int holdT = gameState->hold->hasMino ? (int)gameState->hold->minoType : -1;
    double leaf;
    return comboDfs(&cs, occ, 0, holdT, gameState->combo, &leaf, first);
}
// Fills g_ctx for this tick: the 4-wide phase, the danger line and the piece
// type of every cell (from the block colours; garbage and unknown are -1).
static void setStrategyContext(GameState *gameState, bool occ[10][24], int width, int height) {
    const BotWeights *wt = &gameState->botWeights;
    int maxH = 0, towerH = 0;
    bool fw = wt->strategy == BOT_STRATEGY_4WIDE_SIDE || wt->strategy == BOT_STRATEGY_4WIDE_CENTER;
    int wellLeft = wt->strategy == BOT_STRATEGY_4WIDE_CENTER ? (width - 4) / 2 : width - 4;
    for (int x = 0; x < width; x++) {
        int top = 0;
        while (top < height && !occ[x][top]) top++;
        int h = height - top;
        if (h > maxH) maxH = h;
        if (!(x >= wellLeft && x < wellLeft + 4) && h > towerH) towerH = h;
    }
    int pending = gameState->linesToRecieve > 0 ? gameState->linesToRecieve : 0;
    // W-300: in Zen the 4-wide runs its combo at once, so the towers sink
    // into zen lines instead of waiting for danger
    g_ctx.fwCombo = fw && (gameState->combo > 0 || towerH + pending >= FW_DANGER || gameState->zoneActive);
    g_ctx.calm = maxH + pending < (height - BUFFER_ROWS) - 6;
    g_ctx.lstForced = false;
    Color colors[7];
    for (int t = 0; t < 7; t++) colors[t] = getMinoColor((MinoType)t);
    Board *board = gameState->boards->leftBoard;
    for (int y = 0; y < height && y < 24; y++) g_ctx.garbageRow[y] = rowIsGarbage(board, y);
    for (int x = 0; x < width; x++)
        for (int y = 0; y < height; y++) {
            g_ctx.types[x][y] = -1;
            if (!occ[x][y]) continue;
            Color c = getBlock(board, x, y)->color;
            for (int t = 0; t < 7; t++)
                if (c.r == colors[t].r && c.g == colors[t].g && c.b == colors[t].b) { g_ctx.types[x][y] = (signed char)t; break; }
        }
}
// ---------------------------------------------------------------------------
// 6-3 Learned (W-251): a beam search over the visible queue and the hold,
// scoring each board with the feature evaluator (feat63.c) and the learned
// weight vector. A node's value is the clear/box rewards collected along its
// path plus the weighted features of the board it leaves; a path's value is
// its best leaf. Hard rule: only a vertical I may touch the well column; other
// placements are used only when nothing legal exists (never a deadlock).
#define LEARN_MAX_QUEUE (BOT_MAX_DEPTH + 2)
#define LEARN_ILLEGAL (-1e6)
#define LEARN_DEATH (-1e7)
static int g_learnRootBeam = 6, g_learnBeam = 2;
void botLearnedSetBeam(int rootBeam, int beam) {
    g_learnRootBeam = rootBeam < 1 ? 1 : rootBeam > 64 ? 64 : rootBeam;
    g_learnBeam = beam < 1 ? 1 : beam > 16 ? 16 : beam;
}
typedef struct {
    int queue[LEARN_MAX_QUEUE];   // queue[0] = the current piece, then the preview
    int qlen;
    bool canHold;
    int width, height;
    const double *w;
} LearnSearch;
typedef struct {
    BotMove move;
    int holdMode;      // as BotCandidate
    int type, nqi, nhold;
    double score;      // rewards so far + this board's features
    double reward;     // rewards (and rule penalties) so far
} LearnNode;
static int learnChildren(const LearnSearch *s, bool occ[10][24], int qi, int holdT, double acc,
                         LearnNode *out, int max) {
    struct { int type, nqi, nhold, mode; } opt[2];
    int no = 0;
    opt[no].type = s->queue[qi]; opt[no].nqi = qi + 1; opt[no].nhold = holdT; opt[no].mode = 0; no++;
    if (s->canHold) {
        if (holdT >= 0 && holdT != s->queue[qi]) {
            opt[no].type = holdT; opt[no].nqi = qi + 1; opt[no].nhold = s->queue[qi]; opt[no].mode = 1; no++;
        } else if (holdT < 0 && qi + 1 < s->qlen && s->queue[qi + 1] != s->queue[qi]) {
            opt[no].type = s->queue[qi + 1]; opt[no].nqi = qi + 2; opt[no].nhold = s->queue[qi]; opt[no].mode = 2; no++;
        }
    }
    int tops[10];
    columnTops(occ, s->width, s->height, tops);
    int n = 0;
    for (int pass = 0; pass < 2 && n == 0; pass++) {   // pass 1 only when nothing legal exists
        for (int o = 0; o < no; o++) {
            BotMove moves[BOT_MAX_MOVES];
            int nm = generateMoves(opt[o].type, s->width, moves);
            for (int i = 0; i < nm && n < max; i++) {
                if (moves[i].spin == 0) {   // cheap legality test before simulating a plain drop
                    const int (*c)[2] = g_pieceCells[opt[o].type][moves[i].rot];
                    int cells[4][2], ry;
                    if (!dropRow(tops, s->width, c, moves[i].col, &ry)) continue;
                    for (int k = 0; k < 4; k++) { cells[k][0] = moves[i].col + c[k][0]; cells[k][1] = ry + c[k][1]; }
                    if (feat63PlacementLegal(cells, opt[o].type) == (pass == 1)) continue;
                }
                bool sim[10][24];
                memcpy(sim, occ, sizeof(sim));
                int lines = 0, landing = 0, spin = SPIN_NONE;
                if (!simulateMove(sim, tops, s->width, s->height, opt[o].type, moves[i], &lines, &landing, &spin))
                    continue;
                int placed[4][2];
                memcpy(placed, g_placed, sizeof(placed));
                bool legal = feat63PlacementLegal(placed, opt[o].type);
                if (legal == (pass == 1)) continue;
                double penalty = legal ? 0.0 : LEARN_ILLEGAL;
                for (int k = 0; k < 4; k++) if (placed[k][1] < BUFFER_ROWS) { penalty += LEARN_DEATH; break; }
                Feat63Ctx ctx = { .before = (const bool (*)[F63_H])occ, .placedType = opt[o].type,
                                  .linesCleared = lines, .queue = s->queue + opt[o].nqi,
                                  .queueLen = s->qlen - opt[o].nqi, .holdType = opt[o].nhold };
                if (ctx.queueLen < 0) ctx.queueLen = 0;
                memcpy(ctx.placed, placed, sizeof(placed));
                double f[F63_COUNT];
                feat63Compute((const bool (*)[F63_H])sim, &ctx, f);
                double reward = acc + feat63RewardDot(s->w, f) + penalty;
                out[n].move = moves[i];
                out[n].holdMode = opt[o].mode;
                out[n].type = opt[o].type;
                out[n].nqi = opt[o].nqi;
                out[n].nhold = opt[o].nhold;
                out[n].reward = reward;
                out[n].score = reward + feat63Dot(s->w, f) - feat63RewardDot(s->w, f);
                n++;
            }
        }
    }
    return n;
}
static int compareLearnNodes(const void *a, const void *b) {
    double sa = ((const LearnNode *)a)->score, sb = ((const LearnNode *)b)->score;
    return sa < sb ? 1 : sa > sb ? -1 : 0;
}
static void learnApply(const LearnSearch *s, bool occ[10][24], const LearnNode *nd) {
    int tops[10], lines, landing, spin;
    columnTops(occ, s->width, s->height, tops);
    simulateMove(occ, tops, s->width, s->height, nd->type, nd->move, &lines, &landing, &spin);
}
static double learnValue(const LearnSearch *s, bool occ[10][24], int qi, int holdT, int depthLeft, double acc,
                         double nodeScore) {
    if (depthLeft <= 0 || qi >= s->qlen) return nodeScore;
    LearnNode kids[2 * BOT_MAX_MOVES];
    int n = learnChildren(s, occ, qi, holdT, acc, kids, 2 * BOT_MAX_MOVES);
    if (n == 0) return nodeScore + LEARN_DEATH;
    qsort(kids, n, sizeof(LearnNode), compareLearnNodes);
    int keep = n < g_learnBeam ? n : g_learnBeam;
    double best = -1e18;
    for (int k = 0; k < keep; k++) {
        bool sim[10][24];
        memcpy(sim, occ, sizeof(sim));
        learnApply(s, sim, &kids[k]);
        double v = learnValue(s, sim, kids[k].nqi, kids[k].nhold, depthLeft - 1, kids[k].reward, kids[k].score);
        if (v > best) best = v;
    }
    return best;
}
static void learnedBotTick(GameState *gameState, bool occ[10][24], int width, int height) {
    const BotWeights *wt = &gameState->botWeights;
    LearnSearch s = { .width = width, .height = height, .w = feat63ActiveWeights() };
    int depth = wt->lookahead < 1 ? 1 : (wt->lookahead > BOT_MAX_DEPTH ? BOT_MAX_DEPTH : wt->lookahead);
    s.queue[0] = (int)gameState->mino->minoType;
    s.qlen = 1 + depth;   // the current piece and the `lookahead` previews the bot is shown
    for (int d = 1; d < s.qlen; d++) s.queue[d] = peekType(gameState, d - 1);
    s.canHold = wt->allowHold && gameState->allowHold;
    int holdT = gameState->hold->hasMino ? (int)gameState->hold->minoType : -1;
    static LearnNode kids[2 * BOT_MAX_MOVES];
    int n = learnChildren(&s, occ, 0, holdT, 0.0, kids, 2 * BOT_MAX_MOVES);
    if (n == 0) { spawnMino(gameState); return; }
    qsort(kids, n, sizeof(LearnNode), compareLearnNodes);
    static BotCandidate cands[2 * BOT_MAX_MOVES];
    int expand = n < g_learnRootBeam ? n : g_learnRootBeam;
    for (int i = 0; i < n; i++) {
        double v = kids[i].score;
        if (i < expand && depth > 1) {
            bool sim[10][24];
            memcpy(sim, occ, sizeof(sim));
            learnApply(&s, sim, &kids[i]);
            v = learnValue(&s, sim, kids[i].nqi, kids[i].nhold, depth - 1, kids[i].reward, kids[i].score);
        } else if (depth > 1) {
            v -= 1e8;   // not expanded: only a mistake can pick it
        }
        cands[i] = (BotCandidate){ kids[i].move, kids[i].holdMode, v };
    }
    BotCandidate pick = cands[pickCandidate(cands, n, wt->mistakeRate)];
    if (pick.holdMode != 0) {
        int expected = pick.holdMode == 1 ? holdT : s.queue[1];
        hold(gameState);
        if (gameState->mino == NULL) return;
        if ((int)gameState->mino->minoType != expected) { spawnMino(gameState); return; }
    }
    applyMove(gameState, pick.move);
}
// Rows the bot's search sees during Zen: the board down to the zen lines,
// never fewer than the buffer plus one visible row.
int botZenFieldHeight(const GameState *gameState, int height) {
    if (!gameState->zoneActive) return height;
    int h = height - gameState->zoneLines;
    return h < BUFFER_ROWS + 1 ? BUFFER_ROWS + 1 : h;
}
void heuristicBotTick(GameState *gameState) {
    if (gameState->mino == NULL || gameState->dead) return;
    if (placementStalled(gameState)) return;   // W-317: Forget the Theory's stall
    // The feature set assumes the standard 10x24 board; on any other size the
    // learned bot plays the plain beam search below.
    if (gameState->botWeights.strategy == BOT_STRATEGY_SIX_THREE_LEARNED && !gameState->zoneActive &&
        gameState->settings->GridWidth == F63_W && gameState->settings->GridHeight == F63_H) {
        for (int t = MinoI; t <= MinoZ; t++) {
            int cells[4][2];
            botPieceCells(gameState, (MinoType)t, 0, cells);
        }
        Board *board = gameState->boards->leftBoard;
        bool occ[10][24] = {{false}};
        for (int x = 0; x < F63_W; x++)
            for (int y = 0; y < F63_H; y++)
                occ[x][y] = getBlock(board, x, y)->occupied;
        learnedBotTick(gameState, occ, F63_W, F63_H);
        botUseAbilities(gameState);
        return;
    }
    if (botPlanTick(gameState)) {
        if (botPlanAbilitiesAllowed(gameState)) botUseAbilities(gameState);
        return;
    }
    for (int t = MinoI; t <= MinoZ; t++) {
        int cells[4][2];
        botPieceCells(gameState, (MinoType)t, 0, cells);
    }
    Board *board = gameState->boards->leftBoard;
    int width = gameState->settings->GridWidth;
    int height = gameState->settings->GridHeight;
    if (width > 10) width = 10;
    if (height > 24) height = 24;
    // W-300: during Zen the zen lines are the floor. The search sees only the
    // field above them, so a clear there simply drops the rows above it, which
    // matches the real move relative to the stack (the row sinks below).
    if (gameState->zoneActive) height = botZenFieldHeight(gameState, height);
    bool occ[10][24] = {{false}};
    for (int x = 0; x < width; x++)
        for (int y = 0; y < height; y++)
            occ[x][y] = getBlock(board, x, y)->occupied;
    const BotWeights *wt = &gameState->botWeights;
    setStrategyContext(gameState, occ, width, height);
    static BotCandidate cands[2 * BOT_MAX_MOVES];
    BotCandidate pick;
    int n = 0;
    if (g_ctx.fwCombo && comboSearch(gameState, occ, width, height, &pick) > 0) {
        n = 1;
    } else {
        n = rootCandidates(gameState, occ, width, height, 0, cands);
        int n0 = n;
        if (wt->allowHold && gameState->allowHold)
            n += rootCandidates(gameState, occ, width, height, gameState->hold->hasMino ? 1 : 2, cands + n);
        if (g_ctx.lstForced)
            for (int i = n0; i < n; i++) cands[i].score -= 1e5;
        if (n == 0) {
            spawnMino(gameState);
            botUseAbilities(gameState);
            return;
        }
        pick = cands[pickCandidate(cands, n, wt->mistakeRate)];
    }
    if (pick.holdMode != 0) {
        int expected = pick.holdMode == 1 ? (int)gameState->hold->minoType : peekType(gameState, 0);
        hold(gameState);
        if (gameState->mino == NULL) return;
        if ((int)gameState->mino->minoType != expected) {
            n = rootCandidates(gameState, occ, width, height, 0, cands);
            if (n == 0) { spawnMino(gameState); return; }
            pick = cands[pickCandidate(cands, n, 0)];
        }
    }
    applyMove(gameState, pick.move);
    if (botPlanAbilitiesAllowed(gameState)) botUseAbilities(gameState);
}
void botTickAuto(GameState *gameState) {
    if (gameState->botMode == 2) heuristicBotTick(gameState);
    else botTick(gameState);
    botPlanAfterTick(gameState);
    botNextInterval(gameState);
}
// The stamina gate, the same rule as the player's. A pace step (LST Master)
// also banks: it places a piece when the regen would otherwise be wasted, and
// bursts while a combo runs or garbage is about to land.
bool botHasStamina(GameState *gameState) {
    const BotWeights *w = &gameState->botWeights;
    if (w->ignoreStamina) return true;
    if (gameState->stamina < STAMINA_COST) return false;
    if (!w->staminaPace) return true;
    if (fuseUrgent(gameState)) return true;   // W-360: a banking bot still beats its fuse
    if (gameState->stamina >= gameState->staminaMax - 0.5f * STAMINA_COST) return true;
    if (gameState->combo > 0) return true;
    return gameState->linesToRecieve > 0 && gameState->garbageTimer <= 1.0f;
}
void botTick(GameState *gameState) {
    heuristicBotTick(gameState);
}
// A bot playing a character gets that character's stamina, timers and
// multipliers, exactly like a human picking it; the bot-menu values apply only
// to a character-less bot. A pace step bursts at twice the bot's own cap.
void configureBotState(GameState *bot, const BotWeights *weights, int characterId) {
    if (characterId > 0) {
        CharacterDef cd;
        getPredefinedCharacter(characterId, &cd);
        applyCharacter(bot, &cd);
    }
    bot->botWeights = *weights;
    if (characterId > 0) {
        bot->allowHold = bot->allowHold && weights->allowHold;
    } else {
        bot->allowHold = weights->allowHold;
        bot->staminaMax = (float)weights->staminaMax;
        bot->staminaRegen = (float)weights->staminaRegen;
        bot->garbageInterval = (float)weights->garbageInterval;
        bot->garbageDrainInterval = (float)weights->garbageDrainInterval;
        bot->damageMultiplier = (float)weights->damageMultiplier;
        bot->defenceMultiplier = (float)weights->defenceMultiplier;
    }
    if (weights->staminaPace) bot->botWeights.pps = 2.0f * bot->staminaRegen / STAMINA_COST;
    bot->botInterval = 0;
    bot->stamina = bot->staminaMax;
    bot->garbageTimer = bot->garbageInterval;
    // W-360/361: a bot always plays a versus game, with the fuse and the finale
    bot->fuse.enabled = true;
    bot->finale.enabled = true;
}
void startVsAiGame(GameState *gameState) {
    Settings *settings = gameState->settings;
    int boardW = settings->GridWidth * settings->BlockSize;
    int statsW = 260;
    int previewW = 3 * settings->BlockSize + (int)(2 * OUTLINE_THICKNESS);
    int gap = 140;
    int playerX = (settings->ScreenWidth - (2 * boardW + 2 * statsW + previewW + gap)) / 2 + statsW;
    if (playerX < statsW + 10) playerX = statsW + 10;
    int botX = playerX + boardW + previewW + gap + statsW;
    if (botX + boardW > settings->ScreenWidth) botX = settings->ScreenWidth - boardW - 10;
    settings->StartX = playerX;
    setBoardStartX(gameState->boards->leftBoard, playerX, settings->BlockSize);
    layoutPreviewCol(gameState->previewCol, settings);
    layoutHold(gameState->hold, settings);
    gameState->fuse.enabled = true;     // W-360: versus has the incense fuse
    gameState->finale.enabled = true;   // W-361: ...and the festival finale
    resetGame(gameState);
    if (gameState->botState != NULL) freeGameState(gameState->botState);
    gameState->botState = createGameState();
    configureBotState(gameState->botState, &gameState->botWeights, gameState->botCharacterId);
    {
        int la = gameState->botWeights.lookahead;
        if (la < 0) la = 0;
        if (la > 8) la = 8;
        setPreviewColSize(gameState->botState->previewCol, la);
    }
    Settings *botSettings = gameState->botState->settings;
    *botSettings = *settings; // same board as the player, even with unsaved edits
    botSettings->StartX = botX;
    freeBoards(gameState->botState->boards);
    gameState->botState->boards = createBoards(botSettings);
    layoutHold(gameState->botState->hold, botSettings);
    layoutPreviewColAt(gameState->botState->previewCol, botSettings,
                       botX + boardW + (int)(2 * OUTLINE_THICKNESS), settings->StartY);
    resetGame(gameState->botState);
    gameState->countdown = 3.0f;
    gameState->countdownStage = 0;
    gameState->botState->countdown = 3.0f;
    gameState->botState->countdownStage = 0;
    botSeriesBegin(gameState, settings->BotSeries);  // W-370: Single, Bo3, Bo5 or Bo7
}
void stopVsAiGame(GameState *gameState) {
    // W-360/361: Just me is free practice, with no fuse and no finale
    gameState->fuse.enabled = false;
    gameState->finale.enabled = false;
    botSeriesCancel(gameState);  // leaving abandons a series
    if (gameState->botState != NULL) {
        freeGameState(gameState->botState);
        gameState->botState = NULL;
    }
    Settings *settings = gameState->settings;
    settings->StartX = gameState->baseStartX;
    setBoardStartX(gameState->boards->leftBoard, gameState->baseStartX, settings->BlockSize);
    layoutPreviewCol(gameState->previewCol, settings);
    layoutHold(gameState->hold, settings);
    resetGame(gameState);
}
