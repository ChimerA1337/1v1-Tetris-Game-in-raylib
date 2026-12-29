// W-332 the B2B lantern and the surge release comets (design-refs/SURGE_HUD.md).
#include "test.h"
#include "view/surgeFx.h"
#include "view/duelFx.h"
#include "view/layout.h"
#include "view/meters.h"
#include "view/menu.h"
#include "view/chatView.h"
#include "net/chat.h"
#include "model/surge.h"
#include "model/bot.h"
#include "model/tetorisuLogic.h"
#include "shared/settings.h"
#include "shared/characters.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static bool overlaps(Rectangle a, Rectangle b) {
    return a.x < b.x + b.width && b.x < a.x + a.width && a.y < b.y + b.height && b.y < a.y + a.height;
}
static bool inside(Vector2 p, Rectangle r) {
    return p.x > r.x && p.x < r.x + r.width && p.y > r.y && p.y < r.y + r.height;
}
// Every 2 px along the path: never inside either well.
static bool pathClearOfWells(const GameState *gs, const Vector2 *pts, int n) {
    DuelGeom g[2];
    duelGeom(gs, 0, &g[0]);
    duelGeom(gs, 1, &g[1]);
    for (int i = 1; i < n; i++) {
        float len = hypotf(pts[i].x - pts[i - 1].x, pts[i].y - pts[i - 1].y);
        int steps = (int)(len / 2.0f) + 1;
        for (int k = 0; k <= steps; k++) {
            float t = (float)k / steps;
            Vector2 p = { pts[i - 1].x + (pts[i].x - pts[i - 1].x) * t, pts[i - 1].y + (pts[i].y - pts[i - 1].y) * t };
            for (int b = 0; b < 2; b++)
                if (g[b].valid && inside(p, g[b].well)) return false;
        }
    }
    return true;
}
// The surge slots and chips overlap no other HUD element; the comets from each
// slot (to the other side and blocked home) never cross a well.
static int checkSurgeLayout(GameState *gs, const char *label, int *lanterns) {
    int bad = 0;
    LayoutElement els[160];
    int n = collectLayoutElements(gs, els, 160);
    const Settings *s = gs->settings;
    for (int a = 0; a < n; a++) {
        if (strstr(els[a].name, "surge") == NULL) continue;
        if (strstr(els[a].name, "lantern") != NULL) (*lanterns)++;
        Rectangle r = els[a].rect;
        if (r.x < 0 || r.y < 0 || r.x + r.width > s->ScreenWidth || r.y + r.height > s->ScreenHeight) {
            printf("[surge %s] off screen: %s\n", label, els[a].name);
            bad++;
        }
        for (int b = 0; b < n; b++) {
            if (b == a || !overlaps(r, els[b].rect)) continue;
            printf("[surge %s] overlap: %s / %s\n", label, els[a].name, els[b].name);
            bad++;
        }
    }
    DuelGeom g[2];
    duelGeom(gs, 0, &g[0]);
    duelGeom(gs, 1, &g[1]);
    for (int from = 0; from < 2; from++) {
        Rectangle slot;
        if (!g[0].valid || !g[1].valid || !surgeSlotRect(gs, from, &slot)) continue;
        for (int i = 0; i < 2; i++)
            if (g[i].valid && (overlaps(slot, g[i].well) || overlaps(slot, g[i].board))) {
                printf("[surge %s] slot %d over well %d\n", label, from, i);
                bad++;
            }
        Vector2 start = { slot.x + (slot.width - 8) / 2, slot.y + slot.height - 60 };
        for (int k = 0; k < 2; k++) {
            int to = k == 0 ? 1 - from : from;
            Vector2 land = garbageMeterImpact(g[to].meter, 3, (float)s->BlockSize);
            Vector2 pts[64];
            int np = surgeCometPath(gs, from, to, start, land, pts, 64);
            if (np < 2 || !pathClearOfWells(gs, pts, np)) {
                printf("[surge %s] comet %d -> %d crosses a well (%d points)\n", label, from, to, np);
                bad++;
            }
            if (np >= 2 && (fabsf(pts[np - 1].x - land.x) > 0.5f || fabsf(pts[np - 1].y - land.y) > 0.5f)) bad++;
        }
    }
    return bad;
}
void test_surge_lantern_layout_every_resolution(void) {
    GameState *gs = createGameState();
    Settings *s = gs->settings;
    int bad = 0, lanterns = 0;
    for (int r = 0; r < RESOLUTION_COUNT; r++) {
        for (int pass = 0; pass < 2; pass++) {
            setDefaultSettings(s);
            applyResolution(s, r);
            if (pass == 1) s->BlockSize = 14;
            char label[48];
            snprintf(label, sizeof(label), "%dx%d bs%d", s->ScreenWidth, s->ScreenHeight, s->BlockSize);
            rebuildBoardLayouts(gs);
            // with the chat column shut and open (W-321: it takes the left edge)
            for (int chat = 0; chat < 2; chat++) {
                gs->chat->open = chat == 1;
                startVsAiGame(gs);
                gs->menuState->whichMenu = gamingMenu;
                if (chat) CHECK(chatColumnVisible(gs));
                bad += checkSurgeLayout(gs, label, &lanterns);
                stopVsAiGame(gs);
                gs->menuState->whichMenu = multiplayerMenu;
                bad += checkSurgeLayout(gs, label, &lanterns);
            }
            gs->chat->open = false;
        }
    }
    CHECK(bad == 0);
    CHECK(lanterns >= 8);   // the big screens hang real lanterns
    // the web canvas (1600x900, fitted): both sides hang a full-size lantern
    setDefaultSettings(s);
    applyResolution(s, 1);
    rebuildBoardLayouts(gs);
    startVsAiGame(gs);
    gs->menuState->whichMenu = gamingMenu;
    for (int side = 0; side < 2; side++) {
        float scale = 0;
        Rectangle slot, chip;
        CHECK(surgeSlotRect(gs, side, &slot));
        CHECK(surgeLanternFits(gs, side, &scale, &chip));
        CHECK(scale >= 0.6f);
    }
    // solo: no duel geometry, no lantern
    stopVsAiGame(gs);
    gs->menuState->whichMenu = gamingMenu;
    Rectangle none;
    CHECK(!surgeSlotRect(gs, 1, &none));
    freeGameState(gs);
}
static GameState *lanternGame(void) {
    GameState *gs = createGameState();
    setDefaultSettings(gs->settings);
    applyResolution(gs->settings, 1);
    rebuildBoardLayouts(gs);
    resetGame(gs);
    startVsAiGame(gs);
    gs->menuState->whichMenu = gamingMenu;
    gs->countdown = 0;
    gs->settings->ParticlesEnabled = 1;
    gs->settings->ParticleScale = 1.0f;
    surgeFxReset();
    duelFxReset();
    surgeFxFrame(gs, 0.0f);
    surgeFxPoll(gs);   // syncs
    return gs;
}
static void frames(GameState *gs, float seconds) {
    for (float t = 0; t < seconds; t += 1.0f / 60.0f) {
        surgeFxPoll(gs);
        surgeFxFrame(gs, 1.0f / 60.0f);
    }
}
void test_surge_lantern_follows_the_streak(void) {
    GameState *gs = lanternGame();
    CHECK(surgeFxShown(0) == -1 && surgeFxShown(1) == -1);
    gs->b2b = 0;
    frames(gs, 0.1f);
    CHECK(surgeFxShown(0) == -1);   // x0 shows nothing
    gs->b2b = 1;
    frames(gs, 0.3f);
    CHECK(surgeFxShown(0) == 1 && surgeFxTier(0) == 0);
    gs->b2b = 4;
    frames(gs, 0.3f);
    CHECK(surgeFxShown(0) == 4 && surgeFxTier(0) == 1);
    CHECK(surgeFxSparks() > 0);     // the tier-up spark ring
    gs->b2b = 12;
    frames(gs, 0.3f);
    CHECK(surgeFxTier(0) == 3);
    gs->b2b = 24;
    frames(gs, 0.3f);
    CHECK(surgeFxTier(0) == 4 && surgeFxShown(0) == 24);
    // the bot's side has its own
    gs->botState->b2b = 9;
    frames(gs, 0.3f);
    CHECK(surgeFxShown(1) == 9 && surgeFxTier(1) == 2);
    // a release: three comets, the cancelled third hops home
    gs->surgeSentSeg[0] = 8; gs->surgeSentSeg[1] = 8; gs->surgeSentSeg[2] = 0;
    gs->surgeClearSent = 2;
    gs->surgeSerial++;
    gs->b2b = B2B_NONE;
    CHECK(surgeFxPoll(gs) == 1);
    CHECK(surgeFxComets() == 3);
    int toOther = 0, home = 0;
    for (int i = 0; i < 3; i++) {
        Vector2 pts[64];
        int n = surgeFxCometPath(i, pts, 64);
        CHECK(n >= 2 && pathClearOfWells(gs, pts, n));
        if (surgeFxCometTarget(i) == 1) toOther++;
        else if (surgeFxCometTarget(i) == 0) home++;
    }
    CHECK(toOther == 2 && home == 1);
    frames(gs, 0.2f);
    CHECK(surgeFxShown(0) == -1);   // popped
    frames(gs, 1.2f);
    CHECK(surgeFxComets() == 0);
    // a break at x1-3 fizzles out, no comets
    gs->b2b = 2;
    frames(gs, 0.3f);
    CHECK(surgeFxShown(0) == 2);
    gs->b2b = B2B_NONE;
    frames(gs, 0.6f);
    CHECK(surgeFxShown(0) == -1 && surgeFxComets() == 0);
    // Particles off: no sparks, the comets still fly
    gs->settings->ParticlesEnabled = 0;
    frames(gs, 1.0f);
    gs->b2b = 4;
    frames(gs, 0.2f);
    CHECK(surgeFxShown(0) == 4 && surgeFxSparks() == 0);
    gs->surgeSentSeg[0] = 2; gs->surgeSentSeg[1] = 1; gs->surgeSentSeg[2] = 1;
    gs->surgeSerial++;
    gs->b2b = B2B_NONE;
    CHECK(surgeFxPoll(gs) == 1 && surgeFxComets() == 3);
    frames(gs, 0.3f);
    CHECK(surgeFxSparks() == 0);
    // a new round hides everything at once
    frames(gs, 1.5f);
    gs->b2b = 7;
    frames(gs, 0.3f);
    CHECK(surgeFxShown(0) == 7);
    gs->countdown = 3.0f;
    surgeFxFrame(gs, 1.0f / 60.0f);
    CHECK(surgeFxShown(0) == -1);
    surgeFxReset();
    duelFxReset();
    stopVsAiGame(gs);
    freeGameState(gs);
}
