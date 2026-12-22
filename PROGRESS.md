# PROGRESS.md: the plan and the current stage

Public-facing status and plan. A session reads only **Current stage**:
`sed -n '/^## Current stage/,/^## Goal/p' PROGRESS.md`. Finished work:
`docs/HISTORY.md`. Plans for big work: `docs/plans/`. Findings: TECHNICAL.md.

## Current stage

Keep this section under ~3 KB: one hand-over, open bugs, next. At the end
of every task rewrite the Hand-over block (CLAUDE.md "How to work" 1); the
old one goes to the end of `docs/HISTORY.md`. "continue" after a `/clear`
means: do its **Next**.

**Hand-over (2026-12-22, thirty-sixth): start here.**
Branch **`main`**, pushed, core603 too. **core603's two lines merged** (`c9dfa95`):
GitHub's `tile_wait` and `real3d_pingpong` (off here) with the colour offsets
and `photo_sides` of the last task. Get Bass before and after: RAM, sound and
pictures byte-equal, a game to 4200 and the attract to 4600; core's tests
pass. The app on the phone is the build before the merge (the same picture).
Cab603 has taken this core too, its recordings accepted. Not done: the Windows and Linux packages are older.
**Next**: Reel603's own regression runs (ROADMAP 1 item 6): a
`tools/dev/regress.sh` as Cab603's (`../Cab603/tools/dev/regress.sh`, ours;
`core/tools/dev/regress_compare.py` compares): scripted runs into fishing
(CLAUDE.md's `$P`), arcade and Clear water, RAM and pictures against a
recording in `ref/regress/` (not in git), the runs side by side; and the
`JIT_RACE` in `core603.conf` for `jit_exact.sh`, which should also take a
build folder (TECHNICAL 15m). First: `cat ../Cab603/tools/dev/regress.sh
core603.conf`.
**To take: core603's new renderer** (from Cab603, 2026-12-22), after the regression runs
below, recorded on the present core, so that they show what the bump changes.
core603 `bd49da3` (its `main`, pushed; released in Cab603 v0.2.0) has the renderer's
new effects. How each works, costs and is switched: `core/docs/TECHNICAL.md` 5h-5o after
the bump (before it: `../Cab603/core/docs/TECHNICAL.md`); the `M3_*` switches to try them on a
`.pic`: `../Cab603/.claude/skills/video-debug/SKILL.md`.
- **Comes with the bump**: 3D resolution (5i), ambient occlusion (5j, off), two frames in
  work (5l, faster), HDR (5m, off), Settings' Quality and Back to the title with "Quit?" (5o).
- **Asks for the game's code**: live shadows (5k: `Scene::shadow`, `mark_caster`, in
  `SceneExtras::built`); the game's own picture rows in Quality (`GameRows::set_quality`,
  `quality_is`, `keep_quality`, `restore_quality`); an engine slider (`BoardHooks::engine_samples`).
  Cab603's: `src/games/daytona/race_extras.*`, `src/games/cab_rows.*`.
- **Changed**: bloom is off by default and at every Quality level (the maintainer).
- **Here**: this game's program compiles against it unchanged (built in a scratch folder; not
  run, no picture looked at). To look at: ambient occlusion with the water, weeds and the
  HUD's 3D; bloom now off for new players, though its glow was tuned here (TECHNICAL's "Bloom
  was wrong here"): the maintainer's to say whether this game keeps it on; whether
  Water belongs in Quality; `bloom_help`-like words for the new rows (`ui::ProgramText`).

**Waits on the user**: the mouse rod in the hand (its speed: `MOUSE_REACH` in `reel_cabinet.cpp`); the title's movement (`motion`, `ripple`, `sway` in `reel_backdrop.cpp`); how Clear and Enhanced water and the fish look in play (numbers at the top of `reel_water.cpp` and `reel_bass.cpp`; all fish show all the time, the arcade shows each now and then); Android with a pad (`adb install -r build-android-app/reel603.apk`, a
game, the recompiler's speed; the log by Wi-Fi debugging, `adb pair` /
`adb connect`, while the pad holds the USB port); the MIR "out of range"
warnings in the app's `log.txt` (the PC's too?) can be looked at then;
`Reel603-win64.zip` on a real Windows PC and the Linux package on the SER8.
**Open, small**: menu music without the front end's fade (TECHNICAL 15h); the six arcade settings are not read back from the EEPROM after a game (TECHNICAL 15g); the window does not reach fishing with the headless `RACE` presses (TECHNICAL 15i); `core/tools/dev/jit_exact.sh` wants a
`JIT_RACE` in `core603.conf` (TECHNICAL 15d); Supermodel does not start a game from our pad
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
