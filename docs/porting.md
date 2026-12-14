# Porting a raylib game

## Start with the desktop version

Pick the desktop C or C++ sources and keep the `while (!WindowShouldClose())`
loop. Avoid GLFW, Emscripten and platform-specific window code. The SDK defines
`PLATFORM_WASMCART` and `GRAPHICS_API_OPENGL_ES3` for C and C++ compilation.
Use `#if defined(PLATFORM_WASMCART)` to isolate changes in a cross-platform game.

For a project with sources in `src/` and file names like `resources/ship.png`,
run this in the game checkout after building the SDK once.

```sh
sdk=/path/to/wasmcart-raylib
NAME=flight TITLE="First Flight" AUTHOR="Pilot" DESCRIPTION="Collect the rings" \
  WIDTH=960 HEIGHT=540 PLAYERS=2 SAVE=131072 VERSION=1.0.0 \
  CPPFLAGS="-Isrc -Ivendor -DGAME_RELEASE" ASSETS=resources ART=art \
  "$sdk/scripts/cart.sh" src/*.c
```

The asset directory is the root of the virtual filesystem. With the command
above use `LoadTexture("ship.png")`. To keep `LoadTexture("resources/ship.png")`
unchanged, stage the folder under a new root and set `ASSETS` to that root.

```sh
mkdir -p build/cart-root
cp -R resources build/cart-root/
ASSETS=build/cart-root NAME=flight WIDTH=960 HEIGHT=540 \
  CPPFLAGS="-Isrc -Ivendor" "$sdk/scripts/cart.sh" src/*.c
```

Keep the output directory outside the asset root. Include every model sidecar,
shader and font the game reads. Paths are case sensitive. The two examples
above describe alternative directory layouts.

| Variable | Default | Meaning |
|---|---|---|
| NAME, OUT | game, dist | Output base name and directory |
| WIDTH, HEIGHT | 800, 450 | Positive integer pixel dimensions |
| TITLE, DESCRIPTION, AUTHOR | NAME, A raylib game, Unknown | Launcher metadata |
| VERSION | packer's Git version | Semantic version |
| PLAYERS | 1 | Maximum simultaneous pads, 1 through 4 |
| ASSETS, ART | unset | Folders for game data and launcher artwork |
| SAVE | 65536 | Total bytes of persistent storage, including filenames |
| DIRECT | 0 | Select callback mode with 1 |
| CPPFLAGS | empty | Space-separated compiler options for user C and C++ sources, no shell quoting inside values |
| ZIG | zig | Zig executable for .zig input |
| WASI_SDK_PATH | downloaded | Existing WASI SDK 33 root |
| WASM_OPT | downloaded | Existing Binaryen 134.a wasm-opt executable |

The compiler targets wasm32-wasip1. Compile additional .o or .a inputs with
the same toolchain. Include a C++ source to select the C++ linker. Put archives
after their users. Standard mode requires exactly one main function. Direct
mode calls GameInit once and GameFrame once per host frame. Use C linkage
for both. Zig uses the C API via @cImport, as shown in
[direct.zig](../examples/direct.zig). The build helper links Zig objects
with the same SDK as the C library.

## Frame pacing

Standard loops call EndDrawing once per frame. The swap inside it releases
control to the player. SetTargetFPS limits the update rate using host time.
A player running at 60 Hz cannot display 120 unique frames per second.
WaitTime in standard mode suspends across frames. Avoid blocking waits and
polling loops without a swap. When main returns the game stops updating.

Direct mode gives the caller one update per host tick. SetTargetFPS and
WaitTime have no scheduling effect in this mode. Use GetFrameTime for movement
and a time accumulator for fixed-step simulation. The SDK handles input before
GameFrame and audio after it. Avoid a second event loop.

## Drawing and shaders

Use raylib's normal 2D and 3D APIs, rlgl, render textures and GPU shaders.
The player must support GLES3 or WebGL2. Build custom shaders for GLSL ES,
for example this fragment shader paired with the default vertex shader.

```glsl
#version 300 es
precision mediump float;
in vec2 fragTexCoord;
in vec4 fragColor;
uniform sampler2D texture0;
out vec4 finalColor;
void main() {
    finalColor = texture(texture0, fragTexCoord) * fragColor;
}
```

Desktop GLSL 330, compute shaders and platform extension loaders require
porting. Texture compression depends on the player. Prefer PNG for portability.
Hosts that embed CartHostWeb should supply a WebGL2 canvas sized to the cart.
Use this configuration to avoid a multisampled destination when blitting.

```js
import { CartHostWeb } from 'wasmcart/web';
const canvas = document.querySelector('canvas');
canvas.width = 800;
canvas.height = 450;
const glBackend = canvas.getContext('webgl2', {
  alpha: false, antialias: false, stencil: true
});
if (!glBackend) throw new Error('WebGL2 unavailable');
const host = new CartHostWeb();
await host.load('/orbit.wasc', { glBackend });
function draw() {
  host.runFrame([]);
  requestAnimationFrame(draw);
}
requestAnimationFrame(draw);
```

This minimal embed only draws. A player also forwards input, plays the returned
audio and stores save data. See [the reference host](https://github.com/wasmcart/wasmcart).

## Input and host limits

- The four pads use WasmCart's normalized layout. A/B/X/Y map to the bottom,
  right, left and top face buttons. Sticks range from -1 to 1. Triggers range
  from -1 at rest to 1 when pressed and also drive the second trigger buttons.
  Rumble and device names depend on the host.
- Raylib keyboard state uses physical HID keys. GetKeyPressed returns raylib
  key codes. GetCharPressed uses a US layout fallback. For composed Unicode
  input include `wasmcart.h`, call `wc_text_input_begin()` on entering a text
  field and `wc_text_input_end()` on leaving. The player may raise the mobile
  keyboard and suppress gameplay bindings while text entry is active.
- Pointer zero supplies the mouse, three buttons and a separate two-axis
  wheel. Slots 1 through 9 supply touch points and gesture input. Positions
  are in cart pixels. IsWindowFocused tracks host focus notifications.
- The host owns the display. Runtime window resizing, positioning, fullscreen,
  DPI changes, OS cursor capture/warping, custom controller mappings and
  opening URLs are unavailable. Cursor flags and text clipboard are cart-local.
  There is no native window handle, OS clipboard image or file drop.

## Assets, saves and audio

LoadFileData, LoadFileText, textures, models and audio read packaged assets.
SaveFileData and SaveFileText write named files into the save region. Check
their return values. A record costs eight bytes plus the UTF-8 filename and
payload. Replacing a save that would exceed the limit leaves the old record
intact. A save with the same path as an asset shadows it. Removing that save
reveals the asset. Packaged data itself is immutable.

```c
int best = 0;
int size = 0;
unsigned char *data = LoadFileData("best.bin", &size);
if (data && size == sizeof best) memcpy(&best, data, sizeof best);
UnloadFileData(data);
if (score > best && !SaveFileData("best.bin", &score, sizeof score))
    TraceLog(LOG_WARNING, "Could not save score");
```

Include string.h for memcpy. Use a versioned format for larger saves. The
player stores the region between sessions. Keep the save size stable across
releases. Directory listing merges saves with the host's virtual
`_filelist.txt`. Empty directories are session-local. File modification
timestamps are unavailable. fopen streams buffer data in memory and commit
writes on fclose. Check fclose for errors. There is no general OS filesystem.

Use InitAudioDevice, LoadSound and PlaySound as usual. For music call
UpdateMusicStream every frame, then UnloadMusicStream when finished.
The compressed file stays in cartridge memory while the decoder streams
samples. The mixer runs synchronously on the cart thread and produces
48 kHz float stereo. Audio callbacks must finish within the game frame.
Unload sounds and streams before closing the device.

## Troubleshooting

| Symptom | First check |
|---|---|
| Game stuck on load | Check every loop reaches EndDrawing, including loading and paused states |
| Cropped display | Match WIDTH and HEIGHT to InitWindow |
| Missing files | Check case, working directory and the staged asset root |
| Silent music | Check IsMusicValid, call UpdateMusicStream and verify the player drains audio |
| Shader falls back to default | Inspect TraceLog output and check the GLSL version |
| Browser GL error on blit | Supply a non-multisampled WebGL2 context as above |
| Changed platform code seems ignored | Run npm run build again to regenerate the static library |
