#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
export OUT=dist
src=.deps/raylib-6.2/examples/core
NAME=basic scripts/cart.sh "$src/core_basic_window.c"
NAME=camera scripts/cart.sh "$src/core_3d_camera_mode.c"
NAME=orbit scripts/cart.sh examples/orbit.c
DIRECT=1 NAME=direct scripts/cart.sh examples/direct.cpp
DIRECT=1 NAME=zig scripts/cart.sh examples/direct.zig
python3 test/assets.py
ASSETS=build/assets NAME=probe WIDTH=320 HEIGHT=180 scripts/cart.sh test/probe.c
