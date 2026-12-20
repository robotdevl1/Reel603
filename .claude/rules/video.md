---
paths:
  - "src/video/**"
  - "src/tools/headless.cpp"
---
# Tile generator, scene walk, Vulkan renderer (TECHNICAL 4, 8, 14)

Files: `tilegen.*` (the 2D layers on the CPU: palette, priority, line
scroll only with the layer's bit 15, stencil bit 15 = leftmost column),
`scene.*` (the Real3D walk: viewports, nodes, matrices, models from
polygon RAM / VROM -> view-space triangles with per-vertex light),
`vk_renderer.*` (Vulkan 1.3, dynamic rendering; per viewport priority:
cleared depth, opaque, then translucent last-to-first), `shaders/model.frag`
(raw texel sheets decoded per format, fog, translucency), `layer.*` (2D),
`ui.*` (the front end's canvas).

```
build/bass_headless --frames F --shot F --gpu 640x360 [--wide] --out out/x    # one 3D picture
BASS_SCENE_STATS=1 ... --shot F          # polygons by tex0 / flags / colour (pipe to grep -v 'sound:\|^frame')
BASS_SKIP_TEX=009230 ...                 # leave out polygons by tex0 (009230 = the lake's surface)
magick montage out/x/f*.png -tile 6x -geometry +0+0 sheet.png   # one contact sheet
```
Every other `BASS_*` switch: skill `video-debug`. A new switch goes there.

- Back faces are culled (the lake surface is two meshes: opaque facing
  down, translucent facing up); double-sided polygons are lit from their
  other side.
- Fog is the game's, per viewport (start + depth x density, x the polygon's
  light modifier); the LODGE's lavender haze is the game's (TECHNICAL 14).
- Supermodel is the look's reference (skill `supermodel-reference`); MAME
  draws no translucency for the water.
