#ifndef SPELLS_H
#define SPELLS_H
#include <stdbool.h>
#include <stddef.h>
#define SPELLS_FILE "data/spells.txt"
#define MAX_SPELLS 64
#define SPELL_EVENT_LEN 24
#define SPELL_NAME_LEN 32
#define SPELL_RARITY_LEN 16
#define SPELL_SFX_LEN 256   // one wav, or a comma list of variants (W-490)
#define BIG_ATTACK_LINES 4      // W-491: a clear sending more than this plays big_attack
#define HURT_VOICE_COOLDOWN 1.5f // W-491: seconds between hurt voices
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
// W-490: sfx= variants: how many, and a random pick (never the last one twice)
int spellVariantCount(const char *list);
int spellPickVariant(const char *list, char *out, size_t cap);
// W-491: the files an sfx list plays from (numbered x_N.wav drop-ins win over x.wav)
const char *spellVoicePool(const char *list);
// W-491: callout for `event`, voice from `voiceEvent`'s pool when it has files
void spellYellVoice(GameState *gameState, const char *event, const char *voiceEvent);
// W-491: voice only, no callout (hurt, big_attack). False when nothing played.
bool spellVoiceLine(GameState *gameState, const char *event);
#endif
