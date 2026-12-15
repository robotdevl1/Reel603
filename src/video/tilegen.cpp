// Tile generator drawing (see tilegen.h).
//
// Every tile generator memory is read as little-endian 32-bit words at its
// natural address (the game writes them byte-reversed):
//   palette entry n: le32(palette + 4n): bits 0-4 R, 5-9 G, 10-14 B, 15 transparent
//   tilemap: layer L at tile_ram + 0x2000 L; tiles i and i+1 (i even) share
//     the word at 2i: high half = tile i, low half = tile i+1
//   tile value t: pattern ((t << 1) & 0x7ffe) | (t >> 15); colour (t >> 4) & 0x7ff
//     (4-bit, 16-colour banks) or (t >> 8) & 0x7f (8-bit, 256-colour banks)
//   4-bit pattern: 32 bytes, row y = le32 at +4y, pixel x = bits 28-4x..31-4x
//   8-bit pattern (number = pattern >> 1): 64 bytes, row y at +8y, pixels
//     0-3 = bytes of le32(+0) from the top, 4-7 the same of le32(+4)
//   scroll register (le32 at 0x60 + 4L): bit 31 enable, 16-24 Y, 0-8 X, bit 15 line
//     scroll on: then line y's X scroll is le16 at char_ram + 0xF6000 + 2 (0x200 L + y)
//     instead of the register's (plain pixels, wrapping at 512; TECHNICAL.md 4)
//   row stencil: le32 at char_ram + 0xF7000 + 4 y: layers 0/1 use the high
//     half, 2/3 the low half; layer 1 and 3 take the inverse; one bit per 32 pixels,
//     bit 15 = the leftmost column (MAME: bit 0; TECHNICAL.md 4)
#include "tilegen.h"
#include "../board/model3.h"
#include <cstring>
#include <cstdlib>
#include <cstdio>
#include <set>

namespace m3 {

namespace {
inline uint32_t le32(const uint8_t* p) { return uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24; }
inline uint16_t le16(const uint8_t* p) { return uint16_t(p[0] | p[1] << 8); }

void draw_layer(const Model3& b, int layer, uint32_t* rgba, int width, int debug = 0) {
    // scroll words: layer 0 = le32 of bytes 0x60-0x63, 1 = 0x64, 2 = 0x68, 3 = 0x6C
    uint64_t reg = b.layer_scroll[layer >> 1];
    uint32_t be = (layer & 1) ? uint32_t(reg) : uint32_t(reg >> 32);
    uint32_t data = __builtin_bswap32(be);
    if (!(data & 0x80000000u) && !(debug & 1)) return;
    int sx = data & 0x1ff, sy = (data >> 16) & 0x1ff;
    bool bit4 = (b.layer_priority & (0x10 << layer)) != 0;
    const uint8_t* tiles = b.tile_ram.data() + layer * 0x2000;
    const uint8_t* chars = b.char_ram.data();
    const uint8_t* pal = b.palette_ram.data();

    static const bool mask_mame = getenv("BASS_MASK_MAME") != nullptr;   // MAME's bit order, for comparison
    static const bool print_mask = getenv("BASS_PRINT_MASK") != nullptr;
    for (int y = 0; y < TileGen::H; y++) {
        int ty = (sy + y) & 0x1ff;
        // bit 15 of the scroll register: this line's X scroll comes from the line table
        // (in place of the register's; the table keeps stale values once it is off)
        int lsx = (data & 0x8000) ? le16(chars + 0xf6000 + 2 * (layer * 0x200 + y)) : sx;
        uint32_t m = le32(chars + 0xf7000 + 4 * (y & 0x1ff));
        if (print_mask && layer == 0 && m != 0xffffffffu && m != 0 && m != 0xffff0000u && m != 0x0000ffffu) {
            static std::set<uint32_t> seen;   // BASS_PRINT_MASK: each mask word that is not all one layer, once
            if (seen.insert(m).second) fprintf(stderr, "mask %08x (line %d)\n", m, y);
        }
        uint16_t rowmask = uint16_t((layer & 2) ? m : (m >> 16));
        if (layer & 1) rowmask ^= 0xffff;
        uint32_t* dst = rgba + y * width;
        const int xoff = (width - TileGen::W) / 2;
        for (int dx = 0; dx < width; dx++) {
            int x = dx - xoff;
            int srcx = (lsx + x) & 0x1ff;
            if (!(rowmask & (1 << (mask_mame ? (srcx >> 5) : 15 - (srcx >> 5)))) && !(debug & 2)) continue;
            int tile_index = (ty >> 3) * 64 + (srcx >> 3);
            uint32_t w = le32(tiles + (tile_index & ~1) * 2);
            uint16_t t = (tile_index & 1) ? uint16_t(w) : uint16_t(w >> 16);
            int pattern = ((t << 1) & 0x7ffe) | (t >> 15);
            int px = srcx & 7, py = ty & 7;
            uint32_t pen;
            if (bit4) {
                uint32_t row = le32(chars + ((pattern * 32 + py * 4) & 0xfffff));
                pen = ((t >> 4) & 0x7ff) * 16 + ((row >> (28 - 4 * px)) & 15);
            } else {
                uint32_t row = le32(chars + (((pattern >> 1) * 64 + py * 8 + (px & 4)) & 0xfffff));
                pen = ((t >> 8) & 0x7f) * 256 + ((row >> (24 - 8 * (px & 3))) & 0xff);
            }
            uint32_t c = le32(pal + (pen * 4 & 0x1ffff));
            if ((c & 0x8000) && !(debug & 4)) continue; // transparent
            uint32_t r = c & 31, g = (c >> 5) & 31, bl = (c >> 10) & 31;
            r = (r << 3) | (r >> 2); g = (g << 3) | (g >> 2); bl = (bl << 3) | (bl >> 2);
            dst[dx] = 0xff000000u | (bl << 16) | (g << 8) | r;
        }
    }
}
}

void TileGen::draw(const Model3& b, bool above, uint32_t* rgba, int width) {
    // drawing order (MAME): below the 3D 3, 2, 1, 0; above the 3D 3, 2, 0, 1
    static const int below_order[4] = {3, 2, 1, 0};
    static const int above_order[4] = {3, 2, 0, 1};
    const int* order = above ? above_order : below_order;
    for (int i = 0; i < 4; i++) {
        int layer = order[i];
        bool layer_above = (b.layer_priority & (1 << layer)) != 0;
        if (layer_above == above) draw_layer(b, layer, rgba, width);
    }
}

void TileGen::draw_one(const Model3& b, int layer, uint32_t* rgba, int width, int debug) {
    draw_layer(b, layer, rgba, width, debug);
}

void TileGen::draw_all(const Model3& b, std::vector<uint32_t>& rgba) {
    rgba.assign(W * H, 0xff000000u);
    draw(b, false, rgba.data());
    draw(b, true, rgba.data());
}

} // namespace m3
