#include "view/ui.h"
#include "view/theme.h"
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
    return neutral;
}
