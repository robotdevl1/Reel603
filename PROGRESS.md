# PROGRESS.md: the plan and the current stage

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

## Done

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

## Next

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
