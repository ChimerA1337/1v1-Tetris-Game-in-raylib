#include "view/charSelect.h"
#include "view/fonts.h"
#include "view/theme.h"
#include "view/ui.h"
#include "view/stats.h"
#include "view/charArt.h"
#include <ctype.h>
#include <stdio.h>
#include <string.h>
#define CARD_RADIUS 18.0f
#define CREST_R 40.0f
#define ICON_BOX 52.0f
#define ROW_Y 206.0f
#define ROW_PITCH 84.0f
#define PASSIVE_Y 474.0f
#define BODY_LH 26.0f
#define CAPTION_LH 20.0f
#define PASSIVE_LINES 4
Rectangle charCardRect(int index, int count) {
    if (count < 1) count = 1;
    // three or more cards use a tighter gap so each stays wide enough to read
    float gap = count >= 3 ? CHAR_CARD_GAP_TIGHT : CHAR_CARD_GAP;
    float w = CHAR_CARD_W;
    if (count * w + (count - 1) * gap > 1520.0f)
        w = (1520.0f - (count - 1) * gap) / count;
    float total = count * w + (count - 1) * gap;
    float x = (1600.0f - total) / 2.0f + index * (w + gap);
    return (Rectangle){ x, CHAR_CARD_Y, w, CHAR_CARD_H };
}
const char *charCardCrest(const CharacterDef *c, char *buf, int bufSize) {
    if (c->characterId == CHARACTER_JIAWEI) return "\u9759";
    if (c->characterId == CHARACTER_LISA) return "\u5146";
    if (c->characterId == CHARACTER_BLANK) return "";
    snprintf(buf, (size_t)bufSize, "%c", c->name[0] ? (char)toupper((unsigned char)c->name[0]) : '?');
    return buf;
}
void drawCharCrest(const CharacterDef *c, Vector2 cc, float radius, bool selected) {
    Color accent = uiCharacterColor(c->characterId, THEME_GOLD);
    if (selected) DrawCircleV(cc, radius + radius * 0.17f, ColorAlpha(accent, 0.18f));
    DrawCircleV(cc, radius, themeScale(accent, 0.42f));
    float ring = radius * 0.075f < 2.0f ? 2.0f : radius * 0.075f;
    DrawRing(cc, radius - ring, radius, 0, 360, 48, accent);
    if (c->characterId == CHARACTER_BLANK) {
        // the neutral crest: an empty ring, nothing written in it
        DrawRing(cc, radius * 0.36f, radius * 0.36f + radius * 0.1f, 0, 360, 48, THEME_CREAM);
        return;
    }
    char buf[8];
    const char *crest = charCardCrest(c, buf, sizeof(buf));
    uiDrawTextCentered(FACE_DISPLAY, crest, (Rectangle){ cc.x - radius, cc.y - radius, 2 * radius, 2 * radius },
                       radius, THEME_CREAM);
}
// W-290: a character with art (data/art/characters/<name>/) stands full-body on
// its card as the hero; the crest shrinks to a corner badge and the text keeps
// to the left part of the card, over a scrim.
#define ART_BADGE_R 22.0f
#define ART_FIGURE_H 420.0f
#define ART_TEXT_FRAC 0.60f   // text column above the passive: this much of the card width
bool charCardHasArt(const CharacterDef *c, Rectangle r) {
    return charArtHasSprites(c->characterId) && r.width >= 440.0f;
}
Rectangle charCardFigureBox(Rectangle r) {
    // stands on the passive section's top rule, beside the ability rows
    float bottom = r.y + PASSIVE_Y - 8.0f;
    float h = bottom - (r.y + CHAR_CARD_PAD);
    if (h > ART_FIGURE_H) h = ART_FIGURE_H;
    float w = r.width * 0.52f;
    return (Rectangle){ r.x + r.width - w - 6.0f, bottom - h, w, h };
}
// One pass over the card: draws when `draw`, and always counts overflowing text.
typedef struct CardPass {
    bool draw;
    int overflow;
} CardPass;
static void capFirst(char *s) {
    if (s[0] >= 'a' && s[0] <= 'z') s[0] = (char)(s[0] - 'a' + 'A');
}
static void cardLine(CardPass *k, FontFace face, const char *text, Vector2 pos, float size, float maxW, Color col) {
    if (uiTextWidth(face, text, size) > maxW + 0.5f) k->overflow++;
    if (k->draw) uiDrawText(face, text, pos, size, col);
}
// Wrapped block of at most maxLines; returns the number of lines drawn.
static int cardBlock(CardPass *k, FontFace face, const char *text, float x, float y, float size, float maxW,
                     int maxLines, float lineH, Color col) {
    UiLine lines[12];
    int n = uiWrapText(face, text, size, maxW, lines, 12);
    if (n > maxLines) k->overflow++;
    int shown = n < maxLines ? n : maxLines;
    if (shown > 12) shown = 12;
    for (int i = 0; i < shown; i++) {
        char buf[256];
        int len = lines[i].len < 255 ? lines[i].len : 255;
        memcpy(buf, text + lines[i].start, (size_t)len);
        buf[len] = '\0';
        cardLine(k, face, buf, (Vector2){ x, y + i * lineH }, size, maxW, col);
    }
    return shown;
}
static void layoutCard(CardPass *k, const CharacterDef *c, Rectangle r, bool selected, Texture2D portrait) {
    Color accent = uiCharacterColor(c->characterId, THEME_GOLD);
    bool art = charCardHasArt(c, r);
    float x0 = r.x + CHAR_CARD_PAD, w = r.width - 2 * CHAR_CARD_PAD;
    // the text column: the whole card, or its left part beside the figure
    float tcw = art ? r.width * ART_TEXT_FRAC - CHAR_CARD_PAD : w;
    if (art && k->draw) {
        Rectangle fig = charCardFigureBox(r);
        Rectangle clip = uiInset(r, 3, 3);
        BeginScissorMode((int)clip.x, (int)clip.y, (int)clip.width, (int)clip.height);
        charArtDrawFull(c->characterId, EXPR_NEUTRAL, fig, WHITE);
        EndScissorMode();
        // scrim: the card's own panel colour, opaque under the text, fading out
        // across the figure's near side
        Color sc = ColorLerp(THEME_PANEL, accent, 0.06f);
        float solid = r.width * (ART_TEXT_FRAC - 0.03f), fade = r.width * 0.16f;
        DrawRectangleGradientH((int)(r.x + 3 + solid), (int)(r.y + 3), (int)fade, (int)(r.height - 6),
                               ColorAlpha(sc, 0.86f), ColorAlpha(sc, 0.0f));
        DrawRectangleRounded((Rectangle){ r.x + 3, r.y + 3, solid + 1, r.height - 6 },
                             uiRoundness((Rectangle){ r.x + 3, r.y + 3, solid + 1, r.height - 6 }, 15.0f), 8,
                             ColorAlpha(sc, 0.86f));
    }
    // crest (a corner badge when the figure is the hero)
    float crestR = art ? ART_BADGE_R : CREST_R;
    // the badge sits beside the name, the full crest beside name and epithet
    Vector2 cc = { x0 + crestR, r.y + CHAR_CARD_PAD + (art ? 34.0f : crestR) };
    char crestBuf[8];
    const char *crest = charCardCrest(c, crestBuf, sizeof(crestBuf));
    float crestSize = art ? 22.0f : 40.0f;
    if (k->draw) {
        if (selected) DrawCircleV(cc, crestR + 7, ColorAlpha(accent, 0.18f));
        DrawCircleV(cc, crestR, themeScale(accent, 0.42f));
        DrawRing(cc, crestR - 3, crestR, 0, 360, 48, accent);
    }
    if (c->characterId == CHARACTER_BLANK) {
        // the neutral crest: an empty ring, nothing written in it
        if (k->draw) DrawRing(cc, crestR * 0.36f, crestR * 0.36f + 4.0f, 0, 360, 48, THEME_CREAM);
    } else if (portrait.id != 0) {
        if (k->draw) {
            float side = crestR * 1.4f;
            DrawTexturePro(portrait, (Rectangle){ 0, 0, (float)portrait.width, (float)portrait.height },
                           (Rectangle){ cc.x - side / 2, cc.y - side / 2, side, side }, (Vector2){ 0, 0 }, 0.0f, WHITE);
        }
    } else {
        if (uiTextWidth(FACE_DISPLAY, crest, crestSize) > crestR * 1.6f) k->overflow++;
        if (k->draw)
            uiDrawTextCentered(FACE_DISPLAY, crest, (Rectangle){ cc.x - crestR, cc.y - crestR, 2 * crestR, 2 * crestR },
                               crestSize, THEME_CREAM);
    }
    // name, epithet ("Jiawei, Archivist of Stillness - a battle-mage ...") and the rest of the lore
    float nx = x0 + 2 * crestR + (art ? 14 : 20), nw = tcw - (2 * crestR + (art ? 14 : 20));
    const char *lore = characterLore(c->characterId);
    char epithet[96] = "", rest[256] = "";
    if (lore != NULL) {
        const char *comma = strstr(lore, ", ");
        const char *dash = comma ? strstr(comma, " - ") : NULL;
        if (comma != NULL && dash != NULL) {
            snprintf(epithet, sizeof(epithet), "%.*s", (int)(dash - comma - 2), comma + 2);
            snprintf(rest, sizeof(rest), "%s", dash + 3);
        } else {
            snprintf(rest, sizeof(rest), "%s", lore);
        }
        capFirst(rest);
    }
    if (epithet[0] != '\0') {
        cardLine(k, FACE_DISPLAY, c->name, (Vector2){ nx, r.y + CHAR_CARD_PAD + 14 }, TYPE_HEADING, nw, THEME_CREAM);
        cardLine(k, FACE_UI_BOLD, epithet, (Vector2){ nx, r.y + CHAR_CARD_PAD + 56 }, TYPE_CAPTION, nw, accent);
    } else {
        Rectangle row = { nx, r.y + CHAR_CARD_PAD, nw, 2 * CREST_R };
        cardLine(k, FACE_DISPLAY, c->name, (Vector2){ nx, uiCenteredY(FACE_DISPLAY, row, TYPE_HEADING) },
                 TYPE_HEADING, nw, THEME_CREAM);
    }
    if (rest[0] != '\0')
        cardBlock(k, FACE_UI, rest, x0, r.y + CHAR_CARD_PAD + 2 * CREST_R + 18, TYPE_BODY, tcw, 2, BODY_LH, THEME_CREAM);
    if (k->draw) DrawRectangleRec((Rectangle){ x0, r.y + ROW_Y - 16, tcw, 1 }, THEME_PANEL_LINE);
    // A / S / D rows
    static const char *keys[3] = { "A", "S", "D" };
    for (int slot = 0; slot < 3; slot++) {
        char name[64], meta[64];
        const char *effect = NULL;
        if (!abilityDescParts(characterAbilityDesc(c->characterId, slot), name, sizeof(name), meta, sizeof(meta), &effect))
            continue;
        float rowY = r.y + ROW_Y + slot * ROW_PITCH;
        Rectangle box = { x0, rowY, ICON_BOX, ICON_BOX };
        if (k->draw) {
            uiPanel(box, 10, THEME_WELL_FADE, THEME_PANEL_LINE, 1.5f);
            uiDrawText(FACE_UI_BOLD, keys[slot], (Vector2){ box.x + 5, box.y + 4 }, TYPE_CAPTION, THEME_MUTED);
            drawAbilityIcon(c->characterId, slot, (Vector2){ box.x + ICON_BOX / 2, box.y + ICON_BOX / 2 + 4 },
                            ICON_BOX * 0.30f);
        }
        float tx = x0 + ICON_BOX + 16, tw = tcw - ICON_BOX - 16;
        // "free, 10s cooldown" -> "free · 10s cooldown"
        char shown[80];
        int o = 0;
        for (int i = 0; meta[i] != '\0' && o < (int)sizeof(shown) - 4; i++) {
            if (meta[i] == ',' && meta[i + 1] == ' ') {
                shown[o++] = ' ';
                shown[o++] = (char)0xC2;
                shown[o++] = (char)0xB7;
                continue;
            }
            shown[o++] = meta[i];
        }
        shown[o] = '\0';
        float metaW = uiTextWidth(FACE_UI_BOLD, shown, TYPE_CAPTION);
        bool passive = strcmp(meta, "passive") == 0;
        char eff[256];
        snprintf(eff, sizeof(eff), "%s", effect);
        capFirst(eff);
        if (art) {
            // name, then cost and cooldown under it, then the effect
            cardLine(k, FACE_UI_BOLD, name, (Vector2){ tx, rowY - 2 }, TYPE_BODY, tw, THEME_CREAM);
            cardLine(k, FACE_UI_BOLD, shown, (Vector2){ tx, rowY + 21 }, TYPE_CAPTION, tw, passive ? THEME_MUTED : THEME_GOLD);
            cardBlock(k, FACE_UI, eff, tx, rowY + 41, TYPE_CAPTION, tw, 2, CAPTION_LH - 2, THEME_CREAM_DIM);
            continue;
        }
        cardLine(k, FACE_UI_BOLD, name, (Vector2){ tx, rowY + 2 }, TYPE_BODY, tw - metaW - 12, THEME_CREAM);
        if (k->draw)
            uiDrawText(FACE_UI_BOLD, shown, (Vector2){ tx + tw - metaW, rowY + 5 }, TYPE_CAPTION,
                       passive ? THEME_MUTED : THEME_GOLD);
        cardBlock(k, FACE_UI, eff, tx, rowY + 30, TYPE_CAPTION, tw, 2, CAPTION_LH, THEME_CREAM_DIM);
    }
    // passive lines
    float py = r.y + PASSIVE_Y;
    char line[256];
    if (characterPassiveLine(c->characterId, 0, line, sizeof(line))) {
        cardLine(k, FACE_UI_BOLD, "PASSIVE", (Vector2){ x0, py }, TYPE_CAPTION, w, THEME_GOLD);
        py += 24;
        int used = 0;
        float lh = CAPTION_LH;
        for (int i = 0; characterPassiveLine(c->characterId, i, line, sizeof(line)); i++) {
            capFirst(line);
            int left = PASSIVE_LINES - used;
            if (left <= 0) { k->overflow++; break; }
            if (k->draw) uiDrawText(FACE_UI, "\u2022", (Vector2){ x0, py }, TYPE_CAPTION, accent);
            int n = cardBlock(k, FACE_UI, line, x0 + 14, py, TYPE_CAPTION, w - 14, left, lh, THEME_CREAM);
            used += n;
            py += n * lh + 4;
        }
    }
    if (py > r.y + r.height - 12) k->overflow++;
}
int charCardOverflow(const CharacterDef *c, Rectangle rest) {
    CardPass k = { false, 0 };
    layoutCard(&k, c, rest, true, (Texture2D){ 0 });
    return k.overflow;
}
void drawCharCard(const CharacterDef *c, Rectangle rest, float lift, bool selected, bool hovered, Texture2D portrait) {
    Color accent = uiCharacterColor(c->characterId, THEME_GOLD);
    Rectangle r = rest;
    r.y -= lift * CHAR_CARD_LIFT;
    if (lift > 0.0f) {
        // the selected card's colour floods its edge
        DrawRectangleRounded(uiInset(r, -10, -10), uiRoundness(uiInset(r, -10, -10), CARD_RADIUS + 10), 8,
                             ColorAlpha(accent, 0.07f * lift));
        DrawRectangleRounded(uiInset(r, -5, -5), uiRoundness(uiInset(r, -5, -5), CARD_RADIUS + 5), 8,
                             ColorAlpha(accent, 0.14f * lift));
    }
    Color fill = ColorLerp(THEME_PANEL, accent, 0.10f * lift);
    Color line = lift > 0.0f ? ColorLerp(THEME_PANEL_LINE, accent, lift) : (hovered ? THEME_MUTED : THEME_PANEL_LINE);
    uiPanel(r, CARD_RADIUS, fill, line, lift > 0.5f ? 3.0f : (hovered ? 2.0f : 1.5f));
    if (lift > 0.0f)
        DrawRectangleGradientV((int)(r.x + CARD_RADIUS), (int)(r.y + 3), (int)(r.width - 2 * CARD_RADIUS), 70,
                               ColorAlpha(accent, 0.16f * lift), ColorAlpha(accent, 0.0f));
    CardPass k = { true, 0 };
    layoutCard(&k, c, r, selected, portrait);
    if (lift < 1.0f)
        DrawRectangleRounded(r, uiRoundness(r, CARD_RADIUS), 8, ColorAlpha(THEME_SKY_LOW, 0.38f * (1.0f - lift)));
}
