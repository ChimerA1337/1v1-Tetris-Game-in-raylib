#!/bin/bash
cd "$(dirname "$0")"

gcc tests/*.c \
    src/model/*.c \
    src/view/*.c \
    src/controller/input.c \
    src/net/*.c \
    src/shared/*.c \
    -Iinclude \
    -o run_tests \
    -lraylib -lGL -lm -lpthread -ldl -lrt -lX11 -lenet \
    && ./run_tests
