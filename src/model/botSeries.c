// W-370: vs-bot series (best of 3, 5 or 7). See model/botSeries.h.
#include "model/botSeries.h"
#include "model/tetorisuLogic.h"
#include "shared/definitions.h"
#include "net/series.h"
#include <math.h>
static const int FORMATS[] = { 1, 3, 5, SERIES_MAX_LOCAL_FORMAT };
#define FORMAT_COUNT ((int)(sizeof(FORMATS) / sizeof(FORMATS[0])))
static int formatIndex(int format) {
    for (int i = 0; i < FORMAT_COUNT; i++)
        if (FORMATS[i] == format) return i;
    return 0;
}
int botSeriesStep(int format, int dir) {
    int i = formatIndex(format) + (dir > 0 ? 1 : dir < 0 ? -1 : 0);
    if (i < 0) i = 0;
    if (i >= FORMAT_COUNT) i = FORMAT_COUNT - 1;
    return FORMATS[i];
}
const char *botSeriesFormatName(int format) {
    static const char *const names[] = { "Single game", "Best of 3", "Best of 5", "Best of 7" };
    return names[formatIndex(format)];
}
static GameState *sideState(GameState *gs, int side) {
    return side == BOT_SERIES_PLAYER ? gs : gs->botState;
}
static void restoreBase(GameState *gs) {
    BotSeriesState *b = &gs->botSeries;
    for (int side = 0; side < 2; side++) {
        GameState *g = sideState(gs, side);
        if (g == NULL) continue;
        g->damageMultiplier = b->baseDamage[side];
        g->defenceMultiplier = b->baseDefence[side];
    }
}
static void startCountdown(GameState *gs) {
    gs->countdown = 3.0f;
    gs->countdownStage = 0;
    if (gs->botState != NULL) {
        gs->botState->countdown = 3.0f;
        gs->botState->countdownStage = 0;
    }
}
void botSeriesBegin(GameState *gs, int format) {
    BotSeriesState *b = &gs->botSeries;
    b->lastForfeit = false;
    b->cheated = false;
    for (int side = 0; side < 2; side++) {
        GameState *g = sideState(gs, side);
        b->baseDamage[side] = g != NULL ? g->damageMultiplier : 1.0f;
        b->baseDefence[side] = g != NULL ? g->defenceMultiplier : 1.0f;
    }
    if (!seriesValidLocalFormat(format)) format = 1;
    seriesBeginLocal(&b->series, (uint8_t)format);
    // a Single game stays idle: nothing of the series shows or runs
    if (format > 1 && gs->botState != NULL) seriesStartRound(&b->series, 1);
}
void botSeriesCancel(GameState *gs) {
    seriesCancel(&gs->botSeries.series);
    gs->botSeries.lastForfeit = false;
    gs->botSeries.cheated = false;
}
bool botSeriesActive(const GameState *gs) {
    const Series *s = &gs->botSeries.series;
    return gs->botState != NULL && s->format > 1 && s->phase != MATCH_IDLE;
}
bool botSeriesBetweenRounds(const GameState *gs) {
    return botSeriesActive(gs) && gs->botSeries.series.phase == MATCH_ROUND_OVER;
}
bool botSeriesOver(const GameState *gs) {
    return botSeriesActive(gs) && gs->botSeries.series.phase == MATCH_SERIES_OVER;
}
void botSeriesTick(GameState *gs, float dt) {
    if (!botSeriesActive(gs)) return;
    BotSeriesState *b = &gs->botSeries;
    Series *s = &b->series;
    if (s->phase == MATCH_PLAYING) {
        if (!gs->dead && !gs->botState->dead) return;
        // a double KO goes to the bot: the player's top-out is checked first
        int winner = gs->dead ? BOT_SERIES_BOT : BOT_SERIES_PLAYER;
        b->lastForfeit = gs->dead && gs->forfeited;
        if (gs->cheats.used) b->cheated = true;
        seriesRoundOver(s, s->round, winner);
        return;
    }
    if (s->phase == MATCH_ROUND_OVER) {
        if (seriesTick(s, dt) == SERIES_STEP_NEXT_ROUND) botSeriesNextRound(gs);
        return;
    }
    s->phaseTime += dt;  // the final card stays until Rematch or Menu
}
// One round's reset for both sides, the way netApplyStart does it online.
static void freshRound(GameState *gs, bool carry) {
    GameState *bot = gs->botState;
    float charge[2] = { 0 }, cd[2][3] = { { 0 } };
    for (int side = 0; side < 2; side++) {
        GameState *g = sideState(gs, side);
        if (g == NULL) continue;
        charge[side] = g->abilityCharge;
        cd[side][0] = g->cooldownA;
        cd[side][1] = g->cooldownS;
        cd[side][2] = g->cooldownD;
    }
    resetGame(gs);  // also ends this game's cheats (and puts a /speed bot back)
    if (bot != NULL) resetGame(bot);
    restoreBase(gs);
    if (carry) {
        for (int side = 0; side < 2; side++) {
            GameState *g = sideState(gs, side);
            if (g == NULL) continue;
            g->abilityCharge = fminf(ABILITY_CHARGE_MAX, charge[side] * 0.9f);
            g->cooldownA = cd[side][0];
            g->cooldownS = cd[side][1];
            g->cooldownD = cd[side][2];
        }
    }
    startCountdown(gs);
}
void botSeriesNextRound(GameState *gs) {
    if (!botSeriesBetweenRounds(gs)) return;
    BotSeriesState *b = &gs->botSeries;
    if (gs->cheats.used) b->cheated = true;
    freshRound(gs, true);
    // the CHEATS tag (and the replay refusal) covers the whole series
    if (b->cheated) gs->cheats.used = true;
    seriesStartRound(&b->series, (uint8_t)(b->series.round + 1));
}
void botSeriesRematch(GameState *gs) {
    if (gs->botState == NULL) {
        resetGame(gs);
        startCountdown(gs);
        return;
    }
    freshRound(gs, false);
    BotSeriesState *b = &gs->botSeries;
    b->lastForfeit = false;
    b->cheated = false;
    if (b->series.format > 1) {
        seriesBeginLocal(&b->series, b->series.format);
        seriesStartRound(&b->series, 1);
    }
}
