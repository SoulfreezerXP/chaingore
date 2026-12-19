#!/usr/bin/env bash
set -e

cd "$(dirname "$0")"

if [ -z "${EMSDK:-}" ]; then
    source "$HOME/emsdk/emsdk_env.sh"
fi

cmake -S . -B build -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_TOOLCHAIN_FILE="$EMSDK/upstream/emscripten/cmake/Modules/Platform/Emscripten.cmake"
cmake --build build --parallel
