// Get Bass's arcade look (reel_look.h). The logo cut as the old program's
// ui::extract_logo (src/ui/logo.cpp). Our code (MIT).
#include "reel_look.h"
#include "reel_backdrop.h"
#include "reel_font.h"
#include "bass_eeprom.h"
#include "core/ui/arcade_look.h"
#include "core/video/tilegen.h"
#include <algorithm>
#include <deque>

namespace reel {

namespace {
struct BassBoard : m3::BoardHooks {
    bool settings_written(const m3::Eeprom93C46& e) override { return ee_valid(e); }
};
} // namespace

std::shared_ptr<m3::BoardHooks> board_hooks() { return std::make_shared<BassBoard>(); }

void register_looks() {
    // the title screen shows the whole logo at frame 4680 from power on
    // (the attract's own clock; TECHNICAL 13)
    ui::ArcadeLook bass;
    bass.logo_frame = 4680;
    bass.tile_logo = make_logo;
    // the title picture: the tutorial's bite scene (the bass with the lure in
    // its mouth, full-screen 3D), as the game draws it (its body on the left,
    // its head on the right: the user's choice, 2026-12-21, over the mirrored
    // one), moving water in place of its plain blue backdrop (reel_backdrop.h; ROADMAP 2 step 3)
    bass.title_frame = 10816;
    bass.title_mirror = false;
    bass.title_split = title_split;
    bass.title_water = title_water();
    bass.title_layers = TITLE_LAYERS;
    bass.title_layer = title_layer;
    // the menus' font: the BIG BASS RANKING's letters (reel_font.h; ROADMAP 2 step 2)
    font_look(bass);
    // the menus' colours, the BIG BASS RANKING's (user's choice C, 2026-12-21;
    // TECHNICAL 13): its title bar's blue-purple-red under a page's name,
    // gold lines (its backdrop), a purple bar; every label at one size
    bass.menu_band = {0x0000FF, 0x2100DE, 0x4200BD, 0x73008C, 0x73084A, 0xC60039, 0xE70018, 0xFF0000};
    bass.menu_edge = 0xEFA510;
    bass.menu_bar_l = 0x4200BD;
    bass.menu_bar_r = 0x73008C;
    bass.menu_labels_small = true;
    ui::set_arcade_look("getbassur", bass);
    // no game made yet (the first start's ROMs screen): the colours alone
    ui::ArcadeLook first;
    first.menu_band = bass.menu_band;
    first.menu_edge = bass.menu_edge;
    first.menu_bar_l = bass.menu_bar_l;
    first.menu_bar_r = bass.menu_bar_r;
    first.menu_labels_small = bass.menu_labels_small;
    ui::set_arcade_look("", first);
}

ui::LogoBoard logo_board() {
    ui::LogoBoard lb;
    lb.attach = [](m3::Model3& b) { b.hooks = board_hooks(); };
    lb.first_boot = [](m3::Model3& b, std::string& err) {
        if (ee_valid(b.eeprom)) return true;
        err = "its settings were not written";
        return false;
    };
    return lb;
}

bool make_logo(const m3::Model3& b, std::vector<uint32_t>& rgba, int& w, int& h) {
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
    const int bx0 = std::max(0, x0 - M), by0 = std::max(0, y0 - M), bx1 = std::min(W - 1, x1 + M), by1 = std::min(H - 1, y1 + M);
    std::vector<uint8_t> in(size_t(W) * H, 0);   // 1 the logo, 2 the white shape
    std::deque<std::pair<int, int>> q;
    for (int y = by0; y <= by1; y++)
        for (int x = bx0; x <= bx1; x++)
            if (l1[size_t(y) * W + x] >> 24) { in[size_t(y) * W + x] = 1; q.push_back({x, y}); }
    while (!q.empty()) {
        auto [x, y] = q.front();
        q.pop_front();
        const int d[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
        for (auto& o : d) {
            const int nx = x + o[0], ny = y + o[1];
            if (nx < bx0 || nx > bx1 || ny < by0 || ny > by1 || in[size_t(ny) * W + nx] || !white(nx, ny)) continue;
            in[size_t(ny) * W + nx] = 2;
            q.push_back({nx, ny});
        }
    }
    int cx0 = W, cy0 = H, cx1 = -1, cy1 = -1;
    for (int y = by0; y <= by1; y++)
        for (int x = bx0; x <= bx1; x++)
            if (in[size_t(y) * W + x]) { cx0 = std::min(cx0, x); cx1 = std::max(cx1, x); cy0 = std::min(cy0, y); cy1 = std::max(cy1, y); }
    w = cx1 - cx0 + 1;
    h = cy1 - cy0 + 1;
    rgba.assign(size_t(w) * h, 0x00ffffffu);
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            const size_t i = size_t(y + cy0) * W + (x + cx0);
            if (in[i] == 1) rgba[size_t(y) * w + x] = l1[i] | 0xff000000u;
            else if (in[i] == 2) rgba[size_t(y) * w + x] = 0xffffffffu;
        }
    return true;
}

} // namespace reel
