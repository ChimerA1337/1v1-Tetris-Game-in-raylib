#!/bin/bash
# Quick Linux build: needs raylib + enet installed system-wide.
# For a guided setup (installs deps if missing), use tools/setup.sh instead.

gcc src/model/*.c \
    src/view/*.c \
    src/controller/*.c \
    src/net/*.c \
    src/shared/*.c \
    -Iinclude -O3 \
    -o tetorisu-linux \
    -lraylib -lGL -lm -lpthread -ldl -lrt -lX11 -lenet
