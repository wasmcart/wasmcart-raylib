#!/usr/bin/env bash
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
if (( $# == 0 )); then
    echo "Usage: [NAME=game WIDTH=800 HEIGHT=450 DIRECT=0] scripts/cart.sh source.c [...]" >&2
    exit 2
fi
for value in "${WIDTH:-800}" "${HEIGHT:-450}" "${SAVE:-65536}"; do
    [[ $value =~ ^[1-9][0-9]*$ ]] || { echo "Expected a positive decimal width, height and save size" >&2; exit 2; }
done
sdk=${WASI_SDK_PATH:-$("$root/scripts/bootstrap-wasi-sdk.sh")}
opt=${WASM_OPT:-$root/.deps/binaryen-version_134.a/bin/wasm-opt}
src=$root/.deps/raylib-6.2/src
if [ ! -f "$root/build/libraylib.a" ]; then "$root/scripts/build.sh"; fi
name=${NAME:-game}
out=${OUT:-dist}
mkdir -p "$out"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
flags=(-O2 -ffunction-sections -fdata-sections -I"$src" -I"$root/node_modules/wasmcart/include"
       -I"$root/build" -I"$root/platform" -I"$root/.deps" -DPLATFORM_WASMCART -DGRAPHICS_API_OPENGL_ES3)
entry=(-DCART_WIDTH="${WIDTH:-800}" -DCART_HEIGHT="${HEIGHT:-450}" -DCART_SAVE="${SAVE:-65536}")
link=("$sdk/bin/clang")
objects=()
read -r -a extra <<< "${CPPFLAGS:-}"
for file in "$@"; do
    obj="$tmp/${#objects[@]}.o"
    case "$file" in
        *.zig) "${ZIG:-zig}" build-obj "$file" -target wasm32-wasi -lc -O ReleaseSmall -I "$src" -femit-bin="$obj" ;;
        *.cpp|*.cc|*.cxx) link=("$sdk/bin/clang++"); "${link[@]}" "${flags[@]}" "${extra[@]}" -std=c++17 -c "$file" -o "$obj" ;;
        *.c) "$sdk/bin/clang" "${flags[@]}" "${extra[@]}" -std=gnu11 -c "$file" -o "$obj" ;;
        *.o|*.a) obj=$file ;;
        *) echo "Expected .c, .cpp, .o or .a, got $file" >&2; exit 2 ;;
    esac
    objects+=("$obj")
done
if [[ ${DIRECT:-0} == 1 ]]; then
    entry+=(-DCART_DIRECT)
else
    "$sdk/bin/llvm-nm" "${objects[@]}" > "$tmp/symbols"
    if grep -q ' T __main_argc_argv$' "$tmp/symbols"; then entry+=(-DCART_ARGS); fi
fi
"$sdk/bin/clang" "${flags[@]}" "${entry[@]}" -c "$root/platform/entry.c" -o "$tmp/entry.o"
"${link[@]}" -mexec-model=reactor -Wl,--wrap=fopen,--wrap=chdir,--strip-all,-z,stack-size=2097152,--export=malloc,--export=free \
    "$tmp/entry.o" "${objects[@]}" "$root/build/libraylib.a" -o "$tmp/cart.wasm"
if [[ ${DIRECT:-0} == 1 ]]; then
    cp "$tmp/cart.wasm" "$out/$name.wasm"
else
    "$opt" "$tmp/cart.wasm" --enable-bulk-memory --enable-bulk-memory-opt --enable-sign-ext --enable-multivalue --enable-nontrapping-float-to-int --enable-reference-types --asyncify --pass-arg=asyncify-ignore-imports -o "$out/$name.wasm"
fi
pack=(--players "${PLAYERS:-1}")
if [[ -n ${VERSION:-} ]]; then pack+=(--version "$VERSION"); fi
if [[ -n ${ASSETS:-} ]]; then pack+=(--assets "$ASSETS"); fi
if [[ -n ${ART:-} ]]; then pack+=(--art "$ART"); fi
"$root/node_modules/.bin/wasmcart-pack" --wasm "$out/$name.wasm" -o "$out/$name.wasc" \
    --title "${TITLE:-$name}" --author "${AUTHOR:-Unknown}" --description "${DESCRIPTION:-A raylib game}" "${pack[@]}"
