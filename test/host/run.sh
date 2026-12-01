#!/bin/sh
# Builds the engine for the Mac, renders WAVs and runs checks.
set -e
cd "$(dirname "$0")"
mkdir -p out
clang++ -std=c++17 -O2 -Wall -Wextra -fsanitize=address,undefined -o out/host main.cpp ../../src/engine/*.cpp ../../src/ui/control.cpp ../../src/ui/view.cpp
./out/host out
