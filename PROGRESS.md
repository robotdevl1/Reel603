# PROGRESS.md: the plan and the current stage

Public-facing status and plan. A session reads only **Current stage**:
`sed -n '/^## Current stage/,/^## Goal/p' PROGRESS.md`. Finished work:
`docs/HISTORY.md`. Plans for big work: `docs/plans/`. Findings: TECHNICAL.md.

## Current stage

Keep this section under ~3 KB: one hand-over, open bugs, next. At the end
of every task rewrite the Hand-over block (CLAUDE.md "How to work" 1); the
old one goes to the end of `docs/HISTORY.md`. "continue" after a `/clear`
means: do its **Next**.

**Hand-over (2026-12-21, eighth): start here.**
Branch **`main`** (pushed; `core-split` fast-forwarded into `main`
here, in core603 and in Cab603 on 2026-12-21, all three on GitHub: work
goes on `main`; the old `core-split` branches can be deleted). CORE_SPLIT phase 3 item **4 is
done** (TECHNICAL 15i): reel603 imports the zip by itself (byte-equal);
`tools/build_ubuntu24.sh` now packs **Reel603** (shareable, no game data,
checked: `dist/Reel603.tar.gz`); `core/tools/build_windows.sh --package`
makes `dist/Reel603-win64.zip`, checked under Wine with `win_check.sh
all` (33 of 33 same). Found and fixed: the Windows build needed MinGW's
DLLs and the Linux one libstdc++ (`cmake/reel603.cmake` links them in).
MSAA, bloom, filter, smoothing and the recompiler are on by default and
were checked in the package. core603 on its `core-split`: ffa6661
(`ui::ActionState` without SDL), a1b881c (`--help` lists a game's own
keys; `LINUX_BUILD` for `win_check.sh`), d40606d, now core603's `main`;
`core/` bumped here and in Cab603 (its ctest and `regress.sh` PASSED,
55375d5).
**Next**: phase 3 item **5**, Android: the template filled (app id, name,
icon), controller only, checked on the Pixel 3 with the recompiler (plan:
`docs/plans/CORE_SPLIT.md` phase 3 item 5). First: `ls core/tools/
../Cab603/android 2>/dev/null | head`; `grep -n 'ANDROID\|android' ../Cab603/core603.conf ../Cab603/CLAUDE.md | head`.
**Waits on the user**: trying
`Reel603-win64.zip` on a real Windows PC and the Linux package on the
SER8.
**Open, small**: menu music without the front end's fade (TECHNICAL 15h); the six arcade settings are not read back from the EEPROM after a game (TECHNICAL 15g); no mouse rod (old `M`) in reel603 (TECHNICAL 15f); the window does not reach fishing with the headless `RACE` presses (TECHNICAL 15i); `core/tools/dev/jit_exact.sh` wants `build/` and
`JIT_RACE` (TECHNICAL 15d); Supermodel does not start a game from our pad
presses (TECHNICAL 14); the area card repeated at the sides in 16:9.

## Goal

Get Bass: Sega Bass Fishing (Model 3 Step 1.0, `getbassur`) running natively
on Linux, built by the player from their own zip, with a modern Vulkan
renderer (any resolution, widescreen), SDL3 for window, sound and controls,
and a portable build made in the Ubuntu 24.04 container
(`tools/build_ubuntu24.sh`, docker). Our own code only (CLAUDE.md).

## The plan (stages; each ends with docs updated and a commit)

0. **Set-up** (done): repo, docs, git identity, MAME reference running.
1. **ROMs**: `tools/romtool.py`: identify chips by CRC, write `data/` as the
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
9. **Package**: `tools/build_ubuntu24.sh` -> `dist/SegaBass/` + tar.gz; an Esc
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
