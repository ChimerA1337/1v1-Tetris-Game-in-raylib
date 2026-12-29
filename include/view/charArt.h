#ifndef CHAR_ART_H
#define CHAR_ART_H
#include "raylib.h"
#include <stdbool.h>
// Character art (VISUAL_DIRECTION 6, CUTIN_SPEC): expression sheets for the
// duel card, the results card and the match portrait, plus the cut-in poses
// and effect sprites. Data-driven: a character has art when
// data/art/characters/<lower-case name>/art.txt exists (built by
// tools/art/prep_character_art.py). Everything else keeps the crest.
#define CHAR_ART_ROOT "data/art/characters"
#define CHAR_ART_MAX_ID 16
#define CHAR_ART_FILE 48
// Faces, in the sheets' row-major frame order.
typedef enum CharExpr {
    EXPR_NEUTRAL = 0,
    EXPR_ATTACK,
    EXPR_HURT,
    EXPR_DANGER,
    EXPR_KO,
    EXPR_WIN,
    EXPR_COUNT
} CharExpr;
typedef struct CharArtSheet {
    char file[CHAR_ART_FILE];
    int frameW, frameH, cols;
    int top, feet;   // full body: hat tip and feet line inside a frame (0 when unknown)
} CharArtSheet;
typedef struct CharArtInfo {
    char dir[96];
    CharArtSheet full;
    CharArtSheet bust;
    char cutinAttack[CHAR_ART_FILE];
    char cutinHurt[CHAR_ART_FILE];
    Vector2 launch;  // where the volley leaves the attack pose (fractions of the image)
    Vector2 face;    // the hurt pose's face (impact stars)
    char projectile[CHAR_ART_FILE];
    char trail[CHAR_ART_FILE];
    char impact[CHAR_ART_FILE];
    char sparkle[CHAR_ART_FILE];
    bool hasBandColors;
    Color bandTop, bandBottom;
} CharArtInfo;
typedef struct CharArtTextures {
    Texture2D full, bust, cutinAttack, cutinHurt, projectile, trail, impact, sparkle;
} CharArtTextures;
// Parses a manifest's text into out (dir left empty). False when a sheet is
// missing or malformed.
bool charArtParse(const char *text, CharArtInfo *out);
// The manifest of a character, read once; NULL when it has no art.
const CharArtInfo *charArtInfo(int characterId);
bool charArtHasSprites(int characterId);
// Cut-ins need both poses and the projectile; never fire one without them.
bool charArtHasCutins(int characterId);
// Source rect of a face in a sheet (row-major, sheet->cols columns).
Rectangle charArtFrameRect(const CharArtSheet *sheet, int expr);
// GPU textures, loaded on first use once a window exists (mipmapped, trilinear);
// NULL headless or without art.
const CharArtTextures *charArtTextures(int characterId);
void charArtUnloadAll(void);
// Draws the full body standing in box: hat to feet scaled to box.height (or
// narrower if the frame would not fit box.width), feet on the box's bottom
// edge, centred. Returns the frame's destination rect (zero without art).
Rectangle charArtDrawFull(int characterId, int expr, Rectangle box, Color tint);
// The frame rect charArtDrawFull would use, without drawing.
Rectangle charArtFullDest(int characterId, Rectangle box);
// Draws a bust frame into dest (any size; the caller squashes / lifts it).
void charArtDrawBust(int characterId, int expr, Rectangle dest, Color tint);
#endif
