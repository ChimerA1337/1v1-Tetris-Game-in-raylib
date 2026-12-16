#ifndef MODEL_REPLAY_H
#define MODEL_REPLAY_H
#include <stdbool.h>
#include <stddef.h>
#include "model/gameState.h"
#define REPLAY_RING_CAP 4096
void replayReset(GameState *gs, unsigned seed);
void replaySeedBags(GameState *gs, unsigned seed);
void replayRecord(GameState *gs, long frame, int input);
int replayEventCount(const GameState *gs);
bool replayEventAt(const GameState *gs, long index, long *frame, int *input);
unsigned long long replayStateHash(const GameState *gs);
bool replaySave(const GameState *gs, const char *path);
bool replayLoad(GameState *gs, const char *path);
int replayDump(const GameState *gs, char *out, size_t cap);
#endif
