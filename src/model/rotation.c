#include "model/rotation.h"
#include "model/tetrisLogic.h"
#include <stdio.h>
#include "view/block.h"
#include "model/minos.h"
#include "shared/settings.h"

void rotateLeftMinoJ(Mino *mino) {
    switch(mino->rotation) {
        case ROT_0:
            mino->block1->y+=2;
            mino->block2->x++; mino->block2->y++;
            mino->block3->x--; mino->block3->y--;
            break;
        case ROT_R:
            mino->block1->x-=2;
            mino->block2->x--; mino->block2->y++;
            mino->block3->x++; mino->block3->y--;
            break;
        case ROT_2:
            mino->block1->y-=2;
            mino->block2->x--; mino->block2->y--;
            mino->block3->x++; mino->block3->y++;
            break;
        case ROT_L:
            mino->block1->x+=2;
            mino->block2->x++; mino->block2->y--;
            mino->block3->x--; mino->block3->y++;
            break;
        default:
            printf("No such rotation?");
    }
}
void rotateLeftMinoL(Mino *mino) {
    switch(mino->rotation) {
        case ROT_0:
            mino->block1->x++; mino->block1->y++;
            mino->block2->x--; mino->block2->y--;
            mino->block3->x-=2;
            break;
        case ROT_R:
            mino->block1->x--; mino->block1->y++;
            mino->block2->x++; mino->block2->y--;
            mino->block3->y-=2;
            break;
        case ROT_2:
            mino->block1->x--; mino->block1->y--;
            mino->block2->x++; mino->block2->y++;
            mino->block3->x+=2;
            break;
        case ROT_L:
            mino->block1->x++; mino->block1->y--;
            mino->block2->x--; mino->block2->y++;
            mino->block3->y+=2;
            break;
        default:
            printf("No such rotation?");
    }
}

void rotateLeftMinoT(Mino *mino) {
    switch(mino->rotation) {
        case ROT_0:
            mino->block1->x++; mino->block1->y++;
            mino->block2->x--; mino->block2->y--;
            mino->block3->x--; mino->block3->y++;
            break;
        case ROT_R:
            mino->block1->x--; mino->block1->y++;
            mino->block2->x++; mino->block2->y--;
            mino->block3->x--; mino->block3->y--;
            break;
        case ROT_2:
            mino->block1->x--; mino->block1->y--;
            mino->block2->x++; mino->block2->y++;
            mino->block3->x++; mino->block3->y--;
            break;
        case ROT_L:
            mino->block1->x++; mino->block1->y--;
            mino->block2->x--; mino->block2->y++;
            mino->block3->x++; mino->block3->y++;
            break;
        default:
            printf("No such rotation?");
    }
}

void rotateLeftMinoS(Mino *mino) {
    switch(mino->rotation) {
        case ROT_0:
            mino->block1->x++; mino->block1->y++;
            mino->block2->x--; mino->block2->y++;
            mino->block3->x-=2;
            break;
        case ROT_R:
            mino->block1->x--; mino->block1->y++;
            mino->block2->x--; mino->block2->y--;
            mino->block3->y-=2;
            break;
        case ROT_2:
            mino->block1->x--; mino->block1->y--;
            mino->block2->x++; mino->block2->y--;
            mino->block3->x+=2;
            break;
        case ROT_L:
            mino->block1->x++; mino->block1->y--;
            mino->block2->x++; mino->block2->y++;
            mino->block3->y+=2;
            break;
        default:
            printf("No such rotation?");
    }
}
void rotateLeftMinoZ(Mino *mino) {
    switch(mino->rotation) {
        case ROT_0:
            mino->block1->y+=2;
            mino->block2->x--; mino->block2->y++;
            mino->block3->x--; mino->block3->y--;
            break;
        case ROT_R:
            mino->block1->x-=2;
            mino->block2->x--; mino->block2->y--;
            mino->block3->x++; mino->block3->y--;
            break;
        case ROT_2:
            mino->block1->y-=2;
            mino->block2->x++; mino->block2->y--;
            mino->block3->x++; mino->block3->y++;
            break;
        case ROT_L:
            mino->block1->x+=2;
            mino->block2->x++; mino->block2->y++;
            mino->block3->x--; mino->block3->y++;
            break;
        default:
            printf("No such rotation?");
    }
}

void rotateLeftMinoI(Mino *mino) {
    switch(mino->rotation) {
        case ROT_0:
            mino->block1->x++; mino->block1->y+=2;
            mino->anchor->y++;
            mino->block2->x--;
            mino->block3->x-=2; mino->block3->y--;
            break;
        case ROT_R:
            mino->block1->x-=2; mino->block1->y++;
            mino->anchor->x--;
            mino->block2->y--;
            mino->block3->x++; mino->block3->y-=2;
            break;
        case ROT_2:
            mino->block1->x--; mino->block1->y-=2;
            mino->anchor->y--;
            mino->block2->x++;
            mino->block3->x+=2; mino->block3->y++;
            break;
        case ROT_L:
            mino->block1->x+=2; mino->block1->y--;
            mino->anchor->x++;
            mino->block2->y++;
            mino->block3->x--; mino->block3->y+=2;
            break;
        default:
            printf("No such rotation?");
    }
}

void rotateRightMinoJ(Mino *mino) {
    switch(mino->rotation) {
        case ROT_0:
            mino->block1->x+=2;
            mino->block2->x++; mino->block2->y--;
            mino->block3->x--; mino->block3->y++;
            break;
        case ROT_R:
            mino->block1->y+=2;
            mino->block2->x++; mino->block2->y++;
            mino->block3->x--; mino->block3->y--;
            break;
        case ROT_2:
            mino->block1->x-=2;
            mino->block2->x--; mino->block2->y++;
            mino->block3->x++; mino->block3->y--;
            break;
        case ROT_L:
            mino->block1->y-=2;
            mino->block2->x--; mino->block2->y--;
            mino->block3->x++; mino->block3->y++;
            break;
        default:
            printf("No such rotation?");
    }
}
void rotateRightMinoL(Mino *mino) {
    switch(mino->rotation) {
        case ROT_0:
            mino->block1->x++; mino->block1->y--;
            mino->block2->x--; mino->block2->y++;
            mino->block3->y+=2;
            break;
        case ROT_R:
            mino->block1->x++; mino->block1->y++;
            mino->block2->x--; mino->block2->y--;
            mino->block3->x-=2;
            break;
        case ROT_2:
            mino->block1->x--; mino->block1->y++;
            mino->block2->x++; mino->block2->y--;
            mino->block3->y-=2;
            break;
        case ROT_L:
            mino->block1->x--; mino->block1->y--;
            mino->block2->x++; mino->block2->y++;
            mino->block3->x+=2;
            break;
        default:
            printf("No such rotation?");
    }
}
void rotateRightMinoT(Mino *mino) {
    switch(mino->rotation) {
        case ROT_0:
            mino->block1->x++; mino->block1->y--;
            mino->block2->x--; mino->block2->y++;
            mino->block3->x++; mino->block3->y++;
            break;
        case ROT_R:
            mino->block1->x++; mino->block1->y++;
            mino->block2->x--; mino->block2->y--;
            mino->block3->x--; mino->block3->y++;
            break;
        case ROT_2:
            mino->block1->x--; mino->block1->y++;
            mino->block2->x++; mino->block2->y--;
            mino->block3->x--; mino->block3->y--;
            break;
        case ROT_L:
            mino->block1->x--; mino->block1->y--;
            mino->block2->x++; mino->block2->y++;
            mino->block3->x++; mino->block3->y--;
            break;
        default:
            printf("No such rotation?");
    }
}
void rotateRightMinoS(Mino *mino) {
    switch(mino->rotation) {
        case ROT_0:
            mino->block1->x++; mino->block1->y--;
            mino->block2->x++; mino->block2->y++;
            mino->block3->y+=2;
            break;
        case ROT_R:
            mino->block1->x++; mino->block1->y++;
            mino->block2->x--; mino->block2->y++;
            mino->block3->x-=2;
            break;
        case ROT_2:
            mino->block1->x--; mino->block1->y++;
            mino->block2->x--; mino->block2->y--;
            mino->block3->y-=2;
            break;
        case ROT_L:
            mino->block1->x--; mino->block1->y--;
            mino->block2->x++; mino->block2->y--;
            mino->block3->x+=2;
            break;
        default:
            printf("No such rotation?");
    }
}
void rotateRightMinoZ(Mino *mino) {
    switch(mino->rotation) {
        case ROT_0:
            mino->block1->x+=2;
            mino->block2->x++; mino->block2->y++;
            mino->block3->x--; mino->block3->y++;
            break;
        case ROT_R:
            mino->block1->y+=2;
            mino->block2->x--; mino->block2->y++;
            mino->block3->x--; mino->block3->y--;
            break;
        case ROT_2:
            mino->block1->x-=2;
            mino->block2->x--; mino->block2->y--;
            mino->block3->x++; mino->block3->y--;
            break;
        case ROT_L:
            mino->block1->y-=2;
            mino->block2->x++; mino->block2->y--;
            mino->block3->x++; mino->block3->y++;
            break;
        default:
            printf("No such rotation?");
    }
}
void rotateRightMinoI(Mino *mino) {
    switch(mino->rotation) {
        case ROT_0:
            mino->block1->x+=2; mino->block1->y--;
            mino->anchor->x++;
            mino->block2->y++;
            mino->block3->x--; mino->block3->y+=2;
            break;
        case ROT_R:
            mino->block1->x++; mino->block1->y+=2;
            mino->anchor->y++;
            mino->block2->x--;
            mino->block3->x-=2; mino->block3->y--;
            break;
        case ROT_2:
            mino->block1->x-=2; mino->block1->y++;
            mino->anchor->x--;
            mino->block2->y--;
            mino->block3->x++; mino->block3->y-=2;
            break;
        case ROT_L:
            mino->block1->x--; mino->block1->y-=2;
            mino->anchor->y--;
            mino->block2->x++;
            mino->block3->x+=2; mino->block3->y++;
            break;
        default:
            printf("No such rotation?");
    }
}

bool isRotationLegal(GameState *gameState) {
    Settings *settings = gameState->settings;
    if(!isRightLegal(gameState)) return false;
    if(!isLeftLegal(gameState)) return false;
    if(!isDownLegal(gameState)) return false;
    return true;
}


// SRS wall kick data (guideline). Indexed [from][to][test][x,y], y is UP-positive.
static const int KICKS_JLSTZ[4][4][5][2] = {
    [0][1] = {{0,0},{-1,0},{-1,1},{0,-2},{-1,-2}},
    [0][3] = {{0,0},{1,0},{1,1},{0,-2},{1,-2}},
    [1][0] = {{0,0},{1,0},{1,-1},{0,2},{1,2}},
    [1][2] = {{0,0},{1,0},{1,-1},{0,2},{1,2}},
    [2][1] = {{0,0},{-1,0},{-1,1},{0,-2},{-1,-2}},
    [2][3] = {{0,0},{1,0},{1,1},{0,-2},{1,-2}},
    [3][0] = {{0,0},{-1,0},{-1,-1},{0,2},{-1,2}},
    [3][2] = {{0,0},{-1,0},{-1,-1},{0,2},{-1,2}},
};
static const int KICKS_I[4][4][5][2] = {
    [0][1] = {{0,0},{-2,0},{1,0},{-2,-1},{1,2}},
    [0][3] = {{0,0},{-1,0},{2,0},{-1,2},{2,-1}},
    [1][0] = {{0,0},{2,0},{-1,0},{2,1},{-1,-2}},
    [1][2] = {{0,0},{-1,0},{2,0},{-1,2},{2,-1}},
    [2][1] = {{0,0},{1,0},{-2,0},{1,-2},{-2,1}},
    [2][3] = {{0,0},{2,0},{-1,0},{2,1},{-1,-2}},
    [3][0] = {{0,0},{1,0},{-2,0},{1,-2},{-2,1}},
    [3][2] = {{0,0},{-2,0},{1,0},{-2,-1},{1,2}},
};

static void applyBasicRotation(Mino *mino, bool clockwise) {
    if(!clockwise) {
        switch(mino->minoType) {
            case MinoJ: rotateLeftMinoJ(mino); break;
            case MinoL: rotateLeftMinoL(mino); break;
            case MinoT: rotateLeftMinoT(mino); break;
            case MinoS: rotateLeftMinoS(mino); break;
            case MinoZ: rotateLeftMinoZ(mino); break;
            case MinoI: rotateLeftMinoI(mino); break;
            default: break;
        }
    } else {
        switch(mino->minoType) {
            case MinoJ: rotateRightMinoJ(mino); break;
            case MinoL: rotateRightMinoL(mino); break;
            case MinoT: rotateRightMinoT(mino); break;
            case MinoS: rotateRightMinoS(mino); break;
            case MinoZ: rotateRightMinoZ(mino); break;
            case MinoI: rotateRightMinoI(mino); break;
            default: break;
        }
    }
}

// Returns -1 if the rotation failed, 0 if basic rotation sufficed,
// otherwise the kick test index (1-4) that made it possible (a "spin").
static int tryRotateSRS(GameState *gameState, bool clockwise) {
    Mino *mino = gameState->mino;
    if (mino == NULL || mino->minoType == MinoO) return -1;

    int from = mino->rotation;
    int to = clockwise ? (from + 1) % 4 : (from + 3) % 4;
    const int (*kicks)[2] = (mino->minoType == MinoI) ? KICKS_I[from][to] : KICKS_JLSTZ[from][to];

    Mino *original = copyMino(mino);
    applyBasicRotation(mino, clockwise);
    Mino *basic = copyMino(mino);

    for (int test = 0; test < 5; test++) {
        copyMinoPosition(basic, mino);
        moveMinoX(mino, kicks[test][0]);
        moveMinoY(mino, -kicks[test][1]);
        if (isLocationLegal(gameState)) {
            mino->rotation = (Rotation)to;
            freeMino(original);
            freeMino(basic);
            return test;
        }
    }
    freeMino(mino);
    gameState->mino = original;
    freeMino(basic);
    return -1;
}

static void rotateWithSpinText(GameState *gameState, bool clockwise) {
    int kickUsed = tryRotateSRS(gameState, clockwise);
    if (kickUsed < 0) return;
    gameState->lastActionWasRotation = true;
    gameState->lastKickTest = kickUsed;
    correctMinoPos(gameState);
    copyMinoPosition(gameState->mino, gameState->ghostMino);
    softDropGhost(gameState);
}

void rotateLeft(GameState *gameState) {
    rotateWithSpinText(gameState, false);
}

void rotateRight(GameState *gameState) {
    rotateWithSpinText(gameState, true);
}

// 180-degree rotation: two successive SRS 90-degree clockwise rotations with
// wall kicks, applied atomically — if the second step fails, the piece is
// restored to its original state (never left at 90 degrees).
void rotate180(GameState *gameState) {
    Mino *mino = gameState->mino;
    if (mino == NULL || mino->minoType == MinoO) return;

    Mino *original = copyMino(mino);
    int kick1 = tryRotateSRS(gameState, true);
    if (kick1 < 0) { freeMino(original); return; } // mino already restored
    int kick2 = tryRotateSRS(gameState, true);
    if (kick2 < 0) {
        // second 90 failed: revert all the way to the pre-180 state
        freeMino(gameState->mino);
        gameState->mino = original;
        copyMinoPosition(gameState->mino, gameState->ghostMino);
        softDropGhost(gameState);
        return;
    }
    freeMino(original);
    gameState->lastActionWasRotation = true;
    gameState->lastKickTest = kick2; // spin judged by the final 90-degree step
    correctMinoPos(gameState);
    copyMinoPosition(gameState->mino, gameState->ghostMino);
    softDropGhost(gameState);
}
