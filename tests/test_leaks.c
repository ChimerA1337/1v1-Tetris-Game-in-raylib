#include "test.h"
#include "model/gameState.h"
#include "model/tetorisuLogic.h"
#include "model/bot.h"
#include "model/minos.h"
#include "model/lineSends.h"
#include "view/hold.h"
#include "shared/settings.h"
void test_lifecycle_create_free_no_leaks(void) {
    {
        GameState *gs = createGameState();
        startVsAiGame(gs);
        heuristicBotTick(gs->botState);
        hold(gs);
        recieveLines(gs);
        resetGame(gs);
        resetGame(gs->botState);
        stopVsAiGame(gs);
        startVsAiGame(gs);
        stopVsAiGame(gs);
        freeGameState(gs);
    }
}
void test_settings_save_load_cycle_no_leaks(void) {
    {
        Settings *s = createSettingsStruct();
        loadSettings(s, "data/settings.txt");
        saveSettings(s, "/tmp/test_leak_settings.txt");
        loadSettings(s, "/tmp/test_leak_settings.txt");
        freeSettings(s);
    }
}
