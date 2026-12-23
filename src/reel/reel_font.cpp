// Get Bass's menu font from the BIG BASS RANKING (reel_font.h). Our code (MIT).
#include "reel_font.h"
#include "core/board/model3.h"
#include "core/tools/image.h"
#include "core/ui/game_font.h"
#include "core/video/tilegen.h"
#include <algorithm>
#include <cstdio>
#include <cmath>
#include <cstdlib>
#include <string>

namespace reel {

namespace {
// the ranking in backup SRAM (offsets as backup.bin; TECHNICAL 13): 50
// entries of 0x18 bytes from 0x90, each 16-bit value low byte first; +8 the
// first initial (high byte) and the second (low), +12 the third (high byte)
constexpr int RANK_AT = 0x90, RANK_ENTRY = 0x18, RANK_ENTRIES = 50;
// the game's character codes: 0-25 A-Z, 26 '&', 27 '#', 28 '!', 29 '.', 30
// space, 31-40 the digits; 41 in all, set as 14 triples (the last two spaces)
constexpr int CODES = 41, TRIPLES = 14, SPACE = 30;
// the game's nine lures (the ranking's +4 high byte; TECHNICAL 13)
constexpr int LURES = 9;
constexpr uint64_t POKE_FRAME = 7000;   // the logo run's frame: before the ranking first scrolls in (~7400)

char code_char(int c) {
    if (c < 26) return char('A' + c);
    if (c >= 31) return char('0' + c - 31);
    return "&#!. "[c - 26];
}

void poke16(m3::Model3& b, int at, uint16_t v) {
    b.backup[size_t(at)] = uint8_t(v);
    b.backup[size_t(at) + 1] = uint8_t(v >> 8);
}

// every entry i its own triple (i mod 14), so all 41 characters pass on screen
void font_step(m3::Model3& b, uint64_t f) {
    if (f != POKE_FRAME) return;
    for (int i = 0; i < RANK_ENTRIES; i++) {
        const int t = i % TRIPLES, a = t * 3;
        auto code = [](int c) { return c < CODES ? c : SPACE; };
        const int e = RANK_AT + i * RANK_ENTRY;
        poke16(b, e + 8, uint16_t(code(a) << 8 | code(a + 1)));
        poke16(b, e + 12, uint16_t(code(a + 2) << 8));
        // +4: the lure (high byte, 0-8) and the area (low): each entry the
        // lure i mod 9, so all nine pass in the font's rows (the title's strip)
        b.backup[size_t(e + 5)] = uint8_t(i % LURES);
    }
}

// debug (REEL_FONT_DUMP=DIR): tile layer 1 written every 4 frames of the
// ranking's scroll, to find where each row passes
bool font_dump(const m3::Model3& b, uint64_t f) {
    static const char* dir = getenv("REEL_FONT_DUMP");
    if (!dir || f < 7300 || f > 8000 || f % 4) return false;
    const int W = m3::TileGen::W, H = m3::TileGen::H;
    std::vector<uint32_t> l1(size_t(W) * H, 0);
    m3::TileGen::draw_one(b, 1, l1.data(), W, 0);
    char p[512];
    snprintf(p, sizeof p, "%s/l1_%05llu.png", dir, (unsigned long long)f);
    write_png(p, l1.data(), W, H, true);
    return true;
}

// each triple's row enters the list's top (its cell's top at y 132 of the
// 496x384 screen) 8 frames after the one before, from 7372, in falling
// order: triple 7 first, then 6 ... 0, 13 ... 8 (found with REEL_FONT_DUMP;
// TECHNICAL 13 "The ranking's letters cut"); its letters in three cells of
// 32x32 at x 392, 424, 456 of tile layer 1, alone there
constexpr uint64_t FIRST_ROW = 7372, ROW_EVERY = 8;
constexpr int ROW_TOP = 132, CELL = 32, SLOT_X = 392;
constexpr int GAP = 2;   // between letters: an advance is the letter's ink and this
constexpr int SPACE_ADV = 12;

int triple_at(uint64_t f) {
    if (f < FIRST_ROW || (f - FIRST_ROW) % ROW_EVERY) return -1;
    const uint64_t n = (f - FIRST_ROW) / ROW_EVERY;
    return n < uint64_t(TRIPLES) ? int((7 - int(n) + TRIPLES) % TRIPLES) : -1;
}

// a glyph's cell (sheet cell of code `to`) from the layer's 32x32 at (x, y):
// its ink moved to the cell's left edge, the advance its width and GAP
bool put_glyph(const std::vector<uint32_t>& l1, int x, int y, ui::GameFont& font, uint8_t to) {
    const int W = m3::TileGen::W;
    int x0 = CELL, x1 = -1;
    for (int yy = 0; yy < CELL; yy++)
        for (int xx = 0; xx < CELL; xx++)
            if (l1[size_t(y + yy) * W + size_t(x + xx)] >> 24) { x0 = std::min(x0, xx); x1 = std::max(x1, xx); }
    if (x1 < 0) return false;
    const int gi = to - 0x20, gx = (gi % ui::GAME_FONT_COLS) * CELL, gy = (gi / ui::GAME_FONT_COLS) * CELL;
    for (int yy = 0; yy < CELL; yy++)
        for (int xx = x0; xx <= x1; xx++)
            font.rgba[size_t(gy + yy) * size_t(font.sheet_w()) + size_t(gx + xx - x0)] = l1[size_t(y + yy) * W + size_t(x + xx)];
    font.adv[size_t(gi)] = uint8_t(x1 - x0 + 1 + GAP);
    return true;
}

// ---- our own glyphs in the ranking's style (ROADMAP 2 step 2c) ----
// The game's letters, measured on the cut sheet (TECHNICAL 13 "Our glyphs in
// the ranking's style"): a body 8 pixels thick, rows 3-28 for a capital,
// coloured by its row (red at the top to pale yellow at the bottom, two
// columns dithered where the shades change), its bottom row and every other
// pixel of its left edge a grey shade; round it a black outline 2 pixels
// wide (all within a distance of sqrt 5), its lowest row under the body
// dithered dark brown and, outside it, a ring of brown and grey pixels: the
// game's smoothing onto the ranking's backdrop, which shows as light specks on
// the menus' dark ones. So the edge is made again (clean_edge), and ours have
// none. The colours are read from the cut 'I', not kept here.
using Mask = std::vector<uint8_t>;   // CELL x CELL, 1: body

struct Style {
    uint32_t ramp[2][CELL] = {};      // the body's colour by row, for even and odd columns ('I' x 4, 5)
    uint32_t shade = 0;
    int top = 3, bottom = 28;         // the capitals' body rows
};

uint32_t at(const ui::GameFont& f, uint8_t code, int x, int y) {
    const int i = code - 0x20;
    return f.rgba[size_t((i / ui::GAME_FONT_COLS) * CELL + y) * size_t(f.sheet_w()) + size_t((i % ui::GAME_FONT_COLS) * CELL + x)];
}

Style style_from(const ui::GameFont& f) {
    Style s;
    for (int y = 0; y < CELL; y++) {
        const int yy = std::clamp(y, s.top, s.bottom - 1);
        s.ramp[0][y] = at(f, 'I', 4, yy);
        s.ramp[1][y] = at(f, 'I', 5, yy);
    }
    s.shade = at(f, 'I', 5, s.bottom);
    return s;
}

// a body drawn from a shape: inside(x, y) at 4 x 4 points in each pixel, more than half in
template <class F> Mask body(F inside) {
    Mask m(size_t(CELL) * CELL, 0);
    for (int y = 0; y < CELL; y++)
        for (int x = 0; x < CELL; x++) {
            int n = 0;
            for (int j = 0; j < 4; j++)
                for (int i = 0; i < 4; i++) n += inside(x + (i + 0.5f) / 4, y + (j + 0.5f) / 4);
            m[size_t(y) * CELL + x] = n > 8;
        }
    return m;
}

// shapes, in the cell's pixels (x right, y down; a pixel's middle at +0.5)
bool rect(float x, float y, float x0, float y0, float x1, float y1) { return x >= x0 && x < x1 && y >= y0 && y < y1; }
bool disc(float x, float y, float cx, float cy, float rx, float ry) {
    const float dx = (x - cx) / rx, dy = (y - cy) / ry;
    return dx * dx + dy * dy <= 1;
}
// inside the triangle or quad (corners in order)
bool poly(float x, float y, std::initializer_list<std::pair<float, float>> p) {
    const auto* v = p.begin();
    const size_t n = p.size();
    bool pos = false, neg = false;
    for (size_t i = 0; i < n; i++) {
        const auto [ax, ay] = v[i];
        const auto [bx, by] = v[(i + 1) % n];
        const float c = (bx - ax) * (y - ay) - (by - ay) * (x - ax);
        pos |= c > 0;
        neg |= c < 0;
    }
    return !(pos && neg);
}

// the cell drawn from a body: rows coloured as the capitals' (rows top..bottom
// of the body stretched to the capitals' when `stretch`: small capitals)
std::vector<uint32_t> paint(const Mask& m, const Style& s, bool stretch) {
    auto in = [&](int x, int y) { return x >= 0 && y >= 0 && x < CELL && y < CELL && m[size_t(y) * CELL + x]; };
    int top = CELL, bottom = -1;
    for (int y = 0; y < CELL; y++)
        for (int x = 0; x < CELL; x++)
            if (in(x, y)) { top = std::min(top, y); bottom = std::max(bottom, y); }
    std::vector<uint32_t> c(size_t(CELL) * CELL, 0);
    for (int y = 0; y < CELL; y++)
        for (int x = 0; x < CELL; x++) {
            uint32_t& p = c[size_t(y) * CELL + x];
            if (in(x, y)) {
                int ry = y;
                if (stretch && bottom > top)
                    ry = s.top + int(float(y - top) * float(s.bottom - 1 - s.top) / float(std::max(1, bottom - 1 - top)) + 0.5f);
                p = s.ramp[x & 1][std::clamp(ry, 0, CELL - 1)];
                if (y == bottom && !stretch) p = s.shade;   // the shade: the bottom row (small capitals: specks, so none)
                continue;
            }
            bool near = false;
            for (int dy = -2; dy <= 2 && !near; dy++)
                for (int dx = -2; dx <= 2; dx++)
                    if (dx * dx + dy * dy <= 5 && in(x + dx, y + dy)) { near = true; break; }
            if (near) p = 0xff000000u;   // the outline
        }
    return c;
}

// a cell put in the sheet at `code`: its ink moved to the left, the advance its width and GAP
void put_cell(const std::vector<uint32_t>& c, ui::GameFont& font, uint8_t code) {
    int x0 = CELL, x1 = -1;
    for (int y = 0; y < CELL; y++)
        for (int x = 0; x < CELL; x++)
            if (c[size_t(y) * CELL + x] >> 24) { x0 = std::min(x0, x); x1 = std::max(x1, x); }
    if (x1 < 0) return;
    const int gi = code - 0x20, gx = (gi % ui::GAME_FONT_COLS) * CELL, gy = (gi / ui::GAME_FONT_COLS) * CELL;
    for (int y = 0; y < CELL; y++)
        for (int x = 0; x < CELL; x++)
            font.rgba[size_t(gy + y) * size_t(font.sheet_w()) + size_t(gx + x)] = x + x0 <= x1 ? c[size_t(y) * CELL + x + x0] : 0;
    font.adv[size_t(gi)] = uint8_t(x1 - x0 + 1 + GAP);
}

// a cut capital's body: what the black outline closes in (not reached from the
// cell's edge without crossing it), not the outline's dark colours
Mask capital_body(const ui::GameFont& f, uint8_t code) {
    auto dark = [&](int x, int y) {
        const uint32_t p = at(f, code, x, y);
        return (p >> 24) && (p & 0xff) + (p >> 8 & 0xff) + (p >> 16 & 0xff) < 60;
    };
    std::vector<uint8_t> out(size_t(CELL) * CELL, 0);
    std::vector<std::pair<int, int>> todo;
    for (int i = 0; i < CELL; i++) todo.insert(todo.end(), {{i, 0}, {i, CELL - 1}, {0, i}, {CELL - 1, i}});
    while (!todo.empty()) {
        const auto [x, y] = todo.back();
        todo.pop_back();
        if (x < 0 || y < 0 || x >= CELL || y >= CELL || out[size_t(y) * CELL + x] || dark(x, y)) continue;
        out[size_t(y) * CELL + x] = 1;
        todo.insert(todo.end(), {{x + 1, y}, {x - 1, y}, {x, y + 1}, {x, y - 1}});
    }
    Mask m(size_t(CELL) * CELL, 0);
    for (int y = 0; y < CELL; y++)
        for (int x = 0; x < CELL; x++) {
            const uint32_t p = at(f, code, x, y);
            m[size_t(y) * CELL + x] = !out[size_t(y) * CELL + x] && (p >> 24) &&
                                      (p & 0xff) + (p >> 8 & 0xff) + (p >> 16 & 0xff) >= 250;
        }
    return m;
}

// a cut character's edge made again: all that is outside its black outline (the
// brown and grey ring) taken off, then the outline 2 pixels wide round the body,
// as paint's, in black, and the grey teeth of the left edge filled. The rest of
// the body stays the game's.
void clean_edge(ui::GameFont& font, uint8_t code) {
    auto sum = [&](int x, int y) {
        const uint32_t p = at(font, code, x, y);
        return (p >> 24) ? int((p & 0xff) + (p >> 8 & 0xff) + (p >> 16 & 0xff)) : -1;
    };
    // the outside: from every clear pixel (the holes' too) through the ring, up to the black
    std::vector<uint8_t> out(size_t(CELL) * CELL, 0);
    std::vector<std::pair<int, int>> todo;
    for (int i = 0; i < CELL; i++) todo.insert(todo.end(), {{i, 0}, {i, CELL - 1}, {0, i}, {CELL - 1, i}});
    for (int y = 0; y < CELL; y++)
        for (int x = 0; x < CELL; x++)
            if (sum(x, y) < 0) todo.push_back({x, y});
    while (!todo.empty()) {
        const auto [x, y] = todo.back();
        todo.pop_back();
        if (x < 0 || y < 0 || x >= CELL || y >= CELL || out[size_t(y) * CELL + x]) continue;
        const int v = sum(x, y);
        if (v >= 0 && (v < 60 || v > 330)) continue;   // the black, or (the outline open there) the body
        out[size_t(y) * CELL + x] = 1;
        todo.insert(todo.end(), {{x + 1, y}, {x - 1, y}, {x, y + 1}, {x, y - 1}});
    }
    auto body_at = [&](int x, int y) {
        return x >= 0 && y >= 0 && x < CELL && y < CELL && !out[size_t(y) * CELL + x] && sum(x, y) >= 250;
    };
    std::vector<uint32_t> c(size_t(CELL) * CELL, 0);
    for (int y = 0; y < CELL; y++)
        for (int x = 0; x < CELL; x++) {
            uint32_t& p = c[size_t(y) * CELL + x];
            if (!out[size_t(y) * CELL + x] && sum(x, y) >= 60) {
                // the left edge's every other pixel is a grey shade (a tooth
                // once made smaller): the body's colour of its row instead
                const bool tooth = sum(x, y) <= 330 && x > 0 && x + 1 < CELL && y > 0 && y + 1 < CELL && sum(x - 1, y) < 60 &&
                                   body_at(x + 1, y) && body_at(x, y - 1) && body_at(x, y + 1);
                p = at(font, code, tooth ? x + 1 : x, y);
                continue;
            }
            for (int dy = -2; dy <= 2 && !p; dy++)
                for (int dx = -2; dx <= 2; dx++)
                    if (dx * dx + dy * dy <= 5 && body_at(x + dx, y + dy)) { p = 0xff000000u; break; }
        }
    put_cell(c, font, code);
}

// the body's holes (what it closes in: A's, B's, O's) a pixel wider, so they
// stay open once the body is made smaller and outlined again
Mask open_holes(const Mask& m) {
    std::vector<uint8_t> out(size_t(CELL) * CELL, 0);
    std::vector<std::pair<int, int>> todo;
    for (int i = 0; i < CELL; i++) todo.insert(todo.end(), {{i, 0}, {i, CELL - 1}, {0, i}, {CELL - 1, i}});
    while (!todo.empty()) {
        const auto [x, y] = todo.back();
        todo.pop_back();
        if (x < 0 || y < 0 || x >= CELL || y >= CELL || out[size_t(y) * CELL + x] || m[size_t(y) * CELL + x]) continue;
        out[size_t(y) * CELL + x] = 1;
        todo.insert(todo.end(), {{x + 1, y}, {x - 1, y}, {x, y + 1}, {x, y - 1}});
    }
    auto hole = [&](int x, int y) {
        return x >= 0 && y >= 0 && x < CELL && y < CELL && !m[size_t(y) * CELL + x] && !out[size_t(y) * CELL + x];
    };
    Mask r = m;
    for (int y = 0; y < CELL; y++)
        for (int x = 0; x < CELL; x++)
            if (hole(x - 1, y) || hole(x + 1, y) || hole(x, y - 1) || hole(x, y + 1)) r[size_t(y) * CELL + x] = 0;
    return r;
}

// a capital's body made smaller (sx across, sy high), on the baseline at the cell's left
Mask small_body(const Mask& m, float sx, float sy, const Style& s) {
    int x0 = CELL, y0 = CELL, x1 = -1, y1 = -1;
    for (int y = 0; y < CELL; y++)
        for (int x = 0; x < CELL; x++)
            if (m[size_t(y) * CELL + x]) { x0 = std::min(x0, x); x1 = std::max(x1, x); y0 = std::min(y0, y); y1 = std::max(y1, y); }
    if (x1 < 0) return m;
    const float h = float(y1 - y0 + 1) * sy, bottom = float(s.bottom + 1);
    return body([&](float x, float y) {
        const float u = x0 + (x - 2) / sx, v = y0 + (y - (bottom - h)) / sy;
        const int iu = int(std::floor(u)), iv = int(std::floor(v));
        return iu >= x0 && iu <= x1 && iv >= y0 && iv <= y1 && m[size_t(iv) * CELL + size_t(iu)];
    });
}

constexpr float SMALL_W = 0.8f, SMALL_H = 0.75f;   // lower case: the capitals this much across and high

// the signs the ranking lacks, as bodies (the capitals' rows 3-28, a stroke 6-8 thick)
void own_glyphs(ui::GameFont& font, const Style& s) {
    auto put = [&](uint8_t code, auto inside) { put_cell(paint(body(inside), s, false), font, code); };
    const float T = 3, B = 29, MID = 16;   // the body's top, its bottom (past the last row), its middle
    auto dot = [&](float x, float y, float cy) { return rect(x, y, 2, cy - 3.5f, 9, cy + 3.5f); };
    auto comma = [&](float x, float y, float cy) {
        return dot(x, y, cy) || poly(x, y, {{5, cy + 3.5f}, {9, cy + 3.5f}, {5, cy + 9.f}, {2, cy + 9.f}});
    };
    auto question = [&](float x, float y, float cx) {
        const float cy = 10.5f;
        const bool ring = disc(x, y, cx, cy, 9, 8) && !disc(x, y, cx, cy, 3, 2.5f) && !(x < cx && y > cy);
        return ring || rect(x, y, cx - 3, cy, cx + 3, 20) || rect(x, y, cx - 3, 22, cx + 3, B);
    };
    put('[', [&](float x, float y) { return rect(x, y, 2, T, 8, B) || rect(x, y, 2, T, 13, T + 5) || rect(x, y, 2, B - 5, 13, B); });
    put(']', [&](float x, float y) { return rect(x, y, 7, T, 13, B) || rect(x, y, 2, T, 13, T + 5) || rect(x, y, 2, B - 5, 13, B); });
    put('|', [&](float x, float y) { return rect(x, y, 2, T, 8, B); });
    put('=', [&](float x, float y) { return rect(x, y, 2, 9, 18, 14) || rect(x, y, 2, 19, 18, 24); });
    put('-', [&](float x, float y) { return rect(x, y, 2, MID - 3, 13, MID + 3); });
    put('_', [&](float x, float y) { return rect(x, y, 2, B - 5, 20, B); });
    put('+', [&](float x, float y) { return rect(x, y, 2, MID - 3, 20, MID + 3) || rect(x, y, 8, MID - 9, 14, MID + 9); });
    put(':', [&](float x, float y) { return dot(x, y, 25) || dot(x, y, 12); });
    put(';', [&](float x, float y) { return comma(x, y, 18.5f) || dot(x, y, 7); });
    put(',', [&](float x, float y) { return comma(x, y, 20.5f); });
    put('\'', [&](float x, float y) { return poly(x, y, {{2, T}, {9, T}, {7, 12}, {4, 12}}); });
    put('"', [&](float x, float y) {
        return poly(x, y, {{2, T}, {9, T}, {7, 12}, {4, 12}}) || poly(x, y, {{12, T}, {19, T}, {17, 12}, {14, 12}});
    });
    put('/', [&](float x, float y) { return poly(x, y, {{2, B}, {9, B}, {19, T}, {12, T}}); });
    put('\\', [&](float x, float y) { return poly(x, y, {{2, T}, {9, T}, {19, B}, {12, B}}); });
    put('(', [&](float x, float y) { return x < 13 && disc(x, y, 13, MID, 11, 13.5f) && !disc(x, y, 13, MID, 5, 9); });
    put(')', [&](float x, float y) { return x > 4 && disc(x, y, 4, MID, 11, 13.5f) && !disc(x, y, 4, MID, 5, 9); });
    put('<', [&](float x, float y) { return poly(x, y, {{2, MID}, {16, 7}, {16, 13}, {8, MID}}) || poly(x, y, {{2, MID}, {8, MID}, {16, 19}, {16, 25}}); });
    put('>', [&](float x, float y) { return poly(x, y, {{2, 7}, {16, MID}, {10, MID}, {2, 13}}) || poly(x, y, {{10, MID}, {16, MID}, {2, 25}, {2, 19}}); });
    put('?', [&](float x, float y) { return question(x, y, 11); });
    put('%', [&](float x, float y) {
        const bool o1 = disc(x, y, 7, 9, 5, 5.5f) && !disc(x, y, 7, 9, 1.5f, 2);
        const bool o2 = disc(x, y, 21, 23, 5, 5.5f) && !disc(x, y, 21, 23, 1.5f, 2);
        return o1 || o2 || poly(x, y, {{3, B}, {9, B}, {25, T}, {19, T}});
    });
    put('~', [&](float x, float y) {
        const float c = MID + 3.5f * std::sin((x - 2) / 18.f * 6.2832f);
        return x >= 2 && x < 21 && std::fabs(y - c) < 3;
    });
    put('*', [&](float x, float y) {
        return poly(x, y, {{2, 9}, {5, 6}, {19, 20}, {16, 23}}) || poly(x, y, {{16, 6}, {19, 9}, {5, 23}, {2, 20}}) || rect(x, y, 8, 5, 13, 24);
    });
    put(ui::GAME_LEFT, [&](float x, float y) { return poly(x, y, {{2, MID}, {17, 5}, {17, 27}}); });
    put(ui::GAME_RIGHT, [&](float x, float y) { return poly(x, y, {{2, 5}, {17, MID}, {2, 27}}); });
    put(0x81, [&](float x, float y) { return poly(x, y, {{2, 15}, {11, 4}, {20, 15}}) || rect(x, y, 8, 14, 14, B); });     // up
    put(0x82, [&](float x, float y) { return poly(x, y, {{2, 17}, {20, 17}, {11, 28}}) || rect(x, y, 8, T, 14, 18); });    // down
    put(0x83, [&](float x, float y) { return dot(x, y, MID); });                                                           // middle dot
    put(ui::GAME_MISSING, [&](float x, float y) {   // a block with a '?' cut out
        return rect(x, y, 2, T, 22, B) && !(question(x, y, 12) && rect(x, y, 4, 5, 20, 27));
    });
}

// lower case as small capitals, and our own signs (after the 41 cut characters)
void finish_font(ui::GameFont& font) {
    const Style s = style_from(font);
    for (char ch = 'a'; ch <= 'z'; ch++) {
        const Mask m = small_body(open_holes(capital_body(font, uint8_t(ch - 'a' + 'A'))), SMALL_W, SMALL_H, s);
        put_cell(paint(m, s, true), font, uint8_t(ch));
    }
    own_glyphs(font, s);
    for (int c = 0; c < CODES; c++)   // the game's own last: the small capitals are read from them as cut
        if (c != SPACE) clean_edge(font, uint8_t(code_char(c)));
}

// the title's strip (ROADMAP 2 step 3, the user's choice D): the nine lure
// icons, one in each row's x 240-311 (the row's 32 lines; TECHNICAL 13 "The
// ranking's lure icons"), the rows entering at 7372 + 8n carrying the lure
// (49 - n) mod 9 (font_step); laid in a row of alternating kinds, every other
// one turned round, twice (nine is odd: the second pass turned the other way)
constexpr int LURE_X = 240, LURE_W = 72;
constexpr int STRIP_ORDER[LURES] = {4, 3, 8, 0, 7, 2, 5, 1, 6};   // crankbait, minnow, spinnerbait, ...
constexpr int STRIP_GAP = 18;   // game pixels between lures

struct Icon { std::vector<uint32_t> px; int w = 0, h = 0; };

// a lure's ink from the row at ROW_TOP (false: none there)
bool cut_lure(const std::vector<uint32_t>& l1, Icon& ic) {
    const int W = m3::TileGen::W;
    int x0 = LURE_W, y0 = CELL, x1 = -1, y1 = -1;
    for (int y = 0; y < CELL; y++)
        for (int x = 0; x < LURE_W; x++)
            if (l1[size_t(ROW_TOP + y) * W + LURE_X + x] >> 24) { x0 = std::min(x0, x); x1 = std::max(x1, x); y0 = std::min(y0, y); y1 = std::max(y1, y); }
    if (x1 < 0 || x1 - x0 < 16) return false;
    ic.w = x1 - x0 + 1;
    ic.h = y1 - y0 + 1;
    ic.px.resize(size_t(ic.w) * ic.h);
    for (int y = 0; y < ic.h; y++)
        for (int x = 0; x < ic.w; x++) {
            const uint32_t p = l1[size_t(ROW_TOP + y0 + y) * W + LURE_X + x0 + x];
            ic.px[size_t(y) * ic.w + x] = (p >> 24) ? p | 0xff000000u : 0;
        }
    return true;
}

void make_strip(const Icon (&icons)[LURES], ui::GameFont& font) {
    int w = 0, h = 0;
    for (const Icon& ic : icons) { w += 2 * (ic.w + STRIP_GAP); h = std::max(h, ic.h); }
    font.strip.assign(size_t(w) * h, 0);
    font.strip_w = w;
    font.strip_h = h;
    int x = 0;
    for (int k = 0; k < 2 * LURES; k++) {
        const Icon& ic = icons[STRIP_ORDER[k % LURES]];
        const bool turned = k % 2;
        const int y = (h - ic.h) / 2;
        for (int v = 0; v < ic.h; v++)
            for (int u = 0; u < ic.w; u++)
                font.strip[size_t(y + v) * w + x + u] = ic.px[size_t(v) * ic.w + (turned ? ic.w - 1 - u : u)];
        x += ic.w + STRIP_GAP;
    }
}

bool font_cut(const m3::Model3& b, uint64_t f, ui::GameFont& font) {
    font_dump(b, f);
    static int got = 0;   // the triples cut so far (a bit each; one logo run at a time)
    if (font.rgba.empty() || f == FIRST_ROW) {
        if (font.rgba.empty()) {
            font.rgba.assign(size_t(font.sheet_w()) * size_t(font.sheet_h()), 0);
            font.adv.assign(size_t(ui::GAME_FONT_COLS) * size_t(font.rows), 0);
        }
        got = 0;
        font.strip.clear();
        font.strip_w = font.strip_h = 0;
    }
    static Icon icons[LURES];
    static int lures = 0;   // the lures cut so far (a bit each)
    if (f == FIRST_ROW) lures = 0;
    const int t = triple_at(f);
    if (t < 0) return false;
    const int W = m3::TileGen::W, H = m3::TileGen::H;
    std::vector<uint32_t> l1(size_t(W) * H, 0);
    m3::TileGen::draw_one(b, 1, l1.data(), W, 0);
    // the row alone in its cells: nothing in the NAME column just above or below it
    for (int x = SLOT_X; x < SLOT_X + 3 * CELL; x++)
        if ((l1[size_t(ROW_TOP - 1) * W + x] >> 24) || (l1[size_t(ROW_TOP + CELL) * W + x] >> 24)) {
            fprintf(stderr, "font: the ranking's row %d not where it was found (frame %llu)\n", t, (unsigned long long)f);
            return false;
        }
    for (int k = 0; k < 3; k++) {
        const int c = t * 3 + k;
        if (c >= CODES || c == SPACE) continue;
        const char ch = code_char(c);
        if (!put_glyph(l1, SLOT_X + k * CELL, ROW_TOP, font, uint8_t(ch))) {
            fprintf(stderr, "font: '%c' not seen (frame %llu)\n", ch, (unsigned long long)f);
            return false;
        }
    }
    got |= 1 << t;
    // the lure in the same row: all nine by the ninth row (none: no strip, the core's band)
    const int n = int((f - FIRST_ROW) / ROW_EVERY);
    if (n < LURES) {
        const int lure = (RANK_ENTRIES - 1 - n) % LURES;
        if (cut_lure(l1, icons[lure])) lures |= 1 << lure;
        else fprintf(stderr, "font: lure %d not seen (frame %llu)\n", lure, (unsigned long long)f);
        if (lures == (1 << LURES) - 1) make_strip(icons, font);
    }
    if (got != (1 << TRIPLES) - 1) return false;
    // all cut: the space, lower case as small capitals, our own signs (ROADMAP 2 step 2c)
    font.adv[' ' - 0x20] = SPACE_ADV;
    finish_font(font);
    return true;
}
} // namespace

void font_look(ui::ArcadeLook& look) {
    look.font_step = font_step;
    look.font_cut = font_cut;
    look.font_last = FIRST_ROW + ROW_EVERY * TRIPLES;   // the last row cut by then
    look.font_cell_w = 32;
    look.font_cell_h = 32;
    look.font_rows = 7;   // 0x20-0x8f: ASCII, then the core's own codes (game_font.h)
    look.font_ascii = true;
    look.font_full_colour = true;
    look.font_line = 0.75f;
    look.logo_version = 4;   // 2: lower case and our signs added to the font (step 2c); 3: the title's strip of lures; 4: the letters' edges clean
    look.strip_k = 2.0f;
}

} // namespace reel
