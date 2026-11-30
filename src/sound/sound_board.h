// The Model 3 sound board: a 68000 (Musashi) with two SCSPs, each with
// 512 KB of its own RAM, the sound program and 8 MB of sample ROM. The
// main board talks to it over a MIDI-rate serial link into SCSP 1.
// Our code; the board as MAME 0.289's sega/model3.cpp maps it
// (BSD-3-Clause). TECHNICAL.md 11.
#pragma once
#include "scsp.h"
#include <cstdint>
#include <deque>
#include <string>
#include <vector>

namespace m3 {

class SoundBoard {
public:
    static constexpr int SAMPLE_RATE = 44100;
    static constexpr int CYCLES_PER_SAMPLE = 256;  // 68000 at 11.2896 MHz

    bool load(const std::string& dir, std::string& err);
    void reset();
    // run n samples; stereo int16 appended to out
    void run(int n, std::vector<int16_t>& out);
    // the serial link
    void from_main(uint8_t b) { to_scsp.push_back(b); }
    bool reply_ready() const { return !to_main.empty(); }
    uint8_t reply() { uint8_t b = to_main.empty() ? 0 : to_main.front(); if (!to_main.empty()) to_main.pop_front(); return b; }

    // the 68000's bus (called from the Musashi glue)
    uint8_t read8(uint32_t a);
    uint16_t read16(uint32_t a);
    void write8(uint32_t a, uint8_t v);
    void write16(uint32_t a, uint16_t v);

    uint64_t samples_run = 0;
    uint64_t bytes_in = 0, bytes_out = 0;

private:
    std::vector<uint8_t> ram1 = std::vector<uint8_t>(0x80000), ram2 = std::vector<uint8_t>(0x80000);
    std::vector<uint8_t> prog, samples;
    Scsp scsp1, scsp2;
    std::deque<uint8_t> to_scsp, to_main;
    int byte_timer = 0;
    int irq_level = 0;
    uint16_t ctrl = 0;
};

} // namespace m3
