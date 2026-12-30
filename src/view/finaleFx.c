// W-361 festival finale presentation (see view/finaleFx.h).
#include "view/finaleFx.h"
#include "view/theme.h"
#include "view/ui.h"
#include "view/fonts.h"
#include "view/menu.h"
#include "view/meters.h"
#include "view/zenFx.h"
#include "model/finale.h"
#include "shared/settings.h"
#include "shared/definitions.h"
#include <math.h>
#include <stdio.h>
static float g_heat = 0.0f;
static float g_pulse = 0.0f;
static int g_seenSerial = -1;
const GameState *finaleShown(const GameState *gs) {
    if (gs == NULL || gs->menuState == NULL) return NULL;
    WhichMenu w = gs->menuState->whichMenu;
    if (w != gamingMenu && w != multiplayerMenu) return NULL;
    if (!gs->finale.enabled) return NULL;
    if (w == multiplayerMenu && !gs->finale.peerKnown) return NULL;
    return gs;
}
void finaleFxFrame(GameState *gs, float dt) {
    const GameState *f = finaleShown(gs);
    float target = f != NULL ? finaleHeat(f->finale.step) : 0.0f;
    // a new step eases in over ~1.5 s; a new round (or leaving) fades it out fast
    float rate = target > g_heat ? 0.8f : 3.0f;
    g_heat += (target - g_heat) * fminf(1.0f, dt * rate);
    if (fabsf(target - g_heat) < 1e-3f) g_heat = target;
    if (gs != NULL && gs->finale.announceSerial != g_seenSerial) {
        if (g_seenSerial >= 0 && f != NULL && f->finale.step > 0) g_pulse = 1.0f;
        g_seenSerial = gs->finale.announceSerial;
    }
    g_pulse -= dt / 1.1f;
    if (g_pulse < 0) g_pulse = 0;
}
float finaleFxHeat(void) { return g_heat; }
static void tintBoard(const Board *b, int bs) {
    if (b == NULL) return;
    float h = g_heat;
    int rows = b->yBlocks > BUFFER_ROWS ? b->yBlocks - BUFFER_ROWS : b->yBlocks;
    float top = (float)b->startY + (float)(b->yBlocks - rows) * bs;
    float fh = (float)rows * bs, fw = (float)b->xBlocks * bs;
    Rectangle area = { b->startX - METER_COLUMN_W, top, fw + METER_COLUMN_W, fh };
    // amber at the first steps, vermilion at the last; the paper of Zen keeps it light
    Color warm = ColorLerp(THEME_GOLD, THEME_VERMILION, fminf(1.0f, h * 1.2f));
    float a = (0.04f + 0.12f * h) * (1.0f - 0.6f * zenFxPaper());
    DrawRectangleGradientV((int)area.x, (int)(area.y + area.height * 0.35f), (int)area.width,
                           (int)(area.height * 0.65f + 0.5f), ColorAlpha(warm, 0.0f), ColorAlpha(warm, a));
    // the ember line along the floor, only on the field
    float line = 1.5f + 2.0f * h;
    DrawRectangleGradientV(b->startX, (int)(top + fh - line * 3), (int)fw, (int)(line * 3),
                           ColorAlpha(warm, 0.0f), ColorAlpha(warm, 0.25f + 0.35f * h));
    if (g_pulse > 0) {
        float p = g_pulse * g_pulse;
        DrawRectangleLinesEx((Rectangle){ b->startX + 1, top + 1, fw - 2, fh - 2 }, 2.0f,
                             ColorAlpha(THEME_VERMILION, 0.55f * p));
    }
}
void finaleFxDrawTint(GameState *gs) {
    if (!IsWindowReady() || g_heat <= 0.001f && g_pulse <= 0) return;
    if (finaleShown(gs) == NULL && g_heat <= 0.001f) return;
    int bs = gs->settings->BlockSize;
    tintBoard(gs->boards->leftBoard, bs);
    if (gs->menuState->whichMenu == gamingMenu && gs->botState != NULL)
        tintBoard(gs->botState->boards->leftBoard, gs->botState->settings->BlockSize);
    if (gs->menuState->whichMenu == multiplayerMenu) tintBoard(gs->boards->rightBoard, bs);
}
#define CHIP_W 136.0f
#define CHIP_H 30.0f
Rectangle finaleChipRect(const Settings *s) {
    float w = s != NULL && s->ScreenWidth > 0 ? (float)s->ScreenWidth : 1600.0f;
    // left of the match timer (W/2 - 70 .. W/2 + 70), on its baseline band
    return (Rectangle){ w / 2.0f - 70.0f - 14.0f - CHIP_W, 16.0f, CHIP_W, CHIP_H };
}
bool finaleChipVisible(const GameState *gs) {
    const GameState *f = finaleShown(gs);
    return f != NULL && f->finale.step > 0;
}
void finaleFxDrawChip(GameState *gs) {
    if (!IsWindowReady() || !finaleChipVisible(gs)) return;
    Rectangle r = finaleChipRect(gs->settings);
    float h = g_heat;
    Color edge = ColorLerp(THEME_GOLD, THEME_VERMILION, fminf(1.0f, h * 1.2f));
    uiPanel(r, r.height / 2, ColorAlpha(THEME_PANEL, 0.9f), ColorAlpha(edge, 0.85f), 1.5f);
    if (g_pulse > 0) uiPanel(r, r.height / 2, ColorAlpha(edge, 0.25f * g_pulse), BLANK, 0.0f);
    // a little lantern flame, taller as it burns down
    float t = (float)GetTime();
    Vector2 f = { r.x + 16.0f, r.y + r.height / 2 + 3.0f };
    float fh = 6.0f + 4.0f * h + 1.0f * sinf(t * 9.0f);
    BeginBlendMode(BLEND_ADDITIVE);
    DrawCircleGradient(f, 9.0f + 3.0f * h, ColorAlpha(edge, 0.45f), ColorAlpha(edge, 0.0f));
    EndBlendMode();
    DrawEllipseV((Vector2){ f.x, f.y - fh * 0.35f }, 3.2f, fh * 0.6f, edge);
    DrawEllipseV((Vector2){ f.x, f.y - fh * 0.2f }, 1.6f, fh * 0.35f, THEME_CREAM);
    char text[24];
    snprintf(text, sizeof(text), "FINALE \xC3\x97%.2f", finaleMultAt(gs->finale.step));
    uiDrawTextCentered(FACE_UI_BOLD, text, (Rectangle){ r.x + 28.0f, r.y, r.width - 38.0f, r.height },
                       TYPE_CAPTION, THEME_CREAM);
}
