#include "shared/characters.h"
#include "shared/definitions.h"
#include "view/preview.h"
#include "view/hold.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
void defaultCharacter(CharacterDef *c, const char *name) {
    memset(c, 0, sizeof(*c));
    snprintf(c->name, sizeof(c->name), "%s", name);
    c->lookahead = 5;
    c->staminaMax = STAMINA_MAX;
    c->staminaRegen = STAMINA_REGEN;
    c->garbageInterval = GARBAGE_INTERVAL;
    c->garbageDrainInterval = GARBAGE_DRAIN_INTERVAL;
    c->allowHold = 1;
    c->damageMultiplier = 1.0f;
    c->defenceMultiplier = 1.0f;
    c->characterId = 0;
    c->policy.useA = 1;
    c->policy.useS = 1;
    c->policy.useD = 1;
    c->policy.chargeA = 0;
    c->policy.chargeS = 0;
    c->policy.chargeD = 0;
    c->policy.dangerRows = 6;
    c->policy.garbageWindow = 3.0f;
}
int predefinedCharacterCount(void) {
    return 3;
}
bool characterHasAbilities(int characterId) {
    return characterId == CHARACTER_JIAWEI || characterId == CHARACTER_LISA;
}
void getPredefinedCharacter(int id, CharacterDef *out) {
    defaultCharacter(out, "?");
    if (id == CHARACTER_JIAWEI) {
        snprintf(out->name, sizeof(out->name), "Jiawei");
        out->lookahead = 5;
        out->allowHold = 1;
        out->defenceMultiplier = 1.2f;
        out->damageMultiplier = 0.8f;
        out->staminaMax = 60.0f;
        out->staminaRegen = 60.0f;
        out->garbageInterval = 3.0f;
        out->garbageDrainInterval = 2.5f;
        out->characterId = CHARACTER_JIAWEI;
        out->policy.useA = 1;
        out->policy.useS = 0;
        out->policy.useD = 1;
        out->policy.chargeA = 0;
        out->policy.chargeS = 0;
        out->policy.chargeD = 0;
        out->policy.dangerRows = 6;
        out->policy.garbageWindow = 3.0f;
    }
    if (id == CHARACTER_LISA) {
        snprintf(out->name, sizeof(out->name), "Lisa");
        out->lookahead = 6;
        out->allowHold = 1;
        out->defenceMultiplier = 0.5f;
        out->damageMultiplier = 1.0f;
        out->staminaMax = 100.0f;
        out->staminaRegen = 40.0f;
        out->garbageInterval = 3.0f;
        out->garbageDrainInterval = 5.0f;
        out->characterId = CHARACTER_LISA;
        out->policy.useA = 1;
        out->policy.useS = 1;
        out->policy.useD = 1;
        out->policy.chargeA = 0;
        out->policy.chargeS = 0;
        out->policy.chargeD = 0;
        out->policy.dangerRows = 6;
        out->policy.garbageWindow = 3.0f;
    }
    if (id == CHARACTER_BLANK) {
        // W-230: no abilities, no passives, neutral damage and defence. The pace
        // is the stamina's own: regen / STAMINA_COST = 60 / 20 = 3 PPS sustained,
        // the same cap as Jiawei, with a 60 max so the burst is three pieces.
        snprintf(out->name, sizeof(out->name), "Blank");
        out->lookahead = 5;
        out->allowHold = 1;
        out->defenceMultiplier = 1.0f;
        out->damageMultiplier = 1.0f;
        out->staminaMax = BLANK_STAMINA_MAX;
        out->staminaRegen = BLANK_STAMINA_REGEN;
        out->garbageInterval = 3.0f;
        out->garbageDrainInterval = 4.0f;
        out->characterId = CHARACTER_BLANK;
        out->policy.useA = 0;
        out->policy.useS = 0;
        out->policy.useD = 0;
    }
}
void getAbilityPolicy(int characterId, AbilityPolicy *out) {
    CharacterDef cd;
    getPredefinedCharacter(characterId, &cd);
    if (characterId <= 0 || cd.characterId != characterId) defaultCharacter(&cd, "?");
    *out = cd.policy;
}
int abilityBaseCost(int characterId, int slot) {
    if (characterId == CHARACTER_JIAWEI) {
        if (slot == 2) return ZEN_COST;
        return 0;
    }
    if (characterId == CHARACTER_LISA) {
        if (slot == 0) return FORESIGHT_COST;
        if (slot == 1) return SPIKE_COST;
        if (slot == 2) return CLEANSTACK_COST;
    }
    return 0;
}

static const char *charactersFilePath = CHARACTERS_FILE;

void setCharactersFile(const char *path) {
    charactersFilePath = (path && path[0] != '\0') ? path : CHARACTERS_FILE;
}

int loadCharacters(CharacterDef *out, int max) {
    FILE *f = fopen(charactersFilePath, "r");
    if (!f) return 0;
    int count = 0;
    CharacterDef cur;
    bool inChar = false;
    char line[128];
    while (fgets(line, sizeof(line), f) && count < max) {
        char *nl = strchr(line, '\n');
        if (nl) *nl = '\0';
        if (line[0] == '[' && strstr(line, "character")) {
            if (inChar) out[count++] = cur;
            defaultCharacter(&cur, "?");
            inChar = true;
            continue;
        }
        if (!inChar) continue;
        char *eq = strchr(line, '=');
        if (!eq) continue;
        *eq = '\0';
        const char *key = line;
        const char *val = eq + 1;
        if (strcmp(key, "name") == 0) snprintf(cur.name, sizeof(cur.name), "%s", val);
        else if (strcmp(key, "lookahead") == 0) cur.lookahead = atoi(val);
        else if (strcmp(key, "staminaMax") == 0) cur.staminaMax = (float)atof(val);
        else if (strcmp(key, "staminaRegen") == 0) cur.staminaRegen = (float)atof(val);
        else if (strcmp(key, "garbageInterval") == 0) cur.garbageInterval = (float)atof(val);
        else if (strcmp(key, "garbageDrainInterval") == 0) cur.garbageDrainInterval = (float)atof(val);
        else if (strcmp(key, "allowHold") == 0) cur.allowHold = atoi(val);
        else if (strcmp(key, "damageMultiplier") == 0) cur.damageMultiplier = (float)atof(val);
        else if (strcmp(key, "defenceMultiplier") == 0) cur.defenceMultiplier = (float)atof(val);
        // W-180: legacy parryWindow/parryCounter keys from old characters.txt
        // files fall through and are ignored
        else if (strcmp(key, "characterId") == 0) cur.characterId = atoi(val);
        else if (strcmp(key, "policyUseA") == 0) cur.policy.useA = atoi(val);
        else if (strcmp(key, "policyUseS") == 0) cur.policy.useS = atoi(val);
        else if (strcmp(key, "policyUseD") == 0) cur.policy.useD = atoi(val);
        else if (strcmp(key, "policyChargeA") == 0) cur.policy.chargeA = atoi(val);
        else if (strcmp(key, "policyChargeS") == 0) cur.policy.chargeS = atoi(val);
        else if (strcmp(key, "policyChargeD") == 0) cur.policy.chargeD = atoi(val);
        else if (strcmp(key, "policyDangerRows") == 0) cur.policy.dangerRows = atoi(val);
        else if (strcmp(key, "policyGarbageWindow") == 0) cur.policy.garbageWindow = (float)atof(val);
    }
    if (inChar && count < max) out[count++] = cur;
    fclose(f);
    for (int id = 1; id <= predefinedCharacterCount(); id++) {
        bool found = false;
        for (int i = 0; i < count; i++) if (out[i].characterId == id) { found = true; break; }
        if (!found && count < max) getPredefinedCharacter(id, &out[count++]);
    }
    return count;
}
bool saveCharacters(const CharacterDef *chars, int count) {
    FILE *f = fopen(charactersFilePath, "w");
    if (!f) return false;
    for (int i = 0; i < count; i++) {
        const CharacterDef *c = &chars[i];
        fprintf(f, "[character]\n");
        fprintf(f, "name=%s\n", c->name);
        fprintf(f, "lookahead=%d\n", c->lookahead);
        fprintf(f, "staminaMax=%.2f\n", c->staminaMax);
        fprintf(f, "staminaRegen=%.2f\n", c->staminaRegen);
        fprintf(f, "garbageInterval=%.2f\n", c->garbageInterval);
        fprintf(f, "garbageDrainInterval=%.2f\n", c->garbageDrainInterval);
        fprintf(f, "allowHold=%d\n", c->allowHold);
        fprintf(f, "damageMultiplier=%.4f\n", c->damageMultiplier);
        fprintf(f, "defenceMultiplier=%.4f\n", c->defenceMultiplier);
        fprintf(f, "characterId=%d\n", c->characterId);
        fprintf(f, "policyUseA=%d\n", c->policy.useA);
        fprintf(f, "policyUseS=%d\n", c->policy.useS);
        fprintf(f, "policyUseD=%d\n", c->policy.useD);
        fprintf(f, "policyChargeA=%d\n", c->policy.chargeA);
        fprintf(f, "policyChargeS=%d\n", c->policy.chargeS);
        fprintf(f, "policyChargeD=%d\n", c->policy.chargeD);
        fprintf(f, "policyDangerRows=%d\n", c->policy.dangerRows);
        fprintf(f, "policyGarbageWindow=%.2f\n", c->policy.garbageWindow);
    }
    fclose(f);
    return true;
}
void applyCharacter(GameState *gameState, const CharacterDef *c) {
    gameState->characterId = c->characterId;
    gameState->doubleTBag = (c->characterId == CHARACTER_LISA);
    gameState->cooldownA = gameState->cooldownS = gameState->cooldownD = 0;
    gameState->spikeTimer = 0;
    gameState->lastTSpinAnchorX = -1;
    gameState->abilityCharge = 0;
    gameState->undoCooldown = 0;
    gameState->undoFxActive = false;
    gameState->zoneActive = false;
    gameState->zoneTimer = 0;
    gameState->zoneLines = 0;
    gameState->zenFlashTimer = 0;
    gameState->zenTimer = 0;
    gameState->theoryFxActive = false;
    gameState->theoryFxCount = 0;
    gameState->theoryFxLanded = 0;
    gameState->theoryStallTimer = 0;
    gameState->foresightActive = false;
    gameState->foresightCellCount = 0;
    gameState->foresightLines = 0;
    gameState->hasLastPlaced = false;
    gameState->staminaMax = c->staminaMax;
    gameState->staminaRegen = c->staminaRegen;
    gameState->garbageInterval = c->garbageInterval;
    gameState->garbageDrainInterval = c->garbageDrainInterval;
    gameState->allowHold = c->allowHold;
    gameState->damageMultiplier = c->damageMultiplier;
    gameState->defenceMultiplier = c->defenceMultiplier;
    gameState->stamina = c->staminaMax;
    gameState->garbageTimer = c->garbageInterval;
    setPreviewColSize(gameState->previewCol, c->lookahead);
    layoutPreviewCol(gameState->previewCol, gameState->settings);
    layoutHold(gameState->hold, gameState->settings);
}
static const char *JIAWEI_LORE =
    "Jiawei, Archivist of Stillness - a battle-mage who weaponizes patience.";
static const char *JIAWEI_ABILITY[4] = {
    "A - Undo (free, 10s cooldown): rewinds time, reverting your last placed piece.",
    "S - Forget the Theory (passive): 3 random pieces crash onto your board; no placing for 0.5s.",
    "D - Zen (42 charge): 20s of stillness - cleared lines sink to the bottom, then all release at once.",
    "Passive: every 30s his grimoire grows - +0.05 damage & defence, forever."
};
static const char *LISA_LORE =
    "Lisa, Librarian of Last Chances - a battle-mage who duels with foresight.";
static const char *LISA_ABILITY[4] = {
    "A - Foresight (5 charge, 30s cooldown): outlines a t-spin clear on your own board.",
    "S - Spike (12 charge, 20s cooldown): 1.5x attack on t-spin clears for 3s.",
    "D - Clean Stacking (30 charge, 120s cooldown): resets the board; your piece queue is kept.",
    "Passive: after the first 3 bags, the bag becomes an 8-bag with an extra T.\n"
    "Passive: consecutive t-spins in the same column grant +3 charge."
};
static const char *BLANK_LORE =
    "Blank, Keeper of the Plain Page - a duelist with no tricks, only the stack.";
static const char *BLANK_ABILITY[4] = {
    "A - No ability (passive): no abilities, pure stacking.",
    "S - No ability (passive): nothing to cast and nothing to forget.",
    "D - No ability (passive): just you, the queue and the stack.",
    "Passive: none - an even 1.0x damage and defence, 3 pieces a second."
};
const char *characterLore(int characterId) {
    switch (characterId) {
        case CHARACTER_JIAWEI: return JIAWEI_LORE;
        case CHARACTER_LISA:   return LISA_LORE;
        case CHARACTER_BLANK:  return BLANK_LORE;
        default: return NULL;
    }
}
const char *characterAbilityDesc(int characterId, int slot) {
    if (slot < 0 || slot > 3) return NULL;
    switch (characterId) {
        case CHARACTER_JIAWEI: return JIAWEI_ABILITY[slot];
        case CHARACTER_LISA:   return LISA_ABILITY[slot];
        case CHARACTER_BLANK:  return BLANK_ABILITY[slot];
        default: return NULL;
    }
}
// "A - Undo (free, 10s cooldown): rewinds ..." -> name "Undo", meta "free, 10s
// cooldown", effect "rewinds ...". The character select cards read these, so the
// description strings above stay the one place an ability is written down.
bool abilityDescParts(const char *desc, char *name, int nameSize, char *meta, int metaSize,
                      const char **effect) {
    if (desc == NULL) return false;
    const char *dash = strstr(desc, " - ");
    const char *open = dash ? strstr(dash, " (") : NULL;
    const char *close = open ? strstr(open, "): ") : NULL;
    if (dash == NULL || open == NULL || close == NULL) return false;
    const char *n0 = dash + 3;
    snprintf(name, (size_t)nameSize, "%.*s", (int)(open - n0), n0);
    snprintf(meta, (size_t)metaSize, "%.*s", (int)(close - (open + 2)), open + 2);
    *effect = close + 3;
    return true;
}
// Line `index` of a character's passive text without its "Passive: " prefix.
bool characterPassiveLine(int characterId, int index, char *out, int outSize) {
    const char *p = characterAbilityDesc(characterId, 3);
    if (p == NULL || index < 0) return false;
    for (int i = 0; i < index; i++) {
        p = strchr(p, '\n');
        if (p == NULL) return false;
        p++;
    }
    if (*p == '\0') return false;
    if (strncmp(p, "Passive: ", 9) == 0) p += 9;
    const char *nl = strchr(p, '\n');
    int len = nl ? (int)(nl - p) : (int)strlen(p);
    snprintf(out, (size_t)outSize, "%.*s", len, p);
    return true;
}
