// The Model 3 Step 1.0 board as Sega Bass Fishing uses it (our code; the
// hardware as MAME 0.289's sega/model3.cpp models it, BSD-3-Clause,
// R. Belmont, Ville Linde). TECHNICAL.md 2-3.
#pragma once
#include "../cpu/ppc.h"
#include "devices.h"
#include "real3d.h"
#include "../sound/sound_board.h"
#include <cstdint>
#include <string>
#include <vector>
#include <functional>

namespace m3 {

struct Inputs {
    // active-low bytes as the board sees them (TECHNICAL.md 3a)
    uint8_t in0 = 0xff;   // coin1 0x01, coin2 0x02, test 0x04, service 0x08, start1 0x10, start2 0x20
    uint8_t in1 = 0xff;   // 0x20 = EEPROM data out (filled in), service B 0x40, test B 0x80
    uint8_t in2 = 0xff;   // cast 0x01, select 0x02
    uint8_t in3 = 0xff;
    uint8_t dsw = 0xff;
    // rod Y, rod X, -, reel, stick Y, stick X: at rest on the game's factory
    // calibration (EEPROM 0x26-0x34); set them with Model3::set_analog
    uint8_t analog[8] = {0xb1, 0x52, 0xff, 0x75, 0x80, 0x85, 0xff, 0xff};
};

// The analog calibration the game keeps in its EEPROM (bytes 0x26-0x34, low /
// centre / high per control; TECHNICAL.md 3a): the game measures each
// control against these, not against 0x80.
struct AnalogCal {
    uint8_t lo, mid, hi;
    // -1..1 (or 0..1 for the reel) placed on low..centre..high
    uint8_t at(float v) const;
};

// The game's own settings (its test menu's GAME ASSIGNMENTS), kept in the
// 93C46 EEPROM: "M3SEGA", CRC-16/XMODEM at bytes 6-7 over bytes 0x0C-0x45,
// the same 0x3A bytes again at 0x46. TECHNICAL.md 3c.
struct GameSettings {
    int difficulty = 2;     // 0 very easy .. 4 very hard
    int advertise = 1;      // attract mode sound: 0 off, 1 on
    int country = 0;        // 0 Japan, 1 USA, 2 export, 3 Australia
    int game_mode = 0;      // 0 normal, 1 event
    int game_time = 3;      // the test menu's GAME TIME choice
    int continue_time = 2;  // its CONTINUE TIME choice
    int tournament = 0;     // 0 off, 1 on
    int coin_setting = 1;   // COIN ASSIGNMENTS' setting number 1-27; 27 = free play
    static constexpr int FREE_PLAY = 27;
};

class Model3 : public ppc::Bus {
public:
    // timing (MAME: 16 MHz pixel clock, 656 x 424 total, 496 x 384 visible)
    static constexpr uint32_t CPU_HZ = 66000000;
    static constexpr int LINES = 424;
    static constexpr int VISIBLE_LINES = 384;
    static constexpr double FRAME_HZ = 16000000.0 / (656.0 * 424.0); // 57.52
    static constexpr uint32_t CYCLES_PER_LINE = 2706;                // 66 MHz / 24390 Hz

    ppc::Cpu cpu;
    Real3D real3d;
    Inputs inputs;
    Eeprom93C46 eeprom;
    Rtc72421 rtc;
    JtagTap tap;
    Io5649 io;

    std::vector<uint8_t> ram = std::vector<uint8_t>(0x800000);
    std::vector<uint8_t> crom;        // 8 MB, fixed window
    std::vector<uint8_t> crom_bank;   // 48 MB
    std::vector<uint8_t> backup = std::vector<uint8_t>(0x20000, 0xff);
    std::vector<uint8_t> vrom_bytes;  // little-endian words (data/vrom.bin)
    std::vector<uint32_t> vrom;       // MAME layout: 16M words, our data at 0x800000
    // tile generator memories, big-endian bytes as the CPU writes them
    std::vector<uint8_t> char_ram = std::vector<uint8_t>(0x100000);
    std::vector<uint8_t> tile_ram = std::vector<uint8_t>(0x8000);
    std::vector<uint8_t> palette_ram = std::vector<uint8_t>(0x20000);
    uint64_t vid_reg0 = 0;
    uint16_t layer_priority = 0;
    uint32_t layer_mod1 = 0, layer_mod2 = 0;
    uint64_t layer_scroll[2] = {};

    uint64_t frame = 0;
    int line = 0;
    bool log_io = false;

    bool load(const std::string& dir, std::string& err);
    // EEPROM and backup SRAM (save/eeprom.bin, save/backup.bin); call before reset()
    bool load_nvram(const std::string& dir);
    // the EEPROM's game settings: false when the EEPROM holds none yet
    // (blank: the game writes its defaults on its first boot)
    bool get_game_settings(GameSettings& g) const;
    bool set_game_settings(const GameSettings& g);
    // rod Y, rod X, reel, stick Y, stick X: from the EEPROM, or the game's
    // factory values while it holds none
    void analog_cal(AnalogCal out[5]) const;
    // the analog inputs from positions: rod and stick -1..1 (right / down
    // positive), reel 0..1 (winding in; negative winds it backwards)
    void set_analog(float rod_x, float rod_y, float reel, float stick_x, float stick_y);
    void save_nvram(const std::string& dir);
    bool frame_3d_ready = false;   // a display list ended since the flag was cleared
    void reset();
    // as switching the cabinet off and on: memories cleared (not the
    // EEPROM, backup RAM or ROMs), then reset()
    void power_on();
    void run_frame();               // one video frame (424 lines)
    // called when the Real3D's display list ends (a 3D frame is complete)
    std::function<void()> on_3d_frame;

    // the sound board (ours, beside the main board) and its output
    SoundBoard sound;
    bool sound_enabled = true;
    std::vector<int16_t> audio;      // stereo 44.1 kHz, filled by run_frame, drained by the app
    double sample_acc = 0;

    // ppc::Bus
    uint8_t  io_r8(uint32_t a) override;
    uint16_t io_r16(uint32_t a) override;
    uint32_t io_r32(uint32_t a) override;
    uint64_t io_r64(uint32_t a) override;
    void io_w8(uint32_t a, uint8_t v) override;
    void io_w16(uint32_t a, uint16_t v) override;
    void io_w32(uint32_t a, uint32_t v) override;
    void io_w64(uint32_t a, uint64_t v) override;

    uint8_t irq_enable_value() const { return irq_enable; }
    uint8_t irq_state_value() const { return irq_state; }
    // statistics for the headless tool
    uint64_t unknown_reads = 0, unknown_writes = 0;
    uint64_t scsi_runs = 0, dma_words = 0;

private:
    uint64_t read64(uint32_t a, uint64_t mask);
    void write64(uint32_t a, uint64_t data, uint64_t mask);
    void set_crom_bank(uint8_t v);
    void update_irq();
    void set_irq(uint8_t bits, bool on) { if (on) irq_state |= bits; else irq_state &= ~bits; update_irq(); }

    // IRQ controller
    uint8_t irq_enable = 0, irq_state = 0;
    bool scsi_irq = false;
    uint8_t crom_bank_reg = 0;
    // sound interface (UART)
    bool sound_irq_enable = false;
    uint64_t sound_timer_next = 0;
    // Real3D status toggling
    uint64_t real3d_status = 0;
    bool vblank = false;
    // MPC106
    uint32_t mpc_regs[0x40] = {};
    uint32_t pci_addr = 0;
    int pci_bus = 0, pci_device = 0, pci_function = 0, pci_reg = 0;
    uint32_t pci_get();
    void pci_set(uint32_t v);
    // 53C810 (only what the Real3D DMA uses)
    struct Scsi {
        uint8_t regs[0x60] = {};
        uint32_t dsp = 0, dsps = 0, temp = 0, dsa = 0;
        uint8_t istat = 0, dstat = 0, dmode = 0, dcntl = 0, dien = 0;
        bool halted = true;
    } scsi;
    uint8_t scsi_r(int reg);
    void scsi_w(int reg, uint8_t v);
    void scsi_exec();
    bool scsi_step();   // one SCRIPTS instruction; false when halted
    void real3d_dma(uint32_t src, uint32_t dst, uint32_t len, bool swap);
    void display_list_end();
};

} // namespace m3
