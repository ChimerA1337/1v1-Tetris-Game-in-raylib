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
    c->damageMultiplier = 1.0f;  // existing saves without these lines load as 1.0
    c->defenceMultiplier = 1.0f;
    c->characterId = 0;
}

int predefinedCharacterCount(void) {
    return 2;
}

// Roster of predefined characters. Jiawei: artist type — one passive
// (Zen State), two basics (Undo on A, Forget the Theory passive on S) and
// an ultimate (Zen zone on D).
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
        out->garbageInterval = 5.0f;
        out->garbageDrainInterval = 2.5f;
        out->characterId = CHARACTER_JIAWEI;
    }
    if (id == CHARACTER_LISA) {
        snprintf(out->name, sizeof(out->name), "Lisa");
        out->lookahead = 6;
        out->allowHold = 1;
        out->defenceMultiplier = 0.5f;
        out->damageMultiplier = 1.0f;
        out->staminaMax = 100.0f;
        out->staminaRegen = 40.0f;
        out->garbageInterval = 7.0f;
        out->garbageDrainInterval = 5.0f;
        out->characterId = CHARACTER_LISA;
    }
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
        else if (strcmp(key, "characterId") == 0) cur.characterId = atoi(val);
    }
    if (inChar && count < max) out[count++] = cur;
    fclose(f);
    // make sure every predefined character is present in the list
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
    }
    fclose(f);
    return true;
}

void applyCharacter(GameState *gameState, const CharacterDef *c) {
    gameState->characterId = c->characterId;
    gameState->doubleTBag = (c->characterId == CHARACTER_LISA);
    gameState->cooldownA = gameState->cooldownS = gameState->cooldownD = 0;
    gameState->spikeTimer = 0;
    gameState->tSwapActive = false;
    gameState->tSwapStoredType = -1;
    gameState->pendingStoredType = -1;
    gameState->lastTSpinAnchorX = -1;
    gameState->abilityCharge = 0;
    gameState->undoCooldown = 0;
    gameState->undoFxActive = false;
    gameState->zoneActive = false;
    gameState->zoneTimer = 0;
    gameState->zoneLines = 0;
    gameState->zoneRestRowCount = 0;
    gameState->zenFlashTimer = 0;
    gameState->zenTimer = 0;
    gameState->theoryFxActive = false;
    gameState->theoryFxCount = 0;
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
    // the preview bar only has as many boxes as the lookahead piece count
    setPreviewColSize(gameState->previewCol, c->lookahead);
    layoutPreviewCol(gameState->previewCol, gameState->settings);
    layoutHold(gameState->hold, gameState->settings);
}

// Ability explanations shown on the character page for predefined characters.
static const char *JIAWEI_DESC =
    "Zen artist - grows stronger the longer the game goes.\n"
    "Passive: +0.05 attack & defence every 30 seconds.\n"
    "A - Undo (free, 10s cooldown): reverts the last piece you placed.\n"
    "S - Forget the Theory (passive): 3 random pieces drop in at the start of each game.\n"
    "D - Zen (70 charge): 20s zone - cleared lines rest on the board, then all detonate at once.";
static const char *LISA_DESC =
    "Librarian - clean 6-3 stacker who lives for t-spins.\n"
    "Passive: after the first 3 bags, the randomizer becomes an 8-bag with an extra T.\n"
    "A - T-Piece (10 charge, 20s cooldown): swap the current piece for a T; the old piece returns after.\n"
    "S - Spike (20 charge, 20s cooldown): 1.5x attack on t-spin clears for 3 seconds.\n"
    "D - Clean Stacking (50 charge, 120s cooldown): reset board + randomizer (first piece is an I).\n"
    "Passive: consecutive t-spins in the same column grant +3 charge.";

const char *characterDescription(int characterId) {
    switch (characterId) {
        case CHARACTER_JIAWEI: return JIAWEI_DESC;
        case CHARACTER_LISA:   return LISA_DESC;
        default: return NULL;
    }
}
