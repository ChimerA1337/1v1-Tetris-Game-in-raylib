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
        sendBoardState(gameState);
        sendPreviewCol(gameState);
        recieveLines(gameState);
    }
    if(IsKeyPressed(settings->SoftDrop)) softDrop(gameState);
    if(IsKeyPressed(settings->Hold)) {
        hold(gameState);
        sendHold(gameState);
    }

    if(IsKeyPressed(settings->MoveLeft)) moveLeft(gameState);
    else if(IsKeyDown(settings->MoveLeft)) {
        gameState->DAStimer += GetFrameTime();
        if(gameState->DAStimer >= settings->Das) moveLeftDAS(gameState);
    }
    else if(IsKeyUp(settings->MoveRight)) gameState->DAStimer = 0;

    
    if(IsKeyPressed(settings->MoveRight)) moveRight(gameState);
    else if(IsKeyDown(settings->MoveRight)) {
        gameState->DAStimer += GetFrameTime();
        if(gameState->DAStimer >= settings->Das) moveRightDAS(gameState);
    }
    else if(IsKeyUp(settings->MoveLeft)) gameState->DAStimer = 0;
    
    if(IsKeyPressed(settings->RotateLeft)) rotateLeft(gameState);
    if(IsKeyPressed(settings->RotateRight)) rotateRight(gameState);
}