#!/usr/bin/env bash
set -e

source "${EMSDK:-/opt/emsdk}/emsdk_env.sh"
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE="$EMSDK/upstream/emscripten/cmake/Modules/Platform/Emscripten.cmake"
cmake --build build --parallel
