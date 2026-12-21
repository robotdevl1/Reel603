// Reel603's part of the core's headless tool (app::HeadlessGame, core
// headless.h): Get Bass's --press names (the cabinet's buttons and the
// rod, reel and stick on the game's own calibration). Our code (MIT).
#pragma once
#include "core/app/headless.h"

namespace reel {

class Headless : public app::HeadlessGame {
public:
    std::string usage() const override;
    bool press(m3::Model3&, const std::string& name) override;
    void inputs(m3::Model3&) override;
    ui::LogoBoard logo_board() override;
private:
    float rx = 0, ry = 0, reel = 0, sx = 0, sy = 0;   // this frame's presses
};

} // namespace reel
