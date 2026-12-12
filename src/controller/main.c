
#include "raylib.h"
#include "model/board.h"
#include "controller/input.h"
#include "model/tetrisLogic.h"
#include "model/bot.h"
#include "model/gameState.h"
#include "model/minos.h"
#include "model/lineSends.h"
#include "shared/settings.h"
#include <stdio.h>
#include <enet/enet.h>
#include "view/block.h"
#include "view/preview.h"
#include "view/hold.h"
#include "view/menu.h"
#include "view/stats.h"
#include "view/layout.h"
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
    WhichMenu prevMenu = mainMenu;
    float layoutDebugTimer = 0;
    while (!WindowShouldClose()) {
        if (settings->FrameRate != appliedFrameRate) {
            SetTargetFPS(settings->FrameRate);
            appliedFrameRate = settings->FrameRate;
        }
        pollNetworkEvents(gameState);
        gameState->actionTextAge += GetFrameTime();
        if ((gameState->menuState->whichMenu == gamingMenu ||
             gameState->menuState->whichMenu == multiplayerMenu) && !gameState->dead) {
            gameState->elapsedTime += GetFrameTime();
        }
        if ((gameState->menuState->whichMenu == gamingMenu ||
             gameState->menuState->whichMenu == multiplayerMenu) &&
            (prevMenu != gamingMenu && prevMenu != multiplayerMenu)) {
            checkLayoutOverlaps(gameState);
            layoutDebugTimer = 3.0f;
        }
        prevMenu = gameState->menuState->whichMenu;
        if(gameState->menuState->running) {
            BeginDrawing();
            ClearBackground(BLACK);
            gameState->menuState->handle(gameState->menuState);
                if(gameState->menuState->whichMenu == gamingMenu) {
                    GameState *bot = gameState->botState;
                    static float botTimer = 0;
                    static int lastPlayerCleared = 0, lastBotCleared = 0;
                    botTimer += GetFrameTime();
                    if(bot != NULL && settings->BotEnabled && botTimer >= 1.0f && !bot->dead && !gameState->dead) {
                        botTimer = 0;
                        botTickAuto(bot);
                    }
                    if(gameState->dead || (bot != NULL && bot->dead)) {
                        if(IsMouseButtonPressed(MOUSE_BUTTON_LEFT) || IsKeyPressed(KEY_ENTER)) {
                            resetGame(gameState);
                            if(bot != NULL) resetGame(bot);
                        }
                    } else {
                        handleInput(gameState);
                    }
                    if(bot != NULL) {
                        recieveLines(bot);
                        int dPlayer = gameState->linesCleared - lastPlayerCleared;
                        int dBot = bot->linesCleared - lastBotCleared;
                        lastPlayerCleared = gameState->linesCleared;
                        lastBotCleared = bot->linesCleared;
                        if(dPlayer > 0) bot->linesToRecieve += dPlayer;
                        if(dBot > 0) gameState->linesToRecieve += dBot;
                        if(!bot->dead) bot->elapsedTime += GetFrameTime();
                        drawBoard(gameState->boards->leftBoard, settings);
                        drawBoard(bot->boards->leftBoard, bot->settings);
                    } else {
                        drawBoard(gameState->boards->leftBoard, settings);
                    }
                    drawPreviewCol(gameState->previewCol, settings);
                    drawHold(gameState);
                    drawMino(gameState->mino, settings);
                    drawMino(gameState->ghostMino, settings);
                    if(bot != NULL) {
                        drawMino(bot->mino, bot->settings);
                        drawMino(bot->ghostMino, bot->settings);
                    }
                    drawActionText(gameState);
                    Font uiFont = gameState->menuState->settingsMenu->smallFont;
                    drawStatsPanel(gameState, settings->StartX, bot != NULL ? "YOU" : "STATS", true, uiFont);
                    if(bot != NULL) drawStatsPanel(bot, bot->settings->StartX, "BOT", true, uiFont);
                    drawGameTimer(gameState);
                    if(bot != NULL && bot->dead)
                        DrawTextEx(uiFont, "BOT DIED - YOU WIN! Click or Enter to restart",
                            (Vector2){ bot->settings->StartX - 40, settings->StartY + 300 }, 24, 1, GREEN);
                    if(gameState->dead) drawDeathPopup(gameState);
                    if(layoutDebugTimer > 0) {
                        drawLayoutOutlines(gameState);
                        layoutDebugTimer -= GetFrameTime();
                    }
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
                    Font uiFont = gameState->menuState->settingsMenu->smallFont;
                    drawStatsPanel(gameState, settings->StartX, "YOU", true, uiFont);
                    drawStatsPanel(gameState, gameState->boards->rightBoard->startX, "OPPONENT", false, uiFont);
                    drawGameTimer(gameState);
                    if(gameState->dead) drawDeathPopup(gameState);
                    if(layoutDebugTimer > 0) {
                        drawLayoutOutlines(gameState);
                        layoutDebugTimer -= GetFrameTime();
                    }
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