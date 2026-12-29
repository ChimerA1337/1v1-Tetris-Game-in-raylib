#ifndef VIEW_SCORE_CARD_H
#define VIEW_SCORE_CARD_H
#include "raylib.h"
#include <stdbool.h>
#include <stddef.h>
#include "model/gameState.h"
#include "net/network.h"
// The series score card (W-202): after every KO a big centred "1 – 0" with
// both names, the leader in gold, then the next round starts by itself.
#define SCORE_CARD_W 820.0f
#define SCORE_CARD_H 320.0f
Rectangle scoreCardRect(void);
bool scoreCardVisible(const GameState *gameState);
// "2 – 1", own wins first (the own board is on the left).
void scoreCardScore(const NetworkState *network, char *out, size_t outSize);
// "ROUND 2 · BEST OF 3" between rounds; "VICTORY" / "DEFEAT" once decided.
void scoreCardTitle(const NetworkState *network, char *out, size_t outSize);
// "next round in 2" / "back to the lobby in 4", led by "opponent forfeited  ·  "
// or "you forfeited  ·  " when the round ended in a forfeit (W-260).
const char *scoreCardForfeitNote(const NetworkState *network);
void scoreCardFooter(const NetworkState *network, char *out, size_t outSize);
// Gold for the side ahead, cream when level, dimmed for the side behind.
Color scoreCardDigitColor(const NetworkState *network, bool self);
void drawSeriesScoreCard(GameState *gameState);
// Small "1 - 0  Bo3" record at the top during a series.
void drawSeriesRecord(GameState *gameState);
#endif
