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
#include "model/botplan.h"
#include "model/bot.h"
#include "model/gameState.h"
#include "model/minos.h"
#include "model/lineSends.h"
#include "model/surge.h"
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
#include "view/menuScene.h"
#include "view/ui.h"
#include "view/preview.h"
#include "view/hold.h"
#include "view/menu.h"
#include "view/stats.h"
#include "view/scoreCard.h"
#include "view/layout.h"
#include "view/fonts.h"
#include "net/network.h"
#include "shared/audio.h"
#include "shared/music.h"
#include "shared/spells.h"
#include "view/particles.h"
#include "view/meters.h"
#include "view/duelFx.h"
#include "view/roundEnd.h"
#include "view/zenFx.h"
#include "view/surgeFx.h"
#include "view/results.h"
#include "view/chatView.h"
#include "model/cheats.h"
#include "model/botSeries.h"
#include "view/ui.h"
#include "shared/definitions.h"
#include "model/combat.h"
#include "model/surge.h"
#include "model/fuse.h"
#include "model/finale.h"
#include "view/finaleFx.h"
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
// Screenshot harness (tetorisuTestFx 20): the match stands still.
static bool g_testHold = false;
#ifdef WEB_BUILD
EMSCRIPTEN_KEEPALIVE void webnetPeerEvent(int joined, const char *peerId) {
    dbgLog(joined ? "peer connected: %s" : "peer left: %s", peerId);
    if (joined) netOnPeerJoined(g_gameState);
    else handlePeerLeft(g_gameState);
}
// W-200: read-only state for tools/mp-selfplay.mjs, and a forced top-out so
// the harness can end a round on a chosen side.
EMSCRIPTEN_KEEPALIVE const char *tetorisuTestState(void) {
    static char buf[8192];
    selfplayStateJson(g_gameState, buf, (int)sizeof(buf));
    return buf;
}
EMSCRIPTEN_KEEPALIVE void tetorisuTestTopOut(void) {
    GameState *gs = g_gameState;
    if (gs->menuState->whichMenu == multiplayerMenu && gs->countdown <= 0) gs->dead = true;
}
// W-391: round-end screenshots vs the bot. what: 0 the bot tops out, 1 the
// player, 2 both (a double KO); 11..17 before the match: a Bo<what-10> series
// (1 is a single game).
EMSCRIPTEN_KEEPALIVE void tetorisuTestRoundEnd(int what) {
    GameState *gs = g_gameState;
    if (what >= 11 && what <= 17) {
        gs->settings->BotSeries = what - 10;
        return;
    }
    if (gs->menuState->whichMenu != gamingMenu || gs->botState == NULL || gs->countdown > 0 || !matchLive(gs)) return;
    if (what == 0 || what == 2) gs->botState->dead = true;
    if (what == 1 || what == 2) gs->dead = true;
}
// W-271: screenshot harness for the festival effects. what: 0 graphics preset
// High, 1 T-spin double, 2 tetorisu, 3 perfect clear (each through the real
// clearLines path on the local board; the bot's board with +10), 4 / 14
// attacks (below), 7 a stack in the danger rows.
static void fakeAttack(GameState *gs, int raw, int sent) {
    gs->attackSeq++;
    gs->lastAttackRaw = raw;
    gs->lastAttackSent = sent;
    gs->linesSent += sent;
}
EMSCRIPTEN_KEEPALIVE void tetorisuTestFx(int what) {
    GameState *gs = g_gameState;
    if (what == 0) { applyGraphicsPreset(gs->settings, 3); return; }
    // 20 / 21: hold the match still (no clock, no bot moves) / let it run
    if (what == 20 || what == 21) { g_testHold = what == 20; return; }
    // 4: the bot attacks the player (5 lines), 14: the player attacks the bot
    // (4 lines), as a clear would: the attack event, then the sent-lines path
    // (comet and garbage included). 24: the player's 4-line attack is all
    // cancelled (the blocked volley).
    if (what == 4 && gs->botState != NULL) { fakeAttack(gs->botState, 5, 5); return; }
    if (what == 14) { fakeAttack(gs, 4, 4); return; }
    if (what == 24) { fakeAttack(gs, 4, 0); return; }
    // W-480: 25 / 35: 5 garbage rows land on the player / the bot, as the
    // landing counter reports it (the hurt band's trigger; the board is untouched)
    if (what == 25 || what == 35) {
        GameState *t = what == 35 ? gs->botState : gs;
        if (t != NULL) {
            t->garbageLandLines = 5;
            t->garbageLandSerial++;
        }
        return;
    }
    // 5: the player tops out, 15: the bot does (the match ends either way)
    if (what == 5) { gs->dead = true; return; }
    if (what == 15 && gs->botState != NULL) { gs->botState->dead = true; return; }
    if (what >= 10) { if (gs->botState == NULL) return; gs = gs->botState; what -= 10; }
    Board *b = gs->boards->leftBoard;
    if (what == 6) {  // W-276: T-purple cells against both walls (frame readability)
        int w = b->xBlocks, h = b->yBlocks;
        for (int y = h - 8; y < h; y++)
            for (int x = 0; x < w; x++) {
                bool wall = x == 0 || x == w - 1 || (y >= h - 2 && x < 3) || (y == h - 3 && x == 1);
                if (!wall) continue;
                getBlock(b, x, y)->occupied = true;
                getBlock(b, x, y)->color = THEME_PIECE_T;
            }
        return;
    }
    if (what == 7) {  // W-290: a stack up into the top rows (the danger face), one column open
        int w = b->xBlocks, h = b->yBlocks;
        for (int y = BUFFER_ROWS + 3; y < h; y++)
            for (int x = 0; x < w; x++) {
                if (x == w - 2) continue;
                getBlock(b, x, y)->occupied = true;
                getBlock(b, x, y)->color = x % 2 ? THEME_PIECE_T : THEME_PIECE_J;
            }
        return;
    }
    if (what == 8) {  // W-295: a ragged mid-height stack of mixed pieces (the well art behind it)
        static const Color mix[] = { THEME_PIECE_T, THEME_PIECE_J, THEME_PIECE_T, THEME_PIECE_S, THEME_PIECE_Z,
                                     THEME_PIECE_T, THEME_PIECE_L, THEME_PIECE_O, THEME_PIECE_I };
        int w = b->xBlocks, h = b->yBlocks;
        for (int x = 0; x < w; x++) {
            int top = h - (5 + (x * 7) % 8);
            for (int y = top; y < h; y++) {
                if (x == 6 && y < h - 2) continue;  // a well for the I
                getBlock(b, x, y)->occupied = true;
                getBlock(b, x, y)->color = mix[(x + 2 * (y / 2)) % 9];
            }
        }
        return;
    }
    int rows = what == 1 ? 2 : what == 2 ? 4 : 1;
    if (what == 3)
        for (int y = 0; y < b->yBlocks; y++)
            for (int x = 0; x < b->xBlocks; x++) getBlock(b, x, y)->occupied = false;
    for (int y = b->yBlocks - rows; y < b->yBlocks; y++)
        for (int x = 0; x < b->xBlocks; x++) {
            getBlock(b, x, y)->occupied = true;
            getBlock(b, x, y)->color = THEME_PIECE_T;
        }
    if (what != 3) {  // keep one cell so it is not a perfect clear
        getBlock(b, 0, b->yBlocks - rows - 1)->occupied = true;
        getBlock(b, 0, b->yBlocks - rows - 1)->color = THEME_GARBAGE;
    }
    gs->pendingSpinType = what == 1 ? MinoT : -1;
    gs->spinTier = 0;
    if (gs->piecesPlaced < 1) gs->piecesPlaced = 1;
    clearLines(gs);
}
// W-420: the menu scene for screenshots: pins its clocks at ms (< 0 lets them
// run), so a capture shows a chosen moment of the 87.8 s schedule.
EMSCRIPTEN_KEEPALIVE void tetorisuTestMenuScene(int ms) { menuScenePin(ms < 0 ? -1.0f : ms / 1000.0f); }
// ...and its graphics preset (0..3) and window size, to check every layout.
EMSCRIPTEN_KEEPALIVE void tetorisuTestMenuSceneSetup(int preset, int w, int h) {
    if (preset >= 0 && preset <= 3) applyGraphicsPreset(g_gameState->settings, preset);
    if (w > 0 && h > 0) SetWindowSize(w, h);
}
// W-300: Zen poses for screenshots and the online self-play check; see zenFxTestHook.
EMSCRIPTEN_KEEPALIVE void tetorisuTestZen(int what) { zenFxTestHook(g_gameState, what); }
// W-332: the B2B lantern for screenshots and the online self-play check.
// what >= 0 sets the local streak to B2B x what; -1 breaks it and releases its
// surge (at least 4) as a clear would, garbage included. +1000: the bot's side.
EMSCRIPTEN_KEEPALIVE void tetorisuTestSurge(int what) {
    GameState *gs = g_gameState;
    if (what >= 1000 || what <= -1000) {
        if (gs->botState == NULL) return;
        gs = gs->botState;
        what = what >= 1000 ? what - 1000 : what + 1000;
    }
    if (what >= 0) { gs->b2b = what; return; }
    int power = surgePower(gs->b2b);
    if (power < SURGE_START) power = SURGE_START;
    int seg[SURGE_SEGMENTS];
    surgeSplit(power, seg);
    for (int i = 0; i < SURGE_SEGMENTS; i++) gs->surgeRawSeg[i] = gs->surgeSentSeg[i] = seg[i];
    gs->surgeClearSent = 0;
    gs->surgeSerial++;
    gs->b2b = B2B_NONE;
    fakeAttack(gs, power, power);
}
// W-350: up to n of Jiawei's undos in a row (the online self-play check);
// returns how many went through.
EMSCRIPTEN_KEEPALIVE int tetorisuTestUndo(int n) {
    int done = 0;
    while (done < n && tryUndo(g_gameState)) done++;
    return done;
}
// Poses the effects `ms` after they started and holds them (the headless
// browser draws a few frames a second); ms < 0 lets them run again.
EMSCRIPTEN_KEEPALIVE void tetorisuTestFxFreeze(int ms) {
    GameState *gs = g_gameState;
    settingsBindFlashPose(ms);   // W-460: a key swap's row flash
    if (ms < 0) { particlesFreeze(false); return; }
    particlesFreeze(false);
    for (int t = 0; t < ms; t += 16) {
        float step = (ms - t < 16 ? ms - t : 16) / 1000.0f;  // exactly ms in all
        updateParticles(step);
        updateComets(step);
        duelFxAdvance(step);
        zenFxAdvance(gs, step);
        surgeFxAdvance(step);
    }
    particlesFreeze(true);
    float age = ms / 1000.0f;
    gs->calloutAge = gs->actionTextAge = age;
    if (gs->botState != NULL) gs->botState->calloutAge = gs->botState->actionTextAge = age;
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
        // W-321: the chat reads its keys first; while its input is open every
        // other key query this frame reads "not pressed"
        chatFrame(gameState);
        float dt = GetFrameTime();
        // online: after a KO both boards stay frozen until the next round (W-201)
        bool mpFrozen = gameState->menuState->whichMenu == multiplayerMenu &&
                        !netRoundLive(gameState->networkState);
        float botDt = gameState->botState != NULL ? GetFrameTime() : 0.0f;
        // Solo / vs-bot pause: the whole match is frozen (no time, no input, no bot).
        bool pausedAtStart = gameState->paused && gameState->menuState->whichMenu == gamingMenu;
        if (pausedAtStart || g_testHold) { dt = 0.0f; botDt = 0.0f; }
        setSfxVolume(settings->SfxVolume);
        setVoiceVolume(settings->VoiceVolume);
        setSpellVoices(settings->SpellVoices != 0);
        // W-410: the menu theme, faded by the screen (silent in a match)
        musicFrame(gameState->menuState->whichMenu, settings->MusicLevel, GetFrameTime());
        if (gameState->menuState->whichMenu == gamingMenu && !matchLive(gameState) && !gameState->paused)
            gameState->resultsAge += GetFrameTime();
        if (!particlesFrozen()) {
            gameState->actionTextAge += GetFrameTime();
            gameState->calloutAge += GetFrameTime();
            if (gameState->botState != NULL) {
                gameState->botState->actionTextAge += GetFrameTime();
                gameState->botState->calloutAge += GetFrameTime();
            }
        }
        if ((gameState->menuState->whichMenu == gamingMenu ||
             gameState->menuState->whichMenu == multiplayerMenu) && matchLive(gameState)
            && gameState->countdown <= 0 && !mpFrozen) {
            gameState->elapsedTime += dt;
        }
        if ((gameState->menuState->whichMenu == gamingMenu ||
             gameState->menuState->whichMenu == multiplayerMenu) && !gameState->dead
            && gameState->countdown > 0 && !mpFrozen) {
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
            && gameState->countdown <= 0 && !mpFrozen) {
            gameState->stamina += gameState->staminaRegen * dt;
            if (gameState->stamina > gameState->staminaMax) gameState->stamina = gameState->staminaMax;
            tickCharacterAbilities(gameState, dt);
            tickCombat(gameState, dt);
            // W-360/361: the incense fuse and the festival finale run on game time;
            // online the finale waits for a peer that has it, on the host's clock
            fuseTick(gameState, dt, true);
            if (gameState->menuState->whichMenu == gamingMenu)
                finaleAdvance(gameState, gameState->elapsedTime, true);
            else if (gameState->finale.peerKnown)
                finaleAdvance(gameState, netFinaleClock(gameState), true);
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
        updateComets(GetFrameTime());
        duelFxFrame(gameState, GetFrameTime());
        roundEndFrame(gameState);                  // W-391: the round-end beat's clock, sounds and copies
        zenFxFrame(gameState, GetFrameTime());
        surgeFxFrame(gameState, GetFrameTime());   // W-332: the B2B lanterns
        finaleFxFrame(gameState, GetFrameTime());  // W-361: the finale's heat
        // each well knows whose it is: its tint and watermark (W-296)
        gameState->boards->leftBoard->character = gameState->characterId;
        if (gameState->botState != NULL)
            gameState->botState->boards->leftBoard->character = gameState->botState->characterId;
        if (gameState->boards->rightBoard != NULL && gameState->menuState->mpCharMenu != NULL)
            gameState->boards->rightBoard->character = gameState->menuState->mpCharMenu->peerChar;
        if(gameState->menuState->running) {
            bool glow = settings->GlowEnabled != 0;
            if (glow && (g_target.texture.width != GetScreenWidth() || g_target.texture.height != GetScreenHeight())) {
                UnloadRenderTexture(g_target);
                UnloadRenderTexture(g_bloomTex);
                g_target = LoadRenderTexture(GetScreenWidth(), GetScreenHeight());
                g_bloomTex = LoadRenderTexture(GetScreenWidth() / 2, GetScreenHeight() / 2);
            }
            duelFxPrerender(gameState);  // the cut-in bands render to their own textures first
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
                festivalSetHeat(finaleFxHeat());   // W-361: the lanterns burn down
                festivalSetMenuScene(musicScreenIsMenu(now));   // W-420: the summer night over the river
                drawBackgroundIfEnabled(settings, GetScreenWidth(), GetScreenHeight(), lanterns);
                // W-271: fireworks go off behind the boards
                if (now == gamingMenu || now == multiplayerMenu) {
                    zenFxDrawBackdrop(gameState);  // W-300: Zen turns the world to paper
                    drawFireworks();
                }
            }
            gameState->menuState->handle(gameState->menuState);
                if(gameState->menuState->whichMenu == gamingMenu) {
                    GameState *bot = gameState->botState;
                    static float botTimer = 0;
                    static int lastPlayerSent = 0, lastBotSent = 0;
                    static int lastPlayerSurge = 0, lastBotSurge = 0;
                    botTimer += botDt;
                    float botInterval = bot != NULL ? botPaceInterval(bot) : 1.0f;
                    if (botTimer > botInterval) botTimer = botInterval;
                    bool frozen = pausedAtStart || gameState->paused;
                    if (!frozen) cheatTick(gameState);  // W-322: /nostamina, /godmode
                    if(bot != NULL && settings->BotEnabled && !frozen && !gameState->cheats.botPaused
                       && (botTimer >= botInterval || fuseUrgent(bot)) && !bot->dead && !gameState->dead
                       && gameState->countdown <= 0 && bot->countdown <= 0 && botHasStamina(bot)
                       && !placementStalled(bot)) {
                        // W-360: a low fuse makes the bot place ahead of its pace
                        botTimer = botTimer >= botInterval ? botTimer - botInterval : 0.0f;
                        botTickAuto(bot);
                    }
                    if(gameState->dead || (bot != NULL && bot->dead)) {
                        // W-273: Rematch on the results card (Menu is handled by the menu layer)
                        GamingMenu *gm = gameState->menuState->gamingMenu;
                        if(gm->rematchRequested) {
                            gm->rematchRequested = false;
                            gm->resultsFocus = 0;
                            botSeriesRematch(gameState);  // W-370: a fresh game, or a fresh series
                        }
                    } else {
                        if (!frozen) {
                            stepPlayerInputs(gameState, dt);
                            cheatTick(gameState);  // a /godmode top-out never reaches the KO seal
                        }
                        // W-312: ?autoplay also plays the local board vs bot (the
                        // Zen demo capture); the harness casts the abilities
                        if (!frozen && bot != NULL && selfplayEnabled()) {
                            gameState->abilitiesManual = true;
                            selfplayTick(gameState, dt);
                        }
                    }
                    holdActionStep(gameState, GetFrameTime());
                    // W-370: a series scores the KO, then starts the next round
                    botSeriesTick(gameState, frozen ? 0.0f : GetFrameTime());
                    if(bot != NULL) {
                        if (matchLive(gameState) && bot->countdown <= 0) {  // the match is over once either side is out
                            bot->stamina += bot->staminaRegen * botDt;
                            if (bot->stamina > bot->staminaMax) bot->stamina = bot->staminaMax;
                            bool botGarbagePending = bot->linesToRecieve > 0;
                            tickGarbageTimer(bot, botDt);
                            if (botGarbagePending && bot->garbageTimer <= 0) {
                                bot->garbageTimer = bot->garbageInterval;
                                recieveLines(bot);
                            }
                            // W-360/361: the bot's fuse (held with /bot pause) and the
                            // finale on the player's round clock
                            if (!gameState->cheats.botPaused) fuseTick(bot, botDt, false);
                            finaleAdvance(bot, gameState->elapsedTime, false);
                        }
                        int dPlayer = gameState->linesSent - lastPlayerSent;
                        int dBot = bot->linesSent - lastBotSent;
                        lastPlayerSent = gameState->linesSent;
                        lastBotSent = bot->linesSent;
                        // W-332: a surge release first (its comets replace the band's
                        // volley), then the attack bands: a hit may wait for their volley
                        int released = surgeFxPoll(gameState);
                        int carried = duelFxPollAttacks(gameState);
                        // W-330: a surge release arrives as its segment packets; its
                        // firework rockets (surgeFx) stand in for the comet
                        int surgePlayer = deliverAttack(gameState, bot, dPlayer, &lastPlayerSurge);
                        int surgeBot = deliverAttack(bot, gameState, dBot, &lastBotSurge);
                        if(dPlayer > 0) {
                            duelFxSend(0, dPlayer, (carried & 1) || (released & 1) || surgePlayer > 0, gameState->boards->leftBoard,
                                       bot->boards->leftBoard, bot->linesToRecieve, gameState->characterId, settings);
                        }
                        if(dBot > 0) {
                            duelFxSend(1, dBot, (carried & 2) || (released & 2) || surgeBot > 0, bot->boards->leftBoard,
                                       gameState->boards->leftBoard, gameState->linesToRecieve, bot->characterId, settings);
                        }
                        if(matchLive(gameState) && gameState->countdown <= 0) bot->elapsedTime += botDt;
                        drawBoardFramed(gameState->boards->leftBoard, settings, uiCharacterColor(gameState->characterId, THEME_FRAME));
                        drawGarbageWarning(gameState);
                        drawBoardMeters(gameState);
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
                        drawBoardMeters(bot);
                        roundEndDrawField(gameState);   // W-391: the sweep, the stack winding up
                    } else {
                        drawBoardFramed(gameState->boards->leftBoard, settings, uiCharacterColor(gameState->characterId, THEME_FRAME));
                        drawGarbageWarning(gameState);
                        drawBoardMeters(gameState);
                        drawAbilityBar(gameState);
                        drawUndoFx(gameState);
                        drawZenFlash(gameState);
                        drawTheoryFx(gameState);
                        drawClearFx(gameState);
                        drawLockFx(gameState);
                        if (bot != NULL) drawTheoryFx(bot);
                    }
                    finaleFxDrawTint(gameState);   // W-361
                    drawPreviewCol(gameState->previewCol, settings);
                    if (gameState->allowHold) drawHold(gameState);
                    if (!roundEndHidesPiece(0)) {
                        drawMino(gameState->mino, settings);
                        drawActiveMinoFx(gameState);
                        drawGhostMinoPulsing(gameState);
                        if (gameState->foresightActive) drawForesightOutline(gameState);
                    }
                    if(bot != NULL) {
                        if (!roundEndHidesPiece(1)) {
                            drawMino(bot->mino, bot->settings);
                            drawActiveMinoFx(bot);
                            drawGhostMinoPulsing(bot);
                        }
                        if (bot->botWeights.allowHold) drawHold(bot);
                        drawPreviewCol(bot->previewCol, bot->settings);
                    }
                    zenFxDrawOverlay(gameState);
                    surgeFxDrawLanterns(gameState);
                    drawActionText(gameState);
                    drawStatsPanel(gameState, settings->StartX, bot != NULL ? "YOU" : "STATS", true);
                    if(bot != NULL) drawStatsPanel(bot, bot->settings->StartX, "BOT", true);
                    duelFxDrawResults(gameState);
                    drawClearCallout(gameState, settings->StartX);
                    if (bot != NULL) drawClearCallout(bot, bot->settings->StartX);
                    drawGameTimer(gameState);
                    finaleFxDrawChip(gameState);
                    drawBotSeriesRecord(gameState);
                    if (gameState->countdown > 0) drawCountdown(gameState);
                    drawHoldActionBar(gameState);
                    if (bot != NULL) {
                        roundEndDraw(gameState);       // W-391: poses, stamp, banner, the last firework
                        roundEndDrawChip(gameState);
                    } else if (gameState->dead) {
                        drawDeathPopup(gameState);     // solo: the KO hanko, as before
                    }
                    drawResultsCard(gameState, gameState->menuState->gamingMenu->resultsFocus);
                    roundEndDrawOverCard(gameState);   // single game: the hanko pressed on the card
                    chatDrawMatch(gameState);
                    if (gameState->paused) drawPauseOverlay(gameState->menuState);
                }
                if(gameState->menuState->whichMenu == multiplayerMenu) {
                    NetworkState *network = gameState->networkState;
                    if (gameState->dead) {
                        netLocalTopOut(gameState);
                    } else if (netRoundLive(network)) {
                        stepPlayerInputs(gameState, dt);
                        selfplayTick(gameState, dt);
                    }
                    holdActionStep(gameState, GetFrameTime());
                    netTickSeries(gameState, GetFrameTime());
                }
                if(gameState->menuState->whichMenu == multiplayerMenu) {
                    NetworkState *network = gameState->networkState;
                    drawBoardsFramed(gameState->boards, settings, uiCharacterColor(gameState->characterId, THEME_FRAME), THEME_FRAME);
                    drawGarbageWarning(gameState);
                    drawBoardMeters(gameState);
                    drawRemoteMeters(gameState);
                    {
                        // comets both ways: our sent lines, and the peer's as they arrive
                        static int lastLocalSent = 0;
                        static uint32_t lastRemoteSeen = 0;
                        int dl = gameState->linesSent - lastLocalSent;
                        uint32_t rs = network->lastRemoteLinesSent;
                        bool live = netRoundLive(network);
                        // a side's cut-in volley replaces its comet (W-295), and a
                        // surge release's firework comets replace both (W-332)
                        int released = live ? surgeFxPoll(gameState) : 0;
                        int carried = duelFxPollAttacks(gameState);
                        if (dl > 0 && live)
                            duelFxSend(0, dl, (carried & 1) || (released & 1), gameState->boards->leftBoard, gameState->boards->rightBoard,
                                       gameState->remoteIncoming + dl, gameState->characterId, settings);
                        if (rs > lastRemoteSeen && live) {
                            // the peer sends only what got through its cancelling: that stands in for its raw attack
                            int d = (int)(rs - lastRemoteSeen);
                            bool remoteCarried = duelFxAttack(1, d, d) || (released & 2);
                            duelFxSend(1, d, remoteCarried, gameState->boards->rightBoard, gameState->boards->leftBoard,
                                       gameState->linesToRecieve, gameState->menuState->mpCharMenu->peerChar, settings);
                        }
                        lastLocalSent = gameState->linesSent;
                        lastRemoteSeen = rs;
                    }
                    drawAbilityBar(gameState);
                    drawUndoFx(gameState);
                    drawZenFlash(gameState);
                    drawTheoryFx(gameState);
                    drawClearFx(gameState);
                    drawLockFx(gameState);
                    roundEndDrawField(gameState);   // W-391
                    finaleFxDrawTint(gameState);   // W-361
                    drawPreviewCol(gameState->previewCol, settings);
                    drawRightPreviewCol(gameState->rightPreviewCol, settings);
                    if (gameState->allowHold) drawHold(gameState);
                    drawRightHold(gameState);
                    if (!roundEndHidesPiece(0)) {
                        drawMino(gameState->mino, settings);
                        drawActiveMinoFx(gameState);
                        drawGhostMinoPulsing(gameState);
                        if (gameState->foresightActive) drawForesightOutline(gameState);
                    }
                    if (netRoundLive(network)) drawRemoteMino(gameState, settings);
                    zenFxDrawOverlay(gameState);
                    surgeFxDrawLanterns(gameState);
                    drawActionText(gameState);
                    drawCombatTicker(gameState);
                    if (network->series.format > 1) drawSeriesRecord(gameState);
                    drawStatsPanel(gameState, settings->StartX, "YOU", true);
                    drawStatsPanel(gameState, gameState->boards->rightBoard->startX, "OPPONENT", false);
                    drawClearCallout(gameState, settings->StartX);
                    drawGameTimer(gameState);
                    finaleFxDrawChip(gameState);
                    if (gameState->countdown > 0 && netRoundLive(network)) drawCountdown(gameState);
                    drawHoldActionBar(gameState);
                    // W-391: the round-end beat, then (final round) the card grows out of its chip
                    roundEndDraw(gameState);
                    roundEndDrawChip(gameState);
                    drawSeriesScoreCard(gameState);
                    drawResultsStrip(gameState);
                    chatDrawMatch(gameState);
                }
            if (gameState->menuState->whichMenu == gamingMenu || gameState->menuState->whichMenu == multiplayerMenu) {
                duelFxDrawBands(gameState);
                drawComets();
                surgeFxDrawComets();
            }
            drawToast(gameState->menuState);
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
                // W-302: the whole frame, scaled down into the half-size bloom texture
                // (drawn 1:1 it only ever held the top-left quarter of the screen)
                DrawTexturePro(g_target.texture, srcRec,
                               (Rectangle){ 0, 0, (float)g_bloomTex.texture.width, (float)g_bloomTex.texture.height },
                               (Vector2){ 0, 0 }, 0.0f, WHITE);
                EndShaderMode();
                EndTextureMode();
                BeginTextureMode(g_target);
                /* Screen blend (dst + src*(1-dst)) instead of additive: an 8-bit
                 * channel that is already near 1 (gold's red) can't clip while
                 * the others keep rising, so warm colours keep their hue (W-144). */
                // on Zen's paper the bloom would only wash the white out
                float bloomScale = settings->BloomScale * (1.0f - 0.85f * zenFxPaper());
                unsigned char bloomK = (unsigned char)(fminf(fmaxf(bloomScale * 0.5f, 0.0f), 1.0f) * 255.0f);
                rlSetBlendFactors(RL_ONE_MINUS_DST_COLOR, RL_ONE, RL_FUNC_ADD);
                BeginBlendMode(BLEND_CUSTOM);
                DrawTexturePro(g_bloomTex.texture,
                               (Rectangle){ 0, 0, (float)g_bloomTex.texture.width, -(float)g_bloomTex.texture.height },
                               (Rectangle){ 0, 0, (float)g_target.texture.width, (float)g_target.texture.height },
                               (Vector2){ 0, 0 }, 0.0f, (Color){ bloomK, bloomK, bloomK, 255 });
                EndBlendMode();
                EndTextureMode();
                BeginDrawing();
                ClearBackground(BLACK);
                float shake = settings->ShakeEnabled ? currentShake() * settings->ShakeScale : 0.0f;
                SetShaderValue(g_postShader, g_locRes, (float[2]){ (float)g_target.texture.width, (float)g_target.texture.height }, SHADER_UNIFORM_VEC2);
                SetShaderValue(g_postShader, g_locTime, (float[1]){ (float)GetTime() }, SHADER_UNIFORM_FLOAT);
                SetShaderValue(g_postShader, g_locShake, (float[1]){ shake }, SHADER_UNIFORM_FLOAT);
                float vig = settings->VignetteStrength;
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
                // W-188: the bot's plan (opener stage, PC hunt, fallback)
                if (gs->botState != NULL) {
                    const char *plan = botPlanStateName(gs->botState);
                    size_t used = strlen(info);
                    snprintf(info + used, sizeof(info) - used, "\nbot plan: %s", plan[0] ? plan : "-");
                }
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
    InitWindow(settings->ScreenWidth, settings->ScreenHeight, "Yomiya");
    backgroundsLoad();
    apInit();
    selfplayInit();
    SetExitKey(KEY_NULL);
    SetTargetFPS(settings->FrameRate);
    fontsLoad();
    initAudio();
    setSfxVolume(settings->SfxVolume);
    setVoiceVolume(settings->VoiceVolume);
    setSpellVoices(settings->SpellVoices != 0);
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
    duelFxUnload();
    roundEndUnload();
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
