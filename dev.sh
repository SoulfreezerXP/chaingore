#!/usr/bin/env bash
set -e

./build.sh
./check.sh
./test.sh
./run.sh
