// Get Bass's settings in the 93C46 EEPROM, as the game keeps them
// (TECHNICAL 3a, 3c): "M3SEGA", CRC-16/XMODEM at bytes 6-7 over bytes
// 0x0C-0x45; the analog inputs' calibration (low, centre, high) at
// 0x26-0x34 for the rod's Y and X, the reel, the stick's Y and X. Moved from
// the old board (src/board/model3.cpp). Our code (MIT).
#pragma once
#include "core/board/devices.h"
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace reel {

// the EEPROM as the game sees it: bytes, big-endian in each 16-bit word
inline uint8_t ee_byte(const m3::Eeprom93C46& e, int i) { uint16_t w = e.mem[i / 2]; return (i & 1) ? uint8_t(w) : uint8_t(w >> 8); }

inline uint16_t ee_crc(const m3::Eeprom93C46& e, int from, int n) {   // CRC-16/XMODEM, as the game's routine at 0x7F1B4
    uint16_t c = 0;
    for (int i = from; i < from + n; i++) {
        c ^= uint16_t(ee_byte(e, i) << 8);
        for (int k = 0; k < 8; k++) c = (c & 0x8000) ? uint16_t((c << 1) ^ 0x1021) : uint16_t(c << 1);
    }
    return c;
}

inline bool ee_valid(const m3::Eeprom93C46& e) {
    static const char sig[] = "M3SEGA";
    for (int i = 0; i < 6; i++) if (ee_byte(e, i) != uint8_t(sig[i])) return false;
    return ee_crc(e, 0x0c, 0x3a) == uint16_t(ee_byte(e, 6) << 8 | ee_byte(e, 7));
}

struct AnalogCal {
    uint8_t lo, mid, hi;
    // -1..1 (or 0..1 for the reel) placed on low..centre..high
    uint8_t at(float v) const {
        v = std::clamp(v, -1.0f, 1.0f);
        float r = v >= 0 ? float(mid) + v * float(hi - mid) : float(mid) + v * float(mid - lo);
        return uint8_t(std::clamp(int(std::lround(r)), 0, 255));
    }
};

// the calibration in the EEPROM, or the values the game writes into a blank one
inline void analog_cal(const m3::Eeprom93C46& e, AnalogCal out[5]) {
    static const AnalogCal factory[5] = {{0x7a, 0xb1, 0xe8}, {0x0c, 0x52, 0x98}, {0x06, 0x75, 0xe4}, {0x00, 0x80, 0xff}, {0x22, 0x85, 0xdf}};
    bool ok = ee_valid(e);
    for (int i = 0; i < 5; i++) {
        out[i] = factory[i];
        if (!ok) continue;
        AnalogCal c{ee_byte(e, 0x26 + 3 * i), ee_byte(e, 0x27 + 3 * i), ee_byte(e, 0x28 + 3 * i)};
        if (c.lo < c.mid && c.mid < c.hi) out[i] = c;   // ignore nonsense
    }
}

// the analog channels from positions: rod and stick -1..1 (right / down
// positive), reel 0..1 (winding in; negative winds it backwards)
inline void set_analog(const m3::Eeprom93C46& e, uint8_t analog[8], float rod_x, float rod_y, float reel, float stick_x, float stick_y) {
    AnalogCal c[5];
    analog_cal(e, c);
    analog[0] = c[0].at(rod_y);
    analog[1] = c[1].at(rod_x);
    analog[3] = c[2].at(reel);
    analog[4] = c[3].at(stick_y);
    analog[5] = c[4].at(stick_x);
}

} // namespace reel
