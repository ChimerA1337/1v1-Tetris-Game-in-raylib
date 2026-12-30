// Headless bot-vs-bot harness: no window, no audio device, seeded games.
// Build: tools/botduel.sh (or see the gcc line there). Usage:
//   botduel roundrobin <difficulty> <gamesPerPair> [jobs]   preset vs preset, same difficulty
//   botduel ladder <gamesPerPair> [jobs]                     each step vs the step below, presets rotated
//   botduel pair <presetA> <diffA> <presetB> <diffB> <games> [jobs]
//   botduel chars <preset> <difficulty> <games> [jobs]        None vs Jiawei vs Lisa, same preset and step
//   botduel solo <preset> <difficulty> <pieces> <seeds> [jobs] [character]   one bot, no garbage: clean-board efficiency
//   botduel stamina                                           sustained PPS under stamina, per character
// Every table also prints per-bot stats: attack per piece and per minute (sent
// after cancelling, and raw attack before it), ability charge gained per minute,
// T-spins, perfect clears and perfect clears at displayed combo PC_BLOWUP_COMBO+,
// dig clears, and (W-341) the average stack height and garbage rows on the board
// after each piece and the share of games topped out.
// W-361: games are versus games, with the incense fuse and the festival finale
// (from 2:00 the attack multiplier climbs, from 3:00 rows rise), so nearly
// every game ends by a top-out. The timeout is now a backstop at 8:00; the
// tables also count the games that ended by a top-out before 5:00 (the old
// timeout) and the fuse locks (0 in normal play: the bots beat their fuse).
// BOTDUEL_NOFINALE=1 plays without the finale, the rules before W-361.
// PC study (W-380..): every table is followed by a perfect-clear table (PCs per
// minute, plan attempts and why they ended, the share of attack and cancels
// that PCs supply, empty board -> PC time and pieces, and PC chains), and the
// Perfectionist (or BOTDUEL_FOCUS=<preset>) gets a row per opponent. Harness
// knobs, none of which touch src/:
//   a difficulty written "pps<x>" (e.g. roundrobin pps7 20 12) is Godmode at x
//     PPS: stamina off, the top skill settings, only the pace changed;
//   BOTDUEL_EVENTS=<file> appends one CSV line per PC, plan attempt, chain and
//     game (the raw data behind the tables);
//   BOTDUEL_PCPROBE=1 re-runs the Perfectionist's PC search before each piece it
//     hunts on: the bot's own call, a bigger node budget, every height up to 6,
//     and the whole known queue instead of the preview (costly);
//   BOTDUEL_GARBAGE_INTERVAL=<s> sets every bot's garbage timer (counterfactual);
//   BOTDUEL_NOABILITIES=1 stops every bot casting (counterfactual);
//   BOTDUEL_W*/BOTDUEL_ALL also take lookahead=<n> and pps=<x>.
// Every pairing plays half its games with the seats swapped. A game ends when a
// board tops out, or at MAX_GAME_SECONDS of game time: a timeout goes to the side
// with more raw attack (an equal count is a draw, half a win each).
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
#include "model/pcsolver.h"
#include "model/randomizer.h"
#include "view/hold.h"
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
#include <fcntl.h>
#include <poll.h>
#include <stdarg.h>
#include <stdint.h>

#define FRAME_DT (1.0f / 60.0f)
#define MAX_GAME_SECONDS 480.0f
#define OLD_TIMEOUT_SECONDS 300.0f   // the timeout before the finale (W-361)
#define MAX_JOBS 32

// character -1 = the playstyle's own fixed character (W-181)
// pps > 0: Godmode's settings at that pace (the "pps<x>" difficulty)
typedef struct { int preset, difficulty, character; float pps; } BotSpec;

// PC study counters (summed over games). Plan attempts are the Perfectionist's
// runs of pieces placed by its plan (the PCO book or a pcSolve solution): a run
// ends in a PC, in garbage landing (the plan drops it), or otherwise (the queue
// or the next stage ruled it out). Runs still open when the game ends are "cut".
#define PC_FIELDS(X) X(attempts) X(success) X(abortGarbage) X(abortOther) X(runsCut) \
    X(openerAttempts) X(openerSuccess) X(pcPlanned) X(pcBeam) X(pcAttack) X(pcCancel) X(cancelTotal) \
    X(incoming) X(landed) X(landings) X(landingsInRun) X(runsFaced) X(runsFacedSuccess) X(runPieces) \
    X(emptyToPcPieces) X(chainsS) X(chainSumS) X(chainS3) X(chainS5) X(chainsL) X(chainSumL) X(chainL3) \
    X(chainL5) X(plannedPieces) X(highStackPieces) X(huntPieces) \
    X(pEligible) X(pBotFound) X(pBotTrunc) X(pMismatch) X(pBigFound) X(pAnyH) X(pLongQ) X(pEmpty) \
    X(pEmptyFound) X(pEmptyLong)
typedef struct {
#define PC_DECL(f) long f;
    PC_FIELDS(PC_DECL)
#undef PC_DECL
    double emptyToPcSec, runSec;
    int maxChainS, maxChainL;
} PcStats;
// Per-side tracking during one game (not summed).
typedef struct {
    bool inRun, runGarbage, runFaced, runOpener;
    float runT0, runTimer0, landT, emptyT;
    int runP0, runPending0, runNeed, runH0, emptyP, chainS, chainL;
    int probeNeed;          // pieces in the solution the probe predicted for this tick (-1 none)
    bool probeFound, probeRan;
} PcTrack;
typedef struct {
    int pieces, sent, attack, openers, tspins, pcs, pcsBlowup, maxCombo, casts;
    float charge;
    int clears, digClears, digAttack, attackTotal;   // W-331: clears that took garbage rows
    long stackSum;   // W-341: the stack height (rows) after each placement, summed
    long garbageSum; // W-341: the garbage rows on the board after each placement, summed
    int deaths;      // W-341: 1 when this side topped out
    int fuseLocks;   // W-360: pieces the incense fuse locked
    PcStats pc;
    PcTrack tr;
    int preset, opp; // for the event log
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
        if (strcmp(tok, "lookahead") == 0) { w->lookahead = (int)v; found = true; }
        if (strcmp(tok, "pps") == 0) { w->pps = (float)v; found = true; }
        if (!found) fprintf(stderr, "unknown weight %s\n", tok);
    }
}
static GameState *makeBot(BotSpec spec) {
    GameState *gs = createGameState();
    gs->botMode = 2;
    applyBotPreset(gs, spec.preset);
    applyBotDifficulty(gs, spec.pps > 0 ? botDifficultyCount() - 1 : spec.difficulty);
    if (spec.pps > 0) {   // Godmode at another pace: stamina off, top skill
        gs->botWeights.pps = spec.pps;
        gs->botWeights.ignoreStamina = 1;
        gs->botWeights.staminaPace = 0;
        gs->botWeights.thinkJitter = 0;
    }
    applyOverrides(&gs->botWeights, spec.preset);
    BotWeights w = gs->botWeights;
    configureBotState(gs, &w, spec.character >= 0 ? spec.character : botPresetCharacter(spec.preset));
    if (getenv("BOTDUEL_NOFINALE")) gs->finale.enabled = false;
    // counterfactual: the bot never casts (the game's own self-play switch)
    if (getenv("BOTDUEL_NOABILITIES") != NULL) gs->abilitiesManual = true;
    const char *gi = getenv("BOTDUEL_GARBAGE_INTERVAL");
    if (gi != NULL && atof(gi) > 0) {
        gs->garbageInterval = (float)atof(gi);
        gs->garbageTimer = gs->garbageInterval;
    }
    return gs;
}
// "pps7" or "pps=7" -> Godmode at 7 PPS; otherwise a ladder step 0-7.
static int parseDifficulty(const char *arg, float *pps) {
    *pps = 0;
    if (strncmp(arg, "pps", 3) == 0) {
        const char *v = arg + 3;
        if (*v == '=' || *v == ':') v++;
        *pps = (float)atof(v);
        return botDifficultyCount() - 1;
    }
    return atoi(arg);
}
static const char *specLevelName(BotSpec b) {
    static char buf[4][32];
    static int k = 0;
    k = (k + 1) & 3;
    if (b.pps > 0) snprintf(buf[k], sizeof(buf[k]), "Godmode@%.1fpps", b.pps);
    else snprintf(buf[k], sizeof(buf[k]), "%s", botDifficultyName(b.difficulty));
    return buf[k];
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
// --- PC study: event log, solver probe, per-piece tracking -----------------
static int g_evfd = -1;
static char g_evTag[96] = "-";
static int g_probe = 0;
static int g_focus = BOT_PRESET_PERFECTIONIST;
static void ev(const char *fmt, ...) {
    if (g_evfd < 0) return;
    char buf[600];
    int n = snprintf(buf, sizeof(buf), "%s,", g_evTag);
    va_list ap;
    va_start(ap, fmt);
    n += vsnprintf(buf + n, sizeof(buf) - n - 1, fmt, ap);
    va_end(ap);
    if (n > (int)sizeof(buf) - 2) n = (int)sizeof(buf) - 2;
    buf[n++] = '\n';
    if (write(g_evfd, buf, n) != n) { /* best effort */ }
}
static const char *pname(int preset) { return preset < 0 ? "-" : botPresetName(preset); }

// The board as the solver's row masks (rows[0] = floor row).
static void boardRows(GameState *s, uint16_t rows[24], int *cells, int *height) {
    Board *b = s->boards->leftBoard;
    *cells = 0;
    *height = 0;
    for (int i = 0; i < 24; i++) {
        int y = b->yBlocks - 1 - i;
        rows[i] = 0;
        if (y < 0) continue;
        for (int x = 0; x < b->xBlocks && x < 10; x++)
            if (getBlock(b, x, y)->occupied) { rows[i] |= (uint16_t)(1u << x); (*cells)++; *height = i + 1; }
    }
}
typedef struct { bool ok, trunc; int count; } ProbeRes;
// mode 0: the bot's own call (solvePc in botplan.c: the lowest height whose
// empty cells are a multiple of 4, exactly that many pieces, the visible queue);
// mode 1: every height up to 6 (any piece count), the visible queue;
// mode 2: as 1 with every piece the bags already hold.
static ProbeRes probeSolve(GameState *s, int mode, long budget) {
    ProbeRes r = { false, false, 0 };
    if (s->mino == NULL) return r;
    uint16_t rows[24];
    int cells, h;
    boardRows(s, rows, &cells, &h);
    if (h > 6) return r;
    int cur = (int)s->mino->minoType;
    int hold = s->hold != NULL && s->hold->hasMino ? (int)s->hold->minoType : -1;
    bool canHold = s->botWeights.allowHold && s->allowHold;
    int q[40];
    q[0] = cur;
    int n;
    if (mode < 2) n = 1 + botPlanVisibleQueue(s, q + 1, 16);
    else {
        int avail = 0;
        for (int i = 0; i < s->bags->size; i++) avail += (s->bags->bag1[i] != 0) + (s->bags->bag2[i] != 0);
        if (avail > 15) avail = 15;
        for (int i = 0; i < avail; i++) q[1 + i] = peekBag(s->bags, i);
        n = 1 + avail;
    }
    PcSolution sol;
    pcSetNodeBudget(budget);
    if (mode == 0) {
        int H = -1;
        for (int k = h < 1 ? 1 : h; k <= 6; k++) {
            int empty = k * 10 - cells;
            if (empty <= 0 || empty % 4 != 0) continue;
            H = k;
            break;
        }
        if (H < 0) return r;
        int need = (H * 10 - cells) / 4;
        if (need > n + (hold >= 0)) return r;
        r.ok = pcSolve(rows, H, cur, q + 1, n - 1, hold, canHold, need, &sol) && sol.count > 0;
    } else {
        int maxPieces = (60 - cells) / 4;
        if (maxPieces > 16) maxPieces = 16;
        r.ok = pcSolve(rows, 6, cur, q + 1, n - 1, hold, canHold, maxPieces, &sol) && sol.count > 0;
    }
    r.trunc = !r.ok && pcLastTruncated();
    r.count = r.ok ? sol.count : 0;
    return r;
}
static void chainBreak(SideStats *st, bool strict) {
    int *c = strict ? &st->tr.chainS : &st->tr.chainL;
    if (*c <= 0) return;
    PcStats *p = &st->pc;
    if (strict) {
        p->chainsS++; p->chainSumS += *c; p->chainS3 += *c >= 3; p->chainS5 += *c >= 5;
        if (*c > p->maxChainS) p->maxChainS = *c;
    } else {
        p->chainsL++; p->chainSumL += *c; p->chainL3 += *c >= 3; p->chainL5 += *c >= 5;
        if (*c > p->maxChainL) p->maxChainL = *c;
    }
    ev("chain,%s,%s,%s,%d", pname(st->preset), pname(st->opp), strict ? "strict" : "loose", *c);
    *c = 0;
}
// outcome: 0 PC, 1 garbage landed, 2 other, 3 cut by the game's end
static void endRun(SideStats *st, GameState *s, int outcome, float t, int pieces) {
    PcTrack *tr = &st->tr;
    PcStats *p = &st->pc;
    if (!tr->inRun) return;
    tr->inRun = false;
    float dur = t - tr->runT0;
    int np = pieces - tr->runP0;
    if (outcome == 3) p->runsCut++;
    else {
        p->attempts++;
        p->openerAttempts += tr->runOpener;
        if (tr->runFaced) p->runsFaced++;
        if (outcome == 0) {
            p->success++; p->openerSuccess += tr->runOpener; p->runSec += dur; p->runPieces += np;
            if (tr->runFaced) p->runsFacedSuccess++;
        } else if (outcome == 1) p->abortGarbage++;
        else p->abortOther++;
    }
    static const char *const OUT[4] = { "pc", "garbage", "other", "cut" };
    // run: t0, seconds, pieces, outcome, opener, garbage queued at start, timer
    // at start, faced garbage, garbage queued at the end, timer at the end,
    // seconds from start to the landing (garbage), predicted solution pieces, stack at start
    ev("run,%s,%s,%.3f,%.3f,%d,%s,%d,%d,%.3f,%d,%d,%.3f,%.3f,%d,%d", pname(st->preset), pname(st->opp), tr->runT0,
       dur, np, OUT[outcome], tr->runOpener, tr->runPending0, tr->runTimer0, tr->runFaced, s->linesToRecieve,
       s->garbageTimer, outcome == 1 ? tr->landT - tr->runT0 : -1.0f, tr->runNeed, tr->runH0);
}
static void resetTrack(SideStats *st) {
    memset(&st->tr, 0, sizeof(st->tr));
    st->tr.probeNeed = -1;
}
// Closes what is still open at the end of a game.
static void finishTrack(SideStats *st, GameState *s) {
    endRun(st, s, 3, s->elapsedTime, s->piecesPlaced);
    chainBreak(st, true);
    chainBreak(st, false);
}
// Probe before a Perfectionist piece: does the bot's PC search run now, and
// what would a stronger search have found?
static void probeBefore(GameState *s, SideStats *st, const char *state0) {
    PcTrack *tr = &st->tr;
    PcStats *p = &st->pc;
    tr->probeRan = false;
    tr->probeNeed = -1;
    if (s->mino == NULL || s->zoneActive) return;
    // the plan is idle (or garbage just ended its run: the bot hunts again at once)
    bool idle = strcmp(state0, "pc hunt") == 0 || (tr->inRun && tr->runGarbage);
    if (!idle) return;
    uint16_t rows[24];
    int cells, h;
    boardRows(s, rows, &cells, &h);
    if (cells == 0) {
        p->pEmpty++;
        p->pEmptyFound += probeSolve(s, 1, 1000000).ok;
        p->pEmptyLong += probeSolve(s, 2, 1000000).ok;
        return;
    }
    if (h > 6) return;
    p->pEligible++;
    ProbeRes a = probeSolve(s, 0, 120000);
    tr->probeRan = true;
    tr->probeFound = a.ok;
    tr->probeNeed = a.ok ? a.count : -1;
    if (a.ok) { p->pBotFound++; return; }
    if (a.trunc) {
        p->pBotTrunc++;
        p->pBigFound += probeSolve(s, 0, 2000000).ok;
    }
    ProbeRes c = probeSolve(s, 1, 1000000);
    p->pAnyH += c.ok;
    p->pLongQ += c.ok ? 1 : probeSolve(s, 2, 1000000).ok;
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
        bool hunter = st != NULL && s->botWeights.strategy == BOT_STRATEGY_PC;
        BotPlanStats ps0 = botPlanStats(s);
        char state0[64];
        snprintf(state0, sizeof(state0), "%s", botPlanStateName(s));
        float tNow = s->elapsedTime, timer0 = s->garbageTimer, chargeTick = s->abilityCharge;
        int h0 = st != NULL ? stackHeight(s) : 0;
        if (hunter && g_probe) probeBefore(s, st, state0);
        botTickAuto(s);
        if (st != NULL && s->piecesPlaced > piecesBefore) {
            st->stackSum += stackHeight(s);
            st->garbageSum += garbageRowsOnBoard(s);
        }
        int cancelled = pendingBefore - s->linesToRecieve;
        if (cancelled < 0) cancelled = 0;
        int raw = (s->linesSent - sentBefore) + cancelled;
        if (st != NULL) {
            st->attack += raw;
            st->pc.cancelTotal += cancelled;
        }
        bool cast = s->abilityCharge < chargeTick - 1.0f;   // Clean Stacking also empties the board
        bool pc = s->linesCleared > cleared && boardEmpty(s) && !cast;
        if (st != NULL && s->piecesPlaced > piecesBefore) {
            BotPlanStats ps1 = botPlanStats(s);
            bool planned = ps1.plannedPieces > ps0.plannedPieces;
            bool fb = ps1.fallbacks > ps0.fallbacks;
            PcTrack *tr = &st->tr;
            PcStats *p = &st->pc;
            if (planned) p->plannedPieces++;
            if (hunter) {
                const char *state1 = botPlanStateName(s);
                if (h0 > 6) p->highStackPieces++;
                else p->huntPieces++;
                if (tr->probeRan && tr->probeFound != (planned && (!tr->inRun || (tr->runGarbage && fb)))) p->pMismatch++;
                if (tr->inRun && (!planned || (tr->runGarbage && fb)))
                    endRun(st, s, tr->runGarbage ? 1 : 2, tNow, piecesBefore);
                if (planned && !tr->inRun) {
                    tr->inRun = true;
                    tr->runGarbage = false;
                    tr->runFaced = pendingBefore > 0;
                    tr->runOpener = strncmp(state0, "PCO", 3) == 0 || strncmp(state1, "PCO", 3) == 0;
                    tr->runT0 = tNow;
                    tr->runP0 = piecesBefore;
                    tr->runPending0 = pendingBefore;
                    tr->runTimer0 = pendingBefore > 0 ? timer0 : -1.0f;
                    tr->runNeed = tr->probeRan && tr->probeFound ? tr->probeNeed : -1;
                    tr->runH0 = h0;
                }
                if (tr->inRun && planned && pc) endRun(st, s, 0, tNow, s->piecesPlaced);
                else if (tr->inRun && planned && fb && !tr->runGarbage) endRun(st, s, 2, tNow, s->piecesPlaced);
            }
            if (s->linesCleared > cleared) {
                if (pc) {
                    tr->chainS++;
                    tr->chainL++;
                } else {
                    chainBreak(st, true);
                    if (!planned) chainBreak(st, false);
                }
            }
            if (pc) {
                if (planned) p->pcPlanned++;
                else p->pcBeam++;
                p->pcAttack += raw;
                p->pcCancel += cancelled;
                p->emptyToPcSec += tNow - tr->emptyT;
                p->emptyToPcPieces += s->piecesPlaced - tr->emptyP;
                // pc: t, pieces, by plan, seconds and pieces since the board was last
                // empty, raw attack, cancelled, combo, garbage still queued, bags used
                ev("pc,%s,%s,%.3f,%d,%d,%.3f,%d,%d,%d,%d,%d,%d", pname(st->preset), pname(st->opp), tNow,
                   s->piecesPlaced, planned, tNow - tr->emptyT, s->piecesPlaced - tr->emptyP, raw, cancelled, s->combo,
                   s->linesToRecieve, s->bags->bagsUsed);
            }
            if (boardEmpty(s)) {
                tr->emptyT = tNow;
                tr->emptyP = s->piecesPlaced;
            }
        }
        if (st != NULL && s->linesCleared > cleared) {
            st->clears++;
            if (isFullTSpinText(s)) st->tspins++;
            if (pc) {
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
    if (st != NULL && st->tr.inRun && pending) st->tr.runFaced = true;
    tickGarbageTimer(s, dt);
    if (pending && s->garbageTimer <= 0) {
        s->garbageTimer = s->garbageInterval;
        int g0 = st != NULL ? garbageRowsOnBoard(s) : 0;
        recieveLines(s);
        if (st != NULL) {
            int rows = garbageRowsOnBoard(s) - g0;
            st->pc.landed += rows > 0 ? rows : 0;
            st->pc.landings++;
            if (st->tr.inRun) {
                st->tr.runGarbage = true;
                st->tr.landT = s->elapsedTime;
                st->pc.landingsInRun++;
            }
        }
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
    for (int i = 0; i < 2; i++) {
        st[i].preset = seat[i].preset;
        st[i].opp = seat[1 - i].preset;
        resetTrack(&st[i]);
    }
    snprintf(g_evTag, sizeof(g_evTag), "%s,%s,%s,%u,%d", getenv("BOTDUEL_LABEL") ? getenv("BOTDUEL_LABEL") : "-",
             specLevelName(seat[0]), specLevelName(seat[1]), seed, swapSeats);
    float t = 0;
    while (t < MAX_GAME_SECONDS && !g[0]->dead && !g[1]->dead) {
        bool alive = !g[0]->dead && !g[1]->dead;
        stepSide(g[0], &timer[0], alive, &st[0]);
        alive = !g[0]->dead && !g[1]->dead;
        stepSide(g[1], &timer[1], alive, &st[1]);
        for (int i = 0; i < 2; i++) {
            int d = g[i]->linesSent - lastSent[i];
            lastSent[i] = g[i]->linesSent;
            int before = g[1 - i]->linesToRecieve;
            deliverAttack(g[i], g[1 - i], d, &lastSurge[i]);
            if (g[1 - i]->linesToRecieve > before) st[1 - i].pc.incoming += g[1 - i]->linesToRecieve - before;
        }
        t += FRAME_DT;
    }
    for (int i = 0; i < 2; i++) finishTrack(&st[i], g[i]);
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
    // game: seat 0 and 1 presets, winning seat (2 draw), seconds, timeout, then per seat
    // pieces, raw attack, PCs, topped out, incoming lines
    ev("game,%s,%s,%d,%.2f,%d,%d,%d,%d,%d,%ld,%d,%d,%d,%d,%ld", pname(seat[0].preset), pname(seat[1].preset), seatWinner, t,
       timeout, g[0]->piecesPlaced, st[0].attack, st[0].pcs, g[0]->dead ? 1 : 0, st[0].pc.incoming, g[1]->piecesPlaced,
       st[1].attack, st[1].pcs, g[1]->dead ? 1 : 0, st[1].pc.incoming);
    freeGameState(g[0]);
    freeGameState(g[1]);
    return r;
}

typedef struct { BotSpec a, b; } Pairing;

static void addPc(PcStats *into, const PcStats *p) {
#define PC_ADD(f) into->f += p->f;
    PC_FIELDS(PC_ADD)
#undef PC_ADD
    into->emptyToPcSec += p->emptyToPcSec;
    into->runSec += p->runSec;
    if (p->maxChainS > into->maxChainS) into->maxChainS = p->maxChainS;
    if (p->maxChainL > into->maxChainL) into->maxChainL = p->maxChainL;
}
// Reads fixed-size records from every worker as they arrive (poll), so a worker
// never blocks on a full pipe while the parent drains another.
static bool readFull(int fd, void *buf, size_t n) {
    size_t got = 0;
    while (got < n) {
        ssize_t r = read(fd, (char *)buf + got, n - got);
        if (r <= 0) return false;
        got += (size_t)r;
    }
    return true;
}
typedef void (*WorkFn)(int k, void *out, void *ctx);
typedef void (*TakeFn)(const void *rec, void *ctx);
static void forkWork(int total, int jobs, size_t recSize, WorkFn work, TakeFn take, void *ctx) {
    if (jobs < 1) jobs = 1;
    if (jobs > MAX_JOBS) jobs = MAX_JOBS;
    if (jobs > total && total > 0) jobs = total;
    int fds[MAX_JOBS][2];
    pid_t pids[MAX_JOBS];
    void *rec = malloc(recSize);
    for (int j = 0; j < jobs; j++) {
        if (pipe(fds[j]) != 0) { perror("pipe"); exit(1); }
        pids[j] = fork();
        if (pids[j] == 0) {
            close(fds[j][0]);
            const char *only = getenv("BOTDUEL_ONLY");   // replay one game/seed by its index (debugging)
            for (int k = j; k < total; k += jobs) {
                if (only != NULL && atoi(only) != k) continue;
                memset(rec, 0, recSize);
                work(k, rec, ctx);
                size_t off = 0;
                while (off < recSize) {
                    ssize_t w = write(fds[j][1], (char *)rec + off, recSize - off);
                    if (w <= 0) _exit(2);
                    off += (size_t)w;
                }
            }
            close(fds[j][1]);
            _exit(0);
        }
        close(fds[j][1]);
    }
    struct pollfd pf[MAX_JOBS];
    int open = jobs;
    for (int j = 0; j < jobs; j++) { pf[j].fd = fds[j][0]; pf[j].events = POLLIN; }
    while (open > 0) {
        if (poll(pf, jobs, -1) < 0) { perror("poll"); exit(1); }
        for (int j = 0; j < jobs; j++) {
            if (pf[j].fd < 0 || pf[j].revents == 0) continue;
            if (readFull(pf[j].fd, rec, recSize)) take(rec, ctx);
            else { close(pf[j].fd); pf[j].fd = -1; open--; }
        }
    }
    for (int j = 0; j < jobs; j++) waitpid(pids[j], NULL, 0);
    free(rec);
}

// Plays games over all pairings with `jobs` forked workers; results[task] is
// filled with totals. Game i of a pairing uses seed base + i and swaps seats on odd i.
typedef struct {
    long pieces, sent, attack, openers, tspins, pcs, pcsBlowup, casts;
    int maxCombo;
    double charge;
    long clears, digClears, digAttack, attackTotal;
    long stackSum, garbageSum, deaths, fuseLocks;
    PcStats pc;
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
    addPc(&t->pc, &s->pc);
}

typedef struct {
    const Pairing *pairs;
    int gamesPerPair;
    unsigned baseSeed;
    Tally *tally;
} PairCtx;
static void pairWork(int k, void *out, void *vctx) {
    PairCtx *c = vctx;
    int task = k / c->gamesPerPair, i = k % c->gamesPerPair;
    GameResult *r = out;
    *r = playGame(c->pairs[task].a, c->pairs[task].b, i % 2 == 1, c->baseSeed + (unsigned)(i / 2) * 7919u);
    r->task = task;
}
static void pairTake(const void *rec, void *vctx) {
    PairCtx *c = vctx;
    const GameResult *r = rec;
    Tally *t = &c->tally[r->task];
    t->games++;
    t->timeouts += r->timeout;
    t->earlyTopOuts += r->earlyTopOut;
    t->seconds += r->seconds;
    addSide(&t->side[0], &r->side[0]);
    addSide(&t->side[1], &r->side[1]);
    if (r->winner == 0) t->winsA += 1;
    else if (r->winner == 1) t->winsB += 1;
    else { t->draws++; t->winsA += 0.5; t->winsB += 0.5; }
}
static void runPairings(const Pairing *pairs, int nPairs, int gamesPerPair, int jobs, unsigned baseSeed, Tally *tally) {
    memset(tally, 0, sizeof(Tally) * nPairs);
    PairCtx c = { pairs, gamesPerPair, baseSeed, tally };
    forkWork(nPairs * gamesPerPair, jobs, sizeof(GameResult), pairWork, pairTake, &c);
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
static double pct(double a, double b) { return b > 0 ? 100.0 * a / b : 0.0; }
static double ratio(double a, double b) { return b > 0 ? a / b : 0.0; }
// The PC study table: per bot, over every game it played.
static void printPcHeader(void) {
    fprintf(g_out, "\n| bot | PCs/min | PCs/game | by plan / by beam | attempts/min | success %% | garbage-abort %% | other-abort %% | cut | PC share of raw attack %% | PC share of cancels %% | cancelled / incoming %% | incoming/min | empty->PC s | empty->PC pieces | attempt->PC s | attempt->PC pieces | chains strict: n / max / mean / >=3 %% / >=5 %% | chains loose: n / max / mean / >=3 %% / >=5 %% |\n"
                   "|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|\n");
}
static void printPc(const char *name, const SideTally *t, double seconds, int games) {
    const PcStats *p = &t->pc;
    double minutes = seconds / 60.0;
    long pcs = p->pcPlanned + p->pcBeam;
    fprintf(g_out, "| %s | %.2f | %.2f | %ld / %ld | %.2f | %.0f | %.0f | %.0f | %ld | %.0f | %.0f | %.0f | %.1f | %.2f | %.1f | %.2f | %.1f | %ld / %d / %.2f / %.0f / %.0f | %ld / %d / %.2f / %.0f / %.0f |\n",
            name, ratio(pcs, minutes), ratio(pcs, games), p->pcPlanned, p->pcBeam, ratio(p->attempts, minutes),
            pct(p->success, p->attempts), pct(p->abortGarbage, p->attempts), pct(p->abortOther, p->attempts), p->runsCut,
            pct(p->pcAttack, t->attack), pct(p->pcCancel, p->cancelTotal), pct(p->cancelTotal, p->incoming),
            ratio(p->incoming, minutes), ratio(p->emptyToPcSec, pcs), ratio(p->emptyToPcPieces, pcs),
            ratio(p->runSec, p->success), ratio(p->runPieces, p->success),
            p->chainsS, p->maxChainS, ratio(p->chainSumS, p->chainsS), pct(p->chainS3, p->chainsS), pct(p->chainS5, p->chainsS),
            p->chainsL, p->maxChainL, ratio(p->chainSumL, p->chainsL), pct(p->chainL3, p->chainsL), pct(p->chainL5, p->chainsL));
}
// The Perfectionist's hunt in numbers: where its pieces went and, with
// BOTDUEL_PCPROBE=1, what the solver found against what more search would find.
static void printHunt(const char *name, const SideTally *t) {
    const PcStats *p = &t->pc;
    long placed = p->huntPieces + p->highStackPieces;
    fprintf(g_out, "%s: pieces by plan %.0f%%, placed with the stack above 6 rows (no hunt) %.0f%%, attempts that met queued garbage %.0f%% (of those %.0f%% still PC'd), garbage landings %ld (%ld during an attempt)\n",
            name, pct(p->plannedPieces, t->pieces), pct(p->highStackPieces, placed), pct(p->runsFaced, p->attempts),
            pct(p->runsFacedSuccess, p->runsFaced), p->landings, p->landingsInRun);
    if (p->pEligible + p->pEmpty == 0) return;
    long miss = p->pEligible - p->pBotFound;
    fprintf(g_out, "%s probe: hunt ticks %ld, bot's search found a PC %.1f%%, ran out of nodes %.1f%% (a 2M budget then found %ld), "
                   "of the %ld misses any height <= 6 finds %ld (%.1f%%) and the whole known queue %ld (%.1f%%); probe/bot mismatches %ld; "
                   "empty-board ticks (no hunt) %ld: a PC from the visible queue %.0f%%, from the whole known queue %.0f%%\n",
            name, p->pEligible, pct(p->pBotFound, p->pEligible), pct(p->pBotTrunc, p->pEligible), p->pBigFound, miss, p->pAnyH,
            pct(p->pAnyH, miss), p->pLongQ, pct(p->pLongQ, miss), p->pMismatch, p->pEmpty, pct(p->pEmptyFound, p->pEmpty),
            pct(p->pEmptyLong, p->pEmpty));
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
    addPc(&into->pc, &t->pc);
}
static void roundRobin(int difficulty, float pps, int games, int jobs) {
    int n = botPresetCount();
    Pairing pairs[64];
    int np = 0;
    for (int i = 0; i < n; i++)
        for (int j = i + 1; j < n; j++)
            if (getenv("BOTDUEL_RR_ONLY") == NULL || i == atoi(getenv("BOTDUEL_RR_ONLY")) || j == atoi(getenv("BOTDUEL_RR_ONLY")))
                pairs[np++] = (Pairing){ { i, difficulty, -1, pps }, { j, difficulty, -1, pps } };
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
            specLevelName(pairs[0].a), pps > 0 ? pps : botDifficultyPps(difficulty, STAMINA_REGEN), games);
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
    printPcHeader();
    for (int i = 0; i < n; i++) printPc(botPresetName(i), &per[i], presetSecs[i], presetGames[i]);
    // the focus bot (the Perfectionist) against each opponent
    if (g_focus >= 0 && g_focus < n) {
        fprintf(g_out, "\n%s by opponent\n| opponent | win %% | PCs/min | attempts/min | success %% | garbage-abort %% | incoming/min | cancelled / incoming %% | PC share of raw attack %% | attack/min | avg stack | stack > 6 %% of pieces | top-outs %% | mean game s |\n"
                       "|---|---|---|---|---|---|---|---|---|---|---|---|---|---|\n", botPresetName(g_focus));
        for (int k = 0; k < np; k++) {
            int a = pairs[k].a.preset, b = pairs[k].b.preset;
            if (a != g_focus && b != g_focus) continue;
            int me = a == g_focus ? 0 : 1;
            const SideTally *t = &tally[k].side[me];
            const PcStats *p = &t->pc;
            double minutes = tally[k].seconds / 60.0;
            double w = me == 0 ? tally[k].winsA : tally[k].winsB;
            fprintf(g_out, "| %s | %.0f | %.2f | %.2f | %.0f | %.0f | %.1f | %.0f | %.0f | %.1f | %.1f | %.0f | %.0f | %.1f |\n",
                    botPresetName(me == 0 ? b : a), pct(w, tally[k].games), ratio(p->pcPlanned + p->pcBeam, minutes),
                    ratio(p->attempts, minutes), pct(p->success, p->attempts), pct(p->abortGarbage, p->attempts),
                    ratio(p->incoming, minutes), pct(p->cancelTotal, p->incoming), pct(p->pcAttack, t->attack),
                    ratio(t->attack, minutes), ratio(t->stackSum, t->pieces),
                    pct(p->highStackPieces, p->highStackPieces + p->huntPieces), pct(t->deaths, tally[k].games),
                    tally[k].seconds / tally[k].games);
        }
        fprintf(g_out, "\n");
        printHunt(botPresetName(g_focus), &per[g_focus]);
    }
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
    printPcHeader();
    for (int i = 0; i < 3; i++) printPc(names[i], &per[i], secs[i], gcount[i]);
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
            botPresetName(a.preset), specLevelName(a),
            botPresetName(b.preset), specLevelName(b),
            100.0 * t.winsA / t.games, 100.0 * t.winsB / t.games, t.timeouts, t.draws, t.games, t.seconds / t.games);
    printStatsHeader();
    printStats("A", &t.side[0], t.seconds, t.games);
    printStats("B", &t.side[1], t.seconds, t.games);
    printPcHeader();
    printPc("A", &t.side[0], t.seconds, t.games);
    printPc("B", &t.side[1], t.seconds, t.games);
    if (a.preset == g_focus) printHunt("A", &t.side[0]);
    if (b.preset == g_focus) printHunt("B", &t.side[1]);
}

// One bot alone (no garbage) for `pieces` pieces per seed: its clean-board
// attack efficiency, the number a preset is judged on first. Seeds run on
// `jobs` workers; `character` (-1 = the playstyle's own) swaps the character.
typedef struct { SideStats st; int tetrises, deaths; float secs; } SoloResult;
typedef struct { BotSpec spec; int pieces; SideTally tot; double secs; int tetrises, deaths; } SoloCtx;
static void soloWork(int k, void *out, void *vctx) {
    SoloCtx *c = vctx;
    SoloResult *r = out;
    GameState *gs = makeBot(c->spec);
    gs->finale.enabled = false;   // clean-board efficiency: no rising rows
    unsigned seed = 777u + (unsigned)k * 31u;
    seedGame(gs, seed);
    srand(4242u + (unsigned)k);
    SideStats *st = &r->st;
    st->preset = c->spec.preset;
    st->opp = -1;
    resetTrack(st);
    snprintf(g_evTag, sizeof(g_evTag), "%s,%s,solo,%u,0", getenv("BOTDUEL_LABEL") ? getenv("BOTDUEL_LABEL") : "-",
             specLevelName(c->spec), seed);
    float timer = 0, t = 0;
    while (gs->piecesPlaced < c->pieces && !gs->dead && t < 3600.0f) {
        int cleared = gs->linesCleared;
        stepSide(gs, &timer, true, st);
        if (gs->linesCleared - cleared == 4) r->tetrises++;
        t += FRAME_DT;
    }
    finishTrack(st, gs);
    r->deaths = gs->dead;
    st->pieces = gs->piecesPlaced;
    st->sent = gs->linesSent;
    BotPlanStats ps = botPlanStats(gs);
    st->openers = ps.openersDone + ps.dpcDone;
    r->secs = t;
    ev("solo,%s,-,%d,%d,%d,%.1f", pname(c->spec.preset), gs->piecesPlaced, st->pcs, r->deaths, t);
    freeGameState(gs);
}
static void soloTake(const void *rec, void *vctx) {
    SoloCtx *c = vctx;
    const SoloResult *r = rec;
    SideTally one;
    memset(&one, 0, sizeof(one));
    addSide(&one, &r->st);
    mergeSide(&c->tot, &one);
    c->secs += r->secs;
    c->tetrises += r->tetrises;
    c->deaths += r->deaths;
}
static void solo(BotSpec spec, int pieces, int seeds, int jobs) {
    SoloCtx c;
    memset(&c, 0, sizeof(c));
    c.spec = spec;
    c.pieces = pieces;
    forkWork(seeds, jobs, sizeof(SoloResult), soloWork, soloTake, &c);
    SideTally *tot = &c.tot;
    fprintf(g_out, "%s@%s%s alone, %d seeds x %d pieces: attack/piece %.3f, T-spins/100 pieces %.2f, "
                   "tetrises/100 %.2f, PCs/100 %.2f, openers done/game %.2f, deaths %d, ability casts %ld, avg stack %.1f\n",
            botPresetName(spec.preset), specLevelName(spec), spec.character >= 0 ? " (character swapped)" : "", seeds, pieces,
            tot->pieces ? (double)tot->attack / tot->pieces : 0.0, 100.0 * tot->tspins / tot->pieces,
            100.0 * c.tetrises / tot->pieces, 100.0 * tot->pcs / tot->pieces, (double)tot->openers / seeds, c.deaths,
            tot->casts, tot->pieces ? (double)tot->stackSum / tot->pieces : 0.0);
    printPcHeader();
    printPc(botPresetName(spec.preset), tot, c.secs, seeds);
    if (spec.preset == g_focus) printHunt(botPresetName(spec.preset), tot);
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
    const char *evPath = getenv("BOTDUEL_EVENTS");
    if (evPath != NULL && *evPath) {
        g_evfd = open(evPath, O_WRONLY | O_CREAT | O_APPEND, 0644);
        if (g_evfd < 0) perror(evPath);
    }
    g_probe = getenv("BOTDUEL_PCPROBE") != NULL && atoi(getenv("BOTDUEL_PCPROBE")) > 0;
    if (getenv("BOTDUEL_FOCUS")) g_focus = atoi(getenv("BOTDUEL_FOCUS"));
    float ppsA = 0, ppsB = 0;
    if (strcmp(argv[1], "roundrobin") == 0 && argc >= 4) {
        int d = parseDifficulty(argv[2], &ppsA);
        roundRobin(d, ppsA, atoi(argv[3]), argc > 4 ? atoi(argv[4]) : 1);
    } else if (strcmp(argv[1], "ladder") == 0 && argc >= 3) {
        ladder(atoi(argv[2]), argc > 3 ? atoi(argv[3]) : 1);
    } else if (strcmp(argv[1], "pair") == 0 && argc >= 7) {
        int dA = parseDifficulty(argv[3], &ppsA), dB = parseDifficulty(argv[5], &ppsB);
        pair((BotSpec){ atoi(argv[2]), dA, -1, ppsA }, (BotSpec){ atoi(argv[4]), dB, -1, ppsB },
             atoi(argv[6]), argc > 7 ? atoi(argv[7]) : 1);
    } else if (strcmp(argv[1], "chars") == 0 && argc >= 5) {
        characters(atoi(argv[2]), atoi(argv[3]), atoi(argv[4]), argc > 5 ? atoi(argv[5]) : 1);
    } else if (strcmp(argv[1], "solo") == 0 && argc >= 6) {
        int d = parseDifficulty(argv[3], &ppsA);
        solo((BotSpec){ atoi(argv[2]), d, argc > 7 ? atoi(argv[7]) : -1, ppsA }, atoi(argv[4]), atoi(argv[5]),
             argc > 6 ? atoi(argv[6]) : 1);
    } else if (strcmp(argv[1], "stamina") == 0) {
        staminaCaps();
    } else {
        fprintf(stderr, "bad arguments\n");
        return 1;
    }
    return 0;
}
