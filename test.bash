#!/bin/bash
cd "$(dirname "$0")"

LIBS="-lraylib -lGL -lm -lpthread -ldl -lrt -lX11 -lenet"
SRC="tests/*.c src/model/*.c src/view/*.c src/controller/input.c src/controller/autopilot.c src/controller/selfplay.c src/net/*.c src/shared/*.c"

# Regression guard: the test suite must never modify the tracked roster file
# (a past bug left data/characters.txt empty after a cross-device rename failed).
check_roster_untouched() {
    if [ -d .git ] && ! git diff --quiet -- data/characters.txt; then
        echo "FAIL: data/characters.txt was modified by the test run"
        exit 1
    fi
}

gcc $SRC -Iinclude -o run_tests $LIBS && ./run_tests || exit 1
check_roster_untouched

gcc $SRC -Iinclude -o run_tests_asan -fsanitize=address $LIBS && ./run_tests_asan || exit 1
check_roster_untouched
if [ -f web/out/tetorisu.data ]; then
    if grep -a -q sb_secret_ web/out/tetorisu.data web/out/tetorisu.js web/out/tetorisu.wasm 2>/dev/null; then
        echo "FAIL: sb_secret_ found in built wasm bundle"
        exit 1
    fi
    PUB=$(grep -a -o sb_publishable_ web/out/tetorisu.data 2>/dev/null | wc -l)
    if [ "$PUB" -lt 1 ]; then
        echo "FAIL: no sb_publishable_ anon key baked in web/out/tetorisu.data"
        exit 1
    fi
fi
echo "sanitizer pass clean (no leaks, no memory errors)"
