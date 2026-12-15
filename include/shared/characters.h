#ifndef CHARACTERS_H
#define CHARACTERS_H

#include "model/gameState.h"
#include <stdbool.h>

#define MAX_CHARACTERS 8
#define CHAR_NAME_LEN 24
#define CHARACTERS_FILE "data/characters.txt"

// A playable character: determines preview length, stamina, garbage timing
// and whether the hold box exists. Saved persistently in CHARACTERS_FILE.
typedef struct CharacterDef {
    char name[CHAR_NAME_LEN];
    int lookahead;              // 0-8, also the preview box count
    float staminaMax;           // 10-200
    float staminaRegen;         // 5-100 per second
    float garbageInterval;      // 1-30 s before queued garbage lands
    float garbageDrainInterval; // 1-30 s for the bar to drain when nothing queued
    int allowHold;              // 0/1
    float damageMultiplier;     // scales lines sent (1.0 default)
    float defenceMultiplier;    // divides garbage received (1.0 default)
    int characterId;            // 0 = custom (no abilities); >0 = predefined roster entry
} CharacterDef;

// Predefined characters with abilities (players cannot create custom ones).
#define CHARACTER_JIAWEI 1
#define CHARACTER_LISA 2
int predefinedCharacterCount(void);
void getPredefinedCharacter(int id, CharacterDef *out); // id must be 1..predefinedCharacterCount()

void defaultCharacter(CharacterDef *c, const char *name);
int loadCharacters(CharacterDef *out, int max);          // returns count (0 if none/invalid)
bool saveCharacters(const CharacterDef *chars, int count);
// Redirect save/load to another file; NULL restores CHARACTERS_FILE. Tests use
// this to run against a temp file so the real roster is never modified.
void setCharactersFile(const char *path);
void applyCharacter(GameState *gameState, const CharacterDef *c);
// Multi-line ability/lore text for predefined characters (NULL for custom ones).
const char *characterDescription(int characterId);

#endif
