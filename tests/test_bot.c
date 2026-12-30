#include "test.h"
#include "model/gameState.h"
#include "model/bot.h"
#include "model/tetorisuLogic.h"
#include "model/minos.h"
#include "model/abilities.h"
#include "model/replay.h"
#include "model/combat.h"
#include "view/preview.h"
#include "shared/characters.h"
#include "shared/definitions.h"
#include "view/block.h"
#include <string.h>
#include <stdio.h>
#include <math.h>
#include "shared/settings.h"
#include "view/hold.h"
#include "view/menu.h"
#include "view/theme.h"
#include "view/fonts.h"
#include "model/garbageClear.h"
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
void test_bot_presets_are_playstyles_with_equal_multipliers(void) {
    GameState *gs = createGameState();
    CHECK(botPresetCount() == 7);
    const char *names[7] = { "All-rounder", "LST Stacker", "4-Wide", "Perfectionist", "6-3 Stacker", "Opener Kid",
                             "Downstacker" };
    for (int p = 0; p < 7; p++) CHECK(strcmp(botPresetName(p), names[p]) == 0);
    for (int p = 0; p < botPresetCount(); p++) {
        gs->botWeights.damageMultiplier = 2.5;
        gs->botWeights.defenceMultiplier = 0.6;
        gs->botWeights.pps = 1.23f;
        gs->botWeights.lookahead = 3;
        gs->botWeights.mistakeRate = 0.07;
        gs->botWeights.staminaMax = 123.0;
        applyBotPreset(gs, p);
        CHECK(gs->botWeights.damageMultiplier == 1.0);
        CHECK(gs->botWeights.defenceMultiplier == 1.0);
        CHECK(gs->botWeights.pps == 1.23f);
        CHECK(gs->botWeights.lookahead == 3);
        CHECK(gs->botWeights.mistakeRate == 0.07);
        CHECK(gs->botWeights.staminaMax == 123.0);
        CHECK(gs->botWeights.holes < 0);
    }
    applyBotPreset(gs, 0);
    double baseTSpin = gs->botWeights.tSpin;
    CHECK(gs->botWeights.strategy == BOT_STRATEGY_STANDARD);
    applyBotPreset(gs, 1);
    CHECK(gs->botWeights.tSpin > baseTSpin);
    CHECK(gs->botWeights.strategy == BOT_STRATEGY_LST);
    applyBotPreset(gs, 2);
    CHECK(gs->botWeights.strategy == BOT_STRATEGY_4WIDE_SIDE);
    double holes = gs->botWeights.holes;
    applyBotPreset(gs, 99);
    CHECK(gs->botWeights.holes == holes);
    freeGameState(gs);
}
void test_bot_difficulty_ladder_is_monotonic_and_stamina_bound(void) {
    CHECK(botDifficultyCount() == BOT_DIFFICULTY_COUNT);
    CHECK(BOT_DIFFICULTY_COUNT >= 6 && BOT_DIFFICULTY_COUNT <= 8);
    CHECK(BOT_DIFFICULTY_DEFAULT >= 0 && BOT_DIFFICULTY_DEFAULT < BOT_DIFFICULTY_COUNT);
    for (int i = 1; i < BOT_DIFFICULTY_COUNT; i++) {
        const BotDifficulty *lo = botDifficulty(i - 1), *hi = botDifficulty(i);
        CHECK(botDifficultyPps(i, STAMINA_REGEN) > botDifficultyPps(i - 1, STAMINA_REGEN));
        CHECK(hi->lookahead >= lo->lookahead);
        CHECK(hi->mistakeRate <= lo->mistakeRate);
        CHECK(hi->garbageReaction >= lo->garbageReaction);
    }
    int top = BOT_DIFFICULTY_COUNT - 1;
    // Every step but the top one obeys stamina, steps 1-6 sit below every
    // character's cap, and the second-highest plays at the cap itself: one piece
    // per STAMINA_COST of the bot's own regen (2.0 default/Lisa, 3.0 Jiawei).
    for (int i = 0; i < top; i++) {
        CHECK(!botDifficulty(i)->ignoreStamina);
        CHECK(botDifficultyPps(i, STAMINA_REGEN) <= STAMINA_REGEN / STAMINA_COST + 1e-6f);
        CHECK(botDifficulty(i)->staminaPace == (i == top - 1));
    }
    CHECK(fabsf(botDifficultyPps(top - 1, STAMINA_REGEN) - STAMINA_REGEN / STAMINA_COST) < 1e-6f);
    CHECK(fabsf(botDifficultyPps(top - 1, 60.0f) - 3.0f) < 1e-6f);
    CHECK(botDifficulty(top - 1)->mistakeRate <= 0.002);
    CHECK(fabsf(botDifficultyPps(BOT_DIFFICULTY_DEFAULT, STAMINA_REGEN) - 1.0f) < 1e-6f);
    CHECK(botDifficulty(top)->ignoreStamina);
    CHECK(strcmp(botDifficultyName(top), "Godmode") == 0);
    CHECK(strcmp(botDifficultyName(-1), "?") == 0);
    CHECK(botDifficulty(99) == botDifficulty(top));
}
void test_bot_difficulty_sets_skill_not_weights(void) {
    GameState *gs = createGameState();
    applyBotPreset(gs, 1);
    double tSpin = gs->botWeights.tSpin, holes = gs->botWeights.holes;
    for (int i = 0; i < botDifficultyCount(); i++) {
        applyBotDifficulty(gs, i);
        const BotDifficulty *d = botDifficulty(i);
        CHECK(gs->botWeights.pps == (d->staminaPace ? 2.0f * STAMINA_REGEN / STAMINA_COST : d->pps));
        CHECK(gs->botWeights.lookahead == d->lookahead);
        CHECK(gs->botWeights.allowHold == d->allowHold);
        CHECK(gs->botWeights.mistakeRate == d->mistakeRate);
        CHECK(gs->botWeights.ignoreStamina == d->ignoreStamina);
        CHECK(gs->botWeights.tSpin == tSpin);
        CHECK(gs->botWeights.holes == holes);
        CHECK(gs->botWeights.damageMultiplier == 1.0);
    }
    freeGameState(gs);
}
void test_only_godmode_ignores_stamina(void) {
    GameState *gs = createGameState();
    gs->stamina = 0;
    for (int i = 0; i < BOT_DIFFICULTY_COUNT - 1; i++) {
        applyBotDifficulty(gs, i);
        gs->stamina = 0;
        CHECK(!botHasStamina(gs));
        gs->stamina = gs->staminaMax;
        CHECK(botHasStamina(gs));
    }
    gs->stamina = 0;
    applyBotDifficulty(gs, BOT_DIFFICULTY_COUNT - 1);
    CHECK(botHasStamina(gs));
    freeGameState(gs);
}
static void setCurrentMino(GameState *gs, Mino *m) {
    if (gs->mino != NULL) freeMino(gs->mino);
    if (gs->ghostMino != NULL) freeMino(gs->ghostMino);
    gs->mino = m;
    gs->ghostMino = copyMino(m);
}
void test_bot_tucks_a_t_spin_double(void) {
    GameState *gs = createGameState();
    resetGame(gs);
    Board *b = gs->boards->leftBoard;
    int bottom = b->yBlocks - 1;
    for (int x = 0; x < b->xBlocks; x++) {
        if (x != 4) getBlock(b, x, bottom)->occupied = true;
        if (x < 3 || x > 5) getBlock(b, x, bottom - 1)->occupied = true;
    }
    for (int x = 0; x <= 3; x++) getBlock(b, x, bottom - 2)->occupied = true;
    // The overhang at (3, bottom-2) blocks a straight drop: only a tuck fits.
    setCurrentMino(gs, spawnT(b));
    applyBotPreset(gs, 1);
    applyBotDifficulty(gs, BOT_DIFFICULTY_COUNT - 2);
    gs->botWeights.allowHold = 0;
    gs->botWeights.lookahead = 1;   // the queue is random: judge this placement alone
    gs->botWeights.mistakeRate = 0;
    heuristicBotTick(gs);
    CHECK(gs->linesCleared == 2);
    CHECK(gs->linesSent == 4);
    for (int x = 0; x < b->xBlocks; x++) CHECK(getBlock(b, x, bottom)->occupied == (x <= 3));
    freeGameState(gs);
}
void test_bot_stashes_into_empty_hold_for_a_tetris(void) {
    GameState *gs = createGameState();
    resetGame(gs);
    Board *b = gs->boards->leftBoard;
    for (int y = b->yBlocks - 4; y < b->yBlocks; y++)
        for (int x = 0; x < b->xBlocks - 1; x++) getBlock(b, x, y)->occupied = true;
    for (int i = 0; i < gs->bags->size; i++) {
        if (gs->bags->bag1[i] != 0) gs->bags->bag1[i] = MinoI + 1;
        if (gs->bags->bag2[i] != 0) gs->bags->bag2[i] = MinoI + 1;
    }
    setCurrentMino(gs, spawnS(b));
    gs->hold->hasMino = false;
    applyBotDifficulty(gs, 1);
    gs->botWeights.lookahead = 1;
    gs->botWeights.mistakeRate = 0;
    gs->botWeights.allowHold = 1;
    gs->allowHold = true;
    heuristicBotTick(gs);
    CHECK(gs->hold->hasMino);
    CHECK(gs->hold->minoType == MinoS);
    CHECK(gs->linesCleared == 4);
    freeGameState(gs);
}
void test_character_bot_keeps_character_stamina(void) {
    GameState *gs = createGameState();
    gs->botWeights.staminaMax = 999.0;
    gs->botWeights.staminaRegen = 999.0;
    gs->botCharacterId = CHARACTER_JIAWEI;
    startVsAiGame(gs);
    CharacterDef jw;
    getPredefinedCharacter(CHARACTER_JIAWEI, &jw);
    CHECK(gs->botState->staminaMax == jw.staminaMax);
    CHECK(gs->botState->staminaRegen == jw.staminaRegen);
    stopVsAiGame(gs);
    gs->botCharacterId = 0;
    startVsAiGame(gs);
    CHECK(gs->botState->staminaMax == 999.0f);
    stopVsAiGame(gs);
    freeGameState(gs);
}
void test_bot_difficulty_and_preset_settings_round_trip(void) {
    Settings *d = createSettingsStruct();
    setDefaultSettings(d);
    CHECK(d->BotDifficulty == BOT_DIFFICULTY_DEFAULT);
    CHECK(d->BotPreset == 0);
    d->BotDifficulty = BOT_DIFFICULTY_COUNT - 2;
    d->BotPreset = 5;
    saveSettings(d, "/tmp/test_bot_difficulty_settings.txt");
    Settings *s = createSettingsStruct();
    loadSettings(s, "/tmp/test_bot_difficulty_settings.txt");
    CHECK(s->BotDifficulty == BOT_DIFFICULTY_COUNT - 2);
    CHECK(s->BotPreset == 5);
    FILE *f = fopen("/tmp/test_bot_difficulty_settings.txt", "a");
    fprintf(f, "BotDifficulty=42\nBotPreset=-3\n");
    fclose(f);
    loadSettings(s, "/tmp/test_bot_difficulty_settings.txt");
    CHECK(s->BotDifficulty == BOT_DIFFICULTY_COUNT - 1);
    CHECK(s->BotPreset == 0);
    freeSettings(s);
    freeSettings(d);
}
// W-350: bots never cast A: not Jiawei's Undo (in danger, with a history and
// every charge) and not Lisa's Foresight (calm, a T slot open, charge full),
// neither from botUseAbilities nor over a stretch of real bot play.
void test_bots_never_cast_undo_or_foresight(void) {
    GameState *gs = createGameState();
    CharacterDef jw;
    getPredefinedCharacter(CHARACTER_JIAWEI, &jw);
    applyCharacter(gs, &jw);
    resetGame(gs);
    gs->theoryFxActive = false;   // no opening pieces (W-317)
    gs->theoryFxCount = 0;
    gs->theoryStallTimer = 0;
    CHECK(gs->mino != NULL);
    spawnMino(gs);   // locks the piece (a history step) and deals the next
    CHECK(undoDepth(gs) >= 1 && !gs->dead);
    int depth = undoDepth(gs);
    stackHigh(gs);
    int before = countOccupied(gs->boards->leftBoard);
    gs->abilityCharge = 100;
    botUseAbilities(gs);
    CHECK(undoDepth(gs) == depth && undoCharges(gs) == UNDO_CHARGES);
    CHECK(countOccupied(gs->boards->leftBoard) == before);
    CHECK(!gs->zoneActive);   // W-300: never Zen in danger either
    freeGameState(gs);
    GameState *ls = createGameState();
    CharacterDef lisa;
    getPredefinedCharacter(CHARACTER_LISA, &lisa);
    applyCharacter(ls, &lisa);
    resetGame(ls);
    freeMino(ls->mino);
    ls->mino = spawnO(ls->boards->leftBoard);   // no T soon: no Spike to muddy the charge
    freeMino(ls->ghostMino);
    ls->ghostMino = copyMino(ls->mino);
    for (int x = 0; x < ls->boards->leftBoard->xBlocks; x++)
        if (x != 4) fillColumn(ls, x, 3);   // a T slot in column 4
    ls->abilityCharge = 100;
    ls->cooldownA = 0;
    botUseAbilities(ls);
    CHECK(!ls->foresightActive && ls->cooldownA == 0);
    freeGameState(ls);
    // real play, charge kept full: still no A
    for (int c = 0; c < 2; c++) {
        srand(4321u + (unsigned)c);
        GameState *g = createGameState();
        applyBotPreset(g, 0);
        g->botWeights.mistakeRate = 0;
        CharacterDef cd;
        getPredefinedCharacter(c == 0 ? CHARACTER_JIAWEI : CHARACTER_LISA, &cd);
        applyCharacter(g, &cd);
        resetGameSeeded(g, 4321u + (unsigned)c);
        g->theoryFxActive = false;
        g->theoryFxCount = 0;
        g->theoryStallTimer = 0;
        g->botMode = 2;
        int undos = 0, foresights = 0;
        for (int i = 0; i < 120 && !g->dead; i++) {
            g->abilityCharge = 100;
            g->cooldownA = 0;
            int left = undoCharges(g);
            heuristicBotTick(g);
            if (undoCharges(g) != left) undos++;
            if (g->foresightActive || g->cooldownA > 0) foresights++;
            if (g->zoneActive) detonateZone(g);
        }
        CHECK(undos == 0);
        CHECK(foresights == 0);
        freeGameState(g);
    }
}
// W-300: the bot starts Zen while it is safe and releases it in danger.
void test_bot_policy_jiawei_zen_when_calm_release_in_danger(void) {
    GameState *gs = createGameState();
    CharacterDef jw;
    getPredefinedCharacter(CHARACTER_JIAWEI, &jw);
    applyCharacter(gs, &jw);
    resetGame(gs);
    gs->abilityCharge = 100;
    botUseAbilities(gs);
    CHECK(!gs->zoneActive);   // nothing to bank yet
    for (int x = 0; x < gs->boards->leftBoard->xBlocks - 1; x++) fillColumn(gs, x, 7);
    botUseAbilities(gs);
    CHECK(gs->zoneActive);
    CHECK(gs->abilityCharge == 100.0f - ZEN_COST);
    botUseAbilities(gs);   // calm, nothing banked: Zen keeps running
    CHECK(gs->zoneActive);
    // three zen lines banked, then the stack climbs into the danger rows
    Board *b = gs->boards->leftBoard;
    for (int y = 0; y < b->yBlocks; y++)
        for (int x = 0; x < b->xBlocks; x++) getBlock(b, x, y)->occupied = false;
    for (int y = b->yBlocks - 3; y < b->yBlocks; y++)
        for (int x = 0; x < b->xBlocks; x++) { getBlock(b, x, y)->occupied = true; getBlock(b, x, y)->color = THEME_ZEN_ROW; }
    gs->zoneLines = 3;
    for (int x = 0; x < b->xBlocks - 1; x++) fillColumn(gs, x, 18);
    int sent = gs->linesSent;
    botUseAbilities(gs);
    CHECK(!gs->zoneActive);
    CHECK(gs->linesSent > sent);
    freeGameState(gs);
}
// W-300: during Zen the bot's search stands on the zen lines: it never
// places into them, and every clear it makes sinks to the bottom.
void test_bot_plays_on_the_zen_floor(void) {
    int bankedBy[2] = { 0, 0 };
    const int presets[2] = { 0, 2 };   // All-rounder, 4-Wide (Jiawei's bot)
    for (int p = 0; p < 2; p++) {
        srand(1234 + p);
        GameState *gs = createGameState();
        applyBotPreset(gs, presets[p]);
        gs->botWeights.mistakeRate = 0;
        CharacterDef jw;
        getPredefinedCharacter(CHARACTER_JIAWEI, &jw);
        applyCharacter(gs, &jw);
        resetGameSeeded(gs, 1234u + (unsigned)p);   // a fixed bag: resetGame reseeds from the clock
        gs->theoryFxActive = false;   // no opening pieces and no stall (W-317)
        gs->theoryFxCount = 0;
        gs->theoryStallTimer = 0;
        gs->botMode = 2;
        gs->abilityCharge = ZEN_COST;
        CHECK(tryZen(gs));
        gs->zoneTimer = 1000.0f;
        Board *b = gs->boards->leftBoard;
        int h = b->yBlocks;
        for (int y = h - 4; y < h; y++)
            for (int x = 0; x < b->xBlocks; x++) { getBlock(b, x, y)->occupied = true; getBlock(b, x, y)->color = THEME_ZEN_ROW; }
        gs->zoneLines = 4;
        CHECK(botZenFieldHeight(gs, h) == h - 4);
        for (int i = 0; i < 80 && !gs->dead && gs->zoneActive; i++) {
            heuristicBotTick(gs);
            if (!gs->zoneActive) break;   // released in danger
            // the zen lines stay one solid block at the bottom
            for (int y = h - gs->zoneLines; y < h; y++)
                for (int x = 0; x < b->xBlocks; x++) {
                    Color c = getBlock(b, x, y)->color;
                    CHECK(getBlock(b, x, y)->occupied && c.r == THEME_ZEN_ROW.r && c.b == THEME_ZEN_ROW.b);
                }
            for (int y = 0; y < h - gs->zoneLines; y++) CHECK(!isLineFull(b, b->xBlocks, y));
        }
        CHECK(!gs->dead);
        bankedBy[p] = (gs->zoneActive ? gs->zoneLines : gs->zenReleaseLines) - 4;
        printf("zen floor bot %d: banked %d, active %d\n", presets[p], bankedBy[p], gs->zoneActive);
        freeGameState(gs);
    }
    CHECK(bankedBy[0] > 0);
    CHECK(bankedBy[1] > 0);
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
    CHECK(abilityBaseCost(CHARACTER_LISA, 0) == 5);
    CHECK(abilityBaseCost(CHARACTER_LISA, 1) == SPIKE_COST);
    CHECK(abilityBaseCost(CHARACTER_LISA, 2) == CLEANSTACK_COST);
    CHECK(abilityBaseCost(CHARACTER_JIAWEI, 0) == 0);
    CHECK(abilityBaseCost(CHARACTER_JIAWEI, 2) == ZEN_COST);
    CHECK(abilityBaseCost(0, 0) == 0);
}
void test_bot_menu_applies_and_saves_difficulty_and_preset(void) {
    const char *path = "/tmp/test_bot_menu_settings.txt";
    GameState *gs = createGameState();
    gs->settings->BotDifficulty = 5;
    gs->settings->BotPreset = 1;
    BotMenu *menu = createBotMenu(gs);
    CHECK(menu->difficulty == 5 && menu->activePreset == 1);
    CHECK(gs->botWeights.pps == botDifficulty(5)->pps);
    CHECK(gs->botWeights.lookahead == botDifficulty(5)->lookahead);
    applyBotPreset(gs, 0);
    double allRounderTSpin = gs->botWeights.tSpin;
    applyBotPreset(gs, 1);
    CHECK(gs->botWeights.tSpin > allRounderTSpin);
    Settings *saved = createSettingsStruct();
    setDefaultSettings(saved);
    saved->Hold = 33;
    saveSettings(saved, path);
    menu->settingsPath = path;
    gs->settings->Hold = 77; // unsaved edit: must not reach the file
    botMenuSetDifficulty(menu, BOT_DIFFICULTY_COUNT - 2);
    botMenuSetPreset(menu, 2);
    botMenuSetDifficulty(menu, 99);
    CHECK(menu->difficulty == BOT_DIFFICULTY_COUNT - 2);
    CHECK(gs->settings->BotDifficulty == BOT_DIFFICULTY_COUNT - 2);
    CHECK(gs->settings->BotPreset == 2);
    CHECK(gs->botWeights.staminaPace == 1);
    loadSettings(saved, path);
    CHECK(saved->BotDifficulty == BOT_DIFFICULTY_COUNT - 2);
    CHECK(saved->BotPreset == 2);
    CHECK(saved->Hold == 33);
    freeSettings(saved);
    freeBotMenu(menu);
    freeGameState(gs);
}
void test_lst_master_banks_stamina_and_bursts(void) {
    GameState *gs = createGameState();
    applyBotDifficulty(gs, BOT_DIFFICULTY_COUNT - 2);
    BotWeights w = gs->botWeights;
    configureBotState(gs, &w, 0);
    CHECK(gs->botWeights.pps == 2.0f * STAMINA_REGEN / STAMINA_COST);
    gs->stamina = gs->staminaMax;
    CHECK(botHasStamina(gs));          // full: placing now wastes nothing
    gs->stamina = 50;
    gs->combo = 0;
    gs->linesToRecieve = 0;
    CHECK(!botHasStamina(gs));         // banking
    gs->combo = 2;
    CHECK(botHasStamina(gs));          // burst while the combo runs
    gs->combo = 0;
    gs->linesToRecieve = 3;
    gs->garbageTimer = 0.5f;
    CHECK(botHasStamina(gs));          // answer garbage about to land
    gs->stamina = STAMINA_COST - 1;
    CHECK(!botHasStamina(gs));         // never past the player's rule
    freeGameState(gs);
    GameState *jw = createGameState();
    applyBotDifficulty(jw, BOT_DIFFICULTY_COUNT - 2);
    w = jw->botWeights;
    configureBotState(jw, &w, CHARACTER_JIAWEI);
    CHECK(fabsf(jw->botWeights.pps - 2.0f * jw->staminaRegen / STAMINA_COST) < 1e-6f);
    CHECK(jw->stamina == jw->staminaMax);
    freeGameState(jw);
}
void test_low_steps_jitter_keeps_the_average_pace(void) {
    GameState *gs = createGameState();
    applyBotDifficulty(gs, BOT_DIFFICULTY_DEFAULT);
    srand(7);
    double sum = 0, lo = 1e9, hi = -1e9;
    for (int i = 0; i < 2000; i++) {
        gs->botInterval = 0;
        CHECK(fabsf(botPaceInterval(gs) - 1.0f / gs->botWeights.pps) < 1e-6f);
        botTickAuto(gs);
        float t = botPaceInterval(gs);
        sum += t;
        if (t < lo) lo = t;
        if (t > hi) hi = t;
        if (gs->dead) resetGame(gs);
    }
    CHECK(fabs(sum / 2000 - 1.0) < 0.02);
    CHECK(lo >= 0.8 - 1e-6 && hi <= 1.2 + 1e-6);
    CHECK(hi - lo > 0.3);
    applyBotDifficulty(gs, 4);
    botTickAuto(gs);
    CHECK(fabsf(botPaceInterval(gs) - 1.0f / gs->botWeights.pps) < 1e-6f);
    freeGameState(gs);
}
void test_bot_values_a_tsd_slot_and_refunds_its_overhang(void) {
    // Rows 22-23 of a 10x24 field: the bottom row is full but column 4, the row
    // above is full but columns 3-5, and an overhang sits at (3, 21) with
    // column 4 and column 5 open above: a TSD slot worth 2 lines.
    bool occ[10][24] = {{false}};
    for (int x = 0; x < 10; x++) {
        if (x != 4) occ[x][23] = true;
        if (x < 3 || x > 5) occ[x][22] = true;
    }
    for (int x = 0; x <= 3; x++) occ[x][21] = true;
    GameState *gs = createGameState();
    applyBotPreset(gs, 1);
    BotWeights with = gs->botWeights, without = gs->botWeights;
    without.tSlot = 0;
    CHECK(with.tSlot > 0);
    double a = botEvaluateGrid(occ, 10, 24, 0, 0, false, 0, &with);
    double b = botEvaluateGrid(occ, 10, 24, 0, 0, false, 0, &without);
    CHECK(fabs((a - b) - (with.tSlot * 3 - with.holes - 2 * with.colTransitions)) < 1e-9);
    // Without the overhang there is no slot, and the term is silent.
    occ[3][21] = false;
    a = botEvaluateGrid(occ, 10, 24, 0, 0, false, 0, &with);
    b = botEvaluateGrid(occ, 10, 24, 0, 0, false, 0, &without);
    CHECK(fabs(a - b) < 1e-9);
    freeGameState(gs);
}
void test_bot_eval_prefers_a_tetris_well_to_a_bumpy_stack(void) {
    // Same 36 cells: a flat 4-high stack with an empty right column (Tetris
    // ready) beats the same cells piled as two towers.
    bool well[10][24] = {{false}}, towers[10][24] = {{false}};
    for (int x = 0; x < 9; x++)
        for (int y = 20; y < 24; y++) well[x][y] = true;
    for (int x = 0; x < 9; x += 2)
        for (int y = 24 - 8; y < 24; y++) if (x < 8) towers[x][y] = true;
    for (int y = 20; y < 24; y++) towers[8][y] = true;
    GameState *gs = createGameState();
    applyBotPreset(gs, 0);
    CHECK(botEvaluateGrid(well, 10, 24, 0, 0, false, 0, &gs->botWeights) >
          botEvaluateGrid(towers, 10, 24, 0, 0, false, 0, &gs->botWeights));
    freeGameState(gs);
}

// Sustained pace under stamina, measured the way `botduel stamina` does it: a
// bot that wants 50 PPS, alone, no garbage, built by configureBotState and
// stepped with the real stamina gate and regen.
static float sustainedPps(int characterId, float *staminaMax, float *staminaRegen) {
    GameState *gs = createGameState();
    gs->botMode = 2;
    applyBotPreset(gs, BOT_PRESET_ALLROUNDER);
    applyBotDifficulty(gs, 6);
    BotWeights w = gs->botWeights;
    configureBotState(gs, &w, characterId);
    gs->botWeights.pps = 50.0f;
    gs->botWeights.staminaPace = 0;
    resetGame(gs);
    replaySeedBags(gs, 42);
    freeMino(gs->mino);
    freeMino(gs->ghostMino);
    gs->mino = NULL;
    gs->ghostMino = NULL;
    spawnMinoNoDelete(gs);
    spawnGhostMinoNoDelete(gs);
    updatePreviewCol(gs->previewCol, gs->bags);
    gs->countdown = 0;
    gs->theoryStallTimer = 0;   // abilities do not tick here (W-317)
    const float dt = 1.0f / 60.0f;
    float timer = 0, t = 0;
    int at10 = 0;
    while (t < 120.0f && !gs->dead) {
        float interval = botPaceInterval(gs);
        timer += dt;
        if (timer > interval) timer = interval;
        if (timer >= interval && botHasStamina(gs)) {
            timer -= interval;
            botTickAuto(gs);
        }
        gs->stamina += gs->staminaRegen * dt;
        if (gs->stamina > gs->staminaMax) gs->stamina = gs->staminaMax;
        t += dt;
        if (at10 == 0 && t >= 10.0f) at10 = gs->piecesPlaced;
    }
    float pps = (gs->piecesPlaced - at10) / (t - 10.0f);
    if (staminaMax) *staminaMax = gs->staminaMax;
    if (staminaRegen) *staminaRegen = gs->staminaRegen;
    freeGameState(gs);
    return pps;
}
void test_blank_stamina_cap_is_three_pps(void) {
    float max = 0, regen = 0;
    float blank = sustainedPps(CHARACTER_BLANK, &max, &regen);
    CHECK(fabsf(blank - 3.0f) <= 0.1f);
    CHECK(max == BLANK_STAMINA_MAX && regen == BLANK_STAMINA_REGEN);
    CHECK(fabsf(regen / STAMINA_COST - 3.0f) < 0.001f);
    // the same measurement still gives the old numbers for the others
    CHECK(fabsf(sustainedPps(CHARACTER_JIAWEI, NULL, NULL) - 3.0f) <= 0.1f);
    CHECK(fabsf(sustainedPps(CHARACTER_LISA, NULL, NULL) - 2.0f) <= 0.1f);
    CHECK(fabsf(sustainedPps(0, NULL, NULL) - 2.0f) <= 0.1f);
}
// W-230: Blank is a plain character: neutral multipliers, no passives, no abilities.
void test_blank_has_no_abilities_or_passives(void) {
    CharacterDef cd;
    getPredefinedCharacter(CHARACTER_BLANK, &cd);
    CHECK(strcmp(cd.name, "Blank") == 0 && cd.characterId == CHARACTER_BLANK);
    CHECK(cd.damageMultiplier == 1.0f && cd.defenceMultiplier == 1.0f);
    CHECK(!characterHasAbilities(CHARACTER_BLANK) && !characterHasAbilities(0));
    CHECK(characterHasAbilities(CHARACTER_JIAWEI) && characterHasAbilities(CHARACTER_LISA));
    GameState *gs = createGameState();
    applyCharacter(gs, &cd);
    CHECK(gs->characterId == CHARACTER_BLANK);
    CHECK(!gs->doubleTBag);
    CHECK(gs->staminaMax == cd.staminaMax && gs->staminaRegen == cd.staminaRegen);
    gs->abilityCharge = 100.0f;
    for (int slot = 0; slot < 3; slot++) CHECK(!tryAbility(gs, slot));
    CHECK(gs->abilityCharge == 100.0f);
    CHECK(gs->cooldownA == 0 && gs->cooldownS == 0 && gs->cooldownD == 0);
    CHECK(undoCharges(gs) == UNDO_CHARGES && !gs->zoneActive && !gs->foresightActive);
    freeGameState(gs);
}
// W-230: Opener Kid has no character; only All-rounder and Opener Kid play none.
void test_opener_kid_plays_no_character(void) {
    CHECK(botPresetCharacter(BOT_PRESET_OPENER_KID) == 0);
    CHECK(botPresetCharacter(BOT_PRESET_ALLROUNDER) == 0);
    int fixed = 0;
    for (int p = 0; p < botPresetCount(); p++)
        if (botPresetCharacter(p) != 0) fixed++;
    CHECK(fixed == 4);
    GameState *gs = createGameState();
    gs->botCharacterId = CHARACTER_JIAWEI;
    applyBotPreset(gs, BOT_PRESET_OPENER_KID);
    CHECK(gs->botCharacterId == 0);
    startVsAiGame(gs);
    CHECK(gs->botState != NULL && gs->botState->characterId == 0);
    stopVsAiGame(gs);
    freeGameState(gs);
}
// W-181: the menu playstyles (seven since W-341), each with the character it
// always plays, and old saved BotPreset indexes migrate to the new roster.
void test_bot_roster_and_character_mapping(void) {
    CHECK(botPresetCount() == 7);
    const struct { int preset; const char *name; int character; int strategy; } roster[7] = {
        { BOT_PRESET_ALLROUNDER, "All-rounder", 0, BOT_STRATEGY_STANDARD },
        { BOT_PRESET_LST, "LST Stacker", CHARACTER_LISA, BOT_STRATEGY_LST },
        { BOT_PRESET_4WIDE, "4-Wide", CHARACTER_JIAWEI, BOT_STRATEGY_4WIDE_SIDE },
        { BOT_PRESET_PERFECTIONIST, "Perfectionist", CHARACTER_LISA, BOT_STRATEGY_PC },
        { BOT_PRESET_SIX_THREE, "6-3 Stacker", CHARACTER_LISA, BOT_STRATEGY_SIX_THREE },
        { BOT_PRESET_OPENER_KID, "Opener Kid", 0, BOT_STRATEGY_OPENER_KID },
        { BOT_PRESET_DOWNSTACKER, "Downstacker", 0, BOT_STRATEGY_DOWNSTACK },
    };
    GameState *gs = createGameState();
    for (int i = 0; i < 7; i++) {
        CHECK(strcmp(botPresetName(roster[i].preset), roster[i].name) == 0);
        CHECK(botPresetCharacter(roster[i].preset) == roster[i].character);
        gs->botCharacterId = 99;
        applyBotPreset(gs, roster[i].preset);
        CHECK(gs->botCharacterId == roster[i].character);
        CHECK(gs->botWeights.strategy == roster[i].strategy);
    }
    for (int p = 0; p < 6; p++) {
        CHECK(strstr(botPresetName(p), "Combo Rusher") == NULL);
        CHECK(strstr(botPresetName(p), "Cheese Tank") == NULL);
    }
    CHECK(botPresetCharacter(-1) == 0 && botPresetCharacter(BOT_PRESET_COUNT_ALL) == 0);
    // old roster: 0 All-rounder, 1 LST Spinner, 2 Combo Rusher, 3 Cheese Tank, 4 Perfectionist, 5 4-Wide
    CHECK(botPresetFromLegacy(0) == BOT_PRESET_ALLROUNDER);
    CHECK(botPresetFromLegacy(1) == BOT_PRESET_LST);
    CHECK(botPresetFromLegacy(2) == BOT_PRESET_ALLROUNDER);
    CHECK(botPresetFromLegacy(3) == BOT_PRESET_ALLROUNDER);
    CHECK(botPresetFromLegacy(4) == BOT_PRESET_PERFECTIONIST);
    CHECK(botPresetFromLegacy(5) == BOT_PRESET_4WIDE);
    CHECK(botPresetFromLegacy(42) == BOT_PRESET_ALLROUNDER);
    const char *path = "/tmp/tetorisu_test_roster_settings.txt";
    FILE *f = fopen(path, "w");
    CHECK(f != NULL);
    if (f != NULL) {
        fprintf(f, "BotPreset=5\nBotDifficulty=2\n");
        fclose(f);
        Settings *s = createSettingsStruct();
        loadSettings(s, path);
        CHECK(s->BotPreset == BOT_PRESET_4WIDE);   // old 4-Wide index migrated
        s->BotPreset = BOT_PRESET_OPENER_KID;
        saveSettings(s, path);
        loadSettings(s, path);
        CHECK(s->BotPreset == BOT_PRESET_OPENER_KID);   // new files carry BotRoster and are not migrated
        f = fopen(path, "w");
        fprintf(f, "BotPreset=77\nBotRoster=2\n");
        fclose(f);
        loadSettings(s, path);
        CHECK(s->BotPreset == BOT_PRESET_COUNT - 1);   // clamped
        freeSettings(s);
        remove(path);
    }
    // the bot menu shows each playstyle's character and follows it in "Plays as"
    BotMenu *menu = gs->menuState->botMenu;
    menu->settingsPath = "/tmp/tetorisu_test_roster_menu.txt";
    botMenuSetPreset(menu, BOT_PRESET_LST);
    CHECK(gs->botCharacterId == CHARACTER_LISA);
    CHECK(menu->selectedChar >= 0 && menu->chars[menu->selectedChar].characterId == CHARACTER_LISA);
    botMenuSetPreset(menu, BOT_PRESET_ALLROUNDER);
    CHECK(gs->botCharacterId == 0 && menu->selectedChar == -1);
    remove("/tmp/tetorisu_test_roster_menu.txt");
    freeGameState(gs);
}
// W-341 Downstacker. A board from text rows, the last row on the floor: '#' an
// own cell, 'G' a garbage cell, '.' empty. The bot judges the current piece
// alone (lookahead 1, no hold, no misdrops).
static GameState *dsBoard(int preset, const char *const *rows, int n, MinoType type) {
    GameState *gs = createGameState();
    resetGame(gs);
    applyBotPreset(gs, preset);
    applyBotDifficulty(gs, 3);
    gs->botWeights.allowHold = 0;
    gs->botWeights.lookahead = 1;
    gs->botWeights.mistakeRate = 0;
    gs->linesToRecieve = 0;
    gs->garbagePacketCount = 0;
    Board *b = gs->boards->leftBoard;
    for (int y = 0; y < b->yBlocks; y++)
        for (int x = 0; x < b->xBlocks; x++) {
            getBlock(b, x, y)->occupied = false;
            getBlock(b, x, y)->color = THEME_WELL;
        }
    for (int i = 0; i < n; i++) {
        int y = b->yBlocks - n + i;
        for (int x = 0; x < b->xBlocks && rows[i][x] != '\0'; x++) {
            if (rows[i][x] == '.') continue;
            getBlock(b, x, y)->occupied = true;
            getBlock(b, x, y)->color = rows[i][x] == 'G' ? THEME_GARBAGE : getMinoColor(MinoL);
        }
    }
    Mino *(*spawn[7])(Board *) = { spawnI, spawnO, spawnT, spawnL, spawnJ, spawnS, spawnZ };
    setCurrentMino(gs, spawn[type](b));
    return gs;
}
// Empty cells under a column's top block.
static int dsHoles(Board *b) {
    int holes = 0;
    for (int x = 0; x < b->xBlocks; x++) {
        bool covered = false;
        for (int y = 0; y < b->yBlocks; y++) {
            if (getBlock(b, x, y)->occupied) covered = true;
            else holes += covered;
        }
    }
    return holes;
}
static int dsStackHeight(Board *b) {
    for (int y = 0; y < b->yBlocks; y++)
        for (int x = 0; x < b->xBlocks; x++)
            if (getBlock(b, x, y)->occupied) return b->yBlocks - y;
    return 0;
}
void test_downstacker_preset_is_on_the_menu(void) {
    CHECK(botPresetCount() == 7 && BOT_PRESET_COUNT == 7);
    CHECK(BOT_PRESET_DOWNSTACKER == 6 && BOT_PRESET_DOWNSTACKER < botPresetCount());
    CHECK(strcmp(botPresetName(BOT_PRESET_DOWNSTACKER), "Downstacker") == 0);
    CHECK(botPresetCharacter(BOT_PRESET_DOWNSTACKER) == 0);
    GameState *gs = createGameState();
    applyBotPreset(gs, BOT_PRESET_DOWNSTACKER);
    const BotWeights *w = &gs->botWeights;
    CHECK(w->strategy == BOT_STRATEGY_DOWNSTACK);
    // never builds for a Tetris, a T-spin or a combo, and takes any clear
    CHECK(w->tetorisu == 0 && w->tSpin == 0 && w->tSlot == 0 && w->combo == 0);
    CHECK(w->linesCleared > 0 && w->holes < 0);
    // the hidden 6-3 Learned moved to the index after the menu roster
    applyBotPreset(gs, BOT_PRESET_SIX_THREE_LEARNED);
    CHECK(BOT_PRESET_SIX_THREE_LEARNED == botPresetCount());
    CHECK(gs->botWeights.strategy == BOT_STRATEGY_SIX_THREE_LEARNED);
    // selectable from the Bot screen: applies, saves and loads back
    const char *path = "/tmp/tetorisu_test_downstacker.txt";
    BotMenu *menu = gs->menuState->botMenu;
    menu->settingsPath = path;
    botMenuSetPreset(menu, BOT_PRESET_DOWNSTACKER);
    CHECK(menu->activePreset == BOT_PRESET_DOWNSTACKER);
    CHECK(gs->botWeights.strategy == BOT_STRATEGY_DOWNSTACK && gs->botCharacterId == 0);
    CHECK(menu->selectedChar == -1);
    Settings *s = createSettingsStruct();
    setDefaultSettings(s);
    loadSettings(s, path);
    CHECK(s->BotPreset == BOT_PRESET_DOWNSTACKER);
    freeSettings(s);
    remove(path);
    // its button sits inside the panel row, the name and the "none" tag fit
    MenuButton *btn = menu->presetButtons[BOT_PRESET_DOWNSTACKER];
    CHECK(btn->rect.x + btn->rect.width <= 1456.0f + 0.5f);
    for (int p = 0; p < botPresetCount(); p++) {
        Rectangle r = menu->presetButtons[p]->rect;
        const char *who = botPresetCharacter(p) == CHARACTER_LISA ? "Lisa"
                        : botPresetCharacter(p) == CHARACTER_JIAWEI ? "Jiawei" : "none";
        float need = 12 + uiTextWidth(FACE_UI, botPresetName(p), TYPE_BODY) + 6 + uiTextWidth(FACE_UI, who, TYPE_CAPTION) + 8;
        if (need > r.width) printf("preset %d '%s' needs %.1f of %.1f\n", p, botPresetName(p), need, r.width);
        CHECK(need <= r.width);
        if (p > 0) CHECK(r.x >= menu->presetButtons[p - 1]->rect.x + menu->presetButtons[p - 1]->rect.width);
    }
    freeGameState(gs);
}
// A garbage row's hole (column 3) sits under four own rows, with a 4-deep
// well at column 9 and a ragged top row. The All-rounder keeps the well for a
// Tetris and puts the I elsewhere; the Downstacker drops it down the well for
// the triple, which digs the garbage hole's cover from 4 cells to 1.
void test_downstacker_digs_instead_of_building_a_tetris(void) {
    const char *rows[] = {
        "#####..##.",
        "#########.",
        "#########.",
        "#########.",
        "GGG.GGGGGG",
    };
    GameState *gs = dsBoard(BOT_PRESET_ALLROUNDER, rows, 5, MinoI);
    heuristicBotTick(gs);
    CHECK(gs->linesCleared == 0);   // the tetris-building placement exists, and a stacker takes it
    CHECK(!getBlock(gs->boards->leftBoard, 9, gs->boards->leftBoard->yBlocks - 2)->occupied);
    freeGameState(gs);
    gs = dsBoard(BOT_PRESET_DOWNSTACKER, rows, 5, MinoI);
    Board *b = gs->boards->leftBoard;
    int bottom = b->yBlocks - 1;
    CHECK(dsStackHeight(b) == 5);
    heuristicBotTick(gs);
    CHECK(gs->linesCleared == 3);
    CHECK(rowIsGarbage(b, bottom) && !getBlock(b, 3, bottom)->occupied);   // the hole is still there
    int cover = 0;
    for (int y = 0; y < bottom; y++) cover += getBlock(b, 3, y)->occupied;
    CHECK(cover == 1);
    CHECK(dsStackHeight(b) <= 3);
    freeGameState(gs);
}
// An O on columns 8-9 would clear a garbage row (a dig) but leave a covered
// hole at column 9; flat ground on the left takes it cleanly.
void test_downstacker_never_trades_a_new_hole_for_a_clear(void) {
    const char *rows[] = {
        "GGGGGGGG..",
        "GGGGGGGGG.",
    };
    GameState *gs = dsBoard(BOT_PRESET_DOWNSTACKER, rows, 2, MinoO);
    heuristicBotTick(gs);
    CHECK(dsHoles(gs->boards->leftBoard) == 0);
    freeGameState(gs);
    // the same for a plain clear: an O on columns 8-9 would finish the upper
    // row but cover column 9; it goes to the clean spot on the left
    const char *own[] = {
        "########..",
        "#########.",
    };
    gs = dsBoard(BOT_PRESET_DOWNSTACKER, own, 2, MinoO);
    heuristicBotTick(gs);
    CHECK(dsHoles(gs->boards->leftBoard) == 0);
    freeGameState(gs);
}
