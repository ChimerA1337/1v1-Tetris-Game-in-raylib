#ifndef GAMESTATE_H
#define GAMESTATE_H
#include "model/board.h"
#include "model/randomizer.h"
#include "shared/definitions.h"
#include "model/holdAction.h"
#include "model/undo.h"
#include "net/series.h"
#include <stdbool.h>
#include <stdint.h>
typedef struct Tetrimino Mino;
typedef struct Settings Settings;
typedef struct MenuState MenuState;
typedef struct NetworkState NetworkState;
typedef struct AccountState AccountState;
typedef struct PreviewColumn PreviewCol;
typedef struct Hold Hold;
typedef struct BotPlan BotPlan;
typedef struct ChatState ChatState;
// W-322: offline cheat commands typed into the chat (model/cheats.c). Reset with
// the game (resetGame): toggles last until the next restart or rematch.
typedef struct CheatState {
    bool used;              // a command ran this game: CHEATS tag, replay not saved
    bool godmode;           // topping out wipes the board instead
    bool noStamina;         // stamina stays full
    bool botPaused;         // vs bot: the bot makes no moves
    bool botSpeedSet;       // vs bot: /speed changed the bot's pace (restored on reset)
    bool noFuse;            // W-360: the incense fuse stays out (yours and the bot's)
    float botPpsOrig;
    int botIgnoreStaminaOrig;
    int botStaminaPaceOrig;
} CheatState;
// W-370: a vs-bot series (model/botSeries.c) on the online series machine.
// Side 0 is the player, side 1 the bot.
typedef struct BotSeriesState {
    Series series;          // format 1 (single game, no series) or 3 / 5 / 7
    bool lastForfeit;       // the last round ended in the player's hold-R forfeit
    bool cheated;           // a cheat ran in some round: CHEATS stays for the series
    float baseDamage[2];    // damage / defence multipliers at series start, put back
    float baseDefence[2];   // every round (Jiawei's passive grows them in a round)
} BotSeriesState;
typedef struct BotWeights {
    double landingHeight;
    double linesCleared;
    double rowTransitions;
    double colTransitions;
    double holes;
    double wellSums;
    double bumpiness;
    double tSpin;
    double tetorisu;
    double perfectClear;
    double combo;
    int lookahead;
    float pps;
    int allowHold;
    double staminaMax;
    double staminaRegen;
    double garbageInterval;
    double garbageDrainInterval;
    double damageMultiplier;
    double defenceMultiplier;
    double mistakeRate;
    double garbageReaction;
    int ignoreStamina;
    double attack;
    int strategy;
    int staminaPace;
    double thinkJitter;
    double tSlot;
} BotWeights;
#define GARBAGE_PACKETS_MAX 8
// W-360 incense fuse (model/fuse.h): the minimum speed. Each new active piece
// gets FUSE_SECONDS of game time; at 0 it hard-drops where it is.
typedef struct FuseState {
    bool enabled;       // the mode has a fuse (vs bot, online); off in Just me and Settings
    float timer;        // seconds left on the active piece
    bool holdUsed;      // this piece's one hold refresh is spent
    int tickStage;      // the last warning tick played (half seconds left)
    int locks;          // fuse locks this round
    int lockSerial;     // fuse locks ever (never reset; the view flares on a change)
    bool remoteKnown;   // online: the peer's packets carry its fuse
    float remoteFrac;   // online: the peer's fuse left, 1..0 (-1: no fuse)
} FuseState;
// W-361 festival finale (model/finale.h): the overtime that makes a round end.
typedef struct FinaleState {
    bool enabled;       // the mode has a finale (vs bot, online with a peer that has it)
    float clock;        // the round time it has reached (never goes back in a round)
    int step;           // heat steps reached (the attack multiplier is 1.1^step)
    int rowsRisen;      // rising rows so far
    int announceSerial; // steps announced ever (never reset; the view reacts)
    bool peerKnown;     // online: the peer's packets carry the finale clock
    float hostOffset;   // online joiner: host clock minus own elapsed time
} FinaleState;
typedef struct GameState {
    struct GameState *botState;
    BotPlan *botPlan;       // scripted bot play (model/botplan.c), NULL until used
    int botMode;
    bool abilitiesManual;  // W-312 demo: self-play never casts an ability itself (the harness does)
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
    AccountState *account;
    Settings *settings;
    int linesToRecieve;
    int combo;
    bool dead;
    float countdown;
    int countdownStage;
    float garbageTimer;
    int garbageAlarmStage;
    float stamina;
    float botInterval;
    float staminaMax;
    float staminaRegen;
    float garbageInterval;
    float garbageDrainInterval;
    int allowHold;
    float damageMultiplier;
    float defenceMultiplier;
    float elapsedTime;
    int piecesPlaced;
    int linesCleared;
    int linesSent;
    float comboSent;
    int finesseErrors;
    int inputLog[64];
    int inputLogEffective[64];
    int inputLogDelta[64];
    int inputLogLen;
    long frameIndex;
    unsigned rngSeed;
    int replayRing[4096];
    int replayHead;
    int replayCount;
    int spawnAnchorX;
    int spawnRotation;
    bool dasFired;
    int inputQueue[32];
    int inputQueueLen;
    int inputBuffer[8];
    float inputBufferAge[8];
    int inputBufferLen;
    bool leftHeld, rightHeld, softHeld, shiftHeld;
    float slowDropTimer;
    bool slowDropRested;   // W-366: the slow drop has played its landing pat for this rest
    float hurtVoiceTimer;     // W-491: gap before the next hurt voice may play
    float noStaminaSfxTimer;  // W-401: gap before the next "no stamina" knock may play
    float moveSfxGap;
    int characterId;
    float abilityCharge;
    int lastPlacedType;
    int lastPlacedCells[4][2];
    UndoHistory undo;       // W-350: Jiawei's Undo, its steps and charges (model/undo.h)
    bool undoFxActive;
    float undoFxTimer;
    int undoFxCells[4][2];
    // Zen (W-300): while zoneActive, every full row moves to the bottom of the
    // board as a "zen line"; zoneLines of them stack there (the bottom rows).
    bool zoneActive;
    float zoneTimer;
    int zoneLines;
    float zenFlashTimer;
    bool doubleTBag;
    float cooldownA, cooldownS, cooldownD;
    float spikeTimer;
    bool foresightActive;
    int foresightCellCount;
    int foresightCells[FORESIGHT_MAX_CELLS][3];
    int foresightLines;
    int lastTSpinAnchorX;
    bool theoryFxActive;
    float theoryFxTimer;
    int theoryFxCount;
    int theoryFxBoard[6];
    int theoryFxType[6];
    int theoryFxAnchorX[6];
    int theoryFxRestY[6];
    int theoryFxOffs[6][4][2];
    int theoryFxLanded;        // W-317: pieces on the board so far
    float theoryStallTimer;    // W-317: no placing while > 0 (game time)
    float zenTimer;
    char actionText[48];
    float actionTextAge;
    int actionTextRarity;
    // W-271: the clear callout beside the board (Dela, the effects ladder).
    // Prefix "T-SPIN" / "PERFECT", main "DOUBLE" / "CLEAR", tier 0..3.
    char calloutPrefix[16];
    char calloutMain[16];
    int calloutTier;
    int calloutKind;     // CALLOUT_PLAIN / _TSPIN / _TETORISU / _PC
    int calloutCombo;
    float calloutAge;
    // W-273: the results card (best clear = the clear with the highest rank)
    int maxCombo;
    int attackTotal;
    int bestClearRank;
    char bestClearText[32];
    int bestClearKind;
    float resultsAge;    // seconds since the match ended (vs bot / solo)
    bool lockFxActive;
    float lockFxTimer;
    int lockFxCells[4][2];
    int clearFxRows[10];
    int clearFxCount;
    float clearFxTimer;
    float holdFxTimer;
    int pendingSpinType;
    bool lastActionWasRotation;
    int lastKickTest;
    int spinTier;
    bool hasRemoteMino;
    int remoteMinoType;
    int remoteMinoCells[4][2];
    int remoteGhostCells[4][2];
    int botCharacterId;
    bool garbageEdgeGlow;
    // W-272: the online opponent's meters, from its state packets
    bool remoteMeterKnown;
    int remoteIncoming;
    float remoteGarbageFrac;
    float remoteStamina;
    bool remoteFinalSecond;
    // W-390: the opponent's last garbage landing, from its state packets
    // (remoteLandKnown false: an older build that does not send it)
    bool remoteLandKnown;
    int remoteLandSerial;
    int remoteLandLines;
    bool garbageSiren;
    char combatTicker[4][72];
    float combatTickerAge[4];
    uint8_t combatTickerEvent[4];
    int combatTickerCount;
    HoldAction holdAction;  // W-260 hold-to-restart / forfeit (kept across resetGame)
    // The last clear that attacked (the cut-ins read it): attackSeq counts such
    // clears, lastAttackRaw is that clear's attack before cancelling and
    // lastAttackSent what was left to send after it.
    int attackSeq;
    int lastAttackRaw;
    int lastAttackSent;
    // W-390: garbage that really landed on this board (the hurt cut-in reads
    // it). garbageLandSerial counts landings of the queue, never reset;
    // garbageLandLines is the rows the last one pushed up. Finale rows and
    // fully cancelled attacks never count.
    int garbageLandSerial;
    int garbageLandLines;
    // W-300 Zen presentation events (never reset; view/zenFx.c reacts to the
    // serials): the rows the last bank threw down, with their colours from
    // before the move, and the last release (lines banked, attack sent).
    int zenBankSerial;
    int zenBankCount;
    int zenBankRows[ZEN_FX_ROWS];
    Color zenBankColors[ZEN_FX_ROWS][ZEN_FX_COLS];
    int zenReleaseSerial;
    int zenReleaseLines;
    int zenReleaseSent;
    // W-300: the online opponent's Zen, from its state packets (absent from
    // older builds: remoteZenKnown stays false)
    bool remoteZenKnown;
    bool remoteZenActive;
    int remoteZenLines;
    float remoteZenFrac;
    // W-330 back-to-back and Surge (model/surge.h): b2b is the displayed
    // "B2B xN" (-1 = no streak). surgeSerial counts releases (never reset);
    // surgeSentSeg is the last release's three segments after cancelling,
    // surgeRawSeg before it.
    int b2b;
    int surgeSerial;
    int surgeSentSeg[3];
    int surgeRawSeg[3];
    int surgeClearSent;     // that clear's own attack left after cancelling (rides comet 1)
    // The pending garbage as packets (each lands with its own hole column);
    // they always add up to linesToRecieve after garbageSyncPackets.
    int garbagePacket[GARBAGE_PACKETS_MAX];
    bool garbagePacketSurge[GARBAGE_PACKETS_MAX];
    int garbagePacketCount;
    // W-330: the online opponent's streak and its last surge release, from
    // its state packets (absent from older builds: remoteB2bKnown false)
    bool remoteB2bKnown;
    int remoteB2b;
    int remoteSurgeSerial;
    int remoteSurgeSeg[3];
    // W-331 garbage-clear penalty (model/garbageClear.h): the garbage rows the
    // last clear took, and per round the clears that took any and the raw
    // attack they sent (before cancelling, without surge)
    int lastClearGarbageRows;
    int garbageClears;
    int garbageClearAttack;
    FuseState fuse;         // W-360
    FinaleState finale;     // W-361
    CheatState cheats;      // W-322
    BotSeriesState botSeries;  // W-370: vs bot best-of-3/5/7
    bool forfeited;         // W-370: this game ended in a hold-R forfeit (reset with the game)
    ChatState *chat;        // W-321: lobby + match chat log and input (net/chat.c)
} GameState;
GameState *createGameState();
void rebuildBoardLayouts(GameState *gameState);
void freeGameState(GameState *gameState);
#endif
