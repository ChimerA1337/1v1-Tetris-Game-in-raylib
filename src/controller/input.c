#include "controller/input.h"
#include "controller/autopilot.h"
#include "raylib.h"
#include "model/gameState.h"
#include "model/minos.h"
#include "model/tetorisuLogic.h"
#include "model/rotation.h"
#include "shared/settings.h"
#include "view/hold.h"
#include "shared/debug.h"
#include "net/network.h"
#include "shared/definitions.h"
#include "shared/audio.h"
#include "model/abilities.h"
#include "model/parry.h"
#include "model/replay.h"
void queuePress(GameState *gameState, InputAction action) {
    if (gameState->inputQueueLen < 32)
        gameState->inputQueue[gameState->inputQueueLen++] = action;
}
static void bufferPress(GameState *gameState, InputAction action) {
    if (gameState->inputBufferLen < 8) {
        gameState->inputBuffer[gameState->inputBufferLen] = action;
        gameState->inputBufferAge[gameState->inputBufferLen] = 0.0f;
        gameState->inputBufferLen++;
    }
}
static bool hardDropLegal(GameState *gameState) {
    return gameState->countdown <= 0 && gameState->stamina >= STAMINA_COST && !gameState->dead;
}
static bool pressBlocked(GameState *gameState, InputAction ev) {
    if (ev == INPUT_HARD_DROP) return !hardDropLegal(gameState);
    if (ev == INPUT_ABILITY_A || ev == INPUT_ABILITY_S || ev == INPUT_ABILITY_D) return false;
    if (gameState->countdown > 0 || gameState->dead || gameState->mino == NULL) return true;
    return false;
}
static void applyPress(GameState *gameState, InputAction ev) {
    replayRecord(gameState, gameState->frameIndex, (int)ev);
    if (pressBlocked(gameState, ev)) {
        bufferPress(gameState, ev);
        return;
    }
    switch (ev) {
        case INPUT_MOVE_LEFT:
            applyAndLogInput(gameState, moveLeft, FINESSE_LEFT, true);
            sendInput(gameState, ev);
            break;
        case INPUT_MOVE_RIGHT:
            applyAndLogInput(gameState, moveRight, FINESSE_RIGHT, true);
            sendInput(gameState, ev);
            break;
        case INPUT_ROTATE_LEFT:
            applyAndLogInput(gameState, rotateLeft, FINESSE_ROTATE_LEFT, true);
            sendInput(gameState, ev);
            break;
        case INPUT_ROTATE_RIGHT:
            applyAndLogInput(gameState, rotateRight, FINESSE_ROTATE_RIGHT, true);
            sendInput(gameState, ev);
            break;
        case INPUT_ROTATE_180:
            applyAndLogInput(gameState, rotate180, FINESSE_ROTATE_180, true);
            sendInput(gameState, ev);
            break;
        case INPUT_SOFT_DROP:
            softDrop(gameState);
            sendInput(gameState, ev);
            break;
        case INPUT_HOLD:
            dbgLog("hold pressed (hasMino=%d)", gameState->hold && gameState->hold->hasMino);
            hold(gameState);
            sendInput(gameState, ev);
            break;
        case INPUT_HARD_DROP:
            spawnMino(gameState);
            sendInput(gameState, ev);
            break;
        case INPUT_ABILITY_A: tryAbility(gameState, 0); break;
        case INPUT_ABILITY_S: tryAbility(gameState, 1); break;
        case INPUT_ABILITY_D: tryAbility(gameState, 2); break;
        case INPUT_PARRY:
            tryParry(gameState);
            sendInput(gameState, ev);
            break;
        default: break;
    }
}
void applyInputAction(GameState *gameState, InputAction action) {
    applyPress(gameState, action);
}
void pollInputEvents(GameState *gameState) {
    Settings *settings = gameState->settings;
    gameState->leftHeld = uiKeyDown(settings->MoveLeft);
    gameState->rightHeld = uiKeyDown(settings->MoveRight);
    gameState->softHeld = uiKeyDown(settings->SoftDrop);
    gameState->shiftHeld = uiKeyDown(KEY_LEFT_SHIFT) || uiKeyDown(KEY_RIGHT_SHIFT);
    if (uiKeyPressed(settings->HardDrop)) queuePress(gameState, INPUT_HARD_DROP);
    if (uiKeyPressed(settings->SoftDrop) && !gameState->shiftHeld) queuePress(gameState, INPUT_SOFT_DROP);
    if (uiKeyPressed(settings->Hold) && gameState->allowHold) queuePress(gameState, INPUT_HOLD);
    if (uiKeyPressed(settings->MoveLeft)) queuePress(gameState, INPUT_MOVE_LEFT);
    if (uiKeyPressed(settings->MoveRight)) queuePress(gameState, INPUT_MOVE_RIGHT);
    if (uiKeyPressed(settings->RotateLeft)) queuePress(gameState, INPUT_ROTATE_LEFT);
    if (uiKeyPressed(settings->RotateRight)) queuePress(gameState, INPUT_ROTATE_RIGHT);
    if (uiKeyPressed(settings->Rotate180)) queuePress(gameState, INPUT_ROTATE_180);
    if (uiKeyPressed(settings->Parry)) queuePress(gameState, INPUT_PARRY);
    if (gameState->characterId != 0 && gameState->countdown <= 0 && !gameState->dead) {
        if (uiKeyPressed(KEY_A)) queuePress(gameState, INPUT_ABILITY_A);
        if (uiKeyPressed(KEY_S)) queuePress(gameState, INPUT_ABILITY_S);
        if (uiKeyPressed(KEY_D)) queuePress(gameState, INPUT_ABILITY_D);
    }
}
void processInputsFixed(GameState *gameState, float dt) {
    gameState->moveSfxGap += dt;
    for (int i = 0; i < gameState->inputQueueLen; i++)
        applyPress(gameState, gameState->inputQueue[i]);
    gameState->inputQueueLen = 0;
    for (int i = 0; i < gameState->inputBufferLen; i++) {
        gameState->inputBufferAge[i] += dt;
        bool expired = gameState->inputBufferAge[i] > INPUT_BUFFER_MAX_AGE;
        bool fired = false;
        if (!expired && !pressBlocked(gameState, gameState->inputBuffer[i])) {
            applyPress(gameState, gameState->inputBuffer[i]);
            fired = true;
        }
        if (expired || fired) {
            for (int j = i; j < gameState->inputBufferLen - 1; j++) {
                gameState->inputBuffer[j] = gameState->inputBuffer[j + 1];
                gameState->inputBufferAge[j] = gameState->inputBufferAge[j + 1];
            }
            gameState->inputBufferLen--;
            i--;
        }
    }
    if (gameState->leftHeld && !gameState->rightHeld) {
        DasAction das = updateDas(gameState, dt);
        if (das == DAS_EDGE) applyAndLogInput(gameState, dasLeftToEdge, FINESSE_DAS_LEFT, false);
        else if (das == DAS_STEP) applyAndLogInput(gameState, moveLeft, FINESSE_DAS_LEFT, true);
    } else if (gameState->rightHeld && !gameState->leftHeld) {
        DasAction das = updateDas(gameState, dt);
        if (das == DAS_EDGE) applyAndLogInput(gameState, dasRightToEdge, FINESSE_DAS_RIGHT, false);
        else if (das == DAS_STEP) applyAndLogInput(gameState, moveRight, FINESSE_DAS_RIGHT, true);
    } else {
        resetDas(gameState);
    }
    if (gameState->shiftHeld && gameState->softHeld && gameState->mino != NULL) {
        gameState->slowDropTimer += dt;
        while (gameState->slowDropTimer >= 1.0f / SLOW_DROP_RATE) {
            gameState->slowDropTimer -= 1.0f / SLOW_DROP_RATE;
            softDropOne(gameState);
        }
    } else {
        gameState->slowDropTimer = 0;
    }
}
