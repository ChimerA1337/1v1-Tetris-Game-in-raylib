// W-302: Jiawei's Zen on screen (view/zenFx.c): the counter, the release's
// fragments under the Particles setting, and the timer bar's place.
#include "test.h"
#include "view/zenFx.h"
#include "view/menu.h"
#include "view/layout.h"
#include "model/abilities.h"
#include "model/tetorisuLogic.h"
#include "shared/characters.h"
#include "shared/settings.h"
#include "shared/definitions.h"
#include <string.h>

static GameState *zenGame(bool particles) {
    GameState *gs = createGameState();
    gs->menuState->whichMenu = gamingMenu;
    gs->characterId = CHARACTER_JIAWEI;
    resetGame(gs);
    gs->countdown = 0;
    gs->settings->ParticlesEnabled = particles ? 1 : 0;
    gs->settings->ParticleScale = 1.0f;
    zenFxReset();
    zenFxFrame(gs, 0.016f);
    return gs;
}
static void step(GameState *gs, float seconds) {
    for (float t = 0; t < seconds; t += 0.016f) zenFxFrame(gs, 0.016f);
}
void test_zenfx_counter_counts_up_as_rows_land(void) {
    GameState *gs = zenGame(true);
    zenFxTestHook(gs, 1);
    CHECK(gs->zoneActive);
    step(gs, 0.6f);
    CHECK(zenFxInk(0) > 0.95f);
    CHECK(zenFxPaper() > 0.95f);
    zenFxTestHook(gs, 3);
    zenFxTestHook(gs, 3);
    CHECK(gs->zoneLines == 2);
    zenFxFrame(gs, 0.0f);
    CHECK(zenFxShownLines(0) < 2);   // the rows are still flying down
    step(gs, 0.5f);
    CHECK(zenFxShownLines(0) == 2);
    zenFxTestHook(gs, 2);             // release
    zenFxFrame(gs, 0.016f);
    CHECK(!gs->zoneActive);
    CHECK(zenFxShownLines(0) == 0);
    step(gs, 1.0f);
    CHECK(zenFxInk(0) < 0.05f);
    freeGameState(gs);
}
void test_zenfx_release_fragments_follow_the_particles_setting(void) {
    GameState *gs = zenGame(true);
    zenFxTestHook(gs, 4);
    zenFxTestHook(gs, 1);
    zenFxTestHook(gs, 3);
    step(gs, 0.3f);
    zenFxTestHook(gs, 2);
    zenFxFrame(gs, 0.016f);
    int withParticles = zenFxFragmentCount();
    CHECK(withParticles > 20);
    step(gs, 2.0f);
    CHECK(zenFxFragmentCount() == 0);   // they fade
    freeGameState(gs);

    gs = zenGame(false);
    zenFxTestHook(gs, 4);
    zenFxTestHook(gs, 1);
    zenFxTestHook(gs, 3);
    step(gs, 0.3f);
    zenFxTestHook(gs, 2);
    zenFxFrame(gs, 0.016f);
    CHECK(zenFxFragmentCount() == 0);
    freeGameState(gs);
}
void test_zenfx_tier_hook_reaches_eight_lines(void) {
    GameState *gs = zenGame(true);
    zenFxTestHook(gs, 1);
    zenFxTestHook(gs, 5);
    zenFxTestHook(gs, 5);
    CHECK(gs->zoneLines >= ZEN_TIER_LINES);
    CHECK(zenIntensified(gs));
    freeGameState(gs);
}
void test_zen_timer_bar_sits_above_the_board(void) {
    bool outside = false;
    Rectangle r = zenTimerBarRect(400, 100, 10, 30, &outside);
    CHECK(outside);
    CHECK(r.y + r.height <= 100);
    CHECK(r.y >= 4);
    CHECK(r.x >= 400 && r.x + r.width <= 700);
    CHECK(r.height >= 14);
    // too close to the top of the screen: inside the board's buffer row instead
    r = zenTimerBarRect(400, 10, 10, 30, &outside);
    CHECK(!outside);
    CHECK(r.y >= 10 && r.y + r.height <= 10 + 30);
    // the layout registers it for Jiawei, with no overlap (the sweep checks that)
    GameState *gs = createGameState();
    gs->menuState->whichMenu = gamingMenu;
    gs->characterId = CHARACTER_JIAWEI;
    resetGame(gs);
    LayoutElement els[160];
    int n = collectLayoutElements(gs, els, 160);
    bool found = false;
    for (int i = 0; i < n; i++)
        if (strcmp(els[i].name, "zen timer") == 0) found = true;
    CHECK(found);
    CHECK(checkLayoutOverlaps(gs) == 0);
    freeGameState(gs);
}
