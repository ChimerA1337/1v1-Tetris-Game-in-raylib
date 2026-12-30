#!/bin/bash
cd "$(dirname "$0")/.."
source ~/emsdk/emsdk_env.sh >/dev/null 2>&1 || { echo "emsdk not found; run emsdk install first"; exit 1; }
RAYLIB_WASM=~/Downloads/raylib/raylib/src
OUT_DIR="web/out"
OPT_FLAGS="-O2"
if [ "${DEBUG:-0}" = "1" ]; then
    OUT_DIR="web/out-debug"
    OPT_FLAGS="-O1 -g -s ASSERTIONS=2 -s SAFE_HEAP=1 -s STACK_OVERFLOW_CHECK=2 -s ABORT_ON_WASM_EXCEPTIONS=0"
    echo "DEBUG=1: debug wasm build -> $OUT_DIR (assertions=2, safe heap, stack-overflow check, source maps; release web/out untouched)"
fi
mkdir -p "$OUT_DIR" data
CFG_FILE="data/config.json"
if [ ! -f "$CFG_FILE" ]; then
    GIT_COMMON=$(git rev-parse --git-common-dir 2>/dev/null)
    if [ -n "$GIT_COMMON" ]; then
        case "$GIT_COMMON" in /*) ;; *) GIT_COMMON="$PWD/$GIT_COMMON" ;; esac
        MAIN_DIR=$(dirname "$GIT_COMMON")
        if [ -f "$MAIN_DIR/data/config.json" ]; then
            cp "$MAIN_DIR/data/config.json" "$CFG_FILE"
            echo "no local data/config.json; using main checkout $MAIN_DIR/data/config.json"
        fi
    fi
fi
CFG_URL=$(python3 -c 'import json; print(json.load(open("data/config.json"))["supabaseUrl"])' 2>/dev/null)
CFG_KEY=$(python3 -c 'import json; print(json.load(open("data/config.json"))["supabaseAnonKey"])' 2>/dev/null)
python3 - "$CFG_URL" "$CFG_KEY" <<'PYEOF'
import sys, json, base64
url, key = sys.argv[1], sys.argv[2]
if not url:
    print("ERROR: data/config.json missing or has no supabaseUrl - refusing to build deployable wasm")
    sys.exit(1)
if not key or key == "PENDING_REAL_ANON_JWT":
    print("ERROR: supabaseAnonKey missing/empty/PENDING - refusing to build (anon key not baked)")
    sys.exit(1)
ok = key.startswith("sb_publishable_")
if not ok and key.count(".") == 2:
    try:
        payload = key.split(".")[1]
        payload += "=" * (-len(payload) % 4)
        role = json.loads(base64.urlsafe_b64decode(payload)).get("role", "")
        ok = role in ("anon", "publishable")
    except Exception:
        ok = False
if not ok:
    print("ERROR: supabaseAnonKey is not an anon/publishable key (refusing to bake a service_role key)")
    sys.exit(1)
print("baking anon key prefix: " + key[:12] + "...")
PYEOF
[ $? -ne 0 ] && exit 1
emcc src/model/*.c src/view/*.c src/controller/*.c src/net/*.c src/shared/*.c \
    -Iinclude -I"$HOME/Downloads/raylib/raylib/src" -DWEB_BUILD $OPT_FLAGS \
    -DTETORISU_SUPABASE_URL="\"$CFG_URL\"" \
    -DTETORISU_SUPABASE_ANON_KEY="\"$CFG_KEY\"" \
    -o "$OUT_DIR/tetorisu.html" \
    --shell-file web/shell.html \
    --preload-file data@data \
    -s USE_GLFW=3 \
    -s MIN_WEBGL_VERSION=2 -s MAX_WEBGL_VERSION=2 \
    -s ALLOW_MEMORY_GROWTH=1 \
    -s ASYNCIFY=0 \
    -s EXPORTED_RUNTIME_METHODS='["ccall","cwrap"]' \
    -s EXPORTED_FUNCTIONS=_main,_webnetPeerEvent,_debugWebError,_debugCrashDumpString,_tetorisuTestState,_tetorisuTestTopOut,_tetorisuTestFx,_tetorisuTestFxFreeze,_tetorisuTestZen,_tetorisuTestSurge,_tetorisuTestUndo,_tetorisuTestRoundEnd \
    -s EXPORT_ES6=0 -s MODULARIZE=0 \
    "$RAYLIB_WASM/libraylib.web.a" \
    -s USE_PTHREADS=0 \
    -lm -ldl || { echo "ERROR: emcc failed - web/out was not updated"; exit 1; }
if [ -f "$HOME/pwtest/node_modules/trystero/src/torrent.js" ]; then
  npx --prefix "$HOME/pwtest" esbuild "$HOME/pwtest/node_modules/trystero/src/torrent.js" --bundle --format=iife --global-name=trystero --outfile="$OUT_DIR/trystero-torrent.min.js" >/dev/null 2>&1
fi
for f in "$OUT_DIR/tetorisu.data" "$OUT_DIR/tetorisu.js" "$OUT_DIR/tetorisu.wasm"; do
    if [ -f "$f" ] && grep -a -q sb_secret_ "$f"; then
        echo "ERROR: sb_secret_ found in $f - aborting"
        exit 1
    fi
done
PUB_DATA=$(grep -a -o sb_publishable_ "$OUT_DIR/tetorisu.data" 2>/dev/null | wc -l)
PUB_WASM=$(grep -a -o sb_publishable_ "$OUT_DIR/tetorisu.wasm" 2>/dev/null | wc -l)
if [ "$PUB_DATA" -ne 1 ] || [ "$PUB_WASM" -lt 1 ]; then
    echo "ERROR: expected exactly 1 sb_publishable_ in tetorisu.data and >=1 in tetorisu.wasm (got data=$PUB_DATA wasm=$PUB_WASM)"
    exit 1
fi
echo "bundle check: sb_secret_ count = 0; sb_publishable_ data=$PUB_DATA wasm=$PUB_WASM"
echo "built $OUT_DIR/tetorisu.html (+ .js + .wasm + data/)"
