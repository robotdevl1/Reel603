// Clear water (see reel_water.h). Our code (MIT).
#include "reel_water.h"
#include "core/video/scene.h"
#include "core/board/model3.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <iterator>

namespace reel {

namespace {
constexpr float SURFACE_ALPHA = 0.6f;    // of the game's 18/32
constexpr float SURFACE_FOG = 0.5f;      // on the surface seen from above (density and start)
constexpr float UNDER_FOG = 0.5f;        // the fog's density under water; its start, which rises with the depth, is kept

// Enhanced: the ripples (lengths in the lake's units: a bass is about 50 long)
constexpr float WAVE = 260.0f, SLOPE = 0.16f, SPEED = 9.0f;
constexpr float REFLECT_DOWN = 0.35f, REFLECT_FAR = 0.95f;   // reflected looking down, and along the water
constexpr float FISH = 0.75f;                                // how strongly the bass show
constexpr float GLINT = 0.8f;
constexpr float BODY[3] = {0.13f, 0.34f, 0.40f};             // the water's own colour
constexpr float GLOW_FROM = 0.85f;       // bloom: the luma from which the water glows (the core's own: 0.75)
constexpr int HUD = 2;                   // the viewport priority of the 3D HUD
constexpr float TEXTURE = 0.35f;                             // the game's surface texture in it

// the water's texture: the surface's two meshes and the lake's floor
// (tex0's place, size and format; not its page)
bool water_texture(const m3::SceneVertex& t) { return (t.tex0 & 0xfffff) == 0x9230; }
// of these the surface alone takes no light (flags bit 28)
bool surface(const m3::SceneVertex& t) { return water_texture(t) && !(t.flags & (1u << 28)); }
} // namespace

ClearWater::ClearWater(const m3::Model3& b, std::shared_ptr<Bass::Seen> kept, bool enhanced_, int shadows)
    : Glow(shadows), enhanced(enhanced_), time(float(std::fmod(double(b.frame) / m3::Model3::FRAME_HZ, 14400.0))), seen(std::move(kept)) {
    bass.read(b);
}

// the surface seen from above given to the water pass: its place on the lake
// by its model's matrix (one flat model at height 0), the sun of its viewport's world
void ClearWater::ripples(m3::Scene& s) const {
    m3::SceneWater& w = s.water;
    for (const auto& in : s.instances) {
        if (!in.alpha_count || !surface(s.alpha[in.first_alpha]) || (s.alpha[in.first_alpha].flags & (1u << 5)) == 0) continue;
        auto unit = [](const float* a, float* o) {
            const float l = std::sqrt(a[0] * a[0] + a[1] * a[1] + a[2] * a[2]);
            for (int i = 0; i < 3; i++) o[i] = l > 0 ? a[i] / l : 0;
        };
        unit(in.m[0], w.axis_x); unit(in.m[1], w.up); unit(in.m[2], w.axis_z);
        if (w.up[0] * in.m[3][0] + w.up[1] * in.m[3][1] + w.up[2] * in.m[3][2] > 0)   // away from the water: towards the eye
            for (float& v : w.up) v = -v;
        for (uint32_t k = in.first_alpha; k < in.first_alpha + in.alpha_count; k++) {
            auto& t = s.alpha[k];
            t.flags |= m3::WATER_SURFACE;
            float d[3], x = 0, z = 0;
            for (int i = 0; i < 3; i++) d[i] = t.pos[i] - in.m[3][i];
            for (int i = 0; i < 3; i++) { x += d[i] * w.axis_x[i]; z += d[i] * w.axis_z[i]; }
            t.probe[0] = x; t.probe[1] = z;
        }
        w.on = true;
    }
    if (!w.on) return;
    // what the game draws after the surface (the marker, the lure, its fish,
    // the angler) is in or before the water, no part of the mirrored world
    bool after = false;
    for (const auto& v : s.viewports) {
        if (v.priority != 1) continue;
        if (after) for (uint32_t k = v.first_opaque; k < v.first_opaque + v.opaque_count; k++) s.opaque[k].flags |= m3::WATER_UNDER;
        for (uint32_t k = v.first_alpha; k < v.first_alpha + v.alpha_count && !after; k += 3) after = s.alpha[k].flags & m3::WATER_SURFACE;
    }
    // the game lights the world from behind the player, where no ripple would
    // glint: the glints' sun stands opposite, as high
    const float* sun = nullptr;
    for (const auto& v : s.viewports) if (v.priority == 1) { sun = v.sun; break; }
    const float up = sun ? sun[0] * w.up[0] + sun[1] * w.up[1] + sun[2] * w.up[2] : 0;
    for (int i = 0; i < 3; i++) w.sun[i] = sun ? 2 * up * w.up[i] - sun[i] : w.up[i];
    w.time = time;
    w.wave = WAVE; w.slope = SLOPE; w.speed = SPEED;
    w.reflect_down = REFLECT_DOWN; w.reflect_far = REFLECT_FAR;
    w.under = FISH; w.glint = GLINT; w.texture = TEXTURE;
    std::copy(BODY, BODY + 3, w.body);
    static const char* tune = getenv("REEL_WATER");   // debug: slope,speed,reflected looking down,glint
    if (tune) sscanf(tune, "%f,%f,%f,%f", &w.slope, &w.speed, &w.reflect_down, &w.glint);
}

m3::SceneExtras::Car ClearWater::at_car_node(const CarNode& n, m3::SceneDraw& d) const {
    boat.node(n, d);
    return bass.node(n, *seen) ? Car::Hide : Car::Walk;
}

void Glow::built(m3::Scene& s) const {
    for (auto& v : s.viewports) v.glow_self = v.priority >= HUD ? -1.0f : GLOW_FROM;
    boat.built(s);
}

void ClearWater::built(m3::Scene& s) const {
    bass.own_viewport(s, enhanced);
    Glow::built(s);   // (the bass's viewport too)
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
            if (!enhanced) t.flags |= m3::WATER_SURFACE;   // the bass's fins (soft texels) show under it (core's TECHNICAL 5 "solid texels under glass")
            t.color = (t.color & 0xffffff) | uint32_t(float(t.color >> 24) * SURFACE_ALPHA) << 24;
        }
        if (any) { v.fog_density *= SURFACE_FOG; v.fog_start *= SURFACE_FOG; }
    }
    if (enhanced) ripples(s);
}

} // namespace reel
