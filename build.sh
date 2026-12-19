#!/usr/bin/env bash
set -e

source "${EMSDK:-$HOME/emsdk}/emsdk_env.sh"
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE="$EMSDK/upstream/emscripten/cmake/Modules/Platform/Emscripten.cmake"

read -r -a flags <<< "$(em++ --cflags)"
run-clang-tidy-22 -p build "${flags[@]/#/-extra-arg=}"

cmake --build build --parallel
