#include "test.h"
#include "model/gameState.h"
#include "model/bot.h"
#include "model/tetorisuLogic.h"
#include "model/minos.h"
#include "model/abilities.h"
#include "shared/characters.h"
#include "shared/definitions.h"
#include "view/block.h"
#include <string.h>
#include <stdio.h>
static int countOccupied(Board *board) {
    int n = 0;
    for (int x = 0; x < board->xBlocks; x++)
        for (int y = 0; y < board->yBlocks; y++)
            if (getBlock(board, x, y)->occupied) n++;
    return n;
}
static void fillColumn(GameState *gs, int x, int height) {
    Board *b = gs->boards->leftBoard;
    for (int i = 0; i < height; i++) {
        Block *blk = getBlock(b, x, b->yBlocks - 1 - i);
        blk->occupied = true;
        blk->color = RED;
    }
}
static void stackHigh(GameState *gs) {
    for (int x = 0; x < gs->boards->leftBoard->xBlocks; x++) fillColumn(gs, x, 20);
}
void test_bot_presets_set_exact_weights(void) {
    GameState *gs = createGameState();
    CHECK(botPresetCount() == 5);
    CHECK(strcmp(botPresetName(0), "Balanced") == 0);
    CHECK(strcmp(botPresetName(1), "Downstacker") == 0);
    CHECK(strcmp(botPresetName(2), "T-spin Spiker") == 0);
    CHECK(strcmp(botPresetName(3), "Garbage Tank") == 0);
    CHECK(strcmp(botPresetName(4), "Aggro") == 0);
    gs->botWeights.staminaMax = 123.0;
    applyBotPreset(gs, 0);
    CHECK(gs->botWeights.landingHeight == -4.500158825);
    CHECK(gs->botWeights.linesCleared == 3.418126810);
    CHECK(gs->botWeights.tSpin == 2.0);
    CHECK(gs->botWeights.lookahead == 5);
    CHECK(gs->botWeights.pps == 1.0f);
    CHECK(gs->botWeights.damageMultiplier == 1.0);
    CHECK(gs->botWeights.staminaMax == 123.0);
    applyBotPreset(gs, 1);
    CHECK(gs->botWeights.landingHeight == -9.0);
    CHECK(gs->botWeights.bumpiness == -2.5);
    CHECK(gs->botWeights.holes == -6.0);
    CHECK(gs->botWeights.lookahead == 3);
    CHECK(gs->botWeights.pps == 4.0f);
    CHECK(gs->botWeights.defenceMultiplier == 1.2);
    applyBotPreset(gs, 2);
    CHECK(gs->botWeights.tSpin == 12.0);
    CHECK(gs->botWeights.wellSums == 6.0);
    CHECK(gs->botWeights.holes == -8.0);
    CHECK(gs->botWeights.combo == 1.5);
    CHECK(gs->botWeights.lookahead == 4);
    applyBotPreset(gs, 3);
    CHECK(gs->botWeights.tetorisu == 6.0);
    CHECK(gs->botWeights.combo == 2.0);
    CHECK(gs->botWeights.damageMultiplier == 1.8);
    CHECK(gs->botWeights.defenceMultiplier == 1.5);
    applyBotPreset(gs, 4);
    CHECK(gs->botWeights.perfectClear == 6.0);
    CHECK(gs->botWeights.combo == 2.5);
    CHECK(gs->botWeights.pps == 8.0f);
    CHECK(gs->botWeights.damageMultiplier == 2.5);
    CHECK(gs->botWeights.defenceMultiplier == 0.6);
    CHECK(gs->botWeights.staminaMax == 123.0);
    applyBotPreset(gs, 99);
    CHECK(gs->botWeights.damageMultiplier == 2.5);
    freeGameState(gs);
}
void test_bot_policy_jiawei_undo_and_zen_on_danger(void) {
    GameState *gs = createGameState();
    CharacterDef jw;
    getPredefinedCharacter(CHARACTER_JIAWEI, &jw);
    applyCharacter(gs, &jw);
    resetGame(gs);
    CHECK(gs->mino != NULL);
    hardDrop(gs);
    CHECK(gs->hasLastPlaced);
    CHECK(!gs->dead);
    stackHigh(gs);
    int before = countOccupied(gs->boards->leftBoard);
    gs->abilityCharge = 100;
    gs->undoCooldown = 0;
    botUseAbilities(gs);
    CHECK(gs->undoCooldown == UNDO_COOLDOWN);
    CHECK(!gs->hasLastPlaced);
    CHECK(countOccupied(gs->boards->leftBoard) == before - 4);
    CHECK(gs->zoneActive);
    CHECK(gs->abilityCharge == 30.0f);
    freeGameState(gs);
}
void test_bot_policy_lisa_spike_cleanstack(void) {
    GameState *gs = createGameState();
    CharacterDef lisa;
    getPredefinedCharacter(CHARACTER_LISA, &lisa);
    applyCharacter(gs, &lisa);
    resetGame(gs);
    freeMino(gs->mino);
    gs->mino = spawnT(gs->boards->leftBoard);
    freeMino(gs->ghostMino);
    gs->ghostMino = copyMino(gs->mino);
    fillColumn(gs, 0, 8);
    gs->abilityCharge = 100;
    gs->cooldownA = 0;
    gs->cooldownS = 0;
    gs->cooldownD = 0;
    botUseAbilities(gs);
    CHECK(!gs->foresightActive);
    CHECK(gs->spikeTimer > 0);
    CHECK(gs->abilityCharge == 100 - SPIKE_COST);
    freeGameState(gs);
    GameState *gs2 = createGameState();
    applyCharacter(gs2, &lisa);
    resetGame(gs2);
    stackHigh(gs2);
    int before = countOccupied(gs2->boards->leftBoard);
    CHECK(before > 0);
    gs2->abilityCharge = 100;
    gs2->cooldownD = 0;
    botUseAbilities(gs2);
    CHECK(gs2->cooldownD == CLEANSTACK_COOLDOWN);
    CHECK(countOccupied(gs2->boards->leftBoard) == 0);
    freeGameState(gs2);
}
void test_bot_plays_as_chosen_character(void) {
    GameState *gs = createGameState();
    gs->botWeights.tSpin = 7.5;
    gs->botCharacterId = CHARACTER_LISA;
    startVsAiGame(gs);
    CHECK(gs->botState != NULL);
    CHECK(gs->botState->characterId == CHARACTER_LISA);
    CHECK(gs->botState->doubleTBag);
    CHECK(gs->botState->botWeights.tSpin == 7.5);
    stopVsAiGame(gs);
    CHECK(gs->botState == NULL);
    gs->botCharacterId = 0;
    startVsAiGame(gs);
    CHECK(gs->botState != NULL && gs->botState->characterId == 0);
    stopVsAiGame(gs);
    freeGameState(gs);
}
void test_bot_board_matches_unsaved_grid_size(void) {
    GameState *gs = createGameState();
    gs->settings->GridWidth = 6;
    gs->settings->GridHeight = 12;
    rebuildBoardLayouts(gs);
    startVsAiGame(gs);
    Board *bot = gs->botState->boards->leftBoard;
    CHECK(bot->xBlocks == 6 && bot->yBlocks == 12);
    CHECK(gs->botState->settings->StartX > gs->settings->StartX);
    stopVsAiGame(gs);
    freeGameState(gs);
}
void test_ability_policy_round_trip_and_costs(void) {
    setCharactersFile("/tmp/test_policy_chars.txt");
    CharacterDef c;
    defaultCharacter(&c, "Testy");
    c.characterId = CHARACTER_LISA;
    c.policy.useA = 0;
    c.policy.useS = 1;
    c.policy.useD = 1;
    c.policy.chargeA = 3;
    c.policy.chargeS = 2;
    c.policy.chargeD = 5;
    c.policy.dangerRows = 9;
    c.policy.garbageWindow = 2.5f;
    CHECK(saveCharacters(&c, 1));
    CharacterDef out[MAX_CHARACTERS];
    int n = loadCharacters(out, MAX_CHARACTERS);
    int found = -1;
    for (int i = 0; i < n; i++)
        if (out[i].characterId == CHARACTER_LISA && strcmp(out[i].name, "Testy") == 0) found = i;
    CHECK(found >= 0);
    if (found >= 0) {
        CHECK(out[found].policy.useA == 0);
        CHECK(out[found].policy.chargeD == 5);
        CHECK(out[found].policy.dangerRows == 9);
        CHECK(out[found].policy.garbageWindow == 2.5f);
    }
    setCharactersFile(NULL);
    AbilityPolicy pol;
    getAbilityPolicy(CHARACTER_LISA, &pol);
    CHECK(pol.useA == 1 && pol.useS == 1 && pol.useD == 1);
    CHECK(pol.dangerRows == 6);
    CHECK(pol.garbageWindow == 3.0f);
    getAbilityPolicy(CHARACTER_JIAWEI, &pol);
    CHECK(pol.useA == 1 && pol.useS == 0 && pol.useD == 1);
    CHECK(abilityBaseCost(CHARACTER_LISA, 0) == FORESIGHT_COST);
    CHECK(abilityBaseCost(CHARACTER_LISA, 0) == 8);
    CHECK(abilityBaseCost(CHARACTER_LISA, 1) == SPIKE_COST);
    CHECK(abilityBaseCost(CHARACTER_LISA, 2) == CLEANSTACK_COST);
    CHECK(abilityBaseCost(CHARACTER_JIAWEI, 0) == 0);
    CHECK(abilityBaseCost(CHARACTER_JIAWEI, 2) == ZEN_COST);
    CHECK(abilityBaseCost(0, 0) == 0);
}
