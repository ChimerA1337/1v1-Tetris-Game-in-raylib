#ifndef TEST_H
#define TEST_H
#include <stdio.h>
#include "model/gameState.h"
extern int tests_run;
extern int tests_failed;
GameState *makeTestGame(void);
void freeTestGame(GameState *gs);
unsigned long long testReplayScriptedSession(GameState *gs, unsigned seed, int frames);
int testReplayCheckFile(const char *path);
#define CHECK(cond) do { \
    tests_run++; \
    if (!(cond)) { \
        tests_failed++; \
        printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
    } \
} while (0)
#define RUN_TEST(fn) do { \
    printf("running %s...\n", #fn); \
    fn(); \
} while (0)
#define TEST_SUMMARY() do { \
    printf("%d checks, %d failed\n", tests_run, tests_failed); \
    return tests_failed == 0 ? 0 : 1; \
} while (0)
#endif
