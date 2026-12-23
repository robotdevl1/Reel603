---
paths:
  - "src/reel/**"
  - "src/reel_main.cpp"
  - "src/reel_headless_main.cpp"
  - "cmake/reel603.cmake"
---
# Get Bass's part of Reel603 (TECHNICAL 13-15)

Files in `src/reel/`: `reel_module` (the core's hooks, menu music),
`reel_cabinet` (controls -> the board's bytes), `bass_eeprom.h` (the
analog calibration), `reel_settings` / `reel_rows` (our settings and the
arcade's Game options), `reel_look` / `reel_font` / `reel_backdrop` (logo,
letters, title picture), `reel_water` / `reel_bass` (Clear and Enhanced
water, the fish), `reel_shadow` (live shadows on the boat), `reel_headless` (its options for the headless tool).

- Analog inputs sit on the game's own calibration in the EEPROM (bytes
  0x26-0x34), not on 0x80 (TECHNICAL 3a).
- Game options are written into the EEPROM when the game starts (region:
  export = English; coin setting 27 = free play; TECHNICAL 3c).
- The boot (two 2.5 s delay loops) is fast-forwarded; the boot screen is
  black (user: no progress bar).
- With the water on Arcade the pictures must stay byte-equal to before.
- `build/reel603_headless --arcade-pieces out/arc --gpu 1920x1080`: the
  menus' letters and title picture, nothing else run.
- Tests in the window: rule `core` ("Tests in the window").
- Pictures: skill `video-debug`; the look's reference: skill
  `supermodel-reference`.
