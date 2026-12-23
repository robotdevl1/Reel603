# PROGRESS.md: the plan and the current stage

Public-facing status and plan. A session reads only **Current stage**:
`sed -n '/^## Current stage/,/^## Goal/p' PROGRESS.md`. Finished work:
`docs/HISTORY.md`. Plans for big work: `docs/plans/`. Findings: TECHNICAL.md.

## Current stage

Keep this section under ~3 KB: one hand-over, open bugs, next. At the end
of every task rewrite the Hand-over block (CLAUDE.md "How to work" 1); the
old one goes to the end of `docs/HISTORY.md`. "continue" after a `/clear`
means: do its **Next**.

**Hand-over (2026-12-23, thirty-eighth): start here.**
Branch **`main`**, and `core/`'s `main` (merged with GitHub's, one fix on top): both **pushed** 2026-12-23.
**core603's new renderer is taken** (3D resolution, ambient occlusion, HDR, two frames in
work, Quality), with **bloom on by default** here (the maintainer; TECHNICAL 14). The
regression runs caught core's glass rule taking the trees' reflections off the lake: put
right in core ("solid texels under glass", core TECHNICAL 5), recorded again (15o).
Ambient occlusion looked at on three pictures of the lake (cast, pier, under water): clean.
**The GitHub page** is in Cab603's format: `README.md`, its pictures on the local branch
**`media`** (worktree `../Reel603-media`), pushed too (push core603's `main` before this `main`). No release exists, so the page says to build it.
**The folder was renamed** from `SegaBassNative` to `Reel603`; the old path is a link, to be
removed once no session or terminal uses it. Noted in Cab603, Siren603 and core603;
`../core603` has three commits of Siren603's to merge with GitHub's `main`.
Not done: the Windows and Linux packages are older; Cab603 to take core's fix at its next bump.
**Next**: the menu font's white edge pixels (below, Open). First: `grep -n '^// ' src/reel/reel_font.cpp`,
then a zoomed picture of `data/getbassur/`'s font and of a menu.
**After it, of the new renderer** (Cab603's: `src/games/daytona/race_extras.*`, `src/games/cab_rows.*`):
live shadows for the angler and the boat (`Scene::shadow`, `mark_caster`; core TECHNICAL 5k);
whether Water belongs in Quality (`GameRows::set_quality`).

**Waits on the user**: the mouse rod in the hand (its speed: `MOUSE_REACH` in `reel_cabinet.cpp`); the title's movement (`motion`, `ripple`, `sway` in `reel_backdrop.cpp`); how Clear and Enhanced water and the fish look in play (numbers at the top of `reel_water.cpp` and `reel_bass.cpp`; all fish show all the time, the arcade shows each now and then); Android with a pad (`adb install -r build-android-app/reel603.apk`, a
game, the recompiler's speed; the log by Wi-Fi debugging, `adb pair` /
`adb connect`, while the pad holds the USB port); the MIR "out of range"
warnings in the app's `log.txt` (the PC's too?) can be looked at then;
`Reel603-win64.zip` on a real Windows PC and the Linux package on the SER8.
**Open: the menu font has white pixels on its edges** and looks untidy (the maintainer, 2026-12-23; their guess: the cutout of the letters, `reel_font.cpp`; not looked into yet).
**Open, small**: menu music without the front end's fade (TECHNICAL 15h); the six arcade settings are not read back from the EEPROM after a game (TECHNICAL 15g); the window does not reach fishing with the headless `RACE` presses (TECHNICAL 15i); Supermodel does not start a game from our pad
presses (TECHNICAL 14).

## Goal

Get Bass: Sega Bass Fishing (Model 3 Step 1.0, `getbassur`) running natively
on Linux, built by the player from their own zip, with a modern Vulkan
renderer (any resolution, widescreen), SDL3 for window, sound and controls,
and a portable build made in the Ubuntu 24.04 container
(`tools/build_ubuntu24.sh`, docker). Our own code only (CLAUDE.md).

## The plan (stages; each ends with docs updated and a commit)

0. **Set-up** (done): repo, docs, git identity, MAME reference running.
1. **ROMs**: `core/tools/romtool.py`: identify chips by CRC, write `data/` as the
   board sees it: `crom.bin` (fixed 8 MB at `0xFF800000`), `crom_bank.bin`
   (banked CROM0-2), `vrom.bin` (interleaved video ROM), `snd_prog.bin`
   (68000), `snd_samples.bin`.
2. **CPU**: our own PowerPC 603e interpreter (integer, FPU, MMU-less BAT
   view, exceptions, decrementer, time base) + disassembler; a unit test
   against known instruction results.
3. **Board** (headless): memory map, IRQ controller, MPC106 PCI config, the
   53C810 SCRIPTS used as the Real3D's DMA, Real3D DMA/status, JTAG TAP ID,
   93C46 EEPROM, RTC 72421, backup RAM, 315-5649 I/O, sound UART (stubbed
   until stage 6), tile generator RAM. `bass_headless` runs the program;
   compared against MAME's trace until it reaches the WARNING screen.
4. **2D**: the tile generator (4 layers, palette, priority) drawn in
   software for headless shots (equal to MAME), then the SDL3 window with a
   Vulkan presenter.
5. **3D**: Real3D: culling RAM scene graph, viewports, matrices, models in
   polygon RAM/VROM, texture RAM and its formats; drawn with Vulkan at any
   resolution; widescreen by widening the viewports' frustums. Attract mode
   matches MAME's snapshots (allowing for the better renderer).
   **= a booting game.**
6. **Sound**: 68000 (Musashi from upstream, MIT) + 2 SCSPs (our code after
   MAME's `scsp.cpp`, BSD-3) with DSP; MIDI link from the main board.
7. **Controls** (done 2026-12-01, to try by hand): the rod (reel, rod sway
   X/Y, cast), buttons, coin/start/test/service, mapped to gamepad, mouse
   and keyboard, rebindable in the menu; settings saved.
8. **Speed**: a static recompiler PPC -> C++ for the program's code, the
   interpreter kept as the fallback (as in SmashTVNative). **On hold**: the
   interpreter runs at full speed and a build-time translation could not
   be shared (see Decisions); the user decides.
9. **Package**: `tools/build_ubuntu24.sh` -> `dist/Reel603/` + tar.gz; an Esc
   menu (video, audio, controls), widescreen HUD placement.

## Decisions and why

- **Sharing** (2026-12-01, the user asked): the program itself holds no
  part of the game (the interpreter reads the ROMs at run time, as MAME
  does); only `data/` and `logo.png` in today's package come from the
  ROMs. Moving the ROM import into the program makes a package that can
  be shared, the player adding only their zip. A build-time static
  recompiler would put translated Sega code in the binary (not
  shareable), and the interpreter already runs at full speed here, so the
  recompiler (stage 8) looks unnecessary (our recommendation; the user
  decides); if a slow machine ever needs more speed, a run-time JIT keeps
  sharing possible.

- **Own code only, no snicolast lineage** (user): `../Daytona2Native` and
  `../ScudRaceNative` (snicolast-based) are not used, not even as layout.
- **MAME is the reference we adapt from** (BSD-3, compatible with MIT);
  **Supermodel is read and run only** (GPL-3 would bind our code).
- **Interpreter before recompiler**: the interpreter is the oracle for the
  recompiler and the fallback for code the recompiler misses; booting the
  game first finds the board's problems without translation in the way.
  66 MHz of PPC is within an interpreter's reach on this PC.
- **The renderer is high-level**: the Real3D's scene graph is read and drawn
  by Vulkan at the window's resolution, not rasterised in software; that is
  what makes widescreen and high resolutions possible.

## Open problems

- The 3D look against a reference (the user's eye or Supermodel by hand):
  fog strength, the castle stage, the boat washed over for ~0.6 s after
  the camera comes up from underwater (TECHNICAL.md 8).

- The arcade's INPUT TEST screen draws its lines squashed together (rows
  ~8 px apart; the TEST MENU itself is spaced normally). Not compared with
  MAME yet: may be ours (tile generator) or the game's.
- EEPROM bytes 0x35-0x37 (2A 7D DE, after the analog calibration): use
  unknown.
