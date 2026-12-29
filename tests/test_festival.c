// Festival follow-ups (W-271..W-275): the effects ladder, the lantern garbage
// meter and comets, the results card, the settings tab rail, spell voices.
#include "test.h"
#include "model/gameState.h"
#include "model/tetorisuLogic.h"
#include "model/minos.h"
#include "view/block.h"
#include "view/particles.h"
#include "view/stats.h"
#include "shared/settings.h"
#include "shared/definitions.h"
#include <string.h>
#include <math.h>
// W-271: the ladder. Fireworks from a full T-spin single up; minis, other
// spins and plain singles/doubles/triples only get the callout.
void test_clear_callout_tiers_and_text(void) {
    ClearCallout c = clearCallout(1, -1, 0, false);
    CHECK(c.tier == 0 && c.kind == CALLOUT_PLAIN && strcmp(c.main, "SINGLE") == 0 && c.prefix[0] == '\0');
    c = clearCallout(3, -1, 0, false);
    CHECK(c.tier == 0 && strcmp(c.main, "TRIPLE") == 0);
    c = clearCallout(4, -1, 0, false);
    CHECK(c.tier == 2 && c.kind == CALLOUT_TETORISU && strcmp(c.main, "TETORISU") == 0);
    c = clearCallout(1, MinoT, 0, false);
    CHECK(c.tier == 1 && c.kind == CALLOUT_TSPIN && strcmp(c.prefix, "T-SPIN") == 0 && strcmp(c.main, "SINGLE") == 0);
    c = clearCallout(2, MinoT, 0, false);
    CHECK(c.tier == 2 && strcmp(c.main, "DOUBLE") == 0);
    c = clearCallout(3, MinoT, 0, false);
    CHECK(c.tier == 3 && strcmp(c.main, "TRIPLE") == 0);
    c = clearCallout(1, MinoT, 1, false);  // mini
    CHECK(c.tier == 0 && strcmp(c.prefix, "T-SPIN MINI") == 0);
    c = clearCallout(2, MinoS, 0, false);  // all-mini rule: other spins are not a ladder event
    CHECK(c.tier == 0 && strcmp(c.prefix, "S-SPIN") == 0);
    c = clearCallout(2, MinoT, 0, true);
    CHECK(c.tier == 3 && c.kind == CALLOUT_PC && strcmp(c.prefix, "PERFECT") == 0 && strcmp(c.main, "CLEAR") == 0);
    // every callout fits its column at the smallest size the view allows
    CHECK(calloutLifetime(3) > calloutLifetime(0));
}
void test_clear_sets_callout_and_fireworks_follow_particles(void) {
    clearFireworks();
    GameState *gs = makeTestGame();
    Board *board = gs->boards->leftBoard;
    int width = gs->settings->GridWidth;
    gs->settings->ParticlesEnabled = 1;
    gs->settings->ParticleScale = 1.0f;
    gs->pendingSpinType = -1;
    gs->piecesPlaced = 5;
    getBlock(board, 0, 15)->occupied = true;  // not a perfect clear
    for (int y = 20; y < 24; y++)
        for (int x = 0; x < width; x++) getBlock(board, x, y)->occupied = true;
    CHECK(clearLines(gs) == 4);
    CHECK(strcmp(gs->calloutMain, "TETORISU") == 0);
    CHECK(gs->calloutTier == 2);
    CHECK(gs->calloutAge == 0.0f);
    CHECK(pendingFireworkBursts() == 2);
    updateParticles(0.5f);
    CHECK(activeFireworkSparks() > 0);
    updateParticles(3.0f);
    CHECK(activeFireworkSparks() == 0 && pendingFireworkBursts() == 0);
    // Particles off (the Minimal preset): no sparks, the flash ring still plays
    gs->settings->ParticlesEnabled = 0;
    CHECK(fireworkSparkBudget(gs->settings, 3) == 0);
    for (int x = 0; x < width; x++) getBlock(board, x, 23)->occupied = true;
    gs->pendingSpinType = MinoT;
    gs->spinTier = 0;
    CHECK(clearLines(gs) == 1);
    CHECK(gs->calloutTier == 1 && strcmp(gs->calloutPrefix, "T-SPIN") == 0);
    CHECK(pendingFireworkBursts() == 1);
    updateParticles(0.2f);
    CHECK(activeFireworkSparks() == 0);
    // a plain single: callout only
    clearFireworks();
    for (int x = 0; x < width; x++) getBlock(board, x, 23)->occupied = true;
    gs->pendingSpinType = -1;
    CHECK(clearLines(gs) == 1);
    CHECK(gs->calloutTier == 0 && strcmp(gs->calloutMain, "SINGLE") == 0);
    CHECK(pendingFireworkBursts() == 0);
    // the spark budget scales with Particle amount and stays bounded
    gs->settings->ParticlesEnabled = 1;
    gs->settings->ParticleScale = 2.0f;
    CHECK(fireworkSparkBudget(gs->settings, 3) <= 60);
    gs->settings->ParticleScale = 0.5f;
    CHECK(fireworkSparkBudget(gs->settings, 1) < fireworkSparkBudget(gs->settings, 3));
    clearFireworks();
    freeTestGame(gs);
}
