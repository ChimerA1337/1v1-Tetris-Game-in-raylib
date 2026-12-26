#include "model/bot.h"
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
#include "model/parry.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
static const char *const PRESET_NAMES[BOT_PRESET_COUNT] = {
    "Balanced", "Downstacker", "T-spin Spiker", "Garbage Tank", "Aggro"
};
static const BotWeights PRESETS[BOT_PRESET_COUNT] = {
    { .landingHeight = -4.500158825, .linesCleared = 3.418126810, .rowTransitions = -3.217888286,
      .colTransitions = -9.348695305, .holes = -7.898265927, .wellSums = -3.385597224,
      .bumpiness = -0.36, .tSpin = 2.0, .tetorisu = 3.0, .perfectClear = 5.0, .combo = 1.0,
      .lookahead = 5, .pps = 1.0f, .allowHold = 1,
      .damageMultiplier = 1.0, .defenceMultiplier = 1.0 },
    { .landingHeight = -9.0, .linesCleared = 4.0, .rowTransitions = -4.0,
      .colTransitions = -6.0, .holes = -6.0, .wellSums = -2.0,
      .bumpiness = -2.5, .tSpin = 0.5, .tetorisu = 3.0, .perfectClear = 2.0, .combo = 0.5,
      .lookahead = 3, .pps = 4.0f, .allowHold = 1,
      .damageMultiplier = 1.0, .defenceMultiplier = 1.2 },
    { .landingHeight = -2.0, .linesCleared = 4.0, .rowTransitions = -3.0,
      .colTransitions = -8.0, .holes = -8.0, .wellSums = 6.0,
      .bumpiness = -1.0, .tSpin = 12.0, .tetorisu = 2.0, .perfectClear = 2.0, .combo = 1.5,
      .lookahead = 4, .pps = 3.0f, .allowHold = 1,
      .damageMultiplier = 1.2, .defenceMultiplier = 0.8 },
    { .landingHeight = -6.0, .linesCleared = 5.0, .rowTransitions = -3.0,
      .colTransitions = -5.0, .holes = -3.0, .wellSums = -2.0,
      .bumpiness = -2.0, .tSpin = 2.0, .tetorisu = 6.0, .perfectClear = 4.0, .combo = 2.0,
      .lookahead = 3, .pps = 2.0f, .allowHold = 1,
      .damageMultiplier = 1.8, .defenceMultiplier = 1.5, .parry = 1.0 },
    { .landingHeight = -3.0, .linesCleared = 5.0, .rowTransitions = -2.0,
      .colTransitions = -4.0, .holes = -4.0, .wellSums = -1.0,
      .bumpiness = -1.0, .tSpin = 3.0, .tetorisu = 5.0, .perfectClear = 6.0, .combo = 2.5,
      .lookahead = 2, .pps = 8.0f, .allowHold = 1,
      .damageMultiplier = 2.5, .defenceMultiplier = 0.6 },
};
int botPresetCount(void) { return BOT_PRESET_COUNT; }
const char *botPresetName(int preset) {
    if (preset < 0 || preset >= BOT_PRESET_COUNT) return "?";
    return PRESET_NAMES[preset];
}
void applyBotPreset(GameState *gameState, int preset) {
    if (preset < 0 || preset >= BOT_PRESET_COUNT) return;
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
    w->lookahead = p->lookahead;
    w->pps = p->pps;
    w->allowHold = p->allowHold;
    w->damageMultiplier = p->damageMultiplier;
    w->defenceMultiplier = p->defenceMultiplier;
    w->parry = p->parry;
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
static bool hasTSpinSlot(const int heights[10], int width) {
    for (int x = 1; x < width - 1; x++) {
        if (heights[x - 1] > heights[x] && heights[x + 1] > heights[x]) return true;
    }
    return false;
}
void botUseAbilities(GameState *gameState) {
    if (gameState == NULL || gameState->characterId <= 0 || gameState->dead || gameState->countdown > 0)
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
    if (pol.useA && gameState->abilityCharge >= abilityBaseCost(gameState->characterId, 0) + pol.chargeA) {
        if (gameState->characterId == CHARACTER_JIAWEI) {
            if (panic && gameState->undoCooldown <= 0 && gameState->hasLastPlaced)
                tryAbility(gameState, 0);
        } else if (gameState->characterId == CHARACTER_LISA) {
            if (!panic && gameState->cooldownA <= 0 && hasTSpinSlot(heights, width))
                tryAbility(gameState, 0);
        }
    }
    if (pol.useS && gameState->abilityCharge >= abilityBaseCost(gameState->characterId, 1) + pol.chargeS) {
        if (gameState->characterId == CHARACTER_LISA) {
            bool tSoon = gameState->mino != NULL && gameState->mino->minoType == MinoT;
            for (int i = 0; i < 3 && !tSoon; i++)
                if (peekBag(gameState->bags, i) == MinoT) tSoon = true;
            if (tSoon && gameState->cooldownS <= 0) tryAbility(gameState, 1);
        }
    }
    if (pol.useD && gameState->abilityCharge >= abilityBaseCost(gameState->characterId, 2) + pol.chargeD) {
        if (!panic) return;
        if (gameState->characterId == CHARACTER_JIAWEI) {
            if (gameState->zoneActive) {
                if (gameState->zoneLines >= 2) tryAbility(gameState, 2);
            } else if (gameState->abilityCharge >= ZEN_COST + pol.chargeD) {
                tryAbility(gameState, 2);
            }
        } else if (gameState->characterId == CHARACTER_LISA) {
            tryAbility(gameState, 2);
        }
    }
}
static const char *minoName(MinoType type) {
    switch (type) {
        case MinoI: return "I";
        case MinoO: return "O";
        case MinoT: return "T";
        case MinoL: return "L";
        case MinoJ: return "J";
        case MinoS: return "S";
        case MinoZ: return "Z";
        default: return "?";
    }
}
void buildBotPrompt(GameState *gameState, char *out, size_t outSize) {
    Board *board = gameState->boards->leftBoard;
    Settings *settings = gameState->settings;
    int pos = snprintf(out, outSize,
        "You play Tetorisu on a %dx%d grid, rows listed top to bottom, # is filled, . is empty. "
        "Reply ONLY with JSON: {\"column\": X, \"rotations\": Y} where X is the target column (0-%d) "
        "for the falling piece's anchor and Y is clockwise rotations 0-3. Board: ",
        settings->GridWidth, settings->GridHeight, settings->GridWidth - 1);
    for (int y = 0; y < board->yBlocks && pos > 0; y++) {
        pos += snprintf(out + pos, outSize - pos, y == 0 ? "[" : ",[");
        for (int x = 0; x < board->xBlocks && pos > 0; x++)
            pos += snprintf(out + pos, outSize - pos, "%c", getBlock(board, x, y)->occupied ? '#' : '.');
        pos += snprintf(out + pos, outSize - pos, "]");
    }
    snprintf(out + pos, outSize - pos, " Current piece: %s. Next: %s.",
        gameState->mino ? minoName(gameState->mino->minoType) : "?",
        minoName((MinoType)peekBag(gameState->bags, 0)));
}
bool parseBotResponse(const char *json, int *column, int *rotations) {
    if (!json) return false;
    const char *col = strstr(json, "column");
    const char *rot = strstr(json, "rotations");
    if (!col || !rot) return false;
    col = strchr(col, ':'); rot = strchr(rot, ':');
    if (!col || !rot) return false;
    *column = (int)strtol(col + 1, NULL, 10);
    *rotations = (int)strtol(rot + 1, NULL, 10);
    return *column >= 0 && *column < 10 && *rotations >= 0 && *rotations < 4;
}
void botPieceCells(GameState *gameState, MinoType type, int rotation, int cells[4][2]) {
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
double botEvaluateGrid(bool occ[10][24], int width, int height,
                       int linesCleared, int landingHeight, bool tSpin,
                       int combo, const BotWeights *wt) {
    int holes = 0, rowTransitions = 0, colTransitions = 0, wellSums = 0;
    int heights[10] = {0};
    for (int x = 0; x < width; x++) {
        bool seen = false;
        for (int y = 0; y < height; y++) {
            if (occ[x][y]) {
                if (!seen) { heights[x] = height - y; seen = true; }
            } else if (seen) holes++;
        }
    }
    int bumpiness = 0;
    for (int x = 1; x < width; x++) {
        int d = heights[x] - heights[x - 1];
        bumpiness += d < 0 ? -d : d;
    }
    for (int y = 0; y < height; y++) {
        bool prev = true;
        for (int x = 0; x < width; x++) {
            if (occ[x][y] != prev) rowTransitions++;
            prev = occ[x][y];
        }
        if (!occ[width - 1][y]) rowTransitions++;
    }
    for (int x = 0; x < width; x++) {
        bool prev = true;
        for (int y = 0; y < height; y++) {
            if (occ[x][y] != prev) colTransitions++;
            prev = occ[x][y];
        }
        if (!occ[x][height - 1]) colTransitions++;
    }
    for (int x = 0; x < width; x++) {
        int leftH = x > 0 ? heights[x - 1] : 0;
        int rightH = x < width - 1 ? heights[x + 1] : 0;
        int well = heights[x];
        int depth = (leftH > well ? leftH : well) - well;
        if (x > 0 && x < width - 1 && leftH > well && rightH > well) {
            for (int d = 1; d <= depth; d++) wellSums += d;
        }
    }
    bool perfectClear = linesCleared > 0;
    if (perfectClear)
        for (int x = 0; x < width && perfectClear; x++)
            for (int y = 0; y < height; y++)
                if (occ[x][y]) { perfectClear = false; break; }
    return wt->landingHeight * landingHeight
           + wt->linesCleared * linesCleared
           + wt->rowTransitions * rowTransitions
           + wt->colTransitions * colTransitions
           + wt->holes * holes
           + wt->wellSums * wellSums
           + wt->bumpiness * bumpiness
           + (tSpin ? wt->tSpin * (1 + linesCleared) : 0.0)
           + (linesCleared == 4 ? wt->tetorisu : 0.0)
           + (perfectClear ? wt->perfectClear : 0.0)
           + wt->combo * combo;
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
typedef struct {
    double score;
    int rot, col;
} Placement;
#define BEAM_WIDTH 2
typedef struct {
    double score;
    int comboAfter;
    bool sim[10][24];
} BeamNode;
static double beamSearch(GameState *gameState, bool occ[10][24],
                         int width, int height, int depth, int combo, const BotWeights *wt) {
    if (depth >= wt->lookahead) return 0.0;
    int type = peekBag(gameState->bags, depth);
    if (type < MinoI || type > MinoZ) type = MinoI;
    BeamNode nodes[40];
    int n = 0;
    for (int r = 0; r < 4; r++) {
        int cells[4][2];
        botPieceCells(gameState, (MinoType)type, r, cells);
        for (int c = 0; c < width; c++) {
            bool sim[10][24];
            memcpy(sim, occ, sizeof(sim));
            int lines = 0, landing = 0;
            bool tSpin = false;
            if (!botSimulatePlacement(sim, width, height, cells, c, type == MinoT,
                                      &lines, &landing, &tSpin, NULL)) continue;
            int comboAfter = lines > 0 ? combo + 1 : 0;
            nodes[n].score = botEvaluateGrid(sim, width, height, lines, landing, tSpin, comboAfter, wt);
            nodes[n].comboAfter = comboAfter;
            memcpy(nodes[n].sim, sim, sizeof(sim));
            n++;
        }
    }
    if (n == 0) return -1e18;
    for (int i = 0; i < n; i++)
        for (int j = i + 1; j < n; j++)
            if (nodes[j].score > nodes[i].score) { BeamNode t = nodes[i]; nodes[i] = nodes[j]; nodes[j] = t; }
    int keep = n < BEAM_WIDTH ? n : BEAM_WIDTH;
    double bestTotal = -1e18;
    for (int i = 0; i < keep; i++) {
        int comboAfter = nodes[i].comboAfter;
        double total = nodes[i].score + beamSearch(gameState, nodes[i].sim, width, height, depth + 1, comboAfter, wt);
        if (total > bestTotal) bestTotal = total;
    }
    return bestTotal;
}
static Placement searchBestPlacement(GameState *gameState, bool occ[10][24],
                                     int width, int height, MinoType type,
                                     const BotWeights *wt) {
    Placement best = { -1e18, 0, width / 2 };
    for (int r = 0; r < 4; r++) {
        int cells[4][2];
        botPieceCells(gameState, type, r, cells);
        for (int c = 0; c < width; c++) {
            bool sim[10][24];
            memcpy(sim, occ, sizeof(sim));
            int lines = 0, landing = 0;
            bool tSpin = false;
            if (!botSimulatePlacement(sim, width, height, cells, c, type == MinoT,
                                      &lines, &landing, &tSpin, NULL)) continue;
            int comboAfter = lines > 0 ? gameState->combo + 1 : 0;
            double score = botEvaluateGrid(sim, width, height, lines, landing, tSpin, comboAfter, wt);
            if (wt->lookahead > 1)
                score += beamSearch(gameState, sim, width, height, 1, comboAfter, wt);
            if (score > best.score) { best.score = score; best.rot = r; best.col = c; }
        }
    }
    return best;
}
static void applyPlacement(GameState *gameState, Placement p) {
    int targetRot = ((p.rot - gameState->mino->rotation) % 4 + 4) % 4;
    int guard = 0;
    while (gameState->mino->rotation != targetRot && guard++ < 4) rotateRight(gameState);
    guard = 0;
    while (gameState->mino->anchor->x < p.col && guard++ < 12) moveRight(gameState);
    guard = 0;
    while (gameState->mino->anchor->x > p.col && guard++ < 12) moveLeft(gameState);
    spawnMino(gameState);
}
void heuristicBotTick(GameState *gameState) {
    if (gameState->mino == NULL || gameState->dead) return;
    Board *board = gameState->boards->leftBoard;
    int width = gameState->settings->GridWidth;
    int height = gameState->settings->GridHeight;
    if (width > 10) width = 10;
    if (height > 24) height = 24;
    bool occ[10][24] = {{false}};
    for (int x = 0; x < width; x++)
        for (int y = 0; y < height; y++)
            occ[x][y] = getBlock(board, x, y)->occupied;
    const BotWeights *wt = &gameState->botWeights;
    Placement best = searchBestPlacement(gameState, occ, width, height,
                                         gameState->mino->minoType, wt);
    Hold *holdBox = gameState->hold;
    if (holdBox->hasMino && wt->allowHold) {
        Placement held = searchBestPlacement(gameState, occ, width, height,
                                             holdBox->minoType, wt);
        if (held.score > best.score) {
            hold(gameState);
            best = held;
        }
    }
    applyPlacement(gameState, best);
    botUseAbilities(gameState);
}
void botTickAuto(GameState *gameState) {
    if (gameState->botWeights.parry > 0 && !gameState->dead && gameState->countdown <= 0 &&
        gameState->parryCooldown <= 0 && gameState->linesToRecieve > 0 &&
        gameState->garbageTimer <= gameState->parryWindow)
        tryParry(gameState);
    if (gameState->botMode == 2) heuristicBotTick(gameState);
    else botTick(gameState);
}
bool botHasStamina(GameState *gameState) {
    return gameState->stamina >= STAMINA_COST;
}
void botTick(GameState *gameState) {
    if (gameState->mino == NULL || gameState->dead) return;
    if (getenv("MISTRAL_API_KEY") == NULL) {
        heuristicBotTick(gameState);
        return;
    }
    char prompt[2048];
    buildBotPrompt(gameState, prompt, sizeof(prompt));
    char payload[4096];
    snprintf(payload, sizeof(payload),
        "{\"model\":\"mistral-small-latest\",\"max_tokens\":64,\"messages\":[{\"role\":\"user\",\"content\":\"%s\"}]}",
        prompt);
    for (char *p = payload; *p; p++) {
        if (*p == '\n') { *p = ' '; }
    }
    char cmd[4600];
    snprintf(cmd, sizeof(cmd),
        "curl -s --max-time 10 https://api.mistral.ai/v1/chat/completions "
        "-H \"Authorization: Bearer %s\" -H \"Content-Type: application/json\" -d '%s'",
        getenv("MISTRAL_API_KEY"), payload);
    FILE *fp = popen(cmd, "r");
    if (!fp) return;
    char response[4096] = {0};
    size_t n = fread(response, 1, sizeof(response) - 1, fp);
    pclose(fp);
    if (n == 0) return;
    int column = -1, rotations = 0;
    if (!parseBotResponse(response, &column, &rotations)) return;
    int targetRot = ((gameState->mino->rotation + rotations) % 4 + 4) % 4;
    int guard = 0;
    while (gameState->mino->rotation != targetRot && guard++ < 4) rotateRight(gameState);
    guard = 0;
    while (gameState->mino->anchor->x < column && guard++ < 12) moveRight(gameState);
    guard = 0;
    while (gameState->mino->anchor->x > column && guard++ < 12) moveLeft(gameState);
    spawnMino(gameState);
}
void startVsAiGame(GameState *gameState) {
    Settings *settings = gameState->settings;
    int boardW = settings->GridWidth * settings->BlockSize;
    int statsW = 260;
    int previewW = 3 * settings->BlockSize + (int)(2 * settings->OutlineThickness);
    int gap = 140;
    int playerX = (settings->ScreenWidth - (2 * boardW + 2 * statsW + previewW + gap)) / 2 + statsW;
    if (playerX < statsW + 10) playerX = statsW + 10;
    int botX = playerX + boardW + previewW + gap + statsW;
    if (botX + boardW > settings->ScreenWidth) botX = settings->ScreenWidth - boardW - 10;
    settings->StartX = playerX;
    setBoardStartX(gameState->boards->leftBoard, playerX, settings->BlockSize);
    layoutPreviewCol(gameState->previewCol, settings);
    layoutHold(gameState->hold, settings);
    resetGame(gameState);
    if (gameState->botState != NULL) freeGameState(gameState->botState);
    gameState->botState = createGameState();
    if (gameState->botCharacterId > 0) {
        CharacterDef cd;
        getPredefinedCharacter(gameState->botCharacterId, &cd);
        applyCharacter(gameState->botState, &cd);
    }
    gameState->botState->botWeights = gameState->botWeights;
    gameState->botState->allowHold = gameState->botWeights.allowHold;
    gameState->botState->staminaMax = (float)gameState->botWeights.staminaMax;
    gameState->botState->staminaRegen = (float)gameState->botWeights.staminaRegen;
    gameState->botState->garbageInterval = (float)gameState->botWeights.garbageInterval;
    gameState->botState->garbageDrainInterval = (float)gameState->botWeights.garbageDrainInterval;
    gameState->botState->damageMultiplier = (float)gameState->botWeights.damageMultiplier;
    gameState->botState->defenceMultiplier = (float)gameState->botWeights.defenceMultiplier;
    gameState->botState->stamina = gameState->botState->staminaMax;
    gameState->botState->garbageTimer = gameState->botState->garbageInterval;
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
                       botX + boardW + (int)(2 * settings->OutlineThickness), settings->StartY);
    resetGame(gameState->botState);
    gameState->countdown = 3.0f;
    gameState->countdownStage = 0;
    gameState->botState->countdown = 3.0f;
    gameState->botState->countdownStage = 0;
}
void stopVsAiGame(GameState *gameState) {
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
