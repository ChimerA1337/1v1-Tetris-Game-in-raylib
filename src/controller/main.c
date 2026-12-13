
#include "raylib.h"
#include "model/board.h"
#include "controller/input.h"
#include "model/tetrisLogic.h"
#include "model/abilities.h"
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
#include "shared/audio.h"
#include "shared/definitions.h"
#include <math.h>

int main(void) {
    // Initialization

    initializeENet();
    GameState *gameState = createGameState();
    Settings *settings = gameState->settings;

    InitWindow(settings->ScreenWidth, settings->ScreenHeight, "silly");
    SetExitKey(KEY_NULL);
    SetTargetFPS(settings->FrameRate);
    loadSettingsMenuFont(gameState->menuState->settingsMenu);
    initAudio();

    // Main game loop
    int appliedFrameRate = 0;
    WhichMenu prevMenu = mainMenu;
    while (!WindowShouldClose()) {
        if (settings->FrameRate != appliedFrameRate) {
            SetTargetFPS(settings->FrameRate);
            appliedFrameRate = settings->FrameRate;
        }
        pollNetworkEvents(gameState);
        gameState->actionTextAge += GetFrameTime();
        if ((gameState->menuState->whichMenu == gamingMenu ||
             gameState->menuState->whichMenu == multiplayerMenu) && !gameState->dead
            && gameState->countdown <= 0) {
            gameState->elapsedTime += GetFrameTime();
        }
        // 3-2-1 countdown before the game starts proper (beep on each stage, "go" at 0)
        if ((gameState->menuState->whichMenu == gamingMenu ||
             gameState->menuState->whichMenu == multiplayerMenu) && !gameState->dead
            && gameState->countdown > 0) {
            gameState->countdown -= GetFrameTime();
            if (gameState->botState != NULL && gameState->botState->countdown > 0)
                gameState->botState->countdown -= GetFrameTime();
            int stage = gameState->countdown > 0 ? (int)ceilf(gameState->countdown) : 0;
            if (stage != gameState->countdownStage) {
                gameState->countdownStage = stage;
                playSfx(stage > 0 ? SFX_COUNT : SFX_GO);
            }
        }
        // Garbage lands on a timer (not instantly when the opponent drops), and
        // stamina regenerates over time. Quiet alarm in the last second before
        // queued garbage lands.
        if ((gameState->menuState->whichMenu == gamingMenu ||
             gameState->menuState->whichMenu == multiplayerMenu) && !gameState->dead
            && gameState->countdown <= 0) {
            gameState->stamina += gameState->staminaRegen * GetFrameTime();
            if (gameState->stamina > gameState->staminaMax) gameState->stamina = gameState->staminaMax;
            // garbage timer: full speed countdown while garbage is queued,
            // slow drain when the bar should empty out (e.g. after a cancel)
            tickCharacterAbilities(gameState, GetFrameTime());
            bool garbagePending = gameState->linesToRecieve > 0;
            tickGarbageTimer(gameState, GetFrameTime());
            if (garbagePending && gameState->garbageTimer <= 0) {
                gameState->garbageTimer = gameState->garbageInterval;
                recieveLines(gameState);
            } else if (garbagePending && gameState->garbageTimer <= 1.0f) {
                int s = (int)ceilf(gameState->garbageTimer);
                if (s != gameState->garbageAlarmStage) {
                    gameState->garbageAlarmStage = s;
                    playSfx(SFX_ALARM);
                }
            }
        }
        if (gameState->menuState->whichMenu != prevMenu)
            checkLayoutOverlaps(gameState);
        prevMenu = gameState->menuState->whichMenu;
        if(gameState->menuState->running) {
            BeginDrawing();
            ClearBackground(BLACK);
            gameState->menuState->handle(gameState->menuState);
                if(gameState->menuState->whichMenu == gamingMenu) {
                    GameState *bot = gameState->botState;
                    static float botTimer = 0;
                    static int lastPlayerSent = 0, lastBotSent = 0;
                    botTimer += GetFrameTime();
                    float botInterval = bot != NULL ? 1.0f / bot->botWeights.pps : 1.0f;
                    // never let the timer bank time (e.g. during the countdown):
                    // a huge botTimer would make the bot burst pieces to "catch up"
                    if (botTimer > botInterval) botTimer = botInterval;
                    if(bot != NULL && settings->BotEnabled && botTimer >= botInterval && !bot->dead && !gameState->dead
                       && gameState->countdown <= 0 && bot->countdown <= 0 && botHasStamina(bot)) {
                        botTimer -= botInterval; // keep cadence instead of dropping the remainder
                        botTickAuto(bot);
                    }
                    if(gameState->dead || (bot != NULL && bot->dead)) {
                        if(IsMouseButtonPressed(MOUSE_BUTTON_LEFT) || IsKeyPressed(KEY_ENTER)) {
                            resetGame(gameState);
                            if(bot != NULL) resetGame(bot);
                            // countdown again before the rematch starts
                            gameState->countdown = 3.0f;
                            gameState->countdownStage = 0;
                            if(bot != NULL) {
                                bot->countdown = 3.0f;
                                bot->countdownStage = 0;
                            }
                        }
                    } else {
                        // input stays live during the countdown (except hard drop,
                        // blocked in handleInput) so presses are never swallowed
                        handleInput(gameState);
                    }
                    if(bot != NULL) {
                        if (!bot->dead && bot->countdown <= 0) {
                            bot->stamina += bot->staminaRegen * GetFrameTime();
                            if (bot->stamina > bot->staminaMax) bot->stamina = bot->staminaMax;
                            bool botGarbagePending = bot->linesToRecieve > 0;
                            tickGarbageTimer(bot, GetFrameTime());
                            if (botGarbagePending && bot->garbageTimer <= 0) {
                                bot->garbageTimer = bot->garbageInterval;
                                recieveLines(bot);
                            }
                        }
                        int dPlayer = gameState->linesSent - lastPlayerSent;
                        int dBot = bot->linesSent - lastBotSent;
                        lastPlayerSent = gameState->linesSent;
                        lastBotSent = bot->linesSent;
                        if(dPlayer > 0) bot->linesToRecieve += dPlayer;
                        if(dBot > 0) gameState->linesToRecieve += dBot;
                        if(!bot->dead && gameState->countdown <= 0) bot->elapsedTime += GetFrameTime();
                        drawBoard(gameState->boards->leftBoard, settings);
                    if (gameState->zoneActive) drawZoneOverlay(gameState->boards->leftBoard, settings);
                        drawGarbageWarning(gameState);
                        drawStaminaBar(gameState);
                        drawGarbageTimerBar(gameState);
                        drawAbilityBar(gameState);
                        drawUndoFx(gameState);
                        drawZenFlash(gameState);
                        drawBoard(bot->boards->leftBoard, bot->settings);
                        drawGarbageWarning(bot);
                        drawStaminaBar(bot);
                        drawGarbageTimerBar(bot);
                    } else {
                        drawBoard(gameState->boards->leftBoard, settings);
                        drawGarbageWarning(gameState);
                        drawStaminaBar(gameState);
                        drawGarbageTimerBar(gameState);
                        drawAbilityBar(gameState);
                        drawUndoFx(gameState);
                        drawZenFlash(gameState);
                    }
                    drawPreviewCol(gameState->previewCol, settings);
                    if (gameState->allowHold) drawHold(gameState);
                    drawMino(gameState->mino, settings);
                    drawMino(gameState->ghostMino, settings);
                    if(bot != NULL) {
                        drawMino(bot->mino, bot->settings);
                        drawMino(bot->ghostMino, bot->settings);
                        if (bot->botWeights.allowHold) drawHold(bot);
                        drawPreviewCol(bot->previewCol, bot->settings);
                    }
                    drawActionText(gameState);
                    Font uiFont = gameState->menuState->settingsMenu->smallFont;
                    drawStatsPanel(gameState, settings->StartX, bot != NULL ? "YOU" : "STATS", true, uiFont);
                    if(bot != NULL) drawStatsPanel(bot, bot->settings->StartX, "BOT", true, uiFont);
                    drawGameTimer(gameState);
                    if (gameState->countdown > 0) {
                        char num[8];
                        snprintf(num, sizeof(num), "%d", (int)ceilf(gameState->countdown));
                        int boardW = settings->GridWidth * settings->BlockSize;
                        DrawTextEx(uiFont, num, (Vector2){ settings->StartX + boardW / 2 - 30,
                                                           settings->StartY + 300 }, 90, 1, YELLOW);
                    }
                    if(bot != NULL && bot->dead)
                        DrawTextEx(uiFont, "BOT DIED - YOU WIN! Click or Enter to restart",
                            (Vector2){ bot->settings->StartX - 40, settings->StartY + 300 }, 24, 1, GREEN);
                    if(gameState->dead) drawDeathPopup(gameState);
                }
                if(gameState->menuState->whichMenu == multiplayerMenu) {
                    if(gameState->dead) {
                        if(IsMouseButtonPressed(MOUSE_BUTTON_LEFT) || IsKeyPressed(KEY_ENTER)) {
                            resetGame(gameState);
                            gameState->countdown = 3.0f; // countdown again before the rematch
                            gameState->countdownStage = 0;
                        }
                    } else {
                        handleInput(gameState);
                    }
                    drawBoards(gameState->boards, settings);
                    drawGarbageWarning(gameState);
                    drawStaminaBar(gameState);
                    drawGarbageTimerBar(gameState);
                    drawAbilityBar(gameState);
                    drawUndoFx(gameState);
                    drawZenFlash(gameState);
                    drawPreviewCol(gameState->previewCol, settings);
                    drawRightPreviewCol(gameState->rightPreviewCol, settings);
                    if (gameState->allowHold) drawHold(gameState);
                    drawRightHold(gameState);
                    drawMino(gameState->mino, settings);
                    drawMino(gameState->ghostMino, settings);
                    drawRemoteMino(gameState, settings);
                    drawActionText(gameState);
                    Font uiFont = gameState->menuState->settingsMenu->smallFont;
                    drawStatsPanel(gameState, settings->StartX, "YOU", true, uiFont);
                    drawStatsPanel(gameState, gameState->boards->rightBoard->startX, "OPPONENT", false, uiFont);
                    drawGameTimer(gameState);
                    if (gameState->countdown > 0) {
                        char num[8];
                        snprintf(num, sizeof(num), "%d", (int)ceilf(gameState->countdown));
                        int boardW = settings->GridWidth * settings->BlockSize;
                        DrawTextEx(uiFont, num, (Vector2){ settings->StartX + boardW / 2 - 30,
                                                           settings->StartY + 300 }, 90, 1, YELLOW);
                    }
                    if(gameState->dead) drawDeathPopup(gameState);
                }
            EndDrawing();
        }
        else {
            freeGameState(gameState);
            freeAudio();
            CloseWindow();
            return 0;
        }
    }
    //de-initialization
    freeGameState(gameState);
    freeAudio();
    CloseWindow();
    return 0;
}