#ifndef SPELLS_H
#define SPELLS_H
#include <stdbool.h>
#define SPELLS_FILE "data/spells.txt"
#define MAX_SPELLS 64
#define SPELL_EVENT_LEN 24
#define SPELL_NAME_LEN 32
#define SPELL_RARITY_LEN 16
#define SPELL_SFX_LEN 64
typedef struct SpellDef {
    int characterId;
    char event[SPELL_EVENT_LEN];
    char spellName[SPELL_NAME_LEN];
    char rarity[SPELL_RARITY_LEN];
    char sfx[SPELL_SFX_LEN];
} SpellDef;
typedef struct GameState GameState;
int loadSpells(SpellDef *out, int max);
bool saveSpells(const SpellDef *spells, int count);
void setSpellsFile(const char *path);
bool findSpell(int characterId, const char *event, SpellDef *out);
const char *spellEventForClear(int lineCount, bool tspin, bool tspinMini, bool perfectClear);
int spellRarityIndex(const char *rarity);
void spellYell(GameState *gameState, const char *event);
#endif
