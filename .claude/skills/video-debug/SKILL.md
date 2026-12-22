---
name: video-debug
description: Debug a picture problem in SegaBassNative (3D or 2D wrong, missing, too dark, hazed, misplaced): the headless commands and every BASS_* switch for the scene walk, the renderer and the tile generator. Use before changing src/video/.
---
# Picture debugging (TECHNICAL 4, 8, 12, 14)

Work on one frame, at a small size, and look at one contact sheet.

```
build/bass_headless --frames F --shot F --gpu 640x360 --wide --no-sound --out out/x   # 3D + 2D read back
build/bass_headless --frames F --shot F --out out/x                                   # 2D layers only (CPU)
```
Frames that show things (a new save, fixed RTC): attract title ~8150-8300,
HOW TO PLAY's cast view ~8450-8900, underwater lure demos ~5000-6200;
a game: `--press 2000:coin,2100:cast,2400:cast,2700:cast,3600-3630:cast`,
the LODGE's cast view at 4200.

3D switches (`bass_headless`, also `SegaBass`):
- `BASS_SCENE_STATS=1`: the shot frames' polygons by tex0 / flags / colour
  (filter: `2>&1 | grep -v 'sound:\|^frame\|irq\|scene:\|vp pri'`);
  `BASS_DUMP_POLYS=N` with it: raw headers.
- `BASS_SKIP_TEX=hex,hex`: leave those tex0 out. `BASS_ONLY_VP=N`: only the
  Nth viewport with polygons. `BASS_NO_CULL=1`: back faces drawn.
  `BASS_NO_FOG=1`. `BASS_SUN_MAME=1`: the sun's z as MAME has it.
- `BASS_VP_LIGHT=1`: each viewport's fog colour / start / density and sun,
  every 300 frames. `BASS_DUMP_SHEETS=1`: both texture pages as PNG.
- `BASS_GPU_CPU=1`: prefer a CPU Vulkan device (llvmpipe).

reel603_headless (on core): `M3_WATER_PLAIN=1` (Enhanced water drawn as Clear's
surface: the pass alone), `REEL_WATER=slope,speed,down,glint` (its numbers).

2D switches: `BASS_SHOW_TILEGEN=1` (layer registers, per-layer pictures),
`BASS_DUMP_TILEGEN=1` (scroll registers, line tables, stencil ->
`OUT/tilegen_fN.txt`), `BASS_PRINT_MASK=1`, `BASS_MASK_MAME=1` (MAME's
stencil bit order), `BASS_WATCH_LINESCROLL=1`.

Compare: skill `supermodel-reference` (the look) or `mame-reference`
(the hardware; no water translucency there). Write what is found in
TECHNICAL under its own `###`.
