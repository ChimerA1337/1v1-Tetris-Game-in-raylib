#include "test.h"
#include "model/gameState.h"
#include "model/tetrisLogic.h"
#include "model/bot.h"
#include "model/minos.h"
#include "model/lineSends.h"
#include "view/hold.h"
#include "shared/settings.h"

// Full lifecycle cycles: every create* must have a matching free* called.
// Run under ASan/LSan (test.bash sanitizer pass) to prove it.
void test_lifecycle_create_free_no_leaks(void) {
    for (int i = 0; i < 3; i++) {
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
    CHECK(1);
}

void test_settings_save_load_cycle_no_leaks(void) {
    for (int i = 0; i < 3; i++) {
        Settings *s = createSettingsStruct();
        loadSettings(s, "data/settings.txt");
        saveSettings(s, "/tmp/test_leak_settings.txt");
        loadSettings(s, "/tmp/test_leak_settings.txt");
        freeSettings(s);
    }
    CHECK(1);
}
