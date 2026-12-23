// Reel603's part of the core's headless tool (app::HeadlessGame, core
// headless.h): Get Bass's --press names (the cabinet's buttons and the
// rod, reel and stick on the game's own calibration). Our code (MIT).
#pragma once
#include "reel_bass.h"
#include <memory>
#include "core/app/headless.h"

namespace reel {

class Headless : public app::HeadlessGame {
public:
    std::string usage() const override;
    bool press(m3::Model3&, const std::string& name) override;
    void inputs(m3::Model3&) override;
    bool arg(const std::string&, const std::function<std::string()>&) override;
    void scene(m3::Model3&, m3::Scene&) override;
    void from_3d(m3::Model3& b, m3::Scene& s) override { scene(b, s); }
    ui::LogoBoard logo_board() override;
private:
    int shadows = 0;                                  // --shadows: 0 arcade (none), 1 live, 2 live, high
    int water = 0;                                    // --water: 0 arcade, 1 clear, 2 enhanced
    std::shared_ptr<Bass::Seen> bass_seen = std::make_shared<Bass::Seen>();
    float rx = 0, ry = 0, reel = 0, sx = 0, sy = 0;   // this frame's presses
};

} // namespace reel
