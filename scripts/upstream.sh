#!/usr/bin/env bash
# Build every single-file program in raylib's seven core example directories.
# Asset-dependent carts are link checks, not runnable packages.
set -euo pipefail
cd "$(dirname "$0")/.."
if [[ ! -f build/libraylib.a ]]; then scripts/build.sh; fi
export OUT="$PWD/build/upstream"
export BINARYEN_CORES=1
mkdir -p "$OUT"
examples=(.deps/raylib-6.2/examples/{audio,core,models,shaders,shapes,text,textures}/*.c)
[[ ${#examples[@]} == 223 ]] || { echo "Unexpected example count: ${#examples[@]}"; exit 1; }
printf '%s\0' "${examples[@]}" | xargs -0 -n1 -P "${JOBS:-3}" bash -ec '
    name=$(basename "$1" .c)
    NAME="$name" scripts/cart.sh "$1" >"$OUT/$name.log" 2>&1 || { cat "$OUT/$name.log"; exit 1; }
    node test/check-imports.mjs "$OUT/$name.wasm"
' raylib
echo "PASS ${#examples[@]} upstream programs compiled, linked and checked"
