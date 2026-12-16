#include "test.h"
#include <stdlib.h>
#include <string.h>
#include "model/gameState.h"
#include "model/tetorisuLogic.h"
#include "model/minos.h"
#include "model/replay.h"
#include "controller/input.h"
#include "shared/debug.h"
#include "shared/definitions.h"
#include "net/network.h"

unsigned long long testReplayScriptedSession(GameState *gs, unsigned seed, int frames) {
    resetGame(gs);
    replaySeedBags(gs, seed);
    replayReset(gs, seed);
    for (int f = 0; f < frames; f++) {
        gs->frameIndex = f;
        switch (f % 7) {
            case 0: applyInputAction(gs, INPUT_MOVE_LEFT); break;
            case 1: applyInputAction(gs, INPUT_MOVE_RIGHT); break;
            case 2: applyInputAction(gs, INPUT_ROTATE_RIGHT); break;
            case 3: applyInputAction(gs, INPUT_SOFT_DROP); break;
            case 4: applyInputAction(gs, INPUT_ROTATE_LEFT); break;
            case 5: applyInputAction(gs, INPUT_HARD_DROP); break;
            default: applyInputAction(gs, INPUT_SOFT_DROP); break;
        }
        processInputsFixed(gs, FIXED_DT);
    }
    return replayStateHash(gs);
}

int testReplayCheckFile(const char *path) {
    GameState *a = makeTestGame();
    GameState *b = makeTestGame();
    resetGame(a);
    resetGame(b);
    if (!replayLoad(a, path) || !replayLoad(b, path)) {
        printf("FAIL: cannot load replay file %s\n", path);
        freeTestGame(a);
        freeTestGame(b);
        return 1;
    }
    unsigned seed = a->rngSeed;
    unsigned long long hashes[2];
    GameState *games[2] = { a, b };
    for (int g = 0; g < 2; g++) {
        GameState *gs = games[g];
        long total = replayEventCount(gs);
        for (long i = 0; i < total; i++) {
            long frame;
            int input;
            replayEventAt(gs, i, &frame, &input);
            gs->frameIndex = frame;
            applyInputAction(gs, (InputAction)input);
            processInputsFixed(gs, FIXED_DT);
        }
        hashes[g] = replayStateHash(gs);
    }
    GameState *c = makeTestGame();
    unsigned long long hScripted = testReplayScriptedSession(c, seed, 240);
    freeTestGame(c);
    int failed = 0;
    if (hashes[0] != hashes[1]) {
        printf("FAIL: replay of %s not deterministic (%llu != %llu)\n", path, hashes[0], hashes[1]);
        failed = 1;
    }
    if (hashes[0] != hScripted) {
        printf("FAIL: replay hash %llu != scripted session hash %llu\n", hashes[0], hScripted);
        failed = 1;
    }
    printf("replay-check %s: seed=%u events=%d hash=%llu %s\n", path, seed, replayEventCount(a),
           hashes[0], failed ? "FAILED" : "OK (two runs identical, matches scripted session)");
    freeTestGame(a);
    freeTestGame(b);
    return failed;
}

void test_replay_ring_records_and_wraps(void) {
    GameState *gs = makeTestGame();
    replayReset(gs, 123);
    for (long i = 0; i < REPLAY_RING_CAP + 10; i++)
        replayRecord(gs, i, (int)(i % 13));
    CHECK(replayEventCount(gs) == REPLAY_RING_CAP + 10);
    long frame;
    int input;
    CHECK(!replayEventAt(gs, 9, &frame, &input));
    CHECK(replayEventAt(gs, 10, &frame, &input));
    CHECK(frame == 10 && input == 10 % 13);
    CHECK(replayEventAt(gs, REPLAY_RING_CAP + 9, &frame, &input));
    CHECK(frame == REPLAY_RING_CAP + 9 && input == (REPLAY_RING_CAP + 9) % 13);
    CHECK(!replayEventAt(gs, REPLAY_RING_CAP + 10, &frame, &input));
    CHECK(!replayEventAt(gs, -1, &frame, &input));
    freeTestGame(gs);
}

void test_replay_save_load_roundtrip(void) {
    GameState *a = makeTestGame();
    replayReset(a, 777);
    for (long i = 0; i < 100; i++)
        replayRecord(a, i * 3, (int)(i % 13));
    CHECK(replaySave(a, "/tmp/tetorisu_replay_test.txt"));
    GameState *b = makeTestGame();
    CHECK(replayLoad(b, "/tmp/tetorisu_replay_test.txt"));
    CHECK(b->rngSeed == 777);
    CHECK(replayEventCount(b) == 100);
    for (long i = 0; i < 100; i++) {
        long f1, f2;
        int in1, in2;
        CHECK(replayEventAt(a, i, &f1, &in1));
        CHECK(replayEventAt(b, i, &f2, &in2));
        CHECK(f1 == f2 && in1 == in2);
    }
    CHECK(!replayLoad(b, "/tmp/tetorisu_replay_nonexistent.txt"));
    freeTestGame(a);
    freeTestGame(b);
}

void test_replay_determinism_same_seed_same_hash(void) {
    GameState *a = makeTestGame();
    GameState *b = makeTestGame();
    unsigned long long ha = testReplayScriptedSession(a, 424242u, 120);
    unsigned long long hb = testReplayScriptedSession(b, 424242u, 120);
    CHECK(ha == hb);
    CHECK(replayEventCount(a) == replayEventCount(b));
    CHECK(replayEventCount(a) > 0);
    unsigned long long hc = testReplayScriptedSession(b, 999u, 120);
    CHECK(hc != ha);
    freeTestGame(a);
    freeTestGame(b);
}

void test_replay_input_recorded_with_frame(void) {
    GameState *gs = makeTestGame();
    resetGame(gs);
    replaySeedBags(gs, 5u);
    replayReset(gs, 5u);
    gs->frameIndex = 42;
    applyInputAction(gs, INPUT_MOVE_LEFT);
    CHECK(replayEventCount(gs) == 1);
    long frame;
    int input;
    CHECK(replayEventAt(gs, 0, &frame, &input));
    CHECK(frame == 42 && input == INPUT_MOVE_LEFT);
    freeTestGame(gs);
}

void test_dbglog_ring_keeps_last_200(void) {
    for (int i = 0; i < 210; i++)
        dbgLog("ringline-%d", i);
    static char buf[200 * 200 + 64];
    int n = dbgLogDump(buf, sizeof(buf));
    CHECK(n > 0 && (size_t)n < sizeof(buf));
    CHECK(strstr(buf, "ringline-10") != NULL);
    CHECK(strstr(buf, "ringline-209") != NULL);
    CHECK(strstr(buf, "ringline-9\n") == NULL);
}

void test_crash_dump_string_contains_replay_and_log(void) {
    GameState *gs = makeTestGame();
    debugBindGameState(gs);
    replayReset(gs, 31337u);
    replayRecord(gs, 7, INPUT_HARD_DROP);
    dbgLog("crashdump-marker");
    const char *dump = debugCrashDumpString();
    CHECK(strstr(dump, "seed=31337") != NULL);
    CHECK(strstr(dump, "f=7 in=") != NULL);
    CHECK(strstr(dump, "crashdump-marker") != NULL);
    debugBindGameState(NULL);
    freeTestGame(gs);
}
