#ifndef MODEL_CHEATS_H
#define MODEL_CHEATS_H
// W-322: cheat commands typed into the chat ("/send 4"). Offline only (solo and
// vs bot): online they are refused before they are parsed and never sent. A
// command that changes the game marks it (CheatState.used): the stats panel and
// the results card show CHEATS, and the replay is not saved (replaySave).
#include <stdbool.h>
#include <stddef.h>
#include "model/gameState.h"
typedef enum CheatId {
    CHEAT_NONE,
    CHEAT_HELP,
    CHEAT_SEND,        // /send N       N garbage lines to the bot (vs bot only)
    CHEAT_GARBAGE,     // /garbage N    N garbage lines queued for yourself
    CHEAT_GIVE,        // /give N [charge]
    CHEAT_STAMINA,     // /stamina full
    CHEAT_NOSTAMINA,   // /nostamina    toggle: stamina stays full
    CHEAT_GODMODE,     // /godmode      toggle: a top-out wipes the board instead
    CHEAT_CLEAR,       // /clear        empty your board
    CHEAT_PIECE,       // /piece T      the next piece
    CHEAT_CD_RESET,    // /cd reset     ability cooldowns to 0, undo charges refilled
    CHEAT_ZEN,         // /zen          Jiawei: charge enough for Zen
    CHEAT_BOT_PAUSE,   // /bot pause
    CHEAT_BOT_RESUME,  // /bot resume
    CHEAT_SPEED,       // /speed X      the bot's pieces per second
    CHEAT_NOFUSE       // /nofuse       toggle: no incense fuse (W-360)
} CheatId;
typedef struct CheatCmd {
    CheatId id;
    int n;          // line count, charge
    float x;        // bot pps
    int piece;      // bag id (I_MINO .. Z_MINO)
} CheatCmd;
#define CHEAT_LINES_MAX 40
#define CHEAT_GIVE_MAX 1000
#define CHEAT_SPEED_MIN 0.1f
#define CHEAT_SPEED_MAX 10.0f
typedef enum CheatOutcome {
    CHEAT_NOT_COMMAND,      // the line does not start with '/'
    CHEAT_OK,
    CHEAT_ERROR,            // bad command / arguments / not available here
    CHEAT_REJECTED_ONLINE   // any command in an online lobby or match
} CheatOutcome;
#define CHEAT_ONLINE_MESSAGE "commands are disabled in multiplayer"
// Parses one line. False with a short reason in err (usage or unknown command).
bool cheatParse(const char *line, CheatCmd *out, char *err, size_t errCap);
// Applies a parsed command to the local player (and its bot). The reply is
// one or more '\n'-separated lines for the chat log.
CheatOutcome cheatApply(GameState *gs, const CheatCmd *cmd, char *reply, size_t cap);
// Parse + apply; online refuses every command without parsing it.
CheatOutcome cheatRun(GameState *gs, const char *line, bool online, char *reply, size_t cap);
// Per frame in an offline match: keeps /nostamina's stamina full and turns a
// /godmode top-out into a wiped board.
void cheatTick(GameState *gs);
// resetGame: every toggle off, the bot's /speed undone, the CHEATS mark cleared.
void cheatResetGame(GameState *gs);
#endif
