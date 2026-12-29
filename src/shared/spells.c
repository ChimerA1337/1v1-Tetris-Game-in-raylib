#include "shared/spells.h"
#include "shared/characters.h"
#include "model/gameState.h"
#include "model/tetorisuLogic.h"
#include "shared/audio.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
static const char *spellsFilePath = SPELLS_FILE;
void setSpellsFile(const char *path) {
    spellsFilePath = (path && path[0] != '\0') ? path : SPELLS_FILE;
}
static void defaultSpell(SpellDef *s) {
    memset(s, 0, sizeof(*s));
    snprintf(s->rarity, sizeof(s->rarity), "common");
}
int loadSpells(SpellDef *out, int max) {
    FILE *f = fopen(spellsFilePath, "r");
    if (!f) return 0;
    int count = 0;
    SpellDef cur;
    bool inSpell = false;
    char line[160];
    while (fgets(line, sizeof(line), f) && count < max) {
        char *nl = strchr(line, '\n');
        if (nl) *nl = '\0';
        if (line[0] == '[' && strstr(line, "spell")) {
            if (inSpell) out[count++] = cur;
            defaultSpell(&cur);
            inSpell = true;
            continue;
        }
        if (!inSpell) continue;
        char *eq = strchr(line, '=');
        if (!eq) continue;
        *eq = '\0';
        const char *key = line;
        const char *val = eq + 1;
        if (strcmp(key, "characterId") == 0) cur.characterId = atoi(val);
        else if (strcmp(key, "event") == 0) snprintf(cur.event, sizeof(cur.event), "%s", val);
        else if (strcmp(key, "spellName") == 0) snprintf(cur.spellName, sizeof(cur.spellName), "%s", val);
        else if (strcmp(key, "rarity") == 0) snprintf(cur.rarity, sizeof(cur.rarity), "%s", val);
        else if (strcmp(key, "sfx") == 0) snprintf(cur.sfx, sizeof(cur.sfx), "%s", val);
    }
    if (inSpell && count < max) out[count++] = cur;
    fclose(f);
    return count;
}
bool saveSpells(const SpellDef *spells, int count) {
    FILE *f = fopen(spellsFilePath, "w");
    if (!f) return false;
    for (int i = 0; i < count; i++) {
        const SpellDef *s = &spells[i];
        fprintf(f, "[spell]\n");
        fprintf(f, "characterId=%d\n", s->characterId);
        fprintf(f, "event=%s\n", s->event);
        fprintf(f, "spellName=%s\n", s->spellName);
        fprintf(f, "rarity=%s\n", s->rarity);
        fprintf(f, "sfx=%s\n", s->sfx);
    }
    fclose(f);
    return true;
}
static bool findExact(const SpellDef *table, int n, int characterId, const char *event, SpellDef *out) {
    for (int i = 0; i < n; i++)
        if (table[i].characterId == characterId && strcmp(table[i].event, event) == 0) {
            *out = table[i];
            return true;
        }
    return false;
}
bool findSpell(int characterId, const char *event, SpellDef *out) {
    SpellDef table[MAX_SPELLS];
    int n = loadSpells(table, MAX_SPELLS);
    if (findExact(table, n, characterId, event, out)) return true;
    if (strcmp(event, "tspin_mini") == 0 && findExact(table, n, characterId, "tspin", out)) return true;
    if (characterId != 0 && findExact(table, n, 0, event, out)) return true;
    if (findExact(table, n, 0, "*", out)) return true;
    if (findExact(table, n, characterId, "*", out)) return true;
    return false;
}
const char *spellEventForClear(int lineCount, bool tspin, bool tspinMini, bool perfectClear) {
    if (perfectClear) return "perfect_clear";
    if (tspin) return tspinMini ? "tspin_mini" : "tspin";
    switch (lineCount) {
        case 1: return "single";
        case 2: return "double";
        case 3: return "triple";
        default: return "tetorisu";
    }
}
int spellRarityIndex(const char *rarity) {
    if (rarity == NULL) return 0;
    if (strcmp(rarity, "rare") == 0) return 1;
    if (strcmp(rarity, "epic") == 0) return 2;
    if (strcmp(rarity, "legendary") == 0) return 3;
    return 0;
}
void spellYell(GameState *gameState, const char *event) {
    if (gameState == NULL || !characterHasAbilities(gameState->characterId) || event == NULL) return;
    SpellDef spell;
    if (!findSpell(gameState->characterId, event, &spell)) return;
    setActionText(gameState, spell.spellName);
    gameState->actionTextRarity = spellRarityIndex(spell.rarity);
    if (spellVoicesOn()) playSpellSfx(spell.sfx);  // W-275: voice only; the callout above always shows
}
