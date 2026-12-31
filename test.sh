#!/usr/bin/env bash
set -e

source "${EMSDK:-/opt/emsdk}/emsdk_env.sh"
cmake --build build --parallel --target game_ext_tests gameplay_tests
node build/game_ext_tests.js
node build/gameplay_tests.js
