# PROGRESS.md: the plan and the current stage

Public-facing status and plan. A session reads only **Current stage**:
`sed -n '/^## Current stage/,/^## Goal/p' PROGRESS.md`. Finished work:
`docs/HISTORY.md`. Plans for big work: `docs/plans/`. Findings: TECHNICAL.md.

## Current stage

Keep this section under ~3 KB: one hand-over, open bugs, next. At the end
of every task rewrite the Hand-over block (CLAUDE.md "How to work" 1); the
old one goes to the end of `docs/HISTORY.md`. "continue" after a `/clear`
means: do its **Next**.

**Hand-over (2026-12-21, second): start here.**
Branch **`core-split`** (not pushed). Phase 3 **step 2, the gate: state
and 2D done** (TECHNICAL 15b). The two RAM bytes were the headless clocks
(old 2025-12-01, core 2000-01-01; the game's year and month); with
`--rtc 1764590400` the core's RAM at 6000 equals the baseline byte for
byte. The 2D: the only difference is the lure banner, which the old build
cuts to "SHA" (its stencil column; the core is right, TECHNICAL 4).
**Next**: the gate's **3D look** (CORE_SPLIT phase 3 item 2): game frames
3300-6000 (old darker, saturated, mountains; core hazier, trees) and the
attract's water swirl (1500-4000, 8500-9000). Decide per difference which
one MAME / Supermodel back (skills `mame-reference`, `supermodel-reference`;
TECHNICAL 8, 14 for the old renderer's Bass work), then port what is
right into core603 (`core/src/core/video/`) or accept the core's.
Commands in TECHNICAL 15b (always `--rtc 1764590400` on the core).
Then `check-exact` (poll skip, recompiler) closes the gate.
**Open, small**: Supermodel does not start a game from our pad presses
(TECHNICAL 14); the area card repeated at the sides in 16:9.

## Goal/p' PROGRESS.md`. Finished work:
`docs/HISTORY.md`. Plans for big work: `docs/plans/`. Findings: TECHNICAL.md.

## Current stage

Keep this section under ~3 KB: one hand-over, open bugs, next. At the end
of every task rewrite the Hand-over block (CLAUDE.md "How to work" 1); the
old one goes to the end of `docs/HISTORY.md`. "continue" after a `/clear`
means: do its **Next**.

**Hand-over (2026-12-20, second): start here.**
Branch `main`. Just done: the user chose a shared core (ROADMAP 0,
option 3): Cab603's game-independent half becomes its own repo, Cab603
keeps the racing games, this project the fishing game; Android with a
game controller only. The plan: `docs/plans/CORE_SPLIT.md` (phases 0-5).
**Waits on the user**: the core's name and this project's new name
(working names core603 / Reel603), CORE_SPLIT phase 0 items 1-2.
**Next** (once named): CORE_SPLIT phase 0 (baselines: Cab603's
`tools/dev/regress.sh` current; this project's `bass_headless` kept as
`build-old/` with its attract and a scripted game recorded), then phase 1
in `../Cab603` on a branch `core-split`, a step per session.
**Not before phase 3**: ROADMAP 3.1 (Water setting) would be redone on
the core. **Open, small**: Supermodel does not start a game from our pad
presses (TECHNICAL 14); the area card repeated at the sides in 16:9.

## Goal/p' PROGRESS.md`. Finished work:
`docs/HISTORY.md`. Plans for big work: `docs/plans/`. Findings: TECHNICAL.md.

## Current stage

Keep this section under ~3 KB: one hand-over, open bugs, next. At the end
of every task rewrite the Hand-over block (CLAUDE.md "How to work" 1); the
old one goes to the end of `docs/HISTORY.md`. "continue" after a `/clear`
means: do its **Next**.

**Hand-over (2026-12-20): start here.**
Branch `main`. Just done: the docs restructured after Cab603's (short
CLAUDE.md, `.claude/rules/` per area, `.claude/skills/`, this block,
`docs/HISTORY.md`); the look compared with Supermodel (captured headless
through `tools/dev/vpad.py`), MAME and the PC port's footage
(TECHNICAL 14); the plan written: `docs/plans/ROADMAP.md`.
**Waits on the user** (asked 2026-12-20):
1. One core or two (ROADMAP 0): Bass on Cab603's core (recommended) or
   Cab603's pieces ported here.
2. The new name (ROADMAP 4; Reel603 suggested).
**Next** (needs neither): ROADMAP 3.1, Settings > Water: Arcade / Clear,
then 3.2, the study of fish under the surface in the cast view. First
commands: TECHNICAL 14 "What is under the water"; `BASS_SKIP_TEX=009230`
on the cast frame (coin 2000, cast 2100/2400/2700, cast 3600-3630, shot 4200).
**Open, small**: Supermodel does not start a game from our pad presses
(TECHNICAL 14); the area card repeated at the sides in 16:9; INPUT TEST
rows squashed (Open problems).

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
