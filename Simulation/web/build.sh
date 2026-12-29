#!/bin/sh
# Builds the real C++ simulation as WebAssembly for the browser viewer. Needs emscripten on PATH.
set -e
cd "$(dirname "$0")/.."
mkdir -p web/dist
em++ -std=c++20 -O2 -fno-exceptions -fno-rtti -ffp-contract=off -Iinclude src/*.cpp web/bridge.cpp -o web/dist/sim.js \
  -sMODULARIZE=1 -sEXPORT_NAME=HorizonSim -sSINGLE_FILE=1 -sALLOW_MEMORY_GROWTH=1 -sENVIRONMENT=web,node -sSTACK_SIZE=1048576 \
  -sEXPORTED_RUNTIME_METHODS=ccall,cwrap,HEAPU8,HEAPF32,UTF8ToString --no-entry
cp web/index.html web/dist/index.html
