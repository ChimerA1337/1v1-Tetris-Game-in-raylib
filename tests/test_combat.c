#include "test.h"
#include "model/gameState.h"
#include "model/tetrisLogic.h"
#include "model/minos.h"
#include "model/randomizer.h"
#include "model/board.h"
#include "model/lineSends.h"
#include "model/parry.h"
#include "model/bot.h"
#include "view/block.h"
#include "view/preview.h"
#include "view/hold.h"
#include "shared/settings.h"
#include "shared/definitions.h"
#include "shared/characters.h"
#include "controller/input.h"
#include "net/network.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

static GameState *makeGame(void) {
    GameState *gs = malloc(sizeof(GameState));
    memset(gs, 0, sizeof(GameState));
    gs->botState = NULL;
    gs->botMode = 0;
    gs->botWeights.pps = 1.0f;
    gs->botWeights.allowHold = 1;
    gs->botWeights.parry = 0;
    gs->settings = createSettingsStruct();
    setDefaultSettings(gs->settings);
    gs->baseStartX = gs->settings->StartX;
    gs->boards = createBoards(gs->settings);
    gs->bags = createBags();
    gs->previewCol = createPreviewCol(gs->settings);
    gs->rightPreviewCol = createRightPreviewCol(gs->settings);
    gs->hold = createHold(gs->settings);
    gs->rightHold = createHold(gs->settings);
    gs->networkState = createNetworkState();
    gs->stamina = STAMINA_MAX;
    gs->staminaMax = STAMINA_MAX;
    gs->staminaRegen = STAMINA_REGEN;
    gs->garbageInterval = GARBAGE_INTERVAL;
    gs->garbageDrainInterval = GARBAGE_DRAIN_INTERVAL;
    gs->garbageTimer = GARBAGE_INTERVAL;
    gs->allowHold = 1;
    gs->damageMultiplier = 1.0f;
    gs->defenceMultiplier = 1.0f;
    gs->parryWindow = 1.0f;
    gs->parryCounter = 2;
    gs->timeScale = 1.0f;
    gs->pendingSpinType = -1;
    gs->lastKickTest = -1;
    gs->lastTSpinAnchorX = -1;
    gs->tSwapStoredType = -1;
    gs->pendingStoredType = -1;
    return gs;
}
static void freeGame(GameState *gs) {
    if (gs->mino) freeMino(gs->mino);
    if (gs->ghostMino) freeMino(gs->ghostMino);
    freeBoards(gs->boards);
    freeBags(gs->bags);
    freePreviewCol(gs->previewCol);
    freePreviewCol(gs->rightPreviewCol);
    free(gs->hold);
    free(gs->rightHold);
    freeSettings(gs->settings);
    freeNetworkState(gs->networkState);
    free(gs);
}
static void spawnTestMino(GameState *gs) {
    gs->mino = spawnT(gs->boards->leftBoard);
    gs->ghostMino = copyMino(gs->mino);
}
static void setStackTop(GameState *gs, int row) {
    Board *b = gs->boards->leftBoard;
    getBlock(b, 4, row)->occupied = true;
    getBlock(b, 4, row)->color = RED;
}
void test_parry_in_window_cancels_garbage_and_sends_counter(void) {
    GameState *gs = makeGame();
    spawnTestMino(gs);
    gs->linesToRecieve = 4;
    gs->garbageTimer = 0.5f;
    gs->damageMultiplier = 1.0f;
    gs->parryCounter = 2;
    CHECK(tryParry(gs));
    CHECK(gs->linesToRecieve == 0);
    CHECK(gs->linesSent == 2);
    CHECK(gs->garbageTimer == gs->garbageInterval);
    CHECK(strcmp(gs->actionText, "PARRY!") == 0);
    CHECK(gs->parryFlashTimer > 0);
    freeGame(gs);
}
void test_parry_counter_scales_with_damage_multiplier(void) {
    GameState *gs = makeGame();
    spawnTestMino(gs);
    gs->linesToRecieve = 4;
    gs->garbageTimer = 0.5f;
    gs->parryCounter = 2;
    gs->damageMultiplier = 1.5f;
    CHECK(tryParry(gs));
    CHECK(gs->linesSent == 3);
    gs->linesToRecieve = 4;
    gs->garbageTimer = 0.5f;
    gs->damageMultiplier = 0.8f;
    CHECK(tryParry(gs));
    CHECK(gs->linesSent == 3 + 2);
    freeGame(gs);
}
void test_parry_whiff_outside_window_sets_cooldown(void) {
    GameState *gs = makeGame();
    spawnTestMino(gs);
    gs->linesToRecieve = 4;
    gs->garbageTimer = 3.0f;
    CHECK(!tryParry(gs));
    CHECK(gs->parryCooldown > 0.49f && gs->parryCooldown <= 0.5f);
    CHECK(gs->linesToRecieve == 4);
    CHECK(gs->linesSent == 0);
    CHECK(!tryParry(gs));
    CHECK(gs->linesSent == 0);
    freeGame(gs);
}
void test_parry_without_pending_garbage_does_nothing(void) {
    GameState *gs = makeGame();
    spawnTestMino(gs);
    gs->linesToRecieve = 0;
    gs->garbageTimer = 0.2f;
    CHECK(!tryParry(gs));
    CHECK(gs->parryCooldown == 0);
    CHECK(gs->linesSent == 0);
    freeGame(gs);
}
void test_parry_via_input_event_queue(void) {
    GameState *gs = makeGame();
    spawnTestMino(gs);
    gs->linesToRecieve = 4;
    gs->garbageTimer = 0.4f;
    queuePress(gs, INPUT_PARRY);
    processInputsFixed(gs, FIXED_DT);
    CHECK(gs->linesToRecieve == 0);
    CHECK(gs->linesSent == 2);
    CHECK(gs->inputQueueLen == 0);
    freeGame(gs);
}
void test_character_parry_lean_applied(void) {
    CharacterDef cd;
    getPredefinedCharacter(CHARACTER_LISA, &cd);
    GameState *gs = makeGame();
    spawnTestMino(gs);
    applyCharacter(gs, &cd);
    CHECK(gs->parryWindow == 1.25f);
    CHECK(gs->parryCounter == 3);
    gs->linesToRecieve = 2;
    gs->garbageTimer = 1.2f;
    gs->damageMultiplier = 1.0f;
    CHECK(tryParry(gs));
    CHECK(gs->linesSent == 3);
    freeGame(gs);
}
void test_last_stand_triggers_once_and_scales_time(void) {
    GameState *gs = makeGame();
    spawnTestMino(gs);
    setStackTop(gs, 3);
    gs->linesToRecieve = 2;
    tickCombat(gs, FIXED_DT);
    CHECK(gs->lastStandActive);
    CHECK(gs->lastStandUsed);
    CHECK(gs->timeScale == LASTSTAND_TIMESCALE);
    gs->lastStandTimer = 0.001f;
    tickCombat(gs, FIXED_DT);
    CHECK(!gs->lastStandActive);
    CHECK(gs->timeScale == 1.0f);
    tickCombat(gs, FIXED_DT);
    CHECK(!gs->lastStandActive);
    freeGame(gs);
}
void test_last_stand_no_trigger_when_stack_low(void) {
    GameState *gs = makeGame();
    spawnTestMino(gs);
    setStackTop(gs, 10);
    gs->linesToRecieve = 2;
    tickCombat(gs, FIXED_DT);
    CHECK(!gs->lastStandActive);
    CHECK(!gs->lastStandUsed);
    freeGame(gs);
}
void test_last_stand_survive_grants_charge(void) {
    GameState *gs = makeGame();
    spawnTestMino(gs);
    setStackTop(gs, 3);
    gs->linesToRecieve = 2;
    tickCombat(gs, FIXED_DT);
    CHECK(gs->lastStandActive);
    float charge0 = gs->abilityCharge;
    for (int i = 0; i < 1500 && gs->lastStandActive; i++)
        tickCombat(gs, FIXED_DT * LASTSTAND_TIMESCALE);
    CHECK(!gs->lastStandActive);
    CHECK(gs->timeScale == 1.0f);
    CHECK(gs->abilityCharge == charge0 + LASTSTAND_CHARGE);
    CHECK(strcmp(gs->actionText, "LAST STAND") == 0);
    freeGame(gs);
}
void test_last_stand_survives_incoming_garbage(void) {
    GameState *gs = makeGame();
    spawnTestMino(gs);
    setStackTop(gs, 5);
    gs->linesToRecieve = 1;
    tickCombat(gs, FIXED_DT);
    CHECK(gs->lastStandActive);
    float charge0 = gs->abilityCharge;
    recieveLines(gs);
    CHECK(!gs->dead);
    CHECK(!gs->lastStandActive);
    CHECK(gs->abilityCharge == charge0 + LASTSTAND_CHARGE);
    freeGame(gs);
}
void test_last_stand_reset_on_rematch(void) {
    GameState *gs = makeGame();
    spawnTestMino(gs);
    setStackTop(gs, 3);
    gs->linesToRecieve = 2;
    tickCombat(gs, FIXED_DT);
    CHECK(gs->lastStandActive);
    resetGame(gs);
    CHECK(!gs->lastStandUsed);
    CHECK(!gs->lastStandActive);
    CHECK(gs->timeScale == 1.0f);
    CHECK(gs->parryCooldown == 0);
    freeGame(gs);
}
void test_last_stand_regen_mult(void) {
    GameState *gs = makeGame();
    CHECK(lastStandRegenMult(gs) == 1.0f);
    gs->lastStandActive = true;
    CHECK(lastStandRegenMult(gs) == LASTSTAND_REGEN_MULT);
    freeGame(gs);
}
void test_bot_parry_weight_gated(void) {
    GameState *gs = makeGame();
    spawnTestMino(gs);
    gs->botMode = 2;
    gs->linesToRecieve = 3;
    gs->garbageTimer = 0.3f;
    gs->botWeights.parry = 0;
    botTickAuto(gs);
    CHECK(gs->linesToRecieve == 3);
    CHECK(gs->linesSent == 0);
    gs->garbageTimer = 0.3f;
    gs->botWeights.parry = 1;
    botTickAuto(gs);
    CHECK(gs->linesToRecieve == 0);
    CHECK(gs->linesSent == 2);
    freeGame(gs);
}
