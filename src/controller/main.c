
#include "raylib.h"
#include "model/board.h"
#include "controller/input.h"
#include "model/tetrisLogic.h"
#include "model/bot.h"
#include "model/gameState.h"
#include "model/minos.h"
#include "shared/settings.h"
#include <stdio.h>
#include <enet/enet.h>
#include "view/block.h"
#include "view/preview.h"
#include "view/hold.h"
#include "view/menu.h"
#include "net/network.h"

int main(void) {
    // Initialization

    initializeENet();
    GameState *gameState = createGameState();
    Settings *settings = gameState->settings;

    InitWindow(settings->ScreenWidth, settings->ScreenHeight, "silly");
    SetExitKey(KEY_NULL);
    SetTargetFPS(settings->FrameRate);
    loadSettingsMenuFont(gameState->menuState->settingsMenu);

    // Main game loop
    int appliedFrameRate = 0;
    while (!WindowShouldClose()) {
        if (settings->FrameRate != appliedFrameRate) {
            SetTargetFPS(settings->FrameRate);
            appliedFrameRate = settings->FrameRate;
        }
        pollNetworkEvents(gameState);
        gameState->actionTextAge += GetFrameTime();
        if(gameState->menuState->running) {
            BeginDrawing();
            ClearBackground(BLACK);
            gameState->menuState->handle(gameState->menuState);
                if(gameState->menuState->whichMenu == gamingMenu) {
                    static float botTimer = 0;
                    botTimer += GetFrameTime();
                    if(settings->BotEnabled && botTimer >= 1.0f && !gameState->dead) {
                        botTimer = 0;
                        botTick(gameState);
                    }
                    if(gameState->dead) {
                        if(IsMouseButtonPressed(MOUSE_BUTTON_LEFT) || IsKeyPressed(KEY_ENTER)) resetGame(gameState);
                    } else {
                        handleInput(gameState);
                    }
                    drawBoards(gameState->boards, settings);
                    drawPreviewCol(gameState->previewCol, settings);
                    drawRightPreviewCol(gameState->rightPreviewCol, settings);
                    drawHold(gameState);
                    drawRightHold(gameState);
                    drawMino(gameState->mino, settings);
                    drawMino(gameState->ghostMino, settings);
                    drawRemoteMino(gameState, settings);
                    drawActionText(gameState);
                    if(gameState->dead) drawDeathPopup(gameState);
                }
                if(gameState->menuState->whichMenu == multiplayerMenu) {
                    if(gameState->dead) {
                        if(IsMouseButtonPressed(MOUSE_BUTTON_LEFT) || IsKeyPressed(KEY_ENTER)) resetGame(gameState);
                    } else {
                        handleInput(gameState);
                    }
                    drawBoards(gameState->boards, settings);
                    drawPreviewCol(gameState->previewCol, settings);
                    drawRightPreviewCol(gameState->rightPreviewCol, settings);
                    drawHold(gameState);
                    drawRightHold(gameState);
                    drawMino(gameState->mino, settings);
                    drawMino(gameState->ghostMino, settings);
                    drawRemoteMino(gameState, settings);
                    drawActionText(gameState);
                    if(gameState->dead) drawDeathPopup(gameState);
                }
            EndDrawing();
        }
        else {
            freeGameState(gameState);
            CloseWindow();
            return 0;
        }
    }
    //de-initialization
    freeGameState(gameState);
    CloseWindow();
    return 0;
}