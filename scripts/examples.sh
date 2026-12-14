#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
export OUT=dist
src=.deps/raylib-6.2/examples/core
AUTHOR="Ramon Santamaria" TITLE="Basic window" NAME=basic scripts/cart.sh "$src/core_basic_window.c"
AUTHOR="Ramon Santamaria" TITLE="3D camera" NAME=camera scripts/cart.sh "$src/core_3d_camera_mode.c"
export AUTHOR="WasmCart"
TITLE="Orbit" DESCRIPTION="Steer a colorful 3D orbit with the arrow keys or left stick." NAME=orbit scripts/cart.sh examples/orbit.c
DIRECT=1 NAME=direct scripts/cart.sh examples/direct.cpp
DIRECT=1 NAME=zig scripts/cart.sh examples/direct.zig
python3 test/assets.py
ASSETS=build/assets NAME=probe WIDTH=320 HEIGHT=180 scripts/cart.sh test/probe.c test/storage.c
