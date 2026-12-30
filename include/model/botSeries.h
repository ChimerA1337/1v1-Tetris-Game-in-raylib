#ifndef MODEL_BOT_SERIES_H
#define MODEL_BOT_SERIES_H
#include <stdbool.h>
#include "model/gameState.h"
// W-370: best-of-3/5/7 against the bot, on the online series machine
// (net/series.c). Single (format 1) is no series at all: the match plays as
// one game, exactly as before. Between rounds both boards restart the way an
// online round does (netApplyStart): fresh boards and stats, the countdown,
// round-start effects (Forget the Theory, Undo charges), ability charge
// carried at x0.9 and cooldowns as they are.
#define BOT_SERIES_PLAYER 0
#define BOT_SERIES_BOT 1
// The Bot screen's stepper: Single -> Bo3 -> Bo5 -> Bo7, clamped at both ends.
int botSeriesStep(int format, int dir);
// "Single game", "Best of 3", ...
const char *botSeriesFormatName(int format);
// A new series in `format` (anything invalid plays Single), round 1 live.
// Records both sides' base multipliers. startVsAiGame calls it.
void botSeriesBegin(GameState *gs, int format);
// Back to no series (leaving the match: stopVsAiGame).
void botSeriesCancel(GameState *gs);
// A Bo3/5/7 series is running: rounds, score card, record.
bool botSeriesActive(const GameState *gs);
// A round is decided and the next one is on its way (score card up).
bool botSeriesBetweenRounds(const GameState *gs);
// The series is decided: final card with Rematch / Menu.
bool botSeriesOver(const GameState *gs);
// Once a frame (dt 0 while paused): scores a KO once, then after the score
// hold starts the next round. Does nothing in a Single game.
void botSeriesTick(GameState *gs, float dt);
// The next round of the series (botSeriesTick calls it after the hold).
void botSeriesNextRound(GameState *gs);
// Rematch from the results card: the same settings, a fresh game (Single) or
// a fresh series from 0-0. Solo (no bot) restarts the player's game.
void botSeriesRematch(GameState *gs);
#endif
