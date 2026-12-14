# wasmcart-raylib

[![Raylib carts](https://github.com/wasmcart/wasmcart-raylib/actions/workflows/ci.yml/badge.svg)](https://github.com/wasmcart/wasmcart-raylib/actions/workflows/ci.yml)

Compile [raylib 6.2](https://github.com/raysan5/raylib/releases/tag/6.2) games into portable
[WasmCart](https://wasmcart.org/) ABI v4 cartridges. Standard C and C++ games can keep
their main loop. A second mode runs a frame callback and also works with Zig.

**[Play and study the example games](https://github.com/monteslu/wasmcart-raylib-examples)** · [Download cartridges](https://github.com/monteslu/wasmcart-raylib-examples/releases/latest)

![Orbit running in the native WasmCart player](docs/orbit.png)

The backend includes 2D and 3D rendering, fonts, GLSL ES shaders, render
textures, audio streams, four gamepads, keyboard, mouse, touch and named saves.
The host owns the display and the cartridge has a virtual filesystem.
Read the [porting guide](docs/porting.md) for API details, limitations,
browser embedding and build options.

## Build your first cartridge

Use x86-64 Linux with Node 24, npm, Python 3, Bash, curl, tar and sha256sum.
The build downloads checksum-pinned raylib, Khronos headers, WASI SDK 33
and Binaryen under `.deps/`. No system compiler installation is needed.

```sh
git clone https://github.com/wasmcart/wasmcart-raylib
cd wasmcart-raylib
npm ci
npm run build
NAME=orbit scripts/cart.sh examples/orbit.c
npx wasmcart dist/orbit.wasc
```

Use the left stick or arrow keys to steer. The same cart runs in a WebGL2
browser player and the native player. Download built examples from a successful
[CI run](https://github.com/wasmcart/wasmcart-raylib/actions/workflows/ci.yml)
under **Artifacts**.

## Bring a game

```sh
NAME=demo WIDTH=640 HEIGHT=360 TITLE="My Game" AUTHOR="My Studio" \
  DESCRIPTION="Catch the stars" ASSETS=assets ART=art \
  scripts/cart.sh main.c levels.c
```

Pass one or more C, C++17, object or static archive files. Paths are relative to
the caller. `ASSETS` and `ART` are optional directories. Match `WIDTH` and `HEIGHT`
to `InitWindow` (defaults 800 by 450). Players create the GL surface before
calling the game, so the build dimensions take precedence. `OUT` defaults to
`dist`, `NAME` to `game`. The packer writes both a standalone Wasm module
and the distributable .wasc including the assets. See [art conventions](https://github.com/wasmcart/wasmcart/blob/main/docs/art.md).

### Standard loop

Use `int main(void)` or `int main(int argc, char **argv)`. Call `EndDrawing()`
on every iteration, including pause menus. Each swap suspends execution and
returns to the host. Busy loops without a swap block the player. See
[orbit.c](examples/orbit.c) and the two unmodified upstream programs built by
[scripts/examples.sh](scripts/examples.sh).

### Direct callbacks

```sh
DIRECT=1 NAME=direct scripts/cart.sh examples/direct.cpp
DIRECT=1 NAME=zig scripts/cart.sh examples/direct.zig
```

Export C functions `void GameInit(void)` and `void GameFrame(void)`. Initialize the
window in GameInit. Each GameFrame should draw once and return. The host
controls pacing. This skips Asyncify and requires no private host extensions.
Zig builds require Zig 0.16.0 on PATH or the `ZIG` variable set to its executable.

## Test

```sh
npm ci
npx playwright install --with-deps chromium
# With Zig 0.16.0 on PATH and Mesa EGL/GLES available
npm test
```

The same suite runs in Node with GLES and Chromium with WebGL2. It reads pixels
from real framebuffers, drives input, measures audio, reloads a save and checks
that a suspended main loop resumes and exits. CI runs on pushes and pull requests.
To rerun just the host checks after building the examples use `node test/run.mjs`.

Run `scripts/upstream.sh` for CI's second gate. It builds all 223 single-file
programs in the audio, core, models, shaders, shapes, text and textures folders
of raylib 6.2 and checks their module imports and exports. It also runs
four frames of 222 programs in Node with their resource directories. The
remaining program requires desktop OpenGL 4.3 compute shaders. A startup
check cannot verify every interactive feature. The six packed-cart tests
include the upstream basic window and camera examples. See
[backend and test details](docs/backend.md).

## Licensing

The backend and original examples are MIT licensed. Dependencies retain their
own licenses, including [raylib's zlib license](https://github.com/raysan5/raylib/blob/6.2/LICENSE).
The build generates modified translation units in `build/` and preserves upstream sources.

### Local multiplayer and controller prompts

Include [wc_party.h](platform/wc_party.h) from C or C++ with the standard cart build. It uses raylib drawing and input calls and needs no assets. Set `PLAYERS=4` for four local players. The player count advertises capacity. Game logic decides what each seat does.

```c
WcParty party;
wcPartyReset(&party, 4);
bool lobby = true;
while (!WindowShouldClose()) {
    BeginDrawing();
    ClearBackground(BLACK);
    if (lobby) {
        wcLobbyDraw(&party, "LOCAL MATCH", "Open seats play as CPU");
        if (wcLobbyUpdate(&party)) lobby = false;
    } else if (wcMissing(&party) >= 0) {
        wcReconnect(&party);
    } else {
        for (int seat = 0; seat < party.capacity; seat++) {
            int d = party.device[seat];
            float steer = d == WC_CPU ? 0 : wcAxis(d, false);
            DrawCircle(320 + 150*steer, 50 + seat*70, 18, wcColor(seat));
        }
        wcHint(320, 360, 30, WC_HORIZONTAL, "", "Move");
    }
    EndDrawing();
}
```

* South joins, East leaves, and Start on a joined pad launches. Space or Enter joins one keyboard seat. X leaves it and Enter starts. Assignment fills the first open seat. An open seat is `WC_CPU`. Supply game-specific AI in place of the stationary CPU in the snippet.
* Poll `wcPress`, `wcHeld` and `wcAxis` with the seat's device. Axis input prefers digital directions and falls back to the left stick. A missing pad leaves the seat reserved during play. Suspend simulation and draw `wcReconnect` until the same host slot reconnects or someone selects CPU substitution. Hosts that renumber pads cannot guarantee physical identity.
* `wcView(index,count,width,height)` returns a viewport for one to four views. Two use columns. Three leave the lower right free for standings. Four fill a grid. Use a separate render texture per perspective camera or scissor for 2D.
* `wcGlyph` and `wcHint` draw centered vector cues. Use WC_SOUTH, WC_EAST, WC_WEST and WC_NORTH for positions on the four-dot diamond, WC_DPAD, WC_HORIZONTAL, WC_STICK, WC_START or WC_KEY for a named keycap. Draw keyboard bindings as keycaps. The solid dot identifies the physical button independently of the controller's lettering.
* See the [multiplayer games](https://github.com/monteslu/wasmcart-raylib-examples) for playable examples.
