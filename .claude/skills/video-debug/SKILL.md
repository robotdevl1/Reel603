---
name: video-debug
description: Debug a picture problem in Reel603 (3D or 2D wrong, missing, too dark, hazed, misplaced): the headless commands and the M3_* switches for the scene walk, the renderer and the tile generator. Use before changing src/reel/'s water, fish or look, or core/src/core/video/.
---
# Picture debugging (TECHNICAL 4, 8, 12, 14)

Work on one frame, at a small size, and look at one contact sheet.

```
build/reel603_headless --save out/x/s --frames F --shot F --gpu 640x360 --wide --no-sound --out out/x   # 3D + 2D
build/reel603_headless --save out/x/s --frames F --shot F --out out/x                                   # 2D layers only (CPU)
build/reel603_headless ... --shot F --gpu 640x360 --dump-3d --out out/x    # also fNNNNN.pic, then without a game run:
build/reel603_headless --from-3d out/x/fNNNNN.pic --gpu 640x360 --variants --out out/y                  # each viewport alone
magick montage out/x/f*.png -tile 6x -geometry +0+0 sheet.png
```
Frames that show things (a new save, fixed RTC): attract title ~8150-8300,
HOW TO PLAY's cast view ~8450-8900, underwater lure demos ~5000-6200;
a game: `--press 2000:coin,2100:cast,2400:cast,2700:cast,3600-3630:cast`,
the LODGE's cast view at 4200.

3D switches (`reel603_headless`, also `reel603`; read in `core/src/core/`,
where `grep -rn '"M3_'` lists them all with a comment):
- `M3_SKIP_TEX=hex,hex`: leave those textures out (009230 = the lake's
  surface). `M3_ONLY_VP=N`: only viewport N. `M3_HIDE`, `M3_NO_CULL=1`
  (back faces drawn), `M3_NO_FOG=1`, `M3_SUN_MAME=1` (the sun's z as MAME).
- `M3_PRINT_VP=1`: the viewports; `M3_PRINT_MODELS=1`: models with node and
  place; `M3_DUMP_VP`: a viewport's polygon headers; `M3_PICK=x,y`: the
  triangles over a point of the 496x384 screen, nearest first.
- `M3_CLEAR_MAGENTA=1`: where nothing is drawn. `M3_NO_LAYERS=1`: the 3D
  alone. `M3_GPU_CPU=1`: prefer a CPU Vulkan device (llvmpipe).
- `M3_WATER_PLAIN=1` (Enhanced water drawn as Clear's surface: the pass
  alone), `REEL_WATER=slope,speed,down,glint` (its numbers).
- `M3_CRT=1..4` (`M3_CRT_LINES`, `M3_CRT_GAPS`, `M3_CRT_CURVE`,
  `M3_CRT_SCREEN=1920x1080` with a small `--gpu`): the CRT look in headless
  pictures (core TECHNICAL 5p). `M3_SHADOW_ALL=1`: the live shadows' code in
  every draw, as before (5k).

2D switches: `M3_LAYERS=1` (each tile layer alone, `_layerN`),
`M3_PRINT_SCROLL=1`, `M3_PRINT_LINES=1`, `M3_PRINT_MASK=1`,
`M3_MASK_MAME=1` (MAME's stencil bit order).

The first program's `BASS_SCENE_STATS` (polygons by texture),
`BASS_DUMP_SHEETS` and `BASS_DUMP_TILEGEN` have no twin in core: add one
there, or build the branch `old-program` in a worktree (`git worktree add`).

Compare: skill `supermodel-reference` (the look) or `mame-reference`
(the hardware; no water translucency there). Write what is found in
TECHNICAL under its own `###`.
