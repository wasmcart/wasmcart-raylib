#!/usr/bin/env bash
# Build every single-file program in raylib's seven core example directories.
# The directory loader supplies resources for the startup checks.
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
    # The compute demo explicitly requires desktop OpenGL 4.3.
    if [[ $name != shaders_rlgl_compute ]]; then
        timeout 30 node test/start.mjs "$name" >>"$OUT/$name.log" 2>&1 || { cat "$OUT/$name.log"; exit 1; }
        if grep -aEq "compile FAILED|link FAILED|Failed to (compile|link|change working directory|parse material)" "$OUT/$name.log"; then
            cat "$OUT/$name.log"
            exit 1
        fi
    fi
' raylib
echo "PASS ${#examples[@]} upstream programs compiled, linked and checked"
echo "PASS 222 GLES examples started for four frames (desktop GL compute is build-only)"
