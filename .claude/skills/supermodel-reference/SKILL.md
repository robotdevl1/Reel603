---
name: supermodel-reference
description: Run Supermodel headless on getbassur and capture pictures to compare the look (water, light, fog, colours) with ours. Read and run only (GPL-3): never copy or translate its code.
---
# Supermodel as the look's reference (TECHNICAL 14)

Our copy `ref/supermodel/` (binary, Config, Assets; `ROMs/getbassur.zip` ->
`roms/bass.zip`). If missing: copy them from
`../Daytona2Native/supermodel-0.4-20261116-git-0b82a98/` (Supermodel's own
build; nothing else of that folder) and make the link.

1. Run from its folder, in the background (~2 min for 110 s of game):
   ```
   cd ref/supermodel && timeout 200 python3 ../../tools/dev/vpad.py --sync '' \
     --press "36:coin" --shots $(seq -s, 10 3 110) --shot-dir ../../out/sm --size 992x768 --end 112 \
     -- ./supermodel ROMs/getbassur.zip -no-sound -true-hz -res=992,768
   ```
   gamescope headless + a uinput pad (pad buttons: 1 = cast, 9 = start,
   10 = coin; `tools/dev/vpad.py`'s header). Starting a game from the pad
   does not work yet (TECHNICAL 14).
2. `for f in out/sm/t*.png; do magick $f -alpha off $f; done`, then one
   sheet with `magick montage ... -tile 9x -geometry +0+0` (ffmpeg's tile
   came out grey).
3. Its attract: title ~40 s, HOW TO PLAY's cast view ~44-80 s, the lure
   demos after; ours: skill `video-debug` for the matching frames. Compare
   the same scene side by side (`magick A B +append`), and numbers
   (`-crop ... -format '%[fx:mean.r*255] ...' info:`).
4. Findings in our own words in TECHNICAL; Supermodel's source may be read
   to understand, never copied.
