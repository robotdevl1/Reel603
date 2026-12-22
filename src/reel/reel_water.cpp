// Clear water (see reel_water.h). Our code (MIT).
#include "reel_water.h"
#include "core/video/scene.h"
#include <algorithm>
#include <cmath>
#include <iterator>
#include <vector>

namespace reel {

namespace {
constexpr float SURFACE_ALPHA = 0.6f;    // of the game's 18/32
constexpr float SURFACE_FOG = 0.5f;      // on the surface seen from above (density and start)
constexpr float UNDER_FOG = 0.5f;        // the fog's density under water; its start, which rises with the depth, is kept

// the fish shapes seen from above: flat dark cut-outs under the surface.
// Drawn as SHAPE_COPIES faint copies spread over a small disc (a blur with no
// shader of its own), wider apart and fainter the deeper the fish.
constexpr uint32_t SHAPE_TEX = 0x10571c;
constexpr float SHAPE_DEEP = 80.0f;                           // from this depth on (the game's units) no softer
constexpr float SHAPE_BLUR_TOP = 1.0f, SHAPE_BLUR_DEEP = 2.8f; // the disc's radius (a shape is ~100 long)
constexpr float SHAPE_SEEN_TOP = 0.85f, SHAPE_SEEN_DEEP = 0.45f; // how much of the water behind it hides
constexpr float SHAPE_AT[][2] = {{0, 0}, {0.5f, 0}, {0, 0.5f}, {-0.5f, 0}, {0, -0.5f},
                                 {0.7f, 0.7f}, {-0.7f, 0.7f}, {-0.7f, -0.7f}, {0.7f, -0.7f}};
constexpr uint32_t SHAPE_COPIES = uint32_t(std::size(SHAPE_AT));
// towards its underside a shape thins out: whole down to FADE_FROM of its
// height, SHAPE_BELLY of itself at the bottom, in level bands
constexpr uint32_t SHAPE_BANDS = 16;
constexpr float SHAPE_FADE_FROM = 0.3f, SHAPE_BELLY = 0.3f;
constexpr float SHAPE_LEAST = 0.05f;   // a copy fainter than this loses its edges (the shader drops alpha under 1/32): fewer copies then

constexpr float SHAPE_NEARER = 60.0f;                         // see soften_shapes

// the water's texture: the surface's two meshes and the lake's floor
// (tex0's place, size and format; not its page)
bool water_texture(const m3::SceneVertex& t) { return (t.tex0 & 0xfffff) == 0x9230; }
// of these the surface alone takes no light (flags bit 28)
bool surface(const m3::SceneVertex& t) { return water_texture(t) && !(t.flags & (1u << 28)); }

// The fish shapes softened. They go from the opaque triangles to the end of
// the surface's viewport's see-through ones, which is drawn first: the
// surface still lies over them.
void soften_shapes(m3::Scene& s, size_t surface_vp, const m3::SceneVertex& top) {
    const float* n = top.normal;   // the surface's, towards the eye (the view space's origin)
    const float level = n[0] * top.pos[0] + n[1] * top.pos[1] + n[2] * top.pos[2];
    std::vector<m3::SceneVertex> soft;
    const uint32_t at = s.viewports[surface_vp].first_alpha + s.viewports[surface_vp].alpha_count;
    std::vector<m3::SceneInstance*> moved;
    for (auto& in : s.instances) {
        if (in.opaque_count != 6 || in.alpha_count) continue;   // (one quad: corners 0, 1, 2, 5)
        auto* v = &s.opaque[in.first_opaque];
        if (v->tex0 != SHAPE_TEX) continue;
        const float depth = level - (n[0] * in.m[3][0] + n[1] * in.m[3][1] + n[2] * in.m[3][2]);
        const float k = std::clamp(depth / SHAPE_DEEP, 0.0f, 1.0f);
        // moved nearer along the lines of sight (the same place on the
        // screen): the mirrored bank, which is not really there, would cut
        // a shape swimming close to it along a hard line
        const float w = -in.m[3][2];
        const float near = w > 4 * SHAPE_NEARER ? 1.0f - SHAPE_NEARER / w : 1.0f;
        const float r = SHAPE_BLUR_TOP + (SHAPE_BLUR_DEEP - SHAPE_BLUR_TOP) * k;
        const float seen = SHAPE_SEEN_TOP + (SHAPE_SEEN_DEEP - SHAPE_SEEN_TOP) * k;
        in.first_alpha = at + uint32_t(soft.size());   // (its own, for the motion smoothing)
        moved.push_back(&in);
        // its two upright sides, each from the top down (the view's y is down)
        const m3::SceneVertex side[2][2] = {{v[0], v[1]}, {v[5], v[2]}};
        const bool turned = v[0].pos[1] > v[1].pos[1];   // corner 0 at the bottom
        auto corner = [&](int which, float h) {
            const auto &p = side[which][turned], &q = side[which][!turned];
            auto t = p;
            for (int j = 0; j < 3; j++) t.pos[j] += (q.pos[j] - p.pos[j]) * h;
            for (int j = 0; j < 2; j++) t.uv[j] += (q.uv[j] - p.uv[j]) * h;
            // see-through by the texture's alpha, not cut out by it; no fog (its own viewport has none on it)
            t.flags = (t.flags & ~(8u | 0x1f00u | 1u << 29)) | 32u | 64u;
            return t;
        };
        for (uint32_t b = 0; b < SHAPE_BANDS; b++) {
            const float h0 = float(b) / SHAPE_BANDS, h1 = float(b + 1) / SHAPE_BANDS;
            float f = std::clamp(((h0 + h1) * 0.5f - SHAPE_FADE_FROM) / (1.0f - SHAPE_FADE_FROM), 0.0f, 1.0f);
            f = f * f * (3.0f - 2.0f * f);
            const float hide = seen * (1.0f - (1.0f - SHAPE_BELLY) * f);
            // each copy's alpha: all of them over each other hide `hide`
            auto each = [&](uint32_t copies) { return 1.0f - std::pow(1.0f - hide, 1.0f / float(copies)); };
            const bool few = each(SHAPE_COPIES) < SHAPE_LEAST;   // the middle and the outer four
            const uint32_t a = uint32_t(std::lround(255.0f * each(few ? 5 : SHAPE_COPIES)));
            const m3::SceneVertex c[4] = {corner(0, h0), corner(0, h1), corner(1, h1), corner(1, h0)};
            for (uint32_t o = 0; o < SHAPE_COPIES; o++) {
                if (few && o >= 1 && o <= 4) continue;
                for (int i : {0, 1, 2, 0, 2, 3}) {
                    auto t = c[i];
                    t.pos[0] += SHAPE_AT[o][0] * r;
                    t.pos[1] += SHAPE_AT[o][1] * r;
                    for (float& p : t.pos) p *= near;
                    t.color = (t.color & 0xffffff) | a << 24;
                    soft.push_back(t);
                }
            }
        }
        in.alpha_count = at + uint32_t(soft.size()) - in.first_alpha;
        for (uint32_t i = 1; i < in.opaque_count; i++) std::copy(v->pos, v->pos + 3, v[i].pos);   // nothing left of the cut-out
    }
    if (soft.empty()) return;
    s.alpha.insert(s.alpha.begin() + at, soft.begin(), soft.end());
    const uint32_t more = uint32_t(soft.size());
    s.viewports[surface_vp].alpha_count += more;
    for (size_t i = surface_vp + 1; i < s.viewports.size(); i++) s.viewports[i].first_alpha += more;
    for (auto& in : s.instances)
        if (in.first_alpha >= at && std::find(moved.begin(), moved.end(), &in) == moved.end()) in.first_alpha += more;
}
} // namespace

void ClearWater::built(m3::Scene& s) const {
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
    size_t surface_vp = s.viewports.size();
    m3::SceneVertex top{};
    for (auto& v : s.viewports) {
        bool any = false;
        for (uint32_t k = 0; k < v.alpha_count; k++) {
            auto& t = s.alpha[v.first_alpha + k];
            if (!surface(t)) continue;
            if (!any) { surface_vp = size_t(&v - s.viewports.data()); top = t; }
            any = true;
            t.color = (t.color & 0xffffff) | uint32_t(float(t.color >> 24) * SURFACE_ALPHA) << 24;
        }
        if (any) { v.fog_density *= SURFACE_FOG; v.fog_start *= SURFACE_FOG; }
    }
    if (surface_vp < s.viewports.size()) soften_shapes(s, surface_vp, top);
}

} // namespace reel
