#ifndef ABILITIES_H
#define ABILITIES_H

#include "model/gameState.h"
#include <stdbool.h>

// Per-frame character ability tick (passives, zone timer). Call for the
// player's GameState while a game is running.
void tickCharacterAbilities(GameState *gameState, float dt);

// Ability 1 (A) — Undo: remove the last placed piece from the board and put
// it back as the active mino. Free, but starts UNDO_COOLDOWN. Returns false
// when there is nothing to undo or it is still on cooldown.
bool tryUndo(GameState *gameState);

// Ultimate (D) — Zen zone: if the zone is active, detonate it (reactivation);
// otherwise start it if enough charge (ZEN_COST). Returns true if anything happened.
bool tryZen(GameState *gameState);

// Ability dispatch by slot (0 = A, 1 = S, 2 = D/ultimate), per character.
bool tryAbility(GameState *gameState, int slot);

// Detonate the zen zone: all stored lines are sent at once with fanfare.
void detonateZone(GameState *gameState);

// Passive (S) — Forget the Theory: place FORGET_THEORY_PIECES random minos
// on the player's board and, when present, the opponent's/bot's board.
void applyForgetTheTheory(GameState *gameState);

#endif
