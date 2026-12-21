# CLAUDE.md: lasting knowledge for Reel603 (folder SegaBassNative)

Loaded on every request: keep it under ~120 lines. Area notes live in
`.claude/rules/` (loaded only with those files), procedures in
`.claude/skills/` (loaded when used). Start a session with PROGRESS.md's
**Current stage** only (`sed -n '/^## Current stage/,/^## Goal/p' PROGRESS.md`;
its **Hand-over** block first), `git status`, `git log --oneline -5`; read
TECHNICAL.md by section as the task needs (`grep -n '^##' TECHNICAL.md`),
never whole. Nothing important may live only in a conversation.

## The project

A native Linux port of **Get Bass: Sega Bass Fishing (Upright)** (Sega Model 3
**Step 1.0**, 1997; MAME set `getbassur`, parent `bassdx`) that can be
**shared**: the project holds only our own code and the player brings their
own ROMs. Our PowerPC 603e interpreter and model of the board; the Real3D's
3D and the tile generator's 2D drawn by **our own Vulkan renderer** (any
resolution, widescreen); **SDL3** for window, sound and controls. The plan
for what comes next (Cab603's pieces, Android, menus from the game, water,
a new name): `docs/plans/ROADMAP.md`.

The user's zip `roms/bass.zip` **is** MAME's `getbassur` (TECHNICAL 1); it
lacks only the billboard's Z80 ROM `epr-18022` (not needed).

**Independent of snicolast's code** (user, 2026-11-30): nothing from
SegaRally2Native, LostWorldNative, or what was built on them:
**`../Daytona2Native` and `../ScudRaceNative` are off limits** (not their
`src/`, `tools/`, `third_party/`; not their layouts or names).
**`../Cab603` is ours** (MIT, clean room; it began as a copy of this
project): its code, tools and docs may be used here.

References (read, run, compare; never committed):
- **MAME 0.289** (BSD-3): may be **adapted**, licence and credit kept
  (`THIRD_PARTY.md`). `ref/mame-src` (sparse, tag `mame0289`). `mame
  getbassur` runs the whole game. Skill `mame-reference`.
- **Supermodel** (**GPL-3**): source `../Daytona2Native/Supermodel/Src`, our
  run copy `ref/supermodel/`. **Read it and run it; never copy or
  translate its code.** Findings in our own words, checked. Skill
  `supermodel-reference`.

## What may be shared

**May be committed:** our code (`src/`, `tools/`, build scripts), compatible
third-party code with notices (`THIRD_PARTY.md`), maps of the program
(addresses and our notes, no disassembly listings), docs in our own words.
**Never:** ROMs or anything decoded, extracted or translated from them
(`data/`, `build/`, `cache/`, `out/`, `dist/`, captures, screenshots); compiled builds.

Commits as `robotdevl1 <360178232+robotdevl1@users.noreply.github.com>`
(local git config; check `git config user.email`). Remote: the **public**
GitHub repo `robotdevl1/Reel603` (renamed from SegaBassNative, made public
2026-12-21; `origin`); push only when the user asks. Public: check before
a push that nothing from the ROMs or naming the user goes in. Never anything naming the user (name, e-mail,
home paths), never a `PROMPT.md`. Our code is MIT (holder "robotdevl1").

## Layout

| Path | What |
|---|---|
| `src/cpu/` | PowerPC 603e interpreter (rule `cpu-board`) |
| `src/board/` | Model 3 board: map, IRQs, MPC106, 53C810, Real3D DMA, JTAG, EEPROM, RTC, I/O (rule `cpu-board`) |
| `src/video/` | tile generator, scene walk, Vulkan renderer, `shaders/` (rule `video`) |
| `src/sound/` | 68000 (Musashi) + SCSP (rule `sound`) |
| `src/ui/`, `src/main.cpp` | front end, settings, bindings, logo; the window `SegaBass` (rule `ui`) |
| `src/tools/` | `bass_headless` (no window; `--gpu` pictures), `press.h` input scripts |
| `core/` (submodule: core603), `src/reel/`, `cmake/reel603.cmake`, `core603.conf` | Reel603 on core603 (core split phase 3; TECHNICAL 15): `reel603_headless`, the window `reel603` in `build-core/` |
| `src/reel/android/`, `tools/dev/make_icon.py` | the Android app's part (id, activity, name, icon; the icon made by the script; TECHNICAL 15j) |
| `tools/romtool.py` | zip -> `data/*.bin` (chips by CRC) |
| `tools/mame/`, `tools/dev/` | MAME Lua (`shots.lua`, `trace.lua`, `pcs.lua`, `dump.lua`); `vpad.py` (a uinput pad for Supermodel) |
| `tools/package/`, `tools/build_ubuntu24.sh` | Reel603's packages (Linux; `PLAY-windows.txt` for core's `build_windows.sh`) -> `dist/` |
| `docs/HISTORY.md`, `docs/plans/` | finished work by stage; plans for big work |
| `assets/fonts/` | Outfit (OFL), embedded at build time |
| `roms/`, `data/`, `build/`, `build-core/`, `build-win/`, `build-android*/`, `cache/`, `out/`, `save/`, `ref/`, `dist/`, `SegaBass` | not in git |

## Core commands

```
./build.sh                                         # roms -> data/, build/, ./SegaBass
cmake --build build --parallel 2>&1 | grep -E "error|warning:"   # rebuild, errors only
build/bass_headless --frames 3600 --shot-every 300 --out out/t1          # 2D layers only
build/bass_headless --frames 4200 --no-sound --press 2000:coin,2100:cast,2400:cast,2700:cast,3600-3630:cast \
  --shot 4200 --gpu 640x360 --wide --out out/g     # into fishing at the LODGE; GPU picture
timeout 60 ./SegaBass --windowed --size 960x540 --frames 1500   # a short window test
tools/build_ubuntu24.sh                            # Reel603 package (shareable) -> dist/Reel603.tar.gz
core/tools/build_android.sh --app                  # Android APK -> build-android-app/reel603.apk (no --app: ARM64 reel603_headless)
core/tools/build_windows.sh --package              # Windows (MinGW) -> dist/Reel603-win64.zip; core/tools/dev/win_check.sh under Wine
cmake -S . -B build-core -G Ninja -DREEL_CORE=ON && ninja -C build-core reel603 reel603_headless   # on core603 (submodule core/; -DCORE_DIR=../core603 to change both)
```
More: the rule for the area being edited; the skills.

## How to work

1. **One task per session**: do it, test, update the docs, commit; then the
   user can `/clear` (cheap) rather than `/compact`. **End every task with
   a hand-over**: rewrite the Hand-over block in PROGRESS.md's Current
   stage (date, branch, what was done, **Next**: the one next task with its
   first commands and where its plan lives, what waits on the user), move
   the old block to the end of `docs/HISTORY.md`, commit; the last reply
   says it is ready for `/clear`. **"continue"** after a `/clear` means:
   read that block (and `git status`, `git log -3`) and do its Next task
   without asking again, unless it waits on the user.
2. **Find out, don't guess**: MAME has the hardware; Supermodel second.
   Guesses are written as guesses.
3. **Keep the context small**: facts from commands that print a few lines
   (`head`, `tail`, `grep`, counts), never raw dumps or long logs; one
   contact sheet (`magick montage`) instead of many pictures; long
   searches and trace diffs in a subagent that returns only the answer;
   long runs (MAME, Supermodel) in the background.
4. **Log every finding** in TECHNICAL.md (what, where, how found; own
   words; each under its own `###` heading so it can be read alone);
   README when the player's view changes; this file and the rules when a
   rule, command or layout changes. Correct a wrong note at once.
5. **Test in the real program** and look at the pictures; say what was and
   was not checked. Test windows pop up on the user's desktop: short
   (`timeout`). Never send XTest keys; a uinput pad may drive Supermodel.
6. Architecture changes: plan first (plan mode), then build.
7. Commit after each step: one subject, plain English with specifics, the
   session's attribution lines at the end.

## Gotchas

- `bass.zip` is `getbassur`, not `bassdx` (program chips `epr-20643..20646`);
  MAME needs the name `getbassur.zip` (the `ref/roms` link).
- MAME's `init_bass` sets `m_step15_with_mpc106`: the **MPC106** layout and
  the 53C810 at `0xF9000000`, though Step 1.0 (66 MHz).
- On the Upright the game starts with **cast** (IN2 bit 0), not start.
- Headless runs repeat exactly (fixed RTC; `BASS_RTC=0` for the host's);
  the window's do not.
- `bass_headless` shots are the tile layers only; `--gpu WxH` for the 3D.
- Looks and speed are aimed at the user's Beelink SER8 (Radeon 780M,
  Bazzite); keep this laptop (Intel HD 620) working.
- Python here has `python-pillow` and `python-numpy`; `magick` and ffmpeg too.

## Compact instructions

When compacting keep: the task in hand and its next step, the last finding
or failure (numbers, addresses), files changed and not yet committed, and
any decision the user made. Drop tool output already written into the docs.
