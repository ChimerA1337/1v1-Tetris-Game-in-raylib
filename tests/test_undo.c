// W-350: Jiawei's Undo: 10 charges a round, a history up to 10 deep.
#include "test.h"
#include "model/gameState.h"
#include "model/tetorisuLogic.h"
#include "model/abilities.h"
#include "model/minos.h"
#include "model/surge.h"
#include "model/lineSends.h"
#include "model/randomizer.h"
#include "model/cheats.h"
#include "view/block.h"
#include "view/hold.h"
#include "view/theme.h"
#include "view/stats.h"
#include "view/menu.h"
#include "shared/audio.h"
#include "shared/characters.h"
#include "shared/definitions.h"
#include "shared/settings.h"
#include <string.h>
typedef struct BoardShot {
    bool occ[UNDO_MAX_CELLS];
    Color col[UNDO_MAX_CELLS];
    int pieceType, holdType, combo, pieces, pending, b2b, next[5];
    bool holdHas;
} BoardShot;
static void shoot(GameState *gs, BoardShot *s) {
    Board *b = gs->boards->leftBoard;
    memset(s, 0, sizeof(*s));
    for (int y = 0; y < b->yBlocks; y++)
        for (int x = 0; x < b->xBlocks; x++) {
            s->occ[y * b->xBlocks + x] = getBlock(b, x, y)->occupied;
            s->col[y * b->xBlocks + x] = getBlock(b, x, y)->color;
        }
    s->pieceType = gs->mino != NULL ? (int)gs->mino->minoType : -1;
    s->holdHas = gs->hold->hasMino;
    s->holdType = s->holdHas ? (int)gs->hold->minoType : -1;
    s->combo = gs->combo;
    s->pieces = gs->piecesPlaced;
    s->pending = gs->linesToRecieve;
    s->b2b = gs->b2b;
    for (int i = 0; i < 5; i++) s->next[i] = peekBag(gs->bags, i);
}
static bool sameShot(const BoardShot *a, const BoardShot *b) {
    for (int i = 0; i < UNDO_MAX_CELLS; i++) {
        if (a->occ[i] != b->occ[i]) return false;
        if (a->occ[i] && memcmp(&a->col[i], &b->col[i], sizeof(Color)) != 0) return false;
    }
    if (a->pieceType != b->pieceType || a->holdHas != b->holdHas || a->holdType != b->holdType) return false;
    if (a->combo != b->combo || a->pieces != b->pieces || a->pending != b->pending || a->b2b != b->b2b) return false;
    return memcmp(a->next, b->next, sizeof(a->next)) == 0;
}
// A Jiawei game with a fixed bag and no opening pieces.
static GameState *jiaweiGame(unsigned seed) {
    GameState *gs = makeTestGame();
    gs->characterId = CHARACTER_JIAWEI;
    resetGameSeeded(gs, seed);
    gs->theoryFxActive = false;
    gs->theoryFxCount = 0;
    gs->theoryStallTimer = 0;
    return gs;
}
// Fills the bottom `rows` rows, except where the current piece will land,
// so its hard drop clears them (plain piece colour: no garbage penalty).
static void fillUnderPiece(GameState *gs, int rows) {
    Board *b = gs->boards->leftBoard;
    copyMinoPosition(gs->mino, gs->ghostMino);
    softDropGhost(gs);
    Block *g[4] = { gs->ghostMino->anchor, gs->ghostMino->block1, gs->ghostMino->block2, gs->ghostMino->block3 };
    for (int y = b->yBlocks - rows; y < b->yBlocks; y++)
        for (int x = 0; x < b->xBlocks; x++) {
            bool piece = false;
            for (int c = 0; c < 4; c++) if (g[c]->x == x && g[c]->y == y) piece = true;
            if (piece) continue;
            getBlock(b, x, y)->occupied = true;
            getBlock(b, x, y)->color = THEME_PIECE_T;
        }
}
static void forcePiece(GameState *gs, Mino *m) {
    freeMino(gs->mino);
    gs->mino = m;
    gs->mino->color = getMinoColor(gs->mino->minoType);
    spawnGhostMino(gs);
}
void test_undo_charges_used_and_refilled_on_reset(void) {
    GameState *gs = jiaweiGame(11);
    CHECK(undoCharges(gs) == UNDO_CHARGES && undoDepth(gs) == 0);
    for (int i = 0; i < UNDO_CHARGES; i++) {
        spawnMino(gs);
        CHECK(undoDepth(gs) == 1);
        CHECK(tryUndo(gs));
        CHECK(undoCharges(gs) == UNDO_CHARGES - 1 - i);
    }
    // out of charges: the press whiffs and the step stays
    spawnMino(gs);
    int whiffs = sfxRequestCount(SFX_WHIFF);
    CHECK(!tryUndo(gs));
    CHECK(sfxRequestCount(SFX_WHIFF) == whiffs + 1);
    CHECK(undoCharges(gs) == 0 && undoDepth(gs) == 1);
    CHECK(gs->piecesPlaced == 1);
    // /cd reset refills them
    char reply[160];
    CheatCmd cmd;
    char err[96];
    CHECK(cheatParse("/cd reset", &cmd, err, sizeof(err)));
    CHECK(cheatApply(gs, &cmd, reply, sizeof(reply)) == CHEAT_OK);
    CHECK(undoCharges(gs) == UNDO_CHARGES);
    CHECK(tryUndo(gs) && undoCharges(gs) == UNDO_CHARGES - 1);
    // a new round or game refills them and empties the history
    spawnMino(gs);
    resetGameSeeded(gs, 12);
    CHECK(undoCharges(gs) == UNDO_CHARGES && undoDepth(gs) == 0);
    freeTestGame(gs);
}
void test_undo_steps_back_through_exact_earlier_boards(void) {
    GameState *gs = jiaweiGame(7);
    BoardShot shots[UNDO_HISTORY_MAX + 1];
    // six locks: moves, a hold, and a clear that builds the combo
    for (int i = 0; i < 6; i++) {
        if (i == 2) hold(gs);
        if (i == 4) fillUnderPiece(gs, 1);
        for (int m = 0; m < (i % 3); m++) moveLeft(gs);
        if (i == 1) for (int m = 0; m < 3; m++) moveRight(gs);
        shoot(gs, &shots[i]);
        spawnMino(gs);
        CHECK(undoDepth(gs) == i + 1);
    }
    CHECK(gs->linesCleared == 1 && gs->combo == 0);
    BoardShot now;
    for (int i = 5; i >= 0; i--) {
        CHECK(tryUndo(gs));
        shoot(gs, &now);
        CHECK(sameShot(&now, &shots[i]));
    }
    CHECK(gs->piecesPlaced == 0 && gs->linesCleared == 0);
    CHECK(undoDepth(gs) == 0 && undoCharges(gs) == UNDO_CHARGES - 6);
    // the same pieces come back in the same order
    spawnMino(gs);
    CHECK(gs->lastPlacedType == shots[0].pieceType);
    freeTestGame(gs);
}
void test_undo_history_is_bounded(void) {
    GameState *gs = jiaweiGame(3);
    BoardShot oldest;
    for (int i = 0; i < UNDO_HISTORY_MAX + 2; i++) {
        // spread the pieces over the well so nothing tops out
        if (i % 2) for (int m = 0; m < 1 + i % 5; m++) moveLeft(gs);
        else for (int m = 0; m < i % 5; m++) moveRight(gs);
        if (i == 2) shoot(gs, &oldest);   // the oldest step still kept
        spawnMino(gs);
        CHECK(!gs->dead);
    }
    CHECK(undoDepth(gs) == UNDO_HISTORY_MAX);
    for (int i = 0; i < UNDO_HISTORY_MAX; i++) CHECK(tryUndo(gs));
    BoardShot now;
    shoot(gs, &now);
    CHECK(sameShot(&now, &oldest));
    CHECK(undoCharges(gs) == 0 && !tryUndo(gs));
    freeTestGame(gs);
}
void test_undo_with_nothing_to_undo_uses_no_charge(void) {
    GameState *gs = jiaweiGame(5);
    int whiffs = sfxRequestCount(SFX_WHIFF);
    CHECK(!tryUndo(gs));
    CHECK(sfxRequestCount(SFX_WHIFF) == whiffs + 1);
    CHECK(undoCharges(gs) == UNDO_CHARGES);
    spawnMino(gs);
    CHECK(tryUndo(gs));
    CHECK(!tryUndo(gs));   // only one step was there
    CHECK(undoCharges(gs) == UNDO_CHARGES - 1);
    freeTestGame(gs);
}
// W-317 + W-350: the opening crash pieces are never undo targets.
void test_forget_the_theory_pieces_cannot_be_undone(void) {
    GameState *gs = makeTestGame();
    gs->characterId = CHARACTER_JIAWEI;
    resetGame(gs);
    tickCharacterAbilities(gs, THEORY_FX_DURATION + 0.01f);
    Board *b = gs->boards->leftBoard;
    int cells = 0;
    for (int y = 0; y < b->yBlocks; y++)
        for (int x = 0; x < b->xBlocks; x++) cells += getBlock(b, x, y)->occupied;
    CHECK(cells == FORGET_THEORY_PIECES * 4);
    CHECK(undoDepth(gs) == 0);
    CHECK(!tryUndo(gs));
    CHECK(undoCharges(gs) == UNDO_CHARGES);
    // a piece of his own on top is undoable, and stops at the crash pieces
    gs->theoryStallTimer = 0;
    spawnMino(gs);
    CHECK(tryUndo(gs));
    CHECK(!tryUndo(gs));
    int after = 0;
    for (int y = 0; y < b->yBlocks; y++)
        for (int x = 0; x < b->xBlocks; x++) after += getBlock(b, x, y)->occupied;
    CHECK(after == cells);
    CHECK(undoCharges(gs) == UNDO_CHARGES - 1);
    freeTestGame(gs);
}
// A clear that only cancelled garbage is undone with the garbage put back; a
// clear that sent lines, landed garbage and a Zen bank cannot be undone.
void test_undo_garbage_and_zen_rules(void) {
    int dbl = attackLines(2, SPIN_NONE, false, 1, 1.0);
    CHECK(dbl >= 1);
    // cancel only: undoable, the queue comes back as it was
    GameState *gs = jiaweiGame(9);
    spawnMino(gs);
    garbageAdd(gs, dbl + 2);
    forcePiece(gs, spawnO(gs->boards->leftBoard));
    fillUnderPiece(gs, 2);
    BoardShot before;
    shoot(gs, &before);
    float charge = gs->abilityCharge;
    int sent = gs->linesSent;
    spawnMino(gs);
    CHECK(gs->linesCleared == 2 && gs->linesSent == sent);
    CHECK(gs->linesToRecieve == 2 && gs->abilityCharge > charge);
    CHECK(undoDepth(gs) == 2);
    garbageAdd(gs, 3);   // more arrives after the lock: it stays queued
    CHECK(tryUndo(gs));
    CHECK(gs->linesToRecieve == dbl + 2 + 3);
    CHECK(gs->abilityCharge == charge);
    gs->linesToRecieve -= 3;
    garbageSyncPackets(gs);
    BoardShot now;
    shoot(gs, &now);
    CHECK(sameShot(&now, &before));
    int sum = 0;
    for (int i = 0; i < gs->garbagePacketCount; i++) sum += gs->garbagePacket[i];
    CHECK(sum == gs->linesToRecieve);
    // landed garbage is a barrier
    CHECK(undoDepth(gs) == 1);
    recieveLines(gs);
    CHECK(undoDepth(gs) == 0 && !tryUndo(gs));
    freeTestGame(gs);
    // a clear that sent lines is a barrier
    gs = jiaweiGame(10);
    spawnMino(gs);
    forcePiece(gs, spawnO(gs->boards->leftBoard));
    fillUnderPiece(gs, 2);
    spawnMino(gs);
    CHECK(gs->linesSent == dbl);
    CHECK(undoDepth(gs) == 0 && !tryUndo(gs));
    CHECK(undoCharges(gs) == UNDO_CHARGES);
    // a lock in Zen that banks nothing is undoable, one that banks is a barrier
    gs->abilityCharge = ZEN_COST;
    CHECK(tryZen(gs));
    spawnMino(gs);
    CHECK(undoDepth(gs) == 1);
    forcePiece(gs, spawnO(gs->boards->leftBoard));
    fillUnderPiece(gs, 1);
    spawnMino(gs);
    CHECK(gs->zoneLines == 1);
    CHECK(undoDepth(gs) == 0 && !tryUndo(gs));
    spawnMino(gs);
    CHECK(undoDepth(gs) == 1);
    detonateZone(gs);   // the release attacks and moves the stack
    CHECK(undoDepth(gs) == 0);
    freeTestGame(gs);
}
// W-350: the count and its pips sit inside the A box, clear of the key
// letter and the icon, at every resolution and block size.
void test_undo_counter_sits_in_the_a_box(void) {
    Settings *s = createSettingsStruct();
    int bad = 0;
    for (int r = 0; r < RESOLUTION_COUNT; r++)
        for (int pass = 0; pass < 2; pass++) {
            setDefaultSettings(s);
            applyResolution(s, r);
            if (pass == 1) s->BlockSize = 14;
            float boardW = s->GridWidth * s->BlockSize, boardH = s->GridHeight * s->BlockSize;
            float box = 52, gap = 12, barW = 3 * box + 2 * gap;
            Rectangle a = { s->StartX + boardW / 2 - barW / 2, s->StartY + boardH + 10, box, box };
            Rectangle icon = abilityIconBounds(a);
            Rectangle key = { a.x + 8, a.y + 7, 10, 12 };
            for (int charges = 0; charges <= UNDO_CHARGES; charges++) {
                Rectangle label, pips[UNDO_CHARGES];
                undoCounterLayout(a, charges, &label, pips);
                bool ok = label.width > 0 && label.height > 0 &&
                          label.x >= a.x + 2 && label.x + label.width <= a.x + a.width - 2 &&
                          label.y >= a.y + 2 && !CheckCollisionRecs(label, icon) && !CheckCollisionRecs(label, key);
                for (int i = 0; i < UNDO_CHARGES; i++) {
                    ok = ok && pips[i].x >= a.x + 2 && pips[i].x + pips[i].width <= a.x + a.width - 2 &&
                         pips[i].y + pips[i].height <= a.y + a.height - 2 && !CheckCollisionRecs(pips[i], icon);
                    if (i > 0) ok = ok && pips[i].x >= pips[i - 1].x + pips[i - 1].width;
                }
                if (!ok) {
                    bad++;
                    printf("undo counter misplaced at %dx%d bs%d (%d charges)\n", s->ScreenWidth, s->ScreenHeight,
                           s->BlockSize, charges);
                }
            }
        }
    CHECK(bad == 0);
    freeSettings(s);
}
