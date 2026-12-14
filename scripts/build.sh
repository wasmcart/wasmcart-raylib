#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
scripts/bootstrap.sh
sdk=${WASI_SDK_PATH:-$(scripts/bootstrap-wasi-sdk.sh)}
src=.deps/raylib-6.2/src
python3 scripts/prepare.py
flags=(-std=gnu11 -O2 -ffunction-sections -fdata-sections -Ibuild -I.deps -Iplatform -I"$src"
       -Inode_modules/wasmcart/include -DFBO_READ_TEXTURE_AS_RGBA -DMAX_TOUCH_POINTS=10 -DPLATFORM_WASMCART -DGRAPHICS_API_OPENGL_ES3
       -DSUPPORT_FILEFORMAT_JPG=1 -DSUPPORT_FILEFORMAT_TGA=1 -DSUPPORT_FILEFORMAT_HDR=1
       -DSUPPORT_FILEFORMAT_FLAC=1 -DSUPPORT_FILEFORMAT_KTX=1)
pids=()
for f in build/{rcore,raudio}.c "$src"/{rshapes,rtextures,rtext,rmodels}.c platform/{files,stdio}.c; do
    "$sdk/bin/clang" "${flags[@]}" -c "$f" -o "build/$(basename "$f" .c).o" &
    pids+=($!)
done
failed=0
for pid in "${pids[@]}"; do wait "$pid" || failed=1; done
(( failed == 0 )) || exit 1
"$sdk/bin/llvm-ar" rcs build/libraylib.a build/{rcore,raudio,rshapes,rtextures,rtext,rmodels,files,stdio}.o
