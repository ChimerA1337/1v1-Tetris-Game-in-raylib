#!/bin/bash
# Builds the headless bot-vs-bot harness (tools/botduel.c) next to itself and
# passes any arguments straight to it, e.g. tools/botduel.sh roundrobin 3 100 12
cd "$(dirname "$0")/.."
LIBS="-lraylib -lGL -lm -lpthread -ldl -lrt -lX11 -lenet"
SRC="tools/botduel.c src/model/*.c src/view/*.c src/controller/input.c src/controller/autopilot.c src/net/*.c src/shared/*.c"
gcc $SRC -Iinclude -O2 -o tools/botduel $LIBS || exit 1
[ $# -gt 0 ] && exec tools/botduel "$@"
