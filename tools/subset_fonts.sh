#!/bin/bash
# Rebuilds data/fonts/*.ttf from the full OFL fonts in google/fonts.
# Usage: bash tools/subset_fonts.sh <dir with DelaGothicOne-Regular.ttf, ZenMaruGothic-Medium.ttf, ZenMaruGothic-Bold.ttf>
# Needs fonttools (pip install fonttools). Keep the codepoint list in sync with
# CODEPOINT_RANGES in src/view/fonts.c.
set -e
SRC="${1:?source font dir}"
OUT="$(dirname "$0")/../data/fonts"
UNICODES="U+0020-007E,U+00A0-00FF,U+2013,U+2014,U+2018-201D,U+2022,U+2026,U+2190-2193,U+2605,U+9759,U+5146"
mkdir -p "$OUT"
for f in DelaGothicOne-Regular ZenMaruGothic-Medium ZenMaruGothic-Bold; do
    pyftsubset "$SRC/$f.ttf" --unicodes="$UNICODES" --layout-features='' --no-hinting \
        --desubroutinize --output-file="$OUT/$f.ttf"
done
ls -l "$OUT"
