#ifndef THEME_H
#define THEME_H
#include "raylib.h"
// The Festival Night palette (design-refs/VISUAL_DIRECTION.md section 2A).
// Every colour the chrome uses comes from here; one meaning per accent:
// gold = focus/primary, vermilion = danger, character colour = identity.
#define THEME_SKY          (Color){ 0x0E, 0x14, 0x30, 0xFF }
#define THEME_SKY_HIGH     (Color){ 0x1C, 0x22, 0x58, 0xFF }
#define THEME_SKY_LOW      (Color){ 0x07, 0x09, 0x18, 0xFF }
#define THEME_PLUM_GLOW    (Color){ 0x2A, 0x1E, 0x3F, 0xFF }
#define THEME_PANEL        (Color){ 0x1A, 0x21, 0x50, 0xFF }
#define THEME_PANEL_LINE   (Color){ 0x2C, 0x36, 0x70, 0xFF }
#define THEME_WELL         (Color){ 0x0A, 0x0D, 0x1C, 0xFF }
#define THEME_WELL_FADE    (Color){ 0x14, 0x19, 0x38, 0xFF }
#define THEME_FRAME        (Color){ 0x46, 0x52, 0x94, 0xFF }
#define THEME_GRID         (Color){ 0xFF, 0xFF, 0xFF, 0x0D }
#define THEME_CREAM        (Color){ 0xF6, 0xEB, 0xD9, 0xFF }
#define THEME_CREAM_DIM    (Color){ 0xB5, 0xAE, 0xA6, 0xFF }
#define THEME_INK          (Color){ 0x1A, 0x15, 0x30, 0xFF }
#define THEME_MUTED        (Color){ 0x7E, 0x84, 0xA8, 0xFF }
#define THEME_GOLD         (Color){ 0xF4, 0xB9, 0x42, 0xFF }
#define THEME_VERMILION    (Color){ 0xE8, 0x50, 0x3A, 0xFF }
#define THEME_JADE         (Color){ 0x3F, 0xC1, 0xB0, 0xFF }
#define THEME_GARBAGE      (Color){ 0x4A, 0x4F, 0x68, 0xFF }
#define THEME_GARBAGE_NOTCH (Color){ 0x34, 0x38, 0x50, 0xFF }
// W-300: a banked zen line at the bottom of Jiawei's board (sumi ink with an
// indigo cast; not grey, so it never reads as garbage).
#define THEME_ZEN_ROW      (Color){ 0x1B, 0x17, 0x33, 0xFF }
// Washi paper, the Zen world's ground, and the ink drawn on it.
#define THEME_PAPER        (Color){ 0xF3, 0xEE, 0xE2, 0xFF }
#define THEME_SUMI         (Color){ 0x16, 0x13, 0x1D, 0xFF }
// Guideline hues lifted for a dark well (the piece colours; not a setting).
#define THEME_PIECE_I      (Color){ 0x4F, 0xD8, 0xF0, 0xFF }
#define THEME_PIECE_O      (Color){ 0xF7, 0xD0, 0x46, 0xFF }
#define THEME_PIECE_T      (Color){ 0xB3, 0x6B, 0xE6, 0xFF }
// W-276: Lisa's identity colour is the T-piece purple (VISUAL_DIRECTION 6.5).
#define THEME_LISA         THEME_PIECE_T
#define THEME_PIECE_L      (Color){ 0xF5, 0x9A, 0x3C, 0xFF }
#define THEME_PIECE_J      (Color){ 0x4C, 0x7B, 0xF0, 0xFF }
#define THEME_PIECE_S      (Color){ 0x5E, 0xD1, 0x6A, 0xFF }
#define THEME_PIECE_Z      (Color){ 0xF0, 0x52, 0x5A, 0xFF }
static inline Color themeScale(Color c, float k) {
    float r = c.r * k, g = c.g * k, b = c.b * k;
    return (Color){ (unsigned char)(r > 255 ? 255 : r), (unsigned char)(g > 255 ? 255 : g),
                    (unsigned char)(b > 255 ? 255 : b), c.a };
}
static inline Color themeLighten(Color c, float k) {
    return (Color){ (unsigned char)(c.r + (255 - c.r) * k), (unsigned char)(c.g + (255 - c.g) * k),
                    (unsigned char)(c.b + (255 - c.b) * k), c.a };
}
#endif
