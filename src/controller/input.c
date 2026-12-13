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
//#include <stdio.h>

// Shift-modified inputs. Add new shift combos here: each branch maps
// shift + a held key to its behavior while the modifier is held.
static void handleShiftInputs(GameState *gameState, bool shiftHeld) {
    Settings *settings = gameState->settings;
    if (!shiftHeld) {
        gameState->slowDropTimer = 0;
        return;
    }
    // shift + soft drop: descend slowly at SLOW_DROP_RATE cells per second
    if (IsKeyDown(settings->SoftDrop) && gameState->mino != NULL) {
        gameState->slowDropTimer += GetFrameTime();
        while (gameState->slowDropTimer >= 1.0f / SLOW_DROP_RATE) {
            gameState->slowDropTimer -= 1.0f / SLOW_DROP_RATE;
            softDropOne(gameState);
        }
    } else {
        gameState->slowDropTimer = 0;
    }
}

void handleInput(GameState *gameState) {
    Settings *settings = gameState->settings;
    bool shiftHeld = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT);
    handleShiftInputs(gameState, shiftHeld);
    // hard drop is blocked while the 3-2-1 countdown runs or when stamina is
    // too low to place a mino; everything else stays responsive
    if(IsKeyPressed(settings->HardDrop) && gameState->countdown <= 0
       && gameState->stamina >= STAMINA_COST) {
        spawnMino(gameState);
        sendInput(gameState, INPUT_HARD_DROP);
    }
    if(IsKeyPressed(settings->SoftDrop) && !shiftHeld) {
        softDrop(gameState);
        sendInput(gameState, INPUT_SOFT_DROP);
    }
    if(IsKeyPressed(settings->Hold) && gameState->allowHold) {
        hold(gameState);
        sendInput(gameState, INPUT_HOLD);
    }

    if(IsKeyPressed(settings->MoveLeft)) {
        applyAndLogInput(gameState, moveLeft, FINESSE_LEFT, true);
        sendInput(gameState, INPUT_MOVE_LEFT);
    }
    else if(IsKeyDown(settings->MoveLeft)) {
        DasAction das = updateDas(gameState, GetFrameTime());
        if (das == DAS_EDGE) applyAndLogInput(gameState, dasLeftToEdge, FINESSE_DAS_LEFT, false);
        else if (das == DAS_STEP) applyAndLogInput(gameState, moveLeft, FINESSE_DAS_LEFT, true);
    }
    else if(!IsKeyDown(settings->MoveRight)) resetDas(gameState);


    if(IsKeyPressed(settings->MoveRight)) {
        applyAndLogInput(gameState, moveRight, FINESSE_RIGHT, true);
        sendInput(gameState, INPUT_MOVE_RIGHT);
    }
    else if(IsKeyDown(settings->MoveRight)) {
        DasAction das = updateDas(gameState, GetFrameTime());
        if (das == DAS_EDGE) applyAndLogInput(gameState, dasRightToEdge, FINESSE_DAS_RIGHT, false);
        else if (das == DAS_STEP) applyAndLogInput(gameState, moveRight, FINESSE_DAS_RIGHT, true);
    }
    else if(!IsKeyDown(settings->MoveLeft)) resetDas(gameState);

    if(IsKeyPressed(settings->RotateLeft)) {
        applyAndLogInput(gameState, rotateLeft, FINESSE_ROTATE_LEFT, true);
        sendInput(gameState, INPUT_ROTATE_LEFT);
    }
    if(IsKeyPressed(settings->RotateRight)) {
        applyAndLogInput(gameState, rotateRight, FINESSE_ROTATE_RIGHT, true);
        sendInput(gameState, INPUT_ROTATE_RIGHT);
    }
    if(IsKeyPressed(settings->Rotate180)) {
        applyAndLogInput(gameState, rotate180, FINESSE_ROTATE_180, true);
        sendInput(gameState, INPUT_ROTATE_180);
    }
    // character abilities (predefined characters only): A = basic 1, S = basic 2
    // (passive for Jiawei, nothing to trigger), D = ultimate
    if (gameState->characterId != 0 && gameState->countdown <= 0 && !gameState->dead) {
        if (IsKeyPressed(KEY_A)) tryAbility(gameState, 0);
        if (IsKeyPressed(KEY_S)) tryAbility(gameState, 1);
        if (IsKeyPressed(KEY_D)) tryAbility(gameState, 2);
    }
}
