# CLAUDE.md: lasting knowledge for SegaBassNative

Loaded into every session. Read `PROGRESS.md` next (the plan and the current
stage), then `TECHNICAL.md` (the findings) as the task needs. Nothing
important may live only in a conversation: what is learnt goes into these
files.

## The project

A native Linux port of **Get Bass: Sega Bass Fishing (Upright)** (Sega Model 3
**Step 1.0**, 1997; MAME set `getbassur`, parent `bassdx`) that can be
**shared**: the project holds only our own code and the player brings their
own ROMs. The game's PowerPC 603e program runs natively (our own interpreter
first, our own static recompiler to C++ later), around it our own model of
the Model 3 board; the Real3D's 3D scenes and the tile generator's 2D layers
are drawn by **our own Vulkan renderer** (any resolution, **widescreen**);
**SDL3** gives the window, sound and controls.

The user's zip is `roms/bass.zip`: it **is** MAME's `getbassur` (CRCs checked,
TECHNICAL.md 1), named differently. It lacks only the billboard's Z80 ROM
`epr-18022` (a cabinet sign; not needed).

**Independent of snicolast's code** (user's instruction, 2026-11-30): nothing
from SegaRally2Native, LostWorldNative, or what was built from them:
**`../Daytona2Native` and `../ScudRaceNative` are built on snicolast's code
and are off limits** (do not read their `src/`, `tools/`, `third_party/`, do
not copy their layouts or names). Everything here is written by us.

### References (read, run, compare; never committed)

- **MAME 0.289** (BSD-3-Clause): the hardware reference we may **adapt** from,
  with the licence and credit kept (`THIRD_PARTY.md`). `ref/mame-src` is a
  sparse clone (tag `mame0289`): `src/mame/sega/model3*.cpp` (the board,
  Real3D in `model3_v.cpp`, JTAG/TAP in `model3_m.cpp`),
  `src/devices/cpu/powerpc/` (603e behaviour; MAME's core is a DRC, not an
  interpreter we can lift), `src/devices/cpu/m68000/`, `src/devices/sound/scsp*`,
  `src/devices/machine/53c810*` (the SCSI chip used as the Real3D's DMA).
  `mame getbassur` runs the whole game (ref/roms, TECHNICAL.md 7).
- **Supermodel** (**GPL-3**): `../Daytona2Native/Supermodel/Src` (source) and
  the built emulator `../Daytona2Native/supermodel-0.4-20261116-git-0b82a98/`
  (knows `getbassur`). **Read it to understand and run it to compare; never
  copy or translate its code** (our code is MIT, GPL code cannot go in).
  Findings learnt from it are written in our own words with the behaviour
  checked against MAME or the game.

## What may be shared

**May be committed:** our own code (`src/`, `tools/`, build scripts),
third-party code with compatible licences and notices kept (`THIRD_PARTY.md`),
maps of the program (addresses and our own notes, no disassembly listings),
docs in our own words.

**Never committed or shared:** ROMs or anything decoded, extracted or
translated from them (`data/`, `build/`, `out/`, `dist/`, captures,
screenshots); compiled builds (later they contain the translated program).
Builds are for the player's own machines.

Commits go as `robotdevl1 <360178232+robotdevl1@users.noreply.github.com>`
(this repo's local git config; check `git config user.email` before
committing). Commit after each stage of the plan (user's instruction). The
remote is the **private** GitHub repo `robotdevl1/SegaBassNative` (created
2026-12-01, `origin` = `git@github-robotdevl1:...`, the SSH alias for the
robotdevl1 key); push only when the user asks. Never commit
anything naming the user (real name, e-mail, home paths in docs), and never a
`PROMPT.md`. Our code is MIT (`LICENSE`, holder "robotdevl1"), as the sibling
SmashTVNative.

## Layout

| Path | What |
|---|---|
| `CLAUDE.md`, `PROGRESS.md`, `TECHNICAL.md`, `README.md`, `THIRD_PARTY.md` | our docs |
| `build.sh`, `tools/build_ubuntu24.sh` | the build for this machine; the portable (container) build -> `dist/` |
| `tools/romtool.py` | zip -> `data/*.bin` (chips identified by CRC, interleaved as the board sees them) |
| `tools/mame/` | MAME as the reference (`shots.lua`, `trace.lua`) |
| `tools/package/` | what goes beside the game in `dist/` (launcher, PLAY.txt) |
| `src/cpu/` | PowerPC 603e (`ppc.*`: interpreter, `ppc_dasm.*`: disassembler) |
| `src/board/` | the Model 3 board: memory map, IRQs, PCI bridge, 53C810, Real3D DMA, JTAG, EEPROM, RTC, I/O, sound link |
| `src/video/` | tile generator, Real3D scene decoding, Vulkan renderer |
| `src/sound/` | 68000 + SCSP (later) |
| `src/ui/` | the front end: canvas (text, shapes), menus, settings, key/pad bindings, logo extraction |
| `assets/fonts/` | Outfit (OFL), embedded into the program at build time |
| `src/main.cpp`, `src/tools/` | the SDL3 game (`SegaBass`); headless test tool (`bass_headless`) |
| `src/video/shaders/` | GLSL, compiled by `glslc` at build time |
| `roms/`, `data/`, `build/`, `out/`, `save/`, `ref/`, `dist/`, `SegaBass` | not in git |

## Commands

```
python3 tools/romtool.py --list roms/bass.zip      # what a zip holds
python3 tools/romtool.py roms/bass.zip data        # unpack -> data/
./build.sh                                         # everything -> ./SegaBass
./build.sh                                         # roms -> data/, build/, ./SegaBass
tools/build_ubuntu24.sh                            # portable: docker Ubuntu 24.04 -> dist/SegaBass(.tar.gz)
build/bass_headless --frames 3600 --shot-every 300 --out out/t1
                                                   # run without a window (TECHNICAL.md 6)
build/bass_headless --frames 3300 --press 2000:coin,2100:start --shot 3000 --gpu 992x768 [--wide] --out out/g
                                                   # GPU shots read back (no window)
./SegaBass --windowed --size 960x540 --frames 1500 # a short window test, no menu (prints its speed)
build/SegaBass --data data --save DIR --windowed --size 1280x720 --frames 5300 --press SCRIPT --shot-at 3950,4500 --shot-dir out/win
                                                   # the real window with scripted inputs; pictures of what it shows
build/bass_headless --menu-shots --gpu 1920x1080 --out out/menu   # the menus as PNGs
build/bass_headless --jukebox 0x18 --seconds 30 --out out/juke    # a piece of music to WAV
# MAME reference (ref/roms holds getbassur.zip -> ../../roms/bass.zip and a
# zero-filled segabill.zip stand-in for the missing billboard ROM):
cd ref && SHOT_EVERY=240 mame getbassur -rompath roms -video none -sound none \
  -nothrottle -seconds_to_run 60 -snapshot_directory mame-snap -snapname 'f%i' \
  -cfg_directory mame-cfg -nvram_directory mame-nv \
  -autoboot_script ../tools/mame/shots.lua -noplugins
# Supermodel reference:
../Daytona2Native/supermodel-0.4-20261116-git-0b82a98/supermodel ...getbassur zip
```

## How to work

1. Start of a session: read `PROGRESS.md`, `git status`, `git log --oneline -10`.
   Do the user's task, otherwise carry on with PROGRESS.md's current stage.
2. **Find out, don't guess.** MAME has the hardware, and runs the game;
   compare with it (snapshots, its debugger trace). Supermodel second.
3. **Log every finding as it is made** in `TECHNICAL.md` (what, where, how
   found), in our own words. Keep `PROGRESS.md` current after every stage;
   `README.md` when what a player sees changes. A wrong note is worse than
   none: correct it at once. Guesses are written as guesses.
4. Test in the real program and look at the pictures; say what was and was
   not checked. Test windows pop up on the user's desktop: keep them short
   (with a `timeout`).
5. After each stage: docs updated, then a commit (one subject per commit,
   plain English with specifics, ending with the session's attribution line).

## Gotchas

- The PowerPC is **big-endian**; the board's buses are 64 bits wide and MAME
  writes its handlers with 64-bit masks (`ACCESSING_BITS_56_63` = the byte
  at the lowest address). PCI devices (MPC106, 53C810, Real3D DMA) are
  little-endian: values are byte-swapped on the way.
- `bass.zip` is `getbassur`, not `bassdx`: the program chips are
  `epr-20643..20646`. MAME needs the name `getbassur.zip` (ref/roms link).
- MAME's `init_bass` sets `m_step15_with_mpc106`: Bass uses the **MPC106**
  register layout and the 53C810 at `0xF9000000`, though it is Step 1.0
  (66 MHz).
- Performance target for the menus is the user's Beelink SER8 (Radeon
  780M), not this laptop's Intel HD 620: favour looks (user, 2026-12-01).
- Supermodel's window cannot be captured here (GNOME Wayland: its GL window reads
  back black, also through its own Alt+S screenshots sent by XSendEvent); compare
  by eye or have the user look. Never send XTest keys: the user's terminal holds
  the X focus.
- MAME runs `getbassur` at ~30-55% speed here; long reference captures take
  minutes: run them in the background.
