# Lumen

A cross-platform (macOS, Windows, Linux, iOS, Android) manager and engineering workbench for LIFX lights, built with Qt 6 / QML and C++.

- **Home & Scenes:** control rooms and bulbs, with scenes that sync to LIFX Cloud.
- **Workbench:** inspect every device over the LAN protocol, view a live packet log, send raw messages, rename and regroup devices, and onboard new bulbs to Wi-Fi.
- **Audit:** find offline devices, weak signal, naming collisions, LAN/Cloud mismatches, and Apple Home / Alexa visibility problems.

The UI direction is in [design/mockup.html](design/mockup.html).

## Layout

| Path | Contents |
| --- | --- |
| `src/core` | UI-free core: LIFX packet codec, LAN client (pacing, retries), discovery, device model |
| `src/sim` | Simulated LIFX bulbs for tests and UI work |
| `app` | The QML application |
| `tools` | `lumen-cli` (discover/control from a terminal) and `lumen-sim` (run fake bulbs) |
| `tests` | Qt Test unit tests |
| `design` | Mockups and design tokens |

## Build

Requires Qt 6.6+ (developed against 6.7.2) and CMake 3.21+.

```sh
cmake -S . -B build -G Ninja -DCMAKE_PREFIX_PATH=~/Qt/6.7.2/macos
cmake --build build
ctest --test-dir build --output-on-failure
open build/app/Lumen.app
```

Ninja ships with Qt at `~/Qt/Tools/Ninja` if it isn't on your `PATH`.

## Without touching real lights

```sh
build/tools/lumen-sim                     # prints the --scan line to use
build/app/Lumen.app/Contents/MacOS/Lumen --no-broadcast --scan 127.0.0.1:56701-56720
build/tools/lumen-cli discover --no-broadcast --scan 127.0.0.1:56701-56720
```

## On the real network

```sh
build/tools/lumen-cli discover
build/tools/lumen-cli power "Sophie Light One" off
```
