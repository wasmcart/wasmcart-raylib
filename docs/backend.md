# Backend and validation

## Source map

| Component | Responsibility |
|---|---|
| [bootstrap.sh](../scripts/bootstrap.sh) and [toolchain.lock](../toolchain.lock) | Fetch and verify the build inputs |
| [prepare.py](../scripts/prepare.py) | Generate WasmCart variants of rcore, raudio and Khronos GLES declarations |
| [build.sh](../scripts/build.sh) | Compile all six raylib modules and the virtual filesystem into build/libraylib.a |
| [cart.sh](../scripts/cart.sh) | Build the entry point with per-game settings, link a WASI reactor, optionally transform the loop and pack the cart |
| [entry.c](../platform/entry.c) | ABI v4 memory layout, scheduler, logging and stereo ring |
| [rcore_wasmcart.c](../platform/rcore_wasmcart.c) | Window state, timing, gestures, controls and focus |
| [shader.h](../platform/shader.h) | Translate common ES 100 syntax and raylib matrix helpers for the ES 300 pipeline |
| [texture.h](../platform/texture.h) | Expand grayscale and gray-alpha data for consistent sampling across players |
| [files.c](../platform/files.c) and [stdio.c](../platform/stdio.c) | Asset reads, named saves, directory queries and libc streams |

The source archive stays pristine. The generator replaces platform-specific
functions and selects our backend at the same include point used by
upstream rcore. Updating raylib requires reviewing those transformations,
the checksum, the example count and any new GL calls. Build from a fresh
checkout when changing toolchains. Delete the corresponding local archive
and extracted dependency if a cached download is corrupt.

## Execution

The host reads wc_get_info before initialization. The compiler fixes the
dimensions and save capacity for each cart. The host writes input and time
before wc_render. Raylib uses its usual rlgl batcher with GLES3 imports
named in the gl module. The three vector vertex attribute functions absent
from older players call their scalar equivalents. After switching from a mesh VAO to a 2D
batch, the backend explicitly rebinds its index buffer. Some players track
client index data separately from the VAO binding. Skipping this step can
make a byte offset in a quad batch look like a pointer to client indices.
Texture readback uses RGBA8, which is portable across the GLES players.

The standard loop uses Binaryen Asyncify internally. A swap pumps audio,
then yield_frame starts unwinding. wc_render stops the unwind and returns.
On the next tick wc_render starts rewinding and re-enters main. At the
suspended swap the cart stops rewinding and continues the game. Only the
scheduler endpoints invoke Asyncify primitives. Keep yield_frame out of
line. The 256 KiB unwind area is separate from the 2 MiB C stack. Check
both when porting a deeply recursive program. This design needs no
wc_frame_yield implementation in the player.

Direct mode omits that transformation. Both modes use raylib's own audio
buffers, decoders, data converters and mixer. The host replaces the device
thread. Each tick writes delta_ms times 48 stereo frames, carrying any
fraction forward. A 16,384-frame ring holds more than the 12,000 frames
produced at the reference host's maximum 250 ms delta.

## Tests

Run npm test with Zig 0.16.0 and Playwright Chromium installed. The workflow
shows the exact Linux setup. [test/suite.mjs](../test/suite.mjs) is shared by
CartHost and CartHostWeb. A changed result in one host should be investigated
in that host as well as in the platform code.

| Cart | Evidence checked |
|---|---|
| basic | Unmodified upstream window, background and default font pixels |
| camera | Unmodified upstream 3D camera and cube colors |
| orbit | Moving geometry, sphere, transparent text atlas and stack resume |
| direct | C++ callback mode, input on frame zero and later movement |
| zig | Zig C bindings with a moving rectangle |
| probe | argc/argv, focus, keyboard edges, Unicode, pointer, wheel, touch, pad 4, elapsed time, shader, PNG, offscreen target, sound, streaming music, ring wrap, silence after close, OBJ and MTL, directory queries, stdio, save overflow and reload, exit |

The probe reports a source line in observation 22 if a
[storage assertion](../test/storage.c) fails. To inspect a single upstream
compile failure, read build/upstream/NAME.log after scripts/upstream.sh.
Set JOBS=1 for serial compilation. Each GLES example runs in a separate
Node process with a 30-second limit. The smoke test supplies resources from
the original example directory and checks four frames for GL errors,
nonfinite audio, shader failures and material loading errors. The desktop
OpenGL 4.3 compute program gets the same compile and module checks, with
no runtime claim. The broader startup suite complements the pixel assertions
in the six packed cartridges.

### Additional player checks

With the native player and libretro frontend built in sibling repositories,
use these commands from the SDK directory after npm test. These are manual
cross-player checks, separate from CI.

```sh
../wasmcart-native/build/wasmcart-run dist/orbit.wasc \
  --fixed-step 16.6666667 --shot 10 "$PWD/build/orbit.ppm"
# Close the player once the screenshot has been written.
lr=../wasmcart-libretro/build
"$lr/lr_frontend" "$lr/wasmcart_libretro.so" dist/orbit.wasc \
  --frames 24 --expect-video hw --expect-size 800x450 \
  --expect-pixel 400,225,ffcb00
```

The center should be gold. The title should have white letters against
a dark background, with no colored blocks between the strokes.
