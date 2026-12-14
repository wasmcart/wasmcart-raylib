#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p .deps
[ -n "${WASI_SDK_PATH:-}" ] || scripts/bootstrap-wasi-sdk.sh >/dev/null
cd .deps
fetch() {
    mkdir -p "$(dirname "$1")"
    if [ ! -f "$1" ]; then
        curl -fsSL --retry 3 "$3" -o "$1.part"
        mv "$1.part" "$1"
    fi
    echo "$2  $1" | sha256sum --check --status || { echo "Checksum mismatch: .deps/$1" >&2; exit 1; }
}
fetch raylib.tar.gz df7a13129b1bec9e73a6962efff170beba310ee6eab8f94cd000b7316b4db5ee https://codeload.github.com/raysan5/raylib/tar.gz/refs/tags/6.2
[ -d raylib-6.2 ] || tar xf raylib.tar.gz
if [ -z "${WASM_OPT:-}" ]; then
    fetch b.tar.gz 1d36402f83ccef82f7d53ed5cc4a1f55b73b4e9e141e469397cdcdc33d46f6dd https://github.com/WebAssembly/binaryen/releases/download/version_134.a/binaryen-version_134.a-x86_64-linux.tar.gz
    [ -x binaryen-version_134.a/bin/wasm-opt ] || tar xf b.tar.gz
fi
gl=https://raw.githubusercontent.com/KhronosGroup/OpenGL-Registry/6af574a14089ccfee87efe230ebcdd8742859813/api
fetch GLES2/gl2ext.h 9afc725e9dda7c8b476e7337e75b22fa660ed462c169e203ec28c10e62f91f4c "$gl/GLES2/gl2ext.h"
fetch GLES3/gl3.h a0e4880142bd059bd4d7446f257920b5020b8bbb0a86eb0149cbd1ea2fcf8cb0 "$gl/GLES3/gl3.h"
fetch GLES3/gl3platform.h a9e060dae5a2b11c5a889b679692b7089a10a7e03ebfbb6cf28217f6e322fb08 "$gl/GLES3/gl3platform.h"
fetch KHR/khrplatform.h 7b1e01aaa7ad8f6fc34b5c7bdf79ebf5189bb09e2c4d2e79fc5d350623d11e83 https://raw.githubusercontent.com/KhronosGroup/EGL-Registry/aa39a34729e6d20b0b982e279c351976a5c91075/api/KHR/khrplatform.h
