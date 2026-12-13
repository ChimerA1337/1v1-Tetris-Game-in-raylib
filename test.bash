#!/bin/bash
cd "$(dirname "$0")"

LIBS="-lraylib -lGL -lm -lpthread -ldl -lrt -lX11 -lenet"
SRC="tests/*.c src/model/*.c src/view/*.c src/controller/input.c src/net/*.c src/shared/*.c"

gcc $SRC -Iinclude -o run_tests $LIBS && ./run_tests || exit 1

# Sanitizer pass: ASan catches memory errors, LSan fails the run on any leak.
gcc $SRC -Iinclude -o run_tests_asan -fsanitize=address $LIBS && ./run_tests_asan || exit 1
echo "sanitizer pass clean (no leaks, no memory errors)"
