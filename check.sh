#!/usr/bin/env bash
set -e

source "${EMSDK:-/opt/emsdk}/emsdk_env.sh"
read -r -a flags <<< "$(em++ --cflags)"
run-clang-tidy-22 -p build "${flags[@]/#/-extra-arg=}"
