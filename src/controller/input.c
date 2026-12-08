#include "controller/input.h"
#include "raylib.h"
#include "model/gameState.h"
#include "model/minos.h"
#include "model/tetrisLogic.h"
#include "model/rotation.h"
#include "shared/settings.h"
#include "view/hold.h"
#include "net/network.h"
#include "model/lineSends.h"
//#include <stdio.h>

void handleInput(GameState *gameState) {
    Settings *settings = gameState->settings;
    if(IsKeyPressed(settings->HardDrop)) {
        spawnMino(gameState);
        recieveLines(gameState);
        sendInput(gameState, INPUT_HARD_DROP);
    }
    if(IsKeyPressed(settings->SoftDrop)) {
        softDrop(gameState);
        sendInput(gameState, INPUT_SOFT_DROP);
    }
    if(IsKeyPressed(settings->Hold)) {
        hold(gameState);
        sendInput(gameState, INPUT_HOLD);
    }

    if(IsKeyPressed(settings->MoveLeft)) {
        moveLeft(gameState);
        sendInput(gameState, INPUT_MOVE_LEFT);
    }
    else if(IsKeyDown(settings->MoveLeft)) {
        gameState->DAStimer += GetFrameTime();
        if(gameState->DAStimer >= settings->Das) moveLeftDAS(gameState);
    }
    else if(IsKeyUp(settings->MoveRight)) gameState->DAStimer = 0;


    if(IsKeyPressed(settings->MoveRight)) {
        moveRight(gameState);
        sendInput(gameState, INPUT_MOVE_RIGHT);
    }
    else if(IsKeyDown(settings->MoveRight)) {
        gameState->DAStimer += GetFrameTime();
        if(gameState->DAStimer >= settings->Das) moveRightDAS(gameState);
    }
    else if(IsKeyUp(settings->MoveLeft)) gameState->DAStimer = 0;

    if(IsKeyPressed(settings->RotateLeft)) {
        rotateLeft(gameState);
        sendInput(gameState, INPUT_ROTATE_LEFT);
    }
    if(IsKeyPressed(settings->RotateRight)) {
        rotateRight(gameState);
        sendInput(gameState, INPUT_ROTATE_RIGHT);
    }
}
