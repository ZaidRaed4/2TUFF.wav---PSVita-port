#!/usr/bin/env bash
set -euo pipefail

cd "$(dirname "$0")"
target="${1:-vita}"

case "$target" in
  vita)
    export VITASDK="${VITASDK:-$HOME/vitasdk}"
    export PATH="$VITASDK/bin:$PATH"
    cmake -S . -B build/vita -G Ninja \
      -DCMAKE_TOOLCHAIN_FILE="$VITASDK/share/vita.toolchain.cmake" \
      -DCMAKE_BUILD_TYPE=Release
    cmake --build build/vita
    mkdir -p dist
    cp build/vita/vita/2tuff-wav.vpk dist/2tuff-wav.vpk
    ls -l dist/2tuff-wav.vpk
    ;;
  headless)
    cmake -S . -B build/headless -G Ninja -DCMAKE_BUILD_TYPE=Debug
    cmake --build build/headless
    ;;
  *)
    echo "usage: ./build.sh [vita|headless]" >&2
    exit 2
    ;;
esac
