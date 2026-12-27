#include "view/ui.h"
#include <stddef.h>
#include "view/theme.h"
#include "view/fonts.h"
#include "shared/characters.h"
float uiRoundness(Rectangle r, float radius) {
    float m = r.width < r.height ? r.width : r.height;
    if (m <= 0.0f) return 0.0f;
    float k = 2.0f * radius / m;
    return k > 1.0f ? 1.0f : (k < 0.0f ? 0.0f : k);
}
Rectangle uiInset(Rectangle r, float dx, float dy) {
    return (Rectangle){ r.x + dx, r.y + dy, r.width - 2.0f * dx, r.height - 2.0f * dy };
}
void uiPanel(Rectangle r, float radius, Color fill, Color line, float lineThick) {
    float k = uiRoundness(r, radius);
    if (fill.a > 0) DrawRectangleRounded(r, k, 8, fill);
    if (lineThick > 0.0f && line.a > 0) DrawRectangleRoundedLinesEx(r, k, 8, lineThick, line);
}
Color uiCharacterColor(int characterId, Color neutral) {
    if (characterId == CHARACTER_JIAWEI) return THEME_JADE;
    if (characterId == CHARACTER_LISA) return THEME_PLUM;
    if (characterId == CHARACTER_BLANK) return THEME_MUTED;  // slate: no colour of its own
    return neutral;
}
// W-153: disabled is a desaturated slate fill with muted cream text — never a
// muddy gold. Gold is reserved for enabled primary actions.
void uiDisabledButtonColors(Color *fill, Color *line, Color *text) {
    *fill = ColorAlpha(ColorLerp(THEME_PANEL, THEME_GARBAGE, 0.45f), 0.92f);
    *line = THEME_PANEL_LINE;
    *text = ColorAlpha(THEME_CREAM, 0.40f);
}
void uiButton(Rectangle r, const char *text, float fontSize, float padX, UiButtonStyle style,
              float hot, bool pressed, bool selected, bool enabled) {
    if (!IsWindowReady()) return;
    if (hot < 0.0f) hot = 0.0f;
    if (hot > 1.0f) hot = 1.0f;
    float radius = r.height >= 56.0f ? 12.0f : 8.0f;
    float k = uiRoundness(r, radius);
    if (!enabled) {
        Color fill, line, text_;
        uiDisabledButtonColors(&fill, &line, &text_);
        if (fill.a > 0) DrawRectangleRounded(r, k, 8, fill);
        if (line.a > 0) DrawRectangleRoundedLinesEx(r, k, 8, 1.5f, line);
        if (text != NULL) {
            float y = uiCenteredY(FACE_UI_BOLD, r, fontSize);
            uiDrawText(FACE_UI_BOLD, text, (Vector2){ r.x + padX, y }, fontSize, text_);
        }
        return;
    }
    if (pressed) r.y += 1.0f;
    Color fill, line, text_;
    float lineT = 1.5f;
    switch (style) {
        case UI_BTN_PRIMARY:
            fill = themeLighten(THEME_GOLD, 0.18f * hot);
            if (pressed) fill = themeScale(THEME_GOLD, 0.85f);
            line = ColorAlpha(THEME_CREAM, 0.55f * hot);
            text_ = THEME_INK;
            break;
        case UI_BTN_DANGER:
            fill = ColorAlpha(THEME_VERMILION, 0.18f + 0.16f * hot);
            line = THEME_VERMILION;
            text_ = themeLighten(THEME_VERMILION, 0.35f);
            break;
        case UI_BTN_GHOST:
            fill = ColorAlpha(THEME_PANEL, 0.70f * hot);
            line = ColorAlpha(THEME_GOLD, hot);
            text_ = ColorLerp(THEME_CREAM_DIM, THEME_CREAM, hot);
            break;
        default:
            fill = ColorLerp(ColorAlpha(THEME_PANEL, 0.92f), ColorAlpha(themeLighten(THEME_PANEL, 0.10f), 0.96f), hot);
            if (pressed) fill = ColorAlpha(themeScale(THEME_PANEL, 0.8f), 0.96f);
            line = selected ? ColorAlpha(THEME_CREAM, 0.75f) : THEME_PANEL_LINE;
            if (selected) fill = ColorLerp(fill, ColorAlpha(THEME_PANEL_LINE, 0.96f), 0.8f);
            text_ = THEME_CREAM;
            break;
    }
    if (fill.a > 0) DrawRectangleRounded(r, k, 8, fill);
    if (style == UI_BTN_GHOST) {
        if (hot > 0.01f) DrawRectangleRoundedLinesEx(r, k, 8, 1.0f, ColorAlpha(THEME_GOLD, 0.6f * hot));
    } else {
        if (line.a > 0) DrawRectangleRoundedLinesEx(r, k, 8, lineT, line);
        if (style != UI_BTN_PRIMARY && hot > 0.01f) {
            // focus/hover: a gold line round the button and a gold bar on its leading edge
            DrawRectangleRoundedLinesEx(r, k, 8, 2.0f, ColorAlpha(THEME_GOLD, hot));
            float barH = r.height * 0.5f;
            DrawRectangleRounded((Rectangle){ r.x + 6.0f, r.y + (r.height - barH) / 2.0f, 3.0f, barH }, 1.0f, 4,
                                 ColorAlpha(THEME_GOLD, hot));
        }
    }
    if (text == NULL) return;
    float slide = style == UI_BTN_PRIMARY ? 0.0f : 6.0f * hot;
    float y = uiCenteredY(FACE_UI_BOLD, r, fontSize);
    uiDrawText(FACE_UI_BOLD, text, (Vector2){ r.x + padX + slide, y }, fontSize, text_);
}
