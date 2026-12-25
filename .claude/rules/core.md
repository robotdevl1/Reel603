---
paths:
  - "core/**"
---
# core603 (the submodule; its own CLAUDE.md, rules and `docs/TECHNICAL.md`)

Shared with Cab603: a change there must leave Cab603 as it was (its
`tools/dev/regress.sh` with `-DCORE_DIR`). Commit and push core first (check
`git -C core config user.email`), then the bump here: CLAUDE.md "Keeping core603 in sync".

Facts found here about the board, video and sound: TECHNICAL 2-5, 8, 11,
12, 14 (their `src/...` paths are the first program's, branch `old-program`;
the same files are in `core/src/core/`).

- PCI devices (MPC106, 53C810, Real3D DMA) are little-endian: byte-swapped
  on the way. The 53C810 runs **one** memory move per start; a whole script
  at once broke texture uploads.
- After a change to the CPU, timing or a device's reads: the same run with
  `M3_NO_LOOP_SKIP=1` and without must give the same RAM (`--dump-ram`,
  `cmp`), and the interpreter (`M3_NO_JIT=1`) and the recompiler too
  (TECHNICAL 15d); say so in the commit.
- Back faces are culled (the lake's surface is two meshes: opaque facing
  down, translucent facing up). Fog is the game's, per viewport.
- Sound starts ~22 s in (at the SEGA logo). `--wav FILE` with
  `reel603_headless`.
- Tests in the window: `M3_UI_SCRIPT="1.5:Return,4:Down"` (seconds:key),
  `M3_UI_SHOTS="2,5.5"` (pictures in SAVE/shots). Short (`timeout`): the
  window pops up on the user's desktop. Never send XTest keys.
- Debug switches: skill `video-debug`.
