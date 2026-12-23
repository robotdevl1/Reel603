// The live shadows on the boat (see reel_shadow.h). Our code (MIT).
#include "reel_shadow.h"
#include "core/video/scene.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>

namespace reel {

namespace {
constexpr uint32_t DECK_NODE = 0x049a6e;   // what the display list's node for the deck and its fittings (0x049a78) points at

constexpr float UNIT = 100.0f;       // the game's units in a metre, about (the angler is ~190 high)
constexpr float BIAS = 0.03f;        // the boat takes its own shadows: nothing nearer than this casts (metres)
constexpr float DARK = 0.85f;        // of the sun's share of the deck's light
constexpr float MOST = 0.6f;
constexpr float LOW_SUN = 0.3f;      // a sun lower than this lights the boat's sides, not its deck: the share as if so high
constexpr float LEAST = 6.0f;         // the map's least width (metres): the boat is ~650 units long
// the dark right under each shoe, whatever the sun (the shoes stood as if above the deck)
constexpr float CONTACT = 0.7f, SOFT = 0.22f;    // how dark; its edge, metres (in units from 10 units inside the patch to 8 outside)
constexpr float WIDER = 5.0f, GAP = 3.8f;        // the patch about the shoe; the deck under its sole (measured: all views)
constexpr float SHOE = 60.0f, LEVEL = 6.0f;      // a shoe is no longer than this, and its sole within this of the lowest
constexpr float RANGE = 3000.0f;     // gone at this depth

// what stands on the boat: all of it within the boat's own length and width, this much wider,
// and not higher than this above the deck model's middle
// (the hull reaches lower: LOW; so does no fish, which has its middle at least 12 under the surface)
constexpr float ROUND = 40.0f, HIGH = 330.0f, LOW = -250.0f;
} // namespace

void BoatShadow::node(const m3::SceneExtras::CarNode& n, m3::SceneDraw& d) const {
    if (level && deck == NONE && (n.child & 0xffffff) == DECK_NODE) deck = uint32_t(d.scene().instances.size());
}

void BoatShadow::built(m3::Scene& s) const {
    s.shadow.level = level;
    if (!level || deck >= s.instances.size()) return;
    const m3::SceneInstance boat = s.instances[deck];
    if (!boat.opaque_count || boat.viewport >= s.viewports.size()) return;
    const m3::SceneViewport& v = s.viewports[boat.viewport];
    // the boat's own frame (its matrix only turns and moves): x across, y up, z along
    auto in_boat = [&](const float* p, float* q) {
        for (int a = 0; a < 3; a++) {
            q[a] = 0;
            for (int j = 0; j < 3; j++) q[a] += (p[j] - boat.m[3][j]) * boat.m[a][j];
        }
    };
    float lo[3] = {1e30f, 1e30f, 1e30f}, hi[3] = {-1e30f, -1e30f, -1e30f};
    for (uint32_t k = boat.first_opaque; k < boat.first_opaque + boat.opaque_count; k++) {
        float q[3];
        in_boat(s.opaque[k].pos, q);
        for (int a = 0; a < 3; a++) { lo[a] = std::min(lo[a], q[a]); hi[a] = std::max(hi[a], q[a]); }
    }
    for (int a = 0; a < 3; a += 2) { lo[a] -= ROUND; hi[a] += ROUND; }
    hi[1] = HIGH;
    lo[1] = LOW;
    uint32_t models = 0;
    std::vector<m3::SceneShadow::Foot> low;   // the angler's small upright models, each a patch under it
    for (m3::SceneInstance& in : s.instances) {
        // (the angler has a viewport of their own, with another light: the same eye, the same priority)
        if (!in.opaque_count || in.viewport >= s.viewports.size() || s.viewports[in.viewport].priority != v.priority) continue;
        bool on = s.opaque[in.first_opaque].flags & (1u << 28);   // lit
        for (uint32_t k = in.first_opaque; k < in.first_opaque + in.opaque_count && on; k++) {
            float q[3];
            in_boat(s.opaque[k].pos, q);
            for (int a = 0; a < 3; a++) on = on && q[a] >= lo[a] && q[a] <= hi[a];
        }
        if (!on) continue;
        s.mark_caster(in, in.viewport == boat.viewport);   // (the angler takes none: lit from elsewhere, and their joints would show)
        models++;
        // upright, and not of the boat's viewport: may be a shoe
        const float up = in.m[1][0] * boat.m[1][0] + in.m[1][1] * boat.m[1][1] + in.m[1][2] * boat.m[1][2];
        if (in.viewport == boat.viewport || up < 0.9f) continue;
        float a0[3] = {1e30f, 1e30f, 1e30f}, a1[3] = {-1e30f, -1e30f, -1e30f};   // its box along its own axes
        for (uint32_t k = in.first_opaque; k < in.first_opaque + in.opaque_count; k++)
            for (int a = 0; a < 3; a++) {
                float q = 0;
                for (int j = 0; j < 3; j++) q += (s.opaque[k].pos[j] - in.m[3][j]) * in.m[a][j];
                a0[a] = std::min(a0[a], q); a1[a] = std::max(a1[a], q);
            }
        if (a1[0] - a0[0] > SHOE || a1[2] - a0[2] > SHOE) continue;
        float sole[3];
        for (int j = 0; j < 3; j++) sole[j] = in.m[3][j] + 0.5f * (a0[0] + a1[0]) * in.m[0][j] + a0[1] * in.m[1][j] + 0.5f * (a0[2] + a1[2]) * in.m[2][j];
        m3::SceneShadow::Foot f{};
        in_boat(sole, f.at);
        f.at[1] -= GAP;
        for (int a = 0; a < 3; a++)
            for (int j = 0; j < 3; j++) { f.side[a] += in.m[0][j] * boat.m[a][j]; f.along[a] += in.m[2][j] * boat.m[a][j]; }
        f.half[0] = 0.5f * (a1[0] - a0[0]) + WIDER;
        f.half[1] = 0.5f * (a1[2] - a0[2]) + WIDER;
        f.soft = SOFT;
        low.push_back(f);
    }
    static const bool print = getenv("REEL_PRINT_SHADOW") != nullptr;   // debug
    if (print) fprintf(stderr, "boat: %u casters, x %.0f..%.0f y %.0f..%.0f z %.0f..%.0f\n", models, lo[0], hi[0], lo[1], hi[1], lo[2], hi[2]);
    m3::SceneShadow& w = s.shadow;
    float lowest = 1e30f;
    for (const auto& f : low) lowest = std::min(lowest, f.at[1]);
    w.feet.clear();
    for (const auto& f : low) {
        if (f.at[1] > lowest + LEVEL) continue;
        w.feet.push_back(f);
        if (print) fprintf(stderr, "boat: a shoe at %.0f %.0f %.0f, %.0f x %.0f\n", f.at[0], f.at[1], f.at[2], 2 * f.half[0], 2 * f.half[1]);
    }
    w.contact = CONTACT;
    w.self_lit = false;   // (the lake)
    for (int a = 0; a < 4; a++) for (int j = 0; j < 3; j++) w.world[a][j] = boat.m[a][j];
    for (int a = 0; a < 3; a++) {
        w.sun[a] = 0;
        for (int j = 0; j < 3; j++) w.sun[a] += v.sun[j] * boat.m[a][j];
    }
    const float direct = std::max(w.sun[1], LOW_SUN) * v.sun_intensity;
    w.strength = direct > 0 ? std::min(MOST, DARK * direct / (direct + v.ambient)) : 0.0f;
    w.range = RANGE;
    w.unit = UNIT;
    w.least = LEAST;
    w.bias = BIAS;
    w.below = 2;   // (the 3D HUD's viewport, 2, has another frustum)
    w.on = models > 0;
}

} // namespace reel
