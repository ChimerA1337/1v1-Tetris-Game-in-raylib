#ifndef UI_H
#define UI_H
#include "raylib.h"
#include <stdbool.h>
// Shared chrome primitives: one rounded panel used for every box on screen.
float uiRoundness(Rectangle r, float radius);
Rectangle uiInset(Rectangle r, float dx, float dy);
void uiPanel(Rectangle r, float radius, Color fill, Color line, float lineThick);
// The one button component. `hot` is hover/keyboard focus (0..1, eased);
// focus and hover both draw the gold line. Red (DANGER) only means danger.
// `enabled == false` draws the disabled look (desaturated slate, muted text).
typedef enum UiButtonStyle { UI_BTN_DEFAULT, UI_BTN_PRIMARY, UI_BTN_DANGER, UI_BTN_GHOST } UiButtonStyle;
void uiButton(Rectangle r, const char *text, float fontSize, float padX, UiButtonStyle style,
              float hot, bool pressed, bool selected, bool enabled);
// W-153: the disabled button look, as pure colours (testable headless).
void uiDisabledButtonColors(Color *fill, Color *line, Color *text);
// Identity colour: Jiawei jade, Lisa T-piece purple, `neutral` for no character.
Color uiCharacterColor(int characterId, Color neutral);
#endif
