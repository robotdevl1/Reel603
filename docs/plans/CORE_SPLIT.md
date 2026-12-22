# CORE_SPLIT.md: one Model 3 core, a project per game (plan, 2026-12-20)

The user chose (2026-12-20) ROADMAP 0's **option 3**: the game-independent
half of `../Cab603` becomes a core of its own; Cab603 keeps the racing
games, this project (Reel603) the fishing game; each has
its own name, menus, releases and Android app. A "cartridge shelf"
collection app (Mario All-Stars style) may follow on top (phase 5).
Android: a game controller only, no touch buttons (user, 2026-12-20).

Names (user, 2026-12-20): **core603** for the core, **Reel603** for this
project.

## What is core and what is a game's (Cab603 as of caddbdb, v0.1.16)

| Core (shared) | Cab603 only (racing) | Bass only (fishing) |
|---|---|---|
| `cpu/` interpreter, poll-loop skip | `board/scud_graft.*`, `scud_bowling.*` | analog rod / reel / stick inputs on the EEPROM's calibration |
| `recomp/` (MIR JIT, kept code, MIR patches) | `board/d2_eeprom.h`, `d2_patches.h` | the EEPROM's game options (TECHNICAL 3c) |
| `board/model3.*`, `real3d.*`, `devices.h`, `sega5881.*`, `comm.*`, `drive_board.*`, `romset_import.*` | `video/dome.*`, `light_bake.*`, `scenery_packs.*`, `hud_spread.*` | water settings, fish visibility (ROADMAP 3) |
| `video/tilegen.*`, `scene.*` (without the dome and toys), `vk_renderer.*`, `vk_passes.cpp`, `bloom.cpp`, shaders | `ui/course_pictures.*`, the course select, `net/` (link play, lobby) | menus in Bass's look, its title picture and fonts |
| `sound/` SCSP, Musashi, DSB2, DSBZ80, MPEG | force feedback's mapping to wheels (`ui/force.*`) | the menu music from the SCSP (jukebox) |
| `platform/`, `ui/` framework (canvas, pages, settings, bindings, prepare, game font, title picture, logo, pop, state dump) | its menus' pages and rows | its menus' pages and rows |
| the app shell (window, threads, swapchain, audio, pads, pause, smoothing, F10 / F12) | `main.cpp`'s race-only parts | |
| headless runner, `press.h`, tests' framework, Android template, Windows toolchain, CI templates | `drive.h` autopilot, regress recordings | regress recordings |

Measured coupling (references in what should be core): `scene.cpp` 64 to
the dome, 28 to Scud; `scene.h` holds the dome pack, bowling objects, toy
cars, the LED board; `model3.h` holds the graft's hooks and Scud's
special-car sound board; `frontend.cpp` ~100 Scud and ~60 link references;
`main.cpp` (2757 lines) and `headless.cpp` mix everything. These are what
phase 1 moves behind interfaces.

## Rules for the whole split

- **Players see no change in Cab603** at any step: `tools/dev/regress.sh`
  byte-equal against `ref/regress/`, `ctest`, the Windows check
  (`tools/dev/win_check.sh`) and the Android build pass after each step;
  the poll-skip and recompiler exactness (skill `check-exact`).
- Work on a Cab603 branch `core-split`, merged into `main` step by step
  (each step a commit that passes the gate); releases continue from `main`.
- Hooks are called per frame or per node, never per polygon (speed); the
  window's frame time measured before and after on the laptop.
- No globals in game code: a game is an object (`GameModule`), so the
  collection app (phase 5) can hold two.
- Cab603's guide and TECHNICAL follow the files they name, in the same
  commit (Cab603's rule).

## Phase 0: decisions and baselines (small)

1. Names: core603 and Reel603 (done, 2026-12-20).
2. The core's repo: **public** (`robotdevl1/core603`), MIT, as Cab603.
3. Sharing by **git submodule** at `core/` in each game repo (a pinned
   commit; CI checks out with submodules); a CMake option
   `-DCORE_DIR=../core603` to build against a working checkout while
   developing both. (Subtree rejected: changes flow back by hand.)
4. Baselines: Cab603's `regress.sh` recordings current (to do, in
   Cab603). For Bass (**done 2026-12-20**, from c0e7511): the old build
   kept as `build-old/` (not in git); `ref/baseline/attract/` = frames
   500-9000 every 500, `--gpu 496x384`, no sound, new save;
   `ref/baseline/game/` = `--press 2000:coin,2100:cast,2400:cast,2700:cast,3600-3630:cast,4000-4600:reel`,
   frames 2600, 3300, 3700, 4200, 4800, 5400, 6000; `game_ram6000.bin` =
   `--dump-ram` at the end of that run (frame 6000).

## Phase 1: draw the line inside Cab603 (large; most of the work)

Each step one commit, gate passed.
1. **Folders**: `src/core/{cpu,recomp,board,video,sound,platform,ui,app,tools}`
   and `src/games/{daytona,scud}`; CMake targets `core603_*` (exist in part:
   `m3_core`, `m3_video`) and `cab603_game`. Moves only, no code change.
2. **Board hooks**: `struct BoardHooks` (per frame, after a DMA batch,
   power on, program patches, extra sound sources) replacing the graft's
   and the special car's members in `Model3`; the graft and bowling
   become a Daytona module's hooks.
3. **Scene extensions**: `struct SceneExtras` (called per node and once
   per frame: substitute a node's models, add instances, add lights);
   the dome, scenery packs, toys, bowling objects, LED board, car shadow
   and baked light move behind it. The largest step: split it (dome
   first, then toys and objects, then light).
4. **Renderer layout hook**: plain widescreen in the core; the HUD spread
   and marquee rules a `WideLayout` the game supplies.
5. **Front end**: the core keeps the page framework, the arcade look
   (parametrised: font frame, title frame and crop, colours), PREPARE's job
   list; a game registers its pages, settings keys, Game-options rows,
   prepare jobs and its EEPROM layout (`d2_eeprom.h` becomes Daytona's).
6. **App shell**: `main.cpp` split into the core's `app::run(GameModule&)`
   and Cab603's `main` (which modules, which sets, link play); the same for
   `headless.cpp` (core options + options the game registers).
7. **Import**: `romset_import` reads the sets a game declares (its own
   `romsets.json`); the core knows no set by name (today: Scud's names in
   `Config::load`'s 53C810 rule become data).
8. **Tests and tools**: `tests/` split into core tests (recompiler fuzz,
   settings, fs) and Cab603's (link); `tools/dev/` likewise; the Android
   Gradle project becomes a template the game fills (app id, name, icon).

## Phase 2: the core's own repo (medium)

1. `git filter-repo` on Cab603's `main` keeping `src/core/`, core tests,
   third-party fetches and patches, CMake helpers, the Android template,
   the Windows toolchain, CI templates: history kept (public history only;
   never `private/history`).
2. core603's own CLAUDE.md, rules and skills (cpu-board, video, sound,
   ui framework, `check-exact`), TECHNICAL (the hardware findings move
   there: Cab603 TECHNICAL 2, 5, 6, 7, 8, 16, 17 and this project's
   Step 1.0 notes); its CI (tests, Linux / Windows / Android builds of a
   small test app).
3. Cab603 takes core603 as a submodule; its own sources shrink to
   `src/games/`. A release with no player-visible change (v0.1.17) proves it.
4. The guide: core chapters link to core603's docs (moving them is later).

## Phase 3: Bass on the core (medium)

In this repo (renamed when the user decides; history kept). The old
`src/` (cpu, board, video, sound) is retired once the gate below passes
(**done 2026-12-22**, TECHNICAL 15k; `build-core/` below is now `build/`).
1. **Step 1.0 in the core** (**done 2026-12-21**, core603 1598e5a;
   TECHNICAL 15a: boots, attract and game reached, two RAM bytes and the
   3D's look differ): Bass's set in a `romsets.json`
   (`tools/dev/mame_romsets.py`), `step 0x10`, 66 MHz, the 53C810 at
   `0xF9000000`, no DSB, and a new `Config` flag for the **MPC106 layout on
   Step 1.x** (MAME's `m_step15_with_mpc106`; the core gives Step 1.x the
   MPC105 today). Check against our TECHNICAL 2-5 item by item: 53C810
   single step (the core has it), the tile line scroll only with bit 15,
   the stencil's bit order, the boot's delay loops, the EEPROM model.
2. **Gate** (RAM and 2D **done 2026-12-21**, TECHNICAL 15b: RAM equal
   with the old clock, `--rtc 1764590400`; the 2D differs only where the
   old build is wrong; the 3D look **done** the same day, TECHNICAL 15c:
   the core right or kept everywhere, nothing ported; `check-exact`
   **exact**, TECHNICAL 15d: **the gate is passed**): the core's Bass against `build-old/`: the attract and a
   scripted game (`ref/baseline/`, phase 0 item 4) frame for frame
   (pictures equal or differences explained), RAM at 6000 equal;
   `check-exact` on Bass (poll skip, recompiler).
3. **Bass's module**: inputs (IN2 bit 0 cast; analog rod / reel / stick
   on the calibration), bindings, Game options in the EEPROM (TECHNICAL
   3c), fast boot, logo, the SCSP jukebox for menu music. Planned
   2026-12-21. **The core's controls are racing only**: `ui::Action`
   (core `ui/bindings.h`) is a fixed enum (steer, gears, views...),
   `ui::Controls::update` writes steering / gas / brake and keeps a gear
   lever and a view, the Controls page's sections are fixed in core
   `ui/frontend.cpp`. So a core change comes first. One step a session:
   - **3a (core603, branch `core-split`)** (**done 2026-12-21**, core603
     f3892d8, TECHNICAL 15e; the driving mapping stayed the default in
     `Controls` rather than a `RacingControls` helper: Cab603 untouched): a game's own actions. A table
     the game registers at start-up (as `set_arcade_look`): key, label,
     default key and pad, section; `Bindings` sized by it. `Controls` keeps
     the generic reads (keys, pads, joysticks, dead zones,
     `joystick_moved`, script keys) and gives each action a value 0..1 and
     its "went down"; a new hook `GameModule::cabinet(val, down, dt,
     Inputs&)` turns them into the cabinet's bytes. The racing mapping
     (eased key steering, H gate, view, START pulse / hold, wheel range)
     becomes a core helper `ui::RacingControls` that Cab603's `cabinet`
     calls: its behaviour unchanged. The Controls page built from the
     table's sections; the wheel / force rows only for a game that has
     them. Gate: core `ctest`; Cab603 against the branch (`-DCORE_DIR`)
     `tools/dev/regress.sh` exact and a window run (steering, gears, views,
     START hold, the Controls page); then core pushed, `core/` bumped here
     and in Cab603.
   - **3b** (done 2026-12-21, TECHNICAL 15f): Bass's table (old `src/ui/bindings.cpp`: rod 4, reel, cast,
     select, lure 4, start, coin, test, service; old defaults) and its
     `cabinet` (old `apply()` in `src/main.cpp`: start presses cast too; the
     analog through `bass_eeprom.h set_analog`; AN2/6/7 0xff); the window
     program `reel603` (`src/reel_main.cpp` as Cab603's `src/main.cpp`);
     `booted` = frame 435 (the old `BOOT_FRAMES`).
   - **3c** (done 2026-12-21, TECHNICAL 15g): Game options: `GameLines` (region, free play, difficulty, game
     and continue time, attract sound, coin setting, menu track: old
     `src/ui/settings.h`), `GameRows` `Slot::Arcade` with the old texts,
     written in `eeprom_in` (TECHNICAL 3c) under a mutex as Cab603's
     `arcade_settings`.
   - **3d** (done 2026-12-21, TECHNICAL 15h; core603 `ArcadeLook::tile_logo`
     and the 68000 lock): logo and title (`set_arcade_look`, logo frame 4680, the tile
     logo: layer 1 the logo, layer 2 its white shape, old `src/ui/logo.cpp`);
     the menu's music: a second `m3::SoundBoard` playing the menu track
     through `put_audio` as Cab603's `music()` (two share Musashi).
   - Each step checked: the headless runs still equal `ref/baseline/`;
     from 3b `timeout 60 build-core/reel603 --size 960x540` (keys by `M3_UI_SCRIPT`, TECHNICAL 15f)
     (fast boot, coin and cast into a game by keys and pad, the Controls
     page, Game options, logo, music).
4. What it then has from the core for free (**done 2026-12-21**, TECHNICAL
   15i; core603 ffa6661, a1b881c): the import (shareable
   package), threads, smoothing, MSAA / filtering / bloom, Windows.
5. **Android** (**built 2026-12-21**, TECHNICAL 15j; the phone check
   waits on the Pixel 3): the template filled (app id, name, icon), controller only;
   the GPU driver setting (libadrenotools) comes with the core; checked on
   the Pixel 3 (Cab603's phone) with the recompiler.

## Phase 4: Bass's own improvements (ROADMAP 2-3, unchanged)

Menus from the game's assets (fonts, the GetBass title picture), Water:
Arcade / Clear, fish seen while casting, a modern water shader.

## Phase 5 (later, optional): the cartridge shelf

A third small app linking both game modules: a shelf of cartridges (each
game's logo and title picture made from the player's ROMs; greyed when
the ROMs are missing), the chosen game run by `app::run`; back to the
shelf from its main menu. Needs only what phase 1 already asks: games as
objects, no globals, per-game save folders (Cab603 has them).

## Order, size, what can run alongside

Phase 0 (one session) -> phase 1 (the bulk: ~8 steps, the scene step the
largest) -> phase 2 -> phase 3 -> 4 -> 5. ROADMAP 3.1 (Settings > Water
in today's SegaBass) can be done before, but would be redone in phase 3:
better after. Cab603's own work (issues, releases) continues on `main`
between steps.

## Risks

- Regressions in a released, public Cab603: the gate at every step; the
  branch merged step by step, not at the end.
- The scene's game extensions are tightly woven (64 dome references):
  if a clean `SceneExtras` costs speed or clarity, fall back to the core
  keeping a generic "pack" mechanism (Cab603's packs are already one kind).
- Two-repo work for agents: each repo has its hand-over; a change touching
  both is committed in core603 first, then the submodule bumped in the
  game, in one session.
