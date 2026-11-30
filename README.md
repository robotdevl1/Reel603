# SegaBassNative

A native Linux port of **Get Bass: Sega Bass Fishing** (Sega Model 3, 1997),
in progress. The game's PowerPC program runs natively inside a model of
the Model 3 board; the 3D is drawn by a modern Vulkan renderer at any
resolution, widescreen included; SDL3 gives the window, sound and controls.

**This project contains no part of the game.** You need your own copy of
the arcade ROMs: MAME's `getbassur` set (the Upright version). The build
reads it on your machine. What it makes is for your own use: do not share
the ROMs, files made from them, or the compiled game.

> Work in progress: see `PROGRESS.md` for the plan and where it stands.

## Build

Linux with CMake, Ninja or make, a C++20 compiler, Python 3, SDL3, a
Vulkan 1.3 driver and `glslc` (shaderc). The Vulkan headers are fetched if
missing.

```
mkdir -p roms && cp /path/to/getbassur.zip roms/
./build.sh
./SegaBass            # fullscreen; ./SegaBass --windowed for a window
```

## Controls (first version)

| | Keyboard | Gamepad |
|---|---|---|
| Rod | arrow keys (or M: mouse) | left stick |
| Reel | Space (or right mouse button) | right trigger |
| Cast | Z (or left mouse button) | A |
| Select | X | B |
| Start (= cast) / coin | 1 / 5 | Start / Back |
| Test / service | F2 / F3 | |
| Widescreen on/off | F9 | |
| Fullscreen | F11, Alt+Enter | |
| Quit | Esc | |

On the Upright cabinet the cast button starts a game; the start keys
press it too.

The picture is drawn at your screen's resolution; widescreen (default)
shows more of the 3D world at the sides, the text and gauges stay in the
4:3 middle.

## Credits and licences

This project's own code is under the MIT licence (`LICENSE`). Third-party
code and the references used: `THIRD_PARTY.md`. Sega Bass Fishing is a
trademark and copyright of SEGA; this project is not affiliated with SEGA.
