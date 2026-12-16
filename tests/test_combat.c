#include "test.h"
#include "model/gameState.h"
#include "model/tetorisuLogic.h"
#include "model/minos.h"
#include "model/randomizer.h"
#include "model/board.h"
#include "model/lineSends.h"
#include "model/parry.h"
#include "model/abilities.h"
#include "model/bot.h"
#include "view/block.h"
#include "view/preview.h"
#include "view/hold.h"
#include "shared/settings.h"
#include "shared/definitions.h"
#include "shared/characters.h"
#include "controller/input.h"
#include "view/menu.h"
#include "view/stats.h"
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
void test_broadcast_fires_once_per_transition(void) {
    GameState *gs = makeGame();
    BroadcastPayload b;
    memset(&b, 0, sizeof(b));
    b.seq = 1;
    b.event = BCAST_PARRY;
    b.lines = 4;
    snprintf(b.name, sizeof(b.name), "Jiawei");
    NetMessage msg = { MSG_BROADCAST, sizeof(BroadcastPayload) };
    handleNetMessage(gs, &msg, (char *)&b, sizeof(BroadcastPayload));
    CHECK(gs->combatTickerCount == 1);
    CHECK(gs->remoteParryFlash > 0);
    CHECK(strstr(gs->combatTicker[0], "parried 4 lines") != NULL);
    handleNetMessage(gs, &msg, (char *)&b, sizeof(BroadcastPayload));
    CHECK(gs->combatTickerCount == 1);
    b.seq = 2;
    b.event = BCAST_LASTSTAND;
    handleNetMessage(gs, &msg, (char *)&b, sizeof(BroadcastPayload));
    CHECK(gs->combatTickerCount == 2);
    CHECK(gs->remoteLastStandFx > 0);
    CHECK(strstr(gs->combatTicker[1], "LAST STAND") != NULL);
    NetMessage bad = { MSG_BROADCAST, 3 };
    handleNetMessage(gs, &bad, (char *)&b, 3);
    CHECK(gs->combatTickerCount == 2);
    sendBroadcast(gs, BCAST_EMOTE, 0);
    CHECK(gs->combatTickerCount == 3);
    CHECK(strstr(gs->combatTicker[2], "good duel") != NULL);
    freeGame(gs);
}
void test_rematch_latch_no_double_start(void) {
    GameState *gs = makeGame();
    gs->menuState = createMenuState(gs);
    gs->networkState->player = server;
    gs->networkState->seriesFormat = 3;
    gs->networkState->rematchSelf = true;
    uint8_t one = 1;
    NetMessage msg = { MSG_REMATCH, 1 };
    handleNetMessage(gs, &msg, (char *)&one, 1);
    CHECK(gs->countdown == 3.0f);
    CHECK(gs->networkState->inSeries);
    CHECK(gs->networkState->seriesFormat == 3);
    CHECK(!gs->networkState->rematchPeer);
    CHECK(!gs->networkState->startLatched);
    gs->countdown = 0.5f;
    handleNetMessage(gs, &msg, (char *)&one, 1);
    CHECK(gs->countdown == 0.5f);
    freeMenuState(gs->menuState);
    freeGame(gs);
}
void test_bo3_series_three_rounds_start(void) {
    GameState *gs = makeGame();
    gs->menuState = createMenuState(gs);
    gs->networkState->player = server;
    gs->networkState->seriesFormat = 3;
    uint8_t one = 1;
    NetMessage msg = { MSG_REMATCH, 1 };
    for (int round = 0; round < 3; round++) {
        gs->countdown = 0.5f;
        gs->networkState->rematchSelf = true;
        handleNetMessage(gs, &msg, (char *)&one, 1);
        CHECK(gs->countdown == 3.0f);
        CHECK(gs->networkState->inSeries);
    }
    CHECK(gs->networkState->seriesWinsSelf == 0);
    freeMenuState(gs->menuState);
    freeGame(gs);
}
void test_series_death_records_result_and_majority_ends(void) {
    GameState *gs = makeGame();
    gs->menuState = createMenuState(gs);
    gs->networkState->player = server;
    gs->networkState->inSeries = true;
    gs->networkState->seriesFormat = 3;
    seriesOnMatchEnd(gs, true);
    CHECK(gs->networkState->seriesWinsSelf == 1);
    CHECK(gs->networkState->inSeries);
    seriesOnMatchEnd(gs, true);
    CHECK(gs->networkState->seriesWinsSelf == 2);
    CHECK(!gs->networkState->inSeries);
    freeMenuState(gs->menuState);
    freeGame(gs);
}
void test_key_repeat_timer_is_per_field(void) {
    float t1 = 0.0f, t2 = 0.0f;
    bool fired = false;
    for (int i = 0; i < 60; i++)
        if (keyRepeatTick(true, 0.016f, &t1)) fired = true;
    CHECK(fired);
    CHECK(!keyRepeatTick(true, 0.016f, &t2));
    CHECK(t2 > 0.0f);
    CHECK(!keyRepeatTick(false, 0.016f, &t1));
    CHECK(t1 == 0.0f);
}
void test_ticker_text_clipped_to_rect(void) {
    GameState *gs = makeGame();
    char longText[80];
    memset(longText, 'W', 70);
    longText[70] = '\0';
    tickerPush(gs, BCAST_PARRY, longText);
    CHECK(strlen(gs->combatTicker[0]) == 24);
    freeGame(gs);
}
void test_series_score_counting_and_completion(void) {
    GameState *gs = makeGame();
    NetworkState *net = gs->networkState;
    net->inSeries = true;
    net->seriesFormat = 3;
    seriesRecordResult(gs, true);
    CHECK(net->seriesWinsSelf == 1);
    CHECK(net->inSeries);
    seriesRecordResult(gs, true);
    CHECK(net->seriesWinsSelf == 2);
    CHECK(!net->inSeries);
    net->inSeries = true;
    net->seriesFormat = 5;
    net->seriesWinsSelf = 0;
    net->seriesWinsPeer = 0;
    seriesRecordResult(gs, false);
    seriesRecordResult(gs, false);
    CHECK(net->seriesWinsPeer == 2);
    CHECK(net->inSeries);
    CHECK(seriesWinnerSelf(net) == false);
    freeGame(gs);
}
void test_charge_carryover_series_decay(void) {
    GameState *gs = makeGame();
    gs->networkState->inSeries = true;
    gs->abilityCharge = 100.0f;
    gs->cooldownA = 7.0f;
    resetGame(gs);
    CHECK(gs->abilityCharge == 90.0f);
    CHECK(gs->cooldownA == 7.0f);
    gs->networkState->inSeries = false;
    gs->abilityCharge = 100.0f;
    gs->cooldownA = 7.0f;
    resetGame(gs);
    CHECK(gs->abilityCharge == 0);
    CHECK(gs->cooldownA == 0);
    freeGame(gs);
}
void test_msg_start_carries_series_format_and_charge(void) {
    GameState *gs = makeGame();
    gs->menuState = createMenuState(gs);
    uint8_t payload[5];
    uint32_t seed = 99;
    memcpy(payload, &seed, sizeof(uint32_t));
    payload[4] = 5;
    NetMessage msg = { MSG_START, 5 };
    handleNetMessage(gs, &msg, (char *)payload, 5);
    CHECK(gs->networkState->seriesFormat == 5);
    CHECK(gs->networkState->inSeries);
    freeMenuState(gs->menuState);
    freeGame(gs);
    GameState *gs2 = makeGame();
    gs2->menuState = createMenuState(gs2);
    NetMessage msg2 = { MSG_START, 4 };
    handleNetMessage(gs2, &msg2, (char *)&seed, 4);
    CHECK(!gs2->networkState->inSeries);
    freeMenuState(gs2->menuState);
    freeGame(gs2);
    GameState *gs3 = makeGame();
    gs3->menuState = createMenuState(gs3);
    gs3->networkState->inSeries = true;
    gs3->abilityCharge = 100.0f;
    gs3->cooldownS = 3.0f;
    handleNetMessage(gs3, &msg, (char *)payload, 5);
    CHECK(gs3->abilityCharge == 90.0f);
    CHECK(gs3->cooldownS == 3.0f);
    freeMenuState(gs3->menuState);
    freeGame(gs3);
}
static int countOcc(Board *board) {
    int n = 0;
    for (int x = 0; x < board->xBlocks; x++)
        for (int y = 0; y < board->yBlocks; y++)
            if (getBlock(board, x, y)->occupied) n++;
    return n;
}
void test_forget_the_theory_only_own_board(void) {
    GameState *gs = makeGame();
    gs->characterId = CHARACTER_JIAWEI;
    gs->botState = makeGame();
    Board *opp = gs->botState->boards->leftBoard;
    int oppBefore = countOcc(opp);
    int ownBefore = countOcc(gs->boards->leftBoard);
    applyForgetTheTheory(gs);
    CHECK(gs->theoryFxCount == FORGET_THEORY_PIECES);
    for (int i = 0; i < gs->theoryFxCount; i++)
        CHECK(gs->theoryFxBoard[i] == 0);
    CHECK(gs->botState->theoryFxCount == 0);
    CHECK(countOcc(opp) == oppBefore);
    tickCharacterAbilities(gs, THEORY_FX_DURATION + 0.01f);
    CHECK(countOcc(gs->boards->leftBoard) > ownBefore);
    freeGame(gs->botState);
    freeGame(gs);
}
void test_garbage_timer_default_3s_and_characters(void) {
    CHECK(GARBAGE_INTERVAL == 3.0f);
    GameState *gs = makeGame();
    CHECK(gs->garbageInterval == 3.0f);
    CHECK(gs->garbageTimer == 3.0f);
    freeGame(gs);
    CharacterDef j, l;
    getPredefinedCharacter(CHARACTER_JIAWEI, &j);
    getPredefinedCharacter(CHARACTER_LISA, &l);
    CHECK(j.garbageInterval == 3.0f);
    CHECK(l.garbageInterval == 3.0f);
}
void test_garbage_edge_glow_and_siren_flags_final_second(void) {
    GameState *gs = makeGame();
    gs->garbageInterval = 3.0f;
    gs->linesToRecieve = 4;
    gs->garbageTimer = 1.5f;
    tickGarbageTimer(gs, 0.6f);
    CHECK(gs->garbageEdgeGlow);
    CHECK(gs->garbageSiren);
    gs->linesToRecieve = 2;
    gs->garbageTimer = 2.0f;
    tickGarbageTimer(gs, 0.5f);
    CHECK(!gs->garbageEdgeGlow);
    CHECK(!gs->garbageSiren);
    gs->linesToRecieve = 0;
    gs->garbageTimer = 2.5f;
    tickGarbageTimer(gs, 0.1f);
    CHECK(!gs->garbageEdgeGlow);
    freeGame(gs);
}
void test_garbage_push_anim_set_on_receive(void) {
    GameState *gs = makeGame();
    spawnTestMino(gs);
    gs->linesToRecieve = 2;
    recieveLines(gs);
    CHECK(gs->boards->leftBoard->pushAnim > 0.14f);
    CHECK(gs->boards->leftBoard->pushAnim <= GARBAGE_PUSH_DURATION + 0.001f);
    resetGame(gs);
    CHECK(gs->boards->leftBoard->pushAnim == 0);
    freeGame(gs);
}
void test_combat_ticker_initialized_and_hostile_broadcast_safe(void) {
    GameState *gs = createGameState();
    CHECK(gs->combatTickerCount == 0);
    CHECK(gs->remoteParryFlash == 0);
    CHECK(gs->remoteLastStandFx == 0);
    BroadcastPayload b;
    memset(&b, 0xFF, sizeof(b));
    NetMessage msg = { MSG_BROADCAST, (uint16_t)sizeof(BroadcastPayload) };
    handleNetMessage(gs, &msg, (char *)&b, sizeof(b));
    CHECK(gs->combatTickerCount >= 0 && gs->combatTickerCount <= 4);
    for (int i = 0; i < 10; i++) tickerPush(gs, BCAST_PARRY, "hostile peer parried 9 lines!");
    CHECK(gs->combatTickerCount == 4);
    resetGame(gs);
    CHECK(gs->combatTickerCount == 0);
    freeGameState(gs);
}
void test_recieve_lines_zero_defence_no_trap(void) {
    GameState *gs = makeGame();
    spawnTestMino(gs);
    gs->defenceMultiplier = 0.0f;
    gs->linesToRecieve = 5;
    recieveLines(gs);
    CHECK(gs->linesToRecieve == 0);
    gs->defenceMultiplier = 0.0f;
    gs->linesToRecieve = 100000;
    recieveLines(gs);
    CHECK(gs->linesToRecieve == 0);
    freeGame(gs);
}
