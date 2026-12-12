#include "model/bot.h"
#include "model/tetrisLogic.h"
#include "model/rotation.h"
#include "model/minos.h"
#include "model/randomizer.h"
#include "model/board.h"
#include "view/block.h"
#include "shared/settings.h"
#include "shared/definitions.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

static const char *minoName(MinoType type) {
    switch (type) {
        case MinoI: return "I";
        case MinoO: return "O";
        case MinoT: return "T";
        case MinoL: return "L";
        case MinoJ: return "J";
        case MinoS: return "S";
        case MinoZ: return "Z";
        default: return "?";
    }
}

void buildBotPrompt(GameState *gameState, char *out, size_t outSize) {
    Board *board = gameState->boards->leftBoard;
    Settings *settings = gameState->settings;
    int pos = snprintf(out, outSize,
        "You play Tetris on a %dx%d grid, rows listed top to bottom, # is filled, . is empty. "
        "Reply ONLY with JSON: {\"column\": X, \"rotations\": Y} where X is the target column (0-%d) "
        "for the falling piece's anchor and Y is clockwise rotations 0-3. Board: ",
        settings->GridWidth, settings->GridHeight, settings->GridWidth - 1);
    for (int y = 0; y < board->yBlocks && pos > 0; y++) {
        pos += snprintf(out + pos, outSize - pos, y == 0 ? "[" : ",[");
        for (int x = 0; x < board->xBlocks && pos > 0; x++)
            pos += snprintf(out + pos, outSize - pos, "%c", getBlock(board, x, y)->occupied ? '#' : '.');
        pos += snprintf(out + pos, outSize - pos, "]");
    }
    snprintf(out + pos, outSize - pos, " Current piece: %s. Next: %s.",
        gameState->mino ? minoName(gameState->mino->minoType) : "?",
        minoName((MinoType)peekBag(gameState->bags, 0)));
}

bool parseBotResponse(const char *json, int *column, int *rotations) {
    if (!json) return false;
    const char *col = strstr(json, "column");
    const char *rot = strstr(json, "rotations");
    if (!col || !rot) return false;
    col = strchr(col, ':'); rot = strchr(rot, ':');
    if (!col || !rot) return false;
    *column = (int)strtol(col + 1, NULL, 10);
    *rotations = (int)strtol(rot + 1, NULL, 10);
    return *column >= 0 && *column < 10 && *rotations >= 0 && *rotations < 4;
}

void botTick(GameState *gameState) {
    if (getenv("MISTRAL_API_KEY") == NULL || gameState->mino == NULL || gameState->dead) return;

    char prompt[2048];
    buildBotPrompt(gameState, prompt, sizeof(prompt));

    char payload[4096];
    snprintf(payload, sizeof(payload),
        "{\"model\":\"mistral-small-latest\",\"max_tokens\":64,\"messages\":[{\"role\":\"user\",\"content\":\"%s\"}]}",
        prompt);
    // JSON-escape the payload (prompts contain no quotes/backslashes, only newlines->none here)
    for (char *p = payload; *p; p++) {
        if (*p == '\n') { *p = ' '; }
    }

    char cmd[4600];
    snprintf(cmd, sizeof(cmd),
        "curl -s --max-time 10 https://api.mistral.ai/v1/chat/completions "
        "-H \"Authorization: Bearer %s\" -H \"Content-Type: application/json\" -d '%s'",
        getenv("MISTRAL_API_KEY"), payload);

    FILE *fp = popen(cmd, "r");
    if (!fp) return;
    char response[4096] = {0};
    size_t n = fread(response, 1, sizeof(response) - 1, fp);
    pclose(fp);
    if (n == 0) return;

    int column = -1, rotations = 0;
    if (!parseBotResponse(response, &column, &rotations)) return;

    Mino *mino = gameState->mino;
    int targetRot = ((mino->rotation + rotations) % 4 + 4) % 4;
    int guard = 0;
    while (mino->rotation != targetRot && guard++ < 4) rotateRight(gameState);
    guard = 0;
    while (mino->anchor->x < column && guard++ < 12) moveRight(gameState);
    guard = 0;
    while (mino->anchor->x > column && guard++ < 12) moveLeft(gameState);
    spawnMino(gameState);
}
