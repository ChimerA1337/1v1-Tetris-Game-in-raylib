#ifndef STATS_H
#define STATS_H
#include "model/gameState.h"
#include "raylib.h"
#include <stdbool.h>
void drawStatsPanel(GameState *gameState, float boardStartX, const char *header, bool showValues);
// W-149: the in-match panel shows only PPS, SENT and COMBO, 20 px from the board.
// W-272: room for the lantern meters between the stats and the board
#define STATS_PANEL_GAP 54.0f
#define STATS_PANEL_W 180.0f
int statsPanelFieldCount(void);
const char *statsPanelFieldLabel(int i);
Rectangle statsPanelRect(float boardStartX, const Settings *s);
void drawAbilityBar(GameState *gameState);
// W-460: an ability box's corner label is the bound key's name (Ability1..3
// through keyDisplayName; "A" / "S" / "D" when settings is NULL), drawn at the
// largest size up to TYPE_CAPTION that fits maxW, never under ABILITY_KEY_MIN_SIZE.
#define ABILITY_KEY_MIN_SIZE 9.0f
const char *abilityKeyLabel(const Settings *settings, int slot);
float abilityKeyLabelSize(const char *label, float maxW);
// Where the label sits in an ability box (caps top, width, cap height) and at
// what size. `inset` is a letter's corner offset (ABILITY_KEY_INSET_BAR in the
// match, ABILITY_KEY_INSET_CARD on the character cards); rightLimit > 0 ends
// the label 3 px before that x offset (Jiawei's undo count). A name wider than
// a letter sits higher, small enough to stay clear of the icon's top.
#define ABILITY_KEY_INSET_BAR ((Vector2){ 8, 7 })
#define ABILITY_KEY_INSET_CARD ((Vector2){ 5, 4 })
Rectangle abilityKeyLabelRect(Rectangle box, const char *label, Vector2 inset, float rightLimit, float *size);
// W-350: where Jiawei's undo count and its UNDO_CHARGES pips sit in the A box,
// and the A icon's extent (the counter keeps clear of it).
void undoCounterLayout(Rectangle box, int charges, Rectangle *label, Rectangle pips[UNDO_CHARGES]);
Rectangle abilityIconBounds(Rectangle box);
void drawAbilityIcon(int characterId, int slot, Vector2 c, float rad);
void drawUndoFx(GameState *gameState);
void drawClearFx(GameState *gameState);
void drawLockFx(GameState *gameState);
void drawZenFlash(GameState *gameState);
void drawTheoryFx(GameState *gameState);
void drawGameTimer(GameState *gameState);
void drawCountdown(GameState *gameState);
void tickerPush(GameState *gameState, uint8_t event, const char *text);
void drawCombatTicker(GameState *gameState);
Rectangle combatTickerRect(void);
Rectangle duelRecordRect(void);
void drawGarbageWarning(GameState *gameState);
// W-156: the wash over the rows where incoming garbage will land is a danger
// signal, so it stays but subtle (was alpha 26, read as #241321 behind the cells).
#define GARBAGE_WASH_ALPHA 10
// HUD rects on the current screen that the festival lanterns must not touch.
int lanternKeepOut(GameState *gs, Rectangle *out, int max);
// Stamina fill: a lifted frame blue (not a piece or identity colour).
#define HUD_STAMINA_COLOR (Color){ 0x8F, 0xA6, 0xF0, 0xFF }
void drawHudBar(Rectangle r, float frac, Color fill);
// W-260: the hold-to-restart / forfeit pill, over the top (buffer rows) of the
// player's own board while the key is held; nothing is drawn otherwise.
Rectangle holdActionBarRect(const GameState *gameState);
void drawHoldActionBar(GameState *gameState);
// W-271: the clear callout beside the board (under the stats column).
Color calloutColor(int kind);
float calloutLifetime(int tier);
Rectangle calloutRect(float boardStartX, const Settings *s);
void drawClearCallout(GameState *gameState, float boardStartX);
void drawCheatsTag(float x, float y, float alpha);
#endif
