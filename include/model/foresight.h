#ifndef FORESIGHT_H
#define FORESIGHT_H
#include "model/gameState.h"
#include <stdbool.h>
typedef struct ForesightSolution {
    bool found;
    int depth;
    int lines;
    int rot[FORESIGHT_MAX_PIECES];
    int col[FORESIGHT_MAX_PIECES];
    int types[FORESIGHT_MAX_PIECES];
    int cells[FORESIGHT_MAX_PIECES][4][2];
} ForesightSolution;
bool foresightSearch(GameState *gameState, ForesightSolution *sol);
#endif
