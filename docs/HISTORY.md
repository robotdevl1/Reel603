# HISTORY.md: what was done, stage by stage

Moved out of PROGRESS.md on 2026-12-20 so a session reads only the current
stage. Newest at the end; a finished hand-over block is appended here.


**Stage 0 (2026-11-30): set-up.**
- Repo `SegaBassNative` (git, local, as robotdevl1), MIT `LICENSE`, docs.
- `roms/bass.zip` identified as MAME's `getbassur` (TECHNICAL.md 1).
- `ref/mame-src`: sparse clone of MAME 0.289 (Model 3, PPC, 68000, SCSP,
  53C810 sources); `ref/roms` makes MAME accept the zip; `tools/mame/shots.lua`
  takes snapshots. **MAME runs the game**: warning screen, SEGA logo, the
  lake, the bass, PRESS START (TECHNICAL.md 7).
- Supermodel (GPL-3) noted as a read/run-only reference.

**Stage 1 (2026-11-30): ROMs.**
- `tools/romtool.py` writes `data/` (TECHNICAL.md 1a). Checked: the reset
  vector `0xFFF00100` disassembles as sensible PowerPC (the boot code loads
  "SEGA"/"M3" signatures and the MPC106 config ports); the 68000 program's
  vectors are SP 0x2000, PC 0x600120 (its ROM is at 0x600000). VROM order
  not yet checked (needs textures: stage 5).

**Stages 2 and 3 (2026-11-30): CPU and board; the game boots headless.**
- `src/cpu/ppc.*`: our PowerPC 603e interpreter (integer, FPU, string and
  multiple, SPRs, BATs stored, decrementer, time base at bus/4, external /
  decrementer / sc / program / FP-unavailable exceptions; no MMU
  translation: TECHNICAL.md 5). Disassembly: MAME's `unidasm`.
- `src/board/`: memory map, IRQ controller, MPC106 config, 53C810 SCRIPTS
  subset (memory move, INT, jump/call/return) feeding the Real3D DMA,
  Real3D memories and texture uploads, JTAG ID codes, 93C46 EEPROM, RTC,
  315-5649 I/O, the UART's sound IRQ timer (no sound board yet);
  `src/video/tilegen.*` draws the 2D layers in software.
- `build/bass_headless` (TECHNICAL.md 6): 600 frames in 6.6 s (faster than
  real time, interpreter only). **Seen**: frame ~400 the WARNING screen as
  in MAME; from ~1500 "PRESS START BUTTON / CREDITS 9" over the sky (a tile
  layer); 3D frames submitted every frame (not drawn yet). No unknown
  instruction; the only unmapped accesses are the comm-board probe at
  `0xC0000000` (absent on Step 1.0, as in MAME).
- `tools/mame/trace.lua`: MAME's main-CPU trace without a window.

**Stage 5, first light (2026-11-30): the Real3D drawn by our Vulkan renderer.**
- `src/video/scene.*` walks the scene (viewports, nodes, matrices, LOD
  lists, models in polygon RAM/VROM) into view-space triangles with
  per-vertex lighting; `src/video/vk_renderer.*` (Vulkan 1.3, dynamic
  rendering) draws below-layers, the 3D by viewport priority, above-layers
  into an offscreen picture of any size; texture sheets uploaded raw and
  decoded in `shaders/model.frag` (TECHNICAL.md 8).
- `bass_headless --gpu WxH [--wide]` reads the picture back to PNG.
  **Seen** at 992x768: the water and SEGA logo, the lake with the house,
  the boat and angler, the underwater scene, all like MAME's snapshots;
  at 1280x720 `--wide` the 3D and the sky fill 16:9, the text stays 4:3.
  Not yet compared pixel by pixel; textures with every format not checked.

**Stage 4 (2026-11-30): the game in a window.**
- `src/main.cpp` -> `SegaBass`: SDL3 window (fullscreen by default,
  `--windowed`, `--size WxH`), the Vulkan renderer on its swapchain (FIFO),
  game frames at 57.52 Hz from real time, keyboard / gamepad / mouse
  (TECHNICAL.md 9, README), F9 widescreen, F11 fullscreen; EEPROM and
  backup RAM in `save/`. `./build.sh` unpacks the zip and builds.
- **Measured**: 99.9% of arcade speed at 960x540 on this laptop (Intel
  HD 620, interpreter only).
- **Seen** (headless, coin at 2000, start at 2100/2400): the lake select
  screen, then fishing with the HUD (line out, timer, total weight, lure
  name, Japanese hint text). Not yet tried by hand in the window.
- The ~9 display-list ends per frame: one routine (pc 0x896BC) ends each
  DMA batch with a write to 0x88; the last is in vblank. We now build the
  scene once per video frame, after it (TECHNICAL.md 8).

**Stage 9, first part (2026-11-30): the portable build.**
- `tools/build_ubuntu24.sh`: Ubuntu 24.04 image `segabass-build:ubuntu24.04`
  (docker here), SDL3 fetched and linked statically, C++ runtime static,
  -> `dist/SegaBass/` (program, `data/`, `sega-bass.sh`, `PLAY.txt`) and
  `dist/SegaBass.tar.gz` (38 MB; 40 MB on 2026-12-02). Needs glibc 2.38+ and a Vulkan 1.3
  driver. Checked: the package runs here from its folder at full speed.
  Not yet tried on the Bazzite PC.

**Stage 6, first part (2026-11-30): sound.**
- `src/sound/scsp.*` (our SCSP: slots, envelopes, LFOs, FM, timers and
  interrupts, MIDI in/out, DMA, effects DSP) and `src/sound/sound_board.*`
  (68000 = Musashi, fetched at a pinned commit and built with our
  `src/sound/musashi/m68kconf.h`; the 68000 map; the MIDI link at 31250
  baud). The sound board runs a line at a time beside the main CPU;
  `SegaBass` plays it through SDL3 audio (queue kept under ~120 ms).
- **Checked** headless (`--wav`): silence until ~22 s, then sound for as
  long as the attract runs (the SEGA logo is where the music starts).
  **Not checked**: by ear; the level looks low (peaks ~4,500 of 32,767):
  compare with `mame -wavwrite`.
- Speed: with sound the window runs at 98.8% of arcade speed at 960x540
  on this laptop (Intel HD 620; measured with nothing else running; an
  earlier 79.5% was with MAME alongside). Little headroom: the
  interpreter is the main cost (stage 8), the sound board ~15%.
- Package rebuilt with sound and the fixes (`dist/SegaBass.tar.gz`); runs
  here at 99.9%.

**START, resolved (2026-11-30).** On the Upright the game starts with the
**cast** button (IN2 bit 0): MAME's run showed it too (its start presses
did nothing; the select screen came after its cast presses). `SegaBass`'s
start keys now press cast as well. Found on the way and fixed:
- **53C810 single step**: the game steps its SCRIPTS one memory move per
  interrupt (its handler 0x89820 checks DSP advanced by 12); we ran the
  whole script at once. Fixed as MAME (any DCNTL start = one instruction +
  the single-step interrupt; DSTAT read clears ISTAT bit 0). This also
  fixed the **black jetty** (texture uploads were cut short).
- Headless runs now repeat exactly (the RTC is fixed; `BASS_RTC=0` for
  the host clock).
- **Checked**: coin, cast -> the select screen (orange 2D background,
  photos, map, countdown 09..00), cast again -> "AREA 1 LODGE", then
  fishing with the jetty textured; MAME agrees.

**Front end (2026-12-01): menus, logo, menu music.** (TECHNICAL.md 11a, 13)
- `src/ui/`: title screen, main menu, Settings, Controls, Credits and the
  pause menu over the game; keyboard, gamepad, mouse; settings saved in
  `save/settings.ini`. Drawn by a new UI pipeline in our Vulkan renderer
  (atlas text in Outfit via stb_truetype, rounded panels from distance
  fields, eased animations) over an animated lake-at-sunrise background
  from a shader (placeholder art, ours).
- The logo is cut from the attract mode's title screen (tile layers 1 and
  2) into `data/logo.png` by `bass_headless --extract-logo`, run by
  `./build.sh`; the package carries it.
- Music: the sound commands logged (`A0 10 nn` = music nn); the sound
  board plays any piece alone (`SoundBoard::play_track`). All 64 numbers
  rendered; 15 long pieces. Track 18 (the darkest, least percussive by
  measurement) is the default menu music; 10 pieces offered in Settings.
- **Checked**: every screen in `bass_headless --menu-shots` PNGs at
  1920x1080 (and the pause menu over frame 3000); `SegaBass` opens, plays
  the menu, quits cleanly; settings survive `--windowed`. **Not checked**:
  the music by ear (is 18 relaxing?), the menus by hand with a pad, the
  speed on the SER8 (aimed at; ~33 fps at 1080p on this laptop's HD 620).

**Game options: English and free play (2026-12-01).** (TECHNICAL.md 3c)
- The board's settings are in its EEPROM (layout, CRC-16 found in the
  program). Country 1-3 gives the game's own English text; coin setting
  27 is free play. A new "Game options" screen sets region, free play,
  difficulty, game/continue time and attract sound; written into the
  EEPROM when the game starts. Defaults: export (English), free play.
- Fixed the 93C46 model (as MAME's): settings changed in the arcade test
  menu were never saved.
- **Checked**: USA/export/Australia attract in English; USA against MAME;
  from a blank save folder `SegaBass` ends with export + free play in the
  EEPROM; booting it shows FREE PLAY, cast starts a game, area select and
  HUD in English; first-boot EEPROM and attract frames unchanged by the
  fix. **Not checked**: by hand in the window; USA's weight units; event
  and tournament modes (left out of the menu).

**Controls fixed, rebinding, fast boot (2026-12-01).** (TECHNICAL.md 3a, 5, 9, 13)
- The user's report from Bazzite: "the controls seem to be pressing RIGHT
  constantly", and a long wait after Play. Found: **the analog inputs
  never reached the I/O chip**: the game saw 0x80 on every channel (rod
  and stick frozen, the reel turning at half speed all the time). Fixed.
- Every cabinet input can be bound to a key and a gamepad input in the
  Controls screen (now a scrolling list); saved in `settings.ini`.
- The boot (nothing on screen until frame ~440, two 2.5 s delay loops) is
  fast-forwarded: Play -> SEGA logo 2.9 s here (was
  ~7.6 s); the CPU runs count-down delay loops in one step (exact).
- **Checked**: INPUT TEST values; the rod moves the area-select cursor
  both ways; RAM and sound identical with the loop skip off; the Controls
  screen (scroll, capture, bound) in menu shots; bindings with spaces and
  refused keys survive save/load; SDL resolves every default name. **Not
  checked**: by hand with a gamepad (the Bazzite PC), stick capture with a
  real pad.

**Controls on the game's calibration; first boot no longer hangs (2026-12-01).** (TECHNICAL.md 3a, 9)
- The user on Bazzite: the pad works now, but the cast area still drifts
  right, the lures cycle, and with the cast out "Winding Opposite" with
  nothing pressed; the first boot froze black (quit and restart worked).
- Found: the game measures each analog control against a calibration in
  its EEPROM (bytes 0x26-0x34: rod X centre 0x52, reel stopped at 0x75,
  stick X centre 0x85...), not against 0x80. Our controls are now placed
  on it. The first boot's reboot hung in the boot ROM (PCI state kept by
  reset()); fixed, and the boot runs through a power-on.
- The boot's progress bar removed (user: fussy); the boot is black.
- **Checked**: idle play holds still (area, lures, view); a cast (14.7 m)
  and reeling in; a first boot from an empty save to the attract (3.6 s);
  RAM identical with the loop skip off. **Not checked**: by hand with the
  pad; rod Y's direction against the real cabinet (the cast button alone
  casts here).

**The catch screen's split text fixed (2026-12-01).** (TECHNICAL.md 4)
- The user saw the catch screen's panels split to the screen's edges. A
  catch scripted headless (910 g bass) showed why: the game turns a
  layer's line scroll on with bit 15 of its scroll register only while it
  animates ("Fish!!", the lure banner), then leaves the last table behind;
  we (as MAME) applied the table always, doubled. Now the table is used
  only with bit 15 on, its value as the line's X scroll.
- **Checked** in GPU shots, 4:3 and 16:9: the catch screen (AVERAGE /
  WEIGHT 910 g), TIME IS UP !!, Fish!!, the lure banner all whole and in
  place; attract unchanged; the logo the same. **Not checked**: by hand;
  the stencil mask's bit order (every mask seen is all ones): since
  2026-12-15 bit 15 = the leftmost column, as Cab603 found on Daytona 2 and
  Scud (still never visible on Bass; TECHNICAL.md 4).

**Water you can see into; lighting and fog (2026-12-01).** (TECHNICAL.md 8)
- The user: the water surface is opaque, so with a surface lure the camera
  looks down at nothing; buildings dark (the castle stage worst), underwater
  nearly black.
- Found: the lake's surface is two meshes, one opaque facing down (for
  views from below) and one translucent facing up; we culled no back
  faces, so the opaque one covered everything. Now back faces are culled
  (face normal in the polygon header; double-sided kept). Also: lighting
  used the vertex bytes as normals on flat polygons, turned normals the
  inverse way, and had the sun's z the wrong way round (from MAME): sunlit
  walls were drawn shaded. Fog (per viewport, per polygon light modifier),
  6-bit translucency, the discard bits and the texture-alpha rule added.
- `SegaBass --press/--shot-at` and F12: pictures of the real window.
- **Checked** in the window (1280x720 widescreen) and GPU shots: water
  see-through from above with the reflection; a Floating Minnow with bass
  seen below it; the lodge sunlit; underwater blue-green with depth;
  models solid. **Not checked**: the castle stage; a reference picture
  (Supermodel's window cannot be captured here); the fog's strength; the
  pale boat for ~0.6 s after the cut from underwater (TECHNICAL.md 8).

## Next, as written on 2026-12-02 (superseded by PROGRESS.md)

Where it stands (2026-12-02, `72c3319` pushed): the game boots fast from
the menu, plays at full speed with sound, English text and free play; the
water can be seen into, the 3D is lit and fogged as the game asks; the
package in `dist/` is built from `72c3319`.

1. **The user tries it by hand** on the Bazzite PC / SER8 (the package in
   `dist/`, built from `72c3319`): play with a gamepad, a first boot from an
   empty save, rebinding with a pad; the castle stage and underwater by
   eye (fog strength, darkness), the catch screen's text.
2. **A shareable package** (~a day): the program imports the player's zip
   itself (romtool in C++ with an inflate library such as miniz, CRC
   checks, a `roms/` folder or SDL's file dialog), takes the logo at first
   run behind a wait screen, and the package then holds none of the game;
   see Decisions. Waiting for the user's go.
3. **Stage 8 (recompiler)**: the user decides; our recommendation is to
   drop it (Decisions).
4. **Sound**: the level against MAME's (`-wavwrite`); the user picks the
   menu's default music by ear (track 18 now).
5. **Compare play with MAME** frame by frame, past the attract mode and
   the first screens.
6. **Game options unchecked in play**: USA's weight units; event and
   tournament modes (left out of the menu).
7. **Front end**: real background art for the shader placeholder; the
   menus' speed on the SER8 (~33 fps at 1080p on this laptop's HD 620).
8. **Small**: see Open problems.

## Hand-over 2026-12-20 (first, superseded the same day)
Docs restructured after Cab603's; the look compared with Supermodel, MAME
and the PC port (TECHNICAL 14); ROADMAP written; asked the user: one core
or two, and a new name. Answer: a shared core (CORE_SPLIT.md).

## Hand-over 2026-12-20 (second, superseded the same day)
The shared core chosen and planned (CORE_SPLIT.md); waited on names.
Names given: core603, Reel603.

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

**Hand-over (2026-12-20, third): start here.**
Branch `main`. The user chose a shared core: Cab603's game-independent
half becomes **core603**, this project becomes **Reel603** on it (the
rename itself in CORE_SPLIT phase 3); Android controller-only. Plan:
`docs/plans/CORE_SPLIT.md`. Phase 0's Bass part done: `build-old/` and
`ref/baseline/` (CORE_SPLIT phase 0 item 4).
**Next: the work moves to `../Cab603`** (its `local/HANDOVER.md` hand-over
says what): phase 0's regress check there, then phase 1, a step per
session. **This folder is next used in phase 3** (Bass on the core);
nothing to do here until then, unless the user asks.
**Open, small**: Supermodel does not start a game from our pad presses
(TECHNICAL 14); the area card repeated at the sides in 16:9.

## Hand-over 2026-12-21 (first)
Branch **`core-split`** (not pushed). Core split **phase 3 step 1 done**
(TECHNICAL 15a): getbassur runs on core603 in `reel603_headless`
(`src/reel/`, `cmake/reel603.cmake`, `core603.conf`, `tools/romsets.json`;
build: `cmake -S . -B build-core -G Ninja -DREEL_CORE=ON && ninja -C
build-core reel603_headless`, core603 the submodule `core/`; ROMs:
`python3 core/tools/romtool.py roms/bass.zip`). core603 got the
MPC106 on Step 1.x and `HeadlessGame::press` (1598e5a..2371bae, pushed;
Cab603 regress PASSED against it); `core/` pinned to 2371bae.
Attract and the game run; RAM at 6000 two bytes off; the 3D look differs.
**Next**: phase 3 **step 2, the gate** (CORE_SPLIT "Phase 3" item 2): the
two RAM bytes (0x12E1E3, 0x12E4DB: find the first frame they part,
`--dump-ram` both builds at a few frames; skill `study-routine` for who
writes them), then the 3D look (haze, the far mountains; old renderer's
Bass work in TECHNICAL 8 / 14 against the core's `vk_renderer`). Compare
commands in TECHNICAL 15a.

## Hand-over 2026-12-21 (second)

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

**Hand-over (2026-12-21, third): start here.**
Branch **`core-split`** (not pushed). Phase 3 **step 2, the gate, is
passed** (TECHNICAL 15b-15d). The 3D: the old build's "mountains" behind
the lodge were the billboard forest it loses in the game (the core,
Supermodel and the old build's own attract show it): the core is right;
the attract's swirl kept; nothing ported. HOW TO PLAY's water is too
bright in both (core 117,157,173, Supermodel 84,114,123): ROADMAP 3.1.
`check-exact`: poll skip, recompiler (whole run, block by block, across a
power on) all exact.
**Next**: CORE_SPLIT phase 3 item 3, **Bass's module** for the window
program: inputs (cast IN2 bit 0; rod / reel / stick on the calibration),
bindings, Game options in the EEPROM (TECHNICAL 3c), fast boot, logo,
the SCSP jukebox. Start from `src/reel/` (`reel::Module`, its window
hooks empty) and Cab603's `GameModule` (`../Cab603/src/`); the old
program's parts in `src/ui/`, `src/main.cpp`. Plan it first (plan mode).
**Open, small**: `core/tools/dev/jit_exact.sh` wants `build/` and
`JIT_RACE` (TECHNICAL 15d); Supermodel does not start a game from our pad
presses (TECHNICAL 14); the area card repeated at the sides in 16:9.

**Hand-over (2026-12-21, fourth): start here.**
Branch **`core-split`** (not pushed). CORE_SPLIT phase 3 item 3 is
**planned** (`docs/plans/CORE_SPLIT.md`, sub-steps 3a-3d) and **3a is
done**: the core's controls were racing only; core603 `f3892d8` (pushed,
branch `core-split`) lets a game hand its own actions
(`GameModule::actions()` / `cabinet()`, core TECHNICAL 2g; TECHNICAL 15e).
Cab603 unchanged (tests, `regress.sh` PASSED, window checked); `core/`
bumped here and in Cab603 (its `core-split`, 83d67d9, not pushed).
**Next**: item **3b**: Bass's table (old `src/ui/bindings.cpp`) and its
`cabinet` (old `apply()` in `src/main.cpp`, analog through
`src/reel/bass_eeprom.h set_analog`) in `src/reel/`; the window program
`reel603` (`src/reel_main.cpp` as `../Cab603/src/main.cpp`, a target in
`cmake/reel603.cmake`); `booted` = frame 435. First: `grep -n
'core603_ui\|add_executable(cab603' ../Cab603/CMakeLists.txt` for the
window's libraries; then `timeout 60 build-core/reel603 --windowed --size
960x540` (keys and pad into a game, the Controls page).

**Hand-over (2026-12-21, fifth): start here.**
Branch **`core-split`** (not pushed). CORE_SPLIT phase 3 item **3b is
done** (TECHNICAL 15f): `build-core/reel603`, the game in a window on
core603 (`src/reel_main.cpp`); Bass's 15 actions and its cabinet in
`src/reel/reel_cabinet.cpp` (switches in `cabinet()`, the analog placed on
the EEPROM's calibration in `inputs()` on the game thread); `booted` =
frame 435. Checked by keys in the window: coin, cast, area choice, fishing
at the LODGE, rod and reel; the Controls page. Not checked: a pad.
**Next**: item **3c**, Game options: `GameLines` (region, free play,
difficulty, game and continue time, attract sound, coin setting, menu
track: old `src/ui/settings.h`), `GameRows` `Slot::Arcade`, written in
`eeprom_in` (TECHNICAL 3c) under a mutex as Cab603's `arcade_settings`
(plan: `docs/plans/CORE_SPLIT.md` 3c). First: `grep -rn 'arcade_settings'
../Cab603/src/games | head`; `grep -n 'GameSettings\|EE_' src/board/model3.h`.

**Hand-over (2026-12-21, sixth): start here.**
Branch **`core-split`** (not pushed). CORE_SPLIT phase 3 item **3c is
done** (TECHNICAL 15g): reel603's Game options page (difficulty, game and
continue time, free play, region, attract sound) and Settings' Menu music,
in settings.ini (`src/reel/reel_settings.*`, `reel_rows.*`), written into
the EEPROM in `eeprom_in`; a first start gets the game's defaults first
(the module's `BoardHooks`, `single_if_new`). Checked in the window: fresh
save -> Export + FREE PLAY; free play off + USA by keys -> settings.ini,
EEPROM, FBI screen. Not checked: the Menu music row, a pad.
**Next**: item **3d**, logo, title and the menu's music
(`set_arcade_look`, logo frame 4680, the tile logo: old `src/ui/logo.cpp`;
the menu track through a second `m3::SoundBoard` and `put_audio` as Cab603's
`music()` if two can share Musashi, TECHNICAL 6; plan:
`docs/plans/CORE_SPLIT.md` 3d). First: `grep -n 'set_arcade_look\|music(' ../Cab603/src/games/cab_module.cpp | head`;
`grep -n '^###' TECHNICAL.md | grep -i 'logo\|music\|6'`.

**Hand-over (2026-12-21, seventh): start here.**
Branch **`core-split`** (not pushed). CORE_SPLIT phase 3 item **3d is
done** (TECHNICAL 15h): reel603 makes Get Bass's logo in PREPARE (equal
to the old `data/logo.png`; `src/reel/reel_look.*` on core603's new
`ArcadeLook::tile_logo`) and plays Settings' Menu music in the menus (a
second sound board, `reel_module.cpp`). Found and fixed in core603: the
shared 68000 core had no lock across threads (a silent menu music once);
core603 **c63fa38** on its `core-split` (Cab603's `regress.sh` PASSED
against it), `core/` bumped. Found: since 3c the headless baseline needs
`M3_NEW_EEPROM=1` (TECHNICAL 15b, 15h); with it RAM equal.
Then (user, 2026-12-21): the GitHub repo **renamed Reel603** and made
**public** after a check of the whole history (no ROM material, nothing
naming the user); core603 c63fa38 and both branches here pushed; Cab603's
`core/` bumped to c63fa38 on its local `core-split` (0240ada, not pushed:
that branch was never on GitHub). The local folder was SegaBassNative until 2026-12-23 (now `Reel603`).
**Next**: phase 3 item **4**, what reel603 has from the core for free:
the import and the shareable package, threads, smoothing, MSAA /
filtering / bloom, Windows (plan: `docs/plans/CORE_SPLIT.md` phase 3
item 4). First: `ls core/tools/ ../Cab603/tools/`; `grep -n 'package\|import' ../Cab603/CLAUDE.md | head`.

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

**Hand-over (2026-12-21, ninth): start here.**
Branch **`main`** (not pushed). CORE_SPLIT phase 3 item **5 built, not
yet run on a phone** (TECHNICAL 15j): `src/reel/android/` fills the
core's app template (id `org.reel603.app`, `Reel603Activity`, the name,
our own leaping-bass icon from `tools/dev/make_icon.py`);
`core603.conf` names it (`ANDROID_DIR`); CMake makes `libmain.so` on
Android (`REEL_CORE` on by default there). `core/tools/build_android.sh
--app` -> `build-android-app/reel603.apk` (2.8 MB, no game data,
checked with `aapt2`); without `--app` the ARM64 `reel603_headless`.
**On the Pixel 3** it installs, imports the pushed zip, makes the logo
and shows the title (TECHNICAL 15j). The pad check is put off (user,
2026-12-21: the pad connects by USB, so not with the laptop at once; and
it is not at hand).
**Next**: phase 4 (CORE_SPLIT), first ROADMAP 2: the title screen and
menus from the game's own assets, step 1 (a `.pic` dump of a frame and
`--from-3d`; Cab603's `pic_tilemap.py` / `pic_font.py`). First: `sed -n
'/^## 2\./,/^## 3\./p' docs/plans/ROADMAP.md`; `grep -n 'pic\b\|from-3d'
../Cab603/TECHNICAL.md | head`; `ls core/tools/dev/ | grep pic`.
**Waits on the user**: Android with a pad (`adb install -r
build-android-app/reel603.apk`, a game, the recompiler's speed; the log
by Wi-Fi debugging, `adb pair` / `adb connect`, while the pad holds the
USB port); the MIR "out of range" warnings in the app's `log.txt` (the
PC's too?) can be looked at then.
**Waits on the user** also: `Reel603-win64.zip` on a real Windows PC and
the Linux package on the SER8.

**Hand-over (2026-12-21, tenth): start here.**
Branch **`main`** (not pushed). ROADMAP 2 step 1 **done** (TECHNICAL 13
"The attract's title screen is 2D"): core603's `--dump-3d` / `--from-3d`
and `pic_tilemap.py` work on Get Bass unchanged (no code change). Found:
the title's lake and boat are **tile layer 2**, a 496x384 bitmap (the 3D
is only the sun's flare), so it cannot be redrawn wide from 3D; ROADMAP 2
step 3 rewritten (a 3D attract moment, the user's choice). The title's
text ("PRESS START BUTTON", "CREDITS") is laid-out strings, not a font.
**Next**: ROADMAP 2 step 2, the game's letter font in tile RAM for core's
`ArcadeLook::font_base` (`core/src/core/ui/game_font.h`: an 8x16 ASCII
font, tile word HI|(c+0x60) / |0x8000). Look first at the ranking's name entry after a game (user's idea: it shows
the whole alphabet), and the test menu:
`build-core/reel603_headless --save out/pic/s --frames 900 --no-sound
--press 600-610:test --shot 900 --gpu 640x480 --dump-3d --out out/tm`, then
`python3 core/tools/dev/pic_tilemap.py out/tm/f00900.pic | awk '$1!=1' |
head`, `core/tools/dev/pic_font.py F.pic out/f.ppm BASE`. Then the HUD
and HOW TO PLAY fonts.
**Waits on the user**: which attract moment for the title picture (step
3); Android with a pad (`adb install -r build-android-app/reel603.apk`, a
game, the recompiler's speed; the log by Wi-Fi debugging, `adb pair` /
`adb connect`, while the pad holds the USB port); the MIR "out of range"
warnings in the app's `log.txt` (the PC's too?) can be looked at then.
**Waits on the user** also: `Reel603-win64.zip` on a real Windows PC and
the Linux package on the SER8.

**Hand-over (2026-12-21, eleventh): start here.**
Branch **`main`** (not pushed; core603 `79461be` committed in `core/`, not
pushed, Cab603's `core/` not bumped). ROADMAP 2 step 1 done, and step 3
**built**: the menus' title picture is the tutorial's frame 10816 (the
bass taking the lure), mirrored, its blue backdrop painted with the game's
own caustic texture, gradient, shafts and motes (user's choice, mock-up J2;
`src/reel/reel_backdrop.*`, TECHNICAL 13 "The title picture built"; core
TECHNICAL 2r: `title_mirror`, `title_finish`, the logo run past the
logo's frame). Checked: headless `--arcade-pieces`, the window's PREPARE,
title and main menu; Cab603's titles, fonts byte-equal against this core.
Left (ROADMAP 2 step 3): the checkered strip on the core's title screen,
weed-tip fringes, a moving backdrop.
**Next**: ROADMAP 2 step 2, the game's letter font in tile RAM for core's
`ArcadeLook::font_base` (`core/src/core/ui/game_font.h`: an 8x16 ASCII
font, tile word HI|(c+0x60) / |0x8000). Look first at the ranking's name entry after a game (user's idea: it shows
the whole alphabet), and the test menu:
`build-core/reel603_headless --save out/pic/s --frames 900 --no-sound
--press 600-610:test --shot 900 --gpu 640x480 --dump-3d --out out/tm`, then
`python3 core/tools/dev/pic_tilemap.py out/tm/f00900.pic | awk '$1!=1' |
head`, `core/tools/dev/pic_font.py F.pic out/f.ppm BASE`. Then the HUD
and HOW TO PLAY's English captions (frame 14800, TECHNICAL 13).
**Waits on the user**: Android with a pad (`adb install -r build-android-app/reel603.apk`, a
game, the recompiler's speed; the log by Wi-Fi debugging, `adb pair` /
`adb connect`, while the pad holds the USB port); the MIR "out of range"
warnings in the app's `log.txt` (the PC's too?) can be looked at then.
**Waits on the user** also: `Reel603-win64.zip` on a real Windows PC and
the Linux package on the SER8.

**Hand-over (2026-12-21, twelfth): start here.**
Branch **`main`** (not pushed; core603 `79461be` committed in `core/`, not
pushed, Cab603's `core/` not bumped). ROADMAP 2 step 3's title picture is
built (TECHNICAL 13 "The title picture built"). Step 2 **looked at**
(TECHNICAL 13 "The game has no letter font"): Get Bass keeps no outlined
letter font in tile RAM. The HUD, PRESS START and the attract's BIG BASS
RANKING are pictures (runs of tiles, per-row blocks); the only ASCII font
is the test menu's plain 8x8 one (tile word = code, no outline). Added
to ROADMAP 2 step 3 (user's idea): the checkered strip on the core's
title screen replaced by small alternating lures, cut from the ranking's
lure icons (frames ~7500, ~15300).
**Next, waits on the user**: which font for the menus. (A, proposed) the
test font, with a black outline drawn by our code and set at 8x16; a core
hook in `ArcadeLook` to cut a game's font its own way
(`core/src/core/ui/game_font.*`); every character, plainer. (B) the
ranking's big initials from the name entry after a ranked game: never
reached headless (a scripted catch), capitals only. (C) keep the core's
own font and do the lure strip first (ROADMAP 2 step 3).
Look first: `build-core/reel603_headless --save out/pic/s --frames 900
--no-sound --press 600-610:test --shot 900 --gpu 640x480 --dump-3d --out
out/tm`; `pic_tilemap.py`.
**Waits on the user** also: Android with a pad (`adb install -r build-android-app/reel603.apk`, a
game, the recompiler's speed; the log by Wi-Fi debugging, `adb pair` /
`adb connect`, while the pad holds the USB port); the MIR "out of range"
warnings in the app's `log.txt` (the PC's too?) can be looked at then;
`Reel603-win64.zip` on a real Windows PC and the Linux package on the SER8.

**Hand-over (2026-12-21, thirteenth): start here.**
Branch **`main`** (not pushed; core603 `7bf0cba` in `core/`, not pushed,
Cab603's `core/` not bumped). **Font, ROADMAP 2 step 2**: the user chose
(B) the BIG BASS RANKING's big initials. Found (TECHNICAL 13 "The
ranking's letters made to show the whole set"): the ranking is in backup
SRAM; written there at frame 7000 (core's new debug `M3_BACKUP_POKE`),
the attract's scroll (~7400-7800) shows all 41 characters (A-Z, 0-9,
& # ! . space), the same on every machine. Nothing built yet.
**Next, waits on the user**: agree the plan in ROADMAP 2 step 2 (a-d:
core `ArcadeLook` gains `font_step` / `font_cut` and a font with its own
cell size and full colour; Reel603 cuts the rows and adds the missing
characters in the same style) and decide: the game's yellow-red ramp
kept or a tinted white; lower case as capitals. Then build it (plan mode
first, CLAUDE.md 6). Proof run: the poke string as in TECHNICAL 13
(entry i the triple i mod 14), `--frames 7850 --shot 7480,7600,7720,7800`.
Also: lure strip idea (ROADMAP 2 step 3) from the ranking's lure icons.
**Waits on the user** also: Android with a pad (`adb install -r build-android-app/reel603.apk`, a
game, the recompiler's speed; the log by Wi-Fi debugging, `adb pair` /
`adb connect`, while the pad holds the USB port); the MIR "out of range"
warnings in the app's `log.txt` (the PC's too?) can be looked at then;
`Reel603-win64.zip` on a real Windows PC and the Linux package on the SER8.

**Hand-over (2026-12-21, fourteenth): start here.**
Branch **`main`** (not pushed; core603 `7bf0cba` in `core/`, not pushed,
Cab603's `core/` not bumped). **Font, ROADMAP 2 step 2**: the BIG BASS
RANKING's big letters (user's choice), all 41 shown by writing the
ranking in backup SRAM at frame 7000 (TECHNICAL 13 "The ranking's letters
made to show the whole set"). The plan (ROADMAP 2 step 2, a-d) is
**agreed**: the game's yellow-to-red letters kept, menu colours to go
with them (mock-ups first); our own glyphs only for what is needed
(paths, sliders, `?`), lower case as small capitals.
**Next**: build step a (core `ArcadeLook` `font_step` / `font_cut`) and
b (a font with its own cell size, full colour) in plan mode first
(CLAUDE.md 6), in `core/` (`src/core/ui/arcade_look.h`, `game_font.*`,
`logo.cpp` `run_to_logo`, `canvas.cpp`, `run.cpp`, `prepare.cpp`), with
Cab603's fonts byte-equal (`cd ../Cab603`, build against `-DCORE_DIR`
this core, its regress). First commands: `grep -n 'GAME_GLYPH\|GAME_FONT'
core/src/core/ui/canvas.cpp`; the proof run in TECHNICAL 13 to measure a
letter's cell. Then c (Reel603's cut and glyphs), the colour mock-ups.
Also: lure strip idea (ROADMAP 2 step 3) from the ranking's lure icons.

**Hand-over (2026-12-21, fifteenth): start here.**
Branch **`main`** (not pushed; core603 bumped to `7157b78`, the font hook, in
`core/`, not pushed; Cab603's `core/` not bumped). **Font, ROADMAP 2 step
2 a + b built**: core603's `ArcadeLook` takes a game's own font
(`font_step` / `font_cut` on the logo's run; its cell, full colour,
letters of their own widths, the user's choice; core docs/TECHNICAL 2j),
Cab603 byte-equal (pieces, menus, tests, regress). Reel603's
`src/reel/reel_font.*` pokes the ranking at 7000 and cuts the 14 rows at
7372 + 8n from tile layer 1 (TECHNICAL 13 "The ranking's letters cut on
the logo's run"); the menus now draw in the game's letters.
**Next**: step c in `src/reel/reel_font.cpp`: our own glyphs in the
ranking's style (black outline, the yellow-orange-red ramp sampled from a
cut letter) for `[ = ]` (sliders), `◀ ▶ ↑ ↓ ·` (codes 0x8E 0x8F 0x81-0x83),
`- : / \ ( ) ' , ? % + _ ~` and lower case as small capitals (~75% high
on the baseline), `GAME_MISSING` 0x84; then `logo_version` raised so
players' fonts are made again; then the colour mock-ups (TECHNICAL 13's
"Left" list: 4:3 labels cut, Controls' label into its key, every text
yellow-red). First commands: `build-core/reel603_headless --arcade-pieces
out/arc --gpu 960x540 --no-sound`, `magick out/arc/font.png -background
'#3060a0' -flatten -scale 200% out/font_view.png`; menu shots as in
TECHNICAL 13. Also: lure strip idea (ROADMAP 2 step 3).

**Hand-over (2026-12-21, sixteenth): start here.**
Branch **`main`** (not pushed; core603 at `7157b78` in `core/`, not
pushed; no core change this time). **Font step 2c built**
(`src/reel/reel_font.cpp` `finish_font`; TECHNICAL 13 "Our glyphs in the
ranking's style"): lower case as small capitals cut from the capitals,
our signs `[ ] | = - _ + : ; , ' " / \ ( ) < > ? % ~ *`, arrows, `·`,
`GAME_MISSING`, painted with the ramp read from the cut 'I';
`logo_version` 2 (the window remade its font). Checked in the window at
16:9 (menus, Settings slider, Controls, Credits); not at 4:3 or in pause.
**Next**: the menus' colour and layout mock-ups for the user (TECHNICAL
13 "The ranking's letters cut", **Left**: 4:3 labels cut, Controls'
"CAST - START A GAME" into its key, every text yellow-red, the selected
row only by its bar; colours to go with the ranking's: ROADMAP 2 step 2
"Agreed"). Mock-ups as pictures first, nothing built until the user
chooses. First commands: menu shots with `M3_UI_SCRIPT="4:Return,6:Down,7:Return"
M3_UI_SHOTS=8.5 timeout 20 build-core/reel603 --size 1920x1080
--unthrottled --shot-dir out/ui/c` (and `--size 1440x1080` for 4:3).
Also: lure strip idea (ROADMAP 2 step 3).

**Hand-over (2026-12-21, seventeenth): start here.**
Branch **`main`** (not pushed; core603 at `7157b78` in `core/`, not
pushed; no core change: the mock-ups' patch was reverted). **Menu
mock-ups made** (TECHNICAL 13 "The menus' colour and layout mock-ups";
the sheet `out/ui/menu_mockups.png`, the patch `out/ui/menu_mock.patch`
with `M3_MOCK=1..3`, `M3_MOCK_LAYOUT=1`): the ranking's colours measured
(band 0000FF..FF0000, teal 39FFCE..08A531, gold EFA510); A teal edges +
blue-purple bar, B teal + green bar, C gold edges + purple bar, all with
the ranking's band in place of the chequered strip; layout L: one label
size a page (Settings the rows' size, Controls the hints' size, wider
label room).
**Next** (waits on the user's choice of A / B / C and L): build it in
core's `frontend.cpp` (`AMBER` edges, `BARS`, the band in
`draw_arcade_menu`, label sizes in `draw_game_rows`) as a game's choice
through `ui::ArcadeLook` (core names no game; Cab603 keeps its chequered
look byte-equal: its regress), then bump `core/`. Does the "Menu colour"
setting stay? (ask). Also: lure strip idea (ROADMAP 2 step 3).

**Hand-over (2026-12-21, eighteenth): start here.**
Branch **`main`** (not pushed; core603 at `af70bc8` in `core/`, not
pushed). **The menus' colours built** (user's choice C; TECHNICAL 13
"The menus' colour and layout mock-ups"; core docs/TECHNICAL 2k): core's
`ArcadeLook::menu_band` / `menu_edge` / `menu_bar_l` / `menu_bar_r` /
`menu_labels_small`; Reel603 the ranking's blue-purple-red band, gold
lines, a purple bar, every label at the smaller size, no Menu colour
row, the page name's black box a pill. The title picture **not
mirrored** now (user). Checked in the window at 16:9 and 4:3 (title,
main menu, Settings, Game options, Controls); core603_tests pass; not
checked: the pause over a game, Android, Cab603 against this core (it
sets no `menu_*`: its paths unchanged by reading; its regress not run).
**Next**: the title screen's chequered strip -> a strip of the game's
lures (ROADMAP 2 step 3, the user's idea): find the ranking's lure
icons (tile layers at frame ~7850 from a new save: `reel603_headless
--shot 7850 --gpu 992x768`), mock-ups first.

**Hand-over (2026-12-21, nineteenth): start here.**
Branch **`main`** (not pushed; core603 at `af70bc8` in `core/`, not
pushed). **The ranking's lure icons found** (TECHNICAL 13 "The ranking's
lure icons"): nine lures, the ranking entry's +4 high byte in backup
SRAM; in tile layer 1 at x 240-311 of a row; `font_step` now also gives
entry i the lure i mod 9, so all nine pass by frame 7436 on the font's
run (font.png byte-equal). Mock-ups of the title's strip of lures
(chequered rows replaced; real window shot at 1920x1080): A bare at
1.5x, B a black band with gold lines, C the ranking's band with gold
lines, D bare at 2x, every other lure turned. Made by a throw-away
script (not kept; the scratchpad's `mk/mock.py`).
**Next**: when the user has chosen (A-D or a change), build it (ROADMAP
2 step 3): core's `ArcadeLook` gains a strip hook (a game picture cut on
the logo's run, as `font_cut`, saved beside `font.png`, drawn in place
of the chequered rows in `frontend.cpp` ~1757); Reel603's cut in
`src/reel/reel_font.cpp` (rows at 7372 + 8n carry lure (49 - n) mod 9;
x 240-311, y 132-163 of layer 1); raise `logo_version`.

**Hand-over (2026-12-21, twentieth): start here.**
Branch **`main`** (not pushed; core603 at `543db6a` in `core/`, not
pushed). **The title's strip of lures built** (user's choice D; TECHNICAL
13 "The ranking's lure icons", core docs/TECHNICAL 2l): core's
`GameFont::strip` / `strip.png` / `ArcadeLook::strip_k`, drawn in place
of the chequered band; Reel603's `font_cut` cuts the nine lures from the
ranking's rows and lays them out (alternating kinds, every other one
turned, 2x at 1080 lines); `logo_version` 3. Checked in the window at
1920x1080, 960x540 and 1024x768 (the pieces remade on start);
core603_tests pass; font.png byte-equal. Not checked: Android, Cab603
against this core (it makes no strip: its band unchanged by reading; its
regress not run).
**Next**: ROADMAP 2 step 4 (menus in that look: what is left of it) or
the "Left" of step 3 (the faint blue round the weeds' tips; a moving
backdrop): ask the user which.

**Hand-over (2026-12-22, twenty-first): start here.**
Branch **`main`** (not pushed; core603 at `fd0ef9e` in `core/`, not
pushed). **The rest of the menus in the look** (ROADMAP 2 step 4, done;
TECHNICAL 13 "The rest of the menus in the look", core docs/TECHNICAL
2m): the first start's ROMs screen in the ranking's colours, not Cab603's
chequers; racing words gone (`ProgramText::resume_help` / `arcade_help` /
`controls_help`); ROMs' label whole; the pause's foot darker. Checked in
the window at 1920x1080, 1440x1080 and 960x540, a first start included;
core603_tests pass. Not checked: the pause during fishing, Android,
Windows, Cab603 against this core (its regress not run).
**Next**: the "Left" of ROADMAP 2 step 3 (the faint blue round the
weeds' tips on the title picture: `src/reel/reel_backdrop.cpp`; then a
moving backdrop), or ROADMAP 3 step 1 (Settings > Water: Arcade /
Clear): ask the user which.

**Hand-over (2026-12-22, twenty-second): start here.**
Branch **`main`** (not pushed; core603 at `f48ea2d` in `core/`, not
pushed). **Settings > Water: Arcade / Clear** (ROADMAP 3 step 1, done;
TECHNICAL 14 "Clear water", core docs/TECHNICAL 2n): Clear draws the
lake's surface more transparent and halves the fog under water; Arcade is
the default, byte-equal to before (`src/reel/reel_water.*`). Checked
headless in LODGE, CAPE and INLET; in the window the menu row, its saving
and the intro; core603_tests pass. Not checked: fishing with Clear in the
window (scripts do not reach it), areas after the first three, the speed
on the SER8, Android, Windows, Cab603 against this core.
**Next**: ROADMAP 3 step 2 (fish seen while casting: study first, what
the dark-blue shapes are and whether they follow the real bass; start
from `reel603_headless --dump-3d` at frame 4200 and `M3_PICK`), or the
"Left" of ROADMAP 2 step 3 (the faint blue round the weeds' tips; a
moving backdrop): ask the user which.

**Hand-over (2026-12-22, twenty-fourth): start here.**
Branch **`main`** (not pushed; core603 still at `f48ea2d` in `core/`, not
pushed). **The fish shapes of the cast view softened in Clear water**
(ROADMAP 3 step 2, the look; TECHNICAL 14 "The fish shapes"): blurred and
faded, the deep ones more, thinning towards the belly, and no longer cut by the mirrored bank;
`soften_shapes` in `src/reel/reel_water.cpp`, no core change. Arcade
byte-equal at frame 4200. Checked headless in LODGE and CAPE close up
(INLET at small size), LODGE with MSAA + Sharp and with motion smoothing;
core603_tests pass. Not checked: the shapes in the window (scripts do not
reach fishing), the SER8, Android, Windows.
**Next**: ROADMAP 3 step 2's open questions (do the shapes follow the real
bass; are the bass models in reach during the cast), or the "Left" of
ROADMAP 2 step 3 (the faint blue round the weeds' tips; a moving
backdrop): ask the user which.
**Waits on the user**: how Clear water and its fish look in play (the numbers are at the top of `reel_water.cpp`); Android with a pad (`adb install -r build-android-app/reel603.apk`, a
game, the recompiler's speed; the log by Wi-Fi debugging, `adb pair` /
`adb connect`, while the pad holds the USB port); the MIR "out of range"
warnings in the app's `log.txt` (the PC's too?) can be looked at then;
`Reel603-win64.zip` on a real Windows PC and the Linux package on the SER8.

**Hand-over (2026-12-22, twenty-fifth): start here.**
Branch **`main`** (not pushed; core603 still at `f48ea2d` in `core/`, not
pushed). **Study only, no code changed** (ROADMAP 3 step 2 a and b;
TECHNICAL 14 "The real bass during the cast"): the cast view's shapes are
the 15 real bass (table at RAM `0x13a044`, 0x39c each; heading at +0x0e),
at their true x and z but not their depth; the bass models and textures
are loaded during the cast. **Found wrong**: Clear's blur by depth goes by
the way a fish faces, so half of them are too faint. Checked headless in
LODGE only.
**Next** (waits on the user's choice): **A** (proposed) draw the real bass
models under the surface in Clear, by plan first (core must hand the fish
table to `SceneExtras::built`); first find the far model's scale and
forward axis and which model goes with which fish. **B**: keep the shapes,
softened by the true depth from the table. Test run: `--press
2000:coin,2100:cast,2400:cast,2700:cast,3600-3630:cast,4210-4240:cast,4650-5000:reel`,
4200 the cast, 4900 a bass by the lure.
**Waits on the user**: how Clear water and its fish look in play (the numbers are at the top of `reel_water.cpp`); Android with a pad (`adb install -r build-android-app/reel603.apk`, a
game, the recompiler's speed; the log by Wi-Fi debugging, `adb pair` /
`adb connect`, while the pad holds the USB port); the MIR "out of range"
warnings in the app's `log.txt` (the PC's too?) can be looked at then;
`Reel603-win64.zip` on a real Windows PC and the Linux package on the SER8.

**Hand-over (2026-12-22, twenty-sixth).**
Branch **`main`** (not pushed; core603 at `d1f2f36` in `core/`, not pushed).
**The real bass under the surface in Clear water** (ROADMAP 3 step 2 done;
TECHNICAL 14 "The real bass drawn in Clear"): `src/reel/reel_bass.*`, the
shapes' softening removed. **A fault put right in core603**: distant bass
had gaps in the tail, in Arcade too (TECHNICAL 14 "The bass's missing body
pieces"). Checked headless in LODGE, CAPE, INLET and the attract;
core603_tests pass. Not checked: fishing in the window (scripts do not
reach it), the SER8, Android, Windows, Cab603 on this core (its `regress`
before it takes the bump).
**Next**: ask the user which: ROADMAP 3 step 3 (a modern water shader; a
plan first), or the "Left" of ROADMAP 2 step 3 (the faint blue round the
weeds' tips; a moving backdrop).
**Waits on the user**: how Clear water and its fish look in play (numbers at the top of `reel_water.cpp` and `reel_bass.cpp`; all fish show all the time, the arcade shows each now and then); Android with a pad (`adb install -r build-android-app/reel603.apk`, a
game, the recompiler's speed; the log by Wi-Fi debugging, `adb pair` /
`adb connect`, while the pad holds the USB port); the MIR "out of range"
warnings in the app's `log.txt` (the PC's too?) can be looked at then;
`Reel603-win64.zip` on a real Windows PC and the Linux package on the SER8.

**Hand-over (2026-12-22, twenty-seventh).**
Branch **`main`** (not pushed; core603 in `core/`, not pushed either).
**Settings > Water: Enhanced** (ROADMAP 3 step 3 done; TECHNICAL 14 "Enhanced
water", core TECHNICAL 5e): ripples, bent reflections, glints, by a water
pass in core603; strength Medium, the user's choice. Arcade (default) and
Clear are byte-equal to before. Checked headless in LODGE, CAPE, INLET and
in the window's attract; core603_tests pass. Not checked: fishing in the
window, the SER8, Android, Windows, Cab603 on this core (its `regress`
before it takes the bump).
**Next**: ask the user which: ROADMAP 3 step 4 (from Cab603: what of it is
not yet in reel603), step 5 (the area card shown once in 16:9, small), or
the "Left" of ROADMAP 2 step 3 (the faint blue round the weeds' tips; a
moving backdrop).
**Waits on the user**: how Clear and Enhanced water and the fish look in play (numbers at the top of `reel_water.cpp` and `reel_bass.cpp`; all fish show all the time, the arcade shows each now and then); Android with a pad (`adb install -r build-android-app/reel603.apk`, a
game, the recompiler's speed; the log by Wi-Fi debugging, `adb pair` /
`adb connect`, while the pad holds the USB port); the MIR "out of range"
warnings in the app's `log.txt` (the PC's too?) can be looked at then;
`Reel603-win64.zip` on a real Windows PC and the Linux package on the SER8.
**Open, small**: menu music without the front end's fade (TECHNICAL 15h); the six arcade settings are not read back from the EEPROM after a game (TECHNICAL 15g); no mouse rod (old `M`) in reel603 (TECHNICAL 15f); the window does not reach fishing with the headless `RACE` presses (TECHNICAL 15i); `core/tools/dev/jit_exact.sh` wants `build/` and
`JIT_RACE` (TECHNICAL 15d); Supermodel does not start a game from our pad
presses (TECHNICAL 14); the area card repeated at the sides in 16:9.

**Hand-over (2026-12-22, twenty-eighth).**
Branch **`main`** (not pushed; core603 in `core/`, not pushed either).
**The area cards in widescreen** (ROADMAP 3 step 5 done; TECHNICAL 14 "The
area cards in widescreen", core TECHNICAL 5f): bars run on to the edges,
words shown once, no torn strips, at 16:9 and 21:9. 4:3 and the attract
byte-equal to before; core603_tests pass. Not checked: the cards in the
window and those of areas 2 and 3; Cab603 on this core (its `regress`
before it takes the bump; 26 of its saved pictures are byte-equal).
**Next**: ask the user which: ROADMAP 3 step 4 (MSAA, texture filter,
lighting and bloom are in core603 with settings already: check and tune
them in Get Bass), or the "Left" of ROADMAP 2 step 3 (the faint blue round
the weeds' tips; a moving backdrop).
**Waits on the user**: how Clear and Enhanced water and the fish look in play (numbers at the top of `reel_water.cpp` and `reel_bass.cpp`; all fish show all the time, the arcade shows each now and then); Android with a pad (`adb install -r build-android-app/reel603.apk`, a
game, the recompiler's speed; the log by Wi-Fi debugging, `adb pair` /
`adb connect`, while the pad holds the USB port); the MIR "out of range"
warnings in the app's `log.txt` (the PC's too?) can be looked at then;
`Reel603-win64.zip` on a real Windows PC and the Linux package on the SER8.
**Open, small**: menu music without the front end's fade (TECHNICAL 15h); the six arcade settings are not read back from the EEPROM after a game (TECHNICAL 15g); no mouse rod (old `M`) in reel603 (TECHNICAL 15f); the window does not reach fishing with the headless `RACE` presses (TECHNICAL 15i); `core/tools/dev/jit_exact.sh` wants `build/` and
`JIT_RACE` (TECHNICAL 15d); Supermodel does not start a game from our pad
presses (TECHNICAL 14).

**Hand-over (2026-12-22, twenty-ninth).**
Branch **`main`** (not pushed; core603 in `core/`, not pushed either).
**The look's settings checked and tuned** (ROADMAP 3 step 4 done, so all of
ROADMAP 3's steps; TECHNICAL 14 "The look's settings in Get Bass", core
TECHNICAL 5d "A game's own bloom"): bloom no longer whitens the lake or the
timer; lighting, textures and MSAA right as they were; four Settings hints
in this game's words. Bloom off byte-equal to before; core603_tests pass.
Not checked: Cab603 on this core (its `regress` before it takes the bump).
The user's phone (Pixel 3) has this build since 2026-12-22 (`adb install -r`, its data kept): it starts; play on it not checked.
**Next**: the "Left" of ROADMAP 2 step 3: the faint blue round the weeds'
tips in the title picture (small), then, if the user wants it, a moving
backdrop.
**Waits on the user**: how Clear and Enhanced water and the fish look in play (numbers at the top of `reel_water.cpp` and `reel_bass.cpp`; all fish show all the time, the arcade shows each now and then); Android with a pad (`adb install -r build-android-app/reel603.apk`, a
game, the recompiler's speed; the log by Wi-Fi debugging, `adb pair` /
`adb connect`, while the pad holds the USB port); the MIR "out of range"
warnings in the app's `log.txt` (the PC's too?) can be looked at then;
`Reel603-win64.zip` on a real Windows PC and the Linux package on the SER8.
**Open, small**: menu music without the front end's fade (TECHNICAL 15h); the six arcade settings are not read back from the EEPROM after a game (TECHNICAL 15g); no mouse rod (old `M`) in reel603 (TECHNICAL 15f); the window does not reach fishing with the headless `RACE` presses (TECHNICAL 15i); `core/tools/dev/jit_exact.sh` wants `build/` and
`JIT_RACE` (TECHNICAL 15d); Supermodel does not start a game from our pad
presses (TECHNICAL 14).

**Hand-over (2026-12-22, thirtieth).**
Branch **`main`** (not pushed; core603 in `core/`, not pushed either).
**The blue round the title picture's weeds gone** (ROADMAP 2 step 3's "Left";
TECHNICAL 13 "The title picture's fogged weeds and rocks"): the far weeds
and rocks now fade into the painted water; `src/reel/reel_backdrop.cpp`
only, core unchanged. Checked at 16:9, 4:3 and 21:9 and in the window.
Not checked: Android (the user's Pixel 3 has the build before this one),
Windows; Cab603 on this core (its `regress` before it takes the bump).
**Next**: ask the user: a moving backdrop for the title (ROADMAP 2 step 3:
a shader; plan first, it changes core's title drawing), or ROADMAP 4 (a new
name), or something from the lists below.
**Waits on the user**: how Clear and Enhanced water and the fish look in play (numbers at the top of `reel_water.cpp` and `reel_bass.cpp`; all fish show all the time, the arcade shows each now and then); Android with a pad (`adb install -r build-android-app/reel603.apk`, a
game, the recompiler's speed; the log by Wi-Fi debugging, `adb pair` /
`adb connect`, while the pad holds the USB port); the MIR "out of range"
warnings in the app's `log.txt` (the PC's too?) can be looked at then;
`Reel603-win64.zip` on a real Windows PC and the Linux package on the SER8.
**Open, small**: menu music without the front end's fade (TECHNICAL 15h); the six arcade settings are not read back from the EEPROM after a game (TECHNICAL 15g); no mouse rod (old `M`) in reel603 (TECHNICAL 15f); the window does not reach fishing with the headless `RACE` presses (TECHNICAL 15i); `core/tools/dev/jit_exact.sh` wants `build/` and
`JIT_RACE` (TECHNICAL 15d); Supermodel does not start a game from our pad
presses (TECHNICAL 14).

**Hand-over (2026-12-22, thirty-first).**
Branch **`main`** (not pushed; core603 in `core/`, not pushed either).
**The title picture's water moves** (ROADMAP 2 step 3 done; TECHNICAL 13
"The title picture's water moves", core TECHNICAL 2p): the light overhead,
the shafts and the motes, drawn by core's `ui.frag` behind the picture; and
the fish, reeds and rocks ripple, each a layer in its own time. Clip:
`out/title/title_ripple.mp4`. Cab603
passes its `regress` on this core, so it can take the bump (not done).
Not checked: the phone (`build-android-app/reel603.apk` is this build, not
installed), a real Windows PC.
**Next**: ask the user: ROADMAP 4 (a new name), Cab603's core bump, or
something from the lists below.
**Waits on the user**: the title's movement (`motion`, `ripple`, `sway` in `reel_backdrop.cpp`); how Clear and Enhanced water and the fish look in play (numbers at the top of `reel_water.cpp` and `reel_bass.cpp`; all fish show all the time, the arcade shows each now and then); Android with a pad (`adb install -r build-android-app/reel603.apk`, a
game, the recompiler's speed; the log by Wi-Fi debugging, `adb pair` /
`adb connect`, while the pad holds the USB port); the MIR "out of range"
warnings in the app's `log.txt` (the PC's too?) can be looked at then;
`Reel603-win64.zip` on a real Windows PC and the Linux package on the SER8.
**Open, small**: menu music without the front end's fade (TECHNICAL 15h); the six arcade settings are not read back from the EEPROM after a game (TECHNICAL 15g); no mouse rod (old `M`) in reel603 (TECHNICAL 15f); the window does not reach fishing with the headless `RACE` presses (TECHNICAL 15i); `core/tools/dev/jit_exact.sh` wants `build/` and
`JIT_RACE` (TECHNICAL 15d); Supermodel does not start a game from our pad
presses (TECHNICAL 14).

**Hand-over (2026-12-22, thirty-second).**
Branch **`main`** (not pushed; core603 in `core/`, not pushed either).
**Reel603 is the only program** (ROADMAP 4 done; TECHNICAL 15k): the first
one (`SegaBass`, `bass_headless`) is on the local branch `old-program`;
`./build.sh` gives `build/reel603`, and `build-core/` is no longer used.
RAM and pictures byte-equal before and after; the window, the unit tests, a
fresh checkout, and the Linux, Windows and Android packages checked to build.
Not checked: the phone, a real Windows PC, the SER8.
**Next**: the **mouse rod** (the old `M` key: the mouse moves the rod, left
button casts, right button reels), the one thing players lost. The old way:
`git show old-program:src/main.cpp | grep -n mouse`; core's window
(`core/src/core/app/run.cpp`) gives a game's cabinet no mouse yet, so a
small hook in core first (Cab603 unchanged), then `reel_cabinet.cpp`; the
Controls page and README say it. Short plan first (it changes core).
**Waits on the user**: the title's movement (`motion`, `ripple`, `sway` in `reel_backdrop.cpp`); how Clear and Enhanced water and the fish look in play (numbers at the top of `reel_water.cpp` and `reel_bass.cpp`; all fish show all the time, the arcade shows each now and then); Android with a pad (`adb install -r build-android-app/reel603.apk`, a
game, the recompiler's speed; the log by Wi-Fi debugging, `adb pair` /
`adb connect`, while the pad holds the USB port); the MIR "out of range"
warnings in the app's `log.txt` (the PC's too?) can be looked at then;
`Reel603-win64.zip` on a real Windows PC and the Linux package on the SER8.
**Open, small**: menu music without the front end's fade (TECHNICAL 15h); the six arcade settings are not read back from the EEPROM after a game (TECHNICAL 15g); the window does not reach fishing with the headless `RACE` presses (TECHNICAL 15i); `core/tools/dev/jit_exact.sh` wants a
`JIT_RACE` in `core603.conf` (TECHNICAL 15d); Supermodel does not start a game from our pad
presses (TECHNICAL 14).

**Hand-over (2026-12-22, thirty-third).**
Branch **`main`** (not pushed; core603 in `core/`, not pushed either).
**The mouse rod is back** (TECHNICAL 15l; core TECHNICAL 2q): `M` in play,
the mouse moves the rod (it aims the cast too), left button casts, right
reels; a row of the Controls page. Checked in the window with a scripted
mouse, coin to cast; Cab603 on this core passes its tests and `regress.sh`;
Windows and Android build. Not checked: a real mouse, the lure in the water
by mouse, the phone, a real Windows PC.
**Before core603 is pushed**: its `main` in `../core603` (as GitHub's) has a
commit that `core/` lacks (`e8cdf44`, `--game SET`), and `core/` has 15 that it
lacks: merge first (both touch `run.cpp`).
**Next**: that merge, in `core/` (`git -C core fetch ../../core603 main`,
`git -C core merge FETCH_HEAD`), then both games built and tested on it
(Cab603: `cmake -S ../Cab603 -B DIR -DCORE_DIR=$PWD/core`, then in its folder
`REGRESS_BUILD=DIR tools/dev/regress.sh`), the bump here; no push without
the user.
**Waits on the user**: the mouse rod in the hand (its speed: `MOUSE_REACH` in `reel_cabinet.cpp`); the title's movement (`motion`, `ripple`, `sway` in `reel_backdrop.cpp`); how Clear and Enhanced water and the fish look in play (numbers at the top of `reel_water.cpp` and `reel_bass.cpp`; all fish show all the time, the arcade shows each now and then); Android with a pad (`adb install -r build-android-app/reel603.apk`, a
game, the recompiler's speed; the log by Wi-Fi debugging, `adb pair` /
`adb connect`, while the pad holds the USB port); the MIR "out of range"
warnings in the app's `log.txt` (the PC's too?) can be looked at then;
`Reel603-win64.zip` on a real Windows PC and the Linux package on the SER8.
**Open, small**: menu music without the front end's fade (TECHNICAL 15h); the six arcade settings are not read back from the EEPROM after a game (TECHNICAL 15g); the window does not reach fishing with the headless `RACE` presses (TECHNICAL 15i); `core/tools/dev/jit_exact.sh` wants a
`JIT_RACE` in `core603.conf` (TECHNICAL 15d); Supermodel does not start a game from our pad
presses (TECHNICAL 14).

**Hand-over (2026-12-22, thirty-fourth)**
Branch **`main`**, pushed 2026-12-22 with core603 (`core/`).
**core603's two lines are one** (TECHNICAL 15m): GitHub's `e8cdf44`
(`--game SET`, front ends) merged in `core/`; both games built and tested on
it; GitHub's two later ones (the sample ROM's upper half) merged too before
the push. Not done: Cab603's own bump to this core; the Windows
package was built before the last merge (the Android app was rebuilt after it
and installed on the phone 2026-12-22, not yet started there). `../core603` here is behind
GitHub: `git fetch` there before trusting it.

**Hand-over (2026-12-22, thirty-fifth).**
Branch **`main`**, not pushed: core603 (`core/`, its `main` two commits ahead of
GitHub) first, then this. **The attract's faults the user saw on the phone put
right** (TECHNICAL 15n): the strip of sky under water, the fade to white that
left the sky, the title's sides in widescreen. They were the PC's too. The
app on the phone is this build. Not done: Cab603's bump to this core (its
`sb` and `scud_medium` recordings change at frame 3000, a fade to black now
drawn: look, then `regress.sh --accept`); the Windows and Linux packages are
older.

**Hand-over (2026-12-22, thirty-sixth)**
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

**Hand-over (2026-12-23, thirty-seventh): start here.**
Branch **`main`**, **not pushed**: here, and one commit in `core/` (`jit_exact.sh` takes
`REGRESS_BUILD`; core's `main` is that one ahead of GitHub's and 20 behind).
**The regression runs are made**: `tools/dev/regress.sh` (TECHNICAL 15o), five runs and
the two exactness checks in about 70 s; recorded on the present core in `ref/regress/`,
run again: PASSED. Not done: the Windows and Linux packages are older.
**Next**: take core603's new renderer (below). First:
`git -C core merge origin/main` (a merge, as `jit_exact.sh`'s commit is ours; that
file is not changed there), `cmake -S . -B build && ninja -C build`,
`tools/dev/regress.sh`, and look at `out/regress/changes.png`: RAM must be the same,
each picture that changed explained (core's `e9f32d7` and `b46f9cc`, newer than
`bd49da3`, change see-through polygons) before `--accept`. The runs say `--bloom`
themselves, so its new default does not show in them.
**To take: core603's new renderer** (from Cab603, 2026-12-22), now that the regression runs
are recorded on the present core.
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

**Hand-over (2026-12-23, thirty-ninth): start here.**
Branch **`main`** and `core/`'s `main`, both **pushed**.
**The menu letters are clean** (TECHNICAL 13 "The letters' light edge pixels"), and the
**old plain menus are gone** from the first start (core TECHNICAL 2m).
**The first release, v0.0.1** (marked Pre-release; Linux, Windows, Android), built by
GitHub's `release.yml`; how to make the next: TECHNICAL 15q. Its Linux package and its
Windows one (under Wine) were tried from the first start into fishing; its APK was not.
**The folder** `SegaBassNative` is a link to `Reel603`, to be removed once nothing uses it;
`../core603` has commits of Siren603's to merge with GitHub's `main`; Cab603 to take
core's fixes at its next bump (its regress not run on them).
**Next**, of the new renderer (Cab603's: `src/games/daytona/race_extras.*`, `src/games/cab_rows.*`):
live shadows for the angler and the boat (`Scene::shadow`, `mark_caster`; core TECHNICAL 5k);
whether Water belongs in Quality (`GameRows::set_quality`).

**Hand-over (2026-12-23, fortieth): start here.**
Branch **`main`** and `core/`'s `main`, both with commits **not pushed** (core first when asked).
**Live shadows** (Settings > Shadows, off by default; TECHNICAL 14 "Live shadows"): the angler and
all on the boat cast on it, a soft patch under each shoe; core's `SceneShadow` can now be scaled
(core TECHNICAL 5k). Reel603's and Cab603's regress pass on it.
**The folder** `SegaBassNative` is a link to `Reel603`, to be removed once nothing uses it;
`../core603` has commits of Siren603's to merge with GitHub's `main`; Cab603 to take core's
fixes at its next bump (its regress passes on them).
**Quality** has Shadows (Live at High, high at Highest), not Water (TECHNICAL 14 "Live shadows").
**Next**: no shadows drawn while the deck is out of the picture: the standing cast view pays 4-6 ms (HD 620)
for next to nothing. In `BoatShadow::built` (`src/reel/reel_shadow.cpp`): leave `w.on` false when no part of
the deck is in the picture (widescreen too); pictures of LODGE 5394-5550 the same but where a shadow showed; time 5550.

**Hand-over (2026-12-23, forty-first)**
Branch **`main`** and `core/`'s `main`, both with commits **not pushed** (core first when asked).
**Live shadows cost next to nothing in the cast view** (HD 620: 22.8 -> 19.4 ms, Arcade 19.3-19.7; the same picture to the
byte): it was the shadows' code in every pixel's shader; core draws only what can take one with it (core TECHNICAL 5k
"Only where one can fall"; ours 14). The deck's test planned here would have saved nothing.
**Merged core603's `main`**: the CRT look, Settings in sections (TECHNICAL 15r). regress.sh passes.
**The folder** `SegaBassNative` is a link to `Reel603`, to be removed once nothing uses it;
`../core603` has Siren603's commits, not pushed, and not this merge. **Cab603's and Siren603's regress have not been run on
core's newest shadows**: do it at their next bump.
**Next**: the CPU's part of a picture with Live shadows (`takes_shadow`, `shadow_runs`: read 8.8 ms against Arcade's 3.8-5.7
at LODGE 5425, too noisy to say): time the two functions alone (a clock round them, `M3_DRAW_REPEAT`), and if they
take over ~0.5 ms, look at each model's box before its triangles.

**Hand-over (2026-12-23, forty-second)**
Branch **`main`** and `core/`'s `main`, both pushed. **v0.0.3 released** (Pre-release): v0.0.2 with the APK signed
with the project's own key. v0.0.2 (`release-notes/v0.0.2.md`): live shadows,
the CRT look, Settings in sections. Its packages tried first (TECHNICAL 15q).
**Merged core603's newest `main`** (Siren603's hooks): a foot's `soft` and `pale` had both used one free place of the
shader's View, each has its own now (core TECHNICAL 5k). regress.sh passes; Live shadows the same.
**The folder** `SegaBassNative` is a link to `Reel603`, to be removed once nothing uses it.
**Cab603's and Siren603's regress have not been run on core's newest shadows** (Siren603 sets `pale`): do it at their next bump.
**Next**: the CPU's part of a picture with Live shadows (`takes_shadow`, `shadow_runs`: read 8.8 ms against Arcade's 3.8-5.7
at LODGE 5425, too noisy to say): time the two functions alone (a clock round them, `M3_DRAW_REPEAT`), and if they
take over ~0.5 ms, look at each model's box before its triangles.

**Hand-over (2026-12-24, forty-third)**
Branch **`main`**; one commit, docs only, **not pushed**. `core/` unchanged (its `main`, pushed). Last release v0.0.3.
**The CPU's part of Live shadows is settled** (TECHNICAL 14, "What Live shadows cost the CPU"): ~0.3 ms of work a picture
with the CPU busy, 1.2-2 ms at 1080p, where it mostly waits for the GPU. A box round the triangles gave the same answers no quicker: left out.
**The folder** `SegaBassNative` is a link to `Reel603`, to be removed once nothing uses it.
**Cab603's and Siren603's regress have not been run on core's newest shadows** (Siren603 sets `pale`): do it at their next bump.
**Next**: the six arcade settings read back from the EEPROM after a game, so that a change made in the game's test menu is
kept (TECHNICAL 15g, "Not kept from the old program"). Start: `grep -n "arcade_changed\|eeprom_in\|set_settings" src/reel/*.cpp src/reel/*.h`
and `bass_eeprom.h`; the old program's way is in branch `old-program`.

**Hand-over (2026-12-24, forty-fourth)**
Branch **`main`**, pushed 2026-12-25. `core/` unchanged, ten and more commits behind core603's `main`: the bump comes first (`regress.sh` then needs `--bloom` or new references, core TECHNICAL 5d). Last release v0.0.3.
**The game's test menu's changes are kept**: the six arcade settings come back from the EEPROM into settings.ini and
Game options, only the ones the game changed (TECHNICAL 15g2). Tried in the window; regress.sh passes.
**The folder** `SegaBassNative` is a link to `Reel603`, to be removed once nothing uses it.
**Cab603's and Siren603's regress have not been run on core's newest shadows** (Siren603 sets `pale`): do it at their next bump.
**Next**: the menu music's fade (TECHNICAL 15h): it starts and stops at once, without the front end's fade. Start:
`grep -n "fade" TECHNICAL.md core/src/core/ui/*.h core/src/core/app/run.cpp | head -30` and `Module::music` in `src/reel/reel_module.cpp`.
