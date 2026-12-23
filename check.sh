#!/usr/bin/env bash
set -e

source "${EMSDK:-/opt/emsdk}/emsdk_env.sh"
read -r -a flags <<< "$(em++ --cflags)"

status=0
run-clang-tidy-22 -p build "${flags[@]/#/-extra-arg=}" || status=1

# Analyze headers as main files so checks such as misc-include-cleaner run on them.
shopt -s globstar nullglob
headers=("$PWD"/include/**/*.h "$PWD"/src/**/*.h)
if ((${#headers[@]})); then
    clang-tidy-22 -p build "${flags[@]/#/-extra-arg=}" "${headers[@]}" || status=1
fi

exit "$status"
