# TECHNICAL.md: findings

Every finding with where it came from. Our own words; MAME 0.289 source
(`ref/mame-src`) unless said otherwise.

## 1. The ROM set (MAME 0.289 `-listxml`)

`roms/bass.zip` (35 files) is MAME's **`getbassur`** "Get Bass: Sega Bass
Fishing Upright" (clone of `bassdx`), driver `sega/model3.cpp`,
`model3_10` machine (Step 1.0), `init_bass`. Checked: every CRC matches;
missing only `epr-18022.ic2` (64 KB), the billboard (`segabill`) Z80 ROM:
a light-up sign on the cabinet, not needed by the game.

| Chips | Region | Load | What |
|---|---|---|---|
| epr-20643..20646 (.17-.20, 512 KB each) | user1 @0x600000 | 64-bit word-swapped interleave: .20 at +0, .19 +2, .18 +4, .17 +6 | CROM: the program (2 MB) |
| mpr-20256..20259 (.1-.4, 4 MB) | user1 @0x800000 | same interleave, .4 +0 ... .1 +6 | CROM0 (16 MB, banked) |
| mpr-20260..20263 (.5-.8) | user1 @0x1800000 | same | CROM1 |
| mpr-20264..20267 (.9-.12) | user1 @0x2800000 | same | CROM2 |
| (copy) | user1 0x000000-0x5FFFFF = user1 0x800000.. | | the fixed window below CROM is CROM0's first 6 MB |
| mpr-20270..20277 (.26-.33, 2 MB) | user3 | `ROM_LOAD_VROM` (16-bit words, 8-way) then `interleave_vroms()` | VROM part 1 (textures) |
| mpr-20278..20285 (.34-.41) | user4 | same | VROM part 2 |
| epr-20313.21 (512 KB) | audiocpu | 16-bit word swap | 68000 sound program |
| mpr-20268.22, mpr-20269.24 (4 MB) | samples | 16-bit word swap | SCSP samples (8 MB) |

`user1` is 0x8800000 bytes, mapped at `0xFF800000-0xFFFFFFFF` (offset 0-0x7FFFFF).
`init_bass` adds a banked window `0xFF000000-0xFF7FFFFF` = user1 +
0x800000 + bank*0x800000, where bank = `(~written) & 0xF` of the byte
written to `0xF0100008` (sys reg 0x08, top byte); reset bank 0.

### 1a. `data/` (made by `tools/romtool.py`)

- `crom.bin` 8 MB = CPU `0xFF800000-0xFFFFFFFF`, big-endian bytes. Each 64-bit
  word takes 16 bits from each of four chips (.20 high ... .17 low); each
  chip's 16-bit words are little-endian in the chip (hence MAME's WORD_SWAP).
  The first 6 MB are CROM0's first 6 MB (MAME's `ROM_COPY`).
- `crom_bank.bin` 48 MB: CROM0, CROM1, CROM2 (16 MB each) in the same order;
  the banked window `0xFF000000` shows 8 MB of it from bank*8 MB.
- `vrom.bin` 32 MB: the Real3D's VROM as 32-bit words, word addresses
  0x800000-0xFFFFFF (MAME's `m_vrom`, which is 64 MB with the lower half
  empty for a 32 MB set), stored little-endian. Built as MAME's
  `interleave_vroms`: each part's chips give 16-bit words in 16-byte groups
  (.27,.26,.29,.28,.31,.30,.33,.32 for part 1; .35... for part 2); output
  16-bit words alternate 8 from part 1 and 8 from part 2 with each pair
  swapped. Not yet checked against real textures.
- `snd_prog.bin` (68000, big-endian) and `snd_samples.bin` (8 MB).
- Boot code at `0xFFF00100` (checked with `unidasm -arch powerpc`): sets r13,
  puts the ASCII words "SEGA" and "M3" in r29/r30, then the MPC106's
  config address/data ports `0xFEC00CF8` / `0xFEE00CFC` in r27/r28.

## 2. Memory map (`model3_10_mem` + `init_bass`)

| Address | What |
|---|---|
| 0x00000000-0x007FFFFF | work RAM, 8 MB |
| 0x84000000-0x8400003F | Real3D status (read; bit 0x00000002_00000000 of word 0 = vblank, the rest toggles each read) |
| 0x88000000-0x88000007 | Real3D command (write: end of frame / display list swap) |
| 0x8E000000-0x8E0FFFFF | Real3D display list (culling) RAM, write |
| 0x98000000-0x980FFFFF | Real3D polygon RAM, write |
| 0xF0040000-0xF004003F | 315-5649 I/O (byte lanes 0xFF000000FF000000): inputs, EEPROM, analog |
| 0xF0080000-0xF008FFFF | sound: i8251 UART (MIDI to SCSP 1); offset 0 data, 4 control |
| 0xF00C0000-0xF00DFFFF | backup SRAM (128 KB) |
| 0xF0100000-0xF010003F | system: 0x08 CROM bank (top byte) / JTAG (byte 4); 0x10 IRQ enable (byte 4) / JTAG TDO (top bits); 0x18 IRQ state |
| 0xF0140000-0xF014003F | RTC 72421 |
| 0xF0800CF8 / 0xFEC00000-0xFEDFFFFF | MPC106 PCI config address |
| 0xF0C00CF8 / 0xFEE00000-0xFEFFFFFF | MPC106 PCI config data |
| 0xF1000000-0xF10F7FFF | tile generator character RAM |
| 0xF10F8000-0xF10FFFFF | tilemaps |
| 0xF1100000-0xF111FFFF | palette (RGB555) |
| 0xF1180000-0xF11800FF | tile generator registers |
| 0xF8FFF000-0xF8FFF0FF | MPC106 registers |
| 0xF9000000-0xF90000FF | NCR/LSI 53C810 registers (its SCRIPTS do the Real3D DMA) |
| 0xFF000000-0xFF7FFFFF | banked CROM |
| 0xFF800000-0xFFFFFFFF | CROM (fixed); reset vector 0xFFF00100 |

Mirrors: the `0xF0xxxxxx` I/O block mirrors at `0x0E000000` steps (`0xFExxxxxx`).

## 3. Board and timing (`model3.cpp`)

- CPU: PPC603e, 66 MHz core, 66 MHz bus.
- IRQs: one PPC external interrupt line = `(irq_enable & irq_state) || scsi_irq`.
  Bits: 0x02 vblank (scanline 384), 0x0C both set on every other scanline
  (MAME: every line except 384), 0x40 sound (a 1 ms timer while the UART
  control bit 0x20 is set; cleared by a write to the UART data), 0x10 net.
- Screen (MAME): 16 MHz pixel clock, 656x424 total, 496x384 visible: 57.5 Hz.
- PCI (MPC106 mode): config address word byte-swapped; device 13 = Real3D
  (ID `0x16C311DB`), 14 = 53C810 (`0x00011000`), 11 = unknown.
- Real3D DMA destinations (high byte): 0x88 end of display list, 0x8C display
  list RAM 2, 0x8E display list RAM 1, 0x90 VROM texture download, 0x94
  texture FIFO, 0x98 polygon RAM.
- Sound: the 68000 (11.29 MHz) with 2 SCSPs; the main board talks to SCSP 1's
  MIDI input through the UART.

## 7. MAME as the reference

- `ref/roms/getbassur.zip` -> `../../roms/bass.zip`; `ref/roms/segabill.zip`
  holds a zero-filled `epr-18022.ic2` (MAME warns, runs). Not in git.
- Runs at ~30-55% speed on this PC. 60 s with a snapshot every 240 frames
  (`tools/mame/shots.lua`, env `SHOT_EVERY`, `SHOT_FROM`): frame 480 the
  Japanese WARNING text (white on black, tile layer), 1200 the SEGA logo over
  animated water, then a lake with a jetty, a bass swimming, a lure on the
  water with "PRESS START BUTTON", "CREDITS 9" (MAME's default coins).
  Snapshots are 496x384.
