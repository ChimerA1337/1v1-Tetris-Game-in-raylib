#include "net/series.h"
#include <string.h>
void seriesInit(Series *s) {
    memset(s, 0, sizeof(*s));
    s->format = 1;
    s->phase = MATCH_IDLE;
    s->lastWinner = -1;
}
bool seriesValidFormat(int format) {
    return format == 1 || format == 3 || format == 5;
}
bool seriesValidLocalFormat(int format) {
    return seriesValidFormat(format) || format == SERIES_MAX_LOCAL_FORMAT;
}
void seriesBeginLocal(Series *s, uint8_t format) {
    seriesBegin(s, format);
    if (format == SERIES_MAX_LOCAL_FORMAT) s->format = format;
}
int seriesWinsNeeded(int format) {
    return format / 2 + 1;
}
void seriesBegin(Series *s, uint8_t format) {
    if (seriesValidFormat(format)) s->format = format;
    s->wins[0] = s->wins[1] = 0;
    s->round = 0;
    s->phase = MATCH_IDLE;
    s->phaseTime = 0.0f;
    s->lastWinner = -1;
}
void seriesStartRound(Series *s, uint8_t round) {
    s->round = round;
    s->phase = MATCH_PLAYING;
    s->phaseTime = 0.0f;
}
bool seriesDecided(const Series *s) {
    int need = seriesWinsNeeded(s->format);
    return s->wins[0] >= need || s->wins[1] >= need;
}
int seriesLeader(const Series *s) {
    if (s->wins[0] == s->wins[1]) return -1;
    return s->wins[0] > s->wins[1] ? SERIES_SIDE_HOST : SERIES_SIDE_CLIENT;
}
static void enterResult(Series *s, int winnerSide) {
    s->lastWinner = (int8_t)winnerSide;
    s->phase = seriesDecided(s) ? MATCH_SERIES_OVER : MATCH_ROUND_OVER;
    s->phaseTime = 0.0f;
}
bool seriesRoundOver(Series *s, uint8_t round, int winnerSide) {
    if (s->phase != MATCH_PLAYING || round != s->round) return false;
    if (winnerSide != SERIES_SIDE_HOST && winnerSide != SERIES_SIDE_CLIENT) return false;
    s->wins[winnerSide]++;
    enterResult(s, winnerSide);
    return true;
}
bool seriesApplyResult(Series *s, uint8_t round, int winnerSide, uint8_t hostWins, uint8_t clientWins,
                       uint8_t format) {
    if (round != s->round || (s->phase != MATCH_PLAYING && s->phase != MATCH_ROUND_OVER)) return false;
    if (winnerSide != SERIES_SIDE_HOST && winnerSide != SERIES_SIDE_CLIENT) return false;
    if (seriesValidFormat(format)) s->format = format;
    int need = seriesWinsNeeded(s->format);
    s->wins[0] = hostWins > need ? (uint8_t)need : hostWins;
    s->wins[1] = clientWins > need ? (uint8_t)need : clientWins;
    enterResult(s, winnerSide);
    return true;
}
SeriesStep seriesTick(Series *s, float dt) {
    if (s->phase == MATCH_IDLE) return SERIES_STEP_NONE;
    s->phaseTime += dt;
    if (s->phase == MATCH_ROUND_OVER && s->phaseTime >= SERIES_SCORE_HOLD) return SERIES_STEP_NEXT_ROUND;
    if (s->phase == MATCH_SERIES_OVER && s->phaseTime >= SERIES_FINAL_HOLD) {
        s->phase = MATCH_IDLE;
        s->phaseTime = 0.0f;
        return SERIES_STEP_TO_LOBBY;
    }
    return SERIES_STEP_NONE;
}
void seriesCancel(Series *s) {
    s->wins[0] = s->wins[1] = 0;
    s->round = 0;
    s->phase = MATCH_IDLE;
    s->phaseTime = 0.0f;
    s->lastWinner = -1;
}
bool seriesFormatLocked(const Series *s) {
    return s->phase != MATCH_IDLE;
}
bool seriesLocalFormat(Series *s, uint8_t format) {
    if (seriesFormatLocked(s) || !seriesValidFormat(format)) return false;
    s->format = format;
    s->formatClock++;
    return true;
}
bool seriesRemoteFormat(Series *s, uint8_t format, uint16_t clock, bool fromHost) {
    if (seriesFormatLocked(s) || !seriesValidFormat(format)) return false;
    if (clock < s->formatClock || (clock == s->formatClock && !fromHost)) return false;
    s->format = format;
    s->formatClock = clock;
    return true;
}
