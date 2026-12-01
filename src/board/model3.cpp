// The Model 3 Step 1.0 board (see model3.h). Our code; the hardware as MAME
// 0.289's sega/model3.cpp describes it (BSD-3-Clause, R. Belmont, Ville Linde).
#include "model3.h"
#include <cmath>
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <cstdlib>

namespace m3 {

namespace {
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
inline uint32_t bswap32(uint32_t v) { return __builtin_bswap32(v); }
uint32_t log_budget = 400;
}

bool Model3::load(const std::string& dir, std::string& err) {
    struct { const char* name; std::vector<uint8_t>* v; size_t size; } files[] = {
        {"crom.bin", &crom, 0x800000},
        {"crom_bank.bin", &crom_bank, 0x3000000},
        {"vrom.bin", &vrom_bytes, 0x2000000},
    };
    for (auto& f : files)
        if (!read_file(dir + "/" + f.name, *f.v, f.size)) {
            err = dir + "/" + f.name + " missing or the wrong size (run tools/romtool.py)";
            return false;
        }
    if (!sound.load(dir, err)) return false;
    // MAME's VROM view: 16M words, the 32 MB set in the upper half
    vrom.assign(0x1000000, 0);
    memcpy(vrom.data() + 0x800000, vrom_bytes.data(), vrom_bytes.size());
    vrom_bytes.clear();
    vrom_bytes.shrink_to_fit();
    real3d.vrom = vrom.data();
    real3d.vrom_words = uint32_t(vrom.size());
    return true;
}

bool Model3::load_nvram(const std::string& dir) {
    std::vector<uint8_t> b;
    bool any = false;
    if (read_file(dir + "/backup.bin", b, backup.size())) { backup = b; any = true; }
    if (read_file(dir + "/eeprom.bin", b, sizeof eeprom.mem)) { memcpy(eeprom.mem, b.data(), sizeof eeprom.mem); any = true; }
    return any;
}

namespace {
// the EEPROM as the game sees it: bytes, big-endian in each 16-bit word
uint8_t ee_byte(const Eeprom93C46& e, int i) { uint16_t w = e.mem[i / 2]; return (i & 1) ? uint8_t(w) : uint8_t(w >> 8); }
void ee_set(Eeprom93C46& e, int i, uint8_t v) {
    uint16_t& w = e.mem[i / 2];
    w = (i & 1) ? uint16_t((w & 0xff00) | v) : uint16_t((w & 0x00ff) | (v << 8));
}
uint16_t ee_crc(const Eeprom93C46& e, int from, int n) { // CRC-16/XMODEM, as the game's routine at 0x7F1B4
    uint16_t c = 0;
    for (int i = from; i < from + n; i++) {
        c ^= uint16_t(ee_byte(e, i) << 8);
        for (int k = 0; k < 8; k++) c = (c & 0x8000) ? uint16_t((c << 1) ^ 0x1021) : uint16_t(c << 1);
    }
    return c;
}
bool ee_valid(const Eeprom93C46& e) {
    static const char sig[] = "M3SEGA";
    for (int i = 0; i < 6; i++) if (ee_byte(e, i) != uint8_t(sig[i])) return false;
    return ee_crc(e, 0x0c, 0x3a) == uint16_t(ee_byte(e, 6) << 8 | ee_byte(e, 7));
}
// the settings' bytes (from the game's test menu code, 0x6C204; the coin
// setting found by changing it in the test menu and comparing)
enum { EE_COIN = 0x17, EE_COUNTRY = 0x18, EE_DIFFICULTY = 0x1e, EE_MODE = 0x1f, EE_ADVERTISE = 0x20, EE_GAME_TIME = 0x22, EE_CONTINUE = 0x23, EE_TOURNAMENT = 0x24 };
}

uint8_t AnalogCal::at(float v) const {
    v = std::clamp(v, -1.0f, 1.0f);
    float r = v >= 0 ? float(mid) + v * float(hi - mid) : float(mid) + v * float(mid - lo);
    return uint8_t(std::clamp(int(std::lround(r)), 0, 255));
}

void Model3::analog_cal(AnalogCal out[5]) const {
    // the values the game writes into a blank EEPROM
    static const AnalogCal factory[5] = {{0x7a, 0xb1, 0xe8}, {0x0c, 0x52, 0x98}, {0x06, 0x75, 0xe4}, {0x00, 0x80, 0xff}, {0x22, 0x85, 0xdf}};
    bool ok = ee_valid(eeprom);
    for (int i = 0; i < 5; i++) {
        out[i] = factory[i];
        if (!ok) continue;
        AnalogCal c{ee_byte(eeprom, 0x26 + 3 * i), ee_byte(eeprom, 0x27 + 3 * i), ee_byte(eeprom, 0x28 + 3 * i)};
        if (c.lo < c.mid && c.mid < c.hi) out[i] = c; // ignore nonsense
    }
}

void Model3::set_analog(float rod_x, float rod_y, float reel, float stick_x, float stick_y) {
    AnalogCal c[5];
    analog_cal(c);
    inputs.analog[0] = c[0].at(rod_y);
    inputs.analog[1] = c[1].at(rod_x);
    inputs.analog[3] = c[2].at(reel);
    inputs.analog[4] = c[3].at(stick_y);
    inputs.analog[5] = c[4].at(stick_x);
}

bool Model3::get_game_settings(GameSettings& g) const {
    if (!ee_valid(eeprom)) return false;
    g.country = ee_byte(eeprom, EE_COUNTRY);
    g.difficulty = ee_byte(eeprom, EE_DIFFICULTY);
    g.game_mode = ee_byte(eeprom, EE_MODE);
    g.advertise = ee_byte(eeprom, EE_ADVERTISE);
    g.game_time = ee_byte(eeprom, EE_GAME_TIME);
    g.continue_time = ee_byte(eeprom, EE_CONTINUE);
    g.tournament = ee_byte(eeprom, EE_TOURNAMENT);
    g.coin_setting = ee_byte(eeprom, EE_COIN);
    return true;
}

bool Model3::set_game_settings(const GameSettings& g) {
    if (!ee_valid(eeprom)) return false;
    const std::pair<int, int> f[] = {{EE_COUNTRY, g.country}, {EE_DIFFICULTY, g.difficulty}, {EE_MODE, g.game_mode},
                                     {EE_ADVERTISE, g.advertise}, {EE_GAME_TIME, g.game_time}, {EE_CONTINUE, g.continue_time},
                                     {EE_TOURNAMENT, g.tournament}, {EE_COIN, g.coin_setting}};
    for (auto [at, v] : f) {
        ee_set(eeprom, at, uint8_t(v));
        ee_set(eeprom, at + 0x3a, uint8_t(v)); // the second copy
    }
    uint16_t c = ee_crc(eeprom, 0x0c, 0x3a);
    ee_set(eeprom, 6, uint8_t(c >> 8));
    ee_set(eeprom, 7, uint8_t(c));
    eeprom.dirty = true;
    return true;
}

void Model3::save_nvram(const std::string& dir) {
    if (FILE* f = fopen((dir + "/backup.bin").c_str(), "wb")) { fwrite(backup.data(), 1, backup.size(), f); fclose(f); }
    if (FILE* f = fopen((dir + "/eeprom.bin").c_str(), "wb")) { fwrite(eeprom.mem, 1, sizeof eeprom.mem, f); fclose(f); }
}

void Model3::power_on() {
    std::fill(ram.begin(), ram.end(), 0);
    std::fill(char_ram.begin(), char_ram.end(), 0);
    std::fill(tile_ram.begin(), tile_ram.end(), 0);
    std::fill(palette_ram.begin(), palette_ram.end(), 0);
    for (auto* v : {&real3d.culling_ram, &real3d.display_list_ram, &real3d.polygon_ram, &real3d.texture_fifo})
        std::fill(v->begin(), v->end(), 0);
    for (auto& t : real3d.texture_ram) std::fill(t.begin(), t.end(), 0);
    std::fill(real3d.tex_dirty.begin(), real3d.tex_dirty.end(), 1);
    real3d.texture_fifo_pos = 0;
    vid_reg0 = 0;
    layer_priority = 0;
    layer_mod1 = layer_mod2 = 0;
    layer_scroll[0] = layer_scroll[1] = 0;
    real3d_status = 0;
    sound_timer_next = 0;
    vblank = false;
    frame_3d_ready = false;
    reset();
}

void Model3::reset() {
    cpu.bus = this;
    cpu.reset();
    map(0x00000000, 0x800000, ram.data(), true);
    map(0xff800000, 0x800000, crom.data(), false);
    for (uint32_t m = 0; m < 8; m++) // backup SRAM and its mirrors (0xF0.., 0xF2.., .. 0xFE..)
        map(0xf00c0000 + (m << 25), 0x20000, backup.data(), true);
    set_crom_bank(0xff); // bank 0 ((~v) & 0xf = 0)
    crom_bank_reg = 0;
    irq_enable = irq_state = 0;
    scsi_irq = false;
    sound_irq_enable = false;
    pci_addr = 0;
    pci_bus = pci_device = pci_function = pci_reg = 0;
    memset(mpc_regs, 0, sizeof mpc_regs);
    // MPC106 reset values (MAME's mpc106_init)
    mpc_regs[0x00 / 4] = 0x00021057;
    mpc_regs[0x04 / 4] = 0x00800006;
    mpc_regs[0x08 / 4] = 0x00060000;
    mpc_regs[0x0c / 4] = 0x00000800;
    mpc_regs[0x70 / 4] = 0x00cd0000;
    mpc_regs[0xa8 / 4] = 0x0010ff00;
    mpc_regs[0xac / 4] = 0x060c000c;
    mpc_regs[0xb8 / 4] = 0x04000000;
    mpc_regs[0xc0 / 4] = 0x00000100;
    mpc_regs[0xe0 / 4] = 0x00420fff;
    mpc_regs[0xe8 / 4] = 0x00200000;
    mpc_regs[0xf0 / 4] = 0x0000ff02;
    mpc_regs[0xf4 / 4] = 0x00030000;
    mpc_regs[0xfc / 4] = 0x00000010;
    scsi = Scsi{};
    tap.reset();
    eeprom.cs = eeprom.clk = false; // its contents stay (a reboot keeps the settings)
    eeprom.write_enabled = false;
    eeprom.set_state(Eeprom93C46::IN_RESET);
    io = Io5649{};
    io.user = this;
    io.port_out_cb = [](void* u, int port, uint8_t v) {
        auto* b = static_cast<Model3*>(u);
        if (port == 0) { // port A: EEPROM lines and the controls bank
            // in MAME's order (model3.cpp eeprom_w): data, clock, then chip
            // select; a write raising CS and CLK together is no clock edge
            b->eeprom.now = b->cpu.cycles;
            b->eeprom.set_di((v >> 5) & 1);
            b->eeprom.set_clk((v >> 7) & 1);
            b->eeprom.set_cs((v >> 6) & 1);
            b->io.in_port[1] = (v & 1) ? 1 : 0; // remember the bank (bit 0)
        }
    };
    io.analog_src = inputs.analog;
    io.port_in_cb = [](void* u, int port) -> uint8_t {
        auto* b = static_cast<Model3*>(u);
        switch (port) {
        case 1: { // port B: IN0 or IN1 by port A bit 0
            if (b->io.port_value[0] & 1)
                return uint8_t((b->inputs.in1 & ~0x20) | (b->eeprom.dout ? 0x20 : 0));
            return b->inputs.in0;
        }
        case 2: return b->inputs.in2;
        case 3: return b->inputs.in3;
        case 6: return b->inputs.dsw;
        default: return 0xff;
        }
    };
    frame = 0;
    line = 0;
    sound.reset();
    audio.clear();
    sample_acc = 0;
}

void Model3::set_crom_bank(uint8_t v) {
    crom_bank_reg = v;
    uint32_t bank = (~v) & 0xf;
    size_t off = size_t(bank) * 0x800000;
    if (off + 0x800000 <= crom_bank.size()) map(0xff000000, 0x800000, crom_bank.data() + off, false);
    else unmap(0xff000000, 0x800000); // past the fitted ROMs: reads go to io (0xff)
}

void Model3::update_irq() {
    // MAME: the 53C810's interrupt is a pulse; the line stays asserted until
    // the next update (the next scanline at the latest)
    cpu.irq_line = (irq_enable & irq_state) || scsi_irq;
    if (cpu.irq_line) scsi_irq = false;
}

void Model3::run_frame() {
    for (line = 0; line < LINES; line++) {
        // MAME: line 384 raises 0x02 (vblank), every other line raises 0x0C
        if (line == VISIBLE_LINES) { set_irq(0x02, true); vblank = true; }
        else set_irq(0x0c, true);
        if (line == 0) vblank = false;
        uint64_t target = cpu.cycles + CYCLES_PER_LINE;
        // the sound board's 1 ms tick (stand-in until the sound board exists)
        while (cpu.cycles < target) {
            uint64_t stop = target;
            if (sound_irq_enable && sound_timer_next < stop) stop = sound_timer_next;
            cpu.run(stop);
            if (sound_irq_enable && cpu.cycles >= sound_timer_next) {
                set_irq(0x40, true);
                sound_timer_next += CPU_HZ / 1000;
            }
        }
        // the sound board keeps pace, a line at a time (44100 / (57.52 * 424) samples)
        if (sound_enabled) {
            sample_acc += double(SoundBoard::SAMPLE_RATE) / (FRAME_HZ * LINES);
            int n = int(sample_acc);
            sample_acc -= n;
            sound.run(n, audio);
        }
    }
    frame++;
}

// ---- the 64-bit bus: narrow accesses become masked 64-bit ones, as MAME does

uint8_t Model3::io_r8(uint32_t a) { int sh = (7 - (a & 7)) * 8; return uint8_t(read64(a & ~7u, 0xffull << sh) >> sh); }
uint16_t Model3::io_r16(uint32_t a) { int sh = (6 - (a & 6)) * 8; return uint16_t(read64(a & ~7u, 0xffffull << sh) >> sh); }
uint32_t Model3::io_r32(uint32_t a) { int sh = (a & 4) ? 0 : 32; return uint32_t(read64(a & ~7u, 0xffffffffull << sh) >> sh); }
uint64_t Model3::io_r64(uint32_t a) { return read64(a & ~7u, ~0ull); }
void Model3::io_w8(uint32_t a, uint8_t v) { int sh = (7 - (a & 7)) * 8; write64(a & ~7u, uint64_t(v) << sh, 0xffull << sh); }
void Model3::io_w16(uint32_t a, uint16_t v) { int sh = (6 - (a & 6)) * 8; write64(a & ~7u, uint64_t(v) << sh, 0xffffull << sh); }
void Model3::io_w32(uint32_t a, uint32_t v) { int sh = (a & 4) ? 0 : 32; write64(a & ~7u, uint64_t(v) << sh, 0xffffffffull << sh); }
void Model3::io_w64(uint32_t a, uint64_t v) { write64(a & ~7u, v, ~0ull); }

namespace {
inline uint64_t ld64(const uint8_t* p) { uint64_t v; memcpy(&v, p, 8); return __builtin_bswap64(v); }
inline void st64(uint8_t* p, uint64_t v, uint64_t m) {
    uint64_t o = ld64(p);
    v = __builtin_bswap64((o & ~m) | (v & m));
    memcpy(p, &v, 8);
}
}

uint64_t Model3::read64(uint32_t a, uint64_t mask) {
    // MPC106 (init_bass installs these over the mirrors)
    if ((a & ~7u) == 0xf0800cf8 || (a >= 0xfec00000 && a <= 0xfedfffff)) {
        if (mask >> 32) return uint64_t(pci_addr) << 32;
        return 0;
    }
    if ((a & ~7u) == 0xf0c00cf8 || (a >= 0xfee00000 && a <= 0xfeffffff)) {
        if (pci_device == 0) {
            return (uint64_t(bswap32(mpc_regs[(pci_reg / 2 + 1) & 0x3f])) << 32) | bswap32(mpc_regs[(pci_reg / 2) & 0x3f]);
        }
        uint32_t v = bswap32(pci_get());
        return (mask >> 32) ? uint64_t(v) << 32 : v;
    }
    if (a >= 0xf8fff000 && a <= 0xf8fff0ff) {
        int o = (a - 0xf8fff000) >> 3;
        return (uint64_t(mpc_regs[(o * 2) & 0x3f]) << 32) | mpc_regs[(o * 2 + 1) & 0x3f];
    }
    if (a >= 0xf9000000 && a <= 0xf90000ff) {
        int reg = int(a - 0xf9000000);
        uint64_t r = 0;
        for (int i = 0; i < 8; i++)
            if ((mask >> (56 - i * 8)) & 0xff) r |= uint64_t(scsi_r(reg + i)) << (56 - i * 8);
        return r;
    }
    if (a >= 0x84000000 && a <= 0x8400003f) {
        real3d_status ^= ~0ull;
        if (a == 0x84000000) {
            real3d_status &= ~0x0000000200000000ull;
            if (vblank) real3d_status |= 0x0000000200000000ull;
        }
        return real3d_status;
    }
    if (a >= 0xf1000000 && a <= 0xf10f7fff) return ld64(&char_ram[a - 0xf1000000]);
    if (a >= 0xf10f8000 && a <= 0xf10fffff) return ld64(&tile_ram[a - 0xf10f8000]);
    if (a >= 0xf1100000 && a <= 0xf111ffff) return ld64(&palette_ram[a - 0xf1100000]);
    if (a >= 0xf1180000 && a <= 0xf11800ff) {
        switch (a & 0xff) {
        case 0x00: return vid_reg0;
        case 0x08: return ~0ull;
        case 0x20: return uint64_t(layer_priority) << 48;
        case 0x40: return (uint64_t(layer_mod1) << 32) | layer_mod2;
        }
        return 0;
    }
    // the 0xF0 I/O block and its mirrors every 0x02000000 up to 0xFE
    if ((a >> 24) >= 0xf0 && (a >> 24) <= 0xfe && !((a >> 24) & 1)) {
        uint32_t b = a & 0xf0ffffff;
        if (b >= 0xf0040000 && b <= 0xf004003f) {
            int off = int((b - 0xf0040000) >> 3) * 2;
            uint64_t r = 0;
            if (mask & 0xff00000000000000ull) r |= uint64_t(io.read(off)) << 56;
            if (mask & 0x00000000ff000000ull) r |= uint64_t(io.read(off + 1)) << 24;
            if (io.log_frame && frame >= io.log_from && frame <= io.log_until)
                fprintf(stderr, "  io read at %08x mask %016llx pc %08x lr %08x\n", a, (unsigned long long)mask, cpu.s.pc, cpu.s.lr);
            return r;
        }
        if (b >= 0xf0080000 && b <= 0xf008ffff) { // i8251: even = data, odd = status
            uint64_t r = 0;
            for (int i = 0; i < 8; i++)
                if ((mask >> (56 - i * 8)) & 0xff) {
                    uint8_t v;
                    if (i & 1) v = uint8_t(0x85 | (sound.reply_ready() ? 0x02 : 0)); // TxRDY TxEMPTY DSR (+RxRDY)
                    else v = sound.reply();
                    if (getenv("BASS_LOG_UART")) fprintf(stderr, "uart r +%u = %02x frame %llu pc %08x\n", unsigned(b - 0xf0080000) + i, v, (unsigned long long)frame, cpu.s.pc);
                    r |= uint64_t(v) << (56 - i * 8);
                }
            return r;
        }
        if (b >= 0xf0100000 && b <= 0xf010003f) {
            switch (b & 0x38) {
            case 0x08: if (mask >> 56) return uint64_t(crom_bank_reg) << 56; break;
            case 0x10:
                if (mask >> 56) return uint64_t(tap.tdo) << 61;
                if (mask & 0xff000000ull) return uint64_t(irq_enable) << 24;
                break;
            case 0x18: return (uint64_t(irq_state) << 56) | 0xff000000ull;
            }
            return 0;
        }
        if (b >= 0xf0140000 && b <= 0xf014003f) {
            int off = int((b - 0xf0140000) >> 3) * 2;
            uint64_t r = 0;
            if (mask >> 56) r |= uint64_t((uint32_t(rtc.read(off)) << 24) | 0x30000) << 32;
            if (mask & 0xff000000ull) r |= (uint32_t(rtc.read(off + 1)) << 24) | 0x30000;
            return r;
        }
    }
    if (a >= 0xff000000) return ~0ull; // banked CROM past the fitted chips
    unknown_reads++;
    if (log_io || log_budget) {
        if (log_budget) log_budget--;
        fprintf(stderr, "read  %08x mask %016llx (pc %08x) frame %llu\n", a, (unsigned long long)mask, cpu.s.pc, (unsigned long long)frame);
    }
    return 0;
}

void Model3::write64(uint32_t a, uint64_t data, uint64_t mask) {
    if ((a & ~7u) == 0xf0800cf8 || (a >= 0xfec00000 && a <= 0xfedfffff)) {
        if (mask >> 32) {
            uint32_t d = bswap32(uint32_t(data >> 32));
            if (((d >> 8) & 0xffffff) == 0x800000) pci_addr = d & 0xff;
            else {
                pci_addr = uint32_t(data >> 32);
                pci_bus = (d >> 16) & 0xff;
                pci_device = (d >> 11) & 0x1f;
                pci_function = (d >> 8) & 7;
                pci_reg = (d >> 2) & 0x3f;
            }
        }
        return;
    }
    if ((a & ~7u) == 0xf0c00cf8 || (a >= 0xfee00000 && a <= 0xfeffffff)) {
        if (pci_device == 0) {
            mpc_regs[(pci_reg / 2 + 1) & 0x3f] = bswap32(uint32_t(data >> 32));
            mpc_regs[(pci_reg / 2) & 0x3f] = bswap32(uint32_t(data));
            return;
        }
        if (mask & 0xffffffffull) pci_set(bswap32(uint32_t(data)));
        return;
    }
    if (a >= 0xf8fff000 && a <= 0xf8fff0ff) {
        int o = (a - 0xf8fff000) >> 3;
        mpc_regs[(o * 2) & 0x3f] = uint32_t(data >> 32);
        mpc_regs[(o * 2 + 1) & 0x3f] = uint32_t(data);
        return;
    }
    if (a >= 0xf9000000 && a <= 0xf90000ff) {
        int reg = int(a - 0xf9000000);
        for (int i = 0; i < 8; i++)
            if ((mask >> (56 - i * 8)) & 0xff) scsi_w(reg + i, uint8_t(data >> (56 - i * 8)));
        return;
    }
    if (a >= 0x88000000 && a <= 0x88000007) { display_list_end(); return; }
    if (a >= 0x8e000000 && a <= 0x8e0fffff) {
        uint32_t o = (a - 0x8e000000) / 4;
        if (mask >> 32) real3d.display_list_ram[o] = bswap32(uint32_t(data >> 32));
        if (mask & 0xffffffffull) real3d.display_list_ram[o + 1] = bswap32(uint32_t(data));
        return;
    }
    if (a >= 0x98000000 && a <= 0x980fffff) {
        uint32_t o = (a - 0x98000000) / 4;
        if (mask >> 32) real3d.polygon_ram[o] = bswap32(uint32_t(data >> 32));
        if (mask & 0xffffffffull) real3d.polygon_ram[o + 1] = bswap32(uint32_t(data));
        return;
    }
    if (a >= 0xf1000000 && a <= 0xf10f7fff) { st64(&char_ram[a - 0xf1000000], data, mask); return; }
    if (a >= 0xf10f8000 && a <= 0xf10fffff) { st64(&tile_ram[a - 0xf10f8000], data, mask); return; }
    if (a >= 0xf1100000 && a <= 0xf111ffff) { st64(&palette_ram[a - 0xf1100000], data, mask); return; }
    if (a >= 0xf1180000 && a <= 0xf11800ff) {
        switch (a & 0xff) {
        case 0x00: vid_reg0 = (vid_reg0 & ~mask) | (data & mask); break;
        case 0x10: set_irq(uint8_t(data >> 56), false); break; // VBL IRQ acknowledge
        case 0x20: layer_priority = uint16_t(data >> 48); break;
        case 0x40: layer_mod1 = uint32_t(data >> 32); layer_mod2 = uint32_t(data); break;
        case 0x60: layer_scroll[0] = (layer_scroll[0] & ~mask) | (data & mask); break;
        case 0x68: layer_scroll[1] = (layer_scroll[1] & ~mask) | (data & mask); break;
        }
        return;
    }
    if ((a >> 24) >= 0xf0 && (a >> 24) <= 0xfe && !((a >> 24) & 1)) {
        uint32_t b = a & 0xf0ffffff;
        if (b >= 0xf0040000 && b <= 0xf004003f) {
            int off = int((b - 0xf0040000) >> 3) * 2;
            if (mask & 0xff00000000000000ull) io.write(off, uint8_t(data >> 56));
            if (mask & 0x00000000ff000000ull) io.write(off + 1, uint8_t(data >> 24));
            return;
        }
        if (b >= 0xf0080000 && b <= 0xf008ffff) {
            for (int i = 0; i < 8; i++) {
                if (!((mask >> (56 - i * 8)) & 0xff)) continue;
                uint8_t v = uint8_t(data >> (56 - i * 8));
                uint32_t off = (b - 0xf0080000) + uint32_t(i);
                if (getenv("BASS_LOG_UART")) fprintf(stderr, "uart w +%u = %02x frame %llu pc %08x\n", off, v, (unsigned long long)frame, cpu.s.pc);
                if (off == 0) { set_irq(0x40, false); sound.from_main(v); }
                else if (off == 4) {
                    if (v & 0x20) {
                        if (!sound_irq_enable) sound_timer_next = cpu.cycles + CPU_HZ / 1000;
                        sound_irq_enable = true;
                    } else { sound_irq_enable = false; set_irq(0x40, false); }
                }
            }
            return;
        }
        if (b >= 0xf0100000 && b <= 0xf010003f) {
            switch (b & 0x38) {
            case 0x08:
                if (mask >> 56) set_crom_bank(uint8_t(data >> 56));
                if (mask & 0xff000000ull) {
                    uint32_t d = uint32_t(data >> 24) & 0xff;
                    tap.write((d >> 6) & 1, (d >> 2) & 1, (d >> 5) & 1, (d >> 7) & 1);
                }
                break;
            case 0x10: if (mask & 0xff000000ull) { irq_enable = uint8_t(data >> 24); update_irq(); } break;
            case 0x18: if ((mask & 0xff000000ull) == 0xff000000ull) update_irq(); break;
            }
            return;
        }
        if (b >= 0xf0140000 && b <= 0xf014003f) {
            int off = int((b - 0xf0140000) >> 3) * 2;
            if (mask >> 56) rtc.write(off, uint8_t(data >> 56));
            if (mask & 0xff000000ull) rtc.write(off + 1, uint8_t(data >> 24));
            return;
        }
    }
    unknown_writes++;
    if (log_io || log_budget) {
        if (log_budget) log_budget--;
        fprintf(stderr, "write %08x = %016llx mask %016llx (pc %08x)\n", a, (unsigned long long)data,
                (unsigned long long)mask, cpu.s.pc);
    }
}

// ---- PCI configuration (devices behind the MPC106)

uint32_t Model3::pci_get() {
    switch (pci_device) {
    case 11: if (pci_reg == 0x14) return 0; [[fallthrough]];
    case 13: if (pci_reg == 0) return 0x16c311db; break; // Real3D (315-5827), Step 1.x
    case 14: if (pci_reg == 0) return 0x00011000; break; // NCR/LSI 53C810
    case 16: if (pci_reg == 0) return 0x182711db; break;
    }
    return 0;
}

void Model3::pci_set(uint32_t) {}

// ---- 53C810: the SCRIPTS processor as the Real3D's DMA engine

uint8_t Model3::scsi_r(int reg) {
    switch (reg) {
    case 0x0c: scsi.istat &= ~1; return scsi.dstat; // reading DSTAT clears the DMA interrupt flag
    case 0x10: case 0x11: case 0x12: case 0x13: return uint8_t(scsi.dsa >> ((reg - 0x10) * 8));
    case 0x14: scsi_irq = false; update_irq(); return scsi.istat;
    case 0x2c: case 0x2d: case 0x2e: case 0x2f: return uint8_t(scsi.dsp >> ((reg - 0x2c) * 8));
    case 0x38: return scsi.dmode;
    case 0x39: return scsi.dien;
    case 0x3b: return scsi.dcntl;
    default: return reg < 0x60 ? scsi.regs[reg] : 0;
    }
}

void Model3::scsi_w(int reg, uint8_t v) {
    if (reg < 0x60) scsi.regs[reg] = v;
    switch (reg) {
    case 0x10: case 0x11: case 0x12: case 0x13: {
        int sh = (reg - 0x10) * 8;
        scsi.dsa = (scsi.dsa & ~(0xffu << sh)) | (uint32_t(v) << sh);
        break;
    }
    case 0x14: scsi.istat = v; break;
    case 0x2c: case 0x2d: case 0x2e: case 0x2f: {
        int sh = (reg - 0x2c) * 8;
        scsi.dsp = (scsi.dsp & ~(0xffu << sh)) | (uint32_t(v) << sh);
        if (reg == 0x2f) {
            scsi.halted = false;
            if (!(scsi.dmode & 1)) scsi_exec(); // not manual-start mode: run now
        }
        break;
    }
    case 0x38: scsi.dmode = v; break;
    case 0x39: scsi.dien = v; break;
    case 0x3b:
        // start DMA (0x04) or single step (0x10): one instruction, then the
        // single-step interrupt. The game steps through its script so, one
        // memory move per interrupt, checking the DSP advanced by 12 bytes
        // (its handler at 0x89820). MAME does the same for either bit.
        scsi.dcntl = v;
        if ((v & 0x14) && !scsi.halted) {
            scsi_runs++;
            scsi_step();
            scsi.istat |= 3; scsi.dstat |= 8;
            scsi_irq = true; update_irq();
        }
        break;
    }
}

void Model3::scsi_exec() {
    scsi_runs++;
    for (int n = 0; n < 10000 && scsi_step(); n++) {}
}

bool Model3::scsi_step() {
    if (scsi.halted) return false;
    auto fetch = [&]() { uint32_t w = bswap32(cpu.bus->r32(scsi.dsp)); scsi.dsp += 4; return w; };
    uint32_t dcmd = fetch();
    uint32_t op = dcmd >> 24;
    if ((op & 0xfe) == 0xc0) { // memory move
        uint32_t src = fetch(), dst = fetch();
        real3d_dma(src, dst, dcmd & 0xffffff, true);
    } else if ((op & 0xf8) == 0x98) { // INT
        scsi.dsps = fetch();
        scsi.istat |= 1; scsi.dstat |= 4;
        scsi_irq = true; update_irq();
        scsi.halted = true;
    } else if ((op & 0xf8) == 0x80 || (op & 0xf8) == 0x88 || (op & 0xf8) == 0x90) {
        // jump / call / return: the phase test against bus phase 0, the data
        // test not wired (MAME: a disabled test passes as "wanted")
        bool wanted = (dcmd & 0x00080000) != 0;
        bool ptest = wanted;
        if (dcmd & 0x00020000) ptest = ((dcmd >> 24) & 7) == 0;
        bool taken = ptest == wanted;
        if ((op & 0xf8) == 0x90) { if (taken) scsi.dsp = scsi.temp; else fetch(); return true; }
        if (taken) {
            int32_t dest = int32_t(fetch());
            if (dcmd & 0x00800000) { if (dest & 0x800000) dest |= int32_t(0xff000000); dest += int32_t(scsi.dsp); }
            if ((op & 0xf8) == 0x88) scsi.temp = scsi.dsp;
            scsi.dsp = uint32_t(dest);
        } else fetch();
    } else {
        fprintf(stderr, "53c810: unsupported SCRIPTS op %08x at %08x\n", dcmd, scsi.dsp - 4);
        scsi.halted = true;
        return false;
    }
    return !scsi.halted;
}

void Model3::real3d_dma(uint32_t src, uint32_t dst, uint32_t len, bool swap) {
    dma_words += len / 4;
    auto rd = [&](uint32_t addr) { uint32_t w = cpu.bus->r32(addr); return swap ? bswap32(w) : w; };
    switch (dst >> 24) {
    case 0x88: display_list_end(); break;
    case 0x8c: { uint32_t d = (dst & 0xffffff) / 4; for (uint32_t i = 0; i < len; i += 4, src += 4) if (d < real3d.culling_ram.size()) real3d.culling_ram[d++] = rd(src); break; }
    case 0x8e: { uint32_t d = (dst & 0xffffff) / 4; for (uint32_t i = 0; i < len; i += 4, src += 4) if (d < real3d.display_list_ram.size()) real3d.display_list_ram[d++] = rd(src); break; }
    case 0x90:
        if ((dst & 0xff) == 0)
            for (uint32_t i = 0; i < len; i += 12) {
                uint32_t addr = rd(src + i), header = rd(src + i + 4);
                if (addr < real3d.vrom_words) real3d.upload_texture(header, real3d.vrom + addr);
            }
        break;
    case 0x94:
        for (uint32_t i = 0; i < len; i += 4, src += 4)
            if (real3d.texture_fifo_pos < real3d.texture_fifo.size()) real3d.texture_fifo[real3d.texture_fifo_pos++] = rd(src);
        break;
    case 0x98: { uint32_t d = (dst & 0xffffff) / 4; for (uint32_t i = 0; i < len; i += 4, src += 4) if (d < real3d.polygon_ram.size()) real3d.polygon_ram[d++] = rd(src); break; }
    case 0x9c: break;
    default:
        if (log_budget) { log_budget--; fprintf(stderr, "real3d dma to %08x (%u bytes)\n", dst, len); }
        break;
    }
}

void Model3::display_list_end() {
    real3d.flush_texture_fifo();
    real3d.frames++;
    frame_3d_ready = true;
    if (on_3d_frame) on_3d_frame();
}

} // namespace m3
