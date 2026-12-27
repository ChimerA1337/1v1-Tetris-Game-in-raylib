#include "raylib.h"
#include "rlgl.h"
#include "view/theme.h"
#ifdef WEB_BUILD
#include <emscripten.h>
#endif
#include "model/board.h"
#include "controller/input.h"
#include "model/tetorisuLogic.h"
#include "model/abilities.h"
#include "model/bot.h"
#include "model/gameState.h"
#include "model/minos.h"
#include "model/lineSends.h"
#include "shared/settings.h"
#include "shared/debug.h"
#include "controller/autopilot.h"
#include "controller/selfplay.h"
#include <stdlib.h>
#include <stdio.h>
#ifndef WEB_BUILD
#include <enet/enet.h>
#endif
#include "view/block.h"
#include "view/backgrounds.h"
#include "view/ui.h"
#include "view/preview.h"
#include "view/hold.h"
#include "view/menu.h"
#include "view/stats.h"
#include "view/layout.h"
#include "view/fonts.h"
#include "net/network.h"
#include "shared/audio.h"
#include "shared/spells.h"
#include "view/particles.h"
#include "shared/definitions.h"
#include "model/parry.h"
#include <math.h>
#ifndef WEB_BUILD
#include <signal.h>
#include <string.h>
#endif
static float inputAcc = 0.0f;
static void stepPlayerInputs(GameState *gameState, float frameDt) {
    pollInputEvents(gameState);
    inputAcc += frameDt;
    if (inputAcc > 0.25f) inputAcc = 0.25f;
    while (inputAcc >= FIXED_DT) {
        processInputsFixed(gameState, FIXED_DT);
        inputAcc -= FIXED_DT;
    }
}
static GameState *g_gameState;
#ifdef WEB_BUILD
EMSCRIPTEN_KEEPALIVE void webnetPeerEvent(int joined, const char *peerId) {
    NetworkState *n = g_gameState->networkState;
    dbgLog(joined ? "peer connected: %s" : "peer left: %s", peerId);
    if (joined) {
        n->peerConnected = true;
        sendHello(g_gameState);
    } else {
        handlePeerLeft(g_gameState);
    }
}
// W-200: read-only state for tools/mp-selfplay.mjs, and a forced top-out so
// the harness can end a round on a chosen side.
EMSCRIPTEN_KEEPALIVE const char *tetorisuTestState(void) {
    static char buf[4096];
    selfplayStateJson(g_gameState, buf, (int)sizeof(buf));
    return buf;
}
EMSCRIPTEN_KEEPALIVE void tetorisuTestTopOut(void) {
    GameState *gs = g_gameState;
    if (gs->menuState->whichMenu == multiplayerMenu && gs->countdown <= 0) gs->dead = true;
}
#endif
static Settings *g_settings;
static Shader g_postShader;
static int g_locRes, g_locTime, g_locShake, g_locVignette;
static Shader g_blurShader;
static int g_locTexel, g_locThreshold;
static RenderTexture2D g_target, g_bloomTex;
static int g_appliedFrameRate = 0;
static WhichMenu g_prevMenu = mainMenu;
static float g_menuFade = 0.0f;
static bool g_laststandYelled = false;
static bool boardDanger(GameState *gameState) {
    Board *b = gameState->boards->leftBoard;
    for (int y = 0; y < BUFFER_ROWS + 6; y++)
        for (int x = 0; x < b->xBlocks; x++)
            if (getBlock(b, x, y)->occupied) return true;
    return false;
}
static void updateLaststandYell(GameState *gameState) {
    WhichMenu m = gameState->menuState->whichMenu;
    if (m == gamingMenu || m == multiplayerMenu) {
        if (gameState->dead) return;
        GameState *bot = gameState->botState;
        if (bot != NULL && bot->dead) return;
        bool danger = boardDanger(gameState);
        if (danger && !g_laststandYelled) {
            g_laststandYelled = true;
            spellYell(gameState, "laststand");
            playSpellSfx("laststand.wav");
        }
        if (!danger) g_laststandYelled = false;
        return;
    }
    g_laststandYelled = false;
}

static void drawCombatFx(GameState *gameState, Settings *settings) {
    if (gameState->parryFlashTimer > 0) {
        float a = gameState->parryFlashTimer / PARRY_FLASH_DURATION;
        DrawRectangle(0, 0, settings->ScreenWidth, settings->ScreenHeight, ColorAlpha(WHITE, a * 0.55f));
    }
    if (gameState->lastStandActive) {
        float pulse = 0.5f + 0.5f * sinf((float)GetTime() * 12.0f);
        Color red = ColorAlpha(THEME_VERMILION, 0.10f + 0.25f * pulse);
        int t = 14 + (int)(10.0f * pulse);
        DrawRectangle(0, 0, settings->ScreenWidth, t, red);
        DrawRectangle(0, settings->ScreenHeight - t, settings->ScreenWidth, t, red);
        DrawRectangle(0, 0, t, settings->ScreenHeight, red);
        DrawRectangle(settings->ScreenWidth - t, 0, t, settings->ScreenHeight, red);
    }
}
static void frameBody(void) {
    uiNewFrame();
    GameState *gameState = g_gameState;
    Settings *settings = g_settings;
    gameState->frameIndex++;
        if (apActive()) apPoll(gameState);
        if (settings->FrameRate != g_appliedFrameRate) {
            SetTargetFPS(settings->FrameRate);
            g_appliedFrameRate = settings->FrameRate;
        }
        pollNetworkEvents(gameState);
        float dt = GetFrameTime() * gameState->timeScale;
        float botDt = gameState->botState != NULL ? GetFrameTime() * gameState->botState->timeScale : 0.0f;
        // Solo / vs-bot pause: the whole match is frozen (no time, no input, no bot).
        bool pausedAtStart = gameState->paused && gameState->menuState->whichMenu == gamingMenu;
        if (pausedAtStart) { dt = 0.0f; botDt = 0.0f; }
        setSfxVolume(settings->SfxVolume);
        setVoiceVolume(settings->VoiceVolume);
        updateLaststandYell(gameState);
        gameState->actionTextAge += GetFrameTime();
        if ((gameState->menuState->whichMenu == gamingMenu ||
             gameState->menuState->whichMenu == multiplayerMenu) && matchLive(gameState)
            && gameState->countdown <= 0) {
            gameState->elapsedTime += dt;
        }
        if ((gameState->menuState->whichMenu == gamingMenu ||
             gameState->menuState->whichMenu == multiplayerMenu) && !gameState->dead
            && gameState->countdown > 0) {
            gameState->countdown -= dt;
            if (gameState->botState != NULL && gameState->botState->countdown > 0)
                gameState->botState->countdown -= botDt;
            int stage = gameState->countdown > 0 ? (int)ceilf(gameState->countdown) : 0;
            if (stage != gameState->countdownStage) {
                gameState->countdownStage = stage;
                playSfx(stage > 0 ? SFX_COUNT : SFX_GO);
            }
        }
        if ((gameState->menuState->whichMenu == gamingMenu ||
             gameState->menuState->whichMenu == multiplayerMenu) && matchLive(gameState)
            && gameState->countdown <= 0) {
            gameState->stamina += gameState->staminaRegen * lastStandRegenMult(gameState) * dt;
            if (gameState->stamina > gameState->staminaMax) gameState->stamina = gameState->staminaMax;
            tickCharacterAbilities(gameState, dt);
            tickCombat(gameState, dt);
            if (gameState->botState != NULL) {
                tickCharacterAbilities(gameState->botState, botDt);
                tickCombat(gameState->botState, botDt);
            }
            bool garbagePending = gameState->linesToRecieve > 0;
            tickGarbageTimer(gameState, dt);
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
        if (gameState->menuState->whichMenu != g_prevMenu) {
            checkLayoutOverlaps(gameState);
            g_menuFade = 0.3f;
            dbgLog("menu -> %d", (int)gameState->menuState->whichMenu);
        }
        g_prevMenu = gameState->menuState->whichMenu;
        if (g_menuFade > 0) {
            g_menuFade -= GetFrameTime();
            if (g_menuFade < 0) g_menuFade = 0;
        }
        updateParticles(GetFrameTime());
        if(gameState->menuState->running) {
            bool glow = settings->GlowEnabled != 0;
            if (glow && (g_target.texture.width != GetScreenWidth() || g_target.texture.height != GetScreenHeight())) {
                UnloadRenderTexture(g_target);
                UnloadRenderTexture(g_bloomTex);
                g_target = LoadRenderTexture(GetScreenWidth(), GetScreenHeight());
                g_bloomTex = LoadRenderTexture(GetScreenWidth() / 2, GetScreenHeight() / 2);
            }
            if (glow) BeginTextureMode(g_target);
            else { BeginDrawing(); ClearBackground(BLACK); }
            {
                WhichMenu now = gameState->menuState->whichMenu;
                static WhichMenu lastMenu = mainMenu;
                if ((now == gamingMenu || now == multiplayerMenu) &&
                    lastMenu != gamingMenu && lastMenu != multiplayerMenu)
                    backgroundsAdvance();
                lastMenu = now;
                // W-148: the online screens (Online menu, and the lobby with its
                // Join/Host prompts) share the festival lantern background too
                bool lanterns = now == mainMenu || now == soloMenu || now == gamingMenu ||
                                now == multiplayerMenu || now == charMenu ||
                                now == onlineMenu || now == lobbyMenu;
                festivalAvoidReset();
                if (lanterns) {
                    Rectangle keep[FESTIVAL_MAX_AVOID];
                    int nk = lanternKeepOut(gameState, keep, FESTIVAL_MAX_AVOID);
                    for (int i = 0; i < nk; i++) festivalAvoid(keep[i]);
                }
                drawBackgroundIfEnabled(settings, GetScreenWidth(), GetScreenHeight(), lanterns);
            }
            gameState->menuState->handle(gameState->menuState);
                if(gameState->menuState->whichMenu == gamingMenu) {
                    GameState *bot = gameState->botState;
                    static float botTimer = 0;
                    static int lastPlayerSent = 0, lastBotSent = 0;
                    botTimer += botDt;
                    float botInterval = bot != NULL ? botPaceInterval(bot) : 1.0f;
                    if (botTimer > botInterval) botTimer = botInterval;
                    bool frozen = pausedAtStart || gameState->paused;
                    if(bot != NULL && settings->BotEnabled && !frozen && botTimer >= botInterval && !bot->dead && !gameState->dead
                       && gameState->countdown <= 0 && bot->countdown <= 0 && botHasStamina(bot)) {
                        botTimer -= botInterval;
                        botTickAuto(bot);
                    }
                    if(gameState->dead || (bot != NULL && bot->dead)) {
                        if(IsMouseButtonPressed(MOUSE_BUTTON_LEFT) || IsKeyPressed(KEY_ENTER)) {
                            resetGame(gameState);
                            if(bot != NULL) resetGame(bot);
                            gameState->countdown = 3.0f;
                            gameState->countdownStage = 0;
                            if(bot != NULL) {
                                bot->countdown = 3.0f;
                                bot->countdownStage = 0;
                            }
                        }
                    } else {
                        if (!frozen) stepPlayerInputs(gameState, dt);
                    }
                    if(bot != NULL) {
                        if (matchLive(gameState) && bot->countdown <= 0) {  // the match is over once either side is out
                            bot->stamina += bot->staminaRegen * lastStandRegenMult(bot) * botDt;
                            if (bot->stamina > bot->staminaMax) bot->stamina = bot->staminaMax;
                            bool botGarbagePending = bot->linesToRecieve > 0;
                            tickGarbageTimer(bot, botDt);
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
                        if(matchLive(gameState) && gameState->countdown <= 0) bot->elapsedTime += botDt;
                        drawBoardFramed(gameState->boards->leftBoard, settings, uiCharacterColor(gameState->characterId, THEME_FRAME));
                    if (gameState->zoneActive) drawZoneOverlay(gameState->boards->leftBoard, settings);
                        drawGarbageWarning(gameState);
                        drawStaminaBar(gameState);
                        drawGarbageTimerBar(gameState);
                        drawAbilityBar(gameState);
                        drawUndoFx(gameState);
                        drawZenFlash(gameState);
                        drawTheoryFx(gameState);
                        drawClearFx(gameState);
                        drawLockFx(gameState);
                        if (bot != NULL) drawTheoryFx(bot);
                        drawBoardFramed(bot->boards->leftBoard, bot->settings, uiCharacterColor(bot->characterId, THEME_FRAME));
                        drawClearFx(bot);
                        drawLockFx(bot);
                        drawGarbageWarning(bot);
                        drawStaminaBar(bot);
                        drawGarbageTimerBar(bot);
                    } else {
                        drawBoardFramed(gameState->boards->leftBoard, settings, uiCharacterColor(gameState->characterId, THEME_FRAME));
                        drawGarbageWarning(gameState);
                        drawStaminaBar(gameState);
                        drawGarbageTimerBar(gameState);
                        drawAbilityBar(gameState);
                        drawUndoFx(gameState);
                        drawZenFlash(gameState);
                        drawTheoryFx(gameState);
                        drawClearFx(gameState);
                        drawLockFx(gameState);
                        if (bot != NULL) drawTheoryFx(bot);
                    }
                    drawPreviewCol(gameState->previewCol, settings);
                    if (gameState->allowHold) drawHold(gameState);
                    drawMino(gameState->mino, settings);
                    drawActiveMinoFx(gameState);
                    drawGhostMinoPulsing(gameState);
                    if (gameState->foresightActive) drawForesightOutline(gameState);
                    if(bot != NULL) {
                        drawMino(bot->mino, bot->settings);
                        drawActiveMinoFx(bot);
                        drawGhostMinoPulsing(bot);
                        if (bot->botWeights.allowHold) drawHold(bot);
                        drawPreviewCol(bot->previewCol, bot->settings);
                    }
                    drawActionText(gameState);
                    drawCombatFx(gameState, settings);
                    if (bot != NULL) drawCombatFx(bot, bot->settings);
                    drawStatsPanel(gameState, settings->StartX, bot != NULL ? "YOU" : "STATS", true);
                    if(bot != NULL) drawStatsPanel(bot, bot->settings->StartX, "BOT", true);
                    drawGameTimer(gameState);
                    if (gameState->countdown > 0) drawCountdown(gameState);
                    if(bot != NULL && bot->dead)
                        drawWinPopup(gameState, bot);
                    if(gameState->dead) drawDeathPopup(gameState);
                    if (gameState->paused) drawPauseOverlay(gameState->menuState);
                }
                if(gameState->menuState->whichMenu == multiplayerMenu) {
                    if(gameState->dead) {
                        NetworkState *network = gameState->networkState;
                        if (!network->deathHandled) {
                            network->deathHandled = true;
                            seriesOnMatchEnd(gameState, false);
                        }
                        if (network->peer != NULL) {
                            MultiplayerMenu *mu = gameState->menuState->multiplayerMenu;
                            mu->rematchAccept->draw(mu->rematchAccept);
                            mu->rematchAccept->highlight(mu->rematchAccept);
                            mu->rematchDecline->draw(mu->rematchDecline);
                            mu->rematchDecline->highlight(mu->rematchDecline);
                            if (uiMousePressed()) {
                                if (mu->rematchAccept->isMouseOnTop(mu->rematchAccept) && !network->rematchSelf) {
                                    network->rematchSelf = true;
                                    sendRematch(gameState, true);
                                } else if (mu->rematchDecline->isMouseOnTop(mu->rematchDecline)) {
                                    sendRematch(gameState, false);
                                    sendBroadcast(gameState, BCAST_EMOTE, 0);
                                    netLeaveMatch(gameState);
                                }
                            }
                        } else if(IsMouseButtonPressed(MOUSE_BUTTON_LEFT) || IsKeyPressed(KEY_ENTER)) {
                            resetGame(gameState);
                            gameState->countdown = 3.0f;
                            gameState->countdownStage = 0;
                        }
                    } else {
                        stepPlayerInputs(gameState, dt);
                        selfplayTick(gameState, dt);
                    }
                    drawBoardsFramed(gameState->boards, settings, uiCharacterColor(gameState->characterId, THEME_FRAME), THEME_FRAME);
                    drawGarbageWarning(gameState);
                    drawStaminaBar(gameState);
                    drawGarbageTimerBar(gameState);
                    drawAbilityBar(gameState);
                    drawUndoFx(gameState);
                    drawZenFlash(gameState);
                    drawTheoryFx(gameState);
                    drawClearFx(gameState);
                    drawLockFx(gameState);
                    drawPreviewCol(gameState->previewCol, settings);
                    drawRightPreviewCol(gameState->rightPreviewCol, settings);
                    if (gameState->allowHold) drawHold(gameState);
                    drawRightHold(gameState);
                    drawMino(gameState->mino, settings);
                    drawActiveMinoFx(gameState);
                    drawGhostMinoPulsing(gameState);
                    if (gameState->foresightActive) drawForesightOutline(gameState);
                    drawRemoteMino(gameState, settings);
                    drawActionText(gameState);
                    drawCombatFx(gameState, settings);
                    drawCombatTicker(gameState);
                    {
                        float rightX = gameState->boards->rightBoard->startX;
                        float bw = settings->GridWidth * settings->BlockSize;
                        float bh = settings->GridHeight * settings->BlockSize;
                        if (gameState->remoteParryFlash > 0)
                            DrawRectangleRec((Rectangle){ rightX, settings->StartY, bw, bh },
                                             ColorAlpha(WHITE, gameState->remoteParryFlash / 0.6f * 0.5f));
                        if (gameState->remoteLastStandFx > 0) {
                            float pulse = 0.5f + 0.5f * sinf((float)GetTime() * 12.0f);
                            DrawRectangleLinesEx((Rectangle){ rightX - 4, settings->StartY - 4, bw + 8, bh + 8 },
                                                 3.0f + 2.0f * pulse, ColorAlpha(THEME_VERMILION, 0.5f + 0.4f * pulse));
                        }
                    }
                    if (gameState->networkState->inSeries) {
                        Rectangle dr = duelRecordRect();
                        uiPanel(dr, 10.0f, THEME_PANEL, THEME_GOLD, 2.0f);
                        char rec[24];
                        snprintf(rec, sizeof(rec), "%d - %d  Bo%d",
                                 gameState->networkState->seriesWinsSelf,
                                 gameState->networkState->seriesWinsPeer,
                                 gameState->networkState->seriesFormat);
                        float rw = uiTabularWidth(FACE_UI_BOLD, rec, TYPE_BODY);
                        uiDrawTabular(FACE_UI_BOLD, rec, (Vector2){ dr.x + (dr.width - rw) / 2, uiCenteredY(FACE_UI_BOLD, dr, TYPE_BODY) }, TYPE_BODY, THEME_CREAM);
                    }
                    drawStatsPanel(gameState, settings->StartX, "YOU", true);
                    drawStatsPanel(gameState, gameState->boards->rightBoard->startX, "OPPONENT", false);
                    drawGameTimer(gameState);
                    if (gameState->countdown > 0) drawCountdown(gameState);
                    if(gameState->dead) drawDeathPopup(gameState);
                }
            drawParticles();
            if (g_menuFade > 0)
                DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(),
                              (Color){ 0, 0, 0, (unsigned char)(g_menuFade / 0.3f * 255) });
            if (glow) {
                EndTextureMode();
                Rectangle srcRec = { 0, 0, (float)g_target.texture.width, -(float)g_target.texture.height };
                BeginTextureMode(g_bloomTex);
                ClearBackground(BLACK);
                BeginShaderMode(g_blurShader);
                SetShaderValue(g_blurShader, g_locTexel, (float[2]){ 1.0f / g_target.texture.width, 1.0f / g_target.texture.height }, SHADER_UNIFORM_VEC2);
                SetShaderValue(g_blurShader, g_locThreshold, (float[1]){ 0.60f }, SHADER_UNIFORM_FLOAT);
                DrawTextureRec(g_target.texture, srcRec, (Vector2){ 0, 0 }, WHITE);
                EndShaderMode();
                EndTextureMode();
                BeginTextureMode(g_target);
                /* Screen blend (dst + src*(1-dst)) instead of additive: an 8-bit
                 * channel that is already near 1 (gold's red) can't clip while
                 * the others keep rising, so warm colours keep their hue (W-144). */
                unsigned char bloomK = (unsigned char)(fminf(fmaxf(settings->BloomScale * 0.5f, 0.0f), 1.0f) * 255.0f);
                rlSetBlendFactors(RL_ONE_MINUS_DST_COLOR, RL_ONE, RL_FUNC_ADD);
                BeginBlendMode(BLEND_CUSTOM);
                DrawTextureRec(g_bloomTex.texture,
                               (Rectangle){ 0, 0, (float)g_bloomTex.texture.width, -(float)g_bloomTex.texture.height },
                               (Vector2){ 0, 0 }, (Color){ bloomK, bloomK, bloomK, 255 });
                EndBlendMode();
                EndTextureMode();
                BeginDrawing();
                ClearBackground(BLACK);
                float shake = settings->ShakeEnabled ? currentShake() * settings->ShakeScale : 0.0f;
                SetShaderValue(g_postShader, g_locRes, (float[2]){ (float)g_target.texture.width, (float)g_target.texture.height }, SHADER_UNIFORM_VEC2);
                SetShaderValue(g_postShader, g_locTime, (float[1]){ (float)GetTime() }, SHADER_UNIFORM_FLOAT);
                SetShaderValue(g_postShader, g_locShake, (float[1]){ shake }, SHADER_UNIFORM_FLOAT);
                float vig = settings->VignetteStrength;
                if (gameState->lastStandActive) vig += 0.35f * (0.5f + 0.5f * sinf((float)GetTime() * 12.0f));
                SetShaderValue(g_postShader, g_locVignette, (float[1]){ vig }, SHADER_UNIFORM_FLOAT);
                BeginShaderMode(g_postShader);
                DrawTextureRec(g_target.texture, srcRec, (Vector2){ 0, 0 }, WHITE);
                EndShaderMode();
            }
            if (IsKeyPressed(KEY_F3)) dbgToggleOverlay();
            {
                static int shotFrame = 0;
                const char *shotsDir = getenv("TETORISU_SHOTS");
                const char *statePath = getenv("TETORISU_STATE");
                const char *maxTime = getenv("TETORISU_MAXTIME");
                if (shotsDir && shotFrame++ % 30 == 0) {
                    char path[512];
                    snprintf(path, sizeof(path), "%s/frame_%05d.png", shotsDir, shotFrame / 30);
                    TakeScreenshot(path);
                }
                if (statePath && shotFrame % 30 == 0) {
                    FILE *sf = fopen(statePath, "a");
                    if (sf) {
                        fprintf(sf, "{\"t\":%.2f,\"fps\":%d,\"menu\":%d,\"mino\":%s,\"combo\":%d,\"lines\":%d,\"dead\":%d,\"queue\":%d,\"buf\":%d}\n",
                            GetTime(), GetFPS(), (int)gameState->menuState->whichMenu,
                            gameState->mino ? "yes" : "null", gameState->combo, gameState->linesCleared,
                            gameState->dead, gameState->inputQueueLen, gameState->inputBufferLen);
                        fclose(sf);
                    }
                }
                if (maxTime && GetTime() > atof(maxTime)) gameState->menuState->running = false;
            }
            if (dbgOverlayEnabled()) {
                GameState *gs = gameState;
                char info[512];
                // W-149: the stats that left the match HUD (pieces, lines, finesse,
                // charge, time) stay available here
                snprintf(info, sizeof(info),
                    "fps %d  frame %.2fms  menu %d  queue %d  buf %d  mino %s  combo %d  lines %d\n"
                    "pieces %d  sent %d  finesse %d  charge %.0f  time %.1f\n"
                    "shake %.3f x%.2f  bloom %.2f  preset %d  res %dx%d  dead %d",
                    GetFPS(), GetFrameTime() * 1000.0f, (int)gs->menuState->whichMenu,
                    gs->inputQueueLen, gs->inputBufferLen,
                    gs->mino ? "yes" : "null", gs->combo, gs->linesCleared,
                    gs->piecesPlaced, gs->linesSent, gs->finesseErrors, gs->abilityCharge, gs->elapsedTime,
                    currentShake(), settings->ShakeScale, settings->BloomScale, settings->GraphicsPreset,
                    GetScreenWidth(), GetScreenHeight(), gs->dead);
                drawDebugOverlay(info);
            }
            EndDrawing();
        }
        else {
            UnloadRenderTexture(g_target);
            UnloadRenderTexture(g_bloomTex);
            UnloadShader(g_postShader);
            UnloadShader(g_blurShader);
            freeGameState(gameState);
            backgroundsFree();
            fontsFree();
            freeAudio();
            CloseWindow();
#ifdef WEB_BUILD
            emscripten_cancel_main_loop();
            return;
#else
            exit(0);
#endif
    }
}

#ifndef WEB_BUILD
static void crashSignalHandler(int sig) {
    debugCrashReport(strsignal(sig));
    signal(sig, SIG_DFL);
    raise(sig);
}
static void installCrashHandlers(void) {
    signal(SIGSEGV, crashSignalHandler);
    signal(SIGABRT, crashSignalHandler);
    signal(SIGFPE, crashSignalHandler);
}
#endif
int main(void) {
    initializeENet();
    GameState *gameState = createGameState();
    g_gameState = gameState;
    debugBindGameState(gameState);
#ifdef WEB_BUILD
    debugWebInstall();
#else
    installCrashHandlers();
#endif
    Settings *settings = gameState->settings;
    g_settings = settings;
    InitWindow(settings->ScreenWidth, settings->ScreenHeight, "tetorisu");
    backgroundsLoad();
    apInit();
    selfplayInit();
    SetExitKey(KEY_NULL);
    SetTargetFPS(settings->FrameRate);
    fontsLoad();
    initAudio();
    setSfxVolume(settings->SfxVolume);
    setVoiceVolume(settings->VoiceVolume);
#ifdef WEB_BUILD
    g_postShader = LoadShader(NULL, "data/shaders/bloom_es.fs");
#else
    g_postShader = LoadShader(NULL, "data/shaders/bloom.fs");
#endif
    g_locRes = GetShaderLocation(g_postShader, "resolution");
    g_locTime = GetShaderLocation(g_postShader, "time");
    g_locShake = GetShaderLocation(g_postShader, "shake");
    g_locVignette = GetShaderLocation(g_postShader, "vignette");
#ifdef WEB_BUILD
    g_blurShader = LoadShader(NULL, "data/shaders/blur_es.fs");
#else
    g_blurShader = LoadShader(NULL, "data/shaders/blur.fs");
#endif
    g_locTexel = GetShaderLocation(g_blurShader, "texel");
    g_locThreshold = GetShaderLocation(g_blurShader, "threshold");
    g_target = LoadRenderTexture(settings->ScreenWidth, settings->ScreenHeight);
    g_bloomTex = LoadRenderTexture(settings->ScreenWidth / 2, settings->ScreenHeight / 2);
#ifdef WEB_BUILD
    emscripten_set_main_loop(frameBody, 0, 1);
    return 0;
#else
    while (!WindowShouldClose()) frameBody();
#endif
    UnloadRenderTexture(g_target);
    UnloadRenderTexture(g_bloomTex);
    UnloadShader(g_postShader);
    UnloadShader(g_blurShader);
    freeGameState(gameState);
    backgroundsFree();
    fontsFree();
    freeAudio();
    CloseWindow();
    return 0;
}
