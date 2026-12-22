// Settings > Water: Clear (ROADMAP 3 step 1; TECHNICAL 14 "Clear water").
// Arcade, the default, is the game's scene as it is: no object of this kind is
// set. Clear: seen from above, the lake's surface lets more through and takes
// less fog, and the real bass are drawn under it (reel_bass.h); under water the
// lake's fog thickens half as fast. Our code (MIT).
#pragma once
#include "reel_bass.h"
#include "core/video/scene_extras.h"
#include <memory>
#include <utility>

namespace reel {

// one for each scene: it holds the fish of its frame
struct ClearWater : m3::SceneExtras {
    // game thread; seen: the same for every scene of the board
    ClearWater(const m3::Model3& b, std::shared_ptr<Bass::Seen> kept) : seen(std::move(kept)) { bass.read(b); }
    void begin(uint32_t) const override { bass.begin(); }
    void viewport_begin(int pri, float*) const override { bass.viewport(pri); }
    void viewport_end(m3::SceneDraw& d) const override { bass.viewport_done(d, *seen); }
    Car at_car_node(const CarNode&, m3::SceneDraw&) const override;
    void built(m3::Scene& s) const override;

private:
    Bass bass;
    std::shared_ptr<Bass::Seen> seen;
};

} // namespace reel
