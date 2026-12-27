#ifndef CHARACTERS_H
#define CHARACTERS_H
#include "model/gameState.h"
#include <stdbool.h>
#define MAX_CHARACTERS 8
#define CHAR_NAME_LEN 24
#define CHARACTERS_FILE "data/characters.txt"
typedef struct AbilityPolicy {
    int useA;
    int useS;
    int useD;
    int chargeA;
    int chargeS;
    int chargeD;
    int dangerRows;
    float garbageWindow;
} AbilityPolicy;
typedef struct CharacterDef {
    char name[CHAR_NAME_LEN];
    int lookahead;
    float staminaMax;
    float staminaRegen;
    float garbageInterval;
    float garbageDrainInterval;
    int allowHold;
    float damageMultiplier;
    float defenceMultiplier;
    float parryWindow;
    int parryCounter;
    int characterId;
    AbilityPolicy policy;
} CharacterDef;
#define CHARACTER_JIAWEI 1
#define CHARACTER_LISA 2
int predefinedCharacterCount(void);
void getPredefinedCharacter(int id, CharacterDef *out);
void defaultCharacter(CharacterDef *c, const char *name);
int loadCharacters(CharacterDef *out, int max);
bool saveCharacters(const CharacterDef *chars, int count);
// Redirect save/load to another file; NULL restores CHARACTERS_FILE. Tests use
// this to run against a temp file so the real roster is never modified.
void setCharactersFile(const char *path);
void applyCharacter(GameState *gameState, const CharacterDef *c);
const char *characterLore(int characterId);
const char *characterAbilityDesc(int characterId, int slot);
void getAbilityPolicy(int characterId, AbilityPolicy *out);
int abilityBaseCost(int characterId, int slot);
bool abilityDescParts(const char *desc, char *name, int nameSize, char *meta, int metaSize,
                      const char **effect);
bool characterPassiveLine(int characterId, int index, char *out, int outSize);
#endif
