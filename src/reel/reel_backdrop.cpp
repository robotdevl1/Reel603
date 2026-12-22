// The title picture's backdrop (reel_backdrop.h). Our code (MIT).
#include "reel_backdrop.h"
#include <algorithm>
#include <cmath>
#include <random>
#include <unordered_map>

namespace reel {

namespace {
// the game's caustic texture: sheet 0, x 1536 y 256, 128x128, ARGB1555
// (tex0 0x9230: the tutorial's lake floor, the intro's surface from below)
constexpr int TEX_X = 1536, TEX_Y = 256, TEX = 128, SHEET_W = 2048;

struct Rgb { float r, g, b; };
inline Rgb lerp(Rgb a, Rgb b, float t) { return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t}; }
} // namespace

void title_backdrop(std::vector<uint32_t>& rgba, int w, int h, const std::vector<uint16_t>& sheet0,
                    const std::vector<uint16_t>&) {
    if (w < 16 || h < 16 || rgba.size() != size_t(w) * h || sheet0.size() < size_t(SHEET_W) * (TEX_Y + TEX)) return;
    // the backdrop: the picture's commonest colour, a blue one over at least
    // 15% of it (the tutorial's: one flat colour, ~39% of the picture)
    std::unordered_map<uint32_t, uint32_t> count;
    for (size_t i = 0; i < rgba.size(); i += 3) count[rgba[i] & 0xffffffu]++;
    uint32_t bg = 0, most = 0;
    for (auto& [c, n] : count)
        if (n > most) { most = n; bg = c; }
    const float br = float(bg & 255), bgc = float((bg >> 8) & 255), bb = float((bg >> 16) & 255);
    if (most * 3 < rgba.size() * 15 / 100 || !(bb > br + 60 && bb > bgc + 40)) return;
    // the texture, decoded (5-bit channels to 0..255)
    std::vector<Rgb> tex(size_t(TEX) * TEX);
    uint32_t lit_texels = 0;
    for (int y = 0; y < TEX; y++)
        for (int x = 0; x < TEX; x++) {
            const uint16_t t = sheet0[size_t(TEX_Y + y) * SHEET_W + TEX_X + x];
            tex[size_t(y) * TEX + x] = {float((t >> 10) & 31) * 255 / 31, float((t >> 5) & 31) * 255 / 31, float(t & 31) * 255 / 31};
            if (t & 0x7fff) lit_texels++;
        }
    if (lit_texels < TEX * TEX / 2) return;
    auto sample = [&](float u, float v) {
        const float fu = std::floor(u), fv = std::floor(v);
        const float au = u - fu, av = v - fv;
        const int u0 = ((int(fu) % TEX) + TEX) % TEX, v0 = ((int(fv) % TEX) + TEX) % TEX;
        const int u1 = (u0 + 1) % TEX, v1 = (v0 + 1) % TEX;
        const Rgb a = lerp(tex[size_t(v0) * TEX + u0], tex[size_t(v0) * TEX + u1], au);
        const Rgb b = lerp(tex[size_t(v1) * TEX + u0], tex[size_t(v1) * TEX + u1], au);
        return lerp(a, b, av);
    };
    // light shafts from the upper left, on a coarse grid (sampled between its
    // points: soft)
    const int G = std::max(4, h / 68), gw = w / G + 2, gh = h / G + 2;
    std::vector<float> shafts(size_t(gw) * gh);
    for (int gy = 0; gy < gh; gy++)
        for (int gx = 0; gx < gw; gx++) {
            const float a = std::atan2(float(gx * G) - 0.35f * w, float(gy * G) + 0.6f * h);
            const float s1 = std::sin(a * 9) * 0.5f + 0.5f, s2 = std::sin(a * 17 + 2.1f) * 0.5f + 0.5f;
            shafts[size_t(gy) * gw + gx] = 0.6f * std::pow(s1, 4.0f) + 0.4f * std::pow(s2, 6.0f);
        }
    auto shaft = [&](int x, int y) {
        const float fx = float(x) / G, fy = float(y) / G;
        const int x0 = std::min(int(fx), gw - 2), y0 = std::min(int(fy), gh - 2);
        const float ax = fx - x0, ay = fy - y0;
        const float a = shafts[size_t(y0) * gw + x0] * (1 - ax) + shafts[size_t(y0) * gw + x0 + 1] * ax;
        const float b = shafts[size_t(y0 + 1) * gw + x0] * (1 - ax) + shafts[size_t(y0 + 1) * gw + x0 + 1] * ax;
        return a * (1 - ay) + b * ay;
    };
    // motes: soft specks, the same at every size (a fixed seed)
    std::vector<float> motes(size_t(w) * h, 0.0f);
    std::mt19937 rng(3);
    std::uniform_real_distribution<float> U(0.0f, 1.0f);
    const float px = float(h) / 1080.0f;
    const int n_motes = int(260.0f * float(w) * h / (1920.0f * 1080.0f));
    for (int i = 0; i < n_motes; i++) {
        const float cy = U(rng) * h, cx = U(rng) * w, rad = (1.0f + 2.5f * U(rng)) * px, val = 0.3f + 0.7f * U(rng);
        if (val < 0.5f) continue;
        const int r = int(std::ceil(rad + 1));
        for (int y = std::max(0, int(cy) - r); y <= std::min(h - 1, int(cy) + r); y++)
            for (int x = std::max(0, int(cx) - r); x <= std::min(w - 1, int(cx) + r); x++) {
                const float d = std::hypot(x - cx, y - cy);
                const float k = std::clamp(1.0f - (d - rad * 0.5f) / (rad * 0.8f + 0.5f), 0.0f, 1.0f);
                float& m = motes[size_t(y) * w + x];
                m = std::max(m, val * k);
            }
    }
    const Rgb top{120, 200, 255}, deep{6, 40, 95}, shaft_col{70, 95, 90}, line_col{120, 170, 180};
    constexpr float HORIZON = 0.45f, TILES = 2.2f, SQUASH = 0.8f;
    for (int y = 0; y < h; y++) {
        const float fy = float(y) / float(h - 1);
        const float g = std::pow(1.0f - fy, 1.6f);
        const Rgb grad = lerp(deep, top, g);
        const float shaft_k = std::pow(1.0f - fy, 1.8f);
        // the surface overhead: rows above the horizon, in perspective
        const float t = std::min(float(y) / (h * HORIZON), 0.999f);
        const float fade = y < h * HORIZON ? std::pow(1.0f - t, 1.4f) : 0.0f;
        const float depth = 1.0f / (1.0f - 0.8f * t);
        for (int x = 0; x < w; x++) {
            uint32_t& p = rgba[size_t(y) * w + x];
            const float r = float(p & 255), gr = float((p >> 8) & 255), b = float((p >> 16) & 255);
            // how much of the backdrop's blue is in this pixel: all of it, or
            // a share at the edges and in what the game fogs towards it (the
            // far weeds and rocks). Blue over 0.4 red + 0.6 green, which is
            // 0 for greys and for the weeds' own green, as a share of the
            // backdrop's own; the fish's white and dark blue (under 0.15) kept
            const float key = std::clamp((b - 0.4f * r - 0.6f * gr) / (bb - 0.4f * br - 0.6f * bgc), 0.0f, 1.0f);
            const float in = std::clamp((key - 0.12f) / 0.2f, 0.0f, 1.0f);
            const float m = key * in * in * (3 - 2 * in);
            if (m <= 0.0f) continue;
            const float open = m * m * m;   // the light's pattern and the motes: open water, little on what is only fogged
            const float s = shaft(x, y) * shaft_k;
            Rgb c{grad.r + s * shaft_col.r, grad.g + s * shaft_col.g, grad.b + s * shaft_col.b};
            if (const float k = 0.55f * fade * open; k > 0.0f) {
                const float u = (float(x) - w * 0.5f) / w * TILES * depth * TEX, v = depth * TILES * SQUASH * TEX;
                const Rgb tc = sample(u, v);
                const float lit = std::clamp(((tc.r + tc.g + tc.b) / (3 * 255.0f) - 0.55f) * 2.2f, 0.0f, 1.0f);
                const float l = lit * fade * open;
                c = {c.r * (1 - k) + tc.r * k + l * line_col.r, c.g * (1 - k) + tc.g * k + l * line_col.g,
                     c.b * (1 - k) + tc.b * k + l * line_col.b};
            }
            const float mo = motes[size_t(y) * w + x] * 60.0f * open;
            c = {c.r + mo, c.g + mo, c.b + mo};
            // the blue's share taken out, the same share of the new backdrop put in
            auto ch = [&](float old, float blue, float v) { return uint32_t(std::clamp(old + (v - blue) * m, 0.0f, 255.0f) + 0.5f); };
            p = 0xff000000u | ch(r, br, c.r) | ch(gr, bgc, c.g) << 8 | ch(b, bb, c.b) << 16;
        }
    }
}

} // namespace reel
