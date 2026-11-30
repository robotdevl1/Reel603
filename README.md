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

## Build (when ready)

```
mkdir -p roms && cp /path/to/getbassur.zip roms/bass.zip
./build.sh
./SegaBass
```

## Credits and licences

This project's own code is under the MIT licence (`LICENSE`). Third-party
code and the references used: `THIRD_PARTY.md`. Sega Bass Fishing is a
trademark and copyright of SEGA; this project is not affiliated with SEGA.
