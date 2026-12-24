<!-- Pictures and clips live on the `media` branch, so main holds no part of the game -->
<div align="center">

# Reel603

### Sega Bass Fishing, recompiled for the modern PC

**Get Bass: Sega Bass Fishing**, the 1997 Sega Model 3 arcade game, running natively at any resolution,<br>
in true widescreen, through a modern Vulkan renderer.

[![Download](https://img.shields.io/badge/download-early%20release-e8352b?style=for-the-badge&logo=github)](https://github.com/robotdevl1/Reel603/releases)
[![Cab603](https://img.shields.io/badge/sister%20project-Cab603-1d4f91?style=for-the-badge&logo=github&logoColor=white)](https://github.com/robotdevl1/Cab603)
[![Ko-fi](https://img.shields.io/badge/support-Ko--fi-ff5e5b?style=for-the-badge&logo=kofi&logoColor=white)](https://ko-fi.com/robotdevl1)

![Linux](https://img.shields.io/badge/Linux-x64-333?logo=linux&logoColor=white)
![Windows](https://img.shields.io/badge/Windows-10%20%2F%2011-0078d4?logo=windows&logoColor=white)
![Vulkan](https://img.shields.io/badge/Vulkan-1.3-a41e22?logo=vulkan&logoColor=white)
![SDL3](https://img.shields.io/badge/SDL-3-1d4f91)
![License](https://img.shields.io/badge/license-MIT-3da639)

<img src="https://github.com/robotdevl1/Reel603/raw/media/hero-catch.gif" alt="A bass takes the lure at the LODGE, is fought to the boat and weighed: BIG ONE!" width="820">

</div>

---

## Not an emulator

Reel603 **recompiles** the arcade game's PowerPC program into native code on
your machine, and runs it inside a model of the Model 3 board written from
scratch. What was compiled is kept, so later starts have it ready. The
picture comes from a new Vulkan renderer, not a copy of the Real3D chip. You
get the arcade's own fish, physics and sound, drawn the way a PC game is
drawn:

<table>
<tr>
<td width="50%"><img src="https://github.com/robotdevl1/Reel603/raw/media/cast.gif" alt="Casting from the shore at the LODGE"></td>
<td width="50%"><img src="https://github.com/robotdevl1/Reel603/raw/media/underwater.gif" alt="Bass following the lure under water"></td>
</tr>
<tr>
<td align="center"><sub><b>The cast</b>, with Enhanced water</sub></td>
<td align="center"><sub><b>Under water</b>: they are following. Keep reeling.</sub></td>
</tr>
</table>

- 🖥️ **Any resolution, any shape.** From 4:3 up to 32:9: the lake goes on at the sides, the text and gauges stay in the middle.
- ✨ **Smooth motion** at your monitor's refresh rate, MSAA, per-pixel lighting, a bloom tuned for the sun on the lake, optional ambient occlusion and HDR, an optional CRT look (scanlines, Trinitron or JVC style, a curved screen, down to the arcade's 384 lines), and textures that no longer shimmer. The 3D's resolution (50-200%) is its own setting: the gauges and menus stay sharp. One **Quality** setting, Lowest to Highest, picks the rest for your machine.
- 🌊 **Water you can see into.** Keep the arcade's, or clear it and watch the real bass swim below.
- 🔊 **The real sound hardware.** The sound board runs as it does in the arcade.
- 🎣 **Pad, keyboard or mouse.** With the mouse rod, the mouse is the rod: left button casts, right button reels.
- 🎨 **A proper front end**, with the game's logo, letters and lures drawn from your own ROM.

<p align="center">
<img src="https://github.com/robotdevl1/Reel603/raw/media/ultrawide-32x9.jpg" alt="Landing a bass in 32:9 super-ultrawide" width="100%"><br>
<sub>32:9 with no stretching: you simply see more of the lake.</sub>
</p>

## Three kinds of water

**Settings > Water** picks how the lake looks. The fishing is the arcade's in all three.

<table>
<tr>
<td width="33%"><img src="https://github.com/robotdevl1/Reel603/raw/media/water-arcade.jpg" alt="Arcade water"></td>
<td width="33%"><img src="https://github.com/robotdevl1/Reel603/raw/media/water-clear.jpg" alt="Clear water"></td>
<td width="33%"><img src="https://github.com/robotdevl1/Reel603/raw/media/water-enhanced.jpg" alt="Enhanced water"></td>
</tr>
<tr>
<td align="center"><sub><b>Arcade</b>: as the cabinet draws it, with dark shapes for the fish</sub></td>
<td align="center"><sub><b>Clear</b>: a clearer surface, the real bass below it, and a longer view under water</sub></td>
<td align="center"><sub><b>Enhanced</b>: Clear, with moving ripples, reflections that bend with them and the sun's glints</sub></td>
</tr>
</table>

**Settings > Shadows** (off at first): the angler and all on the boat cast live shadows on it.

In Clear and Enhanced the bass you see are the ones the game is keeping
track of, where it has them. Cast accordingly.

## Pick your spot

<p align="center">
<img src="https://github.com/robotdevl1/Reel603/raw/media/lodge.jpg" width="32%" alt="The LODGE">
<img src="https://github.com/robotdevl1/Reel603/raw/media/cape.jpg" width="32%" alt="The CAPE">
<img src="https://github.com/robotdevl1/Reel603/raw/media/inlet.jpg" width="32%" alt="The INLET">
</p>

**LODGE**, **CAPE** and **INLET** are open from the start. There is a fourth
place on the lake, for those who clear the others. Finding out what
lives there is up to you.

---

## Get playing

**1. Bring your own ROMs.** Reel603 contains **no part of the game**. You need your own copy of MAME's set:

| Zip | What it is |
|---|---|
| `getbassur.zip` | **Get Bass: Sega Bass Fishing (Upright)**: English and Japanese text, your choice in the menu |

**2. Download it** for Linux, Windows or Android from the
[releases page](https://github.com/robotdevl1/Reel603/releases), unpack it and
put your zip in its `roms/` folder (on Android, choose it on the ROMs screen).
These are **very early releases**: the game should be playable, but there will be bugs.

<details>
<summary><b>Or build it yourself</b></summary>

On Linux, with CMake, Ninja, a C++20
compiler, Python 3, git, SDL3, a Vulkan 1.3 driver and `glslc` (shaderc):

```sh
git clone --recursive https://github.com/robotdevl1/Reel603
cd Reel603
mkdir -p roms && cp /path/to/getbassur.zip roms/
./build.sh
build/reel603                    # fullscreen; --size 1280x720 for a window
```

You can also build without the zip and give it to the program on its ROMs
screen, or drop it on the window.

</details>

**3. Go fishing.** The first start makes the menu's logo, letters and picture
from your ROMs, on your machine, which can take a minute. Press **Play**, then
**cast** (Z, or A on a pad): on this cabinet the cast button starts the game too.

<details>
<summary><b>Windows, Android and portable Linux packages</b></summary>

All three are built on Linux:

```sh
tools/build_ubuntu24.sh                  # any Linux (glibc 2.38+), in a container: dist/Reel603.tar.gz
core/tools/build_windows.sh --package    # Windows 10/11, cross-compiled with MinGW-w64: dist/Reel603-win64.zip
core/tools/build_android.sh --app        # Android (ARM64, a game pad): build-android-app/reel603.apk
```

Each package is checked for game data before it is made. Put your zip in the
package's `roms/`, or give it on the ROMs screen.

</details>

<details>
<summary><b>In LaunchBox, Steam or another front end</b></summary>

Start Reel603 once by itself, so it makes the game from your zip. Then add
the program with these parameters:

```
--game getbassur --no-menu
```

The game starts without the main menu, and Esc quits back to the front end.
Leave out `--no-menu` to keep the menus.

</details>

The menus wear the game's own look: the big yellow-to-red letters of its
BIG BASS RANKING, a row of its nine lures, and a bass from its own tutorial
drawn again at your window's size, with the lake's light moving overhead.
All of it is made from your ROMs the first time the program starts.

<table>
<tr>
<td width="50%"><img src="https://github.com/robotdevl1/Reel603/raw/media/title.jpg" alt="Reel603's title screen"></td>
<td width="50%"><img src="https://github.com/robotdevl1/Reel603/raw/media/settings.jpg" alt="Settings, with the Water row"></td>
</tr>
</table>

<details>
<summary><b>Controls</b></summary>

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
| Pause menu | Esc | Start (hold) |

You can change all of these in the menu under **Controls**: select one and
press the key or button you want (Esc cancels, Delete unbinds).

With the mouse rod on, the rod stays where the mouse leaves it; press M
again to put it back in the middle and free the mouse. The pause menu frees
the mouse too, and hands it back when you resume.

**Game options** in the menu has the cabinet's own settings: English or
Japanese text, free play, difficulty, and the game and continue times. Changes
made to them in the arcade's own test menu (F2) are kept too.

</details>

<details>
<summary><b>Status and reporting problems</b></summary>

Reel603 is still being worked on. `PROGRESS.md` has the plan and what is
still open.

Some parts have not been tried on real hardware yet, and reports are
very welcome:
- **Windows:** tested under Wine, not yet on a real Windows PC.
- **Android:** an early build. It starts and runs on a phone; playing it
  with a pad has not been tested yet.
- **HDR:** built, but not yet seen on an HDR screen.

If something looks wrong, press **F12**: the picture is saved in
`save/shots/`, ready to attach to an issue.

</details>

---

## 💖 Support the project

Reel603 is a one-person project: reverse engineering, a recompiler and a
renderer, all to bring the Model 3 cabinets home. It is free, and it always
will be. It shares its Model 3 board,
[core603](https://github.com/robotdevl1/core603), with
[Cab603](https://github.com/robotdevl1/Cab603) (Daytona USA 2 and Scud Race
Plus), so what makes one better usually helps the other.

If it has put a smile on your face, you can **buy me a coffee on Ko-fi**.
Every one helps buy the hardware to test on.

<p align="center">
<a href="https://ko-fi.com/robotdevl1"><img src="https://storage.ko-fi.com/cdn/kofi2.png?v=3" alt="Buy me a coffee at ko-fi.com" height="40"></a>
</p>

Free ways to help count too: a ⭐ on the repo, a bug report, or a picture of
your biggest bass.

## Credits and legal

Reel603's own code is under the MIT licence (`LICENSE`). Third-party code and
the references used are listed in `THIRD_PARTY.md`.

The board is written from how the hardware behaves, with MAME (BSD-3-Clause;
the parts adapted are credited) and Supermodel (GPL-3; read and run for
comparison only, never copied) as references, and the game's program is
studied with our own tools.

**This project contains no part of the game.** The program reads your own
ROMs on your machine and makes everything it needs from them there,
including the translated program code. Do not share the ROMs or the files
made from them.

<sub>Sega Bass Fishing and Get Bass are trademarks and copyright of SEGA. Reel603 is an
unofficial fan project, not affiliated with or endorsed by SEGA. The pictures
and clips show Reel603 running the developer's own ROMs.</sub>
