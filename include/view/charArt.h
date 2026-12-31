#ifndef CHAR_ART_H
#define CHAR_ART_H
#include "raylib.h"
#include <stdbool.h>
#include "shared/settings.h"
// Character art (VISUAL_DIRECTION 6, CUTIN_SPEC): the full-body expression
// sheet for the duel card and the results card, plus the cut-in poses and
// effect sprites. Data-driven: a character has art when
// data/art/characters/<lower-case name>/art.txt exists (built by
// tools/art/prep_character_art.py). Everything else keeps the crest.
#define CHAR_ART_ROOT "data/art/characters"
#define CHAR_ART_MAX_ID 16
#define CHAR_ART_FILE 48
#define CHAR_ART_LINE 48
// W-400: frames of the ultimate cut-in (Jiawei's Zen activation)
#define CHAR_ART_ULT_FRAMES 3
// Faces, in the sheet's row-major frame order.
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
    // W-391: the round end's speech bubbles (empty: the code's default)
    char lineWin[CHAR_ART_LINE];
    char lineKo[CHAR_ART_LINE];
    // W-400: the ultimate cut-in (art.txt `cutin_ult`, 1-3 busts played in
    // order, the last one held) and its face (`cutin_ult_face`, image
    // fractions: the bust is placed by it and the ensō circles it). ultFull
    // (`ult_full`, `ult_full_top`, `ult_full_feet`) is the standing pose while
    // the ultimate lasts: one frame the size of full_frame.
    int ultFrames;
    char cutinUlt[CHAR_ART_ULT_FRAMES][CHAR_ART_FILE];
    Vector2 ultFace;
    CharArtSheet ultFull;
} CharArtInfo;
typedef struct CharArtTextures {
    Texture2D watermark;   // the neutral frame, hat to feet, baked to a white silhouette (alpha only)
    Texture2D full, cutinAttack, cutinHurt, projectile, trail, impact, sparkle;
    Texture2D cutinUlt[CHAR_ART_ULT_FRAMES];   // W-400 (id 0 when the character has none)
    Texture2D ultMark;     // W-400: ult_full, hat to feet, baked to an ink silhouette (alpha only)
} CharArtTextures;
// Parses a manifest's text into out (dir left empty). False when the sheet
// is missing or malformed.
bool charArtParse(const char *text, CharArtInfo *out);
// The manifest of a character, read once; NULL when it has no art.
const CharArtInfo *charArtInfo(int characterId);
bool charArtHasSprites(int characterId);
// Cut-ins need both poses and the projectile; never fire one without them.
bool charArtHasCutins(int characterId);
// W-400: the ultimate cut-in needs its busts (and the band's other art).
bool charArtHasUltCutin(int characterId);
// Source rect of a face in a sheet (row-major, sheet->cols columns).
Rectangle charArtFrameRect(const CharArtSheet *sheet, int expr);
// GPU textures, loaded on first use once a window exists (mipmapped, trilinear);
// NULL headless or without art.
const CharArtTextures *charArtTextures(int characterId);
void charArtUnloadAll(void);
// W-420: the menu scene's cast. The neutral frame, hat to feet, as a white
// silhouette (alpha only) with the drawing's magic effects cut away. The CPU
// half works headless (false, out zeroed, when the sheet is missing or bad);
// the texture is baked once and freed by charArtUnloadAll (id 0 headless or
// without art).
bool charArtSilhouetteImage(const CharArtInfo *a, Image *out);
Texture2D charArtSilhouette(int characterId);
// Draws the full body standing in box: hat to feet scaled to box.height (or
// narrower if the frame would not fit box.width), feet on the box's bottom
// edge, centred. Returns the frame's destination rect (zero without art).
Rectangle charArtDrawFull(int characterId, int expr, Rectangle box, Color tint);
// The frame rect charArtDrawFull would use, without drawing.
Rectangle charArtFullDest(int characterId, Rectangle box);
// W-391: the full body with its feet line centred on `feet`, hat to feet
// bodyH tall, stretched by sx / sy, turned by rotation degrees about the
// body's middle and mirrored when flipX. Writes the drawn frame's axis-aligned
// bounds (rotation included) to bounds when not NULL; draws only with a window.
// False without art.
bool charArtDrawFigure(int characterId, int expr, Vector2 feet, float bodyH, float sx, float sy, float rotation,
                       bool flipX, Color tint, Rectangle *bounds);
// W-391: a character's round-end line, from art.txt (line_win / line_ko),
// else the built-in one, else "Yes!" / "Aww…".
const char *charArtLine(int characterId, bool win);
// The well behind a character's board (W-296): a faint wash of their colour,
// and their watermark when they have art. None and Blank keep the plain well.
#define WELL_TINT_ALPHA 0.07f
#define WELL_MARK_ALPHA 0.09f
// The wash for this character (alpha included), BLANK for none / Blank or
// when Settings -> Graphics -> Character in board is off.
Color wellTint(const Settings *s, int characterId);
bool wellHasWatermark(const Settings *s, int characterId);
// Draws the wash and the watermark into a well rect (headless: nothing).
void drawWellCharacter(Rectangle well, int characterId, const Settings *s);
// W-400: while the character's ultimate (Zen) inks its well, its standing
// pose (`ult_full`) as a faint ink watermark on the paper in the band's deep
// colour, at `ink` (0..1) of WELL_ULT_MARK_ALPHA. Same gate as the watermark
// (Character in board).
#define WELL_ULT_MARK_ALPHA 0.24f
bool wellHasUltMark(const Settings *s, int characterId);
void drawWellUltFigure(Rectangle well, int characterId, const Settings *s, float ink);
#endif
