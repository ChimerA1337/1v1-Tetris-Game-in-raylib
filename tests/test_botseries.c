// W-370: vs-bot series (best of 3 / 5 / 7) on the online series machine.
#include "test.h"
#include "model/botSeries.h"
#include "model/bot.h"
#include "model/board.h"
#include "view/block.h"
#include "view/stats.h"
#include "view/roundEnd.h"
#include "model/surge.h"
#include "model/cheats.h"
#include "model/replay.h"
#include "model/tetorisuLogic.h"
#include "model/undo.h"
#include "controller/input.h"
#include "shared/settings.h"
#include "shared/characters.h"
#include "shared/definitions.h"
#include "net/series.h"
#include "view/menu.h"
#include "view/layout.h"
#include "view/results.h"
#include "view/roundEnd.h"
#include "view/scoreCard.h"
#include "view/fonts.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#define STEP (1.0f / 60.0f)
// A vs-bot match in `format`, past the countdown.
static GameState *seriesGame(int format) {
    GameState *gs = createGameState();
    gs->menuState->whichMenu = gamingMenu;
    gs->settings->BotEnabled = 1;
    gs->settings->BotSeries = format;
    startVsAiGame(gs);
    gs->countdown = 0;
    gs->botState->countdown = 0;
    return gs;
}
// Ends the live round for `loser` (0 player, 1 bot) and lets the score hold run out.
static void playRound(GameState *gs, int loser) {
    if (loser == BOT_SERIES_PLAYER) gs->dead = true;
    else gs->botState->dead = true;
    botSeriesTick(gs, STEP);              // the KO is scored
    botSeriesTick(gs, SERIES_SCORE_HOLD);  // the next round starts (unless decided)
    if (!botSeriesOver(gs)) {
        gs->countdown = 0;
        gs->botState->countdown = 0;
    }
}
void test_bot_series_formats(void) {
    // the stepper: Single -> Bo3 -> Bo5 -> Bo7, clamped both ends
    CHECK(botSeriesStep(1, 1) == 3 && botSeriesStep(3, 1) == 5 && botSeriesStep(5, 1) == 7);
    CHECK(botSeriesStep(7, 1) == 7 && botSeriesStep(1, -1) == 1);
    CHECK(botSeriesStep(7, -1) == 5 && botSeriesStep(3, -1) == 1);
    CHECK(botSeriesStep(4, 1) == 3);   // junk reads as Single
    CHECK(strcmp(botSeriesFormatName(1), "Single game") == 0);
    CHECK(strcmp(botSeriesFormatName(7), "Best of 7") == 0);
    // wins needed: first to 1 / 2 / 3 / 4
    int need[4] = { 1, 2, 3, 4 }, fmt[4] = { 1, 3, 5, 7 };
    for (int i = 0; i < 4; i++) {
        CHECK(seriesWinsNeeded(fmt[i]) == need[i]);
        CHECK(seriesValidLocalFormat(fmt[i]));
    }
    CHECK(!seriesValidLocalFormat(0) && !seriesValidLocalFormat(2) && !seriesValidLocalFormat(9));
    // online stays Bo1/3/5: a Bo7 pick from a peer is refused
    CHECK(!seriesValidFormat(7));
    Series s;
    seriesInit(&s);
    CHECK(!seriesRemoteFormat(&s, 7, 5, true) && s.format == 1);
    seriesBegin(&s, 7);
    CHECK(s.format == 1);
    seriesBeginLocal(&s, 7);
    CHECK(s.format == 7 && s.phase == MATCH_IDLE && s.wins[0] == 0);
    // Single is no series: nothing runs, nothing shows, the old flow stays
    GameState *gs = seriesGame(1);
    CHECK(!botSeriesActive(gs));
    gs->botState->dead = true;
    botSeriesTick(gs, 10.0f);
    CHECK(!botSeriesActive(gs) && gs->botSeries.series.wins[0] == 0);
    CHECK(roundEndCardDelay(gs) > RESULTS_DELAY);   // W-391: the beat plays first
    gs->resultsAge = roundEndCardDelay(gs) - 0.05f;
    CHECK(!resultsCardVisible(gs));
    gs->resultsAge = roundEndCardDelay(gs) + 0.1f;
    CHECK(resultsCardVisible(gs));
    freeGameState(gs);
}
void test_bot_series_win_counting(void) {
    int fmt[3] = { 3, 5, 7 };
    for (int f = 0; f < 3; f++) {
        int need = seriesWinsNeeded(fmt[f]);
        // a sweep: decided exactly at `need`, never before
        GameState *gs = seriesGame(fmt[f]);
        CHECK(botSeriesActive(gs));
        CHECK(gs->botSeries.series.round == 1 && gs->botSeries.series.phase == MATCH_PLAYING);
        for (int r = 1; r <= need; r++) {
            CHECK(!botSeriesOver(gs));
            CHECK(gs->botSeries.series.round == r);
            playRound(gs, BOT_SERIES_BOT);
        }
        CHECK(botSeriesOver(gs));
        CHECK(gs->botSeries.series.wins[BOT_SERIES_PLAYER] == need);
        CHECK(gs->botSeries.series.wins[BOT_SERIES_BOT] == 0);
        // the final card stays: no further round, no lobby, the score frozen
        botSeriesTick(gs, 60.0f);
        CHECK(botSeriesOver(gs) && gs->botSeries.series.round == need);
        freeGameState(gs);
        // the full distance: alternate wins, the bot takes the decider
        gs = seriesGame(fmt[f]);
        for (int r = 0; r < fmt[f]; r++) {
            CHECK(!botSeriesOver(gs));
            playRound(gs, r % 2 == 0 ? BOT_SERIES_PLAYER : BOT_SERIES_BOT);
            if (r < fmt[f] - 1) CHECK(botSeriesActive(gs) && !gs->dead && !gs->botState->dead);
        }
        CHECK(botSeriesOver(gs));
        CHECK(gs->botSeries.series.round == fmt[f]);
        CHECK(gs->botSeries.series.wins[0] == need - 1 && gs->botSeries.series.wins[1] == need);
        SeriesView v = seriesViewBot(gs);
        char buf[160];
        seriesViewTitle(&v, buf, sizeof(buf));
        CHECK(strcmp(buf, "DEFEAT") == 0);
        seriesViewScore(&v, buf, sizeof(buf));
        char want[32];
        snprintf(want, sizeof(want), "%d \u2013 %d", need - 1, need);
        CHECK(strcmp(buf, want) == 0);
        freeGameState(gs);
    }
    // a KO counts once, however many frames the boards sit dead
    GameState *gs = seriesGame(5);
    gs->botState->dead = true;
    for (int i = 0; i < 10; i++) botSeriesTick(gs, STEP);
    CHECK(gs->botSeries.series.wins[0] == 1 && gs->botSeries.series.phase == MATCH_ROUND_OVER);
    SeriesView v = seriesViewBot(gs);
    char buf[160];
    seriesViewTitle(&v, buf, sizeof(buf));
    CHECK(strcmp(buf, "ROUND 1 \u00B7 BEST OF 5") == 0);
    seriesViewFooter(&v, buf, sizeof(buf));
    CHECK(strstr(buf, "next round in") != NULL);
    // between rounds the results card (Rematch / Menu) stays away
    gs->resultsAge = 5.0f;
    CHECK(!resultsCardVisible(gs));
    // a double KO goes to the bot
    botSeriesTick(gs, SERIES_SCORE_HOLD);
    gs->dead = gs->botState->dead = true;
    botSeriesTick(gs, STEP);
    CHECK(gs->botSeries.series.wins[0] == 1 && gs->botSeries.series.wins[1] == 1);
    freeGameState(gs);
}
void test_bot_series_round_reset(void) {
    GameState *gs = createGameState();
    gs->menuState->whichMenu = gamingMenu;
    CharacterDef jiawei;
    getPredefinedCharacter(CHARACTER_JIAWEI, &jiawei);
    applyCharacter(gs, &jiawei);
    gs->settings->BotSeries = 3;
    startVsAiGame(gs);
    GameState *bot = gs->botState;
    float baseDamage = gs->damageMultiplier, baseBotDefence = bot->defenceMultiplier;
    gs->countdown = bot->countdown = 0;
    // a round's worth of state on both sides
    Board *b = gs->boards->leftBoard;
    for (int x = 0; x < b->xBlocks - 1; x++) getBlock(b, x, b->yBlocks - 1)->occupied = true;
    gs->linesSent = 17;
    gs->piecesPlaced = 40;
    gs->elapsedTime = 61.0f;
    gs->combo = 3;
    gs->b2b = 5;
    gs->linesToRecieve = 6;
    gs->abilityCharge = 50.0f;
    gs->cooldownD = 7.0f;
    gs->undo.charges = 2;
    gs->damageMultiplier += 0.10f;   // Jiawei's passive grew it
    gs->defenceMultiplier += 0.10f;
    bot->abilityCharge = 20.0f;
    bot->linesSent = 9;
    bot->defenceMultiplier += 0.3f;
    bot->dead = true;
    botSeriesTick(gs, STEP);
    CHECK(botSeriesBetweenRounds(gs));
    // the boards stay frozen on the score card until the hold runs out
    botSeriesTick(gs, SERIES_SCORE_HOLD - 0.5f);
    CHECK(botSeriesBetweenRounds(gs) && bot->dead && gs->linesSent == 17);
    botSeriesTick(gs, 0.6f);
    CHECK(gs->botSeries.series.round == 2 && gs->botSeries.series.phase == MATCH_PLAYING);
    // both boards fresh, the countdown again
    CHECK(!gs->dead && !bot->dead && matchLive(gs));
    CHECK(gs->countdown == 3.0f && bot->countdown == 3.0f);
    CHECK(gs->linesSent == 0 && gs->piecesPlaced == 0 && gs->elapsedTime == 0.0f && gs->combo == 0);
    CHECK(gs->linesToRecieve == 0 && bot->linesSent == 0);
    CHECK(gs->b2b == B2B_NONE || gs->b2b <= 0);
    int bottom = 0;
    for (int x = 0; x < b->xBlocks; x++) bottom += getBlock(b, x, b->yBlocks - 1)->occupied ? 1 : 0;
    CHECK(bottom < b->xBlocks - 1 || gs->theoryFxActive);  // the old row is gone (Theory may drop cells)
    // round-start effects: Forget the Theory, every Undo charge
    CHECK(gs->theoryFxActive && gs->theoryStallTimer > 0);
    CHECK(undoCharges(gs) == UNDO_CHARGES);
    // as online: charge carries at x0.9, cooldowns as they are
    CHECK(fabsf(gs->abilityCharge - 45.0f) < 0.01f);
    CHECK(fabsf(bot->abilityCharge - 18.0f) < 0.01f);
    CHECK(gs->cooldownD == 7.0f);
    // the passive's growth is a round's, not the series'
    CHECK(fabsf(gs->damageMultiplier - baseDamage) < 1e-5f);
    CHECK(fabsf(bot->defenceMultiplier - baseBotDefence) < 1e-5f);
    // a rematch from the final card: 0-0, round 1, nothing carried
    playRound(gs, BOT_SERIES_BOT);
    CHECK(botSeriesOver(gs));
    gs->abilityCharge = 80.0f;
    botSeriesRematch(gs);
    CHECK(botSeriesActive(gs) && gs->botSeries.series.round == 1);
    CHECK(gs->botSeries.series.wins[0] == 0 && gs->botSeries.series.wins[1] == 0);
    CHECK(gs->botSeries.series.format == 3);
    CHECK(gs->abilityCharge == 0.0f && gs->countdown == 3.0f && !gs->dead && !bot->dead);
    freeGameState(gs);
}
static int applyFor(GameState *gs, bool down, float seconds) {
    int triggers = 0;
    int frames = (int)lroundf(seconds / STEP);
    for (int i = 0; i < frames; i++)
        if (holdActionApply(gs, down, STEP) == HOLD_EVENT_TRIGGER) triggers++;
    return triggers;
}
// Hold R forfeits the current round, as online (netForfeit); the series goes on.
void test_bot_series_forfeit(void) {
    GameState *gs = seriesGame(3);
    CHECK(holdActionCurrentOutcome(gs) == HOLD_OUTCOME_FORFEIT_BOT);
    CHECK(applyFor(gs, true, 2.05f) == 1);
    CHECK(gs->dead && gs->forfeited && !gs->botState->dead);
    botSeriesTick(gs, STEP);
    CHECK(gs->botSeries.series.wins[BOT_SERIES_BOT] == 1);
    CHECK(gs->botSeries.series.phase == MATCH_ROUND_OVER);   // one round, not the series
    CHECK(gs->botSeries.lastForfeit);
    SeriesView v = seriesViewBot(gs);
    CHECK(seriesViewForfeitNote(&v) != NULL && strcmp(seriesViewForfeitNote(&v), "you forfeited") == 0);
    char buf[160];
    seriesViewFooter(&v, buf, sizeof(buf));
    CHECK(strncmp(buf, "you forfeited", 13) == 0);
    // between rounds hold-R does nothing
    applyFor(gs, false, STEP);
    CHECK(applyFor(gs, true, 3.0f) == 0);
    applyFor(gs, false, STEP);
    // the next round is clean: no forfeit flag, and a top-out is a plain KO
    botSeriesTick(gs, SERIES_SCORE_HOLD);
    CHECK(!gs->forfeited && !gs->dead);
    gs->countdown = gs->botState->countdown = 0;
    gs->dead = true;
    botSeriesTick(gs, STEP);
    CHECK(botSeriesOver(gs) && !gs->botSeries.lastForfeit);
    v = seriesViewBot(gs);
    CHECK(seriesViewForfeitNote(&v) == NULL);
    seriesViewFooter(&v, buf, sizeof(buf));
    CHECK(strstr(buf, "Enter") != NULL && strstr(buf, "lobby") == NULL);
    // the final card offers Rematch / Menu, under the strip
    gs->resultsAge = roundEndCardDelay(gs) + 0.1f;
    CHECK(resultsCardVisible(gs));
    Rectangle strip = botSeriesStripRect(gs);
    CHECK(resultsButtonRect(gs, 0).y >= strip.y + strip.height);
    freeGameState(gs);
}
void test_bot_series_cheats_and_quit(void) {
    GameState *gs = seriesGame(5);
    char reply[128];
    CHECK(cheatRun(gs, "/give 10", false, reply, sizeof(reply)) == CHEAT_OK);
    CHECK(gs->cheats.used);
    playRound(gs, BOT_SERIES_BOT);
    // round 2: the toggles are gone, the CHEATS tag (and the replay refusal) stays
    CHECK(gs->botSeries.series.round == 2);
    CHECK(gs->cheats.used && gs->botSeries.cheated);
    CHECK(!replaySave(gs, "/tmp/tetorisu_test_botseries_replay.txt"));
    playRound(gs, BOT_SERIES_BOT);
    CHECK(gs->cheats.used);
    // a rematch is a clean series
    botSeriesRematch(gs);
    CHECK(!gs->cheats.used && !gs->botSeries.cheated);
    // a cheat typed between rounds still marks the series
    playRound(gs, BOT_SERIES_PLAYER);
    CHECK(!gs->cheats.used);
    gs->botState->dead = true;
    botSeriesTick(gs, STEP);
    CHECK(cheatRun(gs, "/stamina full", false, reply, sizeof(reply)) == CHEAT_OK);
    botSeriesTick(gs, SERIES_SCORE_HOLD);
    CHECK(gs->botSeries.series.round == 3 && gs->cheats.used);
    // pause between rounds: Esc pauses (not leave) and the score card's clock stops
    gs->countdown = gs->botState->countdown = 0;
    gs->botState->dead = true;
    botSeriesTick(gs, STEP);
    CHECK(botSeriesBetweenRounds(gs));
    CHECK(gamingMenuInput(gs->menuState, true));
    CHECK(gs->paused && gs->menuState->whichMenu == gamingMenu);
    float t = gs->botSeries.series.phaseTime;
    botSeriesTick(gs, 0.0f);   // the match loop passes 0 while paused
    CHECK(gs->botSeries.series.phaseTime == t && botSeriesBetweenRounds(gs));
    // quitting abandons the series; the next vs-bot match starts at 0-0
    stopVsAiGame(gs);
    CHECK(!botSeriesActive(gs) && gs->botSeries.series.phase == MATCH_IDLE);
    CHECK(gs->botSeries.series.wins[0] == 0 && gs->botSeries.series.wins[1] == 0);
    gs->paused = false;
    startVsAiGame(gs);
    CHECK(botSeriesActive(gs) && gs->botSeries.series.round == 1 && gs->botSeries.series.wins[0] == 0);
    freeGameState(gs);
}
void test_bot_series_setting_saved(void) {
    const char *path = "/tmp/tetorisu_test_botseries_settings.txt";
    Settings *s = createSettingsStruct();
    setDefaultSettings(s);
    CHECK(s->BotSeries == 1);   // default Single: vs bot plays as before
    s->Hold = 33;
    s->BotSeries = 7;
    saveSettings(s, path);
    Settings *t = createSettingsStruct();
    loadSettings(t, path);
    CHECK(t->BotSeries == 7 && t->Hold == 33);
    // junk and a missing key both read as Single
    FILE *f = fopen(path, "w");
    fprintf(f, "BotSeries=4\nHold=33\n");
    fclose(f);
    loadSettings(t, path);
    CHECK(t->BotSeries == 1);
    f = fopen(path, "w");
    fprintf(f, "Hold=33\n");
    fclose(f);
    loadSettings(t, path);
    CHECK(t->BotSeries == 1);
    // the Bot screen stepper saves only BotSeries, like the other bot settings
    GameState *gs = createGameState();
    BotMenu *menu = createBotMenu(gs);
    menu->settingsPath = path;
    gs->settings->Hold = 77;   // an unsaved edit must not reach the file
    botMenuSetSeries(menu, 5);
    CHECK(gs->settings->BotSeries == 5);
    botMenuSetSeries(menu, 6);   // invalid: ignored
    CHECK(gs->settings->BotSeries == 5);
    loadSettings(t, path);
    CHECK(t->BotSeries == 5 && t->Hold == 33);
    // saveBotChoice keeps it
    saveBotChoice(path, 2, 1);
    loadSettings(t, path);
    CHECK(t->BotSeries == 5 && t->BotDifficulty == 2);
    // and the next match plays it
    startVsAiGame(gs);
    CHECK(botSeriesActive(gs) && gs->botSeries.series.format == 5);
    freeBotMenu(menu);
    freeGameState(gs);
    freeSettings(s);
    freeSettings(t);
    remove(path);
}
static bool inside(Rectangle r, const Settings *s) {
    return r.x >= 0 && r.y >= 0 && r.x + r.width <= s->ScreenWidth && r.y + r.height <= s->ScreenHeight;
}
// The record, score card, strip and buttons at every resolution (and a small
// block size), and the Bot screen's stepper, never collide with anything.
void test_bot_series_layout_every_resolution(void) {
    GameState *gs = createGameState();
    Settings *s = gs->settings;
    int bad = 0;
    for (int r = 0; r < RESOLUTION_COUNT; r++) {
        for (int pass = 0; pass < 2; pass++) {
            setDefaultSettings(s);
            applyResolution(s, r);
            if (pass == 1) s->BlockSize = 14;
            s->BotSeries = 7;
            rebuildBoardLayouts(gs);
            startVsAiGame(gs);
            gs->menuState->whichMenu = gamingMenu;
            CHECK(botSeriesActive(gs));
            // the "9 - 9  Bo7" record: registered, on screen, clear of every element
            LayoutElement els[160];
            int n = collectLayoutElements(gs, els, 160);
            int found = -1;
            for (int i = 0; i < n; i++)
                if (strcmp(els[i].name, "bot series record") == 0) found = i;
            CHECK(found >= 0);
            if (found >= 0) {
                CHECK(inside(els[found].rect, s));
                CHECK(uiTextWidth(els[found].face, els[found].text, els[found].fontSize) <= els[found].rect.width);
            }
            // the record against every element (the vs-bot sweep itself is
            // test_layout_sweep's; at 1080x720 it has a hold/dial overlap of its own)
            int overlaps = 0;
            for (int i = 0; found >= 0 && i < n; i++)
                if (i != found && CheckCollisionRecs(els[i].rect, els[found].rect)) {
                    printf("bot series record overlaps %s\n", els[i].name);
                    overlaps++;
                }
            if (overlaps) printf("bot series layout: %d overlaps at %dx%d bs%d\n", overlaps, s->ScreenWidth,
                                 s->ScreenHeight, s->BlockSize);
            bad += overlaps;
            // score card, strip and the final buttons: on screen, stacked, apart
            Rectangle card = botSeriesCardRect(gs), strip = botSeriesStripRect(gs);
            Rectangle b0 = resultsButtonRect(gs, 0), b1 = resultsButtonRect(gs, 1);
            CHECK(inside(card, s) && inside(strip, s) && inside(b0, s) && inside(b1, s));
            CHECK(strip.y >= card.y + card.height && b0.y >= strip.y + strip.height);
            CHECK(!CheckCollisionRecs(b0, b1) && b0.width >= 120 && b0.height >= 44);
            CHECK(fabsf(card.x + card.width / 2 - s->ScreenWidth / 2.0f) < 1.0f);
            // four pips a side (Bo7) fit in the card's half
            CHECK(40 + 7 + 3 * 22 + 7 < card.width / 2);
            stopVsAiGame(gs);
        }
    }
    CHECK(bad == 0);
    // at 1600x900 the record sits where the online one does
    setDefaultSettings(s);
    applyResolution(s, 1);
    Rectangle rec = botSeriesRecordRect(s), online = duelRecordRect();
    CHECK(rec.x == online.x && rec.y == online.y && rec.width == online.width);
    Rectangle sc = scoreCardRect(), bc = scoreCardRectIn(1600, 900);
    CHECK(sc.x == bc.x && sc.y == bc.y);
    // the Bot screen: the stepper is registered and fits beside the rules column
    gs->menuState->whichMenu = botMenu;
    LayoutElement els[160];
    int n = collectLayoutElements(gs, els, 160);
    int seen = 0;
    for (int i = 0; i < n; i++)
        if (strncmp(els[i].name, "bot: series", 11) == 0) {
            seen++;
            if (els[i].text != NULL) CHECK(uiTextWidth(els[i].face, els[i].text, els[i].fontSize) <= els[i].rect.width);
        }
    CHECK(seen == 4);
    CHECK(checkLayoutOverlaps(gs) == 0);
    CHECK(botSeriesMinusRect().y + 40 <= gs->menuState->botMenu->start->rect.y);
    freeGameState(gs);
}
