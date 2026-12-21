# Reel603

(formerly SegaBassNative.) A native Linux port of **Get Bass: Sega Bass Fishing** (Sega Model 3, 1997),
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

The first build also runs the attract mode once (about a minute) to take
the game's logo for the menu (`data/logo.png`).

## The menu

The game opens on its own front end: the logo over a lake at sunrise,
with a piece of the game's own music played by its sound board. **Play**
boots the arcade board; **Game options** has the arcade board's own
settings: region (English or Japanese text), free play, difficulty and
the game and continue times; **Settings** has fullscreen, widescreen, a frame
counter, the volume and the menu's music (saved in `save/settings.ini`);
**Controls** lists every input with its key and gamepad button: select
one and press the key or button you want (Esc cancels, Delete unbinds,
"Reset to defaults" puts them back). In the game, **Esc** (or the
pad's Start) opens the pause menu: resume, settings, back to the menu or
quit. `--no-menu` goes straight to the game. After **Play** the arcade
board's boot (a black screen on the cabinet) runs as fast as the machine
can.

## Controls (the defaults; change them in the menu)

| | Keyboard | Gamepad |
|---|---|---|
| Rod | arrow keys (or M: mouse) | left stick |
| Reel | Space (or right mouse button) | right trigger |
| Cast | Z (or left mouse button) | A |
| Select | X | B |
| Lure stick | arrow keys | right stick |
| Start (= cast) / coin | 1 / 5 | A / Back |
| Test / service | F2 / F3 | |
| Widescreen on/off | F9 | |
| Fullscreen | F11, Alt+Enter | |
| Picture of the screen | F12 (saved in `save/shots/`) | |
| Pause menu | Esc | Start |

On the Upright cabinet the cast button starts a game; the start keys
press it too.

The picture is drawn at your screen's resolution; widescreen (default)
shows more of the 3D world at the sides, the text and gauges stay in the
4:3 middle.

## Credits and licences

This project's own code is under the MIT licence (`LICENSE`). Third-party
code and the references used: `THIRD_PARTY.md`. Sega Bass Fishing is a
trademark and copyright of SEGA; this project is not affiliated with SEGA.
