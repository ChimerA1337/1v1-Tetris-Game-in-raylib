#include "model/botplan.h"
#include "model/gameState.h"
#include "model/surge.h"
#include "model/randomizer.h"
#include "model/replay.h"
#include <string.h>
#include "model/board.h"
#include <stdlib.h>
#include "model/minos.h"
#include "shared/settings.h"
#include "shared/definitions.h"
#include "view/preview.h"
#include "view/hold.h"
#include "view/menu.h"
#include "net/profile.h"
#include "net/chat.h"
GameState *createGameState() {
    GameState *gameState = calloc(1, sizeof(GameState));   // every field starts at zero (abilityCharge was read unset)
    gameState->botState = NULL;
    memset(&gameState->cheats, 0, sizeof(gameState->cheats));
    memset(&gameState->fuse, 0, sizeof(gameState->fuse));
    memset(&gameState->finale, 0, sizeof(gameState->finale));
    gameState->fuse.remoteFrac = -1.0f;
    memset(&gameState->botSeries, 0, sizeof(gameState->botSeries));
    seriesInit(&gameState->botSeries.series);
    gameState->forfeited = false;
    undoReset(gameState);
    gameState->undoFxActive = false;
    gameState->chat = chatCreate();
    gameState->moveSfxGap = 1.0f;
    gameState->characterId = 0;
    gameState->abilitiesManual = false;
    gameState->attackSeq = 0;
    gameState->lastAttackRaw = 0;
    gameState->lastAttackSent = 0;
    gameState->garbageLandSerial = gameState->garbageLandLines = 0;
    gameState->remoteLandKnown = false;
    gameState->remoteLandSerial = gameState->remoteLandLines = 0;
    gameState->zenBankSerial = gameState->zenBankCount = 0;
    gameState->zenReleaseSerial = gameState->zenReleaseLines = gameState->zenReleaseSent = 0;
    gameState->remoteZenKnown = gameState->remoteZenActive = false;
    gameState->remoteZenLines = 0;
    gameState->remoteZenFrac = 0;
    gameState->botMode = 0;
    gameState->botWeights.landingHeight = -4.500158825;
    gameState->botWeights.linesCleared = 3.418126810;
    gameState->botWeights.rowTransitions = -3.217888286;
    gameState->botWeights.colTransitions = -9.348695305;
    gameState->botWeights.holes = -7.898265927;
    gameState->botWeights.wellSums = -3.385597224;
    gameState->botWeights.bumpiness = -0.36;
    gameState->botWeights.tSpin = 2.0;
    gameState->botWeights.tetorisu = 3.0;
    gameState->botWeights.perfectClear = 5.0;
    gameState->botWeights.combo = 1.0;
    gameState->botWeights.lookahead = 5;
    gameState->botWeights.pps = 1.0f;
    gameState->botWeights.allowHold = 1;
    gameState->botWeights.staminaMax = STAMINA_MAX;
    gameState->botWeights.staminaRegen = STAMINA_REGEN;
    gameState->botWeights.garbageInterval = GARBAGE_INTERVAL;
    gameState->botWeights.garbageDrainInterval = GARBAGE_DRAIN_INTERVAL;
    gameState->botWeights.damageMultiplier = 1.0;
    gameState->botWeights.defenceMultiplier = 1.0;
    gameState->botWeights.mistakeRate = 0;
    gameState->botWeights.garbageReaction = 0;
    gameState->botWeights.ignoreStamina = 0;
    gameState->botWeights.attack = 0;
    gameState->botWeights.strategy = 0;
    gameState->botWeights.staminaPace = 0;
    gameState->botWeights.thinkJitter = 0;
    gameState->botWeights.tSlot = 0;
    gameState->botInterval = 0;
    gameState->settings = createSettingsStruct();
    Settings *settings = gameState->settings;
    loadSettings(settings, "data/settings.txt");
    gameState->baseStartX = settings->StartX;
    gameState->boards = createBoards(settings);
    gameState->bags = NULL;
    gameState->mino = NULL;
    gameState->ghostMino = NULL;
    gameState->paused = false;
    gameState->DAStimer = 0;
    gameState->previewCol = createPreviewCol(settings);
    gameState->rightPreviewCol = createRightPreviewCol(settings);
    gameState->hold = createHold(settings);
    gameState->rightHold = createHold(settings);
    gameState->menuState = createMenuState(gameState);
    gameState->networkState = createNetworkState();
    gameState->botCharacterId = 0;
    gameState->botPlan = NULL;
    gameState->foresightActive = false;
    gameState->foresightCellCount = 0;
    gameState->foresightLines = 0;
    gameState->garbageEdgeGlow = false;
    gameState->remoteMeterKnown = false;
    gameState->remoteIncoming = 0;
    gameState->remoteGarbageFrac = 0;
    gameState->remoteStamina = 1.0f;
    gameState->remoteFinalSecond = false;
    gameState->garbageSiren = false;
    gameState->frameIndex = 0;
    replayReset(gameState, 0);
    gameState->combatTickerCount = 0;
    holdActionReset(&gameState->holdAction);
    gameState->account = createAccountState();
    accountLoadConfig(gameState->account);
    accountRestoreSession(gameState->account);
    gameState->linesToRecieve = 0;
    gameState->combo = 0;
    gameState->comboSent = 0;
    gameState->inputQueueLen = 0;
    gameState->inputBufferLen = 0;
    gameState->leftHeld = gameState->rightHeld = gameState->softHeld = gameState->shiftHeld = false;
    gameState->dead = false;
    gameState->countdown = 0;
    gameState->countdownStage = 0;
    gameState->garbageTimer = GARBAGE_INTERVAL;
    gameState->lockFxActive = false;
    gameState->lockFxTimer = 0;
    memset(gameState->lockFxCells, 0, sizeof(gameState->lockFxCells));
    gameState->clearFxCount = 0;
    gameState->clearFxTimer = 0;
    memset(gameState->clearFxRows, 0, sizeof(gameState->clearFxRows));
    gameState->holdFxTimer = 0;
    gameState->theoryFxActive = false;
    gameState->theoryFxTimer = 0;
    gameState->theoryFxCount = gameState->theoryFxLanded = 0;
    gameState->theoryStallTimer = 0;
    gameState->garbageAlarmStage = 0;
    gameState->stamina = STAMINA_MAX;
    gameState->staminaMax = STAMINA_MAX;
    gameState->staminaRegen = STAMINA_REGEN;
    gameState->garbageInterval = GARBAGE_INTERVAL;
    gameState->garbageDrainInterval = GARBAGE_DRAIN_INTERVAL;
    gameState->allowHold = 1;
    gameState->damageMultiplier = 1.0f;
    gameState->defenceMultiplier = 1.0f;
    gameState->elapsedTime = 0;
    gameState->piecesPlaced = 0;
    gameState->linesCleared = 0;
    gameState->linesSent = 0;
    gameState->actionText[0] = '\0';
    gameState->actionTextAge = 0;
    gameState->actionTextRarity = 0;
    gameState->calloutPrefix[0] = gameState->calloutMain[0] = '\0';
    gameState->calloutTier = gameState->calloutKind = gameState->calloutCombo = 0;
    gameState->calloutAge = 99.0f;
    gameState->maxCombo = gameState->attackTotal = gameState->bestClearRank = 0;
    gameState->lastClearGarbageRows = gameState->garbageClears = gameState->garbageClearAttack = 0;
    gameState->bestClearText[0] = '\0';
    gameState->bestClearKind = 0;
    gameState->resultsAge = 0;
    gameState->pendingSpinType = -1;
    gameState->lastActionWasRotation = false;
    gameState->lastKickTest = -1;
    gameState->spinTier = 0;
    gameState->doubleTBag = false;
    gameState->surgeSerial = 0;
    gameState->remoteSurgeSerial = 0;
    memset(gameState->surgeSentSeg, 0, sizeof(gameState->surgeSentSeg));
    memset(gameState->surgeRawSeg, 0, sizeof(gameState->surgeRawSeg));
    memset(gameState->remoteSurgeSeg, 0, sizeof(gameState->remoteSurgeSeg));
    surgeReset(gameState);
    gameState->cooldownA = gameState->cooldownS = gameState->cooldownD = 0;
    gameState->spikeTimer = 0;
    gameState->lastTSpinAnchorX = -1;
    gameState->hasRemoteMino = false;
    gameState->remoteMinoType = 0;
    memset(gameState->remoteMinoCells, 0, sizeof(gameState->remoteMinoCells));
    memset(gameState->remoteGhostCells, 0, sizeof(gameState->remoteGhostCells));
    return gameState;
}
void freeGameState(GameState *gameState) {
    if (gameState->botState != NULL) freeGameState(gameState->botState);
    botPlanFree(gameState);
    freeBoards(gameState->boards);
    freeBags(gameState->bags);
    freeMino(gameState->mino);
    freeMino(gameState->ghostMino);
    freePreviewCol(gameState->previewCol);
    freePreviewCol(gameState->rightPreviewCol);
    free(gameState->hold);
    free(gameState->rightHold);
    freeMenuState(gameState->menuState);
    freeNetworkState(gameState->networkState);
    chatFree(gameState->chat);
    freeAccountState(gameState->account);
    freeSettings(gameState->settings);
    free(gameState);
}

void rebuildBoardLayouts(GameState *gameState) {
    Settings *settings = gameState->settings;
    freeBoards(gameState->boards);
    gameState->boards = createBoards(settings);
    freePreviewCol(gameState->previewCol);
    gameState->previewCol = createPreviewCol(settings);
    freePreviewCol(gameState->rightPreviewCol);
    gameState->rightPreviewCol = createRightPreviewCol(settings);
    free(gameState->hold);
    gameState->hold = createHold(settings);
    free(gameState->rightHold);
    gameState->rightHold = createHold(settings);
    gameState->baseStartX = settings->StartX;
}
