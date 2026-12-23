// Settings > Water: Clear and Enhanced (ROADMAP 3 steps 1-3; TECHNICAL 14 "Clear water",
// "Enhanced water").
// Arcade, the default, is the game's scene as it is, but for what may glow
// (Glow, all three have it). Clear: seen from above, the lake's surface lets more through and takes
// less fog, and the real bass are drawn under it (reel_bass.h); under water the
// lake's fog thickens half as fast. Enhanced: the same, but the surface seen from
// above is drawn by the core's water pass (m3::SceneWater): moving ripples, the
// reflection bent by them, glints. Our code (MIT).
#pragma once
#include "reel_bass.h"
#include "reel_shadow.h"
#include "core/video/scene_extras.h"
#include <memory>
#include <utility>

namespace reel {

// Settings > Bloom, in this game (TECHNICAL 14 "The look's settings"): the lake
// is self-lit and pale, so only its brightest streaks glow, and the 3D
// HUD (the timer, the lever, the lure's box) never does
// (and the boat's live shadows, whatever the water)
struct Glow : m3::SceneExtras {
    explicit Glow(int shadows) { boat.level = shadows; }
    void begin(uint32_t) const override { boat.begin(); }
    Car at_car_node(const CarNode& n, m3::SceneDraw& d) const override { boat.node(n, d); return Car::Walk; }
    void built(m3::Scene& s) const override;
    BoatShadow boat;
};

// one for each scene: it holds the fish of its frame
struct ClearWater : Glow {
    // game thread; seen: the same for every scene of the board
    ClearWater(const m3::Model3& b, std::shared_ptr<Bass::Seen> kept, bool enhanced_, int shadows);
    void begin(uint32_t n) const override { Glow::begin(n); bass.begin(); }
    void viewport_begin(int pri, float*) const override { bass.viewport(pri); }
    void viewport_end(m3::SceneDraw& d) const override { bass.viewport_done(d, *seen); }
    Car at_car_node(const CarNode&, m3::SceneDraw&) const override;
    void built(m3::Scene& s) const override;

private:
    void ripples(m3::Scene& s) const;
    bool enhanced;
    float time;       // the board's, seconds
    Bass bass;
    std::shared_ptr<Bass::Seen> seen;
};

} // namespace reel
