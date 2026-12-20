---
name: study-routine
description: Find out what a part of the game's program does (who reads an input, writes a RAM byte, sends a sound command, what a routine is) with small tools, without reading disassembly listings. Use for any reverse-engineering question about getbassur code.
---
# Studying the program, cheaply

The context is the cost: never dump or read a whole listing or a long log.

1. Look in TECHNICAL 12 ("Game program facts") first.
2. Find the place by behaviour, with a one-line answer:
   - I/O reads / writes with the pc: `BASS_LOG_IO_FRAMES=A-B build/bass_headless ... 2>&1 | sort | uniq -c | sort -rn | head`
   - sound commands: `BASS_LOG_UART=1 ... | head`
   - where the CPU runs: `--pcs A-B` (-> `OUT/pcs.txt`), MAME's `pcs.lua` to compare
   - a routine: `--dump-ram out/r.bin`, then `unidasm -arch powerpc -basepc ADDR`
     on a cut of it (`dd`), 20-40 lines at most.
   Always end such pipelines with a count, `head` or `tail`.
3. Write what is found in TECHNICAL (addresses and our words, never the
   listing).
