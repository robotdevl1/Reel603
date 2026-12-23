// Reel603's part of the core's headless tool (reel_headless.h). Our code (MIT).
#include "reel_headless.h"
#include "bass_eeprom.h"
#include "core/board/model3.h"
#include "core/ui/logo.h"
#include "reel_look.h"
#include "reel_water.h"
#include "core/video/scene.h"

namespace reel {

std::string Headless::usage() const {
    return "Get Bass's --press names: cast (IN2 bit 0), select (IN2 bit 1); left right up down (the rod),\n"
           "  reel reelback, stickleft stickright stickup stickdown (on the game's calibration)\n"
           "  --water arcade|clear|enhanced: Settings' Water\n"
           "  --shadows arcade|live|high: Settings' Shadows\n";
}

bool Headless::press(m3::Model3& b, const std::string& n) {
    if (n == "cast") b.inputs.in2 &= ~0x01;
    else if (n == "select") b.inputs.in2 &= ~0x02;
    else if (n == "left") rx = -1; else if (n == "right") rx = 1;
    else if (n == "up") ry = -1; else if (n == "down") ry = 1;
    else if (n == "reel") reel = 1; else if (n == "reelback") reel = -1;
    else if (n == "stickleft") sx = -1; else if (n == "stickright") sx = 1;
    else if (n == "stickup") sy = -1; else if (n == "stickdown") sy = 1;
    else return false;
    return true;
}

void Headless::inputs(m3::Model3& b) {
    // every frame, as the cabinet: the controls at rest sit on the game's centre values
    set_analog(b.eeprom, b.inputs.analog, rx, ry, reel, sx, sy);
    // the channels Get Bass has no control on: MAME's AN2, AN6, AN7 (unused, active low)
    b.inputs.analog[2] = b.inputs.analog[6] = b.inputs.analog[7] = 0xff;
    rx = ry = reel = sx = sy = 0;
}

bool Headless::arg(const std::string& a, const std::function<std::string()>& next) {
    if (a == "--shadows") {
        const std::string w = next();
        shadows = w == "high" ? 2 : w == "live" ? 1 : 0;
        return true;
    }
    if (a != "--water") return false;
    const std::string w = next();
    water = w == "enhanced" ? 2 : w == "clear" ? 1 : 0;
    return true;
}

void Headless::scene(m3::Model3& b, m3::Scene& s) {
    if (water) s.extras = std::make_shared<ClearWater>(b, bass_seen, water == 2, shadows);
    else s.extras = std::make_shared<Glow>(shadows);
}

ui::LogoBoard Headless::logo_board() { return reel::logo_board(); }

} // namespace reel
