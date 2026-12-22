// Clear water (see reel_water.h). Our code (MIT).
#include "reel_water.h"
#include "core/video/scene.h"
#include <algorithm>
#include <iterator>

namespace reel {

namespace {
constexpr float SURFACE_ALPHA = 0.6f;    // of the game's 18/32
constexpr float SURFACE_FOG = 0.5f;      // on the surface seen from above (density and start)
constexpr float UNDER_FOG = 0.5f;        // the fog's density under water; its start, which rises with the depth, is kept

// the water's texture: the surface's two meshes and the lake's floor
// (tex0's place, size and format; not its page)
bool water_texture(const m3::SceneVertex& t) { return (t.tex0 & 0xfffff) == 0x9230; }
// of these the surface alone takes no light (flags bit 28)
bool surface(const m3::SceneVertex& t) { return water_texture(t) && !(t.flags & (1u << 28)); }
} // namespace

m3::SceneExtras::Car ClearWater::at_car_node(const CarNode& n, m3::SceneDraw&) const {
    return bass.node(n, *seen) ? Car::Hide : Car::Walk;
}

void ClearWater::built(m3::Scene& s) const {
    bass.own_viewport(s);
    // the opaque surface faces down (culled from above): any of it left
    // means the eye is under water
    const m3::SceneViewport* under = nullptr;
    for (const auto& v : s.viewports) {
        for (uint32_t k = 0; k < v.opaque_count && !under; k += 3)
            if (surface(s.opaque[v.first_opaque + k])) under = &v;
        if (under) break;
    }
    if (under) {   // every viewport in the lake's fog: the lake, the fish, the lure and line
        float lake[3];
        std::copy(std::begin(under->fog), std::end(under->fog), lake);
        for (auto& v : s.viewports)
            if (std::equal(lake, lake + 3, v.fog)) v.fog_density *= UNDER_FOG;
        return;
    }
    for (auto& v : s.viewports) {
        bool any = false;
        for (uint32_t k = 0; k < v.alpha_count; k++) {
            auto& t = s.alpha[v.first_alpha + k];
            if (!surface(t)) continue;
            any = true;
            t.color = (t.color & 0xffffff) | uint32_t(float(t.color >> 24) * SURFACE_ALPHA) << 24;
        }
        if (any) { v.fog_density *= SURFACE_FOG; v.fog_start *= SURFACE_FOG; }
    }
}

} // namespace reel
