// Scripted cabinet inputs for test runs (bass_headless --press, SegaBass --press).
//   FROM-UNTIL:NAME or FRAME:NAME (held 5 frames), comma separated. Names: coin start
//   cast select test service, left right up down reel reelback stickleft/right/up/down
//   (analog held full on the game's calibration), aN=HEX (analog channel N raw).
#pragma once
#include "../board/model3.h"
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

namespace m3 {

struct Press { uint64_t from, until; std::string name; };

inline std::vector<Press> parse_presses(const std::string& v) {
    std::vector<Press> out;
    size_t pos = 0;
    while (pos < v.size()) {
        size_t comma = v.find(',', pos); if (comma == std::string::npos) comma = v.size();
        std::string item = v.substr(pos, comma - pos);
        Press p{}; char name[32] = {};
        unsigned long long f0 = 0, f1 = 0;
        if (sscanf(item.c_str(), "%llu-%llu:%31s", &f0, &f1, name) == 3) { p.from = f0; p.until = f1; p.name = name; out.push_back(p); }
        else if (sscanf(item.c_str(), "%llu:%31s", &f0, name) == 2) { p.from = f0; p.until = f0 + 5; p.name = name; out.push_back(p); }
        pos = comma + 1;
    }
    return out;
}

// sets every input of the board for its current frame from the script
inline void apply_presses(Model3& b, const std::vector<Press>& presses) {
    b.inputs.in0 = 0xff; b.inputs.in1 = 0xff; b.inputs.in2 = 0xff;
    float rx = 0, ry = 0, reel = 0, sx = 0, sy = 0;
    for (auto& p : presses) {
        if (b.frame < p.from || b.frame > p.until) continue;
        if (p.name == "left") rx = -1; else if (p.name == "right") rx = 1;
        else if (p.name == "up") ry = -1; else if (p.name == "down") ry = 1;
        else if (p.name == "reel") reel = 1; else if (p.name == "reelback") reel = -1;
        else if (p.name == "stickleft") sx = -1; else if (p.name == "stickright") sx = 1;
        else if (p.name == "stickup") sy = -1; else if (p.name == "stickdown") sy = 1;
    }
    b.set_analog(rx, ry, reel, sx, sy); // on the game's calibration
    for (auto& p : presses) {
        if (b.frame < p.from || b.frame > p.until) continue;
        if (p.name == "coin") b.inputs.in0 &= ~0x01;
        else if (p.name == "test") b.inputs.in0 &= ~0x04;
        else if (p.name == "service") b.inputs.in0 &= ~0x08;
        else if (p.name == "start") b.inputs.in0 &= ~0x10;
        else if (p.name == "cast") b.inputs.in2 &= ~0x01;
        else if (p.name == "select") b.inputs.in2 &= ~0x02;
        else if (p.name.size() > 3 && p.name[0] == 'a' && p.name[2] == '=') // aN=HEX: channel N raw
            b.inputs.analog[(p.name[1] - '0') & 7] = uint8_t(strtol(p.name.c_str() + 3, nullptr, 16));
    }
}

} // namespace m3
