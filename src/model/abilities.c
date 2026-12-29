#include "model/abilities.h"
#include "view/theme.h"
#include "model/foresight.h"
#include "model/tetorisuLogic.h"
#include "model/minos.h"
#include "model/board.h"
#include "view/block.h"
#include "shared/characters.h"
#include "shared/definitions.h"
#include "shared/audio.h"
#include "shared/spells.h"
#include "view/particles.h"
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
static Mino *spawnMinoOfType(Board *board, int type) {
    switch (type) {
        case MinoI: return spawnI(board);
        case MinoO: return spawnO(board);
        case MinoT: return spawnT(board);
        case MinoL: return spawnL(board);
        case MinoJ: return spawnJ(board);
        case MinoS: return spawnS(board);
        case MinoZ: return spawnZ(board);
        default:    return spawnT(board);
    }
}
// W-317: one Forget the Theory piece crashes down: onto the board with its
// own crash sound, a shake, and the undo's "last placed".
static void landTheoryPiece(GameState *gameState, int i, int nth) {
    Board *board = gameState->theoryFxBoard[i] == 0 ? gameState->boards->leftBoard
                                                     : gameState->boards->rightBoard;
    Color color = getMinoColor(gameState->theoryFxType[i]);
    int cells[4][2];
    for (int c = 0; c < 4; c++) {
        cells[c][0] = gameState->theoryFxAnchorX[i] + gameState->theoryFxOffs[i][c][0];
        cells[c][1] = gameState->theoryFxRestY[i] + gameState->theoryFxOffs[i][c][1];
        if (cells[c][0] < 0 || cells[c][0] >= board->xBlocks ||
            cells[c][1] < 0 || cells[c][1] >= board->yBlocks) continue;
        Block *b = getBlock(board, cells[c][0], cells[c][1]);
        b->occupied = true;
        b->color = color;
    }
    playTheoryCrashSfx(nth);
    shakeScreen(4.0f + 2.0f * (float)nth);
    if (gameState->theoryFxBoard[i] != 0) return;
    gameState->hasLastPlaced = true;
    gameState->lastPlacedType = gameState->theoryFxType[i];
    for (int c = 0; c < 4; c++) {
        gameState->lastPlacedCells[c][0] = cells[c][0];
        gameState->lastPlacedCells[c][1] = cells[c][1];
    }
    if (gameState->mino != NULL && gameState->ghostMino != NULL) spawnGhostMino(gameState);
}
// Lands each piece when its fall ends; Forget the Theory is done with the last.
// Nothing moves before GO.
static void tickTheory(GameState *gameState, float dt) {
    if (gameState->countdown > 0) return;
    if (gameState->theoryStallTimer > 0) {
        gameState->theoryStallTimer -= dt;
        if (gameState->theoryStallTimer < 0) gameState->theoryStallTimer = 0;
    }
    if (!gameState->theoryFxActive) return;
    gameState->theoryFxTimer -= dt;
    float age = THEORY_FX_DURATION - gameState->theoryFxTimer;
    while (gameState->theoryFxLanded < gameState->theoryFxCount &&
           age >= THEORY_FX_FALL + THEORY_FX_STAGGER * (float)gameState->theoryFxLanded - 1e-4f) {
        landTheoryPiece(gameState, gameState->theoryFxLanded, gameState->theoryFxLanded);
        gameState->theoryFxLanded++;
    }
    if (gameState->theoryFxLanded >= gameState->theoryFxCount) {
        gameState->theoryFxActive = false;
        gameState->theoryFxCount = 0;
        gameState->theoryFxLanded = 0;
    }
}
bool placementStalled(const GameState *gameState) {
    return gameState->theoryStallTimer > 0;
}
void tickCharacterAbilities(GameState *gameState, float dt) {
    if (gameState->lockFxActive) {
        gameState->lockFxTimer -= dt;
        if (gameState->lockFxTimer <= 0) gameState->lockFxActive = false;
    }
    if (gameState->clearFxTimer > 0) {
        gameState->clearFxTimer -= dt;
        if (gameState->clearFxTimer <= 0) { gameState->clearFxTimer = 0; gameState->clearFxCount = 0; }
    }
    if (gameState->holdFxTimer > 0) {
        gameState->holdFxTimer -= dt;
        if (gameState->holdFxTimer < 0) gameState->holdFxTimer = 0;
    }
    tickTheory(gameState, dt);
    if (gameState->undoFxActive) {
        gameState->undoFxTimer -= dt;
        if (gameState->undoFxTimer <= 0) gameState->undoFxActive = false;
    }
    if (gameState->zenFlashTimer > 0) {
        gameState->zenFlashTimer -= dt;
        if (gameState->zenFlashTimer < 0) gameState->zenFlashTimer = 0;
    }
    if (gameState->characterId == CHARACTER_LISA) {
        if (gameState->cooldownA > 0) { gameState->cooldownA -= dt; if (gameState->cooldownA < 0) gameState->cooldownA = 0; }
        if (gameState->cooldownS > 0) { gameState->cooldownS -= dt; if (gameState->cooldownS < 0) gameState->cooldownS = 0; }
        if (gameState->cooldownD > 0) { gameState->cooldownD -= dt; if (gameState->cooldownD < 0) gameState->cooldownD = 0; }
        if (gameState->spikeTimer > 0) { gameState->spikeTimer -= dt; if (gameState->spikeTimer < 0) gameState->spikeTimer = 0; }
        return;
    }
    if (gameState->characterId != CHARACTER_JIAWEI) return;
    gameState->zenTimer += dt;
    while (gameState->zenTimer >= ZEN_PASSIVE_INTERVAL) {
        gameState->zenTimer -= ZEN_PASSIVE_INTERVAL;
        gameState->damageMultiplier += ZEN_PASSIVE_BONUS;
        gameState->defenceMultiplier += ZEN_PASSIVE_BONUS;
    }
    if (gameState->undoCooldown > 0) {
        gameState->undoCooldown -= dt;
        if (gameState->undoCooldown < 0) gameState->undoCooldown = 0;
    }
    if (gameState->zoneActive) {
        gameState->zoneTimer -= dt;
        if (gameState->zoneTimer <= 0) detonateZone(gameState);
    }
}
bool tryUndo(GameState *gameState) {
    if (gameState->characterId != CHARACTER_JIAWEI) return false;
    if (!gameState->hasLastPlaced || gameState->undoCooldown > 0) return false;
    if (gameState->theoryFxActive) return false;   // W-317: the later pieces rest on it
    Board *board = gameState->boards->leftBoard;
    for (int i = 0; i < 4; i++) {
        int x = gameState->lastPlacedCells[i][0];
        int y = gameState->lastPlacedCells[i][1];
        int zenTop = board->yBlocks - (gameState->zoneActive ? gameState->zoneLines : 0);
        if (x >= 0 && x < board->xBlocks && y >= 0 && y < zenTop) {
            Block *b = getBlock(board, x, y);
            b->occupied = false;
            b->color = (y < BUFFER_ROWS) ? THEME_WELL_FADE
                                         : THEME_WELL;
        }
    }
    gameState->undoFxActive = true;
    gameState->undoFxTimer = UNDO_FX_DURATION;
    for (int i = 0; i < 4; i++) {
        gameState->undoFxCells[i][0] = gameState->lastPlacedCells[i][0];
        gameState->undoFxCells[i][1] = gameState->lastPlacedCells[i][1];
    }
    if (gameState->mino != NULL) freeMino(gameState->mino);
    gameState->mino = spawnMinoOfType(board, gameState->lastPlacedType);
    gameState->mino->color = getMinoColor(gameState->mino->minoType);
    if (gameState->ghostMino != NULL) {
        copyMinoPosition(gameState->mino, gameState->ghostMino);
        softDropGhost(gameState);
    }
    gameState->undoCooldown = UNDO_COOLDOWN;
    gameState->hasLastPlaced = false;
    beginMinoTracking(gameState);
    setActionText(gameState, "undo");
    playSfx(SFX_UNDO);
    return true;
}
// W-300: true while Zen runs with ZEN_TIER_LINES or more zen lines banked
// (the effects step up a tier).
bool zenIntensified(const GameState *gameState) {
    return gameState->zoneActive && gameState->zoneLines >= ZEN_TIER_LINES;
}
// What is left of the Zen time, 1 at the start and 0 when it ends (or is off).
float zenTimeFraction(const GameState *gameState) {
    if (!gameState->zoneActive) return 0.0f;
    float f = gameState->zoneTimer / ZONE_DURATION;
    return f < 0 ? 0.0f : (f > 1 ? 1.0f : f);
}
// Runs the line check now, so no full row waits for the next piece: at Zen's
// start (the rows become zen lines), its end and after the release. The
// active piece's pending spin is kept for its own lock.
void zenSettleFullRows(GameState *gameState) {
    Board *board = gameState->boards->leftBoard;
    int bottom = board->yBlocks - (gameState->zoneActive ? gameState->zoneLines : 0);
    bool any = false;
    for (int y = BUFFER_ROWS; y < bottom && !any; y++)
        if (isLineFull(board, board->xBlocks, y)) any = true;
    if (!any) return;
    int spin = gameState->pendingSpinType, tier = gameState->spinTier;
    gameState->pendingSpinType = -1;
    clearLines(gameState);
    gameState->pendingSpinType = spin;
    gameState->spinTier = tier;
}
// The release: every zen line clears at once and goes out as one attack,
// one line per zen line x the damage multiplier (the pre-W-300 Zen rate). It
// cancels pending garbage first, like any other attack (SPEC section 5).
void detonateZone(GameState *gameState) {
    if (!gameState->zoneActive) return;
    int lines = gameState->zoneLines;
    gameState->zoneActive = false;
    gameState->zoneLines = 0;
    gameState->zoneTimer = 0;
    Board *board = gameState->boards->leftBoard;
    int w = board->xBlocks, h = board->yBlocks;
    if (lines > h) lines = h;
    // drop everything above the zen lines by their height
    for (int y = h - 1; y >= 0; y--)
        for (int x = 0; x < w; x++) {
            Block *to = getBlock(board, x, y);
            int sy = y - lines;
            if (sy >= 0) {
                Block *from = getBlock(board, x, sy);
                to->occupied = from->occupied;
                to->color = from->color;
            } else {
                to->occupied = false;
            }
        }
    applyBufferTint(board, gameState->settings);
    int sent = lines > 0 ? (int)lround(lines * gameState->damageMultiplier) : 0;
    gameState->zenReleaseLines = lines;
    gameState->zenReleaseSent = sent;
    gameState->zenReleaseSerial++;
    if (lines > 0) {
        int cancel = sent < gameState->linesToRecieve ? sent : gameState->linesToRecieve;
        // W-316: no cancel chime on a release: the release sound plays
        // instead, and the two together would clip
        gameState->linesToRecieve -= cancel;
        gameState->linesSent += sent - cancel;
        gameState->abilityCharge += sent;
        gameState->attackTotal += sent;
        char text[48];
        snprintf(text, sizeof(text), "zen %d line%s", lines, lines == 1 ? "" : "s");
        setActionText(gameState, text);
        // the callout and the results card's best clear
        ClearCallout c = { "ZEN", "", lines >= ZEN_TIER_LINES ? 3 : 2, CALLOUT_PLAIN };
        snprintf(c.main, sizeof(c.main), "%d LINE%s", lines % 100, lines == 1 ? "" : "S");
        snprintf(gameState->calloutPrefix, sizeof(gameState->calloutPrefix), "%s", c.prefix);
        snprintf(gameState->calloutMain, sizeof(gameState->calloutMain), "%s", c.main);
        gameState->calloutTier = c.tier;
        gameState->calloutKind = c.kind;
        gameState->calloutCombo = 0;
        gameState->calloutAge = 0.0f;
        int rank = clearRank(c, lines, sent);
        if (rank > gameState->bestClearRank) {
            gameState->bestClearRank = rank;
            gameState->bestClearKind = c.kind;
            clearCalloutName(c, gameState->bestClearText, sizeof(gameState->bestClearText));
        }
        playZenReleaseSfx(lines);   // W-316: shatter, boom and crackle, sized by the bank
        shakeScreen(lines >= ZEN_TIER_LINES ? 14.0f : 9.0f);
        spellYell(gameState, "ult");
        // the attack event the cut-ins read: one attack of `sent` raw lines
        gameState->attackSeq++;
        gameState->lastAttackRaw = sent;
        gameState->lastAttackSent = sent - cancel;
    }
    zenSettleFullRows(gameState);
}
bool tryZen(GameState *gameState) {
    if (gameState->characterId != CHARACTER_JIAWEI) return false;
    if (gameState->zoneActive) {
        detonateZone(gameState);
        return true;
    }
    if (gameState->abilityCharge < ZEN_COST) return false;
    gameState->abilityCharge -= ZEN_COST;
    gameState->zoneActive = true;
    gameState->zoneTimer = ZONE_DURATION;
    gameState->zoneLines = 0;
    gameState->zenFlashTimer = ZEN_FLASH_DURATION;
    setActionText(gameState, "zen");
    playSfx(SFX_ZEN_START);
    zenSettleFullRows(gameState);
    return true;
}
static void computeRandomPiece(Board *board, int *typeOut, int *anchorXOut,
                               int *restYOut, int offsOut[4][2]) {
    int type = rand() % 7;
    Mino *mino = spawnMinoOfType(board, type);
    int width = board->xBlocks;
    int range = width - 3;
    moveMinoX(mino, (range > 0 ? rand() % range : 0) - mino->anchor->x);
    while (mino->anchor->x < 0 || mino->block1->x < 0 || mino->block2->x < 0 || mino->block3->x < 0)
        moveMinoX(mino, 1);
    while (mino->anchor->x >= width || mino->block1->x >= width ||
           mino->block2->x >= width || mino->block3->x >= width)
        moveMinoX(mino, -1);
    for (;;) {
        moveMinoY(mino, 1);
        Block *cells[4] = { mino->anchor, mino->block1, mino->block2, mino->block3 };
        bool bad = false;
        for (int i = 0; i < 4; i++)
            if (cells[i]->y >= board->yBlocks || getBlock(board, cells[i]->x, cells[i]->y)->occupied)
                bad = true;
        if (bad) { moveMinoY(mino, -1); break; }
    }
    Block *cells[4] = { mino->anchor, mino->block1, mino->block2, mino->block3 };
    *typeOut = type;
    *anchorXOut = mino->anchor->x;
    *restYOut = mino->anchor->y;
    for (int i = 0; i < 4; i++) {
        offsOut[i][0] = cells[i]->x - mino->anchor->x;
        offsOut[i][1] = cells[i]->y - mino->anchor->y;
    }
    freeMino(mino);
}
static void setupTheoryPiece(GameState *gameState, int boardIdx) {
    if (gameState->theoryFxCount >= 6) return;
    Board *board = boardIdx == 0 ? gameState->boards->leftBoard : gameState->boards->rightBoard;
    for (int p = 0; p < gameState->theoryFxCount; p++) {
        if (gameState->theoryFxBoard[p] != boardIdx) continue;
        for (int c = 0; c < 4; c++) {
            int x = gameState->theoryFxAnchorX[p] + gameState->theoryFxOffs[p][c][0];
            int y = gameState->theoryFxRestY[p] + gameState->theoryFxOffs[p][c][1];
            if (x >= 0 && x < board->xBlocks && y >= 0 && y < board->yBlocks)
                getBlock(board, x, y)->occupied = true;
        }
    }
    int i = gameState->theoryFxCount++;
    gameState->theoryFxBoard[i] = boardIdx;
    computeRandomPiece(board, &gameState->theoryFxType[i], &gameState->theoryFxAnchorX[i],
                       &gameState->theoryFxRestY[i], gameState->theoryFxOffs[i]);
    for (int p = 0; p < i; p++) {
        if (gameState->theoryFxBoard[p] != boardIdx) continue;
        for (int c = 0; c < 4; c++) {
            int x = gameState->theoryFxAnchorX[p] + gameState->theoryFxOffs[p][c][0];
            int y = gameState->theoryFxRestY[p] + gameState->theoryFxOffs[p][c][1];
            if (x >= 0 && x < board->xBlocks && y >= 0 && y < board->yBlocks)
                getBlock(board, x, y)->occupied = false;
        }
    }
    gameState->theoryFxActive = true;
    gameState->theoryFxTimer = THEORY_FX_DURATION;
    gameState->theoryFxLanded = 0;
    gameState->theoryStallTimer = THEORY_STALL;
}
void applyForgetTheTheory(GameState *gameState) {
    if (gameState->characterId != CHARACTER_JIAWEI) return;
    for (int i = 0; i < FORGET_THEORY_PIECES; i++)
        setupTheoryPiece(gameState, 0);
}
static void storeForesightOutline(GameState *gameState, const ForesightSolution *sol) {
    bool seen[10][24];
    int count = 0;
    memset(seen, 0, sizeof(seen));
    for (int p = 0; p < sol->depth; p++)
        for (int c = 0; c < 4; c++) {
            int x = sol->cells[p][c][0];
            int y = sol->cells[p][c][1];
            if (x < 0 || x >= gameState->boards->leftBoard->xBlocks) continue;
            if (y < 0 || y >= gameState->boards->leftBoard->yBlocks) continue;
            if (!seen[x][y]) {
                seen[x][y] = true;
                gameState->foresightCells[count][0] = x;
                gameState->foresightCells[count][1] = y;
                gameState->foresightCells[count][2] = sol->types[p];
                count++;
            }
        }
    for (int i = 0; i < count; i++)
        for (int j = i + 1; j < count; j++) {
            int ai = gameState->foresightCells[i][1] * 10 + gameState->foresightCells[i][0];
            int aj = gameState->foresightCells[j][1] * 10 + gameState->foresightCells[j][0];
            if (aj < ai) {
                int tx = gameState->foresightCells[i][0], ty = gameState->foresightCells[i][1];
                int tt = gameState->foresightCells[i][2];
                gameState->foresightCells[i][0] = gameState->foresightCells[j][0];
                gameState->foresightCells[i][1] = gameState->foresightCells[j][1];
                gameState->foresightCells[i][2] = gameState->foresightCells[j][2];
                gameState->foresightCells[j][0] = tx;
                gameState->foresightCells[j][1] = ty;
                gameState->foresightCells[j][2] = tt;
            }
        }
    gameState->foresightCellCount = count;
    gameState->foresightLines = sol->lines;
    gameState->foresightActive = true;
}
static bool tryForesight(GameState *gameState) {
    if (gameState->cooldownA > 0 || gameState->abilityCharge < FORESIGHT_COST) return false;
    ForesightSolution sol;
    if (!foresightSearch(gameState, &sol)) {
        setActionText(gameState, "no t-spin in sight");
        playSfx(SFX_WHIFF);
        return false;
    }
    gameState->abilityCharge -= FORESIGHT_COST;
    gameState->cooldownA = FORESIGHT_COOLDOWN;
    storeForesightOutline(gameState, &sol);
    setActionText(gameState, "foresight");
    playSfx(SFX_TSPIN);
    return true;
}
static bool trySpike(GameState *gameState) {
    if (gameState->cooldownS > 0 || gameState->abilityCharge < SPIKE_COST) return false;
    gameState->spikeTimer = SPIKE_DURATION;
    gameState->abilityCharge -= SPIKE_COST;
    gameState->cooldownS = SPIKE_COOLDOWN;
    setActionText(gameState, "spike");
    return true;
}
static bool tryCleanStack(GameState *gameState) {
    if (gameState->cooldownD > 0 || gameState->abilityCharge < CLEANSTACK_COST) return false;
    Board *board = gameState->boards->leftBoard;
    for (int x = 0; x < board->xBlocks; x++)
        for (int y = 0; y < board->yBlocks; y++) {
            Block *b = getBlock(board, x, y);
            b->occupied = false;
            b->color = (y < BUFFER_ROWS) ? THEME_WELL_FADE
                                         : THEME_WELL;
        }
    if (gameState->mino != NULL) freeMino(gameState->mino);
    gameState->hasLastPlaced = false;
    spawnMinoNoDelete(gameState);
    if (gameState->ghostMino != NULL) {
        copyMinoPosition(gameState->mino, gameState->ghostMino);
        softDropGhost(gameState);
    }
    gameState->abilityCharge -= CLEANSTACK_COST;
    gameState->cooldownD = CLEANSTACK_COOLDOWN;
    setActionText(gameState, "clean stacking");
    playSfx(SFX_TETORISU);
    spellYell(gameState, "ult");
    return true;
}
bool tryAbility(GameState *gameState, int slot) {
    bool ok = false;
    if (gameState->characterId == CHARACTER_JIAWEI) {
        if (slot == 0) ok = tryUndo(gameState);
        else if (slot == 2) ok = tryZen(gameState);
    } else if (gameState->characterId == CHARACTER_LISA) {
        if (slot == 0) ok = tryForesight(gameState);
        else if (slot == 1) ok = trySpike(gameState);
        else if (slot == 2) ok = tryCleanStack(gameState);
    }
    if (ok && slot != 2) spellYell(gameState, "ability");
    return ok;
}
