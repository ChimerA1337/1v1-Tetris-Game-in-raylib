#include "controller/input.h"
#include "raylib.h"
#include "model/gameState.h"
#include "model/minos.h"
#include "model/tetrisLogic.h"
#include "model/rotation.h"
#include "shared/settings.h"
#include "view/hold.h"
#include "net/network.h"
#include "shared/definitions.h"
#include "shared/audio.h"
#include "model/abilities.h"

// Fixed-timestep input, modern style: raylib is polled exactly once per render
// frame (pollInputEvents) into an event queue; the queue plus held-key state is
// then consumed at a constant FIXED_DT rate (processInputsFixed), so input
// latency and DAS/ARR timing are independent of the render frame rate (which
// OBS recording can throttle). Presses that arrive at an illegal moment (e.g.
// hard drop during the countdown) are buffered for INPUT_BUFFER_MAX_AGE.

static void queuePress(GameState *gameState, InputAction action) {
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

// Apply one queued press immediately (movement/rotation/hold/soft drop/hard drop).
static void applyPress(GameState *gameState, InputAction ev) {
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
            hold(gameState);
            sendInput(gameState, ev);
            break;
        case INPUT_HARD_DROP:
            if (hardDropLegal(gameState)) {
                spawnMino(gameState);
                sendInput(gameState, ev);
            } else {
                bufferPress(gameState, ev); // retry on later ticks, expire after INPUT_BUFFER_MAX_AGE
            }
            break;
        case INPUT_ABILITY_A: tryAbility(gameState, 0); break;
        case INPUT_ABILITY_S: tryAbility(gameState, 1); break;
        case INPUT_ABILITY_D: tryAbility(gameState, 2); break;
        default: break;
    }
}

void pollInputEvents(GameState *gameState) {
    Settings *settings = gameState->settings;
    // latch held state for the fixed-step consumer
    gameState->leftHeld = IsKeyDown(settings->MoveLeft);
    gameState->rightHeld = IsKeyDown(settings->MoveRight);
    gameState->softHeld = IsKeyDown(settings->SoftDrop);
    gameState->shiftHeld = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT);
    // edge-triggered presses go into the queue (consumed at FIXED_DT, so nothing
    // is lost between render frames and simultaneous presses apply in one tick)
    if (IsKeyPressed(settings->HardDrop)) queuePress(gameState, INPUT_HARD_DROP);
    if (IsKeyPressed(settings->SoftDrop) && !gameState->shiftHeld) queuePress(gameState, INPUT_SOFT_DROP);
    if (IsKeyPressed(settings->Hold) && gameState->allowHold) queuePress(gameState, INPUT_HOLD);
    if (IsKeyPressed(settings->MoveLeft)) queuePress(gameState, INPUT_MOVE_LEFT);
    if (IsKeyPressed(settings->MoveRight)) queuePress(gameState, INPUT_MOVE_RIGHT);
    if (IsKeyPressed(settings->RotateLeft)) queuePress(gameState, INPUT_ROTATE_LEFT);
    if (IsKeyPressed(settings->RotateRight)) queuePress(gameState, INPUT_ROTATE_RIGHT);
    if (IsKeyPressed(settings->Rotate180)) queuePress(gameState, INPUT_ROTATE_180);
    if (gameState->characterId != 0 && gameState->countdown <= 0 && !gameState->dead) {
        if (IsKeyPressed(KEY_A)) queuePress(gameState, INPUT_ABILITY_A);
        if (IsKeyPressed(KEY_S)) queuePress(gameState, INPUT_ABILITY_S);
        if (IsKeyPressed(KEY_D)) queuePress(gameState, INPUT_ABILITY_D);
    }
}

void processInputsFixed(GameState *gameState, float dt) {
    // 1. apply all presses queued since the last tick (same-tick simultaneity:
    //    DAS movement and rotation pressed together both happen now)
    for (int i = 0; i < gameState->inputQueueLen; i++)
        applyPress(gameState, gameState->inputQueue[i]);
    gameState->inputQueueLen = 0;

    // 2. retry buffered presses; expire them after INPUT_BUFFER_MAX_AGE
    for (int i = 0; i < gameState->inputBufferLen; i++) {
        gameState->inputBufferAge[i] += dt;
        bool expired = gameState->inputBufferAge[i] > INPUT_BUFFER_MAX_AGE;
        bool fired = false;
        if (!expired && gameState->inputBuffer[i] == INPUT_HARD_DROP && hardDropLegal(gameState)) {
            spawnMino(gameState);
            sendInput(gameState, INPUT_HARD_DROP);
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

    // 3. held movement: DAS at the fixed step rate (left has priority, as before)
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

    // 4. shift + soft drop: descend slowly at SLOW_DROP_RATE cells per second.
    //    Add new shift combos here: each branch maps shift + a held key to its
    //    behavior while the modifier is held.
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
