#ifndef NET_SERIES_H
#define NET_SERIES_H
#include <stdbool.h>
#include <stdint.h>
// Online series state machine (W-201). Pure data: no raylib, no network.
// The host is authoritative: it decides every round and sends the result,
// the joiner applies it. Sides are fixed: 0 = host, 1 = joiner.
#define SERIES_SIDE_HOST 0
#define SERIES_SIDE_CLIENT 1
// Seconds from a round's decision to the next round (the W-391 round-end
// beat and its round chip; the host starts the next round, so both clients
// follow its clock), and before the final result returns both to the lobby.
#define SERIES_SCORE_HOLD 5.0f
#define SERIES_FINAL_HOLD 8.0f
typedef enum MatchPhase {
    MATCH_IDLE = 0,       // lobby / character select: no round running
    MATCH_PLAYING,        // a round is live (countdown included)
    MATCH_ROUND_OVER,     // KO: boards frozen, score card up, next round soon
    MATCH_SERIES_OVER     // the series is decided: final card, then the lobby
} MatchPhase;
typedef enum SeriesStep {
    SERIES_STEP_NONE = 0,
    SERIES_STEP_NEXT_ROUND,  // score hold elapsed: the host starts the next round
    SERIES_STEP_TO_LOBBY     // final hold elapsed: both go back to the lobby (fires once)
} SeriesStep;
typedef struct Series {
    uint8_t format;         // best of 1, 3 or 5 (vs bot also 7)
    uint16_t formatClock;   // last-click-wins version of `format` (W-204)
    uint8_t wins[2];        // rounds won, [host, joiner]
    uint8_t round;          // round in progress or just finished, 1-based; 0 before the first
    MatchPhase phase;
    float phaseTime;        // seconds spent in the current phase
    int8_t lastWinner;      // side that won the last round, -1 before any
} Series;
void seriesInit(Series *s);
bool seriesValidFormat(int format);
// W-370: vs bot also plays best of 7. Online stays 1/3/5 (seriesValidFormat):
// the wire format and the character-select buttons are unchanged.
#define SERIES_MAX_LOCAL_FORMAT 7
bool seriesValidLocalFormat(int format);
// seriesBegin for a local (vs bot) series: accepts 1, 3, 5 or 7.
void seriesBeginLocal(Series *s, uint8_t format);
int seriesWinsNeeded(int format);
// A fresh series in `format`: 0-0, round 0, idle until the first round starts.
void seriesBegin(Series *s, uint8_t format);
// Round `round` goes live.
void seriesStartRound(Series *s, uint8_t round);
// The host records the winner of `round`. Ignored (returns false) unless that
// round is the one being played, so a late or duplicate KO never counts twice.
bool seriesRoundOver(Series *s, uint8_t round, int winnerSide);
// The joiner applies the host's authoritative result for `round`.
bool seriesApplyResult(Series *s, uint8_t round, int winnerSide, uint8_t hostWins, uint8_t clientWins,
                       uint8_t format);
bool seriesDecided(const Series *s);
// Side with more wins, or -1 when level.
int seriesLeader(const Series *s);
// Advances the phase clock; see SeriesStep.
SeriesStep seriesTick(Series *s, float dt);
// Leaving cancels the series: back to idle, score cleared, the format kept.
void seriesCancel(Series *s);
// Format sync (W-204): either player may pick Bo1/Bo3/Bo5 until a round starts.
bool seriesFormatLocked(const Series *s);
// A local click: applies `format` and returns true when the change must be
// sent (with s->formatClock). Locked or invalid clicks change nothing.
bool seriesLocalFormat(Series *s, uint8_t format);
// The peer's pick. The higher clock wins; on equal clocks the host's pick wins,
// so two crossing clicks still settle on one format on both sides.
bool seriesRemoteFormat(Series *s, uint8_t format, uint16_t clock, bool fromHost);
#endif
