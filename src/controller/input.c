#include "controller/input.h"
#include "controller/autopilot.h"
#include "shared/characters.h"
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
#include "model/combat.h"
#include "model/replay.h"
#include "model/holdAction.h"
#include "view/menu.h"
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
    // W-317: Forget the Theory's stall holds drops (buffered like the countdown)
    if ((ev == INPUT_HARD_DROP || ev == INPUT_SOFT_DROP) && placementStalled(gameState)) return true;
    if (ev == INPUT_HARD_DROP) return !hardDropLegal(gameState);
    if (ev == INPUT_ABILITY_A || ev == INPUT_ABILITY_S || ev == INPUT_ABILITY_D) return false;
    if (gameState->countdown > 0 || gameState->dead || gameState->mino == NULL) return true;
    return false;
}
static void applyPress(GameState *gameState, InputAction ev) {
    replayRecord(gameState, gameState->frameIndex, (int)ev);
    if (pressBlocked(gameState, ev)) {
        // W-401: a hard drop refused only for lack of stamina gets a soft knock
        // (at most one per NO_STAMINA_SFX_GAP, so mashing stays quiet)
        if (ev == INPUT_HARD_DROP && gameState->countdown <= 0 && !gameState->dead &&
            !placementStalled(gameState) && gameState->stamina < STAMINA_COST &&
            gameState->noStaminaSfxTimer <= 0) {
            playSfx(SFX_NO_STAMINA);
            gameState->noStaminaSfxTimer = NO_STAMINA_SFX_GAP;
        }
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
        default: break;
    }
}
void applyInputAction(GameState *gameState, InputAction action) {
    applyPress(gameState, action);
}
// W-460: the slow-drop key is a bind (Left Shift by default). A Shift bind
// takes either Shift, as the hardcoded slow drop did (the row reads "Shift"),
// unless the other Shift is bound to something else.
static int shiftTwin(int key) {
    if (key == KEY_LEFT_SHIFT) return KEY_RIGHT_SHIFT;
    if (key == KEY_RIGHT_SHIFT) return KEY_LEFT_SHIFT;
    return 0;
}
bool slowDropBindHeld(Settings *settings, bool (*keyDown)(int key)) {
    int key = settings->SlowDrop;
    if (keyDown(key)) return true;
    int twin = shiftTwin(key);
    if (twin == 0) return false;
    for (int i = 0; i < SETTINGS_BIND_COUNT; i++)
        if (*settingsBind(settings, i) == twin) return false;
    return keyDown(twin);
}
void pollInputEvents(GameState *gameState) {
    Settings *settings = gameState->settings;
    gameState->leftHeld = uiKeyDown(settings->MoveLeft);
    gameState->rightHeld = uiKeyDown(settings->MoveRight);
    gameState->softHeld = uiKeyDown(settings->SoftDrop);
    gameState->shiftHeld = slowDropBindHeld(settings, uiKeyDown);
    if (uiKeyPressed(settings->HardDrop)) queuePress(gameState, INPUT_HARD_DROP);
    if (uiKeyPressed(settings->SoftDrop) && !gameState->shiftHeld) queuePress(gameState, INPUT_SOFT_DROP);
    if (uiKeyPressed(settings->Hold) && gameState->allowHold) queuePress(gameState, INPUT_HOLD);
    if (uiKeyPressed(settings->MoveLeft)) queuePress(gameState, INPUT_MOVE_LEFT);
    if (uiKeyPressed(settings->MoveRight)) queuePress(gameState, INPUT_MOVE_RIGHT);
    if (uiKeyPressed(settings->RotateLeft)) queuePress(gameState, INPUT_ROTATE_LEFT);
    if (uiKeyPressed(settings->RotateRight)) queuePress(gameState, INPUT_ROTATE_RIGHT);
    if (uiKeyPressed(settings->Rotate180)) queuePress(gameState, INPUT_ROTATE_180);
    if (characterHasAbilities(gameState->characterId) && gameState->countdown <= 0 && !gameState->dead) {
        if (uiKeyPressed(settings->Ability1)) queuePress(gameState, INPUT_ABILITY_A);
        if (uiKeyPressed(settings->Ability2)) queuePress(gameState, INPUT_ABILITY_S);
        if (uiKeyPressed(settings->Ability3)) queuePress(gameState, INPUT_ABILITY_D);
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
    if (gameState->shiftHeld && gameState->softHeld && gameState->mino != NULL && !placementStalled(gameState)) {
        gameState->slowDropTimer += dt;
        while (gameState->slowDropTimer >= 1.0f / SLOW_DROP_RATE) {
            gameState->slowDropTimer -= 1.0f / SLOW_DROP_RATE;
            softDropOne(gameState);
        }
    } else {
        gameState->slowDropTimer = 0;
    }
}
bool holdActionEnabled(GameState *gameState) {
    if (gameState->menuState == NULL) return false;
    WhichMenu m = gameState->menuState->whichMenu;
    if (m == gamingMenu) {
        if (gameState->paused) return false;
        // solo restarts even from a top-out; vs bot only forfeits a live match
        return gameState->botState == NULL || matchLive(gameState);
    }
    if (m == multiplayerMenu) {
        NetworkState *n = gameState->networkState;
        return netRoundLive(n) && !gameState->dead && !n->deathHandled;
    }
    return false;
}
HoldOutcome holdActionCurrentOutcome(GameState *gameState) {
    bool online = gameState->menuState != NULL && gameState->menuState->whichMenu == multiplayerMenu;
    return holdActionOutcome(online, gameState->botState != NULL);
}
// The same restart as Enter after a top-out in main.c: fresh seed, countdown.
static void holdRestart(GameState *gameState) {
    GameState *bot = gameState->botState;
    resetGame(gameState);
    gameState->countdown = 3.0f;
    gameState->countdownStage = 0;
    if (bot != NULL) {
        resetGame(bot);
        bot->countdown = 3.0f;
        bot->countdownStage = 0;
    }
    gameState->inputQueueLen = 0;
    gameState->inputBufferLen = 0;
}
HoldActionEvent holdActionApply(GameState *gameState, bool down, float dt) {
    bool enabled = holdActionEnabled(gameState);
    HoldActionEvent ev = holdActionUpdate(&gameState->holdAction, down, enabled, dt);
    if (ev == HOLD_EVENT_TICK) {
        int t = gameState->holdAction.ticks;
        playSfx(t <= 1 ? SFX_HOLD_TICK1 : (t == 2 ? SFX_HOLD_TICK2 : SFX_HOLD_TICK3));
    } else if (ev == HOLD_EVENT_TRIGGER) {
        playSfx(SFX_HOLD_CONFIRM);
        HoldOutcome outcome = holdActionCurrentOutcome(gameState);
        dbgLog("hold action fired: %s", outcome == HOLD_OUTCOME_RESTART ? "restart" : "forfeit");
        // never recorded as a replay input: a restart starts a new replay
        // (resetGame), a forfeit simply ends this one
        if (outcome == HOLD_OUTCOME_RESTART) holdRestart(gameState);
        else if (outcome == HOLD_OUTCOME_FORFEIT_ONLINE) netForfeit(gameState);
        else {
            gameState->cheats.godmode = false;  // a forfeit is meant: /godmode must not undo it
            gameState->forfeited = true;        // W-370: a bot series scores it as a forfeit
            gameState->dead = true;
        }
    }
    return ev;
}
void holdActionStep(GameState *gameState, float dt) {
    holdActionApply(gameState, uiKeyDown(gameState->settings->Restart), dt);
}
