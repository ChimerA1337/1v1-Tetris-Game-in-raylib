// W-260: hold-to-restart / hold-to-forfeit timer and its per-mode outcome.
#include "test.h"
#include "model/holdAction.h"
#include "model/gameState.h"
#include "model/tetorisuLogic.h"
#include "model/bot.h"
#include "model/replay.h"
#include "model/board.h"
#include "view/block.h"
#include "controller/input.h"
#include "shared/settings.h"
#include "shared/audio.h"
#include "view/menu.h"
#include "raylib.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#define STEP (1.0f / 60.0f)
// Holds for `seconds` in 60 Hz frames; returns how many TICK / TRIGGER events fired.
static void holdFor(HoldAction *h, float seconds, int *ticks, int *triggers) {
    int frames = (int)lroundf(seconds / STEP);
    for (int i = 0; i < frames; i++) {
        HoldActionEvent ev = holdActionUpdate(h, true, true, STEP);
        if (ev == HOLD_EVENT_TICK && ticks) (*ticks)++;
        if (ev == HOLD_EVENT_TRIGGER && triggers) (*triggers)++;
    }
}
void test_hold_action_timer_press_hold_release(void) {
    HoldAction h;
    holdActionReset(&h);
    CHECK(!holdActionVisible(&h));
    CHECK(holdActionProgress(&h) == 0.0f);
    // not held: nothing moves
    CHECK(holdActionUpdate(&h, false, true, 1.0f) == HOLD_EVENT_NONE);
    CHECK(holdActionProgress(&h) == 0.0f);
    // one frame held: the bar shows
    CHECK(holdActionUpdate(&h, true, true, STEP) == HOLD_EVENT_NONE);
    CHECK(holdActionVisible(&h));
    CHECK(holdActionProgress(&h) > 0.0f && holdActionProgress(&h) < 0.02f);
    // to 1.0 s: two ticks (0.5, 1.0), half full, no trigger
    int ticks = 0, triggers = 0;
    holdFor(&h, 1.0f - STEP, &ticks, &triggers);
    CHECK(ticks == 2);
    CHECK(triggers == 0);
    CHECK(fabsf(holdActionProgress(&h) - 0.5f) < 0.01f);
    // release: instantly back to 0 and hidden
    CHECK(holdActionUpdate(&h, false, true, STEP) == HOLD_EVENT_NONE);
    CHECK(!holdActionVisible(&h));
    CHECK(holdActionProgress(&h) == 0.0f);
    CHECK(h.ticks == 0);
    // a new hold starts from 0 again: the full 2 s with 3 ticks and one trigger
    ticks = triggers = 0;
    holdFor(&h, 1.99f, &ticks, &triggers);
    CHECK(ticks == 3 && triggers == 0);
    holdFor(&h, 0.05f, &ticks, &triggers);
    CHECK(ticks == 3 && triggers == 1);
    // after the trigger the bar hides and keeping the key down never fires again
    CHECK(!holdActionVisible(&h));
    holdFor(&h, 5.0f, &ticks, &triggers);
    CHECK(ticks == 3 && triggers == 1);
    CHECK(holdActionProgress(&h) == 0.0f);
    // release re-arms it
    holdActionUpdate(&h, false, true, STEP);
    holdFor(&h, 2.05f, &ticks, &triggers);
    CHECK(triggers == 2);
}
void test_hold_action_tick_timing(void) {
    HoldAction h;
    holdActionReset(&h);
    float t = 0.0f;
    float tickAt[3] = { -1, -1, -1 };
    float triggerAt = -1;
    int n = 0;
    for (int i = 0; i < 200 && triggerAt < 0; i++) {
        HoldActionEvent ev = holdActionUpdate(&h, true, true, 0.01f);
        t += 0.01f;
        if (ev == HOLD_EVENT_TICK && n < 3) tickAt[n++] = t;
        if (ev == HOLD_EVENT_TRIGGER) triggerAt = t;
    }
    CHECK(n == 3);
    CHECK(fabsf(tickAt[0] - 0.5f) < 0.011f);
    CHECK(fabsf(tickAt[1] - 1.0f) < 0.011f);
    CHECK(fabsf(tickAt[2] - 1.5f) < 0.011f);
    CHECK(fabsf(triggerAt - HOLD_ACTION_SECONDS) < 0.011f);
    // a single huge step fires the trigger, not a tick
    holdActionReset(&h);
    CHECK(holdActionUpdate(&h, true, true, 3.0f) == HOLD_EVENT_TRIGGER);
    // a disabled update (paused, menus) behaves like a release
    holdActionReset(&h);
    holdActionUpdate(&h, true, true, 1.2f);
    CHECK(holdActionProgress(&h) > 0.5f);
    CHECK(holdActionUpdate(&h, true, false, STEP) == HOLD_EVENT_NONE);
    CHECK(holdActionProgress(&h) == 0.0f && !holdActionVisible(&h));
    // negative dt is ignored
    CHECK(holdActionUpdate(&h, true, true, -5.0f) == HOLD_EVENT_NONE);
    CHECK(holdActionProgress(&h) == 0.0f);
}
void test_hold_action_outcome_and_label(void) {
    CHECK(holdActionOutcome(false, false) == HOLD_OUTCOME_RESTART);
    CHECK(holdActionOutcome(false, true) == HOLD_OUTCOME_FORFEIT_BOT);
    CHECK(holdActionOutcome(true, false) == HOLD_OUTCOME_FORFEIT_ONLINE);
    CHECK(holdActionOutcome(true, true) == HOLD_OUTCOME_FORFEIT_ONLINE);
    CHECK(strcmp(holdActionLabel(HOLD_OUTCOME_RESTART), "RESTART") == 0);
    CHECK(strcmp(holdActionLabel(HOLD_OUTCOME_FORFEIT_BOT), "FORFEIT") == 0);
    CHECK(strcmp(holdActionLabel(HOLD_OUTCOME_FORFEIT_ONLINE), "FORFEIT") == 0);
}
// Drives holdActionApply (the controller) frame by frame for `seconds`.
static int applyFor(GameState *gs, bool down, float seconds) {
    int triggers = 0;
    int frames = (int)lroundf(seconds / STEP);
    for (int i = 0; i < frames; i++)
        if (holdActionApply(gs, down, STEP) == HOLD_EVENT_TRIGGER) triggers++;
    return triggers;
}
void test_hold_action_solo_restarts(void) {
    GameState *gs = createGameState();
    gs->menuState->whichMenu = gamingMenu;
    resetGame(gs);
    gs->countdown = 0;
    // some progress to throw away
    Board *b = gs->boards->leftBoard;
    getBlock(b, 0, b->yBlocks - 1)->occupied = true;
    gs->piecesPlaced = 7;
    gs->linesCleared = 3;
    gs->elapsedTime = 12.0f;
    replayRecord(gs, 5, 1);
    int tick1 = sfxRequestCount(SFX_HOLD_TICK1), tick2 = sfxRequestCount(SFX_HOLD_TICK2);
    int tick3 = sfxRequestCount(SFX_HOLD_TICK3), confirm = sfxRequestCount(SFX_HOLD_CONFIRM);
    // a 1 s hold and release changes nothing
    CHECK(applyFor(gs, true, 1.0f) == 0);
    CHECK(holdActionVisible(&gs->holdAction));
    applyFor(gs, false, STEP);
    CHECK(!holdActionVisible(&gs->holdAction));
    CHECK(gs->piecesPlaced == 7 && getBlock(b, 0, b->yBlocks - 1)->occupied);
    CHECK(sfxRequestCount(SFX_HOLD_TICK1) == tick1 + 1 && sfxRequestCount(SFX_HOLD_TICK2) == tick2 + 1);
    // the full 2 s restarts: board, stats, replay and countdown like a rematch
    CHECK(applyFor(gs, true, 2.05f) == 1);
    CHECK(!gs->dead);
    CHECK(!getBlock(b, 0, b->yBlocks - 1)->occupied);
    CHECK(gs->piecesPlaced == 0 && gs->linesCleared == 0 && gs->elapsedTime == 0.0f);
    CHECK(gs->countdown == 3.0f);
    CHECK(replayEventCount(gs) == 0);
    CHECK(gs->mino != NULL);
    CHECK(sfxRequestCount(SFX_HOLD_TICK3) == tick3 + 1);
    CHECK(sfxRequestCount(SFX_HOLD_CONFIRM) == confirm + 1);
    // still holding: no second restart
    gs->piecesPlaced = 2;
    CHECK(applyFor(gs, true, 3.0f) == 0);
    CHECK(gs->piecesPlaced == 2);
    // paused: the timer never runs
    applyFor(gs, false, STEP);
    gs->paused = true;
    CHECK(applyFor(gs, true, 3.0f) == 0);
    CHECK(!holdActionVisible(&gs->holdAction));
    gs->paused = false;
    // a topped-out solo game restarts too
    gs->dead = true;
    applyFor(gs, false, STEP);
    CHECK(applyFor(gs, true, 2.05f) == 1);
    CHECK(!gs->dead);
    // other screens: nothing
    applyFor(gs, false, STEP);
    gs->menuState->whichMenu = settingsMenu;
    CHECK(applyFor(gs, true, 3.0f) == 0);
    gs->menuState->whichMenu = mainMenu;
    CHECK(applyFor(gs, true, 3.0f) == 0);
    freeGameState(gs);
}
void test_hold_action_vs_bot_forfeits(void) {
    GameState *gs = createGameState();
    gs->menuState->whichMenu = gamingMenu;
    gs->settings->BotEnabled = 1;
    startVsAiGame(gs);
    CHECK(gs->botState != NULL);
    gs->countdown = 0;
    gs->botState->countdown = 0;
    CHECK(holdActionCurrentOutcome(gs) == HOLD_OUTCOME_FORFEIT_BOT);
    CHECK(applyFor(gs, true, 1.5f) == 0);
    applyFor(gs, false, STEP);
    CHECK(!gs->dead && matchLive(gs));
    CHECK(applyFor(gs, true, 2.05f) == 1);
    // the player loses: dead, the bot survives, the match is over
    CHECK(gs->dead);
    CHECK(!gs->botState->dead);
    CHECK(!matchLive(gs));
    // a finished match can't be forfeited again
    applyFor(gs, false, STEP);
    CHECK(!holdActionEnabled(gs));
    CHECK(applyFor(gs, true, 3.0f) == 0);
    // paused mid-match: no forfeit
    applyFor(gs, false, STEP);
    resetGame(gs);
    resetGame(gs->botState);
    gs->paused = true;
    CHECK(applyFor(gs, true, 3.0f) == 0);
    CHECK(!gs->dead);
    freeGameState(gs);
}
void test_hold_action_restart_key_setting(void) {
    Settings *s = createSettingsStruct();
    setDefaultSettings(s);
    CHECK(s->Restart == KEY_R);
    s->Restart = KEY_T;
    const char *path = "/tmp/test_hold_restart_settings.txt";
    saveSettings(s, path);
    Settings *t = createSettingsStruct();
    loadSettings(t, path);
    CHECK(t->Restart == KEY_T);
    // an old settings file without the key gets the default
    FILE *f = fopen(path, "w");
    if (f) { fprintf(f, "Hold=67\n"); fclose(f); }
    loadSettings(t, path);
    CHECK(t->Restart == KEY_R);
    remove(path);
    // it is a rebindable Controls row
    SettingsMenu *menu = createSettingsMenu(s, NULL);
    bool found = false;
    for (int i = 0; i < menu->fieldCount; i++)
        if (menu->fields[i].target == (void *)&s->Restart) {
            found = menu->fields[i].type == SETTING_KEY && strcmp(menu->fields[i].section, "Controls") == 0;
        }
    CHECK(found);
    freeSettingsMenu(menu);
    freeSettings(t);
    freeSettings(s);
}
// The bar sits in the top buffer row of the player's own board, above where
// pieces spawn, on every game layout.
#include "view/stats.h"
static bool barFits(GameState *gs) {
    Rectangle r = holdActionBarRect(gs);
    Board *b = gs->boards->leftBoard;
    float bs = (float)gs->settings->BlockSize;
    return r.x >= b->startX && r.x + r.width <= b->startX + b->xBlocks * bs &&
           r.y >= b->startY && r.y + r.height <= b->startY + bs && r.width >= 80.0f;
}
void test_hold_action_bar_over_own_board(void) {
    GameState *gs = createGameState();
    gs->menuState->whichMenu = gamingMenu;
    CHECK(barFits(gs));
    gs->settings->BotEnabled = 1;
    startVsAiGame(gs);
    CHECK(barFits(gs));
    Rectangle r = holdActionBarRect(gs);
    Board *bot = gs->botState->boards->leftBoard;
    CHECK(r.x + r.width < bot->startX);  // never over the bot's board
    stopVsAiGame(gs);
    gs->menuState->whichMenu = multiplayerMenu;
    CHECK(barFits(gs));
    freeGameState(gs);
}
