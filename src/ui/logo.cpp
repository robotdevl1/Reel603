// The game's logo (see logo.h). Our code; PNGs are read with stb_image
// (public domain / MIT, Sean Barrett).
#include "logo.h"
#include "../board/model3.h"
#include "../video/tilegen.h"
#include <algorithm>
#include <deque>

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_NO_STDIO_FALLBACK
#include "stb_image.h"

namespace ui {

bool extract_logo(const m3::Model3& b, std::vector<uint32_t>& rgba, int& w, int& h) {
    const int W = m3::TileGen::W, H = m3::TileGen::H;
    std::vector<uint32_t> l1(size_t(W) * H, 0), l2(size_t(W) * H, 0);
    m3::TileGen::draw_one(b, 1, l1.data(), W, 0);
    m3::TileGen::draw_one(b, 2, l2.data(), W, 0);
    int x0 = W, y0 = H, x1 = -1, y1 = -1, n = 0;
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++)
            if (l1[size_t(y) * W + x] >> 24) { x0 = std::min(x0, x); x1 = std::max(x1, x); y0 = std::min(y0, y); y1 = std::max(y1, y); n++; }
    // the logo alone covers ~240x140 pixels of the 496x384 screen
    if (n < 5000 || x1 - x0 < 150 || y1 - y0 < 80 || x1 - x0 > 420 || y1 - y0 > 300) return false;
    // the white shape behind it: white pixels of layer 2 joined to the logo,
    // no further than a few pixels outside its box
    auto white = [&](int x, int y) { uint32_t p = l2[size_t(y) * W + x]; return (p >> 24) && (p & 0xf8f8f8) == 0xf8f8f8; };
    const int M = 12;
    int bx0 = std::max(0, x0 - M), by0 = std::max(0, y0 - M), bx1 = std::min(W - 1, x1 + M), by1 = std::min(H - 1, y1 + M);
    std::vector<uint8_t> in(size_t(W) * H, 0);
    std::deque<std::pair<int, int>> q;
    for (int y = by0; y <= by1; y++)
        for (int x = bx0; x <= bx1; x++)
            if (l1[size_t(y) * W + x] >> 24) { in[size_t(y) * W + x] = 1; q.push_back({x, y}); }
    while (!q.empty()) {
        auto [x, y] = q.front();
        q.pop_front();
        const int d[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
        for (auto& o : d) {
            int nx = x + o[0], ny = y + o[1];
            if (nx < bx0 || nx > bx1 || ny < by0 || ny > by1 || in[size_t(ny) * W + nx] || !white(nx, ny)) continue;
            in[size_t(ny) * W + nx] = 2;
            q.push_back({nx, ny});
        }
    }
    int cx0 = W, cy0 = H, cx1 = -1, cy1 = -1;
    for (int y = by0; y <= by1; y++)
        for (int x = bx0; x <= bx1; x++)
            if (in[size_t(y) * W + x]) { cx0 = std::min(cx0, x); cx1 = std::max(cx1, x); cy0 = std::min(cy0, y); cy1 = std::max(cy1, y); }
    w = cx1 - cx0 + 1; h = cy1 - cy0 + 1;
    rgba.assign(size_t(w) * h, 0x00ffffffu);
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            size_t i = size_t(y + cy0) * W + (x + cx0);
            if (in[i] == 1) rgba[size_t(y) * w + x] = l1[i] | 0xff000000u;
            else if (in[i] == 2) rgba[size_t(y) * w + x] = 0xffffffffu;
        }
    return true;
}

bool load_png(const std::string& path, std::vector<uint32_t>& rgba, int& w, int& h) {
    int n = 0;
    unsigned char* px = stbi_load(path.c_str(), &w, &h, &n, 4);
    if (!px) return false;
    rgba.resize(size_t(w) * h);
    for (size_t i = 0; i < rgba.size(); i++)
        rgba[i] = uint32_t(px[i * 4]) | uint32_t(px[i * 4 + 1]) << 8 | uint32_t(px[i * 4 + 2]) << 16 | uint32_t(px[i * 4 + 3]) << 24;
    stbi_image_free(px);
    return true;
}

} // namespace ui
