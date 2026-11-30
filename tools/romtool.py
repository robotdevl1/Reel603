#!/usr/bin/env python3
"""Sega Bass Fishing (Model 3, MAME set getbassur): ROM zip -> data/.

Identifies the chips by CRC (any file names, any zip name) and writes them
the way the board sees them (TECHNICAL.md 1):

  crom.bin         8 MB, CPU 0xFF800000-0xFFFFFFFF, big-endian bytes
  crom_bank.bin   48 MB, CROM0..2 (each 16 MB), the banked window 0xFF000000
  vrom.bin        32 MB, Real3D VROM 32-bit words 0x800000-0xFFFFFF,
                  stored little-endian (word i at byte 4*i)
  snd_prog.bin   512 KB, 68000 program, big-endian bytes
  snd_samples.bin  8 MB, SCSP sample ROM, big-endian bytes

Usage: romtool.py [--list] ZIP [OUTDIR]
"""
import sys, os, zipfile, zlib, struct, json

# name -> (crc, role, position). Positions follow MAME 0.289's getbassur.
CHIPS = {
    # CROM (program): 64-bit lane (0 = most significant 16 bits)
    "epr-20646.20": (0xd740ae06, "crom", 0),
    "epr-20645.19": (0x8eefa2b0, "crom", 1),
    "epr-20644.18": (0xc28db2b6, "crom", 2),
    "epr-20643.17": (0xdaf02716, "crom", 3),
    # banked CROMs: (bank, lane)
    "mpr-20259.4":  (0x40052562, "cromb", (0, 0)),
    "mpr-20258.3":  (0x7b78b071, "cromb", (0, 1)),
    "mpr-20257.2":  (0x025bc06d, "cromb", (0, 2)),
    "mpr-20256.1":  (0x115302ac, "cromb", (0, 3)),
    "mpr-20263.8":  (0x1cf4cba9, "cromb", (1, 0)),
    "mpr-20262.7":  (0x52b0674d, "cromb", (1, 1)),
    "mpr-20261.6":  (0xb1e9d44a, "cromb", (1, 2)),
    "mpr-20260.5":  (0xc56b4c10, "cromb", (1, 3)),
    "mpr-20267.12": (0x48989191, "cromb", (2, 0)),
    "mpr-20266.11": (0xabd2db85, "cromb", (2, 1)),
    "mpr-20265.10": (0x28f76e3e, "cromb", (2, 2)),
    "mpr-20264.9":  (0x8d995196, "cromb", (2, 3)),
    # VROM: (part, byte offset of the chip's 16-bit word in a 16-byte group)
    "mpr-20271.27": (0x4b01c3a4, "vrom", (0, 0)),
    "mpr-20270.26": (0xdf68a7a7, "vrom", (0, 2)),
    "mpr-20273.29": (0x577e9ffa, "vrom", (0, 4)),
    "mpr-20272.28": (0xa658da23, "vrom", (0, 6)),
    "mpr-20275.31": (0xe739f77a, "vrom", (0, 8)),
    "mpr-20274.30": (0x7c7056ae, "vrom", (0, 10)),
    "mpr-20277.33": (0x9c75200b, "vrom", (0, 12)),
    "mpr-20276.32": (0xcbf966c0, "vrom", (0, 14)),
    "mpr-20279.35": (0x995a11b8, "vrom", (1, 0)),
    "mpr-20278.34": (0xdb3991ba, "vrom", (1, 2)),
    "mpr-20281.37": (0xda84b967, "vrom", (1, 4)),
    "mpr-20280.36": (0xc2c8f9f5, "vrom", (1, 6)),
    "mpr-20283.39": (0x7d8fb469, "vrom", (1, 8)),
    "mpr-20282.38": (0x1869ff49, "vrom", (1, 10)),
    "mpr-20285.41": (0x4aadc573, "vrom", (1, 12)),
    "mpr-20284.40": (0x5c7f3a6f, "vrom", (1, 14)),
    "epr-20313.21": (0x863a7857, "sndprog", 0),
    "mpr-20268.22": (0x3631e93e, "samples", 0),
    "mpr-20269.24": (0x105a3181, "samples", 1),
}
OPTIONAL = {"epr-18022.ic2": 0x0ca70f80}  # billboard Z80, not used
BY_CRC = {v[0]: k for k, v in CHIPS.items()}


def read_zip(path):
    found = {}
    with zipfile.ZipFile(path) as z:
        for info in z.infolist():
            if info.CRC in BY_CRC:
                data = z.read(info)
                if zlib.crc32(data) != info.CRC:
                    sys.exit(f"{info.filename}: CRC error in the zip")
                found[BY_CRC[info.CRC]] = data
    return found


def swap16(b):
    """Byte-swap each 16-bit word (MAME's *_WORD_SWAP)."""
    a = bytearray(len(b))
    a[0::2] = b[1::2]
    a[1::2] = b[0::2]
    return a


def lanes64(chips):
    """Four 16-bit chips (lane 0 = high) -> big-endian 64-bit words.
    The chips hold little-endian 16-bit words (MAME loads them swapped)."""
    n = len(chips[0])
    out = bytearray(n * 4)
    for lane, c in enumerate(chips):
        s = swap16(c)
        for k in range(2):
            out[lane * 2 + k::8] = s[k::2]
    return out


def build(found, outdir):
    os.makedirs(outdir, exist_ok=True)
    crom = lanes64([found[n] for n in sorted(
        [n for n, v in CHIPS.items() if v[1] == "crom"], key=lambda n: CHIPS[n][2])])
    banks = []
    for b in range(3):
        names = sorted([n for n, v in CHIPS.items() if v[1] == "cromb" and v[2][0] == b],
                       key=lambda n: CHIPS[n][2][1])
        banks.append(lanes64([found[n] for n in names]))
    bank = b"".join(banks)
    # fixed window: CROM0's first 6 MB, then the 2 MB program CROM
    fixed = bank[:0x600000] + crom
    assert len(fixed) == 0x800000
    open(os.path.join(outdir, "crom.bin"), "wb").write(fixed)
    open(os.path.join(outdir, "crom_bank.bin"), "wb").write(bank)

    # VROM: per part, 16-byte groups of eight chips' 16-bit words (bytes as
    # stored). Then pairs: word32 = (part word j) << 16 | (part word j+1)
    # where a part word is read little-endian, as MAME's interleave does.
    parts = []
    for p in range(2):
        names = [n for n, v in CHIPS.items() if v[1] == "vrom" and v[2][0] == p]
        size = len(found[names[0]])
        buf = bytearray(size * 8)
        for n in names:
            off = CHIPS[n][2][1]
            c = found[n]
            buf[off::16] = c[0::2]
            buf[off + 1::16] = c[1::2]
        parts.append(buf)
    vrom = bytearray(len(parts[0]) * 2)
    w0 = memoryview(parts[0]).cast("H")
    w1 = memoryview(parts[1]).cast("H")
    out = memoryview(vrom).cast("H")
    # out16[i + x] = part0_16[(j + x) ^ 1] for x < 8, then part1 for the next 8
    groups = len(w0) // 8
    import array
    a0 = array.array("H", w0.tobytes())
    a1 = array.array("H", w1.tobytes())
    if sys.byteorder != "little":
        a0.byteswap(); a1.byteswap()
    sw = [x ^ 1 for x in range(8)]
    res = array.array("H", bytes(len(vrom)))
    for g in range(groups):
        j = g * 8
        i = g * 16
        for x in range(8):
            res[i + x] = a0[j + sw[x]]
            res[i + 8 + x] = a1[j + sw[x]]
    if sys.byteorder != "little":
        res.byteswap()
    open(os.path.join(outdir, "vrom.bin"), "wb").write(res.tobytes())

    open(os.path.join(outdir, "snd_prog.bin"), "wb").write(swap16(found["epr-20313.21"]))
    open(os.path.join(outdir, "snd_samples.bin"), "wb").write(
        swap16(found["mpr-20268.22"]) + swap16(found["mpr-20269.24"]))
    json.dump({"set": "getbassur", "crc": {n: "%08x" % CHIPS[n][0] for n in CHIPS}},
              open(os.path.join(outdir, "romset.json"), "w"), indent=1)


def main():
    args = sys.argv[1:]
    if not args:
        sys.exit(__doc__)
    listing = args[0] == "--list"
    if listing:
        args = args[1:]
    found = read_zip(args[0])
    missing = [n for n in CHIPS if n not in found]
    if listing:
        for n in CHIPS:
            print(f"{n:16} {CHIPS[n][1]:8} {'ok' if n in found else 'MISSING'}")
        return
    if missing:
        sys.exit("Not a getbassur set; missing: " + ", ".join(missing))
    outdir = args[1] if len(args) > 1 else "data"
    build(found, outdir)
    print(f"{args[0]}: getbassur, {len(found)} chips -> {outdir}/")


if __name__ == "__main__":
    main()
