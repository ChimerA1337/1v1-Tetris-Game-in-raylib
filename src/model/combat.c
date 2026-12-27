// Combat helpers (W-180): stack height, Last Stand and the per-frame combat timers.
#include "model/combat.h"
#include "model/board.h"
#include "view/block.h"
#include "model/tetorisuLogic.h"
#include "view/menu.h"
#include "view/particles.h"
#include "shared/audio.h"
#include "shared/spells.h"
#include "shared/definitions.h"
#include "net/network.h"
#include <math.h>
int stackTopRow(GameState *gameState) {
    Board *board = gameState->boards->leftBoard;
    for (int y = 0; y < board->yBlocks; y++)
        for (int x = 0; x < board->xBlocks; x++)
            if (getBlock(board, x, y)->occupied) return y;
    return board->yBlocks;
}
bool lastStandTrigger(GameState *gameState) {
    if (gameState->lastStandUsed || gameState->lastStandActive) return false;
    if (gameState->dead || gameState->countdown > 0) return false;
    int top = stackTopRow(gameState);
    if (top >= LASTSTAND_ROWS) return false;
    return gameState->linesToRecieve > 0 || top < BUFFER_ROWS;
}
float lastStandRegenMult(GameState *gameState) {
    return gameState->lastStandActive ? LASTSTAND_REGEN_MULT : 1.0f;
}
void lastStandEnd(GameState *gameState) {
    if (!gameState->lastStandActive) return;
    gameState->lastStandActive = false;
    gameState->timeScale = 1.0f;
    if (gameState->dead) return;
    gameState->abilityCharge += LASTSTAND_CHARGE;
    setActionText(gameState, "LAST STAND");
    shakeScreen(6.0f);
    playSfx(SFX_STRIKE);
    if (characterHasAbilities(gameState->characterId)) spellYell(gameState, "laststand");
}
void tickCombat(GameState *gameState, float dt) {
    if (gameState->remoteLastStandFx > 0) gameState->remoteLastStandFx -= dt;
    for (int i = 0; i < gameState->combatTickerCount; i++) gameState->combatTickerAge[i] += dt;
    if (gameState->lastStandActive) {
        gameState->lastStandTimer -= dt;
        int stage = (int)ceilf(gameState->lastStandTimer);
        if (stage != gameState->lastStandHeartbeatStage && stage > 0) {
            gameState->lastStandHeartbeatStage = stage;
            playSfx(SFX_HEARTBEAT);
        }
        if (gameState->lastStandTimer <= 0) lastStandEnd(gameState);
    } else if (lastStandTrigger(gameState)) {
        gameState->lastStandUsed = true;
        gameState->lastStandActive = true;
        gameState->lastStandTimer = LASTSTAND_DURATION;
        gameState->lastStandHeartbeatStage = (int)LASTSTAND_DURATION + 1;
        gameState->timeScale = LASTSTAND_TIMESCALE;
        playSfx(SFX_LASTSTAND);
        sendBroadcast(gameState, BCAST_LASTSTAND, 0);
    }
}
