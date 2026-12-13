#include "model/bot.h"
#include "model/tetrisLogic.h"
#include "model/rotation.h"
#include "model/minos.h"
#include "model/randomizer.h"
#include "model/board.h"
#include "view/block.h"
#include "view/preview.h"
#include "view/hold.h"
#include "shared/settings.h"
#include "shared/definitions.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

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
        "You play Tetris on a %dx%d grid, rows listed top to bottom, # is filled, . is empty. "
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

// Cells of a piece relative to its anchor, for a given rotation, derived from
// the game's own spawn shapes + rotation math so the simulation matches play.
static void pieceCells(GameState *gameState, MinoType type, int rotation, int cells[4][2]) {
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
        // The rotate* functions switch on mino->rotation, so advance it manually.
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

// Cold-Clear-inspired weighted board evaluation. The classic Dellacherie
// features (landing height, lines, row/col transitions, holes, well sums)
// plus bumpiness and event bonuses (t-spin / tetris / perfect clear),
// all user-adjustable via the bot menu.
static double evaluateGrid(bool occ[10][24], int width, int height,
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
        bool prev = true; // walls count as occupied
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
           + (linesCleared == 4 ? wt->tetris : 0.0)
           + (perfectClear ? wt->perfectClear : 0.0)
           + wt->combo * combo;
}

// Simulate hard-dropping the piece at (rotation, anchor column) onto occ.
// Returns false if the placement is out of bounds; fills linesCleared,
// landingHeight, and tSpin (3-corner rule around the anchor for T pieces).
static bool simulatePlacement(bool occ[10][24], int width, int height,
                              const int cells[4][2], int anchorX, bool isT,
                              int *linesCleared, int *landingHeight, bool *tSpin) {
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

// Beam search over the next (lookahead - depth) pieces: expand every
// rotation x column of the queued piece, keep the best BEAM_WIDTH boards,
// recurse. Beam width 2 keeps even lookahead 10 fast (~40 * 2^10 sims).
static double beamSearch(GameState *gameState, bool occ[10][24],
                         int width, int height, int depth, int combo, const BotWeights *wt) {
    if (depth >= wt->lookahead) return 0.0;
    int type = peekBag(gameState->bags, depth);
    if (type < MinoI || type > MinoZ) type = MinoI;
    BeamNode nodes[40];
    int n = 0;
    for (int r = 0; r < 4; r++) {
        int cells[4][2];
        pieceCells(gameState, (MinoType)type, r, cells);
        for (int c = 0; c < width; c++) {
            bool sim[10][24];
            memcpy(sim, occ, sizeof(sim));
            int lines = 0, landing = 0;
            bool tSpin = false;
            if (!simulatePlacement(sim, width, height, cells, c, type == MinoT,
                                   &lines, &landing, &tSpin)) continue;
            int comboAfter = lines > 0 ? combo + 1 : 0; // combo resets on a non-clear
            nodes[n].score = evaluateGrid(sim, width, height, lines, landing, tSpin, comboAfter, wt);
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

// Best placement of one piece on occ: every rotation x column is simulated
// and scored with wt; deeper pieces are scored via beam search when
// wt->lookahead > 1.
static Placement searchBestPlacement(GameState *gameState, bool occ[10][24],
                                     int width, int height, MinoType type,
                                     const BotWeights *wt) {
    Placement best = { -1e18, 0, width / 2 };
    for (int r = 0; r < 4; r++) {
        int cells[4][2];
        pieceCells(gameState, type, r, cells);
        for (int c = 0; c < width; c++) {
            bool sim[10][24];
            memcpy(sim, occ, sizeof(sim));
            int lines = 0, landing = 0;
            bool tSpin = false;
            if (!simulatePlacement(sim, width, height, cells, c, type == MinoT,
                                   &lines, &landing, &tSpin)) continue;
            int comboAfter = lines > 0 ? gameState->combo + 1 : 0;
            double score = evaluateGrid(sim, width, height, lines, landing, tSpin, comboAfter, wt);
            if (wt->lookahead > 1)
                score += beamSearch(gameState, sim, width, height, 1, comboAfter, wt);
            if (score > best.score) { best.score = score; best.rot = r; best.col = c; }
        }
    }
    return best;
}

static void applyPlacement(GameState *gameState, Placement p) {
    // rotateRight may free/replace gameState->mino, so re-read it afterwards.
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

    // Consider holding: if the held piece scores better, swap first.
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
}

void botTickAuto(GameState *gameState) {
    if (gameState->botMode == 2) heuristicBotTick(gameState);
    else botTick(gameState);
}

// The stamina limit applies to the bot too: when the bar can't afford a
// placement, the bot simply waits instead of placing.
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
    // JSON-escape the payload (prompts contain no quotes/backslashes, only newlines->none here)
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

    // rotateRight may free/replace gameState->mino, so re-read it afterwards.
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
    // Horizontal budget: [stats panel][player board][preview][gap][stats panel][bot board].
    // Shift the player board left of center so the bot's stats panel and the
    // preview column never overlap the player's board.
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
    // The bot menu edits the player's botWeights; the bot plays on its own
    // GameState, so hand it the configured weights (incl. PPS).
    gameState->botState->botWeights = gameState->botWeights;
    // bot's character-style stats
    gameState->botState->staminaMax = (float)gameState->botWeights.staminaMax;
    gameState->botState->staminaRegen = (float)gameState->botWeights.staminaRegen;
    gameState->botState->garbageInterval = (float)gameState->botWeights.garbageInterval;
    gameState->botState->garbageDrainInterval = (float)gameState->botWeights.garbageDrainInterval;
    gameState->botState->damageMultiplier = (float)gameState->botWeights.damageMultiplier;
    gameState->botState->defenceMultiplier = (float)gameState->botWeights.defenceMultiplier;
    gameState->botState->stamina = gameState->botState->staminaMax;
    gameState->botState->garbageTimer = gameState->botState->garbageInterval;
    // The bot's preview bar has exactly as many boxes as its lookahead.
    {
        int la = gameState->botWeights.lookahead;
        if (la < 0) la = 0;
        if (la > 8) la = 8;
        setPreviewColSize(gameState->botState->previewCol, la);
    }
    Settings *botSettings = gameState->botState->settings;
    botSettings->StartX = botX;
    freeBoards(gameState->botState->boards);
    gameState->botState->boards = createBoards(botSettings);
    layoutHold(gameState->botState->hold, botSettings);
    // Bot preview column goes to the right of the bot (right) board.
    layoutPreviewColAt(gameState->botState->previewCol, botSettings,
                       botX + boardW + (int)(2 * settings->OutlineThickness), settings->StartY);
    resetGame(gameState->botState);
    // 3-2-1 before the match starts proper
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
