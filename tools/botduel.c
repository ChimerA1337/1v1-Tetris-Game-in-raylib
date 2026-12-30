// Headless bot-vs-bot harness: no window, no audio device, seeded games.
// Build: tools/botduel.sh (or see the gcc line there). Usage:
//   botduel roundrobin <difficulty> <gamesPerPair> [jobs]   preset vs preset, same difficulty
//   botduel ladder <gamesPerPair> [jobs]                     each step vs the step below, presets rotated
//   botduel pair <presetA> <diffA> <presetB> <diffB> <games> [jobs]
//   botduel chars <preset> <difficulty> <games> [jobs]        None vs Jiawei vs Lisa, same preset and step
//   botduel solo <preset> <difficulty> <pieces> <seeds>       one bot, no garbage: clean-board efficiency
//   botduel stamina                                           sustained PPS under stamina, per character
// Every table also prints per-bot stats: attack per piece and per minute (sent
// after cancelling, and raw attack before it), ability charge gained per minute,
// T-spins, perfect clears and perfect clears at displayed combo PC_BLOWUP_COMBO+,
// dig clears, and (W-341) the average stack height and garbage rows on the board
// after each piece and the share of games topped out.
// Every pairing plays half its games with the seats swapped. A game ends when a
// board tops out, or at MAX_GAME_SECONDS of game time: a timeout goes to the side
// with more raw attack (an equal count is a draw, half a win each).
// W-361: games are versus games, with the incense fuse and the festival finale
// (from 2:00 the attack multiplier climbs, from 3:00 rows rise), so nearly
// every game ends by a top-out. The timeout is now a backstop at 8:00; the
// tables also count the games that ended by a top-out before 5:00 (the old
// timeout) and the fuse locks (0 in normal play: the bots beat their fuse).
// BOTDUEL_NOFINALE=1 plays without the finale, the rules before W-361.
#include "model/gameState.h"
#include "model/bot.h"
#include "model/botplan.h"
#include "model/tetorisuLogic.h"
#include "model/lineSends.h"
#include "model/combat.h"
#include "model/surge.h"
#include "model/garbageClear.h"
#include "model/abilities.h"
#include "model/fuse.h"
#include "model/finale.h"
#include "model/replay.h"
#include "model/minos.h"
#include "view/preview.h"
#include "shared/characters.h"
#include "shared/definitions.h"
#include "shared/spells.h"
#include "view/block.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>

#define FRAME_DT (1.0f / 60.0f)
#define MAX_GAME_SECONDS 480.0f
#define OLD_TIMEOUT_SECONDS 300.0f   // the timeout before the finale (W-361)
#define MAX_JOBS 32

// character -1 = the playstyle's own fixed character (W-181)
typedef struct { int preset, difficulty, character; } BotSpec;
typedef struct {
    int pieces, sent, attack, openers, tspins, pcs, pcsBlowup, maxCombo, casts;
    float charge;
    int clears, digClears, digAttack, attackTotal;   // W-331: clears that took garbage rows
    long stackSum;   // W-341: the stack height (rows) after each placement, summed
    long garbageSum; // W-341: the garbage rows on the board after each placement, summed
    int deaths;      // W-341: 1 when this side topped out
    int fuseLocks;   // W-360: pieces the incense fuse locked
} SideStats;
typedef struct {
    int task;       // index of the pairing
    int winner;     // 0 = first spec of the pairing, 1 = second, 2 = draw
    float seconds;
    int timeout;
    int earlyTopOut; // W-361: a top-out before OLD_TIMEOUT_SECONDS
    SideStats side[2];
} GameResult;

static FILE *g_out;

// Tuning aid: BOTDUEL_W<preset>="attack=3,holes=-9" overrides that preset's
// weights for this run, and BOTDUEL_ALL="mistakeRate=0" overrides every bot (the
// shipped presets live in src/model/bot.c). Skill fields: garbageReaction,
// mistakeRate.
static void applyOverrideString(BotWeights *w, const char *env);
static void applyOverrides(BotWeights *w, int preset) {
    char key[32];
    snprintf(key, sizeof(key), "BOTDUEL_W%d", preset);
    applyOverrideString(w, getenv("BOTDUEL_ALL"));
    applyOverrideString(w, getenv(key));
}
static void applyOverrideString(BotWeights *w, const char *env) {
    if (env == NULL) return;
    char buf[512];
    snprintf(buf, sizeof(buf), "%s", env);
    for (char *tok = strtok(buf, ","); tok != NULL; tok = strtok(NULL, ",")) {
        char *eq = strchr(tok, '=');
        if (eq == NULL) continue;
        *eq = '\0';
        double v = atof(eq + 1);
        struct { const char *name; double *field; } map[] = {
            { "landingHeight", &w->landingHeight }, { "linesCleared", &w->linesCleared },
            { "rowTransitions", &w->rowTransitions }, { "colTransitions", &w->colTransitions },
            { "holes", &w->holes }, { "wellSums", &w->wellSums }, { "bumpiness", &w->bumpiness },
            { "tSpin", &w->tSpin }, { "tetorisu", &w->tetorisu }, { "perfectClear", &w->perfectClear },
            { "combo", &w->combo }, { "attack", &w->attack }, { "tSlot", &w->tSlot },
        };
        bool found = false;
        for (size_t i = 0; i < sizeof(map) / sizeof(map[0]); i++)
            if (strcmp(tok, map[i].name) == 0) { *map[i].field = v; found = true; }
        if (strcmp(tok, "strategy") == 0) { w->strategy = (int)v; found = true; }
        if (strcmp(tok, "garbageReaction") == 0) { w->garbageReaction = v; found = true; }
        if (strcmp(tok, "mistakeRate") == 0) { w->mistakeRate = v; found = true; }
        if (!found) fprintf(stderr, "unknown weight %s\n", tok);
    }
}
static GameState *makeBot(BotSpec spec) {
    GameState *gs = createGameState();
    gs->botMode = 2;
    applyBotPreset(gs, spec.preset);
    applyBotDifficulty(gs, spec.difficulty);
    applyOverrides(&gs->botWeights, spec.preset);
    BotWeights w = gs->botWeights;
    configureBotState(gs, &w, spec.character >= 0 ? spec.character : botPresetCharacter(spec.preset));
    if (getenv("BOTDUEL_NOFINALE")) gs->finale.enabled = false;
    return gs;
}

static void seedGame(GameState *gs, unsigned seed) {
    resetGame(gs);
    replaySeedBags(gs, seed);
    freeMino(gs->mino);
    freeMino(gs->ghostMino);
    gs->mino = NULL;
    gs->ghostMino = NULL;
    spawnMinoNoDelete(gs);
    spawnGhostMinoNoDelete(gs);
    // resetGame seeds rand() from the clock and then rolls Jiawei's "Forget the
    // theory" opening pieces; roll them again from the game seed.
    if (gs->characterId == CHARACTER_JIAWEI) {
        gs->theoryFxCount = 0;
        gs->theoryFxActive = false;
        applyForgetTheTheory(gs);
    }
    updatePreviewCol(gs->previewCol, gs->bags);
    gs->countdown = 0;
}

// Rows from the floor to the highest filled cell.
static int stackHeight(GameState *s) {
    Board *b = s->boards->leftBoard;
    for (int y = 0; y < b->yBlocks; y++)
        for (int x = 0; x < b->xBlocks; x++)
            if (getBlock(b, x, y)->occupied) return b->yBlocks - y;
    return 0;
}
static int garbageRowsOnBoard(GameState *s) {
    Board *b = s->boards->leftBoard;
    int n = 0;
    for (int y = 0; y < b->yBlocks; y++) n += rowIsGarbage(b, y);
    return n;
}
static bool boardEmpty(GameState *s) {
    Board *b = s->boards->leftBoard;
    for (int x = 0; x < b->xBlocks; x++)
        for (int y = 0; y < b->yBlocks; y++)
            if (getBlock(b, x, y)->occupied) return false;
    return true;
}
// A full T-spin clear reads "t-spin ..." (no "mini"). A character's clear text
// is replaced by its spell yell, so for them the "tspin" spell name counts too
// (that event also fires on the rare full S/Z/L/J/I spin).
static bool isFullTSpinText(const GameState *s) {
    if (strstr(s->actionText, "t-spin") != NULL && strstr(s->actionText, "mini") == NULL) return true;
    SpellDef spell;
    return s->characterId > 0 && findSpell(s->characterId, "tspin", &spell) &&
           strcmp(s->actionText, spell.spellName) == 0;
}
// One frame of one bot, in main.c's order: abilities and combat, the paced
// tick (gated on stamina like the real game), stamina regen, garbage timer.
static void stepSide(GameState *s, float *timer, bool bothAlive, SideStats *st) {
    float dt = FRAME_DT;
    float chargeBefore = s->abilityCharge;
    tickCharacterAbilities(s, dt);
    tickCombat(s, dt);
    float interval = botPaceInterval(s);
    *timer += dt;
    if (*timer > interval) *timer = interval;
    // W-360: as in main.c, a low fuse makes the bot place ahead of its pace
    if (bothAlive && (*timer >= interval || fuseUrgent(s)) && botHasStamina(s)) {
        *timer = *timer >= interval ? *timer - interval : 0.0f;
        int cleared = s->linesCleared, sentBefore = s->linesSent, pendingBefore = s->linesToRecieve;
        int piecesBefore = s->piecesPlaced;
        botTickAuto(s);
        if (st != NULL && s->piecesPlaced > piecesBefore) {
            st->stackSum += stackHeight(s);
            st->garbageSum += garbageRowsOnBoard(s);
        }
        if (st != NULL) {
            int cancelled = pendingBefore - s->linesToRecieve;
            st->attack += (s->linesSent - sentBefore) + (cancelled > 0 ? cancelled : 0);
        }
        if (st != NULL && s->linesCleared > cleared) {
            st->clears++;
            if (isFullTSpinText(s)) st->tspins++;
            if (boardEmpty(s)) {
                st->pcs++;
                if (s->combo >= PC_BLOWUP_COMBO) st->pcsBlowup++;
            }
            if (s->combo > st->maxCombo) st->maxCombo = s->combo;
        }
    }
    if (st != NULL) {
        float d = s->abilityCharge - chargeBefore;
        if (d > 0) st->charge += d;
        else if (d < -1.0f) st->casts++;
    }
    if (s->dead) return;
    s->stamina += s->staminaRegen * dt;
    if (s->stamina > s->staminaMax) s->stamina = s->staminaMax;
    bool pending = s->linesToRecieve > 0;
    tickGarbageTimer(s, dt);
    if (pending && s->garbageTimer <= 0) {
        s->garbageTimer = s->garbageInterval;
        recieveLines(s);
    }
    if (bothAlive) {
        fuseTick(s, dt, false);
        // both sides' clocks run together, so each reads its own
        finaleAdvance(s, s->elapsedTime, false);
    }
    s->elapsedTime += dt;
}

static GameResult playGame(BotSpec first, BotSpec second, bool swapSeats, unsigned seed) {
    BotSpec seat[2] = { swapSeats ? second : first, swapSeats ? first : second };
    GameState *g[2] = { makeBot(seat[0]), makeBot(seat[1]) };
    seedGame(g[0], seed);
    seedGame(g[1], seed);
    srand(seed * 2654435761u + 1);
    float timer[2] = { 0, 0 };
    int lastSent[2] = { 0, 0 };
    int lastSurge[2] = { g[0]->surgeSerial, g[1]->surgeSerial };
    SideStats st[2];
    memset(st, 0, sizeof(st));
    float t = 0;
    while (t < MAX_GAME_SECONDS && !g[0]->dead && !g[1]->dead) {
        bool alive = !g[0]->dead && !g[1]->dead;
        stepSide(g[0], &timer[0], alive, &st[0]);
        alive = !g[0]->dead && !g[1]->dead;
        stepSide(g[1], &timer[1], alive, &st[1]);
        for (int i = 0; i < 2; i++) {
            int d = g[i]->linesSent - lastSent[i];
            lastSent[i] = g[i]->linesSent;
            deliverAttack(g[i], g[1 - i], d, &lastSurge[i]);
        }
        t += FRAME_DT;
    }
    // A timeout goes to the side that attacked more (raw attack, cancels
    // included); equal attack is a draw.
    int seatWinner = g[0]->dead && !g[1]->dead ? 1 : g[1]->dead && !g[0]->dead ? 0 : 2;
    bool timeout = seatWinner == 2 && !g[0]->dead && !g[1]->dead;
    if (timeout && st[0].attack != st[1].attack) seatWinner = st[0].attack > st[1].attack ? 0 : 1;
    GameResult r;
    memset(&r, 0, sizeof(r));
    r.seconds = t;
    for (int i = 0; i < 2; i++) {
        int spec = swapSeats ? 1 - i : i;
        r.side[spec] = st[i];
        r.side[spec].pieces = g[i]->piecesPlaced;
        r.side[spec].sent = g[i]->linesSent;
        r.side[spec].digClears = g[i]->garbageClears;
        r.side[spec].digAttack = g[i]->garbageClearAttack;
        r.side[spec].attackTotal = g[i]->attackTotal;
        r.side[spec].deaths = g[i]->dead ? 1 : 0;
        r.side[spec].fuseLocks = g[i]->fuse.locks;
        BotPlanStats ps = botPlanStats(g[i]);
        r.side[spec].openers = ps.openersDone + ps.dpcDone;   // book openers + DPC loops completed
        if (getenv("BOTDUEL_PLANDEBUG")) fprintf(stderr, "seat %d: started %d done %d dpc %d planned %d pcs %d fallbacks %d\n", i, ps.openersStarted, ps.openersDone, ps.dpcDone, ps.plannedPieces, ps.pcSolved, ps.fallbacks);
    }
    r.winner = seatWinner == 2 ? 2 : (swapSeats ? 1 - seatWinner : seatWinner);
    r.timeout = timeout;
    r.earlyTopOut = !timeout && t < OLD_TIMEOUT_SECONDS;
    freeGameState(g[0]);
    freeGameState(g[1]);
    return r;
}

typedef struct { BotSpec a, b; } Pairing;

// Plays games over all pairings with `jobs` forked workers; results[task] is
// filled with totals. Game i of a pairing uses seed base + i and swaps seats on odd i.
typedef struct {
    long pieces, sent, attack, openers, tspins, pcs, pcsBlowup, casts;
    int maxCombo;
    double charge;
    long clears, digClears, digAttack, attackTotal;
    long stackSum, garbageSum, deaths, fuseLocks;
} SideTally;
typedef struct {
    double winsA, winsB;
    int draws, games, timeouts, earlyTopOuts;
    double seconds;
    SideTally side[2];
} Tally;
static void addSide(SideTally *t, const SideStats *s) {
    t->pieces += s->pieces; t->sent += s->sent; t->tspins += s->tspins;
    t->attack += s->attack; t->openers += s->openers;
    t->pcs += s->pcs; t->pcsBlowup += s->pcsBlowup; t->casts += s->casts;
    t->charge += s->charge;
    t->clears += s->clears; t->digClears += s->digClears;
    t->digAttack += s->digAttack; t->attackTotal += s->attackTotal;
    t->stackSum += s->stackSum;
    t->garbageSum += s->garbageSum;
    t->deaths += s->deaths;
    t->fuseLocks += s->fuseLocks;
    if (s->maxCombo > t->maxCombo) t->maxCombo = s->maxCombo;
}

static void runPairings(const Pairing *pairs, int nPairs, int gamesPerPair, int jobs, unsigned baseSeed, Tally *tally) {
    memset(tally, 0, sizeof(Tally) * nPairs);
    int total = nPairs * gamesPerPair;
    if (jobs < 1) jobs = 1;
    if (jobs > MAX_JOBS) jobs = MAX_JOBS;
    int fds[MAX_JOBS][2];
    pid_t pids[MAX_JOBS];
    for (int j = 0; j < jobs; j++) {
        if (pipe(fds[j]) != 0) { perror("pipe"); exit(1); }
        pids[j] = fork();
        if (pids[j] == 0) {
            close(fds[j][0]);
            for (int k = j; k < total; k += jobs) {
                int task = k / gamesPerPair, i = k % gamesPerPair;
                GameResult r = playGame(pairs[task].a, pairs[task].b, i % 2 == 1, baseSeed + (unsigned)(i / 2) * 7919u);
                r.task = task;
                if (write(fds[j][1], &r, sizeof(r)) != (ssize_t)sizeof(r)) _exit(2);
            }
            close(fds[j][1]);
            _exit(0);
        }
        close(fds[j][1]);
    }
    for (int j = 0; j < jobs; j++) {
        GameResult r;
        while (read(fds[j][0], &r, sizeof(r)) == (ssize_t)sizeof(r)) {
            Tally *t = &tally[r.task];
            t->games++;
            t->timeouts += r.timeout;
            t->earlyTopOuts += r.earlyTopOut;
            t->seconds += r.seconds;
            addSide(&t->side[0], &r.side[0]);
            addSide(&t->side[1], &r.side[1]);
            if (r.winner == 0) t->winsA += 1;
            else if (r.winner == 1) t->winsB += 1;
            else { t->draws++; t->winsA += 0.5; t->winsB += 0.5; }
        }
        close(fds[j][0]);
        waitpid(pids[j], NULL, 0);
    }
}

// Per-bot totals over every game it played; seconds = summed game length.
static void printStats(const char *name, const SideTally *t, double seconds, int games) {
    double minutes = seconds / 60.0;
    fprintf(g_out, "| %s | %.2f | %.3f | %.3f | %.1f | %.1f | %.2f | %.2f | %ld | %ld | %ld | %d | %.1f | %.1f | %.1f | %.1f | %.0f |\n", name,
            t->pieces / seconds, t->pieces ? (double)t->attack / t->pieces : 0.0,
            t->pieces ? (double)t->sent / t->pieces : 0.0, t->attack / minutes, t->charge / minutes,
            (double)t->tspins / games, (double)t->openers / games, t->pcs, t->pcsBlowup, t->casts, t->maxCombo,
            t->clears ? 100.0 * t->digClears / t->clears : 0.0,
            t->attackTotal ? 100.0 * t->digAttack / t->attackTotal : 0.0,
            t->pieces ? (double)t->stackSum / t->pieces : 0.0,
            t->pieces ? (double)t->garbageSum / t->pieces : 0.0, games ? 100.0 * t->deaths / games : 0.0);
}
static void printStatsHeader(void) {
    fprintf(g_out, "| bot | PPS | attack/piece | sent/piece | attack/min | charge/min | T-spins/game | openers done/game | PCs | PCs at combo %d+ | casts | max combo | dig clears %% | attack from dig %% | avg stack | avg garbage rows | top-outs %% |\n"
                   "|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|\n", PC_BLOWUP_COMBO);
}
static void mergeSide(SideTally *into, const SideTally *t) {
    into->pieces += t->pieces; into->sent += t->sent; into->tspins += t->tspins;
    into->attack += t->attack; into->openers += t->openers;
    into->pcs += t->pcs; into->pcsBlowup += t->pcsBlowup; into->casts += t->casts;
    into->charge += t->charge;
    into->clears += t->clears; into->digClears += t->digClears;
    into->digAttack += t->digAttack; into->attackTotal += t->attackTotal;
    into->stackSum += t->stackSum;
    into->garbageSum += t->garbageSum;
    into->deaths += t->deaths;
    into->fuseLocks += t->fuseLocks;
    if (t->maxCombo > into->maxCombo) into->maxCombo = t->maxCombo;
}
static void roundRobin(int difficulty, int games, int jobs) {
    int n = botPresetCount();
    Pairing pairs[64];
    int np = 0;
    for (int i = 0; i < n; i++)
        for (int j = i + 1; j < n; j++)
            pairs[np++] = (Pairing){ { i, difficulty, -1 }, { j, difficulty, -1 } };
    Tally tally[64];
    runPairings(pairs, np, games, jobs, 1000u + (unsigned)difficulty, tally);
    double win[16][16] = {{0}}, overall[16] = {0};
    for (int k = 0; k < np; k++) {
        int i = pairs[k].a.preset, j = pairs[k].b.preset;
        win[i][j] = 100.0 * tally[k].winsA / tally[k].games;
        win[j][i] = 100.0 * tally[k].winsB / tally[k].games;
        overall[i] += win[i][j] / (n - 1);
        overall[j] += win[j][i] / (n - 1);
    }
    fprintf(g_out, "round robin at %s (%.2f PPS sustained), %d games per pair; cell = row's win %% vs column\n",
            botDifficultyName(difficulty), botDifficultyPps(difficulty, STAMINA_REGEN), games);
    fprintf(g_out, "| vs |");
    for (int j = 0; j < n; j++) fprintf(g_out, " %s |", botPresetName(j));
    fprintf(g_out, " overall |\n|---|");
    for (int j = 0; j <= n; j++) fprintf(g_out, "---|");
    fprintf(g_out, "\n");
    for (int i = 0; i < n; i++) {
        fprintf(g_out, "| %s |", botPresetName(i));
        for (int j = 0; j < n; j++) {
            if (i == j) fprintf(g_out, " - |");
            else fprintf(g_out, " %.0f |", win[i][j]);
        }
        fprintf(g_out, " %.0f |\n", overall[i]);
    }
    int draws = 0, totalGames = 0, timeouts = 0, early = 0;
    long fuseLocks = 0;
    double secs = 0, presetSecs[16] = {0};
    int presetGames[16] = {0};
    SideTally per[16];
    memset(per, 0, sizeof(per));
    for (int k = 0; k < np; k++) {
        draws += tally[k].draws;
        timeouts += tally[k].timeouts;
        early += tally[k].earlyTopOuts;
        fuseLocks += tally[k].side[0].fuseLocks + tally[k].side[1].fuseLocks;
        totalGames += tally[k].games;
        secs += tally[k].seconds;
        int a = pairs[k].a.preset, b = pairs[k].b.preset;
        mergeSide(&per[a], &tally[k].side[0]);
        mergeSide(&per[b], &tally[k].side[1]);
        presetSecs[a] += tally[k].seconds; presetSecs[b] += tally[k].seconds;
        presetGames[a] += tally[k].games; presetGames[b] += tally[k].games;
    }
    fprintf(g_out, "games %d, timeouts %d at %.0f s (decided by raw attack), draws %d, mean length %.1f s\n",
            totalGames, timeouts, MAX_GAME_SECONDS, draws, secs / totalGames);
    fprintf(g_out, "ended by a top-out before %.0f s: %d of %d (%.0f%%); fuse locks: %ld\n\n",
            OLD_TIMEOUT_SECONDS, early, totalGames, 100.0 * early / totalGames, fuseLocks);
    printStatsHeader();
    for (int i = 0; i < n; i++) printStats(botPresetName(i), &per[i], presetSecs[i], presetGames[i]);
}
static void characters(int preset, int difficulty, int games, int jobs) {
    const char *names[3] = { "None", "Jiawei", "Lisa" };
    Pairing pairs[3] = {
        { { preset, difficulty, 0 }, { preset, difficulty, CHARACTER_JIAWEI } },
        { { preset, difficulty, 0 }, { preset, difficulty, CHARACTER_LISA } },
        { { preset, difficulty, CHARACTER_JIAWEI }, { preset, difficulty, CHARACTER_LISA } },
    };
    int idx[3][2] = { { 0, 1 }, { 0, 2 }, { 1, 2 } };
    Tally tally[3];
    runPairings(pairs, 3, games, jobs, 3000u + (unsigned)difficulty, tally);
    fprintf(g_out, "characters, all %s at %s, %d games per pair; cell = row's win %% vs column\n",
            botPresetName(preset), botDifficultyName(difficulty), games);
    double win[3][3] = {{0}};
    SideTally per[3];
    memset(per, 0, sizeof(per));
    double secs[3] = {0};
    int gcount[3] = {0};
    for (int k = 0; k < 3; k++) {
        int a = idx[k][0], b = idx[k][1];
        win[a][b] = 100.0 * tally[k].winsA / tally[k].games;
        win[b][a] = 100.0 * tally[k].winsB / tally[k].games;
        mergeSide(&per[a], &tally[k].side[0]);
        mergeSide(&per[b], &tally[k].side[1]);
        secs[a] += tally[k].seconds; secs[b] += tally[k].seconds;
        gcount[a] += tally[k].games; gcount[b] += tally[k].games;
    }
    fprintf(g_out, "| vs | None | Jiawei | Lisa |\n|---|---|---|---|\n");
    for (int i = 0; i < 3; i++) {
        fprintf(g_out, "| %s |", names[i]);
        for (int j = 0; j < 3; j++) {
            if (i == j) fprintf(g_out, " - |");
            else fprintf(g_out, " %.0f |", win[i][j]);
        }
        fprintf(g_out, "\n");
    }
    fprintf(g_out, "\n");
    printStatsHeader();
    for (int i = 0; i < 3; i++) printStats(names[i], &per[i], secs[i], gcount[i]);
}

static void ladder(int games, int jobs) {
    int nd = botDifficultyCount(), np = botPresetCount();
    Pairing pairs[64];
    int count = 0;
    for (int d = 0; d + 1 < nd; d++)
        for (int p = 0; p < np; p++)
            pairs[count++] = (Pairing){ { p, d + 1, -1 }, { p, d, -1 } };
    Tally tally[64];
    int perPreset = (games + np - 1) / np;
    runPairings(pairs, count, perPreset, jobs, 5000u, tally);
    fprintf(g_out, "difficulty ladder: each step vs the step below, %d games per step (all presets, mirror matches)\n", perPreset * np);
    fprintf(g_out, "| higher | lower | higher wins %% | timeouts | mean length s | PPS higher / lower | attack/piece higher / lower |\n"
                   "|---|---|---|---|---|---|---|\n");
    for (int d = 0; d + 1 < nd; d++) {
        double w = 0, s = 0; int g = 0, to = 0;
        SideTally hi, lo;
        memset(&hi, 0, sizeof(hi)); memset(&lo, 0, sizeof(lo));
        for (int p = 0; p < np; p++) {
            Tally *t = &tally[d * np + p];
            w += t->winsA; g += t->games; to += t->timeouts; s += t->seconds;
            mergeSide(&hi, &t->side[0]); mergeSide(&lo, &t->side[1]);
        }
        fprintf(g_out, "| %s | %s | %.0f | %d | %.1f | %.2f / %.2f | %.3f / %.3f |\n", botDifficultyName(d + 1),
                botDifficultyName(d), 100.0 * w / g, to, s / g, hi.pieces / s, lo.pieces / s,
                hi.pieces ? (double)hi.attack / hi.pieces : 0.0, lo.pieces ? (double)lo.attack / lo.pieces : 0.0);
    }
}

static void pair(BotSpec a, BotSpec b, int games, int jobs) {
    Pairing p = { a, b };
    Tally t;
    runPairings(&p, 1, games, jobs, 9000u, &t);
    fprintf(g_out, "%s@%s vs %s@%s: %.1f%% / %.1f%% (%d timeouts, %d draws of %d), mean %.1f s\n",
            botPresetName(a.preset), botDifficultyName(a.difficulty),
            botPresetName(b.preset), botDifficultyName(b.difficulty),
            100.0 * t.winsA / t.games, 100.0 * t.winsB / t.games, t.timeouts, t.draws, t.games, t.seconds / t.games);
    printStatsHeader();
    printStats("A", &t.side[0], t.seconds, t.games);
    printStats("B", &t.side[1], t.seconds, t.games);
}

// One bot alone (no garbage) for `pieces` pieces per seed: its clean-board
// attack efficiency, the number a preset is judged on first.
static void solo(int preset, int difficulty, int pieces, int seeds) {
    SideTally tot;
    memset(&tot, 0, sizeof(tot));
    double secs = 0;
    int tetrises = 0, deaths = 0;
    for (int k = 0; k < seeds; k++) {
        GameState *gs = makeBot((BotSpec){ preset, difficulty, -1 });
        gs->finale.enabled = false;   // clean-board efficiency: no rising rows
        seedGame(gs, 777u + (unsigned)k * 31u);
        srand(4242u + (unsigned)k);
        SideStats st;
        memset(&st, 0, sizeof(st));
        float timer = 0, t = 0;
        while (gs->piecesPlaced < pieces && !gs->dead && t < 3600.0f) {
            int cleared = gs->linesCleared;
            stepSide(gs, &timer, true, &st);
            if (gs->linesCleared - cleared == 4) tetrises++;
            t += FRAME_DT;
        }
        deaths += gs->dead;
        st.pieces = gs->piecesPlaced;
        st.sent = gs->linesSent;
        BotPlanStats ps = botPlanStats(gs);
        st.openers = ps.openersDone + ps.dpcDone;
        SideTally one;
        memset(&one, 0, sizeof(one));
        addSide(&one, &st);
        mergeSide(&tot, &one);
        secs += t;
        freeGameState(gs);
    }
    fprintf(g_out, "%s@%s alone, %d seeds x %d pieces: attack/piece %.3f, T-spins/100 pieces %.2f, "
                   "tetrises/100 %.2f, PCs/100 %.2f, openers done/game %.2f, deaths %d\n",
            botPresetName(preset), botDifficultyName(difficulty), seeds, pieces,
            tot.pieces ? (double)tot.attack / tot.pieces : 0.0, 100.0 * tot.tspins / tot.pieces,
            100.0 * tetrises / tot.pieces, 100.0 * tot.pcs / tot.pieces, (double)tot.openers / seeds, deaths);
}

// Sustained pace under stamina: a bot that wants 50 PPS, alone, no garbage.
static void staminaCaps(void) {
    const char *names[4] = { "None (bot defaults)", "Jiawei", "Lisa", "Blank" };
    fprintf(g_out, "| character | stamina max / regen | pieces in first 10 s | sustained PPS (10-120 s) |\n|---|---|---|---|\n");
    for (int c = 0; c < 4; c++) {
        GameState *gs = makeBot((BotSpec){ 0, 6, c });
        gs->botWeights.pps = 50.0f;
        gs->botWeights.staminaPace = 0;
        gs->finale.enabled = false;
        seedGame(gs, 42);
        float timer = 0, t = 0;
        int at10 = 0;
        while (t < 120.0f && !gs->dead) {
            stepSide(gs, &timer, true, NULL);
            t += FRAME_DT;
            if (at10 == 0 && t >= 10.0f) at10 = gs->piecesPlaced;
        }
        fprintf(g_out, "| %s | %.0f / %.0f | %d | %.2f |\n", names[c], gs->staminaMax, gs->staminaRegen, at10,
                (gs->piecesPlaced - at10) / (t - 10.0f));
        freeGameState(gs);
    }
}

int main(int argc, char **argv) {
    g_out = fdopen(dup(1), "w");
    setvbuf(g_out, NULL, _IOLBF, 0);
    if (!freopen("/dev/null", "w", stdout)) return 1;
    if (argc < 2) {
        fprintf(stderr, "usage: botduel roundrobin <diff> <games> [jobs] | ladder <games> [jobs] | "
                        "pair <pA> <dA> <pB> <dB> <games> [jobs] | chars <preset> <diff> <games> [jobs] | stamina\n");
        return 1;
    }
    if (strcmp(argv[1], "roundrobin") == 0 && argc >= 4) {
        roundRobin(atoi(argv[2]), atoi(argv[3]), argc > 4 ? atoi(argv[4]) : 1);
    } else if (strcmp(argv[1], "ladder") == 0 && argc >= 3) {
        ladder(atoi(argv[2]), argc > 3 ? atoi(argv[3]) : 1);
    } else if (strcmp(argv[1], "pair") == 0 && argc >= 7) {
        pair((BotSpec){ atoi(argv[2]), atoi(argv[3]), -1 }, (BotSpec){ atoi(argv[4]), atoi(argv[5]), -1 },
             atoi(argv[6]), argc > 7 ? atoi(argv[7]) : 1);
    } else if (strcmp(argv[1], "chars") == 0 && argc >= 5) {
        characters(atoi(argv[2]), atoi(argv[3]), atoi(argv[4]), argc > 5 ? atoi(argv[5]) : 1);
    } else if (strcmp(argv[1], "solo") == 0 && argc >= 6) {
        solo(atoi(argv[2]), atoi(argv[3]), atoi(argv[4]), atoi(argv[5]));
    } else if (strcmp(argv[1], "stamina") == 0) {
        staminaCaps();
    } else {
        fprintf(stderr, "bad arguments\n");
        return 1;
    }
    return 0;
}
