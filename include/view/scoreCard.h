#ifndef VIEW_SCORE_CARD_H
#define VIEW_SCORE_CARD_H
#include "raylib.h"
#include <stdbool.h>
#include <stddef.h>
#include "model/gameState.h"
#include "net/network.h"
#include "net/series.h"
#include "shared/settings.h"
// The series score card (W-202): after every KO a big centred "1 – 0" with
// both names, the leader in gold, then the next round starts by itself.
#define SCORE_CARD_W 820.0f
#define SCORE_CARD_H 320.0f
// One series as the card sees it: online (the NetworkState) or vs bot (W-370).
typedef struct SeriesView {
    const Series *series;
    int selfSide;            // the left board's side in series->wins
    const char *selfName;
    const char *peerName;
    bool lastForfeit;        // the last round ended in a hold-R forfeit
    bool local;              // vs bot: the final card waits for Rematch / Menu
} SeriesView;
SeriesView seriesViewOnline(const NetworkState *network);
SeriesView seriesViewBot(const GameState *gameState);
Rectangle scoreCardRect(void);
// The card centred in a screen of sw x sh (scoreCardRect: the 1600x900 canvas).
Rectangle scoreCardRectIn(float sw, float sh);
bool scoreCardVisible(const GameState *gameState);
// "2 – 1", own wins first (the own board is on the left).
void scoreCardScore(const NetworkState *network, char *out, size_t outSize);
void seriesViewScore(const SeriesView *v, char *out, size_t outSize);
// "ROUND 2 · BEST OF 3" between rounds; "VICTORY" / "DEFEAT" once decided.
void scoreCardTitle(const NetworkState *network, char *out, size_t outSize);
void seriesViewTitle(const SeriesView *v, char *out, size_t outSize);
// "next round in 2" / "back to the lobby in 4", led by "opponent forfeited  ·  "
// or "you forfeited  ·  " when the round ended in a forfeit (W-260). Vs bot the
// final footer is the Rematch / Menu key hint instead of the lobby countdown.
const char *scoreCardForfeitNote(const NetworkState *network);
const char *seriesViewForfeitNote(const SeriesView *v);
void scoreCardFooter(const NetworkState *network, char *out, size_t outSize);
void seriesViewFooter(const SeriesView *v, char *out, size_t outSize);
// Gold for the side ahead, cream when level, dimmed for the side behind.
Color scoreCardDigitColor(const NetworkState *network, bool self);
Color seriesViewDigitColor(const SeriesView *v, bool self);
void drawSeriesScoreCard(GameState *gameState);
// The card for `v` in rect `r` on a screen of sw x sh.
void drawSeriesViewCard(const SeriesView *v, Rectangle r, float sw, float sh);
// W-391: the card growing from rect `from` (the round chip; zero: in place)
// to `r`, grow 0..1; the sky dims with it.
void drawSeriesViewCardGrow(const SeriesView *v, Rectangle from, Rectangle r, float sw, float sh, float grow);
// Small "1 - 0  Bo3" record at the top during a series.
void drawSeriesRecord(GameState *gameState);
// W-370: vs bot, right of the match timer at any resolution ("2 - 1  Bo5").
Rectangle botSeriesRecordRect(const Settings *settings);
void drawBotSeriesRecord(GameState *gameState);
#endif
