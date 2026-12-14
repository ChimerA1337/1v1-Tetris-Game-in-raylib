#ifndef GAMESTATE_H
#define GAMESTATE_H

#include "model/board.h"
#include "model/randomizer.h"
#include <stdbool.h>

typedef struct Tetrimino Mino;
typedef struct Settings Settings;
typedef struct MenuState MenuState;
typedef struct NetworkState NetworkState;
typedef struct PreviewColumn PreviewCol;
typedef struct Hold Hold;

// Cold-Clear-style configurable evaluation weights for the heuristic bot.
typedef struct BotWeights {
    double landingHeight;
    double linesCleared;
    double rowTransitions;
    double colTransitions;
    double holes;
    double wellSums;
    double bumpiness;
    double tSpin;
    double tetris;
    double perfectClear;
    double combo;       // locked to 0 for now
    int lookahead;      // 0-8 pieces; also the bot's preview box count
    float pps;          // bot pieces per second
    int allowHold;      // 0 = bot has no hold box
    // character-style settings for the bot (doubles: bot menu sliders are double*)
    double staminaMax;
    double staminaRegen;
    double garbageInterval;
    double garbageDrainInterval;
    double damageMultiplier;  // scales lines the bot sends
    double defenceMultiplier; // divides garbage the bot receives
} BotWeights;

typedef struct GameState {
    struct GameState *botState;
    int botMode;
    BotWeights botWeights;
    int baseStartX;
    Boards *boards;
    Bags *bags;
    Mino *mino;
    Mino *ghostMino;
    bool paused;
    float DAStimer;
    PreviewCol *previewCol;
    PreviewCol *rightPreviewCol;
    Hold *hold;
    Hold *rightHold;
    MenuState *menuState;
    NetworkState *networkState;
    Settings *settings;
    int linesToRecieve;
    int combo;
    bool dead;
    float countdown;     // seconds left of the 3-2-1 pre-game countdown, 0 = playing
    int countdownStage;  // last stage shown/beeped, for edge-triggered sounds
    float garbageTimer;  // seconds until queued garbage lands on this board
    int garbageAlarmStage; // last alarm second beeped while garbage is pending
    float stamina;       // placement stamina, drains per piece, regens over time
    // per-character stats (defaults in definitions.h, overridden by characters)
    float staminaMax;
    float staminaRegen;      // per second
    float garbageInterval;   // seconds before queued garbage lands
    float garbageDrainInterval; // seconds for the bar to drain when nothing queued
    int allowHold;           // 0 = no hold box
    float damageMultiplier;  // scales lines this side sends (character)
    float defenceMultiplier; // divides garbage this side receives (character)
    float elapsedTime;
    int piecesPlaced;
    int linesCleared;
    int linesSent;
    float comboSent;      // attack sent during the current combo streak (thunder warning at >10)
    int finesseErrors;   // sub-optimal inputs, evaluated per placed mino (four.lol finesse)
    // per-piece input log: every move/rotate input while a mino is active is
    // recorded here and judged only when the mino is placed (commitMinoToBoard)
    int inputLog[64];
    int inputLogEffective[64]; // 1 = the input changed the mino, 0 = no-op
    int inputLogDelta[64];     // cells moved (x) for move inputs, rotation steps for rotates
    int inputLogLen;
    int spawnAnchorX;    // anchor x when the active mino spawned
    int spawnRotation;   // rotation when the active mino spawned
    bool dasFired;       // initial DAS has fired for the currently held direction
    // fixed-timestep input: polled once per render frame, consumed per logic tick
    int inputQueue[32];      // queued INPUT_* press events
    int inputQueueLen;
    int inputBuffer[8];      // presses waiting for a legal moment (e.g. hard drop in countdown)
    float inputBufferAge[8];
    int inputBufferLen;
    bool leftHeld, rightHeld, softHeld, shiftHeld;
    float slowDropTimer; // shift+soft drop accumulator (seconds)
    // character abilities (predefined characters only, characterId > 0)
    int characterId;         // 0 = custom character, no abilities
    float abilityCharge;     // "lines" resource spent on abilities
    bool hasLastPlaced;      // for Undo: the last committed mino
    int lastPlacedType;
    int lastPlacedCells[4][2];
    float undoCooldown;      // seconds until Undo (A) is ready again
    bool undoFxActive;       // undo fanfare: removed cells blink white and fade out
    float undoFxTimer;
    int undoFxCells[4][2];
    bool zoneActive;         // Jiawei ultimate: lines cleared rest at the bottom, not sent
    float zoneTimer;         // seconds left in the zone
    int zoneLines;           // stored lines (max ZONE_MAX_LINES)
    int zoneRestRows[64];    // rows currently resting on the board during the zone
    int zoneRestRowCount;
    float zenFlashTimer;     // all-pieces-flash-white timer on zone activation
    // Lisa
    bool doubleTBag;          // 8-bag randomizer with a second T (Double Efficiency)
    float cooldownA, cooldownS, cooldownD; // ability cooldowns (s)
    float spikeTimer;         // 1.5x attack on t-spin clears while > 0
    bool tSwapActive;         // active mino is the swapped-in T (cannot be held)
    int tSwapStoredType;      // the piece that comes back after the T is placed
    int pendingStoredType;    // spawn this instead of the bag next (-1 = none)
    int lastTSpinAnchorX;     // clean-stacking passive streak (-1 = none)
    // Forget the Theory animation: random pieces dropping in from the top
    bool theoryFxActive;
    float theoryFxTimer;
    int theoryFxCount;
    int theoryFxBoard[6];        // 0 = left board, 1 = right board
    int theoryFxType[6];
    int theoryFxAnchorX[6];
    int theoryFxRestY[6];        // rest anchor row
    int theoryFxOffs[6][4][2];   // cell offsets relative to the anchor
    float zenTimer;          // Jiawei passive: attack/defence grow every 30 s
    char actionText[48];
    float actionTextAge;
    // render-side graphics fx (timers ticked in tickCharacterAbilities)
    bool lockFxActive;         // squash pulse on the last locked mino
    float lockFxTimer;
    int lockFxCells[4][2];
    int clearFxRows[10];       // rows that just cleared (flash-and-shrink fx)
    int clearFxCount;
    float clearFxTimer;
    float holdFxTimer;         // pop animation on the hold box after a swap
    int pendingSpinType;
    bool lastActionWasRotation;
    int lastKickTest;
    int spinTier;
    bool hasRemoteMino;
    int remoteMinoType;
    int remoteMinoCells[4][2];
    int remoteGhostCells[4][2];
} GameState;

GameState *createGameState();
void freeGameState(GameState *gameState);

#endif