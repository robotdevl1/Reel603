---
paths:
  - "src/ui/**"
  - "src/main.cpp"
---
# Window, menus, controls (TECHNICAL 3c, 9, 13)

Files: `frontend.*` (title, main menu, Settings, Controls, Game options,
Credits, pause), `canvas.*` (text atlas in Outfit, rounded panels),
`settings.*` (`save/settings.ini`), `bindings.*` (every cabinet input to a
key and a pad input), `logo.*` (the logo cut from the attract's title,
tile layers 1-2 -> `data/logo.png`).

Test windows pop up on the user's desktop: short (`timeout`). Never send XTest keys.
```
timeout 60 build/SegaBass --data data --save out/w --windowed --size 1280x720 --frames 5300 \
  --press 2000:coin,2100:cast --shot-at 3950,4500 --shot-dir out/win   # the real window, scripted; F12 by hand
build/bass_headless --menu-shots --gpu 1920x1080 --out out/menu       # every menu as PNG
build/bass_headless --extract-logo data/logo.png                      # the logo again
```
- Game options are written into the EEPROM when the game starts
  (region: export = English; coin setting 27 = free play).
- The boot (two 2.5 s delay loops) is fast-forwarded; the boot screen is
  black (user: no progress bar).
