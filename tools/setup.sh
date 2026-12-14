#!/usr/bin/env bash
# tetorisu setup script for Linux and macOS.
# Installs cmake + raylib + enet if missing (brew on macOS, apt on Debian/Ubuntu,
# vcpkg as fallback), then configures and builds the game.
#
# Usage:  bash tools/setup.sh          (from the repo root)
#         bash tools/setup.sh --vcpkg  (force the vcpkg route on any OS)
set -euo pipefail
cd "$(dirname "$0")/.."

USE_VCPKG=0
[ "${1:-}" = "--vcpkg" ] && USE_VCPKG=1

need() { command -v "$1" >/dev/null 2>&1; }

install_deps() {
    if [ "$USE_VCPKG" = "1" ]; then
        setup_vcpkg
        return
    fi
    if ! need cmake; then
        echo "cmake not found — installing..."
        if [ "$(uname)" = "Darwin" ]; then
            brew install cmake raylib enet
        else
            sudo apt-get update && sudo apt-get install -y cmake build-essential \
                libraylib-dev libenet-dev || {
                echo "apt has no raylib/enet packages on this distro — retry with: bash tools/setup.sh --vcpkg"
                exit 1
            }
        fi
    elif [ "$(uname)" = "Darwin" ]; then
        # cmake exists; make sure raylib + enet do too
        if ! brew list raylib enet >/dev/null 2>&1; then
            brew install raylib enet
        fi
    fi
}

setup_vcpkg() {
    if [ -z "${VCPKG_ROOT:-}" ]; then
        export VCPKG_ROOT="$HOME/vcpkg"
    fi
    if [ ! -x "$VCPKG_ROOT/vcpkg" ]; then
        echo "cloning vcpkg to $VCPKG_ROOT ..."
        git clone https://github.com/microsoft/vcpkg.git "$VCPKG_ROOT"
        "$VCPKG_ROOT/bootstrap-vcpkg.sh"
    fi
    echo "installing raylib + enet via vcpkg (manifest mode, may take a few minutes)..."
    "$VCPKG_ROOT/vcpkg" install --triplet x64-linux 2>/dev/null || "$VCPKG_ROOT/vcpkg" install
}

build() {
    if [ "$USE_VCPKG" = "1" ] || { [ "$(uname)" = "Darwin" ] && [ -n "${VCPKG_ROOT:-}" ] && [ -x "$VCPKG_ROOT/vcpkg" ]; }; then
        cmake --preset "$(uname | tr '[:upper:]' '[:lower:]')-vcpkg"
        cmake --build --preset "$(uname | tr '[:upper:]' '[:lower:]')-vcpkg"
    else
        cmake --preset "$(uname | tr '[:upper:]' '[:lower:]')"
        cmake --build --preset "$(uname | tr '[:upper:]' '[:lower:]')"
    fi
}

if ! need cmake && ! need gcc && ! need clang; then
    echo "no C compiler found — install gcc or clang first"
    exit 1
fi

install_deps
build

echo
echo "Done. Run the game from the repo root (it loads data/ relative to cwd):"
if [ -x build/tetorisu ]; then
    echo "  ./build/tetorisu"
else
    echo "  ./build-vcpkg/tetorisu"
fi
