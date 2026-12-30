// W-391: the round end, "The last firework" (include/view/roundEnd.h).
#include "test.h"
#include "view/roundEnd.h"
#include "view/charArt.h"
#include "view/layout.h"
#include "view/menu.h"
#include "view/results.h"
#include "model/bot.h"
#include "model/board.h"
#include "view/block.h"
#include "model/botSeries.h"
#include "model/tetorisuLogic.h"
#include "net/network.h"
#include "net/series.h"
#include "shared/audio.h"
#include "shared/characters.h"
#include "shared/definitions.h"
#include "shared/settings.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static bool within(Rectangle r, Rectangle box, float slack) {
    return r.x >= box.x - slack && r.y >= box.y - slack && r.x + r.width <= box.x + box.width + slack &&
           r.y + r.height <= box.y + box.height + slack;
}
static bool ownElement(const char *name, int side, bool online) {
    // the side's own board and the things that may sit under a falling beat
    static const char *const passThrough[] = { "cut-in band", "surge", "chat column", "garbage edge glow",
                                               "foresight outline" };
    for (size_t i = 0; i < sizeof(passThrough) / sizeof(passThrough[0]); i++)
        if (strstr(name, passThrough[i]) != NULL) return true;
    if (side == 0) return strcmp(name, "player board") == 0;
    return strcmp(name, online ? "opponent board" : "bot board") == 0;
}
// Every piece of one side's beat stays in its board (the poses may lean half a
// block past its sides), and the banner and burst never reach anything else.
static int checkSide(GameState *gs, int side, int character, bool online, const char *label) {
    RoundEndLayout L;
    if (!roundEndLayout(gs, side, character, &L)) {
        printf("round end %s side %d: no layout\n", label, side);
        return 1;
    }
    int bad = 0;
    float B = L.B;
    Rectangle poseBox = { L.board.x - 0.5f * B, L.board.y, L.board.width + B, L.board.height };
    bool art = charArtInfo(character) != NULL;
    if (art && (!within(L.koPose, poseBox, 0.5f) || !within(L.winPose, poseBox, 0.5f))) {
        printf("round end %s side %d char %d: pose outside its board\n", label, side, character);
        bad++;
    }
    if (!art && (!within(L.koMedal, L.board, 0.5f) || !within(L.winMedal, L.board, 0.5f))) {
        printf("round end %s side %d char %d: medallion outside its board\n", label, side, character);
        bad++;
    }
    if (!within(L.stamp, L.board, 0.5f)) {
        printf("round end %s side %d: stamp outside its board\n", label, side);
        bad++;
    }
    if (!within(L.koBubble, poseBox, 0.5f) || !within(L.winBubble, poseBox, 0.5f)) {
        printf("round end %s side %d char %d: bubble outside its board\n", label, side, character);
        bad++;
    }
    LayoutElement el[160];
    int n = collectLayoutElements(gs, el, 160);
    for (int i = 0; i < n; i++) {
        if (ownElement(el[i].name, side, online)) continue;
        if (CheckCollisionRecs(L.banner, el[i].rect)) {
            printf("round end %s side %d: banner overlaps %s\n", label, side, el[i].name);
            bad++;
        }
    }
    // the burst's column ends short of the other well
    RoundEndLayout O;
    if (roundEndLayout(gs, 1 - side, character, &O)) {
        bool clear = side == 0 ? L.columnR <= O.well.x : L.columnL >= O.well.x + O.well.width;
        if (!clear) {
            printf("round end %s side %d: burst column reaches the other well\n", label, side);
            bad++;
        }
    }
    return bad;
}
static int checkChip(GameState *gs, bool online, const char *label, int *found) {
    Rectangle c = roundEndChipRect(gs);
    if (c.width <= 0) return 0;
    (*found)++;
    int bad = 0;
    const Settings *s = gs->settings;
    if (c.x < 0 || c.y < 0 || c.x + c.width > s->ScreenWidth || c.y + c.height > s->ScreenHeight) {
        printf("round end %s: chip off screen\n", label);
        bad++;
    }
    if (c.width < 280 * 0.72f - 0.5f) bad++;
    LayoutElement el[160];
    int n = collectLayoutElements(gs, el, 160);
    for (int i = 0; i < n; i++) {
        // nothing at all may sit under it: no side's own element is exempt
        if (ownElement(el[i].name, 2, online) && strstr(el[i].name, "board") == NULL) continue;
        if (CheckCollisionRecs(c, el[i].rect)) {
            printf("round end %s: chip overlaps %s\n", label, el[i].name);
            bad++;
        }
    }
    return bad;
}
void test_roundend_layout_every_resolution(void) {
    GameState *gs = createGameState();
    Settings *s = gs->settings;
    const int chars[3] = { CHARACTER_LISA, CHARACTER_JIAWEI, 0 };
    CHECK(charArtInfo(CHARACTER_LISA) != NULL);
    int bad = 0, sides = 0, chipsVsBot = 0, chipsOnline = 0;
    bool chipAt1600 = false;
    for (int r = 0; r < RESOLUTION_COUNT; r++) {
        for (int pass = 0; pass < 2; pass++) {
            setDefaultSettings(s);
            applyResolution(s, r);
            if (pass == 1) s->BlockSize = 14;
            s->BotSeries = 3;
            char label[64];
            snprintf(label, sizeof(label), "%dx%d bs%d", s->ScreenWidth, s->ScreenHeight, s->BlockSize);
            rebuildBoardLayouts(gs);
            for (int mode = 0; mode < 2; mode++) {
                bool online = mode == 1;
                if (!online) startVsAiGame(gs);
                gs->menuState->whichMenu = online ? multiplayerMenu : gamingMenu;
                for (int c = 0; c < 3; c++)
                    for (int side = 0; side < 2; side++) {
                        bad += checkSide(gs, side, chars[c], online, label);
                        sides++;
                    }
                int before = online ? chipsOnline : chipsVsBot;
                bad += checkChip(gs, online, label, online ? &chipsOnline : &chipsVsBot);
                if (r == 1 && pass == 0 && (online ? chipsOnline : chipsVsBot) > before) chipAt1600 = true;
                if (!online) stopVsAiGame(gs);
            }
        }
    }
    printf("[round end] %d sides checked, chip placed %d (vs bot) / %d (online) times\n", sides, chipsVsBot,
           chipsOnline);
    CHECK(bad == 0);
    CHECK(sides >= RESOLUTION_COUNT * 2 * 2 * 3 * 2);
    CHECK(chipAt1600);
    // at 1600x900 the chip is there for both modes
    CHECK(chipsVsBot >= 1 && chipsOnline >= 1);
    freeGameState(gs);
}
static int countAll(int *out) {
    static const SfxId ids[] = { SFX_ROUNDEND_DON, SFX_ROUNDEND_LAUNCH, SFX_ROUNDEND_BURST, SFX_ROUNDEND_SWEEP,
                                 SFX_ROUNDEND_KO,  SFX_ROUNDEND_STAMP,  SFX_ROUNDEND_WIN,   SFX_ROUNDEND_POP };
    for (int i = 0; i < 8; i++) out[i] = sfxRequestCount(ids[i]);
    return 8;
}
static void playBeat(GameState *gs, float from, float to) {
    for (float t = from; t <= to; t += 1.0f / 60.0f) {
        gs->resultsAge = t;
        roundEndFrame(gs);
    }
}
static int occupiedCells(const Board *b) {
    int n = 0;
    for (int i = 0; i < b->xBlocks * b->yBlocks; i++) n += b->blocks[i].occupied;
    return n;
}
void test_roundend_timing_and_sounds(void) {
    GameState *gs = createGameState();
    Settings *s = gs->settings;
    setDefaultSettings(s);
    applyResolution(s, 1);
    s->BotSeries = 1;
    s->CharacterInBoard = 1;
    rebuildBoardLayouts(gs);
    resetGame(gs);
    startVsAiGame(gs);
    gs->menuState->whichMenu = gamingMenu;
    GameState *bot = gs->botState;
    // nothing before the KO
    roundEndFrame(gs);
    CHECK(!roundEndView(gs).active && !roundEndHidesPiece(0));
    CHECK(!roundEndHidesCells(gs->boards->leftBoard));
    // a few cells on the bot's board: the model keeps them through the beat
    Board *bb = bot->boards->leftBoard;
    for (int x = 0; x < 6; x++) getBlock(bb, x, bb->yBlocks - 1)->occupied = true;
    int cellsBefore = occupiedCells(bb);
    // the bot tops out: a single game, the player takes it
    bot->dead = true;
    gs->resultsAge = 0;
    RoundEndView v = roundEndView(gs);
    CHECK(v.active && v.winner == 0 && v.final && !v.series && !v.doubleKo && !v.forfeit);
    int c0[8], c1[8];
    countAll(c0);
    playBeat(gs, 0.0f, 3.0f);
    countAll(c1);
    // every sound once (the bubbles pop twice), none again
    for (int i = 0; i < 7; i++) CHECK(c1[i] == c0[i] + 1);
    CHECK(c1[7] == c0[7] + 2);
    CHECK(roundEndHidesCells(bb) && roundEndHidesCells(gs->boards->leftBoard) && roundEndHidesPiece(1));
    CHECK(occupiedCells(bb) == cellsBefore);
    // paused: the clock holds (main stops resultsAge), nothing fires again
    countAll(c0);
    for (int i = 0; i < 30; i++) roundEndFrame(gs);
    countAll(c1);
    for (int i = 0; i < 8; i++) CHECK(c1[i] == c0[i]);
    CHECK(roundEndView(gs).t == gs->resultsAge);
    // the single game's card waits for the beat
    gs->resultsAge = ROUND_END_CARD_AT - 0.05f;
    CHECK(!resultsCardVisible(gs));
    gs->resultsAge = ROUND_END_CARD_AT + 0.1f;
    CHECK(resultsCardVisible(gs));
    // the next game: the beat is gone and the boards draw their own cells again
    bot->dead = false;
    roundEndFrame(gs);
    CHECK(!roundEndHidesCells(bb) && !roundEndHidesPiece(0));
    // Character in board off: no figures, so no bubble pops
    s->CharacterInBoard = 0;
    gs->dead = true;
    countAll(c0);
    playBeat(gs, 0.0f, 3.0f);
    countAll(c1);
    CHECK(c1[7] == c0[7] && c1[0] == c0[0] + 1);
    v = roundEndView(gs);
    CHECK(v.active && v.winner == 1 && !v.doubleKo);
    gs->dead = false;
    roundEndFrame(gs);
    // a double KO goes to the bot, and both stacks go up: two bursts, no sweep
    s->CharacterInBoard = 1;
    gs->dead = true;
    bot->dead = true;
    countAll(c0);
    playBeat(gs, 0.0f, 3.0f);
    countAll(c1);
    v = roundEndView(gs);
    CHECK(v.active && v.winner == 1 && v.doubleKo);
    CHECK(c1[2] == c0[2] + 2 && c1[3] == c0[3]);
    // a forfeit reads as one
    gs->forfeited = true;
    bot->dead = false;
    CHECK(roundEndView(gs).forfeit);
    gs->forfeited = false;
    gs->dead = false;
    roundEndFrame(gs);
    // a series round: the chip, the card only after the final round
    stopVsAiGame(gs);
    s->BotSeries = 3;
    startVsAiGame(gs);
    gs->menuState->whichMenu = gamingMenu;
    bot = gs->botState;
    CHECK(botSeriesActive(gs));
    bot->dead = true;
    gs->resultsAge = 0;
    v = roundEndView(gs);
    CHECK(v.active && v.series && !v.final);
    CHECK(roundEndCardDelay(gs) == ROUND_END_FINAL_CARD_AT);
    stopVsAiGame(gs);
    // solo stays as it was
    CHECK(roundEndCardDelay(gs) == RESULTS_DELAY);
    freeGameState(gs);
}
void test_roundend_online_follows_the_series_clock(void) {
    GameState *gs = createGameState();
    Settings *s = gs->settings;
    setDefaultSettings(s);
    applyResolution(s, 1);
    rebuildBoardLayouts(gs);
    gs->menuState->whichMenu = multiplayerMenu;
    NetworkState *n = gs->networkState;
    seriesBeginLocal(&n->series, 3);
    seriesStartRound(&n->series, 1);
    CHECK(!roundEndView(gs).active);
    int self = netSelfSide(n);
    CHECK(seriesRoundOver(&n->series, 1, self));
    RoundEndView v = roundEndView(gs);
    CHECK(v.active && v.winner == 0 && v.series && !v.final && v.t == 0.0f);
    seriesTick(&n->series, 1.25f);
    CHECK(fabsf(roundEndView(gs).t - 1.25f) < 1e-4f);
    // the next round starts after the beat, chip and exit (SERIES_SCORE_HOLD)
    CHECK(ROUND_END_EXIT_AT + 0.25f <= SERIES_SCORE_HOLD);
    CHECK(seriesTick(&n->series, SERIES_SCORE_HOLD - 1.3f) == SERIES_STEP_NONE);
    CHECK(seriesTick(&n->series, 0.1f) == SERIES_STEP_NEXT_ROUND);
    seriesStartRound(&n->series, 2);
    CHECK(!roundEndView(gs).active);
    // the opponent takes the deciding round: the final card follows
    CHECK(seriesRoundOver(&n->series, 2, 1 - self));
    CHECK(seriesRoundOver(&n->series, 2, 1 - self) == false);
    seriesTick(&n->series, 0.01f);
    seriesStartRound(&n->series, 3);
    CHECK(seriesRoundOver(&n->series, 3, 1 - self));
    v = roundEndView(gs);
    CHECK(v.active && v.winner == 1 && v.final && n->series.phase == MATCH_SERIES_OVER);
    CHECK(roundEndChipRect(gs).width > 0);
    // a single online game is no series: no chip
    seriesBeginLocal(&n->series, 1);
    seriesStartRound(&n->series, 1);
    CHECK(seriesRoundOver(&n->series, 1, self));
    v = roundEndView(gs);
    CHECK(v.active && !v.series && v.final);
    freeGameState(gs);
}
void test_roundend_lines(void) {
    CHECK(strcmp(charArtLine(CHARACTER_LISA, true), "Textbook!") == 0);
    CHECK(strcmp(charArtLine(CHARACTER_LISA, false), "Not in the book\xE2\x80\xA6") == 0);
    CHECK(strcmp(charArtLine(CHARACTER_JIAWEI, true), "Breathe.") == 0);
    CHECK(strcmp(charArtLine(CHARACTER_JIAWEI, false), "\xE2\x80\xA6" "Again.") == 0);
    CHECK(strcmp(charArtLine(-5, true), "Yes!") == 0 && strcmp(charArtLine(-5, false), "Aww\xE2\x80\xA6") == 0);
    CharArtInfo info;
    CHECK(charArtParse("full=a.png\nfull_frame=10 20\nfull_cols=1\nline_win=Hi there\nline_ko=Oh no\n", &info));
    CHECK(strcmp(info.lineWin, "Hi there") == 0 && strcmp(info.lineKo, "Oh no") == 0);
}
