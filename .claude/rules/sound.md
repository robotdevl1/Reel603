---
paths:
  - "src/sound/**"
---
# Sound board: 68000 + SCSP (TECHNICAL 11)

Files: `sound_board.*` (Musashi 68000, its map, the MIDI link at 31250
baud, `play_track`), `scsp.*` (ours after MAME's scsp.cpp: slots,
envelopes, LFOs, FM, timers, DMA, DSP), `musashi/m68kconf.h` (Musashi is
fetched at a pinned commit).

```
build/bass_headless --frames 3000 --out out/a --wav out/a.wav     # the attract's sound
build/bass_headless --jukebox 0x18 --seconds 30 --out out/juke   # one piece of music (A0 10 nn)
BASS_LOG_UART=1 build/bass_headless ...                          # the main board's sound commands
```
- Sound starts ~22 s in (at the SEGA logo). The level (peaks ~4,500) is
  not yet checked against `mame -wavwrite`.
