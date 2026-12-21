# Third-party code and references

| What | Where | Licence | From |
|---|---|---|---|
| Musashi 68000 core | fetched at build time (pinned commit 313ebf1, github.com/kstenerud/Musashi), our configuration `src/sound/musashi/m68kconf.h` | MIT, copyright Karl Stenerud (its `readme.txt`); its FPU uses SoftFloat (John R. Hauser's licence, in `softfloat/`) | upstream |
| Vulkan headers | fetched at build time when the system has none (v1.3.296) | Apache-2.0 / MIT, Khronos | github.com/KhronosGroup/Vulkan-Headers |
| SDL3 | system, or fetched and linked statically for the portable build (3.2.26) | zlib | libsdl.org |
| stb_truetype, stb_image | fetched at build time (pinned commit f58f558, github.com/nothings/stb) | public domain or MIT (the author's choice), Sean Barrett | upstream |
| Outfit typeface (Light, Regular, SemiBold, Bold) | `assets/fonts/*.ttf`, built into the program; licence `assets/fonts/OFL-Outfit.txt` (copied into the package) | SIL Open Font License 1.1, The Outfit Project Authors | github.com/Outfitio/Outfit-Fonts at 9027738 |
| Model 3 board, Real3D formats, tile generator, SCSP, 53C810 subset, JTAG IDs | `src/board/`, `src/video/`, `src/sound/scsp.*` (our code, written after MAME's behaviour; credited in the files) | our code (MIT); MAME's sources used as the reference are BSD-3-Clause (R. Belmont, Ville Linde; ElSemi, R. Belmont, kingshriek for the SCSP) | MAME 0.289 |
| ROM list (MAME `src/mame/sega/model3.cpp` ROM_START blocks, 0.289) | `tools/romsets.json` (made by core603's `tools/dev/mame_romsets.py`) | BSD-3-Clause (text below) | data taken from MAME's source: chip names, sizes, offsets, CRC-32 / SHA-1, which identify the player's chips; no ROM contents. Used by Reel603 on core603 |

References that are **not** part of this project:

- **MAME 0.289** (`ref/mame-src`, not committed): the hardware reference;
  BSD-3-Clause. Code written after it says so in its header and keeps the
  credit to MAME's authors (e.g. R. Belmont, Ville Linde for `model3*.cpp`).
- **Supermodel** (GPL-3): run and read to compare behaviour only. No code
  from it is copied, translated or adapted here.

A package built from this project carries Musashi (MIT), SoftFloat, SDL3
(zlib), stb (public domain / MIT) and the Outfit fonts (OFL) inside the
program: their notices go with it (the menu's Credits screen names them;
`OFL-Outfit.txt` is copied beside the program).

## MAME's licence (BSD-3-Clause), for the code and data adapted from it

```
Copyright (c) the MAME authors; for core/src/core/board/sega5881.cpp: Andreas Naive,
Olivier Galibert, David Haywood.

Redistribution and use in source and binary forms, with or without
modification, are permitted provided that the following conditions are met:

1. Redistributions of source code must retain the above copyright notice,
   this list of conditions and the following disclaimer.
2. Redistributions in binary form must reproduce the above copyright notice,
   this list of conditions and the following disclaimer in the documentation
   and/or other materials provided with the distribution.
3. Neither the name of the copyright holder nor the names of its
   contributors may be used to endorse or promote products derived from this
   software without specific prior written permission.

THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE
LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF
SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN
CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE
POSSIBILITY OF SUCH DAMAGE.
```
