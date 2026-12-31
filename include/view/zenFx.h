#ifndef ZENFX_H
#define ZENFX_H
// W-300 Jiawei's Zen, as the eye sees it (SPEC section 9): the world turns to
// washi paper for both sides, Jiawei's board is inked, cleared rows are thrown
// down onto the zen lines under a big "N LINES" counter, the effects step up
// at 8 lines, an incense-stick timer burns above the board, and the release
// bursts the board into tumbling fragments with the total.
//
// Side 0 is the local board (gameState->boards->leftBoard); side 1 is the bot's
// board (vs bot) or the online opponent's (rightBoard, from its state packets).
#include "raylib.h"
#include <stdbool.h>
typedef struct GameState GameState;
typedef struct Board Board;
typedef struct Settings Settings;
#define ZENFX_SIDES 2
// Per frame, after the model ticked: follows both sides' Zen.
void zenFxFrame(GameState *gameState, float dt);
// Advances the animations by dt even while particles are frozen (screenshot posing).
void zenFxAdvance(GameState *gameState, float dt);
// Behind the boards, over the festival background: the paper world, its ink
// blots and the dark tags that keep the HUD readable on it.
void zenFxDrawBackdrop(GameState *gameState);
// Over the boards and pieces: the zen-line counter, thrown rows, the timer
// bars, the release's fragments and total.
void zenFxDrawOverlay(GameState *gameState);
// 0..1: how far the world has turned to paper (the most of both sides).
float zenFxPaper(void);
// 0..1: how inked a side's board is.
float zenFxInk(int side);
// Board drawing hooks (model/board.c, view/block.c). zenFxBeginBoard applies
// the activation pop to everything drawn until zenFxEndBoard and returns the
// board's ink (0 = untouched); wellOut / gridOut / frameOut get its colours.
float zenFxBeginBoard(const Board *board, Color *wellOut, Color *gridOut, Color *frameOut);
void zenFxEndBoard(void);
// The inked well's paper colour (drawn over the well, its character tint
// and watermark, at the board's ink).
Color zenFxWellPaper(void);
// W-312 ink: drawn right after the paper well, under the grid and the stack:
// the 静 seal's watermark once it has been stamped.
void zenFxDrawWellUnder(const Board *board, Rectangle well);
// W-430: the board's side's centre ultimate cut-in (duelFxDrawUltStage), drawn
// over the stack and under the active piece, inside the board's pop.
void zenFxDrawWellOver(const Board *board, Rectangle well);
// W-430: how much of the inked well's ultimate face shows now (it settles in
// as the centre cut-in leaves; 1 with none), and its eyes' glow into *glow.
float zenFxUltMark(const Board *board, float *glow);
// W-430: the 静 seal's square on a well. On a character's "painting" (its
// ultimate's face shows on the stage: the centre cut-in or the inked well's
// face) it is the painting's seal, on the stage's lower right; otherwise big
// in the middle, 40 % down (W-312). Always inside the well.
Rectangle zenSealRect(Rectangle well, bool painting);
// W-312 ink: the seal replaces the small "zen" action text on activation.
bool zenFxHidesActionText(const GameState *gameState);
// One cell: true when Zen drew it (inked board, a zen line, or the pop).
bool zenFxDrawCell(Rectangle r, Color color, bool garbage);
// The incense-stick timer above a board: its rect, and whether the layout
// registers it (false when it had to fall back inside the board's buffer row).
Rectangle zenTimerBarRect(float boardX, float boardY, int cols, float blockSize, bool *outside);
// Test and screenshot hook (web build): 1 start Zen (with charge), 2 release,
// 3 bank one more line, 4 a ragged stack, 5 bank lines up to the tier;
// +10 for the bot's board. 6 / 7: Zen style Classic / Ink (W-312); 8: 60 Hz.
void zenFxTestHook(GameState *gameState, int what);
// Tests: live fragment count, and the counter's shown value for a side.
int zenFxFragmentCount(void);
int zenFxShownLines(int side);
// Tests (W-311): each live fragment's drawn extent and its side; returns the count.
int zenFxFragmentBoxes(Rectangle *out, int *sideOut, int max);
// Tests (W-315): how many live fragments are Classic's cubes.
int zenFxFragmentBlocks(void);
// Tests: the oldest live fragment's age (none outlives FRAG_LIFE_MAX, 0.6 s).
float zenFxFragmentOldest(void);
// Tests (W-400): when the activation's 静 seal lands, in seconds after Zen
// began, and whether it has landed (Ink).
float zenFxSealLandsAt(int side);
bool zenFxSealed(int side);
void zenFxReset(void);
#endif
