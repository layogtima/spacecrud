#!/bin/sh
# Films every screen: GIFs and PNG stills in site/img. Uses the same firmware code as the watch.
set -e
cd "$(dirname "$0")"; mkdir -p out ../../site/img
c++ -std=c++17 -O2 -Wno-unused -o out/demo demo.cpp ../../src/engine/*.cpp ../../src/ui/gfx.cpp ../../src/ui/scenes.cpp ../../src/ui/control.cpp ../../src/ui/view.cpp
./out/demo ../../site/img
cd ../../site/img
for f in *.ppm; do ffmpeg -loglevel error -y -i "$f" "${f%.ppm}.png" </dev/null && rm "$f"; done
