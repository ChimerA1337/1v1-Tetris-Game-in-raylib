#ifndef VIEW_METERS_H
#define VIEW_METERS_H
#include "raylib.h"
#include <stdbool.h>
#include "model/gameState.h"
#include "shared/settings.h"
// W-272: the lantern meters beside each board (they replace the two thin bars
// that sat above it) and the attack comets.
//   [stamina candle][gap][garbage lantern][gap][board]
// Both span the visible field (the buffer rows excluded). The garbage lantern
// stacks one paper segment per incoming line from the bottom and wears the
// garbage timer: warm gold when it has just arrived, vermilion as it nears,
// pulsing in the final second; a fuse dial above it shows the count and the
// timer as a ring.
#define GARBAGE_METER_W 14.0f
#define STAMINA_METER_W 8.0f
#define METER_BOARD_GAP 8.0f
#define METER_GAP 5.0f
#define METER_DIAL_R 11.0f
// W-360: the incense fuse stands left of the stamina candle, clear of its rim.
//   [fuse stick][gap][stamina candle][gap][garbage lantern][gap][board]
#define FUSE_STICK_W 6.0f
#define FUSE_STICK_GAP 5.0f
// Everything the meters take left of the board, dial, rims and the fuse included.
#define METER_COLUMN_W (METER_BOARD_GAP + GARBAGE_METER_W + METER_GAP + STAMINA_METER_W + FUSE_STICK_GAP + FUSE_STICK_W + 3.0f)
Rectangle garbageMeterRect(float boardX, float boardY, int rows, const Settings *s);
Rectangle staminaMeterRect(float boardX, float boardY, int rows, const Settings *s);
Vector2 garbageDialCenter(Rectangle meter);
// W-360: the incense stick's column (the visible field's height). The stick
// stands on its foot at the bottom, burns down from the top, and its smoke
// rises in the part it has burnt, so nothing it draws leaves this rect except
// the ember's soft halo.
Rectangle fuseStickRect(float boardX, float boardY, int rows, const Settings *s);
// frac: fuse left 1..0 (< 0: no fuse, nothing drawn); t: seconds, for the
// smoke; flare: 1..0 just after a fuse lock.
void drawFuseStick(Rectangle r, float frac, float t, float flare);
// Where an attack lands on the receiver's lantern: the top of its lit stack.
Vector2 garbageMeterImpact(Rectangle meter, int incoming, float blockSize);
// Colour of the lit segments for a timer fraction (0 just arrived .. 1 lands).
Color garbageMeterColor(float timerFrac, bool finalSecond);
void drawGarbageLantern(Rectangle meter, int incoming, float timerFrac, bool finalSecond, float blockSize, bool known);
void drawStaminaCandle(Rectangle meter, float frac);
// The local board's meters (leftBoard of gs), and the online opponent's (the
// right board, from the state the peer sends).
void drawBoardMeters(GameState *gs);
void drawRemoteMeters(GameState *gs);
// Comets: an arc from the sender's board to the receiver's lantern.
void spawnComet(Vector2 from, Vector2 to, int lines, Color color, bool trail);
void updateComets(float dt);
void drawComets(void);
int activeCometCount(void);
void clearComets(void);
// The sender end of a comet: the middle of a board's field.
Vector2 boardCometOrigin(float boardX, float boardY, int cols, int rows, float blockSize);
// The comet for `lines` sent from one board to the other side's lantern, in the
// sender's colour, landing on top of the receiver's `toIncoming` lines.
void spawnAttackComet(const Board *from, const Board *to, int toIncoming, int lines, int characterId,
                      const Settings *s);
#endif
