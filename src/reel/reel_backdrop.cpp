// The title picture's water (reel_backdrop.h). Our code (MIT).
#include "reel_backdrop.h"
#include "core/video/scene.h"
#include <algorithm>
#include <cmath>
#include <unordered_map>

namespace reel {

namespace {
// the game's caustic texture: sheet 0, x 1536 y 256, 128x128, ARGB1555
// (tex0 0x9230: the tutorial's lake floor, the intro's surface from below)
constexpr int TEX_X = 1536, TEX_Y = 256, TEX = 128, SHEET_W = 2048;
} // namespace

ui::TitleWater title_water() {
    ui::TitleWater t;
    auto set = [](float* c, float r, float g, float b) { c[0] = r; c[1] = g; c[2] = b; };
    set(t.top, 120, 200, 255);
    set(t.deep, 6, 40, 95);
    set(t.shaft, 70, 95, 90);
    set(t.line, 120, 170, 180);
    t.horizon = 0.45f; t.tiles = 2.2f; t.squash = 0.8f;
    t.motion = 1.0f;
    // the fish (and its lure), the reeds, the rocks (title_layer)
    t.ripple[0] = 1.9f; t.ripple[1] = 2.0f; t.ripple[2] = 1.3f;
    t.sway[1] = 11.0f;
    return t;
}

int title_layer(const m3::SceneVertex& v) {
    const float depth = std::fabs(v.pos[2]);
    if (depth < 400) return 0;                                  // the bass and the lure, ~190-210 away
    if (!(v.flags & 1) && depth > 1390 && depth < 1410) return -1;   // the blue backdrop, flat at 1400
    return (v.tex0 & 0xffffu) == 0x9220u ? 1 : 2;
}

bool title_split(std::vector<uint32_t>& rgba, int w, int h, const std::vector<uint16_t>& sheet0,
                 const std::vector<uint16_t>&, ui::TitleLight& light) {
    if (w < 16 || h < 16 || rgba.size() != size_t(w) * h || sheet0.size() < size_t(SHEET_W) * (TEX_Y + TEX)) return false;
    // the backdrop: the picture's commonest colour, a blue one over at least
    // 15% of it (the tutorial's: one flat colour, ~39% of the picture)
    std::unordered_map<uint32_t, uint32_t> count;
    for (size_t i = 0; i < rgba.size(); i += 3) count[rgba[i] & 0xffffffu]++;
    uint32_t bg = 0, most = 0;
    for (auto& [c, n] : count)
        if (n > most) { most = n; bg = c; }
    const float br = float(bg & 255), bgc = float((bg >> 8) & 255), bb = float((bg >> 16) & 255);
    if (most * 3 < rgba.size() * 15 / 100 || !(bb > br + 60 && bb > bgc + 40)) return false;
    // the texture (5-bit channels to 0..255)
    std::vector<uint32_t> tex(size_t(TEX) * TEX);
    uint32_t lit_texels = 0;
    for (int y = 0; y < TEX; y++)
        for (int x = 0; x < TEX; x++) {
            const uint32_t t = sheet0[size_t(TEX_Y + y) * SHEET_W + TEX_X + x];
            auto ch = [&](int shift) { return (((t >> shift) & 31) * 255 + 15) / 31; };
            tex[size_t(y) * TEX + x] = 0xff000000u | ch(10) | ch(5) << 8 | ch(0) << 16;
            if (t & 0x7fff) lit_texels++;
        }
    if (lit_texels < TEX * TEX / 2) return false;
    light.px = std::move(tex); light.size = TEX;
    for (uint32_t& p : rgba) {
        const float r = float(p & 255), g = float((p >> 8) & 255), b = float((p >> 16) & 255);
        // how much of the backdrop's blue is in this pixel: all of it, or a
        // share at the edges and in what the game fogs towards it (the far
        // weeds and rocks). Blue over 0.4 red + 0.6 green, which is 0 for
        // greys and for the weeds' own green, as a share of the backdrop's
        // own; the fish's white and dark blue (under 0.15) kept
        const float key = std::clamp((b - 0.4f * r - 0.6f * g) / (bb - 0.4f * br - 0.6f * bgc), 0.0f, 1.0f);
        const float in = std::clamp((key - 0.12f) / 0.2f, 0.0f, 1.0f);
        const float m = key * in * in * (3 - 2 * in);
        // that share taken out of the colour, and kept in the alpha
        auto ch = [&](float old, float blue) { return uint32_t(std::clamp(old - blue * m, 0.0f, 255.0f) + 0.5f); };
        p = ch(r, br) | ch(g, bgc) << 8 | ch(b, bb) << 16 | uint32_t(m * 255.0f + 0.5f) << 24;
    }
    return true;
}

} // namespace reel
