# ROADMAP.md: what comes next (written 2026-12-20)

The user asked (2026-12-20): what to improve, what Cab603 has that Bass
could use, title and menus from the game's own assets, a better renderer
and water, a comparison with gameplay footage, an Android version with
the same improvements and GPU driver options, and a new name. This is the
answer as a plan. Findings behind it: TECHNICAL.md 14.

## 0. The decision that comes first: one core or two

`../Cab603` started as a copy of this project (2026-12-02) and has grown
past it: an in-program ROM import, a recompiler (MIR JIT, code cache kept
on the player's machine), game / scene / sound threads, motion smoothing,
MSAA, texture filtering, enhanced light, bloom, a Vulkan 1.1 path, menus
in the arcade look made from the game's own font and attract, Windows,
Android with custom GPU drivers, tests, release CI and a guide. It
already runs two Model 3 games (Step 2.1 and Step 1.5) on one core.

- **A. Port piece by piece** into Reel603. Each piece adapted to
  our older core; every later fix made twice. Weeks of work, two cores.
- **B. One core for both** (recommended): Bass becomes a game on Cab603's
  core (as Scud did), or the core moves into a library both use. The
  Step 1.0 differences are small and known (66 MHz, MPC106 layout, the
  53C810 at `0xF9000000`, SCSP only, no DSB, analog rod / reel inputs,
  TECHNICAL 2-3, 3a); everything below comes with it, Android included.
  This project keeps its own name, docs and Bass-only code (controls,
  water, menus).

**Decided (user, 2026-12-20): option B as a separate shared core** (not
Bass inside Cab603: a fishing game would confuse a racing project), each
game its own project; a cartridge-shelf collection app possibly later.
The plan: `docs/plans/CORE_SPLIT.md`.

## 1. Shareable and multi-platform (Cab603's, adapted)

1. ROM import in the program (Cab603 `src/board/romset_import.*`, miniz;
   `roms/`, the window, EmuDeck / RetroDECK / MAME folders); the logo and
   pictures made at first start (PREPARE screen); `check_sharing.py`; the
   package then holds no game data.
2. `src/platform/` (files, threads, env, console, mapped ROMs, GPU
   driver), the Windows build (MinGW), version from git.
3. The recompiler (`src/recomp/`): needed on phones, not on the PC.
4. Threads (game / scene / sound), triple buffer; motion smoothing for
   120 / 144 Hz screens.
5. Android: SDL's activity, `tools/build_android.sh`, the Vulkan 1.1 path,
   volk, Settings > GPU driver (libadrenotools: Turnip on Adreno, Mali
   drivers too), speed and heat settings. **Controls: a game controller only** (user,
   2026-12-20: no touch-screen buttons for now); the rod on a stick, the
   reel on a trigger or stick, cast on a button, as on the desktop.
6. Tests (`ctest`), game-level regression runs (**done** 2026-12-23,
   `tools/dev/regress.sh`, TECHNICAL 15o), release CI with release
   notes.

## 2. Title screen and menus from the game's own assets

Done already: the logo cut from the attract's title screen (tile layers 1
and 2, `data/logo.png`). To do, as Cab603 10c did for Daytona:
1. **Done** (2026-12-21, TECHNICAL 13 "The attract's title screen is
   2D"): core603's `--dump-3d` / `--from-3d` and `pic_tilemap.py` work on
   Get Bass unchanged. Found: the title's lake and boat are tile layer 2,
   not 3D; the title's text is laid-out strings, not a font.
2. Map the game's fonts in tile RAM: the outlined "PRESS START BUTTON"
   letters, the HUD's "LINE OUT" / "TOTAL WEIGHT" letters, the HOW TO PLAY
   captions' font. **Looked** (2026-12-21, TECHNICAL 13 "The game has no
   letter font"): none of them is a font; the only ASCII font is the
   test menu's plain 8x8 one (no outline); the ranking's big initials are
   per-row blocks. **Chosen** (user, 2026-12-21): the ranking's big
   initials (B). **Found** (TECHNICAL 13 "The ranking's letters made to
   show the whole set"): written into the ranking in backup SRAM at frame
   7000 of the logo run, the scroll at ~7400-7800 shows all 41 characters
   (A-Z, 0-9, & # ! . space) in the game's look.
   **a and b built** (2026-12-21; TECHNICAL 13 "The ranking's letters
   cut on the logo's run", core603 docs/TECHNICAL 2j): the run, the form,
   letters of their own widths (user's choice), Cab603 byte-equal. **c
   built** (2026-12-21; TECHNICAL 13 "Our glyphs in the ranking's
   style"): lower case as small capitals, the signs, `logo_version` 2.
   Left: the menus' colours and layout (chosen and built 2026-12-21: C).
   **Plan (agreed 2026-12-21; an architecture change in core603):**
   a. Core, `ArcadeLook` (`arcade_look.h`) gains a game's own font run:
      `font_step(Model3&, f)` called each frame of `run_to_logo` (Bass:
      the backup poke at 7000) and `font_cut(const Model3&, f, GameFont&)`
      called until it says done (Bass: each triple's row cut from tile
      layer 1, `TileGen::draw_one`, at fixed frames and places found
      here). The run goes on to the last cut's frame if later than the
      title's (it is not: 7800 < 10816).
   b. Core, the font's form: today a fixed 8x16 cell, two colours (black
      outline, a white body tinted when drawn). New: a `GameFont` with its
      own cell size (Bass ~24x32 at the game's pixels: measured when cut)
      and `full_colour` (drawn untinted; the selected row marked by the
      panel / a brightness, not the tint). Canvas (`canvas.cpp`,
      `game_text`, `game_text_at`, the atlas) and the layout code in
      `run.cpp`, `prepare.cpp` that use `GAME_GLYPH_W/H` take the cell
      from the font; the 8x16 fonts (Cab603's) keep working byte-equal.
      Wider letters (~0.75 of their height, not 0.5): rows of the menus
      need a smaller `game_k` or the font drawn narrower (to see in
      pictures).
   c. Reel603 (`src/reel/reel_look.cpp`, a new `reel_font.*`): the codes
      map; the characters the game lacks made by our code in the same
      style (a black outline, the yellow-orange-red ramp taken from a cut
      letter), as core's `OWN` row does for Cab603's 8x16 fonts. Only what
      is needed (user, 2026-12-21): for file names and folder paths
      `/ \ : - _ ( ) ' , ~` and lower case; for sliders and choices the
      arrows `◀ ▶` (and `↑ ↓`), `%`, `+`, `·`; `?` for questions. Lower
      case proposed as **small capitals** (a capital drawn ~75% high on
      the baseline), so a path keeps its case without a second alphabet.
      Written as `data/getbassur/font.png` with its cell size;
      `logo_version` raised.
   d. Checks: Cab603 against this core (fonts, titles byte-equal; its
      regress), Reel603's PREPARE, main menu, pause and Game options
      pages in pictures (16:9 and 4:3), Android and Windows builds.
   **Agreed** (user, 2026-12-21): the plan; the letters keep the game's
   yellow-to-red ramp ("fun, the style of the game"), so the menus'
   colours are to be chosen to go with it (e.g. the ranking's own: its
   blue-to-purple-to-red title bar, the teal column heads, the black
   outline; the selected row by a bar behind it, not a tint): mock-ups
   in pictures for the user before step b's colours are fixed.
   **Mock-ups made** (2026-12-21; TECHNICAL 13 "The menus' colour and
   layout mock-ups", `out/ui/menu_mockups.png`): A / B / C (the ranking's
   blue-purple-red band; teal edges with a blue-purple or green bar; gold
   edges with a purple bar) and layout L (one label size a page).
   **Chosen and built** (user, 2026-12-21): C, every label at the smaller
   size, no Menu colour row (core's `ArcadeLook::menu_*`).
3. The title picture: the attract's GetBass title (frames ~8150-8300 from
   a new save) is a 2D bitmap (layer 2, 496x384): it can only be scaled,
   4:3. For a picture at the window's size, wide, an attract moment in 3D
   (the bass jumping, the jetty at dawn), chosen by the user; core's
   `ArcadeLook::title_frame` then names it (`src/reel/reel_look.cpp`).
   **Chosen** (user, 2026-12-21): the tutorial's bite scene, frame
   **10816** (the bass with the lure in its mouth, full-screen 3D),
   **mirrored** so the fish faces the menu on the left (since 2026-12-21
   **not mirrored**, the user's choice: its body on the left), its plain blue
   backdrop (one flat colour, RGB 37,140,255, 39% of the picture) replaced
   by a gradient, soft light shafts, a faint shimmer at the top and a few
   motes (user: mock-up E "a good start", its shimmer to look more real
   but still arcade). Proposed, not yet agreed: mock-up **I4** of
   `tools/dev/title_backdrop_mock.py`: the shimmer as a caustic net (the
   edges of jittered cells, two sizes laid over each other, bent by a
   smooth wave field, brighter in patches, larger overhead and fading
   toward the horizon), over E's gradient, light shafts and motes.
   User: is that pattern not in the game? It is (TECHNICAL 13 "The game's
   caustic texture"): proposed now **J2**, the game's own caustic texture
   on the surface overhead in perspective, over E's gradient and shafts,
   matching the light on the lake floor in the same picture.
   **Built** (2026-12-21; TECHNICAL 13 "The title picture built"). Left:
   the core's title screen has a black-and-white checkered strip above
   "PRESS START BUTTON" (Cab603's racing look), wrong for fishing
   (**idea**, user 2026-12-21: replace it by a strip of the game's own
   lures, small, repeating and alternating, e.g. crankbait, spinnerbait,
   worm in turn: the small lure icons of the attract's BIG BASS RANKING
   (frames ~7500, ~15300; TECHNICAL 13 "The game has no letter font"),
   cut from tile RAM at run time like the logo;
   core's `ArcadeLook` would need a hook for the strip's picture;
   **found** 2026-12-21: nine lures, the ranking's +4 high byte, in tile
   layer 1 x 240-311, cut on the font's run; mock-ups A-D shown, TECHNICAL
   13 "The ranking's lure icons"); **built** with the user's choice D
   (the lures bare at 2x, every other one turned); the
   faint blue round the weeds' tips (**done** 2026-12-22, TECHNICAL 13 "The
   title picture's fogged weeds and rocks"); a moving backdrop: **done**
   2026-12-22 (TECHNICAL 13 "The title picture's water moves").
   To build: core's `ArcadeLook` gains a flip and a game hook on the drawn
   picture (Reel603's backdrop in `src/reel/`), done once when the title
   is made, no per-frame cost; an animated shader could come later.
4. Menus in that look (font, colours from the HUD's blue bars, the yellow
   HOW TO PLAY panels), our own background shader retired.
   **Done** (2026-12-22; TECHNICAL 13 "The rest of the menus in the
   look"), in the ranking's colours (the user's choice C) in place of the
   HUD's: the pause, ROMs, the first start; the old background not drawn.

## 3. Picture: renderer and water

What the comparison found (TECHNICAL 14): the same scene in ours and in
Supermodel is close (our water ~20 levels brighter, the jetty's
reflection weaker); the pale haze in our fishing shots is the game's own
LODGE fog (start 0.28, lavender), not a fault of ours; the footage the
user linked is the **PC port** (Dreamcast conversion: "DC STAFF" in its
credits), whose darker, more opaque teal water is not the arcade's look.

1. **Settings > Water: Arcade / Clear** (small). **Done 2026-12-22**
   (TECHNICAL 14 "Clear water"; under water too: half the fog). The plan was: the surface mesh
   (`tex0 009230`, translucent 18/32, facing up) drawn more transparent,
   the game's lake fog lighter on what is below it.
2. **Fish seen while casting** (study first). **The look done
   2026-12-22** (the user's wish: faded into the water with depth, a little
   blurred; Clear only; TECHNICAL 14 "The fish shapes"). **(a) and (b)
   answered 2026-12-22** (TECHNICAL 14 "The real bass during the cast"):
   the shapes are the real 15 bass (true x and z, not their depth), and the
   bass models and textures are loaded during the cast. **Done
   2026-12-22** (user's choice A): the real bass drawn under the surface at
   their place, depth and heading, x1.5 (TECHNICAL 14 "The real bass drawn
   in Clear"). The plan: In the cast view the game
   sends only the mirrored world (the reflection), the surface and small
   dark-blue fish shapes: no lake bed, no bass models. Find out (a) what
   the blue shapes are and whether they follow the real bass, (b) whether
   the underwater models stay in culling RAM / VROM during the cast so we
   could draw them under the surface, (c) else make the shapes stronger.
   With a surface lure the view already shows the bass below (checked
   2026-12-01); check again with Clear water.
3. **A modern water shader** (Enhanced, the arcade's kept as default).
   **Done 2026-12-22** (TECHNICAL 14 "Enhanced water"; core TECHNICAL 5e).
   Left, if wanted: a rippling surface seen from below. The plan was:
   the surface drawn by our own shader: animated normals from the game's
   microtexture, Fresnel between the game's reflection viewport (drawn to
   a texture) and what is under the surface, depth tint, sun glints.
4. From Cab603's renderer: MSAA with alpha to coverage, Smooth / Sharp
   texture filtering, enhanced light with the Real3D's specular, bloom:
   **done** (2026-12-22; TECHNICAL 14 "The look's settings in Get Bass"):
   in core already; bloom tuned for the lake, the rest right as it was.
5. Widescreen: the area card ("AREA 1 LODGE") shown once: **done**
   (2026-12-22; TECHNICAL 14 "The area cards in widescreen"). Marquees drawn
   whole (Cab603 "Only marquees are drawn whole"): in core already.
6. Live shadows for the angler and the boat: **done** (2026-12-23; TECHNICAL 14 "Live shadows").

## 4. A new name

The repo name holds Sega's name; a shared project is safer without the
game's or the company's marks (as Cab603: a cabinet, a CPU). Candidates:
**Reel603** (the reel + the 603e, Cab603's sibling); **chosen by the user
2026-12-20**, with **core603** for the shared core. **Done**: the packages,
the Android app and the repo on 2026-12-21; on 2026-12-22 the first program
(`SegaBass`) was removed and `./build.sh` builds `reel603` (TECHNICAL 15k).
Only the user's own folder still has the old name.
