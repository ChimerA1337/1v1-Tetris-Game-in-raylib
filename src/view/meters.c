// W-272: lantern garbage meter, stamina candle and attack comets.
#include "view/meters.h"
#include "view/theme.h"
#include "view/ui.h"
#include "view/fonts.h"
#include "view/stats.h"
#include "view/particles.h"
#include "model/tetorisuLogic.h"
#include "model/fuse.h"
#include "shared/definitions.h"
#include <math.h>
#include <stdio.h>
static float fieldTop(float boardY, int rows, float bs) {
    return boardY + (rows > BUFFER_ROWS ? BUFFER_ROWS : 0) * bs;
}
static float fieldHeight(int rows, float bs) {
    return (rows > BUFFER_ROWS ? rows - BUFFER_ROWS : rows) * bs;
}
Rectangle garbageMeterRect(float boardX, float boardY, int rows, const Settings *s) {
    float bs = (float)s->BlockSize;
    return (Rectangle){ boardX - METER_BOARD_GAP - GARBAGE_METER_W, fieldTop(boardY, rows, bs),
                        GARBAGE_METER_W, fieldHeight(rows, bs) };
}
Rectangle staminaMeterRect(float boardX, float boardY, int rows, const Settings *s) {
    Rectangle g = garbageMeterRect(boardX, boardY, rows, s);
    return (Rectangle){ g.x - METER_GAP - STAMINA_METER_W, g.y, STAMINA_METER_W, g.height };
}
Rectangle fuseStickRect(float boardX, float boardY, int rows, const Settings *s) {
    Rectangle st = staminaMeterRect(boardX, boardY, rows, s);
    return (Rectangle){ st.x - FUSE_STICK_GAP - FUSE_STICK_W, st.y, FUSE_STICK_W, st.height };
}
// The stick: a dark incense rod on a small ash foot. The ember sits on its
// top; the last FUSE_WARN_SECONDS it glows and pulses, gold to vermilion.
void drawFuseStick(Rectangle r, float frac, float t, float flare) {
    if (!IsWindowReady() || frac < 0) return;
    if (frac > 1) frac = 1;
    float cx = r.x + r.width / 2;
    float foot = 4.0f, smokeRoom = fminf(26.0f, r.height * 0.2f);
    float full = r.height - foot - smokeRoom;
    float bottom = r.y + r.height - foot;
    float tipY = bottom - full * frac;
    float warn = FUSE_SECONDS * frac <= FUSE_WARN_SECONDS ? 1.0f - FUSE_SECONDS * frac / FUSE_WARN_SECONDS : 0.0f;
    float pulse = warn > 0 ? 0.5f + 0.5f * sinf(t * 12.0f) : 0.0f;
    // the foot: a little dish of ash, and the burnt stub's faint line
    DrawRectangleRounded((Rectangle){ r.x - 1, bottom, r.width + 2, foot }, 1.0f, 4, ColorAlpha(THEME_CREAM_DIM, 0.55f));
    DrawRectangleRec((Rectangle){ cx - 0.5f, r.y + smokeRoom, 1.0f, tipY - r.y - smokeRoom }, ColorAlpha(THEME_MUTED, 0.18f));
    // the rod, warming toward vermilion as it nears its end
    Color rod = (Color){ 0x6B, 0x3A, 0x2E, 0xFF };
    if (warn > 0) rod = ColorLerp(rod, THEME_VERMILION, 0.35f * warn + 0.25f * pulse * warn);
    float rw = 2.6f;
    if (bottom - tipY >= 1.0f) {
        DrawRectangleRec((Rectangle){ cx - rw / 2, tipY, rw, bottom - tipY }, rod);
        DrawRectangleRec((Rectangle){ cx - rw / 2, tipY, 0.8f, bottom - tipY }, ColorAlpha(THEME_CREAM, 0.18f));
    }
    if (flare > 0) {
        BeginBlendMode(BLEND_ADDITIVE);
        DrawCircleGradient((Vector2){ cx, bottom }, 10.0f, ColorAlpha(THEME_VERMILION, 0.6f * flare), ColorAlpha(THEME_VERMILION, 0));
        EndBlendMode();
    }
    if (frac <= 0) return;
    // the ember, with a soft halo (bigger and pulsing in the warning)
    Color ember = ColorLerp(THEME_GOLD, THEME_VERMILION, warn);
    float halo = 4.5f + 3.0f * warn + 1.5f * pulse * warn;
    BeginBlendMode(BLEND_ADDITIVE);
    DrawCircleGradient((Vector2){ cx, tipY }, halo, ColorAlpha(ember, 0.55f + 0.3f * warn), ColorAlpha(ember, 0));
    if (warn > 0)
        DrawRectangleRec((Rectangle){ cx - rw / 2 - 1, tipY, rw + 2, bottom - tipY }, ColorAlpha(ember, 0.10f + 0.15f * pulse));
    EndBlendMode();
    DrawCircleV((Vector2){ cx, tipY }, 1.6f, ColorLerp(ember, THEME_CREAM, 0.35f));
    // smoke: three thin wisps rising from the ember, curling, fading
    float rise = tipY - r.y - 2.0f;
    if (rise < 4.0f) return;
    for (int i = 0; i < 3; i++) {
        float age = fmodf(t * 0.55f + i / 3.0f, 1.0f);
        for (int k = 0; k < 4; k++) {
            float a = age - k * 0.045f;
            if (a <= 0) continue;
            float y = tipY - 2.0f - a * rise;
            float x = cx + sinf(a * 7.0f + i * 2.1f) * 2.2f * a;
            float alpha = (1.0f - a) * 0.28f * (1.0f - k * 0.2f);
            DrawCircleV((Vector2){ x, y }, 0.8f + a * 1.6f, ColorAlpha(THEME_CREAM_DIM, alpha));
        }
    }
}
// A fuse lock flares the stick's foot for a moment (per side, by its serial).
static float fuseFlare(const void *side, int serial) {
    static struct { const void *side; int serial; double at; } seen[4];
    double now = GetTime();
    int slot = -1;
    for (int i = 0; i < 4; i++) if (seen[i].side == side) { slot = i; break; }
    if (slot < 0) {
        for (int i = 0; i < 4; i++) if (seen[i].side == NULL) { slot = i; break; }
        if (slot < 0) slot = 0;
        seen[slot].side = side;
        seen[slot].serial = serial;
        seen[slot].at = -10.0;
    }
    if (seen[slot].serial != serial) { seen[slot].serial = serial; seen[slot].at = now; }
    float f = 1.0f - (float)(now - seen[slot].at) / 0.45f;
    return f < 0 ? 0 : f;
}
Vector2 garbageDialCenter(Rectangle meter) {
    return (Vector2){ meter.x + meter.width / 2, meter.y - METER_DIAL_R - 6 };
}
Vector2 garbageMeterImpact(Rectangle meter, int incoming, float blockSize) {
    float h = incoming * blockSize;
    if (h > meter.height) h = meter.height;
    if (h < blockSize) h = blockSize;
    return (Vector2){ meter.x + meter.width / 2, meter.y + meter.height - h };
}
Color garbageMeterColor(float timerFrac, bool finalSecond) {
    if (timerFrac < 0) timerFrac = 0;
    if (timerFrac > 1) timerFrac = 1;
    if (finalSecond) return THEME_VERMILION;
    return ColorLerp(THEME_GOLD, THEME_VERMILION, timerFrac * timerFrac);
}
// A lantern rim: a small dark band a little wider than the body.
static void rim(float cx, float y, float w) {
    Rectangle r = { cx - w / 2 - 3, y - 2, w + 6, 4 };
    DrawRectangleRounded(r, 1.0f, 4, THEME_INK);
    DrawRectangleRoundedLinesEx(r, 1.0f, 4, 1.0f, THEME_PANEL_LINE);
}
void drawGarbageLantern(Rectangle m, int incoming, float timerFrac, bool finalSecond, float bs, bool known) {
    if (!IsWindowReady()) return;
    float t = (float)GetTime();
    float pulse = finalSecond ? 0.5f + 0.5f * sinf(t * 14.0f) : 0.0f;
    Color lit = garbageMeterColor(timerFrac, finalSecond);
    // body: a dark paper well
    if (incoming > 0 && finalSecond)
        DrawRectangleRounded(uiInset(m, -5, -5), 1.0f, 8, ColorAlpha(THEME_VERMILION, 0.18f + 0.22f * pulse));
    uiPanel(m, m.width / 2, THEME_WELL, THEME_FRAME, 1.0f);
    // the lit stack, one paper segment per line, from the bottom
    int fit = (int)(m.height / bs);
    int n = incoming < fit ? incoming : fit;
    for (int i = 0; i < n; i++) {
        Rectangle seg = { m.x + 2, m.y + m.height - (i + 1) * bs + 1, m.width - 4, bs - 2 };
        Color c = ColorLerp(lit, THEME_CREAM, 0.25f * pulse);
        DrawRectangleRounded(seg, 0.45f, 4, c);
        // paper rib: a lighter core
        DrawRectangleRec((Rectangle){ seg.x + seg.width * 0.32f, seg.y + 2, seg.width * 0.36f, seg.height - 4 },
                         ColorAlpha(THEME_CREAM, 0.35f));
    }
    if (incoming > fit && fit > 0) {  // more than the field: a cream cap on the top segment
        Rectangle top = { m.x + 2, m.y + 1, m.width - 4, 4 };
        DrawRectangleRounded(top, 1.0f, 4, THEME_CREAM);
    }
    // ribs every 5 lines so a stack reads at a glance, lit or not
    for (int k = 5; k < fit; k += 5)
        DrawRectangleRec((Rectangle){ m.x - 2, m.y + m.height - k * bs - 0.5f, 3, 1 }, ColorAlpha(THEME_MUTED, 0.8f));
    rim(m.x + m.width / 2, m.y, m.width);
    rim(m.x + m.width / 2, m.y + m.height, m.width);
    // the fuse dial: the count, and the timer as a ring that closes
    Vector2 c = garbageDialCenter(m);
    DrawCircleV(c, METER_DIAL_R, THEME_WELL);
    DrawRing(c, METER_DIAL_R - 2.5f, METER_DIAL_R, 0, 360, 32, THEME_PANEL_LINE);
    if (incoming > 0) {
        float sweep = timerFrac < 0 ? 0 : (timerFrac > 1 ? 1 : timerFrac);
        if (sweep > 0.01f)
            DrawRing(c, METER_DIAL_R - 3.0f, METER_DIAL_R, -90.0f, -90.0f + 360.0f * sweep, 32, lit);
        char num[8];
        snprintf(num, sizeof(num), "%d", incoming > 99 ? 99 : incoming);
        float size = incoming > 9 ? 11.0f : 13.0f;
        uiDrawTextCentered(FACE_UI_BOLD, num, (Rectangle){ c.x - METER_DIAL_R, c.y - METER_DIAL_R, 2 * METER_DIAL_R, 2 * METER_DIAL_R },
                           size, finalSecond ? THEME_CREAM : lit);
    } else if (!known) {
        DrawCircleV(c, 2.0f, THEME_MUTED);
    }
}
void drawStaminaCandle(Rectangle m, float frac) {
    if (!IsWindowReady()) return;
    if (frac < 0) frac = 0;
    if (frac > 1) frac = 1;
    uiPanel(m, m.width / 2, THEME_WELL, THEME_FRAME, 1.0f);
    Rectangle f = uiInset(m, 1.5f, 1.5f);
    float h = f.height * frac;
    f.y += f.height - h;
    f.height = h;
    if (h >= 1.0f)
        DrawRectangleRounded(f, uiRoundness(f, f.width / 2), 6, frac > 0.25f ? HUD_STAMINA_COLOR : THEME_VERMILION);
    rim(m.x + m.width / 2, m.y, m.width);
    rim(m.x + m.width / 2, m.y + m.height, m.width);
}
void drawBoardMeters(GameState *gs) {
    Board *b = gs->boards->leftBoard;
    Settings *s = gs->settings;
    Rectangle g = garbageMeterRect((float)b->startX, (float)b->startY, b->yBlocks, s);
    drawGarbageLantern(g, gs->linesToRecieve, gs->linesToRecieve > 0 ? garbageBarFraction(gs) : 0.0f,
                       gs->garbageEdgeGlow, (float)s->BlockSize, true);
    float stamina = gs->staminaMax > 0 ? gs->stamina / gs->staminaMax : 0.0f;
    drawStaminaCandle(staminaMeterRect((float)b->startX, (float)b->startY, b->yBlocks, s), stamina);
    if (gs->fuse.enabled && !gs->cheats.noFuse)
        drawFuseStick(fuseStickRect((float)b->startX, (float)b->startY, b->yBlocks, s),
                      gs->mino != NULL && !gs->dead ? fuseFraction(gs) : 1.0f, (float)GetTime(),
                      fuseFlare(gs, gs->fuse.lockSerial));
}
void drawRemoteMeters(GameState *gs) {
    Board *b = gs->boards->rightBoard;
    if (b == NULL) return;
    Settings *s = gs->settings;
    Rectangle g = garbageMeterRect((float)b->startX, (float)b->startY, b->yBlocks, s);
    bool known = gs->remoteMeterKnown;
    drawGarbageLantern(g, known ? gs->remoteIncoming : 0, gs->remoteGarbageFrac, known && gs->remoteFinalSecond,
                       (float)s->BlockSize, known);
    drawStaminaCandle(staminaMeterRect((float)b->startX, (float)b->startY, b->yBlocks, s),
                      known ? gs->remoteStamina : 1.0f);
    if (gs->fuse.remoteKnown)
        drawFuseStick(fuseStickRect((float)b->startX, (float)b->startY, b->yBlocks, s), gs->fuse.remoteFrac,
                      (float)GetTime() + 0.37f, 0.0f);
}
// ---- comets ----
#define MAX_COMETS 12
#define COMET_TIME 0.5f
#define COMET_TRAIL 18
typedef struct {
    Vector2 from, ctrl, to;
    float age, size;
    Color color;
    bool trail, active;
} Comet;
static Comet comets[MAX_COMETS];
static Vector2 cometAt(const Comet *c, float t) {
    if (t < 0) t = 0;
    if (t > 1) t = 1;
    float u = 1 - t;
    return (Vector2){ u * u * c->from.x + 2 * u * t * c->ctrl.x + t * t * c->to.x,
                      u * u * c->from.y + 2 * u * t * c->ctrl.y + t * t * c->to.y };
}
Vector2 boardCometOrigin(float boardX, float boardY, int cols, int rows, float bs) {
    return (Vector2){ boardX + cols * bs / 2, fieldTop(boardY, rows, bs) + fieldHeight(rows, bs) * 0.45f };
}
void spawnAttackComet(const Board *from, const Board *to, int toIncoming, int lines, int characterId,
                      const Settings *s) {
    if (from == NULL || to == NULL || s == NULL) return;
    float bs = (float)s->BlockSize;
    Vector2 a = boardCometOrigin((float)from->startX, (float)from->startY, from->xBlocks, from->yBlocks, bs);
    Rectangle m = garbageMeterRect((float)to->startX, (float)to->startY, to->yBlocks, s);
    spawnComet(a, garbageMeterImpact(m, toIncoming, bs), lines, uiCharacterColor(characterId, THEME_GOLD),
               s->ParticlesEnabled != 0);
}
void spawnComet(Vector2 from, Vector2 to, int lines, Color color, bool trail) {
    if (lines <= 0) return;
    int slot = 0;
    for (int i = 0; i < MAX_COMETS; i++) {
        if (!comets[i].active) { slot = i; break; }
        if (comets[i].age > comets[slot].age) slot = i;  // all busy: reuse the oldest
    }
    float lift = 120.0f + 0.12f * fabsf(to.x - from.x);
    Vector2 ctrl = { (from.x + to.x) / 2, fminf(from.y, to.y) - lift };
    float size = 4.5f + 1.6f * sqrtf((float)(lines > 12 ? 12 : lines));
    comets[slot] = (Comet){ from, ctrl, to, 0.0f, size, color, trail, true };
}
void updateComets(float dt) {
    if (particlesFrozen()) return;
    for (int i = 0; i < MAX_COMETS; i++) {
        if (!comets[i].active) continue;
        comets[i].age += dt;
        if (comets[i].age > COMET_TIME + 0.25f) comets[i].active = false;
    }
}
void drawComets(void) {
    BeginBlendMode(BLEND_ADDITIVE);
    for (int i = 0; i < MAX_COMETS; i++) {
        Comet *c = &comets[i];
        if (!c->active) continue;
        float t = c->age / COMET_TIME;
        if (t <= 1.0f) {
            // ease in: slow off the board, fast into the lantern
            float e = t * t * (3.0f - 2.0f * t) * 0.35f + t * t * 0.65f;
            int trail = c->trail ? COMET_TRAIL : 3;
            for (int k = trail; k >= 1; k--) {
                float tk = e - k * 0.018f;
                if (tk < 0) continue;
                float f = 1.0f - (float)k / (trail + 1);
                DrawCircleV(cometAt(c, tk), c->size * (0.35f + 0.75f * f), ColorAlpha(c->color, 0.6f * f));
            }
            Vector2 head = cometAt(c, e);
            DrawCircleV(head, c->size * 2.6f, ColorAlpha(c->color, 0.22f));
            DrawCircleV(head, c->size * 1.6f, ColorAlpha(c->color, 0.55f));
            DrawCircleV(head, c->size, ColorAlpha(THEME_CREAM, 0.95f));
        } else {
            // impact on the lantern
            float k = (c->age - COMET_TIME) / 0.25f;
            DrawRing(c->to, 6 + 22 * k, 9 + 24 * k, 0, 360, 32, ColorAlpha(c->color, 0.8f * (1 - k)));
        }
    }
    EndBlendMode();
}
int activeCometCount(void) {
    int n = 0;
    for (int i = 0; i < MAX_COMETS; i++) if (comets[i].active) n++;
    return n;
}
void clearComets(void) {
    for (int i = 0; i < MAX_COMETS; i++) comets[i].active = false;
}
