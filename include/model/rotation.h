#ifndef ROTATION_H
#define ROTATION_H
#include "model/gameState.h"
typedef enum Rotation {
    ROT_0,
    ROT_R,
    ROT_2,
    ROT_L
} Rotation;
void rotateLeftMinoJ(Mino *mino);
void rotateLeftMinoL(Mino *mino);
void rotateLeftMinoT(Mino *mino);
void rotateLeftMinoS(Mino *mino);
void rotateLeftMinoZ(Mino *mino);
void rotateLeftMinoI(Mino *mino);
void rotateRightMinoJ(Mino *mino);
void rotateRightMinoL(Mino *mino);
void rotateRightMinoT(Mino *mino);
void rotateRightMinoS(Mino *mino);
void rotateRightMinoZ(Mino *mino);
void rotateRightMinoI(Mino *mino);
extern const int KICKS_JLSTZ[4][4][5][2];
extern const int KICKS_I[4][4][5][2];
extern const int KICKS_180_JLSTZ[4][5][2];
extern const int KICKS_180_I[4][5][2];
void rotateLeft(GameState *gameState);
void rotateRight(GameState *gameState);
void rotate180(GameState *gameState);
#endif
