#!/bin/bash
# Builds the headless CMA-ES weight tuner (tools/tune63.c) next to itself and
# passes any arguments straight to it, e.g.
#   tools/tune63.sh --gens 40 --jobs 12          train (writes tools/out/)
#   tools/tune63.sh --gens 40 --resume           continue a stopped run
#   tools/tune63.sh compare stacker data/weights/sixthree.txt tools/out/tune63_best.txt
# See tools/TUNE63.md.
cd "$(dirname "$0")/.."
LIBS="-lraylib -lGL -lm -lpthread -ldl -lrt -lX11 -lenet"
SRC="tools/tune63.c src/model/*.c src/view/*.c src/controller/input.c src/controller/autopilot.c src/net/*.c src/shared/*.c"
gcc $SRC -Iinclude -O2 -o tools/tune63 $LIBS || exit 1
[ $# -gt 0 ] && exec tools/tune63 "$@"
exit 0
