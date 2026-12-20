---
paths:
  - "src/cpu/**"
  - "src/board/**"
---
# CPU and board (TECHNICAL 2, 3, 5, 12)

Files: `src/cpu/ppc.*` (603e interpreter: integer, FPU, string / multiple,
SPRs, BATs stored, no MMU translation, decrementer, time base at bus/4),
`src/board/model3.*` (memory map, IRQs, MPC106 config, 53C810 SCRIPTS
subset, the boot fast-forward), `real3d.*` (Real3D memories, DMA, texture
uploads), `devices.h` (EEPROM 93C46, RTC 72421, 315-5649 I/O, JTAG).

- PowerPC big-endian; buses 64 bits wide, MAME's masks (`ACCESSING_BITS_56_63`
  = the lowest address's byte). PCI devices (MPC106, 53C810, Real3D DMA)
  little-endian: byte-swapped on the way.
- The 53C810 runs **one** memory move per start (single-step interrupt);
  running a whole script at once broke texture uploads.
- Analog inputs sit on the game's own calibration in the EEPROM (bytes
  0x26-0x34), not on 0x80 (TECHNICAL 3a).
- After a change to the CPU, timing or a device's reads: the same run with
  `BASS_NO_LOOP_SKIP=1` and without must give the same RAM
  (`--dump-ram`, `cmp`); say so in the commit.
- Unmapped accesses expected: the comm-board probe at `0xC0000000` only.
- Program facts (addresses, our words): TECHNICAL 12; who touches what:
  skill `study-routine`.
