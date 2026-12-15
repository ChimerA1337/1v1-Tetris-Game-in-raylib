#!/bin/bash
cd "$(dirname "$0")"

LIBS="-lraylib -lGL -lm -lpthread -ldl -lrt -lX11 -lenet"
SRC="tests/*.c src/model/*.c src/view/*.c src/controller/input.c src/net/*.c src/shared/*.c"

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

# Sanitizer pass: ASan catches memory errors, LSan fails the run on any leak.
gcc $SRC -Iinclude -o run_tests_asan -fsanitize=address $LIBS && ./run_tests_asan || exit 1
check_roster_untouched
echo "sanitizer pass clean (no leaks, no memory errors)"
