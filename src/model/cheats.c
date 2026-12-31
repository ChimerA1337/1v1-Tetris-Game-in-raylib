#include "model/cheats.h"
#include "model/board.h"
#include "model/minos.h"
#include "model/randomizer.h"
#include "model/tetorisuLogic.h"
#include "shared/characters.h"
#include "shared/definitions.h"
#include "view/block.h"
#include "view/preview.h"
#include "view/theme.h"
#include "view/menu.h"
#include "shared/settings.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHEAT_TOKENS 4
#define CHEAT_TOKEN_LEN 24

// Splits "/give 10 charge" into lower-case tokens without the slash.
static int tokenize(const char *line, char tok[CHEAT_TOKENS][CHEAT_TOKEN_LEN]) {
    int n = 0;
    const char *p = line;
    while (*p == ' ') p++;
    if (*p == '/') p++;
    while (*p) {
        while (*p == ' ') p++;
        if (!*p) break;
        if (n == CHEAT_TOKENS) return n + 1;  // too many words
        int len = 0;
        while (*p && *p != ' ') {
            if (len < CHEAT_TOKEN_LEN - 1) tok[n][len++] = (char)tolower((unsigned char)*p);
            else return CHEAT_TOKENS + 1;     // an absurdly long word: refuse
            p++;
        }
        tok[n][len] = '\0';
        n++;
    }
    return n;
}
// A whole-number argument within [lo, hi]; nothing else may follow the digits.
static bool parseInt(const char *s, int lo, int hi, int *out) {
    if (s == NULL || *s == '\0') return false;
    char *end = NULL;
    long v = strtol(s, &end, 10);
    if (end == s || *end != '\0' || v < lo || v > hi) return false;
    *out = (int)v;
    return true;
}
static bool parseFloat(const char *s, float lo, float hi, float *out) {
    if (s == NULL || *s == '\0') return false;
    char *end = NULL;
    float v = strtof(s, &end);
    if (end == s || *end != '\0' || !(v >= lo && v <= hi)) return false;
    *out = v;
    return true;
}
static int pieceFromName(const char *s) {
    if (s == NULL || s[0] == '\0' || s[1] != '\0') return 0;
    switch (s[0]) {
        case 'i': return I_MINO;
        case 'o': return O_MINO;
        case 't': return T_MINO;
        case 'l': return L_MINO;
        case 'j': return J_MINO;
        case 's': return S_MINO;
        case 'z': return Z_MINO;
        default: return 0;
    }
}
static bool fail(char *err, size_t cap, const char *msg) {
    if (err != NULL && cap > 0) snprintf(err, cap, "%s", msg);
    return false;
}
bool cheatParse(const char *line, CheatCmd *out, char *err, size_t errCap) {
    memset(out, 0, sizeof(*out));
    if (line == NULL || line[0] != '/') return fail(err, errCap, "commands start with /");
    char tok[CHEAT_TOKENS][CHEAT_TOKEN_LEN];
    int n = tokenize(line, tok);
    if (n <= 0) return fail(err, errCap, "type /help for the commands");
    if (n > CHEAT_TOKENS) return fail(err, errCap, "too many words - try /help");
    const char *c = tok[0];
    const char *a1 = n > 1 ? tok[1] : NULL;
    const char *a2 = n > 2 ? tok[2] : NULL;
    if (!strcmp(c, "help") || !strcmp(c, "?")) {
        out->id = CHEAT_HELP;
        return true;
    }
    if (!strcmp(c, "send") || !strcmp(c, "garbage")) {
        bool send = c[0] == 's';
        if (n != 2 || !parseInt(a1, 1, CHEAT_LINES_MAX, &out->n))
            return fail(err, errCap, send ? "usage: /send N  (1-40 lines)" : "usage: /garbage N  (1-40 lines)");
        out->id = send ? CHEAT_SEND : CHEAT_GARBAGE;
        return true;
    }
    if (!strcmp(c, "give")) {
        // "/give N" means charge; "/give N charge" says it outright
        if (n < 2 || n > 3 || !parseInt(a1, 1, CHEAT_GIVE_MAX, &out->n) || (a2 != NULL && strcmp(a2, "charge") != 0))
            return fail(err, errCap, "usage: /give N [charge]  (N 1-1000)");
        out->id = CHEAT_GIVE;
        return true;
    }
    if (!strcmp(c, "stamina")) {
        if (n != 2 || (strcmp(a1, "full") != 0 && strcmp(a1, "max") != 0))
            return fail(err, errCap, "usage: /stamina full");
        out->id = CHEAT_STAMINA;
        return true;
    }
    if (!strcmp(c, "nostamina") || !strcmp(c, "godmode") || !strcmp(c, "clear") || !strcmp(c, "zen") ||
        !strcmp(c, "nofuse")) {
        if (n != 1) {
            char msg[48];
            snprintf(msg, sizeof(msg), "usage: /%s  (no arguments)", c);
            return fail(err, errCap, msg);
        }
        out->id = !strcmp(c, "nostamina") ? CHEAT_NOSTAMINA : !strcmp(c, "godmode") ? CHEAT_GODMODE
                : !strcmp(c, "clear") ? CHEAT_CLEAR : !strcmp(c, "nofuse") ? CHEAT_NOFUSE : CHEAT_ZEN;
        return true;
    }
    if (!strcmp(c, "piece")) {
        if (n != 2 || (out->piece = pieceFromName(a1)) == 0)
            return fail(err, errCap, "usage: /piece I, O, T, S, Z, J or L");
        out->id = CHEAT_PIECE;
        return true;
    }
    if (!strcmp(c, "cd")) {
        if (n != 2 || strcmp(a1, "reset") != 0) return fail(err, errCap, "usage: /cd reset");
        out->id = CHEAT_CD_RESET;
        return true;
    }
    if (!strcmp(c, "bot")) {
        if (n == 2 && !strcmp(a1, "pause")) { out->id = CHEAT_BOT_PAUSE; return true; }
        if (n == 2 && (!strcmp(a1, "resume") || !strcmp(a1, "play"))) { out->id = CHEAT_BOT_RESUME; return true; }
        return fail(err, errCap, "usage: /bot pause or /bot resume");
    }
    if (!strcmp(c, "speed")) {
        if (n != 2 || !parseFloat(a1, CHEAT_SPEED_MIN, CHEAT_SPEED_MAX, &out->x))
            return fail(err, errCap, "usage: /speed X  (bot pieces/s, 0.1-10)");
        out->id = CHEAT_SPEED;
        return true;
    }
    char msg[64];
    snprintf(msg, sizeof(msg), "unknown command /%.20s - try /help", c);
    return fail(err, errCap, msg);
}
static void say(char *reply, size_t cap, const char *fmt, const char *arg) {
    if (reply == NULL || cap == 0) return;
    snprintf(reply, cap, fmt, arg);
}
// Empties the board but keeps the falling piece; zen lines go too.
static void wipeBoard(GameState *gs) {
    Board *board = gs->boards->leftBoard;
    for (int x = 0; x < board->xBlocks; x++)
        for (int y = 0; y < board->yBlocks; y++) {
            Block *b = getBlock(board, x, y);
            b->occupied = false;
            b->color = (y < BUFFER_ROWS) ? THEME_WELL_FADE : THEME_WELL;
        }
    if (gs->zoneActive) gs->zoneLines = 0;
    undoClear(gs);
    if (gs->mino != NULL && gs->ghostMino != NULL) {
        copyMinoPosition(gs->mino, gs->ghostMino);
        softDropGhost(gs);
    }
}
// The next piece becomes `piece`: swapped with the first of that kind still
// in the bag the next piece comes from, so that bag keeps its seven. If that
// bag has dealt its last one already, it is borrowed from the following bag
// (the two bags together still hold the same pieces).
// The next piece becomes `piece`: swapped forward if it is still in the bag
// being dealt, otherwise written over the next slot. The bag after it is never
// touched, so the cheat cannot leave a lasting skew in the randomizer.
static bool forceNextPiece(GameState *gs, int piece) {
    Bags *bags = gs->bags;
    if (bags == NULL) return false;
    int *bag = bags->bag1;
    int next = -1;
    for (int i = 0; i < bags->size; i++) if (bag[i] != 0) { next = i; break; }
    if (next < 0) {  // bag1 is used up: the next piece is bag2's first
        bag = bags->bag2;
        for (int i = 0; i < bags->size; i++) if (bag[i] != 0) { next = i; break; }
        if (next < 0) return false;
    }
    for (int i = next; i < bags->size; i++)
        if (bag[i] == piece) { swap(&bag[next], &bag[i]); return true; }
    bag[next] = piece;
    return true;
}
static const char *pieceName(int piece) {
    static const char *names[] = { "?", "I", "O", "T", "L", "J", "S", "Z" };
    return piece >= 1 && piece <= 7 ? names[piece] : "?";
}
CheatOutcome cheatApply(GameState *gs, const CheatCmd *cmd, char *reply, size_t cap) {
    GameState *bot = gs->botState;
    char buf[96];
    switch (cmd->id) {
        case CHEAT_HELP:
            say(reply, cap, "%s",
                "/send N  /garbage N  /give N [charge]  /clear\n"
                "/stamina full  /nostamina  /nofuse  /godmode  /cd reset (+undos)\n"
                "/piece T  /zen (Jiawei)  /bot pause, /bot resume  /speed X\n"
                "offline only; a game with cheats shows CHEATS");
            return CHEAT_OK;  // reading the list is not a cheat
        case CHEAT_SEND:
            if (bot == NULL) {
                say(reply, cap, "%s", "no opponent in solo - /garbage N sends lines to yourself");
                return CHEAT_ERROR;
            }
            bot->linesToRecieve += cmd->n;
            snprintf(buf, sizeof(buf), "sent %d line%s to the bot", cmd->n, cmd->n == 1 ? "" : "s");
            break;
        case CHEAT_GARBAGE:
            gs->linesToRecieve += cmd->n;
            snprintf(buf, sizeof(buf), "%d garbage line%s incoming", cmd->n, cmd->n == 1 ? "" : "s");
            break;
        case CHEAT_GIVE: {
            float before = gs->abilityCharge;
            gs->abilityCharge += (float)cmd->n;
            if (gs->abilityCharge > ABILITY_CHARGE_MAX) gs->abilityCharge = ABILITY_CHARGE_MAX;
            snprintf(buf, sizeof(buf), "charge %.0f (+%.0f%s)", gs->abilityCharge, gs->abilityCharge - before,
                     gs->abilityCharge >= ABILITY_CHARGE_MAX ? ", max" : "");
            break;
        }
        case CHEAT_STAMINA:
            gs->stamina = gs->staminaMax;
            snprintf(buf, sizeof(buf), "stamina full");
            break;
        case CHEAT_NOSTAMINA:
            gs->cheats.noStamina = !gs->cheats.noStamina;
            if (gs->cheats.noStamina) gs->stamina = gs->staminaMax;
            snprintf(buf, sizeof(buf), "infinite stamina %s", gs->cheats.noStamina ? "on" : "off");
            break;
        case CHEAT_NOFUSE:   // W-360: the incense fuse stays out, yours and the bot's
            gs->cheats.noFuse = !gs->cheats.noFuse;
            if (bot != NULL) bot->cheats.noFuse = gs->cheats.noFuse;
            snprintf(buf, sizeof(buf), "incense fuse %s", gs->cheats.noFuse ? "off" : "on");
            break;
        case CHEAT_GODMODE:
            gs->cheats.godmode = !gs->cheats.godmode;
            snprintf(buf, sizeof(buf), "godmode %s", gs->cheats.godmode ? "on: a top-out wipes the board" : "off");
            break;
        case CHEAT_CLEAR:
            wipeBoard(gs);
            snprintf(buf, sizeof(buf), "board cleared");
            break;
        case CHEAT_PIECE:
            if (!forceNextPiece(gs, cmd->piece)) {
                say(reply, cap, "%s", "could not reach that piece in the bag");
                return CHEAT_ERROR;
            }
            updatePreviewCol(gs->previewCol, gs->bags);
            undoClear(gs);   // an undo would put the old bag back
            snprintf(buf, sizeof(buf), "next piece: %s", pieceName(cmd->piece));
            break;
        case CHEAT_CD_RESET:
            gs->cooldownA = gs->cooldownS = gs->cooldownD = 0;
            gs->undo.charges = UNDO_CHARGES;
            snprintf(buf, sizeof(buf), "cooldowns reset, undos refilled");
            break;
        case CHEAT_ZEN:
            if (gs->characterId != CHARACTER_JIAWEI) {
                say(reply, cap, "%s", "/zen is Jiawei's ultimate");
                return CHEAT_ERROR;
            }
            if (gs->zoneActive) {
                say(reply, cap, "%s", "already in Zen");
                return CHEAT_ERROR;
            }
            if (gs->abilityCharge < ZEN_COST) gs->abilityCharge = ZEN_COST;
            gs->cooldownD = 0;
            // W-460: the key the player bound for ability 3 (D by default)
            snprintf(buf, sizeof(buf), "Zen ready - press %s",
                     gs->settings != NULL ? keyDisplayName(gs->settings->Ability3) : "D");
            break;
        case CHEAT_BOT_PAUSE:
        case CHEAT_BOT_RESUME:
            if (bot == NULL) {
                say(reply, cap, "%s", "no bot in this game");
                return CHEAT_ERROR;
            }
            gs->cheats.botPaused = cmd->id == CHEAT_BOT_PAUSE;
            snprintf(buf, sizeof(buf), "bot %s", gs->cheats.botPaused ? "paused" : "resumed");
            break;
        case CHEAT_SPEED:
            if (bot == NULL) {
                say(reply, cap, "%s", "no bot in this game");
                return CHEAT_ERROR;
            }
            if (!gs->cheats.botSpeedSet) {
                gs->cheats.botSpeedSet = true;
                gs->cheats.botPpsOrig = bot->botWeights.pps;
                gs->cheats.botIgnoreStaminaOrig = bot->botWeights.ignoreStamina;
                gs->cheats.botStaminaPaceOrig = bot->botWeights.staminaPace;
            }
            // the asked pace, not the stamina's: the bot ignores stamina from here
            bot->botWeights.pps = cmd->x;
            bot->botWeights.ignoreStamina = 1;
            bot->botWeights.staminaPace = 0;
            bot->botInterval = 0;
            snprintf(buf, sizeof(buf), "bot speed %.1f pieces/s (stamina off)", cmd->x);
            break;
        default:
            say(reply, cap, "%s", "unknown command - try /help");
            return CHEAT_ERROR;
    }
    gs->cheats.used = true;
    say(reply, cap, "%s", buf);
    return CHEAT_OK;
}
CheatOutcome cheatRun(GameState *gs, const char *line, bool online, char *reply, size_t cap) {
    if (line == NULL || line[0] != '/') return CHEAT_NOT_COMMAND;
    if (online) {
        say(reply, cap, "%s", CHEAT_ONLINE_MESSAGE);
        return CHEAT_REJECTED_ONLINE;
    }
    CheatCmd cmd;
    char err[96];
    if (!cheatParse(line, &cmd, err, sizeof(err))) {
        say(reply, cap, "%s", err);
        return CHEAT_ERROR;
    }
    return cheatApply(gs, &cmd, reply, cap);
}
void cheatTick(GameState *gs) {
    if (gs->cheats.noStamina) gs->stamina = gs->staminaMax;
    if (gs->cheats.godmode && gs->dead) {
        wipeBoard(gs);
        gs->dead = false;
        setActionText(gs, "godmode");
    }
}
void cheatResetGame(GameState *gs) {
    GameState *bot = gs->botState;
    if (bot != NULL && gs->cheats.botSpeedSet) {
        bot->botWeights.pps = gs->cheats.botPpsOrig;
        bot->botWeights.ignoreStamina = gs->cheats.botIgnoreStaminaOrig;
        bot->botWeights.staminaPace = gs->cheats.botStaminaPaceOrig;
        bot->botInterval = 0;
    }
    memset(&gs->cheats, 0, sizeof(gs->cheats));
}
