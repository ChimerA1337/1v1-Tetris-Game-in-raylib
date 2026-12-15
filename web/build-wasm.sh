#!/bin/bash
cd "$(dirname "$0")/.."
source ~/emsdk/emsdk_env.sh >/dev/null 2>&1 || { echo "emsdk not found; run emsdk install first"; exit 1; }
RAYLIB_WASM=~/Downloads/raylib/raylib/src
mkdir -p web/out
CFG_URL=$(python3 -c 'import json,sys; print(json.load(open("data/config.json"))["supabaseUrl"])' 2>/dev/null)
CFG_KEY=$(python3 -c 'import json,sys; print(json.load(open("data/config.json"))["supabaseAnonKey"])' 2>/dev/null)
if [ -n "$CFG_KEY" ]; then
    echo "baking publishable anon key into wasm build (public by design)"
fi
emcc src/model/*.c src/view/*.c src/controller/*.c src/net/*.c src/shared/*.c \
    -Iinclude -I"$HOME/Downloads/raylib/raylib/src" -DWEB_BUILD -O2 \
    -DTETORISU_SUPABASE_URL="\"$CFG_URL\"" \
    -DTETORISU_SUPABASE_ANON_KEY="\"$CFG_KEY\"" \
    -o web/out/tetorisu.html \
    --shell-file web/shell.html \
    --preload-file data@data \
    -s USE_GLFW=3 \
    -s MIN_WEBGL_VERSION=2 -s MAX_WEBGL_VERSION=2 \
    -s ALLOW_MEMORY_GROWTH=1 \
    -s ASYNCIFY=0 \
    -s EXPORTED_RUNTIME_METHODS='["ccall","cwrap"]' \
    -s EXPORTED_FUNCTIONS=_main,_webnetPeerEvent \
    -s EXPORT_ES6=0 -s MODULARIZE=0 \
    "$RAYLIB_WASM/libraylib.web.a" \
    -s USE_PTHREADS=0 \
    -lm -ldl
if [ -f "$HOME/pwtest/node_modules/trystero/src/torrent.js" ]; then
  npx --prefix "$HOME/pwtest" esbuild "$HOME/pwtest/node_modules/trystero/src/torrent.js" --bundle --format=iife --global-name=trystero --outfile=web/out/trystero-torrent.min.js >/dev/null 2>&1
fi
echo "built web/out/tetorisu.html (+ .js + .wasm + data/)"
