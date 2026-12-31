#include "shared/spells.h"
#include "shared/characters.h"
#include "model/gameState.h"
#include "model/tetorisuLogic.h"
#include "shared/audio.h"
#include "raylib.h"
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
// W-490: `sfx=` may list variants ("a.wav,b.wav,c.wav"). Each play picks one
// at random, never the same one twice in a row for that list. Returns the
// variant count and copies the pick into out ("" when the list is empty).
#define SPELL_VARIANT_MAX 8
#define SPELL_LAST_SLOTS 32
static struct { unsigned hash; int last; } g_lastVariant[SPELL_LAST_SLOTS];
static unsigned spellListHash(const char *s) {
    unsigned h = 2166136261u;
    for (; *s; s++) h = (h ^ (unsigned char)*s) * 16777619u;
    return h;
}
int spellVariantCount(const char *list) {
    if (list == NULL) return 0;
    int n = 0;
    const char *p = list;
    while (*p && n < SPELL_VARIANT_MAX) {
        while (*p == ',' || *p == ' ') p++;
        if (!*p) break;
        n++;
        while (*p && *p != ',') p++;
    }
    return n;
}
static void spellVariantAt(const char *list, int index, char *out, size_t cap) {
    out[0] = '\0';
    int i = 0;
    const char *p = list;
    while (*p) {
        while (*p == ',' || *p == ' ') p++;
        if (!*p) break;
        const char *s = p;
        while (*p && *p != ',') p++;
        const char *e = p;
        while (e > s && e[-1] == ' ') e--;
        if (i++ == index) {
            size_t n = (size_t)(e - s);
            if (n >= cap) n = cap - 1;
            memcpy(out, s, n);
            out[n] = '\0';
            return;
        }
    }
}
int spellPickVariant(const char *list, char *out, size_t cap) {
    if (out == NULL || cap == 0) return 0;
    out[0] = '\0';
    int n = spellVariantCount(list);
    if (n == 0) return 0;
    unsigned h = spellListHash(list);
    int slot = (int)(h % SPELL_LAST_SLOTS);
    int last = g_lastVariant[slot].hash == h ? g_lastVariant[slot].last : -1;
    int pick = GetRandomValue(0, n - 1);
    if (n > 1 && pick == last) pick = (pick + 1 + GetRandomValue(0, n - 2)) % n;
    g_lastVariant[slot].hash = h;
    g_lastVariant[slot].last = pick;
    spellVariantAt(list, pick, out, cap);
    return n;
}
// W-491: numbered drop-ins. An sfx entry "x.wav" plays from x_1.wav..x_8.wav
// when any of those exist in data/sounds, else from x.wav itself. The result
// is cached per list, so new numbered files only need a rebuild, no code.
#define SPELL_POOL_SLOTS 32
static struct { unsigned hash; bool used; char pool[SPELL_SFX_LEN]; } g_pools[SPELL_POOL_SLOTS];
static void spellAppend(char *out, size_t cap, const char *name) {
    size_t len = strlen(out), n = strlen(name);
    if (len + n + 2 > cap) return;
    if (len > 0) out[len++] = ',';
    memcpy(out + len, name, n + 1);
}
static void spellExpandEntry(const char *entry, char *out, size_t cap) {
    char stem[SPELL_SFX_LEN];
    snprintf(stem, sizeof(stem), "%s", entry);
    size_t n = strlen(stem);
    if (n > 4 && strcmp(stem + n - 4, ".wav") == 0) stem[n - 4] = '\0';
    bool any = false;
    for (int i = 1; i <= SPELL_VARIANT_MAX; i++) {
        char name[SPELL_SFX_LEN + 8], path[SPELL_SFX_LEN + 24];
        snprintf(name, sizeof(name), "%s_%d.wav", stem, i);
        snprintf(path, sizeof(path), "data/sounds/%s", name);
        if (FileExists(path)) { spellAppend(out, cap, name); any = true; }
    }
    if (!any) {
        char path[SPELL_SFX_LEN + 16];
        snprintf(path, sizeof(path), "data/sounds/%s", entry);
        if (FileExists(path)) spellAppend(out, cap, entry);
    }
}
const char *spellVoicePool(const char *list) {
    if (list == NULL || list[0] == '\0') return "";
    unsigned h = spellListHash(list);
    int slot = (int)(h % SPELL_POOL_SLOTS);
    if (g_pools[slot].used && g_pools[slot].hash == h) return g_pools[slot].pool;
    char *out = g_pools[slot].pool;
    out[0] = '\0';
    int count = spellVariantCount(list);
    for (int i = 0; i < count; i++) {
        char entry[SPELL_SFX_LEN];
        spellVariantAt(list, i, entry, sizeof(entry));
        spellExpandEntry(entry, out, SPELL_SFX_LEN);
    }
    g_pools[slot].hash = h;
    g_pools[slot].used = true;
    return out;
}
static bool spellPlayPool(const char *list) {
    const char *pool = spellVoicePool(list);
    if (pool[0] == '\0') return false;
    char file[SPELL_SFX_LEN];
    if (spellPickVariant(pool, file, sizeof(file)) == 0) return false;
    playSpellSfx(file);
    return true;
}
// The sfx list for an event: its spells.txt row, else spell_c<id>_<event>.wav
static void spellEventSfx(int characterId, const char *event, char *out, size_t cap) {
    SpellDef spell;
    if (findSpell(characterId, event, &spell) && spell.sfx[0] != '\0')
        snprintf(out, cap, "%s", spell.sfx);
    else
        snprintf(out, cap, "spell_c%d_%s.wav", characterId, event);
}
void spellYell(GameState *gameState, const char *event) {
    spellYellVoice(gameState, event, NULL);
}
void spellYellVoice(GameState *gameState, const char *event, const char *voiceEvent) {
    if (gameState == NULL || !characterHasAbilities(gameState->characterId) || event == NULL) return;
    SpellDef spell;
    if (!findSpell(gameState->characterId, event, &spell)) return;
    setActionText(gameState, spell.spellName);
    gameState->actionTextRarity = spellRarityIndex(spell.rarity);
    if (!spellVoicesOn()) return;  // W-275: voice only; the callout above always shows
    if (voiceEvent != NULL && spellVoiceLine(gameState, voiceEvent)) return;  // W-491: e.g. big_attack
    spellPlayPool(spell.sfx);
}
bool spellVoiceLine(GameState *gameState, const char *event) {
    if (gameState == NULL || event == NULL || !characterHasAbilities(gameState->characterId)) return false;
    if (!spellVoicesOn()) return false;
    char list[SPELL_SFX_LEN];
    spellEventSfx(gameState->characterId, event, list, sizeof(list));
    return spellPlayPool(list);
}
