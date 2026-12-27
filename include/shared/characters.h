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
    int characterId;
    AbilityPolicy policy;
} CharacterDef;
#define CHARACTER_JIAWEI 1
#define CHARACTER_LISA 2
// W-230: the third pickable character. Id 0 stays "no character" (the bot menu's
// own stamina values, an unset multiplayer pick, old saves); Blank is a real
// choice with its own id so a pick of Blank can never be mistaken for no pick.
#define CHARACTER_BLANK 3
// Blank's stamina: regen / STAMINA_COST = 3.0 PPS sustained (Jiawei's cap).
#define BLANK_STAMINA_MAX 60.0f
#define BLANK_STAMINA_REGEN 60.0f
// Jiawei and Lisa have A/S/D abilities and passives, spells and an ability
// bar. Id 0 and Blank have none; every "does this player cast?" check asks here.
bool characterHasAbilities(int characterId);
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
