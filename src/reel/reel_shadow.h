// Settings > Shadows: Live and Live, high (TECHNICAL 14 "Live shadows").
// The angler, and all that stands on the boat, cast their shapes on the boat
// from the sun its viewport has (the core's Scene::shadow). The lake takes
// none: its picture is a reflection. Our code (MIT).
#pragma once
#include "core/video/scene_extras.h"
#include <cstdint>

namespace reel {

struct BoatShadow {
    int level = 0;   // 0 off (the arcade's: none), 1 live, 2 live, high

    // the scene walk (one thread, one walk at a time)
    void begin() const { deck = NONE; }
    void node(const m3::SceneExtras::CarNode& n, m3::SceneDraw& d) const;
    void built(m3::Scene& s) const;

private:
    static constexpr uint32_t NONE = 0xffffffff;
    mutable uint32_t deck = NONE;   // the deck's place in Scene::instances
};

} // namespace reel
