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

// the game's own settings (its test menu's GAME and COIN ASSIGNMENTS;
// TECHNICAL 3c): each byte also in the second copy, 0x3A on
struct BassSettings {
    int country = 2;        // 0 Japan, 1 USA, 2 export, 3 Australia
    int difficulty = 2;     // 0 very easy .. 4 very hard
    int advertise = 1;      // attract mode sound: 0 off, 1 on
    int game_time = 3;      // 0-17: 1:00 + 10 s each
    int continue_time = 2;  // 0-17: the same
    int coin_setting = 27;  // 1-26 coin rates; 27 free play
    static constexpr int FREE_PLAY = 27;
};

inline void ee_set(m3::Eeprom93C46& e, int i, uint8_t v) {
    uint16_t& w = e.mem[i / 2];
    w = (i & 1) ? uint16_t((w & 0xff00) | v) : uint16_t((w & 0x00ff) | (v << 8));
}

enum { EE_COIN = 0x17, EE_COUNTRY = 0x18, EE_DIFFICULTY = 0x1e, EE_ADVERTISE = 0x20, EE_GAME_TIME = 0x22, EE_CONTINUE = 0x23 };

// false: the EEPROM holds none yet (blank: the game writes its own on its first boot)
inline bool get_settings(const m3::Eeprom93C46& e, BassSettings& g) {
    if (!ee_valid(e)) return false;
    g.country = ee_byte(e, EE_COUNTRY);
    g.difficulty = ee_byte(e, EE_DIFFICULTY);
    g.advertise = ee_byte(e, EE_ADVERTISE);
    g.game_time = ee_byte(e, EE_GAME_TIME);
    g.continue_time = ee_byte(e, EE_CONTINUE);
    g.coin_setting = ee_byte(e, EE_COIN);
    return true;
}

// what the game changed (its test menu) since `seen`, the EEPROM's settings as
// last looked at: those fields, if in range, put into `into`; the others there
// are left alone. Bits of the changed ones (the order of FIELDS), 0 for none
inline unsigned take_changes(const BassSettings& now, BassSettings& seen, BassSettings& into) {
    struct Field { int BassSettings::*m; int lo, hi; };
    static const Field FIELDS[] = {{&BassSettings::country, 0, 3}, {&BassSettings::difficulty, 0, 4}, {&BassSettings::advertise, 0, 1},
                                   {&BassSettings::game_time, 0, 17}, {&BassSettings::continue_time, 0, 17},
                                   {&BassSettings::coin_setting, 1, BassSettings::FREE_PLAY}};
    unsigned bits = 0, bit = 1;
    for (const Field& f : FIELDS) {
        const int v = now.*f.m;
        if (v != seen.*f.m && v >= f.lo && v <= f.hi) into.*f.m = v, bits |= bit;
        bit <<= 1;
    }
    seen = now;
    return bits;
}

// written with the CRC made again; false (nothing written) on a blank EEPROM
inline bool set_settings(m3::Eeprom93C46& e, const BassSettings& g) {
    if (!ee_valid(e)) return false;
    const int f[][2] = {{EE_COUNTRY, g.country}, {EE_DIFFICULTY, g.difficulty}, {EE_ADVERTISE, g.advertise},
                        {EE_GAME_TIME, g.game_time}, {EE_CONTINUE, g.continue_time}, {EE_COIN, g.coin_setting}};
    bool changed = false;
    for (auto& [at, v] : f) {
        changed |= ee_byte(e, at) != uint8_t(v) || ee_byte(e, at + 0x3a) != uint8_t(v);
        ee_set(e, at, uint8_t(v));
        ee_set(e, at + 0x3a, uint8_t(v));
    }
    if (!changed) return true;
    const uint16_t c = ee_crc(e, 0x0c, 0x3a);
    ee_set(e, 6, uint8_t(c >> 8));
    ee_set(e, 7, uint8_t(c));
    e.dirty = true;
    return true;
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
