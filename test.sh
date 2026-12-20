#!/usr/bin/env bash
set -e

source "${EMSDK:-/opt/emsdk}/emsdk_env.sh"
node build/asset_tests.js
node build/movement_tests.js
