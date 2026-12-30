#ifndef VIEW_ROUND_END_H
#define VIEW_ROUND_END_H
#include "raylib.h"
#include <stdbool.h>
#include "model/gameState.h"
#include "model/board.h"
#include "net/series.h"
// W-391: the round end, "The last firework" (design-refs/ROUND_END_SPEC.md),
// vs bot and online after every round: a single game, each round of a
// series, and the round that decides it (then the VICTORY / DEFEAT card).
//   - Nothing dims until the final card: no grey-out, no ring seals.
//   - The loser's stack winds up, flies up as a firework shell and bursts
//     over its own board into paper squares and confetti; the KO pose tumbles
//     into the empty well and a hanko stamp lands under it.
//   - The winner's field is swept clean by a gold band; the win pose rises
//     (mirrored on the right board), a tenugui banner drops in on cords.
//   - Speech bubbles from art.txt (line_win / line_ko), sounds, fireworks.
//   - Between series rounds a small round chip sits between the boards; the
//     next round starts at SERIES_SCORE_HOLD (3.2 s).
// Purely visual: it draws the boards' cells from a copy taken at the KO frame
// and never touches the model (resetGame clears it for the next round). Every
// motion is a function of the beat clock, so pause holds it and a resize
// recomputes it. Side 0 is the left (own) board, side 1 the bot or opponent.
#define ROUND_END_SIDES 2
// Timeline, seconds from the round's decision (the spec's §1).
#define ROUND_END_TIP_END 0.18f       // the loser's stack winds up
#define ROUND_END_LAUNCH_END 0.62f    // ... flies to the burst point
#define ROUND_END_BURST_AT 0.62f
#define ROUND_END_BURST_AT_PLAIN 0.48f  // Particles off: a fade-up launch, the burst sooner
#define ROUND_END_BURST_SFX_LEAD 0.27f  // roundend_burst's boom lands this far into the file
#define ROUND_END_SWEEP_AT 0.56f      // the winner's field is swept
#define ROUND_END_SWEEP_LEN 0.32f
#define ROUND_END_KO_AT 0.70f         // the KO pose falls in ...
#define ROUND_END_KO_LAND 0.96f       // ... lands, rebounds until 1.14
#define ROUND_END_WIN_AT 0.82f        // the win pose rises ...
#define ROUND_END_WIN_LAND 1.06f
#define ROUND_END_STAMP_AT 0.98f
#define ROUND_END_KO_BUBBLE_AT 1.00f
#define ROUND_END_BANNER_AT 1.06f
#define ROUND_END_WIN_BUBBLE_AT 1.18f
#define ROUND_END_CHIP_AT 1.15f       // series: the round chip slides in
#define ROUND_END_CARD_AT 1.60f       // a single game: the results card slides up
#define ROUND_END_FINAL_CARD_AT 2.40f // a series' last round: the chip grows into VICTORY / DEFEAT
#define ROUND_END_EXIT_AT 2.95f       // series: everything fades out by SERIES_SCORE_HOLD
#define ROUND_END_RAIN_END 8.0f       // the confetti rain stops (single / final)
_Static_assert(ROUND_END_EXIT_AT + 0.25f <= SERIES_SCORE_HOLD + 1e-4f, "the exit fade ends with the hold");
_Static_assert(ROUND_END_FINAL_CARD_AT < SERIES_FINAL_HOLD - 2.0f, "the final card still shows for a while online");
typedef struct RoundEndView {
    bool active;
    int winner;     // side 0 or 1
    float t;        // seconds since the decision (vs bot it stops while paused)
    bool final;     // the match is over: a card follows
    bool series;    // a series round (the chip; the next round follows unless final)
    bool doubleKo;  // vs bot both topped out: the bot takes it (its stack goes up too)
    bool forfeit;   // the loser held R
} RoundEndView;
// Vs bot from the KO (GameState.resultsAge), online from the host's decision
// (the series phase clock: both clients run the existing series timing).
RoundEndView roundEndView(const GameState *gs);
// When the card that follows the beat shows: the single game's results card
// at ROUND_END_CARD_AT, a series' final card at ROUND_END_FINAL_CARD_AT, and
// solo's results card as before (RESULTS_DELAY).
float roundEndCardDelay(const GameState *gs);
// Where everything rests on one side's board, at full size (no entrance,
// no exit). Each rect is the drawn bounds including the idle motion.
typedef struct RoundEndLayout {
    bool valid;
    float B;              // BlockSize
    Rectangle board;      // the whole board, buffer rows included
    Rectangle well;       // the visible field
    Vector2 burst;        // P: the shell bursts here
    float columnL, columnR;   // burst particles die outside [columnL, columnR]
    Rectangle koPose, winPose;   // the art figures (characters with art)
    Rectangle koMedal, winMedal; // the medallions (characters without)
    Rectangle stamp;      // the KO hanko (rotation and ink dots included)
    Rectangle banner;     // the WIN tenugui (its sway included)
    Rectangle koBubble, winBubble;
} RoundEndLayout;
bool roundEndLayout(const GameState *gs, int side, int character, RoundEndLayout *out);
// The round chip between the boards (series, between rounds and before the
// final card); zero when the screen has no room for it.
Rectangle roundEndChipRect(const GameState *gs);
// --- runtime ----------------------------------------------------------------
// Per frame, before drawing: starts a beat (copies both boards, ends the cut-in
// bands) and plays its sounds, shakes and fireworks as the clock passes them.
void roundEndFrame(const GameState *gs);
// drawBoardFramed leaves this board's cells to the beat.
bool roundEndHidesCells(const Board *b);
// The active piece, its ghost and outline are gone during the beat.
bool roundEndHidesPiece(int side);
// Layer 4: the winner's sweep and its cells, the loser's stack winding up.
void roundEndDrawField(const GameState *gs);
// Layers 5-8: poses, stamp, banner, bubbles, the shell, burst and confetti.
void roundEndDraw(const GameState *gs);
// Layer 9: the round chip (series).
void roundEndDrawChip(const GameState *gs);
// Single game: the stamp pressed on the results card (draw after the card).
void roundEndDrawOverCard(const GameState *gs);
// Solo (no opponent): the KO hanko on the board, in place of the old seal.
void roundEndDrawStampIn(Rectangle box, float rotation, float alpha);
// The final card grows out of the chip: 0..1 at beat time t (the series' card
// draws itself through it).
float roundEndFinalCardGrow(float t);
void roundEndUnload(void);
#endif
