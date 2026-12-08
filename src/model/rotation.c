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

static bool tryRotateSRS(GameState *gameState, bool clockwise) {
    Mino *mino = gameState->mino;
    if (mino->minoType == MinoO) return false;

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
            return true;
        }
    }
    freeMino(mino);
    gameState->mino = original;
    freeMino(basic);
    return false;
}

void rotateLeft(GameState *gameState) {
    if(!tryRotateSRS(gameState, false)) return;
    gameState->pendingSpinType = gameState->mino->minoType;
    char letter = "iotljsz"[gameState->mino->minoType];
    char text[16];
    snprintf(text, sizeof(text), "%c-spin", letter);
    setActionText(gameState, text);
    correctMinoPos(gameState);
    copyMinoPosition(gameState->mino, gameState->ghostMino);
    softDropGhost(gameState);
}

void rotateRight(GameState *gameState) {
    if(!tryRotateSRS(gameState, true)) return;
    gameState->pendingSpinType = gameState->mino->minoType;
    char letter = "iotljsz"[gameState->mino->minoType];
    char text[16];
    snprintf(text, sizeof(text), "%c-spin", letter);
    setActionText(gameState, text);
    correctMinoPos(gameState);
    copyMinoPosition(gameState->mino, gameState->ghostMino);
    softDropGhost(gameState);
}

void rotate180(GameState *gameState) {
    rotateRight(gameState);
    rotateRight(gameState);
}
