#!/bin/sh
# Renders every screen to test/host/out/ui.png
set -e
cd "$(dirname "$0")"; mkdir -p out
clang++ -std=c++17 -O1 -g -Wall -Wextra -fsanitize=address,undefined -o out/ui ui.cpp ../../src/ui/gfx.cpp ../../src/ui/scenes.cpp
./out/ui out
sips -s format png --resampleWidth 2122 out/ui.bmp --out out/ui.png >/dev/null
