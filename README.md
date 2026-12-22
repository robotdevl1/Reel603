# Reel603

(formerly SegaBassNative.) A native port of **Get Bass: Sega Bass Fishing** (Sega Model 3, 1997)
for Linux, Windows and Android, in progress. The game's PowerPC program runs natively inside a model of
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
missing. The Model 3 board itself is [core603](https://github.com/robotdevl1/core603),
the core Reel603 shares with Cab603, a submodule: clone with `--recursive`
(`build.sh` fetches it if you did not).

```
mkdir -p roms && cp /path/to/getbassur.zip roms/
./build.sh
build/reel603         # build/reel603 --size 1280x720 for a window
```

Or build without the ROMs, and give the program your zip on its ROMs
screen. The first start makes the menu's logo, letters and picture from
the game (a few seconds).

Packages:

```
tools/build_ubuntu24.sh                  # any Linux (glibc 2.38+), in a container: dist/Reel603.tar.gz
core/tools/build_windows.sh --package    # Windows, cross-compiled with MinGW-w64: dist/Reel603-win64.zip
core/tools/build_android.sh --app        # Android (ARM64, a game pad): build-android-app/reel603.apk
```

They hold no part of the game (each build checks it): the player puts
their own zip in the package's `roms/` and the program makes its data
from it at the first start.

## The menu

The game opens on its own front end: the logo over a picture from the
game's own tutorial (a bass taking a lure, drawn at the window's size and
shape, with the light of the lake's surface, from the game's own texture,
moving overhead, and the fish, reeds and rocks rippling gently;
made from your ROMs at the first start) and a row of the game's nine
lures (its ranking's icons) above PRESS START BUTTON, with a piece of the game's own
music played by its sound board. The menus are written in the game's own
big yellow-to-red letters, those of its BIG BASS RANKING (also made from
your ROMs at the first start; lower case as smaller capitals, and the
signs it lacks, such as arrows, brackets and `- : / ?`, drawn in its
style), in the ranking's colours too (its blue-to-red title bar, its gold).
**Play**
boots the arcade board; **Game options** has the arcade board's own
settings: region (English or Japanese text), free play, difficulty and
the game and continue times; **Settings** has fullscreen, widescreen, a frame
counter, the water (Arcade; Clear: a clearer surface with
the real bass swimming below it, and you see further under water; or
Enhanced: Clear with moving ripples, reflections that bend with them and the
sun's glints), the volume and the menu's music (saved in `save/settings.ini`);
**Controls** lists every input with its key and gamepad button: select
one and press the key or button you want (Esc cancels, Delete unbinds,
"Reset to defaults" puts them back). In the game, **Esc** (or the
pad's Start) opens the pause menu: resume, settings, back to the menu or
quit. `--no-menu` goes straight to the game, Esc then quits (for LaunchBox,
Steam or another front end: `reel603 --game getbassur --no-menu`; started
from another folder, it finds its games beside the program). After **Play** the arcade
board's boot (a black screen on the cabinet) runs as fast as the machine
can.

## Controls (the defaults; change them in the menu)

| | Keyboard | Gamepad |
|---|---|---|
| Rod | arrow keys | left stick |
| Reel | Space | right trigger |
| Cast | Z | A |
| Select | X | B |
| Lure stick | arrow keys | right stick |
| Start (= cast) / coin | 1 / 5 | A / Back |
| Test / service | F2 / F3 | |
| Widescreen on/off | F9 | |
| Fullscreen | F11, Alt+Enter | |
| Mouse rod on/off | M: the mouse moves the rod, left button casts, right button reels | |
| Picture of the screen | F12 (saved in `save/shots/`) | |
| Pause menu | Esc | Start |

On the Upright cabinet the cast button starts a game; the start keys
press it too.

With the mouse rod on, the rod stays where the mouse leaves it; press M
again to put it back in the middle and free the mouse. The pause menu frees
the mouse too, and hands it back when you resume.

The picture is drawn at your screen's resolution; widescreen (default)
shows more of the 3D world at the sides, the text and gauges stay in the
4:3 middle.

## Credits and licences

This project's own code is under the MIT licence (`LICENSE`). Third-party
code and the references used: `THIRD_PARTY.md`. Sega Bass Fishing is a
trademark and copyright of SEGA; this project is not affiliated with SEGA.
