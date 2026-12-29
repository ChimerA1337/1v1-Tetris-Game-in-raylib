#ifndef ZENINK_H
#define ZENINK_H
// W-312: the Ink Zen style's pieces (Settings → Graphics → Zen style), drawn
// for view/zenFx.c. Jiawei's own look: sumi splashes and torn washi for the
// release, a 静 seal stamped on his well, a red hanko for the total. All
// procedural; the two stamps are baked once on the CPU (safe headless).
#include "raylib.h"
#include <stdbool.h>
#define ZEN_SEAL_RED ((Color){ 0xC8, 0x38, 0x2E, 0xFF })
// The 静 seal: a red square with a rough, hand-stamped border and the glyph,
// uneven ink and a few dry spots. RGBA, size x size. Without the glyph (no
// font metrics) the square is still baked and *hasGlyph says so.
Image zenInkBakeSeal(int size, bool *hasGlyph);
// The hanko box for the release total: a filled red box with a rough edge, a
// thin knocked-out line inside it and slightly uneven ink. RGBA, w x h.
Image zenInkBakeHanko(int w, int h);
// A sumi splash centred on c: a blobby core, spikes thrown outward, flung
// droplets and a run of ink below it that lengthens with run (0..1). grow
// (0..1) spreads it out as it lands. Its drawn extent is at most 2.7 * r.
void zenInkDrawSplat(Vector2 c, float r, float grow, float run, unsigned seed, float alpha);
#define ZEN_SPLAT_EXTENT 2.7f
// A falling ink drip: a bead with its tail streaming back along v (at most
// 3 * r long, so its extent is 3 * r).
void zenInkDrawDrip(Vector2 p, Vector2 v, float r, float alpha);
#define ZEN_DRIP_EXTENT 3.0f
// A torn scrap of washi: an irregular cream shape with a fibrous edge and a
// soft shadow, rotated by rot (degrees) and turning over with flip (radians).
// Extent 1.4 * r (the shadow included).
void zenInkDrawScrap(Vector2 c, float r, float rot, float flip, unsigned seed, float alpha);
#define ZEN_SCRAP_EXTENT 1.4f
// A jade fleck: a small four-point glint. Extent 1.5 * r.
void zenInkDrawFleck(Vector2 c, float r, float rot, Color color, float alpha);
#define ZEN_FLECK_EXTENT 1.5f
#endif
