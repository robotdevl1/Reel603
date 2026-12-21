// Get Bass's menu font from the BIG BASS RANKING (reel_font.h). Our code (MIT).
#include "reel_font.h"
#include "core/board/model3.h"
#include "core/tools/image.h"
#include "core/ui/game_font.h"
#include "core/video/tilegen.h"
#include <algorithm>
#include <cstdio>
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

// a glyph copied from another code's cell (lower case as the capitals for now)
void copy_glyph(ui::GameFont& font, uint8_t from, uint8_t to) {
    const int fi = from - 0x20, ti = to - 0x20;
    for (int yy = 0; yy < CELL; yy++)
        for (int xx = 0; xx < CELL; xx++)
            font.rgba[size_t((ti / ui::GAME_FONT_COLS) * CELL + yy) * size_t(font.sheet_w()) + size_t((ti % ui::GAME_FONT_COLS) * CELL + xx)] =
                font.rgba[size_t((fi / ui::GAME_FONT_COLS) * CELL + yy) * size_t(font.sheet_w()) + size_t((fi % ui::GAME_FONT_COLS) * CELL + xx)];
    font.adv[size_t(ti)] = font.adv[size_t(fi)];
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
    }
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
    if (got != (1 << TRIPLES) - 1) return false;
    // all cut: the space, and (for now; ROADMAP 2 step 2c) lower case as the capitals
    font.adv[' ' - 0x20] = SPACE_ADV;
    for (char ch = 'a'; ch <= 'z'; ch++) copy_glyph(font, uint8_t(ch - 'a' + 'A'), uint8_t(ch));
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
}

} // namespace reel
