// The Model 3 sound board (see sound_board.h).
#include "sound_board.h"
#include <algorithm>
#include <cstring>
#include <fstream>

extern "C" {
#include "m68k.h"
}

namespace m3 {

namespace {
SoundBoard* g_board = nullptr; // Musashi is a single global CPU

bool read_file(const std::string& path, std::vector<uint8_t>& out, size_t expect) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return false;
    f.seekg(0, std::ios::end);
    size_t n = size_t(f.tellg());
    if (expect && n != expect) return false;
    f.seekg(0);
    out.resize(n);
    f.read(reinterpret_cast<char*>(out.data()), std::streamsize(n));
    return bool(f);
}
}

bool SoundBoard::load(const std::string& dir, std::string& err) {
    if (!read_file(dir + "/snd_prog.bin", prog, 0x80000) || !read_file(dir + "/snd_samples.bin", samples, 0x800000)) {
        err = dir + "/snd_prog.bin or snd_samples.bin missing (run tools/romtool.py)";
        return false;
    }
    return true;
}

void SoundBoard::reset() {
    g_board = this;
    std::fill(ram1.begin(), ram1.end(), 0);
    std::fill(ram2.begin(), ram2.end(), 0);
    memcpy(ram1.data(), prog.data(), 16); // the vector table seen at address 0 (MAME does the same)
    scsp1.ram = ram1.data();
    scsp2.ram = ram2.data();
    scsp1.reset();
    scsp2.reset();
    scsp1.irq = [this](int level) { irq_level = level; m68k_set_irq(unsigned(level)); };
    scsp1.midi_out = [this](uint8_t b) { to_main.push_back(b); bytes_out++; };
    scsp2.irq = nullptr;
    scsp2.midi_out = nullptr;
    to_scsp.clear();
    to_main.clear();
    byte_timer = 0;
    standalone = false;
    timed.clear();
    irq_level = 0;
    m68k_init();
    m68k_set_cpu_type(M68K_CPU_TYPE_68000);
    m68k_pulse_reset();
}

void SoundBoard::run(int n, std::vector<int16_t>& out) {
    for (int i = 0; i < n; i++) {
        while (!timed.empty() && clock >= timed.front().first) { to_scsp.push_back(timed.front().second); timed.pop_front(); }
        clock++;
        // one byte of the serial link every 320 us (10 bits at 31250 baud, ~14 samples)
        if (!to_scsp.empty() && --byte_timer <= 0) {
            scsp1.midi_in(to_scsp.front());
            to_scsp.pop_front();
            bytes_in++;
            byte_timer = 14;
        }
        m68k_execute(CYCLES_PER_SAMPLE);
        int32_t l1, r1, l2, r2;
        scsp1.sample(l1, r1);
        scsp2.sample(l2, r2);
        out.push_back(int16_t(std::clamp(l1 + l2, -32768, 32767)));
        out.push_back(int16_t(std::clamp(r1 + r2, -32768, 32767)));
        samples_run++;
    }
    if (standalone) to_main.clear();
}

void SoundBoard::play_track(int track) {
    reset();
    standalone = true;
    // the bytes the game sends before each piece of music (logged with
    // BASS_LOG_UART): a MIDI reset, controller 0x50 cleared on channels
    // 11-15, its own set-up messages, then A0 10 nn = music nn. The sound
    // program needs time after the reset byte (FF) before it takes the
    // music: found by trying, 0.5 s failed and 0.75 s worked. FF goes at
    // 0.5 s, the set-up at 1 s, the music at 1.75 s.
    static const uint8_t init[] = {0xa0, 0x00, 0x02, 0xbf, 0x50, 0x00, 0xbe, 0x50, 0x00, 0xbd, 0x50, 0x00,
                                   0xbc, 0x50, 0x00, 0xbb, 0x50, 0x00, 0xa8, 0x70, 0x00, 0xa0, 0x01, 0xe3,
                                   0xa0, 0x03, 0x80, 0xa8, 0x75, 0x50};
    const uint64_t t0 = clock;
    timed.push_back({t0 + SAMPLE_RATE / 2, 0xff});
    for (uint8_t b : init) timed.push_back({t0 + SAMPLE_RATE, b});
    if (track >= 0)
        for (uint8_t b : {uint8_t(0xa0), uint8_t(0x10), uint8_t(track)}) timed.push_back({t0 + SAMPLE_RATE * 7 / 4, b});
}
// 68000 map: 0x000000 RAM 1 (SCSP 1's), 0x100000 SCSP 1, 0x200000 RAM 2,
// 0x300000 SCSP 2, 0x400000 control, 0x600000 program, 0x800000 samples
// (first 2 MB), 0xA00000 samples + 2 MB (4 MB), 0xE00000 samples + 6 MB.
uint8_t SoundBoard::read8(uint32_t a) {
    uint16_t w = read16(a & ~1u);
    return (a & 1) ? uint8_t(w) : uint8_t(w >> 8);
}

uint16_t SoundBoard::read16(uint32_t a) {
    a &= 0xffffff;
    auto be16 = [](const std::vector<uint8_t>& v, uint32_t o) { return uint16_t(v[o] << 8 | v[o + 1]); };
    if (a < 0x080000) return be16(ram1, a);
    if (a >= 0x100000 && a < 0x101000) return scsp1.read16(a & 0xfff);
    if (a >= 0x200000 && a < 0x280000) return be16(ram2, a - 0x200000);
    if (a >= 0x300000 && a < 0x301000) return scsp2.read16(a & 0xfff);
    if (a >= 0x600000 && a < 0x680000) return be16(prog, a - 0x600000);
    if (a >= 0x800000 && a < 0xa00000) return be16(samples, a - 0x800000);
    if (a >= 0xa00000 && a < 0xe00000) return be16(samples, a - 0xa00000 + 0x200000);
    if (a >= 0xe00000) return be16(samples, (a - 0xe00000 + 0x600000) & 0x7fffff);
    return 0;
}

void SoundBoard::write8(uint32_t a, uint8_t v) {
    a &= 0xffffff;
    if (a < 0x080000) { ram1[a] = v; return; }
    if (a >= 0x200000 && a < 0x280000) { ram2[a - 0x200000] = v; return; }
    uint16_t w = (a & 1) ? v : uint16_t(v << 8);
    uint16_t mask = (a & 1) ? 0x00ff : 0xff00;
    if (a >= 0x100000 && a < 0x101000) scsp1.write16(a & 0xffe, w, mask);
    else if (a >= 0x300000 && a < 0x301000) scsp2.write16(a & 0xffe, w, mask);
    else if (a >= 0x400000 && a < 0x400002) ctrl = w;
}

void SoundBoard::write16(uint32_t a, uint16_t v) {
    a &= 0xffffff;
    if (a < 0x080000) { ram1[a] = uint8_t(v >> 8); ram1[a + 1] = uint8_t(v); return; }
    if (a >= 0x200000 && a < 0x280000) { ram2[a - 0x200000] = uint8_t(v >> 8); ram2[a - 0x200000 + 1] = uint8_t(v); return; }
    if (a >= 0x100000 && a < 0x101000) scsp1.write16(a & 0xffe, v);
    else if (a >= 0x300000 && a < 0x301000) scsp2.write16(a & 0xffe, v);
    else if (a >= 0x400000 && a < 0x400002) ctrl = v; // sample banking: only for sets over 8 MB
}

} // namespace m3

// ---- Musashi's memory callbacks
extern "C" {
unsigned int m68k_read_memory_8(unsigned int a) { return m3::g_board->read8(a); }
unsigned int m68k_read_memory_16(unsigned int a) { return m3::g_board->read16(a & ~1u); }
unsigned int m68k_read_memory_32(unsigned int a) { return (unsigned(m3::g_board->read16(a & ~1u)) << 16) | m3::g_board->read16((a + 2) & ~1u); }
void m68k_write_memory_8(unsigned int a, unsigned int v) { m3::g_board->write8(a, uint8_t(v)); }
void m68k_write_memory_16(unsigned int a, unsigned int v) { m3::g_board->write16(a & ~1u, uint16_t(v)); }
void m68k_write_memory_32(unsigned int a, unsigned int v) { m3::g_board->write16(a & ~1u, uint16_t(v >> 16)); m3::g_board->write16((a + 2) & ~1u, uint16_t(v)); }
unsigned int m68k_read_disassembler_8(unsigned int a) { return m3::g_board->read8(a); }
unsigned int m68k_read_disassembler_16(unsigned int a) { return m3::g_board->read16(a & ~1u); }
unsigned int m68k_read_disassembler_32(unsigned int a) { return m68k_read_memory_32(a); }
}
