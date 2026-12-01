# Third-party code and references

| What | Where | Licence | From |
|---|---|---|---|
| Musashi 68000 core | fetched at build time (pinned commit 313ebf1, github.com/kstenerud/Musashi), our configuration `src/sound/musashi/m68kconf.h` | MIT, copyright Karl Stenerud (its `readme.txt`); its FPU uses SoftFloat (John R. Hauser's licence, in `softfloat/`) | upstream |
| Vulkan headers | fetched at build time when the system has none (v1.3.296) | Apache-2.0 / MIT, Khronos | github.com/KhronosGroup/Vulkan-Headers |
| SDL3 | system, or fetched and linked statically for the portable build (3.2.26) | zlib | libsdl.org |
| stb_truetype, stb_image | fetched at build time (pinned commit f58f558, github.com/nothings/stb) | public domain or MIT (the author's choice), Sean Barrett | upstream |
| Outfit typeface (Light, Regular, SemiBold, Bold) | `assets/fonts/*.ttf`, built into the program; licence `assets/fonts/OFL-Outfit.txt` (copied into the package) | SIL Open Font License 1.1, The Outfit Project Authors | github.com/Outfitio/Outfit-Fonts at 9027738 |
| Model 3 board, Real3D formats, tile generator, SCSP, 53C810 subset, JTAG IDs | `src/board/`, `src/video/`, `src/sound/scsp.*` (our code, written after MAME's behaviour; credited in the files) | our code (MIT); MAME's sources used as the reference are BSD-3-Clause (R. Belmont, Ville Linde; ElSemi, R. Belmont, kingshriek for the SCSP) | MAME 0.289 |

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
