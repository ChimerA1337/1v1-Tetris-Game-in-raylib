#ifndef CHAR_SELECT_H
#define CHAR_SELECT_H
#include "raylib.h"
#include "shared/characters.h"
#include "shared/settings.h"
#include <stdbool.h>
// Character select duel cards: one large card per character, side by side.
#define CHAR_CARD_W 560.0f
#define CHAR_CARD_H 570.0f
#define CHAR_CARD_GAP 64.0f
#define CHAR_CARD_GAP_TIGHT 40.0f  // three cards: 480 px wide each
#define CHAR_CARD_Y 132.0f
#define CHAR_CARD_LIFT 10.0f
#define CHAR_CARD_PAD 28.0f
#define CHAR_TITLE_Y 86.0f
#define CHAR_HINT_Y 836.0f
// Resting rect of card `index` of `count` (the selected card is drawn lifted).
Rectangle charCardRect(int index, int count);
// Crest glyph: 静 for Jiawei, 兆 for Lisa, none for Blank (drawn as an empty ring),
// otherwise the name's first letter.
const char *charCardCrest(const CharacterDef *c, char *buf, int bufSize);
// Draws one card. lift is 0..1 (eased), hovered adds a soft outline.
// W-460: the ability rows show the keys bound in settings (NULL: A / S / D).
void drawCharCard(const CharacterDef *c, Rectangle rest, float lift, bool selected, bool hovered,
                  Texture2D portrait, const Settings *settings);
// A character with art shows its full body on a card this wide; the box the
// figure stands in (feet on its bottom edge).
bool charCardHasArt(const CharacterDef *c, Rectangle rest);
Rectangle charCardFigureBox(Rectangle card);
// Lays the card out without drawing and returns how many text pieces overflow
// their slot (too wide or too many lines). Same code path as drawCharCard.
int charCardOverflow(const CharacterDef *c, Rectangle rest);
#endif
