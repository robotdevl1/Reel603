# TECHNICAL.md: findings

Every finding with where it came from. Our own words; MAME 0.289 source
(`ref/mame-src`) unless said otherwise.

**Paths:** sections 1-14 began with the first program (`SegaBass`,
`bass_headless`, the `BASS_*` switches), removed on 2026-12-22 (15k). A
path `src/cpu`, `src/board`, `src/video`, `src/sound`, `src/ui` or
`src/tools` there means the branch `old-program`; the same part of the
program today is in `core/src/core/`. `build-core/` is now `build/`.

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

### 1a. `data/` (made by the first program's `tools/romtool.py`; now `core/tools/romtool.py`, `data/getbassur/`)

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

### 3a. Inputs (MAME `bass` ports)

The 315-5649 sits on byte lanes 0 and 4 of each 64-bit word: register n is
at `0xF0040000 + (n/2)*8 + (n&1)*4`. Port A (output): bit 0 selects what
port B reads (0: IN0, 1: IN1), bits 5/6/7 EEPROM DI/CS/CLK. Port B: IN0
(coin1 0x01, coin2 0x02, test 0x04, service 0x08, start1 0x10, start2
0x20) or IN1 (EEPROM DO 0x20, service B 0x40, test B 0x80). Port C: IN2
(cast 0x01, select 0x02). Port G: DIP switches. All active low. Analog
(register 0x0F, auto-increment over 8 channels): 0 rod Y, 1 rod X,
3 reel, 4 stick Y, 5 stick X. **Not centred on 0x80**: see the
calibration below (MAME and Supermodel give 0x80 / reel 0x00 at rest, which
this game reads as rod right, lure stick off-centre and the reel winding
backwards).

**The analog inputs were never connected (fixed 2026-12-01).** The board
kept `inputs.analog[]` but the 315-5649 read its own array, filled with
0x80 at start: the game saw every channel at 0x80 whatever the player did,
so the rod and the stick never moved and **the reel turned at half speed
all the time** (the test menu's INPUT TEST showed REEL SPEED 80H). Now
`Io5649::analog_src` points at the board's live values. Checked: INPUT
TEST shows 00H for the reel at rest and FFH/01H with `--press
...:right,...:reel,...:stickleft`; on the area select, rod left moves the
cursor Lodge -> Inlet, rod right Lodge -> Cape.

**The analog calibration in the EEPROM** (found 2026-12-01, after the user
saw the cast area drift right, the lures cycle and "Winding Opposite" with
nothing pressed). The routine at 0x81AC0 (vblank) reads the 8 channels into
0x1100A0 + 4n (and a 4-sample history at 0x1100C0 + 4n); 0x4DB58 copies
them on (rod Y 0x136390, rod X 0x131DD4, reel 0x130CAC, stick Y/X
0x135648/0x13540C) and compares them with values taken at boot (0x4D45C,
0x47B90) from the EEPROM's copy at 0x110100. EEPROM bytes 0x26-0x34 are
low / centre / high per control:

| bytes | control | factory values (written into a blank EEPROM) | how it is used |
|---|---|---|---|
| 0x26-28 | rod Y | 7A / B1 / E8 | (value - low) scaled by the range (0x47BE4) |
| 0x29-2B | rod X | 0C / 52 / 98 | value - centre; measured: the view holds still for 0x30-0x74, pans left below, right above (0x80 = right) |
| 0x2C-2E | reel | 06 / 75 / E4 | speed = (value - centre) * 5 / 8 (0xE8BC): below 0x75 winds backwards ("Winding Opposite") |
| 0x2F-31 | stick Y | 00 / 80 / FF | up/down when beyond the midpoints centre..high / low..centre |
| 0x32-34 | stick X | 22 / 85 / DF | the same (the lure carousel, the cast spot "lever") |

(0x35-0x37 hold 2A 7D DE, use unknown.) The values look like a real
cabinet's sensors. `Model3::set_analog` now places the player's positions
on these (centre at rest, -1/+1 at low/high; the reel 0..1 from centre to
high) from the EEPROM, or the factory values while it is blank. Checked:
with nothing pressed the area cursor stays, the lures stay, the view holds
still; the cast button casts (14.7 m) and the reel brings the line in
(14.7 -> 4.5 m), no "Winding Opposite".

**The Upright starts a game with the cast button** (IN2 bit 0), not
START (checked in MAME: start alone stays in attract). Input routine:
0x8194C (and a copy at 0x819CC) run from the vblank handler: IN0 | IN1 << 24
| port C << 8 | port D << 16, inverted, kept as current / pressed /
released / toggled words at 0x110080.. (and 0x110090..). Coins count on
release (0x808AC, credits in backup RAM).

### 3b. Odd details kept from MAME

- RTC reads give `(nibble << 24) | 0x30000` per 32-bit half (the 0x30000
  passes the battery check).
- **53C810 single step**: a write to DCNTL (0x3B) with bit 0x04 or 0x10
  runs one SCRIPTS instruction and raises the single-step interrupt
  (ISTAT |= 3, DSTAT |= 8). The game relies on it: its interrupt routine
  (0x89820) checks the DSP moved on by one memory move (12 bytes), reads
  the next instruction and steps again until it is the INT (0x98080000).
  Running the whole script at once left textures half uploaded (black
  polygons). Writing DSP's top byte with DMODE bit 0 clear runs the
  script to its INT. Reading DSTAT clears ISTAT bit 0.
- The 53C810's interrupt is a pulse: it holds the CPU's line until the
  next IRQ update (`update_irq`).
- Real3D status `0x84000000` toggles all bits on every read; bit
  `0x00000002_00000000` of word 0 is vblank.
- The I/O block `0xF0xxxxxx` mirrors at `0xF2`, `0xF4` ... `0xFE`
  (backup SRAM included), except where the MPC106 ports sit.

### 3c. The game's settings: EEPROM, region, free play (found 2026-12-01)

The test menu's GAME ASSIGNMENTS and COIN ASSIGNMENTS live in the 93C46
EEPROM. As the game sees it (bytes, big-endian in each 16-bit word; our
`save/eeprom.bin` and MAME's nvram file hold the words little-endian):
`"M3SEGA"` at 0, a CRC-16/XMODEM (poly 0x1021, init 0; the game's table
routine at 0x7F1B4) at 6-7 over bytes 0x0C-0x45, the game ID `A4190364` at
8, the data at 0x0C (0x0C-0x0D a save counter), and the same 0x3A data
bytes again at 0x46 (both checked against the one CRC). Fields (from the
test menu's code at 0x6C204 and its limits at 0x6BDBC):

| byte | setting | values |
|---|---|---|
| 0x17 | coin/credit setting # | 1-26 coin rates; **27 = FREE PLAY** (found by setting it in the test menu and comparing) |
| 0x18 | **country** | 0 Japan, 1 USA, 2 export, 3 Australia (shown, not editable, in the test menu; the program also has a hidden COUNTRY SELECT MODE screen) |
| 0x1E | difficulty | 0-4 very easy .. very hard |
| 0x1F | game mode | 0 normal, 1 event |
| 0x20 | advertise (attract) sound | 0 off, 1 on |
| 0x21 | event mode time | 0-8: 1:00 .. 5:00 |
| 0x22, 0x23 | game time, continue time | 0-17: 1:00 + 10 s each |
| 0x24 | tournament mode | 0 off, 1 on |

At run time the game keeps them at RAM 0x12DC1C-0x12DC23 (coin setting at
0x12DCE0) and mirrors the EEPROM image in backup RAM at 0x1E020 (one 16-bit
word per 32-bit slot); at boot the EEPROM wins (tested: an EEPROM edit with
a stale mirror takes effect). `Model3::get/set_game_settings` read and
write the fields and fix the CRC; `bass_headless --nvram DIR --set
country=2,coin=27[,difficulty=..] [--save-nvram]`.

**English is in the ROM**: with country 1-3 the attract mode's how-to
screens, the area select ("SELECT AN AREA", "LAKE PARADISE") and the HUD
hints are in English; Japan uses Japanese text. USA adds an FBI "Winners
don't use drugs" screen after the warning; export has none. Checked: USA
against MAME (the same screens, MAME's frame count a little behind ours).
USA makes the game's text routine (0x2B40C) read a stray pointer
(0x3DDDB6xx, unmapped, reads 0) in the attract mode: one bad entry in this
Japanese set's USA text table, nothing visibly missing; not confirmed in
MAME. Weight units under USA not checked (export shows grams, °C).

**The 93C46 model was wrong** (fixed 2026-12-01): settings changed in the
test menu never reached the EEPROM (lost at the next boot). Now as MAME's
`eepromser.cpp`: after a command the chip waits for CS to fall (the game
clocks on with DI high after writes), EWEN/EWDS end in reset, a read
shifts out one word then ones, and the board applies DI, CLK, CS in that
order. Also, the game's save routine raises CS and clocks once with DI
high ~40 CPU cycles later, before its real start bit (~157 cycles):
clocks within 64 cycles of CS rising are not taken. MAME ignores that
clock too (its recompiler gives those writes the same time as the CS
edge); whether the real chip sees it is not known. Checked: the first
boot writes the same EEPROM as before, attract frames unchanged, a test
menu change now saved. `BASS_LOG_EEPROM=1` logs commands,
`BASS_LOG_EEPROM_RAW=1` the bits per CS frame.

## 4. The tile generator (`src/video/tilegen.*`)

Every memory reads as little-endian 32-bit words at its natural address
(the game writes them byte-reversed). Palette n = le32(0xF1100000 + 4n):
RGB555 in bits 0-14, bit 15 transparent. Tilemap of layer L at
`0xF10F8000 + 0x2000 L`, 64x64 tiles; tiles i, i+1 (i even) share the word
at 2i: high half tile i. Tile value t: pattern `((t << 1) & 0x7ffe) | (t >> 15)`,
colour `(t >> 4) & 0x7ff` (4-bit) or `(t >> 8) & 0x7f` (8-bit, pattern >> 1).
4-bit pattern rows: le32 at +4y, pixel x = bits (28-4x)..(31-4x); 8-bit
pattern rows at +8y: pixels 0-3 = bytes of le32(+0) from the top, 4-7 of
le32(+4). Registers `0xF1180000`: 0x20 top 16 bits = priority (bit L:
layer above the 3D; bit 4+L: 4-bit layer), 0x60-0x6C = le32 per layer
(bit 31 enable, bits 16-24 Y scroll, 0-8 X scroll, bit 15 line scroll on).
Per-line X scroll (when bit 15 is on): le16 at `0xF10F6000 + 2(0x200 L + y)`;
per-line stencil le32 at `0xF10F7000 + 4y`
(layers 0/1 high half, 2/3 low; layers 1/3 inverted; a bit per 32 source
pixels). Order: below the 3D 3, 2, 1, 0; above it 3, 2, 0, 1. The attract
mode's sky is an 8-bit tile layer.

**Line scroll (found 2026-12-01, the catch screen's split text).** Bit 15
of a layer's scroll register (0x60-0x6C) turns its line table on; line y's
X scroll is then the table's le16 at `0xF10F6000 + 2(0x200 L + y)` *in
place of* the register's X scroll, in plain pixels, wrapping at 512 (the
entries carry bit 15 too; it wraps away). With the bit off the table is
ignored. This is the model in Supermodel's notes; MAME instead always adds
the table (9-bit signed, x2) to the register's scroll, which is what we did.
How found (catch scripted headless: `--press` from a cast at 4000-4030,
reel 25 of every 40 frames, an `up` jerk every other burst; a 910 g bass is
on the catch screen at frame 6000; `BASS_DUMP_TILEGEN`, `BASS_WATCH_LINESCROLL`):
- The game sets bit 15 only while it animates a table: layer 1 for the
  lure-name banner (frames 2695-3918 of that run, table 0x8360 sliding to
  0x82E0), layer 0 for the "Fish!!" text (4546-4644: interleaved lines at
  +135/-135 converging to 0 at 4593, then out to -135/+135 again).
- It clears bit 15 and **leaves the last table behind** (layer 0, lines
  96-287 alternating 0x8087/0x8379). The catch screen ("AVERAGE / WEIGHT"),
  "TIME IS UP !!" and CONTINUE? are drawn on layer 0 afterwards; applying
  the stale table pushed every other line 270 px each way: the split,
  striped text the user saw, in 4:3 and widescreen alike.
- Replace versus add: with the table as the X scroll the lure banner
  settles whole at the screen's left; added x2 it settles cut off by the
  right edge. Replace it is.
- Checked: catch screen, TIME IS UP, Fish!!, banner in GPU shots 4:3 and
  16:9; the attract mode unchanged; `--extract-logo` gives the same PNG.
- **Not checked**: whether the stencil's columns are fixed to the screen
  or scroll with the layer (below).

**The tile stencil's bit order (2026-12-15): bit 15 is the leftmost
32-pixel column.** MAME reads bit 0 as the leftmost; Cab603 (Daytona USA 2,
Step 2.1, and Scud Race Plus, Step 1.5) found that reversed: Daytona 2's
hint panels and COURSE SELECT, and Scud's AM2 badge, are whole only with
bit 15 on the left (Cab603 TECHNICAL 5, "The tile generator's stencil").
Supermodel's notes have bit 15 on the left too, with one 2D model for
every step. So `tilegen.cpp` now reads `15 - column`; `BASS_MASK_MAME=1`
keeps MAME's order for comparison.
- Bass itself never shows the difference: `BASS_PRINT_MASK=1` (each mask
  word that is not all one layer, printed once) printed nothing over
  20000 frames (attract, coin, start, into play), and 24 shots (every 300
  frames to 7200, coin and starts) are pixel-equal before and after. So
  the order is taken from the later steps, not seen on Bass.
- Still open, also unseen on Bass: Cab603 takes the mask's column from the
  register's X scroll but not from the line scroll (its HUD shaken by the
  register keeps its digits whole; a banner slid by the line table is
  masked where it is on the screen). Ours uses the scrolled x of either.
  **Bass does show it (found 2026-12-21, TECHNICAL 15b):** the lure-name
  banner (layer 1, slid by its line table) is cut to "SHA" by the old
  build in every frame from 2800 to 3500 of the scripted game; core603,
  masking by the screen column, draws "SHALLOW CRANK" whole. The core is
  right; the old `tilegen.cpp` is not fixed (it retires with phase 3).

## 5. The CPU (`src/cpu/ppc.*`)

Our interpreter of the PowerPC 603e. Reset: MSR IP set, pc 0xFFF00100.
PVR 0x00060103 (as MAME). Time base and decrementer tick every 4
instructions (bus clock / 4 with one instruction per cycle, a guess at
the real speed). No address translation: the game's BATs are stored and
ignored (to check: that they map 1:1).

**Delay loops** (2026-12-01): the boot waits in two count-down loops at
0x89978 (`lis r2,0x0500; addic. r2,r2,-1; bne- .-4`, ~168 M instructions,
~2.5 s each; frames ~120-180 and ~300-420). `Cpu::skip_delay_loop` runs
any `addic. rN,rN,-1; bne- .-4` in one step: the same cycles, time base
and decrementer, the last two turns left to run normally (CR0, XER[CA]),
never past the decrementer going negative with interrupts on, never past
the run's target. Checked: work RAM and the sound output at frame 1500
are byte-identical with it off (`BASS_NO_LOOP_SKIP=1`). 560 boot frames:
10.1 s -> 2.7 s on this laptop. Memory: 64 KB pages of host
pointers (RAM, CROM, banked CROM, backup SRAM), everything else through
the board's 64-bit handlers with masks like MAME's.

## 6. The headless tool (`build/bass_headless`)

`--frames N`, `--shot-every K` / `--shot F,F` (2D layers to PNG in
`--out`), `--trace FROM:COUNT` (instruction index; lines `r3 r4 r5 lr pc: op`
like `tools/mame/trace.lua`'s), `--press FRAME[-UNTIL]:coin|start|test|service|cast|select`, or the
analog inputs held full on the game's calibration: `left|right|up|down`
(rod), `reel|reelback`, `stickleft|stickright|stickup|stickdown`, or a raw
value `aN=HEX` (channel N); `--log-io`. Prints the pc and Real3D counters every 60 frames.

## 7. MAME as the reference

- Main-CPU trace without a window: `-debug -debugger none -autoboot_script
  ../tools/mame/trace.lua` (env `TRACE_FILE`); 2.6 M lines for the first
  second; MAME folds loops (`noloop`).

- `ref/roms/getbassur.zip` -> `../../roms/bass.zip`; `ref/roms/segabill.zip`
  holds a zero-filled `epr-18022.ic2` (MAME warns, runs). Not in git.
- `tools/mame/shots.lua` (2026-12-15, from Cab603): several presses of one
  input are OR-ed and set once a frame. Before, each press set the field in
  turn, so an idle press undid an active one and only the last press of an
  input worked (a Lua stand-in for MAME, `PRESS="10-12:IN0:Coin 1,
  20-22:IN0:Coin 1"`: old held frames 20-22 only, new 10-12 and 20-22).
  `PORT:FIELD=N` holds an analog field at N. (Coins cannot show it on the
  screen: Bass shows CREDITS 9 even from an empty NVRAM.)
- Runs at ~30-55% speed on this PC. 60 s with a snapshot every 240 frames
  (`tools/mame/shots.lua`, env `SHOT_EVERY`, `SHOT_FROM`, `SHOTS`, `PRESS`): frame 480 the
  Japanese WARNING text (white on black, tile layer), 1200 the SEGA logo over
  animated water, then a lake with a jetty, a bass swimming, a lure on the
  water with "PRESS START BUTTON", "CREDITS 9" (MAME's default coins).
  Snapshots are 496x384.

## 8. The Real3D and our renderer (`src/video/scene.*`, `vk_renderer.*`)

Formats as MAME 0.289's `model3_v.cpp` gives them (its notes, in our words):

- Memories (as the Real3D sees them: the DMA byte-swaps): culling RAM
  (DMA to `0x8C......`), display list RAM (`0x8E......`; node addresses with
  bit 0x800000 point here), polygon RAM (`0x98......`; model addresses below
  word 0x100000; above that, models are in VROM by word address), texture
  FIFO (`0x94......`, flushed at the end of a display list), VROM texture
  uploads (`0x90......`: entries of VROM word address + texture header).
- Display list: viewport nodes from `0x800000`, linked by word 1 (the
  linked one first); word 0 bits 3-4 priority; word 2 the root link;
  word 20 size (14.2), word 26 position (12.4); words 12-19 clip plane
  normals -> the frustum; word 22 matrix base (matrix 0 = coordinate
  system); words 4-7 sun vector (y, z, x order: 5, 6, 4) and intensity;
  word 36 bits 8-15 ambient.
- Culling nodes (Step 1.0: two words shorter than Step 1.5+): word 0 bit
  4 = translate by words 2-4 (floats) instead of matrix (word 1 bits 0-11);
  bit 3 = child is a LOD list (draw entry 0); word 5 child link, word 6
  sibling link (unless word 0 & 7 == 6). Links: 0x00 node, 0x01/0x03
  model, 0x04 list of nodes (ended by bit 0x02000000, drawn backwards).
- Matrices: 12 floats: translation 0-2, then the 3x3 column by column.
- Models: polygons of a 7-word header and 3 or 4 vertices (some reused
  from the previous polygon by header 0 bits 0-3), each 4 words: x, y, z
  as 24-bit fixed point (**17.7 in Step 1.0**) with an 8-bit normal
  component in the low byte, then u/v 16 bits each (16.0 or 13.3 by
  header 1 bit 6). Header 1 bit 2 = last polygon. Colour: header 4 bits
  8-31 RGB if header 1 bit 1, else polygon RAM `0x400 +` index. Header 6:
  bit 23 opaque, bits 18-22 translucency, bit 16 unlit, bit 10 textured,
  bits 7-9 format, bit 31 contour (alpha test), bit 0 (translucent);
  header 3/4/5: texture size, page, position; header 2 bits 0-1 mirror.
- Texture sheets: 2 pages of 2048x1024 16-bit texels; uploads in 8x8
  blocks with a fixed texel order; mipmaps placed to the right and below.
  Formats: 0 ARGB1555 (alpha inverted), 1/2 A4L4 low byte, 3 A4L4 high
  byte, 4 L4A4 high byte, 5 L8 low, 6 L8 high, 7 ARGB4444 (alpha low).

Our renderer: the walk (CPU) gives view-space vertices with per-vertex
light, and the GPU projects as MAME does (x, y scaled by the frustum, w = -z)
with reversed float depth (near 1.0). Each viewport priority starts with a
cleared depth buffer; opaque polygons, then translucent ones last-to-first
(MAME's order) with blending, no depth write. Texels are fetched raw and
filtered bilinearly in the shader (wrap/mirror per polygon). The 2D
layers are drawn by `tilegen` on the CPU and composed around the 3D.

**Polygon attributes and lighting (2026-12-01, the user's report: "the water
surface is opaque, you can't see in from above"; buildings and the castle
stage dark, underwater nearly black).** MAME's model3_v.cpp leaves these out
or gets them wrong; Supermodel's New3D (read only) has them; what we do now:
- **Back faces are culled.** The face normal is in headers 1-3 (top 24
  bits each, signed 2.22). Turned by the node matrices like the positions,
  a polygon whose normal points away from the eye (normal . vertex > 0 in
  eye space) is not drawn, unless double-sided (header 1 bit 0x10), which
  is then lit from its other side. The lake's surface is the case that
  shows: the same mesh twice in one viewport, `@80062e` opaque, unlit, with
  a microtexture, facing down (the surface seen from below), and `@80005c`
  translucent (18/32), lit, facing up. Without culling the opaque one hid
  everything below the water from above. (Found with `BASS_ONLY_VP` /
  `BASS_SKIP_TEX`: texture `009230`, 128x128 ARGB1555.)
- The scene of a fishing view from above: viewport 1 = the world mirrored
  upside down (the reflection), 2 = the water surface, 3 (priority 2) =
  the fish and the line. With the surface translucent the reflection and
  the fish show through it.
- **Normals**: the vertex bytes are normals only with smooth shading
  (header 1 bit 0x08); otherwise the face normal lights the polygon. With
  fixed shading (header 1 bit 0x20, not smooth) the vertex's X byte is the
  light value itself (signed /127; unsigned /255 with specular, header 0
  bit 0x80). Normals are turned by the matrices as positions are: our old
  code took MAME's index pattern over our transposed matrices, i.e. turned
  them the inverse way.
- **The sun** (viewport words 5, 6, 4 = x, y, z) is in the Real3D's eye
  space, z into the screen; ours has z out of it (the coordinate system's
  third axis is negated for w = -z), so the sun's z is negated. MAME does
  not, which lit sunward walls as shaded ones (the lodge's house front
  dark; with the fix it is sunlit). Intensity clamped to 0..1; the sun
  factor clamped at 0 (Supermodel's default "sun clamp"); ambient /255.
- Translucency is 6 bits (header 6 bits 18-23, /32; bit 23 = opaque).
  Header 0 bits 8 and 9 both set: polygon not drawn (its vertices still
  shared; we used to stop the whole model there); bit 9 alone: alpha
  halved. The texture's alpha counts only when header 6 bits 0-2 (the
  translucency mode) are non-zero, or for contour (alpha-tested) polygons.
- **Fog** per viewport: colour word 0x22 (RGB888), density word 0x23 (float,
  absolute; >= 99999 = off), start = signed low 16 bits of 0x25 / 255,
  ambient = 0x25 bits 16-23 / 255. fog = (light modifier of the polygon,
  header 6 bits 11-15, / 16) x clamp(start + depth x density, 0, 1), depth =
  distance along the view axis; colour = mix(colour, fog colour x ambient,
  fog). The game uses it a lot: purple haze at the lodge's dusk (start
  0.28), blue underwater (0.07, 0.06, 0.59), white with start 0.98 for its
  fades.
- Checked (GPU shots and the real window, `SegaBass --shot-at`): from above
  the water is see-through with the reflection and the hooked bass under
  it; a Floating Minnow on the surface with bass seen below; the lodge's
  house sunlit; underwater fog-blue with the pilings fading; models solid
  (no inside-out faces, so the culling's sign is right).
- **Not checked**: against a reference picture (MAME has none of this,
  Supermodel can be captured headless since 2026-12-20: TECHNICAL 14); the castle stage (needs
  the earlier stages cleared); how strong the fog should look. Open: for
  ~0.6 s after the cut from underwater to the boat (frames 5712-5748 of
  the catch script) the water surface is drawn over the boat's deck,
  which is opaque in viewport 1 before it; from 5760 it is right. The
  game's own effect (the camera coming up through the surface) or ours:
  unknown.

The game ends each DMA batch with a transfer to `0x88......` (all from the
routine at 0x896BC): ~9 per video frame in play, the last in vblank. MAME
redraws at each; we build the scene once per video frame after the frame.

**Widescreen**: a viewport spanning the full 496 columns fills the
output's width with its horizontal scale unchanged at the centre (more
is seen at the sides); the layers below the 3D are drawn wider (they wrap
at 512 pixels); the layers above (text, HUD) stay in the 4:3 middle.

## 9. The game program (`src/main.cpp`, `SegaBass`)

Runs from its folder (SDL's base path): `data/` (romtool output), `save/`
(`eeprom.bin`, `backup.bin`, written on quitting). Game frames are run at
57.52 Hz against the performance counter (at most 4 per loop, time
dropped beyond 0.25 s behind); each loop draws the latest scene and 2D
layers and presents with FIFO (the screen's rate). The picture is drawn
at the window's pixel size (4:3 inside it, or widescreen); the swapchain
gets it by a blit.

**The boot is fast-forwarded**: the game draws nothing until frame ~440
(the delay loops above and its self-tests; the first picture, PRESS START
/ FREE PLAY, at 440). While `board.frame < BOOT_FRAMES` (435) `SegaBass`
runs as many frames as fit in ~12 ms per screen frame, drops their
(silent) sound and shows black, as the cabinet does (a progress bar was
tried and dropped: the user found it fussy). Play -> the SEGA logo: 2.9 s
on this laptop (it was ~7.6 s at arcade speed); a first boot with a blank
EEPROM runs twice (3c) and takes ~3.6 s.

**The reboot hung (fixed 2026-12-01)**: `Model3::reset()` kept the PCI
config address (`pci_addr`, `pci_reg`...) from the run before, so the boot
ROM's MPC106 ID read (0xFFF00138..) got the wrong register and spun at
0xFFF001B4 forever, black. It hit the first boot (the reboot after the
EEPROM is written) and any second Play in one session; quitting and
starting again worked. reset() clears them now, and `SegaBass` boots
through `Model3::power_on()` (memories cleared too, as a power cycle).
`BASS_FIRST_BOOT_RESET=1 bass_headless --nvram EMPTYDIR` repeats that
reboot.

**Controls** come from the player's bindings (`ui/bindings.*`, 13): one
key and one gamepad input per cabinet input (rod left/right/up/down,
reel, cast, select, lure stick x4, start, coin, test, service), stored as
SDL names (`Left`, `Left Shift`; `a`, `leftx-`, `righttrigger`) and
resolved to scancodes / pad reads. The keyboard is read from
`SDL_GetKeyboardState` each frame (no stuck keys after the pause menu);
sticks and triggers count from 0.15 out, rescaled to 0..1; the rod is
right minus left. Defaults: arrows rod and lure stick, Space reel, Z cast,
X select, 1 start, 5 coin, F2 test, F3 service; pad left stick rod, right
stick lure stick, RT reel, A cast, B select, Back coin. Fixed (not
bindable): Esc / pad Start pause, F9, F11, M mouse rod (left button cast,
right reel).

## 10. The portable package (`tools/build_ubuntu24.sh`)

Since 2026-12-21 it packs **Reel603** (the program on core603), not the
old `SegaBass`: TECHNICAL 15i. Inside `ubuntu:24.04` (apt: g++, cmake,
ninja, python3, libvulkan-dev, glslc, SDL3's X11/Wayland/PipeWire/Pulse/
ALSA/udev/dbus headers) CMake builds `reel603` with
`-DD2_FETCH_SDL=ON` (SDL 3.2.26 static, libstdc++/libgcc static) into
`build/ubuntu24`, then packs `dist/Reel603/` (no game data by
default). The program needs only libvulkan.so.1, libm, libc (glibc 2.38)
at run time. The container sees the project folder only, the `core/`
submodule included.

## 11. The sound board (`src/sound/`)

MAME's `model3_snd` map: 0x000000 RAM 1 (512 KB, also SCSP 1's wave
memory; the program's first 16 bytes are copied there at reset as the
vector table), 0x100000 SCSP 1 registers, 0x200000 RAM 2 (SCSP 2's),
0x300000 SCSP 2, 0x400000 control (sample banking, only for sets over
8 MB), 0x600000 program (512 KB), 0x800000 samples (first 2 MB),
0xA00000 samples + 2 MB (4 MB), 0xE00000 samples + 6 MB. The 68000 runs
at 11.2896 MHz: 256 cycles per 44.1 kHz sample. SCSP 1's interrupt is the
68000's (level from SCILV0-2, autovectored); SCSP 2's is not connected.
The main board's UART (i8251 at 0xF0080000: data at even, status at odd
bytes; MAME writes data at +0 and control at +4) feeds SCSP 1's MIDI input
at 31250 baud (a byte every ~14 samples); SCSP 1's MIDI output comes back
to the UART's receiver. MAME's stand-in for the sound interrupt is kept:
UART control bit 0x20 starts a 1 ms timer raising main IRQ 0x40.

SCSP timers fire after `(255 - count) * prescale` samples. Output: the
two SCSPs summed, master volume (register 0 bits 0-3) applied.

### 11a. Sound commands and the music (found 2026-12-01)

Logged with `BASS_LOG_UART=1` through the attract mode and a game: the
main CPU sends MIDI-shaped messages. Before every scene it sends the same
set-up: `A0 00 02`, `BF 50 00`, `BE 50 00`, `BD 50 00`, `BC 50 00`,
`BB 50 00`, `A8 70 00`, `A0 01 E3`, `A0 03 80`, `A8 75 50`; a lone `FF`
comes at boot (frames 67 and 280). **`A0 10 nn` starts music nn**: 06 at
the SEGA logo (frame 1795), 04 at the title screen (frame 4821), 12 after
a coin and start. `A0 11 nn` and the like are sound effects, `A8 70 nn` a
level (fades).

The sound board alone plays them (`SoundBoard::play_track`, the menu's
music): reset, then `FF` at 0.5 s, the set-up at 1 s, `A0 10 nn` at
1.75 s (queued with times in `SoundBoard::timed`). Found by trying: the
music is ignored if it comes less than ~0.75 s after the `FF` (0.5 s
failed, 0.75 s worked). `bass_headless --jukebox 0x18,0x02 --seconds 45`
writes each to `out/.../trackNN.wav`.

Tracks 00-3F tried (45 s each): **long pieces** 00, 01, 02, 03, 04, 06, 0E,
10, 11, 12, 14, 15, 16, 18, 19; **jingles** (under ~5 s) 05, 07-0D, 0F, 17;
silent: 13 and 1A-3F. Measured (not listened to; ffmpeg's
`aspectralstats` from 3 s on): track **18** is the darkest (centroid
~1,500 Hz, others 2,000-4,300) with little onset flux (0.0024), 02 has the
least flux (0.0020): the calmest by these numbers, so 18 is the menu's
default and the others are offered in Settings (`ui::MENU_TRACKS`). The
standalone level is low (peaks ~1,300-6,000 of 32,767): the menu lifts it
x3 (`MENU_MUSIC_GAIN`).

## 12. Debugging recipes

- `BASS_LOG_IO_FRAMES=A-B` (headless): I/O chip reads/writes with the pc.
- `BASS_LOG_UART=1`: UART traffic with the pc.
- `BASS_SHOW_EEPROM=1`: EEPROM and backup RAM at the end of the run.
- `--dump-ram FILE` (8 MB, big-endian; the program runs from RAM:
  `unidasm` with `-arch powerpc -basepc ADDR` on a cut of it).
- `--pcs A-B`: unique PCs over frames A-B -> `OUT/pcs.txt`; MAME's with
  `tools/mame/pcs.lua` (`PCS_FROM`, `PCS_TO`, `PCS_FILE`, `PRESS`).
- `BASS_RTC=0` uses the host clock (the default is a fixed date, so runs
  repeat exactly: the game reads the RTC and its attract depends on it).
- `BASS_SCENE_STATS=1`: polygons of the shot frames by texture/flags/colour;
  `BASS_DUMP_POLYS=N` with it: raw headers. `BASS_DUMP_SHEETS=1`: both
  texture pages as PNG (ARGB1555 view). `BASS_SHOW_TILEGEN=1`: layer
  registers and per-layer pictures. `BASS_DUMP_TILEGEN=1`: scroll
  registers, line tables and stencil masks (runs of equal lines) of the
  shot frames -> `OUT/tilegen_fN.txt`. `BASS_PRINT_MASK=1`: each stencil
  word that is not all one layer, once, over a whole run. `BASS_MASK_MAME=1`:
  the stencil in MAME's bit order. `BASS_WATCH_LINESCROLL=1`: the
  frames where a layer's line-scroll bit changes or a table is written.
- 3D debugging (`bass_headless`, also `SegaBass`): `BASS_ONLY_VP=N` draws
  only the Nth viewport that has polygons; `BASS_SKIP_TEX=hex,hex` leaves
  out polygons with those `tex0` values (as `BASS_SCENE_STATS` prints them);
  `BASS_NO_CULL=1` draws back faces; `BASS_NO_FOG=1`; `BASS_SUN_MAME=1` the
  sun's z as MAME has it; `BASS_VP_LIGHT=1` prints each viewport's fog and
  light every 300 frames.
- `SegaBass --press SCRIPT --shot-at F,F --shot-dir DIR`: the real window
  with `bass_headless`'s input script, pictures read back from what it
  shows (F12 does the same by hand). Its RTC is the host's, so a run does
  not repeat `bass_headless`'s exactly.
- The 603e's MMU: the game runs with IR/DR on (MSR 0xB032) and MAME takes
  data TLB misses (vector 0x1100) on I/O addresses (e.g. the 53C810); we
  do no translation. Assumed 1:1 (nothing found otherwise yet).
- Game program facts found so far: the external interrupt goes to
  0x814A4 (dispatcher: state & enable -> one handler per bit: 0x02 ->
  0x81638 (vblank: decrementer, inputs, a callback), 0x04 -> 0x81704,
  0x08 -> 0x816A8, 0x40 -> 0x81760, 0x20 -> 0x817A4 (waits only)). The
  game enables 0x6E. r13 = 0x108000 (small data area).

## 13. The front end (`src/ui/`, `video/shaders/ui.*`)

Our own menus around the game (2026-12-01): title ("press any button"),
main menu (Play, Settings, Game options, Controls, Credits, Quit),
**Game options** (the board's own settings, 3c: region/language, free
play, difficulty, game time, continue time, attract sound; kept in
`settings.ini`, written into the EEPROM each time Play boots the board,
read back from it when the game stops unless changed in our menu during
that game; with a blank EEPROM the game first writes its defaults (~2 s,
by frame 120), then ours go in and the board reboots; defaults: export
(English), free play on), Settings (fullscreen,
widescreen, frame-rate counter, volume, the menu's music and its volume;
saved to `save/settings.ini` as they change; command-line `--windowed` /
`--4:3` last for the run only), Controls, Credits, and a pause menu over
the frozen game (Esc / pad Start: Resume, Settings, Controls, Quit to menu,
Quit game). Keyboard, gamepad (stick with repeat) and mouse (hover,
click, slider drag-to-point). `--no-menu` (and `--frames`) go straight to
the game.

- **Controls screen** (2026-12-01): a scrolling list of every cabinet
  input with its key and pad input (two columns of key caps). Accept on a
  row waits up to 8 s for a key, a pad button, or a stick/trigger pushed
  past 0.6 (an edge, so a resting stick does not count); Esc or pad Start
  cancels, Delete unbinds both; Escape, F9, F11, M and pad Start are
  refused. "Reset to defaults" restores them. Saved as `key_<action>` /
  `pad_<action>` lines in `settings.ini` (`none` = unbound; names may hold
  spaces). The same key may drive two inputs (the arrows move the rod and
  the lure stick by default). Long lists scroll in any panel (rows fade
  at its edges, a thin bar shows where).
- **Drawing**: `ui::Canvas` builds `m3::UiFrame` triangles: mode 0 atlas
  texture (text, logo), mode 1 rounded rectangle from a signed distance
  (soft shadows = a wide feather, outlines = `border`), mode 2 the
  background. One pipeline (`pipe_ui`) drawn after the game's layers.
- **Text**: Outfit (SIL OFL 1.1, `assets/fonts`, embedded at build time by
  `tools/embed.cmake`), rasterised by stb_truetype into the atlas at the
  window's scale (sizes are given at 1080 lines; re-packed on resize), 2x
  horizontal oversampling below 40 px, GPOS kerning.
- **The background** (placeholder art, ours): a lake at sunrise from value
  noise in `ui.frag`: sky gradient and sun, domain-warped clouds, three
  ranges of hills with pines on the left, water with a perspective plane,
  normals from noise, reflection, sun glints, a fish's ring every 9 s,
  drifting motes, vignette and grain. Drawn in its own pass into `bg_img`
  (full resolution up to 1440 lines) then put on screen: vertices 0-5 of
  the frame are that pass, 6-11 the textured copy. Cost: the menu runs at
  ~33 fps at 1080p on this laptop's Intel HD 620 (aimed at the Beelink
  SER8's Radeon 780M, user's choice); a flat colour instead gives 60.
- **The logo**: on the attract mode's title screen (frame 4680 with the
  fixed RTC) tile layer 1 holds the logo and layer 2 a pure-white shape
  behind it (its border). `ui::extract_logo` keeps layer 1 plus the white
  layer-2 pixels joined to it (flood fill, within 12 px of its box), crops
  -> 423x233. `bass_headless --extract-logo data/logo.png` (~55 s), run by
  `./build.sh` when missing; the package carries it. In the menu it is
  Scale2x'd twice and resampled (premultiplied) to its size on screen.
  Without it the menu writes the name in Outfit.
- **Checking it**: `bass_headless --menu-shots --gpu 1920x1080 --out out/menu`
  walks the screens with scripted input and writes PNGs; `--pause-at 3000`
  shows the pause menu over that game frame. `SegaBass` prints the menus'
  frame rate at exit.

### The attract's title screen is 2D: `.pic` dumps of it (2026-12-21)
- **Tools** (core603's, no change needed for Get Bass): `reel603_headless
  --save out/pic/s --frames 8300 --no-sound --shot 8150,8200,8250,8300
  --gpu 640x480 --dump-3d --out out/pic` (13 s) writes `fNNNNN.pic` (19 MB:
  the Real3D and tile generator memories); `--from-3d out/pic/f08200.pic
  --gpu 1280x720 --wide` draws it again with no game run (`M3_LAYERS=1`:
  each layer alone; `M3_NO_LAYERS=1 --variants`: the 3D's counts).
  `core/tools/dev/pic_tilemap.py` reads Bass's `.pic` as it is (same file
  layout as Daytona's). `.pic`s are game data: `out/` only.
- **What the title is** (frame 8200 from a new save, "PRESS START BUTTON"
  shown): layer 0 the bottom text and the SEGA mark; layer 1 the GetBass
  logo; layer 2 **the lake, the boat and the angler, a full-screen
  bitmap**, with the logo's white backing in it; layer 3 empty. The 3D is
  one viewport of 18 translucent triangles (the sun's flare by the boat),
  nothing else. So the title "picture" cannot be drawn again larger or
  wider from the 3D as Cab603's titles are: only layer 2 scaled (496x384,
  4:3; at 16:9 the tile map repeats at the sides). ROADMAP 2 step 3 was
  changed for this.
- **Its text is not a font** (layer 0, rows 41-46, `pic_tilemap.py`):
  "PRESS START BUTTON" (rows 41-43) and "CREDITS" (rows 44-46, from column
  24) are 24-pixel-high strings each laid out as their own run of tiles
  (words 0x0120.., 0x0240..: one tile per place, in order, top halves and
  `|0x8000` halves mixed), not letters looked up by code. The credit
  digit is three tiles 8 px wide stacked (0x01E0, 0x01E1, 0x01E2 for "9"):
  a guess, unchecked, that the digits are a font of their own near 0x01E0.
  The menus' letter font has still to be found (ROADMAP 2 step 2: the test
  menu, the HUD, HOW TO PLAY).
- **3D moments of the attract** for a wide title picture (from a new save,
  `M3_NO_LAYERS=1 --gpu 640x360 --wide --shot-every 200`): the intro film,
  frames ~1900-4300 (the lodge across the lake, the angler on the boat,
  under water the bass taking the lure at 3800, the angler fighting it at
  4000), fills 16:9 in 3D; **its sky is 2D** (stormy clouds in a tile
  layer: black without the layers), so a title drawn from the 3D alone
  needs the under-water shots or a sky of its own. HOW TO PLAY (~5000-12000)
  is mostly boxed viewports; its bass in clear blue water (~10850) fills
  16:9, its Japanese caption 2D. The intro's trees and lodge come out
  purple-tinted in ours: not yet compared with MAME / Supermodel.
  Under water in the intro, all filling 16:9 in 3D alone: the bass lying
  by a log (2850-2910), the green crankbait among the posts (3090, 3360),
  the bass following it (3450, 3795), a quick cut of lures (a red minnow
  3810, a spinnerbait 3840), the lure inside the bass's mouth (3930-3960).
  The attract repeats from ~15000 (its second SEGA logo); nothing else
  under water in it but HOW TO PLAY's boxed views. Close-ups (3825, 3930)
  show hard colour bands in the fish's skin: our texture decoding or the
  game's own, not yet compared.
  HOW TO PLAY's scenes (e.g. 14800, the vibration lure over a rock in clear
  blue water) are viewport 1, a band 496x256 at y 72 (~1.94:1, wider than
  16:9), behind 2D captions; the second, bigger lure at the lower left is
  2D. Core's `draw_title_picture` draws the whole screen and keeps its top,
  so such a band comes out with black above and below: using one needs a
  cut to the viewport's band (a core change). Its 2D also holds English
  captions ("HOW TO USE THE VIBRATION", "HOW TO USE THE LURES" tiled
  behind), worth a look for the font (ROADMAP 2 step 2).
  The tutorial's bite scene, frames ~10425-10925, is different: viewport
  0 full screen (496x384, ~27,000 triangles), filling 16:9 in 3D alone (the
  reel's viewport waits off screen at x 496 until ~10950, then the screen
  splits). The lure drops past a rock (10500), a bass comes out from behind
  it (10625-10660), swims at the camera (10790) and takes the lure
  (10810-10900); clear blue water, no 2D needed.
- **The game's caustic texture** (2026-12-21, `M3_PICK` on `.pic`s):
  `tex0 0x9230` (sheet 0, x 1536 y 256, 128x128, format 0 ARGB1555, every
  texel's bit 15 set; tiles seamlessly) is the light pattern of the
  tutorial's lake floor (frame 10816) and of the intro's surface seen from
  below (frames 3090, 3360): the same texels in both `.pic`s. The backdrop
  of the title picture (ROADMAP 2 step 3) can take it from the scene at
  run time (made from the player's ROMs, like the logo), not drawn by us.
  The tutorial's backdrop is one flat colour, RGB 37,140,255 at our output,
  39% of frame 10816 (a polygon: `M3_CLEAR_MAGENTA` leaves none).
- **The title picture built** (2026-12-21; `src/reel/reel_look.cpp`,
  `reel_backdrop.*`; core TECHNICAL 2r): `ArcadeLook` title frame 10816,
  mirrored (**not mirrored** since 2026-12-21, the user's choice: the
  fish's body on the left, behind the menu's list), `title_finish` = `reel::title_backdrop` (mock-up J2 of
  `tools/dev/title_backdrop_mock.py` in C++). The backdrop is found as the
  picture's commonest colour (blue, over 15% of it; a soft mask within 60
  of it, summed channels), so the player's look settings do not matter;
  nothing is done when it is missing or the sheet's texels at the caustic
  texture's place are mostly empty. Shafts on a coarse grid, motes from a
  fixed seed, all scaled to the picture's height. `reel603_headless
  --arcade-pieces out/arc --gpu 1920x1080`: the core's run reaches 10816
  in 8 s, the picture drawn and painted in 214 ms. In the window (PREPARE
  at a first start, then the title and the main menu, `M3_UI_SHOTS`): the
  picture behind the logo and the menu, the fish facing the list. Not
  checked: Android, Windows; the SER8.

### The title picture's fogged weeds and rocks (2026-12-22)

The blue round the weeds' tips was not only at the edges: the game fogs the
far weeds and rocks towards the same flat blue as the backdrop (37,140,255),
so they kept it over the painted water, and the mask by colour distance ate
blotches out of the far rock. `title_backdrop` now finds each pixel's share
of that blue and swaps just the share: (blue - 0.4 red - 0.6 green) over the
backdrop's own value of that, which is 0 for greys and close to it for the weeds' green.
Measured in frame 10816 at 1920x1080 (medians): far rock 0.87, left rock
0.80, near rock ~0.4, fish 0.01 or less (its white and dark blue up to
0.15). Shares under 0.12 are left alone, eased in to 0.32; the caustics and motes are
weighted by the share cubed, so they stay on open water. Tried and dropped:
blue over the stronger of red and green, held to what red allows (blotches
on the rocks, a tint on the fish's belly).
Checked: open water within 1 level of before; the fish's body unchanged (the
mouth's inside and the low fin's edge change a little); 1024x768 and
1260x540; the window's title at 960x540; core603_tests pass. Not checked:
Android, Windows. `tools/dev/title_backdrop_mock.py` keeps the old mask.

### The title picture's water moves (2026-12-22)

`reel::title_split` (`src/reel/reel_backdrop.*`; it took `title_backdrop`'s
place) finds the blue and the key as above, but takes each pixel's share out
and keeps it in the alpha; core's `ui.frag` draws the water there every
frame (core TECHNICAL 2p) with the numbers of `reel::title_water`: mock-up
J2's, and `motion` 1 (0: still). The game's caustic texture is handed over
as the pattern. Seen on the title, the main menu and its pages. `title.scene` is as it was: nothing
is prepared again.
**The fish, reeds and rocks ripple too** (the user's wish, the same day): three
layers (`reel::title_layer`, by a model's first vertex): under 400 away the
bass, the lure and its hook (they lie at 190-210), texture word 0x9220 the
reeds, the flat untextured polygon at 1400 the backdrop, the rest the rocks
(0xda10) and the floor (0x9230). `title_water`: ripple 1.9 / 2.0 / 1.3 and the
reeds' sway 11, thousandths of the picture's height. With no motion the same
as in one picture (fish, reeds, water: 99% of pixels equal); at a ripple of
1.3 / 1.6 / 1.0 the sideways movements of fish and reeds did not correlate
(-0.07); Vulkan's validation layer finds nothing.
Checked in the window (before the layers): with motion 0 against the still picture at 1920x1080,
the fish the same, open water within 1 level but for the motes (made anew),
the surface 3 levels (median: far rows are now smoothed); 80 pictures over
8 s with no jump and the fish still then; 1280x720, 800x600 and 1260x540, title,
the fade to the menu, main menu and Game options.
Cost on this laptop: 3.5 ms of GPU a picture at 1920x1080, 60 a second held
(core TECHNICAL 2p). The Android and Windows builds are made.
Not checked: the phone, a real Windows PC.

### The game has no letter font of its own in tile RAM (2026-12-21)

Looked for ROADMAP 2 step 2 (core's `ArcadeLook::font_base` wants an 8x16
outlined ASCII font, code c at tile word base+c / |0x8000). From a new
save, `reel603_headless --frames 18000 --shot-every 300 --dump-3d` (the
whole attract), the test menu (`--press 600-610:test`, frame 900) and the
HUD (fishing at the LODGE, frame 4800); `pic_tilemap.py` on each `.pic`
and a sheet of all 32768 4-bit patterns (a scratch script).
- **The only ASCII font is the board's test font**: tile word = the
  character's code (0x20-0x7f, base 0, high bits 0), 8x8, plain white on
  clear, **no outline**, upper and lower case; the test menu draws it
  double-spaced (every other row). The patterns 2c and 2c+1 both hold the
  glyph, so core's 8x16 cut (c, c|0x8000) at base 0 would stack it twice:
  not usable as it is.
- **The styled letters are pictures**: "PRESS START BUTTON" / "CREDITS"
  (above), the HUD (rows 1-9 and 43-46 of layer 0 at 4800: runs of their
  own tiles, 0x1110.., 0x1600..) and the **BIG BASS RANKING** of the attract
  (frames ~7500-7800 and ~15300-15600; 4 entries a page: rank, weight,
  lure, area, the two initials). Its digits and initials are big yellow
  outlined glyphs, ~16x32, each row's own block of tiles (layer 1 rows 32-
  59; the names at words 0x0B80-0x0BDB, a block of 16 patterns per row):
  only the letters on screen are in tile RAM, so the alphabet would need
  the name entry after a ranked game (never reached headless) or many
  ranking pages.
- **The ranking's lure icons**: one small lure picture per row (~48x24 at
  the screen's size; crankbaits, spinnerbait, minnow), in layer 1 next to
  the weight, also each row's own tiles. With HOW TO PLAY's bigger lure
  pictures (frames ~5100-7200, ~13500-14700) they are where a strip of
  lures for the core's title screen could be cut (ROADMAP 2 step 3's idea).

### The ranking's letters made to show the whole set (2026-12-21)

The user chose (2026-12-21) the BIG BASS RANKING's big initials as the
menus' font (ROADMAP 2 step 2, choice B). Found how to make the attract
draw every one of them, with no game played:
- **The ranking lives in backup SRAM** (`backup.bin` offsets; each 16-bit
  value in a 32-bit slot, low byte first in the file): 50 entries of 0x18
  bytes from 0x90, a second copy from 0x8C0, a header at 0x0-0x10 that
  looks like checksums (an edited `backup.bin` is refused: the table is
  made again from the factory ranking, the one every fresh start shows).
  Entry: +0 the weight in grams (8130 for 1st), +4 lure and area bytes, +8
  the first initial (high byte) and the separator (low, 0x1D '.'), +12 the
  last initial (high byte). Main RAM holds copies (0x122B76 and 0xA644E,
  12 bytes an entry, the weight 32-bit then the same bytes) used for the
  lures, but **the names are drawn from backup SRAM**: RAM pokes change
  nothing.
- **The character codes** (the three name bytes): 0-25 A-Z, 26 '&', 27
  '#', 28 '!', 29 '.', 30 space, 31-40 the digits 0-9; 41 and above draw
  garbage. 41 characters in all; no lower case, no ':', '-', '/', '?'.
- **Written while the game runs** (core debug switch `M3_BACKUP_POKE`,
  as `M3_RAM_POKE` but into backup SRAM, at its offsets in `backup.bin`)
  the checksum is not looked at again: the attract draws what was written.
- **The ranking scrolls**, it has no pages: from a fresh save the ranks
  count down from ~44th at ~7400 to 1st-7th at ~7800 (~10 frames a row),
  and again from ~15000. A row's three letters are put in tile RAM when
  the row scrolls in, not after; so entry i is given its own triple
  before the scroll (all 41 codes as 14 triples, entry i the triple
  i mod 14, poked at frame 7000): every triple then passes on screen
  (checked: 7480-7800, e.g. 4th JKL, 5th MNO, 6th PQR, 7th STU, 11th
  "0 1", 12th 234). The attract runs the same from a fresh start with
  the clock fixed, so the frame and place of each row are the same on
  every machine (as the title picture's frame).
- **The look**: yellow at the top through orange to red at the foot, a
  black outline, ~20x26 pixels a letter at the game's 496x384, set in
  three fixed slots across the NAME column; the same style as the weight
  digits.
  How the core would take it is planned in ROADMAP 2 step 2 (a, b built:
  next section).

### The ranking's letters cut on the logo's run (2026-12-21)

Built (ROADMAP 2 step 2 a, b; core's side in core603 docs/TECHNICAL 2j;
ours `src/reel/reel_font.*`, registered by `reel_look.cpp`):
- **Where they are.** The ranking's letters are alone in **tile layer 1**
  (layer 0 the header and column heads, layer 2 the GetBass backdrop):
  three cells of 32x32 at x 392, 424, 456 of the 496x384 screen, rows
  48 pixels apart; the letters 12-32 pixels wide inside their cells
  (ink measured on layer 1 alone, `M3_LAYERS=1` with `--from-3d`).
- **When.** The core's logo run counts frames as `reel603_headless` does
  from a fresh save (the STU row at y 277 at frame 7800 in both). With the
  poke at 7000 (`font_step`; each entry i the triple i mod 14), the rows
  enter the list's top, the cell's top at **y 132**, every **8 frames
  from 7372** in falling rank, so triple 7 (VWX) first, then 6 ... 0
  (ABC), 13 ... 8 (found with `REEL_FONT_DUMP=DIR`, layer 1 every 4
  frames 7300-8000; each row's picture the same wherever it is, 14
  different ones). Every row is whole there (nothing on the lines just
  above and below it: checked by the cut, which fails otherwise).
- **The cut** (`font_cut`, at 7372 + 8n): each letter's ink moved to the
  left of its 32x32 cell in a sheet of codes 0x20-0x8f (ASCII; 7 rows),
  its advance the ink's width + 2; the space 12; done at 7476
  (`font_last` 7484), long before the title's frame (10816): the run is
  no longer. Lower case is the capitals for now. `font_line` 0.75: a
  row's letters 36 pixels high at 1080 lines (the 8x16 fonts' 48).
- **Checked**: `reel603_headless --arcade-pieces` (run 8 s) and the
  window's PREPARE write the same `font.png` + `font.adv` (all 41
  characters right, seen); the window takes the font when it is made
  (Outfit before); title, main menu, Settings, Game options, Controls at
  16:9 and 4:3, pause over the game.
- **Left**: at 4:3 some Settings labels drop to the small size and are
  cut ("PICTURE WID"); on Controls "CAST - START A GAME" runs into its
  key; the menus' colours (every text now yellow-to-red: the selected
  row only by its bar). The signs and lower case: next heading.

### Our glyphs in the ranking's style (2026-12-21)

Built (ROADMAP 2 step 2c; `src/reel/reel_font.cpp`, `finish_font`, run
when the last row is cut):
- **The game's letters measured** on the cut sheet: the body of a
  capital rows 3-28 of its 32x32 cell, strokes ~8 pixels thick; the
  colour by row only (red at the top, orange, yellow, pale yellow at the
  bottom; where it changes the even and odd columns differ, a dither);
  the body's bottom row and every other row of its left edge (light half)
  grey RGB 107,107,99; a black outline 2 pixels wide round it (every
  pixel within a distance of sqrt 5 of the body); its lowest row under
  the body dithered dark brown (90,82,41 / 49,24,24).
- **Ours drawn that way**: each sign a body made of rectangles,
  triangles and ellipses (4x4 samples a pixel, more than half in), then
  painted as above with the colours read from the cut 'I' (columns 4, 5;
  nothing of the game kept in the program). Made: `[ ] | = - _ + : ; ,
  ' " / \ ( ) < > ? % ~ *`, the arrows (0x81 up, 0x82 down, 0x8E 0x8F
  left, right), the middle dot 0x83 and `GAME_MISSING` 0x84 (a block
  with a '?' cut out). '.', '!', '#', '&' stay the game's.
- **Lower case as small capitals**: each capital's body taken from the
  cut sheet (what its black outline closes in, without the dark
  colours), its enclosed holes widened by a pixel (else B, D, O, R close
  up once outlined again), drawn 0.8 as wide and 0.75 as high on the
  baseline, its ramp stretched over its own rows so it keeps the red top.
- `logo_version` 2 (`font_look`): a window with an older font makes it
  again (seen: `logo.version` 1 -> 2, the new `font.png` the same as
  `reel603_headless --arcade-pieces`'s).
- **Checked** (window, 960x540 and 1920x1080): title, main menu, Game
  options, Settings (the volume's `[ = = ]` slider, `◀ ▶`), Controls
  (`↑ ↓ ◀ ▶`, `·`), Credits (commas, colons, brackets, mixed case). Not
  checked: 4:3, pause over a game, Android.

### The letters' light edge pixels (2026-12-23)

The maintainer saw white pixels round the menu's letters. Found by printing the
cut 'I' and 'A' pixel by pixel: **outside** the black outline the game draws a
ring one pixel wide, every other pixel grey or brown (107,107,99; 90,82,41;
49,24,24): its smoothing onto the ranking's gold backdrop. On the menus' dark
panels it is a row of light specks. Ours copied it under each letter (the
"dithered dark brown" row above), and the grey shade on every other row of the
left edge made teeth, and specks inside the small capitals.
- **Now** (`reel_font.cpp`): `clean_edge`, last in `finish_font`, takes the ring
  off each cut character (a flood from the clear pixels up to the black), draws
  the outline again as `paint` does (black, within sqrt 5 of the body) and fills
  the left edge's teeth with the body's colour. `paint` has no brown row and no
  teeth; the grey bottom row only on full-size signs.
- `logo_version` 4: an older `font.png` is made again at the next start (seen).
- **Checked**: the whole sheet before and after on dark blue; the window's main
  menu and Settings page at 1280x720. Not checked: 4:3, Android.

### The menus' colour and layout mock-ups (2026-12-21)

For ROADMAP 2 step 2's "Agreed" (colours to go with the letters' ramp):
- **The ranking's colours** (headless frame 7850 from a new save, `--gpu
  992x768`, read by pixel): its title bar is a vertical ramp in flat
  bands, blue at the top to red at the bottom: 0000FF, 2100DE, 4200BD,
  73008C, 73084A, C60039, E70018, FF0000; the column heads (RANK, WEIGHT
  ...) teal at the top to green: 39FFCE, 18DE94, 10C66B, 08A531; the
  backdrop gold EFA510 / F7BD21; the ranks' metal grey B5B584, D6D6B5,
  EFEFE7. The GetBass logo's letters use the same blue-purple-red.
- **What can change colour**: with the game's font (full colour) the texts
  can only be made darker or fainter, so the choice is the band under the
  page name (now Cab603's chequered strip and red line), the panels' top
  and bottom lines, the section rules, the scroll bar and the selected
  row's bar (core's `frontend.cpp`: `AMBER`, `BARS`, `LINES`, the band in
  `draw_arcade_menu`).
- **Mock-ups** (real window renders with a temporary core patch behind
  `M3_MOCK` / `M3_MOCK_LAYOUT`, kept only as `out/ui/menu_mock.patch`, not
  committed; the sheet `out/ui/menu_mockups.png`): A the ranking's band
  (the ramp above as 8 bands, a black line under), teal edges and rules, a
  blue-to-purple bar; B the same with a green bar; C gold edges, a purple
  bar. Layout L: on a page every label at one size (now a label a little
  too long drops to the hints' size, so sizes alternate row by row);
  Settings at the rows' size, the values' column after the longest label
  (fits at 16:9 and 4:3; "WHOLE SCREEN ▶" just past the panel at 16:9);
  Controls at the hints' size with the columns at 0.56 / 0.76 of the
  panel ("CAST · START A GAME" and "TEST (THE ARCADE'S MENU)" whole).
  Controls at the rows' size does not fit (the keys pushed off).
- **Chosen and built** (user, 2026-12-21): **C** and every label at the
  smaller size, the Menu colour row removed. Built as core's
  `ArcadeLook::menu_band` / `menu_edge` / `menu_bar_l` / `menu_bar_r` /
  `menu_labels_small` (core docs/TECHNICAL 2k; Cab603 sets none),
  `src/reel/reel_look.cpp`: the band the ranking's 8 colours, the edges
  gold EFA510, the bar 4200BD to 73008C (half alpha at the right), labels
  at the hints' size, Controls' keys at 0.54 and pad at 0.73 of the
  panel. Checked in the window at 1920x1080 and 1440x1080: title, main
  menu, Settings (no Menu colour row), Game options, Controls (every
  label whole, "PAD OR WHEEL" inside the panel). Not checked: the pause
  over a game, Android. The title's chequered strip stays (ROADMAP 2
  step 3: the lure strip).

### The ranking's lure icons (2026-12-21)

For the title's strip of lures (ROADMAP 2 step 3, the user's idea):
- **The lure is a byte of the ranking in backup SRAM**: an entry's +4
  value (backup.bin, low byte first) holds the **lure in its high byte
  (0-8)** and the **area in its low byte** (0 LODGE, 1 CAPE, 2 INLET, 3
  PALACE). **Nine lures**: 0 green crankbait, 1 orange-and-white
  crankbait, 2 orange minnow, 3 spotted minnow, 4 red-and-yellow
  crankbait, 5 spinnerbait with gold blades, 6 green frog-coloured
  minnow, 7 pencil popper, 8 spinnerbait with a silver blade. The
  factory ranking already uses all nine.
- **The icon follows a backup-SRAM poke** as the names do (checked: ranks
  41-45 poked to 0x0800 at frame 7000, `M3_BACKUP_POKE`, all show the
  silver spinnerbait, area LODGE).
- **Where**: tile layer 1 with the names, one per row in **x 240-311**
  (between the weight's "g", which ends at 238, and the area at 312), the
  row's 32 lines (its top at y 132 as it enters, as the letters); each
  icon's ink smaller (about 50-64 x 20-30), a black outline, its own
  colours.
- **Cut on the font's run**: `font_step` now gives entry i the lure i mod
  9 too (the menus' font unchanged: `font.png` byte-equal); the rows that
  enter at 7372 + 8n carry the lure (49 - n) mod 9, so all nine are on
  layer 1 by frame 7436, before the font is done (7476).
- **Mock-ups** (real window shot of the title at 1920x1080, the
  chequered rows painted out; the lures in alternating kinds, crankbait /
  minnow / spinnerbait / popper, repeated across, nearest scaling): A
  bare on the picture's dark gradient at 1.5x; B on a black band with the
  menus' gold lines; C on the ranking's blue-purple-red band with gold
  lines; D bare at 2x, every other lure turned round. (A's "band" was
  the mock-up's patch over the chequered rows, not a design.) **The user
  chose D.**
- **Built** (core docs/TECHNICAL 2l; ours in `src/reel/reel_font.cpp`):
  `font_cut` cuts each lure's ink from its row (rows n 0-8 of the font's;
  none: no strip, the core's band) and once all nine are there lays them
  out: the order 4 3 8 0 7 2 5 1 6 (crankbait, minnow, spinnerbait, ...),
  18 game pixels apart, every other one turned, the nine twice (the second
  pass turned the other way, nine being odd): `strip.png`, 1292x32;
  `strip_k` 2 (2 window pixels a game pixel at 1080 lines); `logo_version`
  3. The font byte-equal. Checked in the window: the pieces made again
  on start (PREPARE), the title at 1920x1080, 960x540 (1x) and 1024x768.

### The rest of the menus in the look (2026-12-22)

ROADMAP 2 step 4. Every screen of `reel603` looked at in the window; what
was not yet in the look, or wrong, and is now right (core docs/TECHNICAL
2m; ours in `src/reel/reel_look.cpp`, `reel_module.cpp`):
- **The first start's ROMs screen** was Cab603's (chequered band, red
  bar: no set chosen yet); now the ranking's band, gold lines, purple bar
  (the colours registered for the set `""`). Its letters stay Outfit: the
  game's are cut from the ROMs it asks for.
- While the menus are being made its labels were tiny; now full size.
- **ROMs**: "(UPRIGH" cut by a big READY; the status is now small.
- **Racing words**: "Back to the race.", "race, laps ... the announcer",
  "wheel inputs", "PAD OR WHEEL": now the game's own.
- **Pause**: the attract's PRESS START BUTTON / FREE PLAY read through the
  key hints; its foot is darker.
- The core's old animated background is no longer drawn anywhere (the
  title picture, darker, or black before it is made).

Checked: 1920x1080 (title, main menu and each row's preview, ROMs, pause
over the attract with Controls, first start from an empty folder to the
title), 1440x1080 (Credits' preview, ROMs), 960x540 (Settings, Game
options); core603_tests pass. Not checked: the pause during fishing,
Android, Windows, Cab603 against this core. For a first-start test run
from an empty folder without `--data` (with it there is no ROMs screen).

## 14. The look compared: Supermodel, MAME, the PC port (2026-12-20)

### Supermodel captured headless
- `tools/dev/vpad.py` (ours, from Cab603, MIT): Supermodel runs inside
  `gamescope --backend headless`, pictures by `gamescopectl screenshot`,
  inputs from a uinput pad (never keys). Our copy: `ref/supermodel/`
  (binary, Config, Assets from the build named in CLAUDE.md; `ROMs/getbassur.zip`
  -> `roms/bass.zip`; not in git). Run it **from that folder** (it reads
  `Config/` from the working folder; otherwise "No complete games found"),
  with `--sync ''` (Bass prints no "Extra Hardware:" line):
  `cd ref/supermodel && python3 ../../tools/dev/vpad.py --sync '' --shots 40,52,64 --shot-dir ../../out/sm --size 992x768 --end 70 -- ./supermodel ROMs/getbassur.zip -no-sound -true-hz -res=992,768`.
  The PNGs carry alpha (`magick -alpha off`); ffmpeg's tile of them came
  out grey: make sheets with `magick montage`.
- Coin (pad button 10) gives CREDIT 1; presses of buttons 1 (Supermodel's
  InputFishingCast) and 9 (Start) at 40-62 s did **not** start a game.
  Not yet found why (timing, or the upright's start = cast mapping).
- Supermodel's attract from power on: SEGA logo, the GetBass title
  (~40 s), HOW TO PLAY (the cast view at the lodge, ~44-80 s), the
  underwater lure demos. Ours (fixed RTC) runs the demos in another order:
  the title at frames ~8150-8300, HOW TO PLAY from ~8450.

### The same scene, ours and Supermodel's
- HOW TO PLAY's cast view (ours frame 8600, Supermodel ~64 s, 992x768):
  alike; our water lower third is mean RGB 105,135,143, Supermodel's
  84,114,120: ours ~20 levels brighter, the jetty's reflection weaker.
- In our game (coin 2000, cast 2100/2400/2700, cast 3600, frame 4200, LODGE)
  the picture is hazed lavender. The viewports' fog then: the world's
  viewport colour 0.88,0.88,1.00, start 0.282, density 0.00005
  (`BASS_VP_LIGHT=1`): the game's own setting. Supermodel's fog formula is
  ours (start + depth x density, clamped, x the polygon's light modifier).
  With `BASS_NO_FOG=1` the scene looks like Supermodel's HOW TO PLAY. Not
  yet seen: Supermodel's in-game LODGE (no game started there).
- MAME (software, ref/mame-snap) draws the attract's water opaque cyan
  (it has no translucency for it); not a reference for the water.

### What is under the water in the cast view
- The surface is `tex0 009230` (flags 1031, colour alpha 0x8f, four shades,
  ~170 polygons) in the world's viewport. Left out (`BASS_SKIP_TEX=009230`)
  only the mirrored world shows: **no lake bed and no bass models are
  sent** in that view (but they are loaded: "The real bass during the
  cast"); small dark-blue fish shapes near the jetty are drawn
  over it. To see fish while casting needs more than a clearer surface
  (docs/plans/ROADMAP.md 3.2).

### Clear water (Settings > Water, 2026-12-22; `src/reel/reel_water.*`)
- Texture `tex0 9230` is on three things, told apart by the vertex flags:
  the surface facing up (translucent, alpha 0x8f, unlit: flags bit 28
  clear), the same mesh facing down (opaque, unlit; culled from above, so
  any of it left in the scene means **the eye is under water**), and the
  lake's floor (opaque, lit, bit 28 set; one such polygon is also sent in
  the cast view, so smooth shading alone does not tell them apart).
- Fog (LODGE): from above the surface has its own viewport and fog (0.27,
  0.33,0.48, start 0.106, density 0.00066; the world's is the lavender one);
  under water the lake's viewport (density 0.0018) and the fish's and lure's
  (0.0011, start -0.216) share one colour, and the lake's start rises with
  the depth (-0.15 at the surface to 0.24 deep).
- **Clear**: from above, the surface's alpha x 0.6 and its fog (density and
  start) x 0.5: the mirrored world and the dark fish shapes stronger, the
  jetty's lavender haze kept. Under water, the density x 0.5 in every
  viewport of the lake's fog colour, the start kept (deep is still darker):
  posts, stumps and the surface show where Arcade has plain blue. Chosen by
  eye from x 0.7 / 0.45 / 0.2 (alpha) and 0.6 / 0.45 / 0.35 (density).
- **Arcade** (the default) sets no scene extras: frames 3500 and 4200
  byte-equal to the build before. Clear was looked at in LODGE, CAPE and
  INLET (cast view, in flight, under water), the attract's intro and HOW TO
  PLAY. The lure tutorials do not change (no surface in them); nor do the
  title and area cards (2D).
- It works on the built scene through core's `SceneExtras::built` (core
  TECHNICAL 2n). Headless: `reel603_headless --water clear`, also with
  `--from-3d`. Changed in the pause menu, it shows once the game runs on.
- Area choice for tests (free of the 2400 cast that takes it): `--press
  2240-2250:stickright` is CAPE; `stickleft` INLET.

### The fish shapes (2026-12-22; `soften_shapes` in `src/reel/reel_water.cpp`)
- Each is one VROM model (word 0x91771b): a flat quad, 100 x 50 units,
  facing the camera, texture `tex0 10571c` (128x64, RGB555 + alpha bit),
  opaque with the alpha test, no fog, in the fish's viewport. The opaque
  ones are drawn first, so the translucent surface lies over them. Found
  with `M3_PICK` and `M3_PRINT_MODELS` on a `.pic` of frame 4200.
- In LODGE, CAPE and INLET (frames 3600-4700) they show at two levels
  only, their middles about 25 and 78 units under the surface. **Not
  depths**: the level goes with the way the shape faces (next section).
- Arcade cuts some in half along a slanted line (CAPE, frame 4300): the
  quad is whole, but the opaque mirrored bank hides part of it.
- Clear softened them for a day (blurred, faded by level); replaced by the
  real bass (next sections, 2026-12-22). `soften_shapes` is gone.

### The real bass during the cast (studied 2026-12-22, LODGE, headless)
- **The shapes are the real bass.** The game keeps 15 fish in RAM, 0x39c
  bytes each, the first's position at `0x13a044` (x, y, z floats; y up, the
  surface near 0, the bed about -150). In 50 samples (frames 3710-4200) each
  shape lay over one fish's x and z. Found by searching RAM dumps
  (`M3_RAM_AT`) for floats moving as the shapes of `M3_PRINT_MODELS` do.
- Heading: the 16-bit word at +0x0e, a full turn = 65536, is atan2(dx, dz)
  of the fish's own motion (246 moving samples). The one at +0x0c is
  probably the pitch, at +0x10 the roll (guesses). Only checked in LODGE;
  the addresses may be another area's too (not looked at).
- **The depth is not shown.** A fish at y -148 and one at -25 have the same
  level. Facing one way (matrix x scale +20) the quad's middle is 25 units
  down, the other way (-20) 77.5: the model turned half round, its offset
  with it. Each fish is shown for ~120 frames, then hidden for a while.
- **The bass models are in reach during the cast.** In a lure view (frame
  4900) the bass are sent as culling nodes of fixed address: a near one a
  body (`065ff4`, model `0dadcc2`, or `04d326`, a mesh in polygon RAM) and
  loose fins; the farthest (~980 units) mainly one model, node `04fbfa`,
  `0b2a579`, 852 vertices, with small parts (`04ca70`, `04b6f2`). The nodes
  checked and the bass's textures (`10d810`, `10da00`, `1e9a08`) are the
  same at frame 4200 (cast) as at 4900; both texture sheets are equal
  whole. Only the nodes' links and matrices (display list) are missing.
  The models have scale 1. Not found: whether the middle and the far
  model go by distance alone or by the fish too.
- The table's address is the same in LODGE, CAPE and INLET (15, 15 and 13
  fish). At `0x139ff8` two addresses: the second record's link
  (`0x13a370`) and the last's, 0x39c apart each, so the count is known.
- Models of 19 small parts (nodes `058b1a`-`058f8e`, four sets) near the
  bed, sent in the cast view too, are not in the fish table (crayfish by
  their parts and place: a guess).

### The real bass drawn in Clear (2026-12-22; `src/reel/reel_bass.*`)
- User's choice (A of ROADMAP 3 step 2). `ClearWater` is made anew for each
  scene and copies the fish table on the game thread; the scene walk draws
  each fish as the game's **far model** through core's `SceneDraw::draw`
  at the end of the world's first viewport (priority 1; all of them have
  the same world -> view matrix), and the game's shapes are left out.
- The model is 16 culling nodes: the front `04fbfa`, body pieces `04fc1c`,
  `04fc3e`, `04fc60`, `04fc82`, the tail `04fca4`, eyes and fins. Their
  places were measured from the game's own straight body at frame 4900
  (`M3_PRINT_MODELS`). The tail beat (four joints, a turn in 50 frames) is
  ours: the game's joint angles are not sent during the cast.
- **When**: a shape was sent in the last 180 frames and the eye is above
  the water. All fish show all the time; the arcade shows each ~2 s, then
  hides it.
- **Size** x1.5 (user, from pictures of 1, 1.5 and 2). **Depth**: the fish
  get a viewport of their own whose fog is the water's colour, and each
  takes 0.25 (surface) to 0.7 (150 deep) of it by the vertices' light
  modifier (sixteenths). Drawn 60 units nearer along the line of sight,
  for the mirrored bank, as the shapes were.
- No table (an odd address, `--from-3d`): the game's shapes stay as they are.
- Looked at headless: LODGE, CAPE, INLET, the attract's HOW TO PLAY
  (the game sends no shapes there: no fish), under water (unchanged), MSAA with motion smoothing. 4300 frames headless take
  ~0.8 s more than Arcade on the laptop. Not seen in the window's fishing.

### Enhanced water (Settings > Water, 2026-12-22; `src/reel/reel_water.*`)
- Clear, with the surface seen from above drawn by core's water pass (core
  TECHNICAL 5e): ripples, the reflection bent by them, glints. **Medium**
  chosen by the user from three (slope 0.08 / 0.16 / 0.28); the numbers are
  at the top of `reel_water.cpp`, `REEL_WATER=slope,speed,down,glint` tries
  others. Under water it is Clear.
- **The mirrored world and sky are in the picture before the surface**: the
  mirrored world in the world's viewport, the sky in the 2D layer below.
- The surface is one flat model at height 0 in all three areas (519, 648 and
  216 vertices, up to 18000 x 16000 units). Its texture coordinates are fixed
  to it but **stretched on some triangles**, so the ripples go by the place
  on the lake, from the model's matrix.
- What the game draws in viewports after the surface's (the cast marker, the
  lure, its fish, the angler) is flagged as under the water: unflagged, the
  marker was reflected in broken pieces.
- The game's sun is behind the player, where no ripple would glint; the
  glints' sun is put opposite, as high. A choice of ours, not the game's.
- Ripple time is the board's frame count: it stops with the game, and
  headless runs repeat.
- Settings: `water = 0 / 1 / 2` in settings.ini; an old `clear_water = 1` is
  read as Clear.
- Checked: Arcade and Clear byte-equal to the build before (frames 3500,
  4200, 4260, 4500, 4900 in LODGE, CAPE, INLET); Enhanced headless in the
  three areas, 4:3 and wide, cast in flight, under water, with motion
  smoothing; HOW TO PLAY in the window too. Not seen: fishing in the window.

### The clock and the conditions (2026-12-22, the user's question)
- The game's conditions do not go by the board's clock: LODGE to the first
  cast (frame 4200) with `--rtc` at 0, 6, 12 and 20 h, January and July 2000,
  and June 2026: same picture, water temperature and fish table; of the
  8 MB of RAM only the year and month (at most 3 bytes) differ. A whole game
  was not tried.

### The bass's missing body pieces (2026-12-22, a fault put right in core)
- Two of the six body pieces of the middle and the far bass (`04fc60`,
  `04fca4`; `0540fc` likewise) start with a vertex shared with the polygon
  before the model, and the walk dropped such models whole (as MAME does):
  **distant bass had gaps in the tail in Arcade too**. Supermodel notes the
  same of this game.
- The vertex meant is the last polygon's of the model stored just before,
  the piece's own lower detail level: it is found through the node's table
  of levels (core TECHNICAL 2o). Arcade: 20 of 21 frames byte-equal to the
  build before, the other (4900) has distant bass. The old `src/video/`
  (`SegaBass`, `bass_headless`) still drops them.

### The linked footage
- youtube NPwK7-k8Q64 is "Sega Bass Fishing (PC) Playthrough", 4 h 20 min:
  the PC port of the Dreamcast conversion ("DC STAFF" in the credits; LINE
  TENSION bar, feet and pounds). Its water is darker, more opaque teal with
  a ripple texture; its HUD differs. Not the arcade's look: a picture of
  the port, not a target.

### The area cards in widescreen (2026-12-22; core TECHNICAL 5f)
- AREA 1 LODGE / CAPE / INLET with CLEAR WEIGHT are **one tile layer**
  (photograph, bars, words; frame 2560 with the presses above). In 16:9 the
  sides showed "CLEAR" backwards and torn white strips. Now the bars run on
  to the edges, the words show once, and the photograph is mirrored beside
  them (made up: the game has no more of it).
- Checked headless: the three cards at 16:9 and 21:9; 4:3 byte-equal; the
  attract to frame 16000 at 16:9 (80 pictures) byte-equal. Not seen: the
  cards of areas 2 and 3 in a game, and the cards in the window.

### Live shadows (Settings > Shadows, 2026-12-23; `src/reel/reel_shadow.*`)
Arcade (the default: none), Live, or Live, high; headless `--shadows live|high`. Core's
`Scene::shadow` (core TECHNICAL 5k, "For a game that is not in metres").
- **Where it can be seen**: the camera's swing up from the deck after each cast (LODGE frames
  5394-5470 of 15p's catch, INLET 5360-5400) and the attract's boat (2350-2800). In the standing
  cast view the shadow would fall on water just below the picture.
- **The boat** is two models at one place: the deck and its fittings (culling node 0x049a78;
  the display list's node points at its parent **0x049a6e**, which `at_car_node` sees) and the hull
  (0x049a64, by 0x049a5a). Its matrix only turns and moves; it stands for the shadow's
  "world", so edges stay put on the deck as the boat rocks. The deck's floor is at y -41.8 in it, the
  shoes' soles 3.8 above that. ~100 units a metre (a guess from the angler's height).
- **Casters**: every lit model wholly within the boat's length and width (+40) and -250..330 high:
  32-33 (the angler's parts, the seat, the motor, the reel and near rod). Only the boat's own viewport's
  models take shadows: the angler has a viewport of their own, with another sun.
- **The sun** is the boat's viewport's: ~20 degrees high behind the player in LODGE and INLET, on the horizon in
  the evening attract (a level deck then gets none, the gunwale's inside does). Strength: 0.85 of the sun's
  share of a deck's light, at most 0.6.
- **A soft patch under each shoe** (the angler's small upright models with the lowest soles): without it the
  feet looked as if above the deck.
- **The lake takes none**: its picture is a reflection.
- Checked: `regress.sh` with it off; the swing every 4th frame in Clear (Live) and Arcade water
  (high); the Settings row in the window. Not looked at: in motion in the window, CAPE, a phone.
- Cost (HD 620, 1920x1080, Enhanced water, the GPU's own ms; the extra over Arcade in the same round, mean of
  4 rounds): LODGE's deck 5425 Live +5.8, high +4.1; the standing cast view 5550 +5.6, +4.2; the attract's boat
  2700 +7.1, +9.2. Arcade itself is 28-32 cool, up to 43 as the rounds went on (heat, most likely): compare within a
  round only. The cast view pays though almost nothing of the shadow shows there; why high is the cheaper of
  the two in LODGE was not looked into.
- **The extra in the cast view is gone** (2026-12-23; core TECHNICAL 5k "Only where one can fall"). It was not the shadow but its
  code in the shader of every pixel, the lake's too: `w.on = false` there saved nothing (24.8 ms against Live's 23.3-23.8).
  Turning it off with the deck out of the picture would also have been wrong: the seat's post and the motor's box are part of
  the deck's model, still in the picture at 5550, with the angler's shadow on them. Now core draws only what can take a shadow
  with that code. Same settings as above, GPU ms, one or two readings: 5550 Arcade 19.3-19.7, Live before 22.8, now 19.4, high 19.3;
  5425 Arcade 39.7-40.4, before 42.1, now 41.2-41.5, high 41.7. The CPU's part: "What Live shadows cost the CPU" below. Pictures: LODGE 5394-5550 every 4th, Live in Clear, and four in high with Enhanced: byte-equal with before.
- **In Quality** (2026-12-23, `Rows::set_quality`): Arcade up to Medium (the default), Live at High, high at Highest,
  as Cab603's Car shadow. **Water is not**: measured again (two rounds, the second in reverse order, within 0.4 ms;
  the laptop was not idle), over Arcade water Clear is +0.3 ms and Enhanced +1.2 to +1.7, and it changes how the lake
  and the fish look: the player's taste. Settings saved at High or Highest before this read Custom. Seen in
  the window: Medium, High, Highest, Lowest, Water untouched by each.
- `REEL_PRINT_SHADOW=1`: the casters and the shoes; `M3_PRINT_SHADOW_MAP=1`: the map.

### What Live shadows cost the CPU (2026-12-24)
Core's `fit_shadow`, `shadow_runs` and `takes_shadow` with a clock round them (temporary), summed over each picture; this
laptop (HD 620), Enhanced water; `M3_DRAW_NO_READ=1`, the frames as `.pic` (`--from-3d`), medians in ms:

| | `fit_shadow` | `shadow_runs` | the CPU's whole part |
|---|---|---|---|
| LODGE 5425, 1920x1080 (`M3_DRAW_REPEAT=60`) | 0.44-0.55 | 0.79-0.82 | 4.6-5.0 (Arcade 3.1-3.3) |
| attract 2700, 1920x1080 | 0.51-0.52 | 0.50-0.55 | 4.3-4.6 (Arcade 2.8-2.9) |
| LODGE 5425, 160x90 (`M3_DRAW_REPEAT=300`) | 0.14 | 0.22 | 1.6 |
| attract 2700, 160x90 | 0.14 | 0.14 | 1.5 |

- **The work is small; the clock is low.** The same work is about four times quicker when the picture is tiny and the CPU
  hardly waits for the GPU. That the CPU's clock drops in the waits (governor `powersave`) is the likely reason, not measured.
  At 1080p the GPU's ~40 ms are what limits the frame rate. The 8.8 ms read before was noise.
- **A `.pic` is a little light**: the game run itself to 5425 has 732 models and 24,487 triangles to look at (the `.pic`
  632 and 14,279), and read 1.41 for `shadow_runs`, 1.97 for all three (one run, 1080p).
- **A box before the triangles was tried and left out**: one round every 16 triangles (a model is ~22 on average), tested
  against the map first. The answers were the same (32,867 models over LODGE 5394-5550 and the attract, none differ),
  but no quicker: 160x90 LODGE 0.21-0.22 against 0.22, the attract 0.16 against 0.14. A box made from the vertices reads
  them all anyway. Only one kept from the scene's making could save that, and it would have to follow the in-between pictures too.

### The look's settings in Get Bass (2026-12-22; ROADMAP 3 step 4)
- Core's Lighting, Textures, Anti-aliasing and Bloom looked at one at a time
  on `.pic` frames (the attract; the cast view and under water in LODGE,
  CAPE and INLET). **Enhanced lighting**: changes the angler, the lures,
  the outboard motor and the reel, nothing else (the world asks for no
  specular): right as it is. **Smooth** calms the far jetties, trees and
  water; **Sharp** a little crisper close up; **4x** smooths the weeds
  (alpha to coverage) and the jetty's edges: right as they are.
- **Bloom is on by default here** (the maintainer, 2026-12-23; off in Cab603):
  `Module::bloom_by_default`; Quality's Medium, High and Highest have it too, a
  saved setting is kept. Seen in the window with a new save folder.
- **Bloom was wrong here**: the lake is self-lit and pale, so at core's
  threshold (luma 0.75) the whole surface glowed: a white veil from above,
  detail lost from below (INLET frame 4200, CAPE 4950) and the timer washed
  out with it; the 3D HUD (timer, lever, arrows) had haloes of its own.
  Now (`Glow` in `src/reel/reel_water.*`, set for all three Water choices
  through core's `SceneViewport::glow_self`) the world glows from **0.85**
  and the HUD's viewport (always **priority 2**) never. Mean difference from
  bloom off, of 65535, before -> now: INLET 4200 2970 -> 1074, CAPE 4950
  1631 -> 251, LODGE 3900 448 -> 95. Chosen by eye among 0.75 / 0.80 / 0.85
  / 0.90 (at 0.90 next to nothing is left).
- Checked: bloom off byte-equal to the build before in 27 of 27 (9 frames,
  Arcade / Clear / Enhanced); a window run and the Settings page. So Arcade
  water now has a scene object too (it draws the same).
- Time a 1920x1080 picture (this laptop's HD 620, read back included,
  `M3_DRAW_REPEAT=40`; LODGE 3900 / INLET 4200, ms): arcade look 15.5 /
  15.5; each alone: lighting 15.4 / 15.1, Smooth 20.9 / 15.4, Sharp 26.5 /
  32.6, 4x 20.7 / 16.6, bloom 17.7 / 16.5; the defaults 32.2 / 23.8.
- The hints under Lighting, Bloom, Music and Effects spoke of cars and
  engines: now this game's own words (`Module::program_text`). Music is
  the menu's only: one sound board plays all of the game, under Effects.
- Frames of play for such tests: `--press 2000:coin,2100:cast,2400:cast,
  2700:cast,3600-3630:cast,4000-4030:cast,4500-5400:reel` (after 2100 the
  area's stick press, above): the lure lands by 4200, back at the boat by 5100.

## 15. Bass on core603 (core split phase 3; `src/reel/`, `cmake/reel603.cmake`)

### 15a. Step 1: the board boots on the core, headless (2026-12-21)

(Since 15k `./build.sh`, or `cmake -S . -B build -G Ninja`; then:) built
apart from the old program: `cmake -S . -B build-core -G Ninja
-DREEL_CORE=ON && ninja -C build-core reel603_headless` (core603 is the
submodule `core/`, pinned; `git submodule update --init`;
`-DCORE_DIR=../core603` builds against the working checkout) (the root CMakeLists.txt includes `cmake/reel603.cmake`
and stops; the old targets would clash with the core's, e.g. `musashi`).
The ROMs: `python3 core/tools/romtool.py roms/bass.zip` from this
folder (`core603.conf` names the set and `tools/romsets.json`, made by
`core/tools/dev/mame_romsets.py ref/mame-src`) -> `data/getbassur/`.
Its `crom.bin`, sound files equal the old `data/`; `crom_bank.bin` the
old one padded to 128 MB; `vrom.bin` 64 MB with the old 32 MB as its upper
half (MAME's `interleave_vroms` for 16 MB parts), the lower half zero.

What the core needed (core603 2f): the MPC106 on Step 1.x (`Config::mpc106`,
`"bridge": "mpc106"` in the set's table); Get Bass's `--press` names in
the game (`reel::Headless::press`). Reel603's part: `reel::Module` (the
window's hooks empty until step 3), `reel::Headless` (cast / select;
rod, reel, stick on the EEPROM's calibration, `src/reel/bass_eeprom.h`
from the old board), and the idle analog channels 2, 6, 7 at **0xFF**
(MAME's AN2 / AN6 / AN7, unused active-low; the core rests them at 0x00 /
0x80, and the game copies them to RAM at 0x1100C8-0x1100DF).

Compared with `ref/baseline/` (the old build, `build-old/bass_headless`):
- **Attract** (9000 frames, `--gpu 496x384`, new save): runs; frames 500,
  1000, 4500, 7500, 8000 equal to the pixel; the others differ in the 3D
  (water animation, the lure's place, a camera a little on).
- **Scripted game** (into fishing at the LODGE, reel held 4000-4600):
  reached; the game clock the same in every shot (1'20", 1'05", 0'35");
  frame 2600 (2D only) equal. **RAM at 6000: two bytes differ**
  (0x12E1E3 old E9 / new D0, 0x12E4DB 0C / 01), unexplained yet; the
  recompiler and the interpreter (`M3_NO_JIT=1`) give the same RAM, and a
  run with `--gpu` the same as one without.
- **The 3D picture differs**: the old renderer's haze is much stronger,
  and behind the far shore it draws mountains where the core shows hills
  and trees; the lodge darker on the core. Our old renderer's Bass work
  (TECHNICAL 8, 14) against the core's: step 2's gate.
- 35 s for the attract's 9000 frames (the recompiler, poll skip 84%).

### 15b. Step 2: the gate, state and 2D (2026-12-21)

**The two RAM bytes were the clock.** The headless tools fix the RTC at
different dates: the old one at 1764590400 (2025-12-01 12:00 UTC), the
core's `reel603_headless` at 946684800 (2000-01-01). The game reads the
clock at pc 0x2755C-0x275A0 (RTC year digits at 0xF0140028 / 0xF014002C,
stored as 1900 + or 2000 + the two digits): 0x12E1E3 is the low byte of
the year (0x7E9 = 2025, 0x7D0 = 2000), 0x12E4DB the month (12 against 1).
Found by dumping RAM from both builds at frames 30 ... 6000 (whole 8 MB
equal up to 1041, these two bytes apart from 1042, the frame the clock is
read), then `M3_RAM_WATCH=12E1E3,1` on the core (logs each write with pc).
**With `--rtc 1764590400` the core's RAM equals `game_ram6000.bin`
byte for byte.** Compare commands therefore always pass it:

    P=2000:coin,2100:cast,2400:cast,2700:cast,3600-3630:cast,4000-4600:reel
    build-old/bass_headless --frames 6000 --no-sound --press $P --dump-ram o.bin
    M3_NEW_EEPROM=1 build-core/reel603_headless --frames 6000 --no-sound --rtc 1764590400 \
      --press $P --save S/save --dump-ram n.bin     # S new each run
    (M3_NEW_EEPROM=1 since item 3c: TECHNICAL 15h "The baseline and a new EEPROM")
    (shots: old names fNNNNNN.png, core fNNNNN.png)

**The 2D with the same state.** One real difference, where the old build
is wrong: the lure-name banner (TECHNICAL 4, the stencil column; above).
No frame offset: the old shot at 3300 is nearest the core's at 3300.

**The 3D with the same state** (`--gpu 496x384`, both with that clock):
attract frames 500, 1000, 4500, 7500, 8000 and game 2600 equal; the rest
differ 2-70 % of pixels, no shift between them (best match at 0,0):
- Game (3300-6000): the old renderer darker and more saturated, the core
  lighter and hazier; behind the far shore the old draws mountains where
  the core has hills and trees; the 2D edges differ slightly too.
- Attract 1500-4000, 8500-9000: the water swirl's pattern (SEGA screen)
  and the water's look differ; not the core's smoothing, spread or
  texture filtering (`M3_NO_SMOOTH`, `M3_NO_SPREAD`, `M3_TEX_FILTER`
  leave it as it is). Open: which one MAME / Supermodel agree with
  (TECHNICAL 8, 14).

### 15c. Step 2: the gate, the 3D look (2026-12-21)

Every 3D difference between the old build and the core, with the same
state (`--rtc 1764590400`; the attract's RAM checked equal at 1500 too),
decided against MAME / Supermodel. **None is to be ported to the core.**

**The game's far shore (3300-6000): the core is right.** The "mountains"
the old build shows behind the lodge are what is left when the forest is
missing: with `BASS_NO_FOG=1` the old build draws bare mountains there; the
core draws a forested hillside in front of them. The forest is made of
billboard trees: translucent textured polygons (tex0 0e9808, 0ed828,
0ed830, flags 1061; 5000-8000 units away; found with the core's
`M3_PICK=400,100` on a `--dump-3d` `.pic`). The old walk sends them too
(`BASS_SCENE_STATS=1`: 46-160 of each) but draws them black at 3300 and
not at all at 4200. In the attract's HOW TO PLAY (8500, the same lodge) the
old build, the core and Supermodel all show that forest. Why the old build
loses it in the game is not known: a guess is its texture cache keeping a
stale copy when the game loads new textures. The fog formula is the
same in both renderers (`model.frag`), so the "haze" was these trees.
MAME (`ref/mame-snap/game3`, its own clock: an evening sky) shows the
mountains and billboard trees too, but its camera drifts (the rod at 0x80
reads as held right) and its lighting is dark: no use frame for frame.

**The attract's water swirl (SEGA screen, 1500-4000): the core is kept.**
One opaque mesh (tex0 009230, flags 7011) with moving texture
coordinates; the same effect in all three. The core's highlights are
whiter: pixels above 90 % grey in the top 150 rows: old 10 %, core 21 %,
Supermodel 16 % (another phase of the swirl); means old 114,193,213, core
128,205,223, Supermodel 115,211,210. Between the two, nothing to change.

**The water in HOW TO PLAY (8500-9000): both are too bright.** The
lower third's mean: old 108,143,158, core 117,157,173, Supermodel
84,114,123. Neither `--mame-tint` nor `M3_LIGHTING=0` moves the core's.
Left for ROADMAP 3.1 (the Water setting), to be done on the core.

Smaller differences (5000-7000, under 1 % of pixels) are in the same
scenes; not looked at one by one.

### 15d. Step 2: the gate, exactness (`check-exact`, 2026-12-21)

All with `build-core/reel603_headless --rtc 1764590400 --no-sound`, each
run a new `--save` folder; the PC files (`M3_PC_FILE`, `--pc-hist 0`) and
the RAM (`--dump-ram`) compared with `cmp`:
- **Poll-loop skip**: 3000 frames (coin 2000, cast 2100/2400/2700), the
  interpreter, with and without `M3_NO_POLL_SKIP=1`: **exact** (78 % of
  the CPU's cycles skipped).
- **Recompiler against the interpreter**: 5000 frames of the scripted game
  (`...,3600-3630:cast,4000-4600:reel`): **exact** (74 % translated).
  Block by block (`M3_JIT_CHECK=1 M3_NO_JIT_CACHE=1`, 2800 frames): 4944
  blocks checked, 0 failed. Across a power on (`M3_REBOOT_AT=1500`, 3200
  frames): **exact**.
- `core/tools/dev/jit_exact.sh` does these steps, and runs here since 15o
  (`JIT_RACE` in `core603.conf`).

**The gate (CORE_SPLIT phase 3 item 2) is passed**: RAM, 2D, 3D
(15b, 15c) and exactness.

### 15e. Item 3a: the core's controls take a game's own actions (2026-12-21)

The core's controls were a driving cabinet's only: a fixed action list
(steer, pedals, H-gate lever, views, START / SPECIAL / COIN / TEST /
SERVICE), a fixed Controls page, and `Controls::update` writing Daytona 2's
bytes. Bass's rod, reel, lure stick, cast and select had no place there.
core603 `f3892d8` (its TECHNICAL 2g) makes the list a table
(`ui::ActionSet`) that a game hands with `GameModule::actions()`, and
`GameModule::cabinet()` turns each frame's action values into the board's
bytes; the driving cabinet's table stays the default, so Cab603 is
unchanged (its tests and `regress.sh` PASSED against it; its window's
Controls page and key driving checked). `core/` here and in Cab603 point
at it. Bass's own table and cabinet are item 3b. Not run: Reel603's
headless baselines again (the change is in the window's controls only;
`reel603_headless` rebuilt).

### 15f. Item 3b: Bass's controls and the reel603 window (2026-12-21)

`build-core/reel603` (`src/reel_main.cpp`, `app::run` around
`reel::Module`) is the game in a window on core603. Its cabinet
(`src/reel/reel_cabinet.cpp`): the old program's 15 actions, names and
defaults (`ui::ActionSet`, three sections: rod and reel, lure stick,
cabinet; START the start action), and `cabinet()` setting IN0 (coin 0x01,
test 0x04, service 0x08, start 0x10) and IN2 (cast 0x01, also pressed by
START; select 0x02) as the old `apply()`. The shell copies only IN0, IN2
and analog 0-2 from the main thread (a driving cabinet's), and the analog
bytes need the game's calibration from the board's EEPROM (game thread):
so `cabinet()` keeps the rod, stick and reel positions (under a mutex) and
`inputs()` (game thread, before each frame) places them with
`set_analog` (`bass_eeprom.h`), AN2/6/7 0xff; outside GAME the positions
are at rest and IN2 is 0xff (the shell's idle IN2 is a lever's, ~0x50).
`booted` = frame 435 (the boot runs fast until then).
Checked in the window (960x540, keys by `M3_UI_SCRIPT`): boot fast,
coin, cast into the area choice, the LODGE, fishing with the rod moved
and the reel wound; the Controls page shows the table. One coin gives
9 credits, as `reel603_headless --press 2000:coin` (the EEPROM's coin
setting, not the window). Not checked: a pad (none connected); the
headless baselines (the headless tool does not use these hooks).
The old `M` mouse rod came back in 15l; `--help`'s key list is still the driving cabinet's (the
core's text).

### 15g. Item 3c: Game options in reel603 (2026-12-21)

The arcade's settings and the menu's music are Reel603's own lines in
settings.ini (`reel::Options`, `src/reel/reel_settings.*`; the old keys
`region`, `free_play`, `difficulty`, `game_time`, `continue_time`,
`attract_sound`, `coin_setting`, `menu_track` and their defaults: Export,
free play). Their rows (`reel::Rows`, `reel_rows.*`): the Game options page
(Game: difficulty, game time, continue time; Cabinet: free play, region,
attract sound; the old texts) and Settings' Menu music (kept, played from
item 3d). `arcade_changed` (main thread) copies them under a mutex;
`eeprom_in` (game thread, the board's EEPROM loaded, before power-on)
writes them with `set_settings` (`bass_eeprom.h`: both copies, CRC made
again; TECHNICAL 3c), as Cab603's `arcade_settings`.
A first start (no EEPROM): the module's `BoardHooks` say the settings are
written once the EEPROM is valid, so the core's `single_if_new` runs the
board 400 frames, the game writes its defaults (well inside 400), and ours
go in. Checked in the window: a fresh save gets Export and FREE PLAY in the
attract; Game options set to free play off and USA (keys) reach
settings.ini, the EEPROM (both copies) and the game (the FBI screen,
CREDITS in the attract). Not checked: the Menu music row (its page not
opened); a pad. The game's
test menu's changes to these six come back: the next heading.
A new backup RAM shows **CREDITS 5** in the attract with free play off:
the old `bass_headless` the same with the same EEPROM, so the game's (or
the board's), not the window's; why not looked into.

### 15g2. The test menu's changes kept (2026-12-24)

A change made in the game's own test menu to one of the six settings above
now reaches settings.ini and the Game options page (before, ours were
written over it at the next start). The game writes the EEPROM when a page
of the test menu is left. `Module::after_frame` (game thread) compares the
EEPROM with its last look; once the CRC is right again (half written, it is
not), `take_changes` (`bass_eeprom.h`) puts **only the fields the game
changed**, in range, into the settings for the next start, and
`take_arcade` (main thread, each frame and at the end) hands them to the
menus and saves. So the later change wins, the test menu's or ours, field
by field. A coin setting other than 27 turns free play off and is kept as
the coin rate; 27 turns it on and leaves the rate. BACKUP DATA CLEAR and
the hidden country screen: not tried.

Checked in the window: difficulty, game time and coin setting changed in
the test menu, in settings.ini and the EEPROM after it and after a second
start; with other values of ours before (USA, continue time 7), those left
alone; by the menus (Play, F2, Main menu), Game options shows the new
difficulty. regress.sh passes. Presses for the test menu (`--press`, with
an EEPROM written before): `600-610:test`, ready by frame 900 with the
arrow on EXIT; service moves it, test chooses; GAME ASSIGNMENTS is 9
services on. COIN ASSIGNMENTS: START and CONTINUE are one stop, the setting
number the second.

### 15h. Item 3d: the logo and the menus' music in reel603 (2026-12-21)

**The logo** (`src/reel/reel_look.*`): getbassur's `ui::ArcadeLook`
(logo frame 4680, TECHNICAL 13 "The logo") with its own `tile_logo`, the
old `ui::extract_logo` (tile layer 1 the logo, layer 2's white shape
joined to it): the core's tile-logo maker was Scud Race's (letters cut out
of layer 2), so core603 got the hook (core docs/TECHNICAL 2h).
`reel::logo_board()`: our board hooks on the core's logo run, and after a
new EEPROM's first boot the game's settings must be there (`ee_valid`).
No game font or title picture registered (phase 4). Checked: headless
`--logo` and the window's PREPARE (a set folder without logo.png, fresh
save) both make a 423x233 logo **equal pixel for pixel** to the old
`data/logo.png`; the title shows it (Intel HD 620, 960x540).

**The menus' music**: a second core `m3::SoundBoard` of the module's own
(loaded in `board_ready` from the set's sound ROMs) plays Settings' Menu
music track with `play_track` (TECHNICAL 11a) in mode MENU, ~80 ms kept
queued through `put_audio`, x3 and the music volume (the old
`MENU_MUSIC_GAIN`); any other mode clears the stream once and stops.
`music()` is on the game thread, between the main board's frames; the
two 68000s share Musashi by swapping contexts. Checked in the window by
`M3_AUDIO_WAV`: track 0x18 from ~1.75 s (rms ~2900 over 49 s, with the
logo being made alongside); `menu_track = -1` silent. Not kept from the
old program: the music's fade with the front end's own fade
(`FrontEnd::music_level`, main-thread state). Not checked: the Menu music
row changed in the menu, by ear.

**A race found on the way** (core docs/TECHNICAL 6 "One 68000 core,
several threads"): `Model3::power_on` resets the sound board's 68000 on
the shared core from whatever thread; the logo run powers its board on
the PREPARE thread while the menu music runs on the game thread. The first
window run of this item had 47 s of silent menu music (not seen again in
four runs). core603 now holds one lock around every board's reset and run.
Checked: Bass headless with sound byte-equal WAV (3000 frames) before and
after; Cab603's `regress.sh` against the core checkout.

**The baseline and a new EEPROM.** Since item 3c the module's board hooks
say a blank EEPROM has no settings yet, so the core's headless tool (as
the window) runs a 400-frame first boot and powers on again before the
run (`headless.cpp`, `single_if_new`); a fresh `--save` therefore no
longer starts where the old `bass_headless` did and the 6000-frame RAM
differed (14518 bytes from 0xF2F64). Bisected: 3a equal, 3c not. With
`M3_NEW_EEPROM=1` (the core's switch to skip that) the RAM is **equal to
`ref/baseline/game_ram6000.bin`** again, with this item's changes in.

### 15i. Item 4: what reel603 has from the core: import, packages, Windows (2026-12-21)

Each checked in the real program, nothing of Bass's own needed for it:

- **The import.** `reel603_headless --import data` in an empty folder with
  only `roms/bass.zip` (the zip's name does not matter: chips by CRC)
  makes `data/getbassur/` **byte-equal** to ours (6 files, 1.4 s). The
  window program in such a folder imports by itself at its first start
  (no screen shown when `roms/` holds the zip) and makes the logo in
  PREPARE. In test mode (`--frames`, `--press`) it does not import: it
  says "no game made in data/" (the core's rule); a menu start first.
- **The Linux package** (`tools/build_ubuntu24.sh`, TECHNICAL 10):
  `dist/Reel603.tar.gz` 3.2 MB: `reel603`, `reel603.sh`, `PLAY.txt`,
  `OFL-Outfit.txt`, an empty `roms/`; the check finds no data, no `.bin`
  or `.png`, no 64-byte piece of the program ROM inside the program.
  Unpacked into an empty folder with the zip: imports, boots, draws the
  title (3D, 2D, 16:9), writes `cache/getbassur/blocks.bin` and the kept
  code `code-linux-x86_64.bin`. `--with-data` puts this machine's
  `data/getbassur/` and `cache/getbassur/blocks.bin` in (never to share).
- **The picture settings.** A first start's `save/settings.ini` has MSAA
  4, bloom, the smooth texture filter, the screen's own height and motion
  smoothing on (the core's defaults); that run drew 2791 pictures between
  the board's; 4300 frames at 106 % of arcade speed (test mode runs as
  fast as it can) on this laptop's Intel HD 620, 24 run late. The scene thread and the
  recompiler's threads run as in Cab603.
- **Windows** (`core/tools/build_windows.sh --package`, MinGW-w64):
  `CMakeLists.txt` turned `REEL_CORE` on by default for Windows (the old
  program built for Linux only; both gone since 15k) and `core603.conf` names the Windows
  `PLAY.txt` (`WIN_PLAY`) and the Linux build folder for Wine's checks
  (`LINUX_BUILD=build-core`, a new key of the core's `win_check.sh`).
  `dist/Reel603-win64.zip` 3.1 MB, checked as the Linux one. **Found:**
  the first build linked MinGW's `libstdc++-6.dll`, `libgcc_s_seh-1.dll`
  and `libwinpthread-1.dll` (Wine: status c0000135, the program never
  starts; so would a real PC). `cmake/reel603.cmake` now links
  everything in on Windows (`-static`, as Cab603) and makes `reel603.exe`
  a window program (no console behind it); with SDL fetched it links
  libstdc++ / libgcc into the Linux program too (the first Linux package
  needed them: now only libc, libm). Then `core/tools/dev/win_check.sh
  all` under Wine: **33 of 33 same** (the import byte-equal; pictures
  every 600 frames to 3600 and the EEPROM equal to Linux's with the
  interpreter, the recompiler, the kept code made and loaded: 12339
  blocks, 20.4 MB); the window drew the attract's 3D and 2D.
  Not done: an icon for the `.exe`; a run on a real Windows PC.
- **Found on the way, in core603:** `ui::ActionState` lived in
  `controls.h`, which includes SDL; Reel603's game library (`src/reel/`,
  linked without SDL, as the headless tool) only built here because
  Arch has SDL3 in `/usr/include`. It moved to `bindings.h` (core603
  ffa6661). And `--help` listed the driving keys for every game: with a
  game's own actions it now lists them from its table by section.

- **Not found:** in the window (Linux and Wine) the headless baseline's
  presses (`RACE` in `core603.conf`) do not reach fishing by frame 4200:
  the title or the attract is shown. Not looked into.

### 15j. Item 5: the Android app, built (2026-12-21)

- **What the game gives the core's app template** (`core/android/`):
  `src/reel/android/` (named by `ANDROID_DIR` in `core603.conf`):
  `game.properties` (app id `org.reel603.app`, activity
  `org.reel603.app.Reel603Activity`), the activity (the core's
  `org.core603.GameActivity` under our name), `res/values/strings.xml`
  (the name Reel603) and the adaptive icon (`res/mipmap-anydpi-v26`,
  `res/drawable/ic_background.xml` + `ic_fish.xml`).
- **The icon** is our own pixel art, made by `tools/dev/make_icon.py`
  (edit that, not the XML): a green bass leaping with a red lure and a
  line, splashes, on lake water with wave bands; 64 x 64 pixels in the
  66 dp safe circle, one vector square per pixel. `--preview F.ppm` shows
  it as a launcher does.
- **CMake.** `CMakeLists.txt` turned `REEL_CORE` (gone since 15k) on by default for
  Android too (the core's `build_android.sh` passes no options of ours);
  `cmake/reel603.cmake` on Android makes `reel603` a shared library
  `libmain.so` (SDL's Java activity loads it and calls our `main` through
  `SDL_main.h`), waits for libadrenotools' hooks (`hook_impl`,
  `main_hook`: the GPU driver setting), skips `enable_testing` and the
  static libstdc++ link (the NDK's `c++_static` already).
- **Built:** `core/tools/build_android.sh --app` -> `build-android-app/
  reel603.apk`, 2.8 MB, in 1 min 53 s from clean: `aapt2 dump badging`
  gives package `org.reel603.app`, label Reel603, launchable activity
  `org.reel603.app.Reel603Activity`, minimum SDK 31; inside only
  `libmain.so`, `libhook_impl.so`, `libmain_hook.so`, the classes and
  resources (no game data). `core/tools/build_android.sh` (no `--app`)
  builds `build-android/reel603_headless` for ARM64. Version 0.1 / code 1
  unless `REEL603_VERSION_NAME` / `_CODE` are set (the core's script).
- **On the Pixel 3** (later the same day): `adb install -r` worked; with
  `roms/bass.zip` pushed to `/sdcard/Android/data/org.reel603.app/files/
  roms/` a fresh start imported it (`data/getbassur/`), made the logo
  (`logo: data/getbassur/logo.png (423x233)`) and showed the front end's
  title, "PRESS ANY BUTTON", at 2160x1080 (Adreno 630, Vulkan 1.1);
  the recompiler running. Its `log.txt` fills with MIR's "blocks:N:M:
  warning -- number ... is out of range" lines while it translates: not
  yet compared with the PC's. The first start (before the zip was
  there) ended after ~3 s: the user had closed it by mistake, not a
  fault.
- **Not yet checked:** the zip by the app's "Choose zips" picker, a game
  with a pad, the recompiler's speed; the headless program over `adb`
  against the PC's pictures. Bass's controls on a pad come from the core
  (TECHNICAL 15f); there are no touch buttons (user, 2026-12-20).

### 15k. The first program removed (2026-12-22; ROADMAP 4)

- **Gone:** `src/cpu`, `src/board`, `src/video`, `src/sound`, `src/ui`,
  `src/tools`, `src/main.cpp` (`SegaBass`, `bass_headless`), and the copies
  core603 has: `assets/fonts`, `tools/embed.cmake`, `tools/romtool.py`.
  All on the local branch `old-program` (a branch, not a tag: the version
  shown on the title is `git describe --tags`, which would name the tag).
- **The build:** the root `CMakeLists.txt` includes `cmake/reel603.cmake`
  with no switch (`REEL_CORE` is gone) into `build/` (`build-core/` is
  gone from the docs and `core603.conf`). `build.sh` fetches the
  submodule, unpacks a zip newer than `data/getbassur/`, builds; without a
  zip it still builds (the program reads the zip itself). From clean: 2 min
  11 s on this laptop (i5, 4 threads).
- **Checked:** the scripted game of 15b to frame 6000, the tool of the
  commit before against the new one: RAM equal to
  `ref/baseline/game_ram6000.bin`, ten pictures (every 600 frames, 640x360,
  widescreen) byte-equal.
- **Lost with it** (nothing in core does the same): the mouse rod (15f; back in 15l);
  `BASS_SCENE_STATS`, `BASS_DUMP_SHEETS`, `BASS_DUMP_TILEGEN`,
  `--jukebox` (one piece of music), `--pcs` (unique PCs).

### 15l. The mouse rod (2026-12-22)

An action of the table like the others ("Mouse rod on / off", `mouse_rod`,
default `M`, so the Controls page lists it and it can be rebound), named as
`ActionSet::mouse`: core then holds the mouse in play and gives its movement
and buttons in `ActionState::mouse` (core docs/TECHNICAL 2q).
`Module::cabinet` adds the movement up to a rod place (`MOUSE_REACH` = 200
window points from the middle to the end, the first program's), adds keys
and stick to it, left button = cast, right = reel at full. Off: the rod
back to the middle. Under the pause menu the mouse is free and the place
kept (the first program turned the mouse rod off there).
`M3_LOG_PAD=1` prints what the cabinet gets when it changes ("cabinet: rod
+0.50 -0.25 reel 0.00 in2 fe mouse").

**Rod X aims the cast too**, not only the lure stick: three headless runs
alike to frame 3850, then nothing / rod left / stick left to 3990: the last
two show the same view, turned left. So the mouse alone can play; the
arrows (rod and stick) are still needed to choose an area or a lure.

Checked in the window with a scripted mouse (`M3_UI_SCRIPT`
`T:Mouse+DX+DY`, `MouseLeft`, `MouseRight`): from the coin to the cast's
aim at the LODGE with clicks alone, the view following the mouse; `M`, moves
and clicks in the menus do nothing. Not checked: a real mouse in the hand
(its speed), the lure in the water by mouse.

### 15m. core603's two lines merged: `--game SET` here too (2026-12-22)

`core/` had 15 commits of ours, GitHub's core603 one (`e8cdf44`, for Cab603's
issue #4); merged in `core/`. The code joined without a conflict; both had a
"2i" in core's docs/TECHNICAL: the published one keeps it, our title
picture's section is now **2r** (older commit messages say 2i).
Reel603 gains `--game getbassur`, `--no-menu` with Esc to quit, and works in
its own folder when started from another (core TECHNICAL 2i).

Checked, Reel603: core603_tests; a copy of the program started from an empty
folder with `--game getbassur --no-menu`: its games and save found beside it,
the boat at the LODGE drawn at 26 s, Esc ends it; no game made: it stays open
in the menus (no picture of them taken); an unknown set, or `--data` too,
ends with a message; the Windows and Android packages build (not run).
Cab603 on this core: `regress.sh`'s seven races, recompiler = interpreter and
poll-loop skip = none (3000 frames each, run by hand on this build:
`jit_exact.sh` always takes the game's own `build/`, whatever
`REGRESS_BUILD` says), core603_tests, cab603_tests.

Before the push GitHub's core603 had two more (`5bd6f33`, `6da358f`: bit 4 of
the sound board's control word shows a big sample ROM's upper half), merged
as well. Get Bass's samples are 8 MB, so nothing changes: the scripted game to
frame 4200, sound (`--wav`), RAM and picture byte-equal before and after. The
Cab603 checks above were made again on the final core and pass (its races run
without sound); core603_tests now has `sample_bank`.

### 15n. The attract's faults seen on the phone (2026-12-22; core TECHNICAL 5 "Scroll fog", "The tile layers' colour offsets", 5g)
- Reported on the Pixel 3, the same on the PC (headless, `--wide`), so in the
  shared picture code, not the phone's:
  - **a strip of sky in the distance under water** (frames 3120-3300,
    4080-4260): the gap between the surface's far edge and the lake bed's is
    the game's; the board lays the water's fog colour over the sky layer
    there. Put right by core603 `1e0f264` (scroll fog).
  - **white at the catch** (4350-4490): the game does fade to white, but all of
    it (Supermodel's picture at 83 s); ours left the sky and the words. The
    sky by the scroll fog and the layers' colour offsets, the words by the
    offsets. The same at 1700-1900, white into the lake.
  - **the title's sides** (4500-4850 and 8130-8380): `photo_sides`.
- The scroll fog also gives the sky the lake's violet haze in the attract, and
  a paler sky in LODGE's cast view: the attract's is now as Supermodel's; the
  cast view not compared (no game started there, TECHNICAL 14).
- Checked: attract to 8900 and a game to 6000, old and new builds: RAM the
  same; the recompiler, the interpreter and no loop skip give the same RAM.
- **Look at both regions' titles**: headless runs with a new `--save` are the
  Japanese set (GetBass), the window and the phone the English one (a wider
  logo; the title at 3950-4240 and 7510-7766). An `eeprom.bin` from a window's
  `save/getbassur/` put in the `--save` folder gives the English set.

### 15r. The CRT look and Settings in sections (2026-12-23, core603's; its TECHNICAL 5p)

Merged from core603's `main`, as Cab603 v0.3.0 has them; nothing of them is in `src/reel/`. Settings: Graphics, Light and shadow (our Water
and Shadows rows in it), Display, CRT screen, Sound. The merge joined two scales for live shadows: `reel_shadow.cpp`'s
`BIAS`, `LEAST` and `SOFT` are metres now. Checked: `regress.sh`; LODGE 5394-5550 with Live shadows, no pixel changed; the
area select with Scanlines and Trinitron, headless; in the window every section and the CRT rows with a look on, kept in
`settings.ini`. Not checked: the look on the window's own picture (its saved pictures are without it), a TV, Android, Windows.

### 15o. The game-level regression runs (`tools/dev/regress.sh`, 2026-12-23)
- Five scripted runs, each with a new save folder, compared by
  `core/tools/dev/regress_compare.py` with the recording in `ref/regress/`
  (not in git): the RAM at the end the same, under 0.1 % of a picture's
  pixels changed. `attract` (the SEGA screen, under water, the fade to white,
  title, HOW TO PLAY), `arcade` (4:3), `clear` and `enhanced` (wide; one game:
  LODGE, the lure, the cast, under water with a bass, the shore again),
  `title_en` (the English title's sides; its EEPROM a copy of a window's save,
  `ref/nv/getbassur-english.bin`).
- Then recompiler = interpreter (`jit_exact.sh`) and poll-loop skip = none
  (the interpreter), 3600 frames with `core603.conf`'s `JIT_RACE`.
- **A cast that lands** (found by trying presses): the lure taken at 2500 (cast), then
  cast held 2900-2930, reel from 3400. The coin is taken from 1100, just
  after the start-up. The presses' time also changes the time of day drawn:
  coin at 2000 or 1400 a day sky, at 1100 an evening one.
- About 70 s on the laptop, three programs at once (`REGRESS_JOBS`); the
  interpreter with no loop skipped is nearly all of it, and is one program.
- Checked: a second run passes; a wrong RAM sum, another setting's pictures
  and a missing EEPROM each fail; another build folder (`REGRESS_BUILD`) is
  used by both scripts. Sound is not compared.
- **Recorded again 2026-12-23** on core603's new renderer. core `bd49da3`: every
  run the same as before. Its `b46f9cc` (glass hides the glass behind it) took
  the trees' and far bank's reflections off the lake (up to 10.6 % of a
  picture); Supermodel's HOW TO PLAY has them. Put right in core ("solid texels
  under glass", core TECHNICAL 5); what is left, under 0.4 %, is the edges of
  those reflections, harder now, as the board's. Clear marks its surface
  `WATER_SURFACE` so that the bass's soft fins and tail still show under it.
- `ninja` stopping at Vulkan-Headers' `vulkan.cppm` ("not found in a
  `FILE_SET`"): `cmake -S . -B build` again put it right (cause not looked for).
- **One at a time in a folder** (2026-12-23): the script holds `flock` on
  `out/check.lock` while it runs; a second one, from another session too,
  waits for it and says whose it is. Two at once had cleared each other's
  runs in `out/regress/`. The file stays after a run: it holds nothing back
  by itself, never delete it to get in.

### 15p. The GitHub page's pictures (2026-12-23)
- `README.md` follows Cab603's; its media is on the branch `media`, captured
  headless with `--water enhanced --bloom --wide`, `M3_MSAA=8`, the English EEPROM
  `ref/nv/getbassur-english.bin`, `--shot` every 3rd frame, ffmpeg's palettegen for the GIFs.
- **A whole catch, scripted** (2,210 g, "BIG ONE!"; found by a sweep of eight rhythms):
  `2000:coin,2100:cast,2400:cast,2700:cast,3600-3630:cast,4000-4030:cast`, then from 4500
  every 80 frames `F-F+40:reel` and `F-F+12:up`. The strike at ~5040, "Fish!!" 5100, the
  boat 5500, the weight 5880. Another area: `2200-2230:stickright` INLET, `stickleft` CAPE.
- The window reaches fishing with the keys: `5`, then `z` at 21, 24, 28 s and 33-33.5 (`M3_UI_SCRIPT`).

### 15q. GitHub's builds and making a release (2026-12-23)

Made from Cab603's workflows (`.github/workflows/`):
- **`test.yml`** (each push to `main`, pull requests): `core603_tests`, and
  `reel603_headless` builds and starts. No ROMs there: `tools/dev/regress.sh` stays local.
- **`release.yml`**: Linux, Windows and Android packages on Ubuntu 24.04, each
  checked for game data, with `LICENSE` and `THIRD_PARTY.md` in the two PC ones.
  By hand (`gh workflow run release.yml`): a build only, the packages kept as
  the run's artifacts. On a `v*` tag: published as a release with
  `release-notes/<tag>.md` as its text (missing: it stops before any build);
  `v0.0.*` is marked Pre-release.
- **Making a release**: write `release-notes/vX.Y.Z.md`, commit, push `main`
  (core603's first), run `release.yml` by hand and try its packages, then
  `git tag vX.Y.Z && git push origin vX.Y.Z`.
- **The APK's key**: with the repository secrets `ANDROID_KEYSTORE_BASE64`,
  `ANDROID_KEYSTORE_PASSWORD` (and `ANDROID_KEY_ALIAS`, optional) it is signed
  with the project's key; without them with a debug key, new in every run, so a
  later version does not install over it. Reel603's key was made 2026-12-23, after v0.0.2 (whose APK has a debug key): the three
  secrets are set; the key and its password are the maintainer's, outside the repository (where `core/tools/build_android.sh
  --app --release` looks first). The certificate's SHA-256 starts `d08a890f79d51cd5`. Without the key no update installs.
- **Tried on the first build's packages** (a new folder, the zip in `roms/`):
  Windows under Wine: import, PREPARING, title and menu right. Linux: import and
  PREPARING right; leaving PREPARING showed the **old plain menus** until the
  letters were made (the maintainer saw it too): put right in core603
  (its TECHNICAL 2m).
- **The second build's Windows package crashed** at its second start under Wine
  (a division by zero in core's recompiler, a race between its threads; it could
  hit any system): put right, core TECHNICAL 8z. So try a package's **first and
  second** starts: they take different ways.
- **And on the second's**: Linux: from the zip to the logo made in 28-34 s on
  the laptop (nothing kept by the recompiler yet), then a second start into the
  LODGE. **The first start's loop** (ROMs and PREPARING before any board) does
  not read `M3_UI_SHOTS` / `M3_UI_SCRIPT` (only `M3_UI_SHOTS_ROMS`): no
  pictures there does not mean it hangs.
- **v0.0.2's trial build** (2026-12-23): Linux, and Windows under Wine: the first start from the zip to the logo inside 75 s, both at
  once; a second start into fishing with Live shadows and the Trinitron look set; the menu and Settings right. The look itself is
  not in saved pictures (15r). The APK was built and holds no game data, not started. Still a debug key.
