#!/bin/bash
cd "$(dirname "$0")/.."
SCENARIO="$1"
MAXTIME="${2:-60}"
if [ -z "$SCENARIO" ]; then echo "usage: tools/playtest.sh tools/scenarios/<name>.txt [maxtime_sec]"; exit 1; fi
NAME=$(basename "$SCENARIO" .txt)
RUN="runs/${NAME}_$(date +%H%M%S)"
mkdir -p "$RUN/shots"
DISPLAY=:0 TETRISU_SCENARIO="$SCENARIO" TETRISU_SHOTS="$RUN/shots" \
  TETRISU_STATE="$RUN/state.jsonl" TETRISU_MAXTIME="$MAXTIME" \
  timeout $((MAXTIME + 15)) ./tetorisu-linux >"$RUN/stderr.log" 2>&1
echo "run saved to $RUN ($(ls "$RUN/shots" | wc -l) screenshots, $(wc -l <"$RUN/state.jsonl" 2>/dev/null || echo 0) state lines)"
