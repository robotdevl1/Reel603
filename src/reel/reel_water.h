// Settings > Water: Clear (ROADMAP 3 step 1; TECHNICAL 14 "Clear water").
// Arcade, the default, is the game's scene as it is: no object of this kind is
// set. Clear: seen from above, the lake's surface lets more through and takes
// less fog; under water the lake's fog thickens half as fast. Our code (MIT).
#pragma once
#include "core/video/scene_extras.h"

namespace reel {

struct ClearWater : m3::SceneExtras {
    void built(m3::Scene& s) const override;
};

} // namespace reel
