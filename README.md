<p align="center">
  <img src="web/banner.svg" alt="GT3-Revisited For Web" width="100%">
</p>

<p align="center">
  <img src="https://img.shields.io/badge/release-v1.0-1f5fbf?style=flat-square&labelColor=555" alt="release v1.0">
  <img src="https://img.shields.io/badge/platform-Web%20Browser-1f5fbf?style=flat-square&labelColor=555" alt="platform: web browser">
  <img src="https://img.shields.io/badge/runs%20on-WebAssembly%20%7C%20WebGL2-1f5fbf?style=flat-square&labelColor=555" alt="WebAssembly | WebGL2">
  <img src="https://img.shields.io/badge/browser-Chrome%20%7C%20Chromium%20%7C%20Edge-1f5fbf?style=flat-square&labelColor=555" alt="browser: Chromium-based">
  <img src="https://img.shields.io/badge/license-MIT-1f5fbf?style=flat-square&labelColor=555" alt="license MIT">
  <a href="https://github.com/matt-pulsipher/GT3-revisited/releases/tag/v0.9.4"><img src="https://img.shields.io/badge/based%20on-GT3%20Revisited%20v0.9.4-c0182f?style=flat-square&labelColor=1a1f36" alt="based on GT3 Revisited v0.9.4"></a>
</p>

<p align="center">
  <a href="https://www.buymeacoffee.com/sxdot"><img src="https://img.buymeacoffee.com/button-api/?text=Buy%20me%20a%20coffee&emoji=%E2%98%95&slug=sxdot&button_colour=FFDD00&font_colour=000000&font_family=Cookie&outline_colour=000000&coffee_colour=ffffff" alt="Buy me a coffee" height="50"></a>
  <a href="https://cash.app/$DylanHarkleroad4"><img src="https://img.shields.io/badge/Cash_App-$DylanHarkleroad4-00D64F?style=for-the-badge&logo=cashapp&logoColor=white" alt="Cash App" height="50"></a>
  <a href="https://venmo.com/u/DHarkleroad"><img src="https://img.shields.io/badge/Venmo-@DHarkleroad-008CFF?style=for-the-badge&logo=venmo&logoColor=white" alt="Venmo" height="50"></a>
  <a href="https://x.com/PunjabiLobby"><img src="https://img.shields.io/badge/X_Money-@PunjabiLobby-000000?style=for-the-badge&logo=x&logoColor=white" alt="X Money" height="50"></a>
</p>

# GT3-Revisited For Web

[GT3 Revisited](https://github.com/matt-pulsipher/GT3-revisited), the open reimplementation of the
*Gran Turismo 3 A-Spec* engine, compiled to **WebAssembly** so it runs in a web browser, with
WebGL2 graphics. No emulator is involved.

Like the desktop version, it needs a disc image of **your own** copy of the game. Nothing from the
game is included. A small local server (`web/serve.py`) gives the page your disc image, which is
read on demand and never uploaded anywhere.

## Quick start

Requirements: the [Emscripten SDK](https://emscripten.org/docs/getting_started/downloads.html), CMake ≥ 3.21,
Python 3, and a Chromium-based browser (Chrome, Chromium, Edge, Brave).

```bash
# 1. Emscripten (once)
git clone https://github.com/emscripten-core/emsdk.git ~/emsdk
~/emsdk/emsdk install latest && ~/emsdk/emsdk activate latest
source ~/emsdk/emsdk_env.sh

# 2. Configure and build (from the repository root)
emcmake cmake -S . -B build-web -DCMAKE_BUILD_TYPE=Release \
  -DGT3R_FETCH_SDL=ON -DGT3R_GLES=ON \
  -DGT3R_BUILD_TESTS=OFF -DGT3R_BUILD_TOOLS=OFF -DGT3R_BUILD_DIFFHARNESS=OFF \
  -DCMAKE_C_FLAGS="-pthread -fwasm-exceptions" -DCMAKE_CXX_FLAGS="-pthread -fwasm-exceptions"
cmake --build build-web -j"$(nproc)"

# 3. Serve it with your disc image
python3 web/serve.py --iso "/path/to/Gran Turismo 3 - A-Spec (USA) (v1.10).iso"
```

Then open **http://localhost:8080/**. Click the page once to enable sound: browsers only allow
audio after a click or key press, and gamepad buttons don't count.

A full build takes a few minutes. After that, changing GT3R's own source only recompiles the
files you touched and relinks. Changing compiler flags rebuilds everything.

## Hosting it on a server

`web/hosted/index.html` is a version of the page for putting online. Each visitor picks **their
own** GT3 ISO with a file picker, and the game reads it in their browser through a `blob:` URL.
The ISO is never uploaded, and the server holds no game data, only the page and the build.

Put these three files in one folder on your server:

```
web/hosted/index.html
build-web/gt3r.js
build-web/gt3r.wasm
```

The page must be served over **HTTPS** with the two cross-origin isolation headers, or the
game's threads can't start. It loads `gt3r.js` relative to itself, so it also works under a
sub-path. An example [Caddy](https://caddyserver.com/) site that serves it at `/gt3/`:

```
example.com {
	redir /gt3 /gt3/ 308
	handle_path /gt3/* {
		root * /srv/gt3web
		header Cross-Origin-Opener-Policy same-origin
		header Cross-Origin-Embedder-Policy require-corp
		file_server
	}
}
```

To upgrade a hosted copy, rebuild and replace `gt3r.js` and `gt3r.wasm` (always both at the same time).
Players' saves are kept in their own browser and survive upgrades.

## Page options

Add these to the URL as query parameters:

| Option | Effect |
| --- | --- |
| `?mute=1` | No sound (the audio context stays suspended). |
| `?gldebug=1` | Log every WebGL error the renderer hits, and where (`[video] gpu_debug`). |
| `?args=--msaa%201` | Extra GT3R command-line options, separated by spaces. |

Options can be combined, for example `?mute=1&gldebug=1`.

## How it works

### Files

| File | Purpose |
| --- | --- |
| `web/index.html` | The page: canvas, Emscripten `Module` setup, launch arguments, persistent storage. |
| `web/serve.py` | Local server: the page, the build output, and the disc image at `/disc.iso`. |
| `web/hosted/index.html` | The page for hosting online: each visitor picks their own ISO (see [Hosting it on a server](#hosting-it-on-a-server)). |
| `src/base/web_file.cpp` | Reads a disc image over HTTP in the web build. |
| `CMakeLists.txt` (`if(EMSCRIPTEN)`) | Link options for the browser build. |

### Rendering

SDL_GPU has no browser backend, so the web build uses GT3R's existing OpenGL ES 3.0 renderer
(`GT3R_GLES`, `src/render/gpu_gles.cpp`). Emscripten maps OpenGL ES 3.0 onto WebGL2. The page launches the game
with `--gles-driver`.

### Reading the disc

The disc image is about 3.9 GB, more than WebAssembly's 4 GB address space can comfortably hold, so it is
never loaded whole. All of GT3R's disc access goes through `File::read_at` (`src/base/file.cpp`).
In the web build, a disc path that is a URL (`http://…`) is read with HTTP **Range** requests
(`src/base/web_file.cpp`):

The disc can be given two ways:

- **A local file the player picks** (a `blob:` URL from a file input). It never leaves their
  device, so a page hosted on a server can let visitors play with their own ISO. Blob URLs
  don't support `HEAD`, so the size comes from the `Content-Range` of a one-byte range read.
- **A URL served over HTTP**, like `web/serve.py`'s `/disc.iso`. A `HEAD` request gets the size.

In both cases:


- Reads are done in 1 MiB blocks with synchronous `XMLHttpRequest`, because `read_at` is a blocking
  API. That's acceptable here because the server is local.
- The last 64 blocks (64 MiB) are cached. Music, movies and game data stream from different parts of the
  disc at the same time, and with a single-block cache they kept evicting each other, which held the game
  at about 4 fps.

`web/serve.py` answers Range requests and serves the disc image at `/disc.iso`. The page passes
`http://localhost:8080/disc.iso` as the disc argument, exactly like a path on the desktop.

### Threads

GT3R uses threads for audio, movie decoding, parallel work and so on. Emscripten builds those on Web
Workers and `SharedArrayBuffer`, which browsers only allow on a **cross-origin isolated** page. That's
why `serve.py` sends:

```
Cross-Origin-Opener-Policy: same-origin
Cross-Origin-Embedder-Policy: require-corp
```

A pool of 32 workers is started up front (`-sPTHREAD_POOL_SIZE=32`). Without these headers the
page shows "Not cross-origin isolated", so start it with `serve.py`, not a generic file server.

### Saves and settings

SDL's user data folder in the browser is `/libsdl/GT3Revisited/GT3Revisited/`. The page mounts
`/libsdl` on IndexedDB (IDBFS), loads it before the game starts, and writes it back every 5
seconds. Saves belong to the browser profile and to `localhost:8080`, separate from desktop
GT3R saves.

## Changes to the engine, and why

| Change | Why |
| --- | --- |
| `#include <cstdlib>` in several files | Emscripten's libc++ doesn't pull in `<cstdlib>` indirectly the way libstdc++ does (`std::atoi`, `std::abs`, `std::strtof`, …). |
| Built with `-fwasm-exceptions` | GT3R uses C++ exceptions (for example `FormatError`), and Emscripten disables them by default, so the first `throw` aborted the whole program (it froze at "loading…" after the movie). |
| Window created with `SDL_WINDOW_OPENGL` on the web (`src/app/app.cpp`) | Otherwise SDL recreates the window when the GLES renderer starts. On a page, "destroying" a window shrinks the one shared canvas to 1×1, and the recreated window kept that size, so the game drew into a single pixel and the screen stayed black. |
| No pipeline warm-up thread on the web (`src/render/gpu_context.cpp`) | A WebGL context exists only on the browser's main thread, so shaders compiled from another thread failed. They are now built on first use. |
| `GT3R_GPU_DEBUG` environment variable (`src/app/app.cpp`) | Same as `[video] gpu_debug = 1`, for the web page where there's no config file to edit. |
| Developer diff harness off (`-DGT3R_BUILD_DIFFHARNESS=OFF`) | Developer-only tool that needs `execinfo.h`, which Emscripten doesn't have. |

All web-specific code is behind `__EMSCRIPTEN__` / `SDL_PLATFORM_EMSCRIPTEN` / `if(EMSCRIPTEN)`, so
desktop and mobile builds are unchanged.

## Known limitations

- **Chromium-based browsers only** have been tested. Firefox should work, but hasn't been tried.
- **Sound needs one click** on the page. This is the browser's autoplay rule.
- **Online play and update checks** don't work (browsers can't open the game's raw network connections).
  The failed connection in the console is harmless.
- **Audio** uses SDL's `ScriptProcessorNode` output, which Chrome reports as deprecated. It
  still works.
- **Shader hitches:** without the warm-up thread, each 3D pipeline compiles the first time it's used,
  which can cause short stutters the first time a new effect appears.
- A `blob:… ERR_FILE_NOT_FOUND` error in the console has no visible effect. Its cause hasn't been found yet.

## About GT3 Revisited

This is a web build of [GT3 Revisited](https://github.com/matt-pulsipher/GT3-revisited) by Matt Pulsipher and contributors. The engine itself (its physics, rendering, menus, GT Mode and modding) is their work. For the full feature list, compatibility and desktop or mobile releases, see the upstream project. Its README is also kept here as [docs/GT3R_README.md](docs/GT3R_README.md).

## License

GT3 Revisited is MIT licensed (see `LICENSE`). Gran Turismo is a trademark of Sony Interactive
Entertainment. This project contains no game data and is not affiliated with Sony or Polyphony
Digital.
