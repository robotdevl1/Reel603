// The real bass under the surface (see reel_bass.h). Our code (MIT).
#include "reel_bass.h"
#include "core/board/model3.h"
#include "core/video/scene.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace reel {

namespace {
constexpr float TURN = 6.2831853f;

// how they look
constexpr float SIZE = 1.5f;                          // of the game's own (user, 2026-12-22; the shapes were ~2.5)
constexpr float VEIL_TOP = 0.25f, VEIL_DEEP = 0.7f;   // the water's colour over a fish, at the surface and at DEEP
constexpr float DEEP = 150.0f;                        // about the lake's bed (the game's units; a bass is ~43 long)
constexpr float HIGHEST = 8.0f * SIZE;                // its middle at least so far under (its back is ~8 above that)
constexpr float WATER[3] = {0.20f, 0.31f, 0.40f};
constexpr float BEAT = TURN / 50.0f;                  // the tail's, a frame

constexpr uint64_t SHAPES_LAST = 180;                 // frames after the last shape that it is still the cast view
constexpr float NEARER = 60.0f;                       // see viewport_done

// the table (main RAM): records of 0x39c bytes, the position first (y up, the
// surface at 0); before it the addresses of the second record's and the last's link
constexpr uint32_t TABLE = 0x13a044, RECORD = 0x39c, LINKS = TABLE - 0x4c, SECOND = TABLE + 0x32c;
constexpr uint32_t MOST = 32;

constexpr uint32_t SHAPE_NODE = 0x049a3c;

// the far model of a bass: culling nodes of fixed address, each at a place
// (back, up, side from the head's middle) and turned. Measured from the
// game's own underwater view with the body straight. `joint`: the part
// swings with the body behind that joint
struct Part { uint32_t node; float at[3]; float rows[3][3]; int joint; };
#define STRAIGHT {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}
constexpr Part PARTS[] = {
    {0x04fbfa, {0, 0, 0}, {{0, 0, 1}, {0, 1, 0}, {-1, 0, 0}}, 0},                  // the head and the front
    {0x04b6f2, {-2.7f, 2.0f, 1.76f}, {{1, 0, 0}, {0, .98f, .19f}, {0, -.19f, .98f}}, 0},      // the eyes
    {0x04ca70, {-2.7f, 2.0f, -1.76f}, {{-.19f, 0, -.98f}, {-.18f, .98f, .03f}, {.96f, .18f, -.19f}}, 0},
    {0x04ce76, {9.4f, -3.2f, 4.5f}, {{.98f, .19f, .1f}, {-.19f, .98f, -.1f}, {-.11f, .08f, .99f}}, 0},   // the fins
    {0x04ce80, {9.4f, -3.2f, -4.6f}, {{.98f, .19f, -.09f}, {-.18f, .98f, .1f}, {.11f, -.08f, .99f}}, 0},
    {0x04ce62, {9.1f, -7.25f, 1.1f}, {{.75f, -.53f, .4f}, {.58f, .82f, 0}, {-.33f, .23f, .92f}}, 0},
    {0x04ce6c, {9.1f, -7.25f, -1.1f}, {{.75f, -.53f, -.4f}, {.58f, .82f, 0}, {.33f, -.23f, .92f}}, 0},
    {0x04fc1c, {9.9f, 0, 0}, STRAIGHT, 1},                                         // the body's pieces
    {0x04cbd8, {11.3f, -.25f, 0}, STRAIGHT, 1},
    {0x04fc3e, {14.7f, 0, 0}, STRAIGHT, 1},
    {0x04fc60, {22.1f, .05f, 0}, STRAIGHT, 2},
    {0x04ce94, {18.4f, -.15f, 0}, STRAIGHT, 2},
    {0x04ce9e, {18.4f, -.15f, 0}, STRAIGHT, 2},
    {0x04fc82, {29.5f, -.15f, 0}, STRAIGHT, 3},
    {0x04fca4, {34.9f, -.35f, 0}, STRAIGHT, 4},                                    // the tail
    {0x04ce8a, {33.1f, -.15f, 0}, STRAIGHT, 4},
};
#undef STRAIGHT
constexpr float JOINT_BACK[4] = {11.3f, 18.4f, 27.1f, 33.15f};
constexpr float JOINT_SWING[4] = {0.05f, 0.11f, 0.17f, 0.25f};   // radians
constexpr float HEAD_FORWARD = 4.7f, HEAD_UP = -0.9f;            // the head's middle from the fish's position

uint32_t word(const uint8_t* p) { return uint32_t(p[0]) << 24 | uint32_t(p[1]) << 16 | uint32_t(p[2]) << 8 | p[3]; }
float real(const uint8_t* p) { const uint32_t w = word(p); float f; std::memcpy(&f, &w, 4); return f; }
float angle(const uint8_t* p) { return float(int16_t(p[0] << 8 | p[1])) * TURN / 65536.0f; }
} // namespace

void Bass::read(const m3::Model3& b) {
    frame = b.frame;
    fish.clear();
    if (b.ram.size() < TABLE + MOST * RECORD) return;
    const uint8_t* r = b.ram.data();
    const uint32_t second = word(r + LINKS), last = word(r + LINKS + 4);
    if (second != SECOND || last < second || (last - second) % RECORD) return;
    const uint32_t n = (last - second) / RECORD + 2;
    if (n > MOST) return;
    for (uint32_t i = 0; i < n; i++) {
        const uint8_t* p = r + TABLE + i * RECORD;
        const Fish f{{real(p), real(p + 4), real(p + 8)}, angle(p + 12), angle(p + 14)};
        if (!(std::fabs(f.at[0]) < 3e4f && std::fabs(f.at[2]) < 3e4f && f.at[1] > -2000.0f && f.at[1] < 30.0f)) continue;
        fish.push_back(f);
        fish.back().at[1] = std::min(f.at[1], -HIGHEST);
    }
}

bool Bass::node(const m3::SceneExtras::CarNode& n, Seen& seen) const {
    if (pri != 1) return false;
    if (!have_view && n.placed) {
        std::memcpy(view, n.parent, sizeof view);
        have_view = true;
    }
    if ((n.child & 0xffffff) != SHAPE_NODE) return false;
    seen.frame = frame;
    return drawn;
}

void Bass::viewport_done(m3::SceneDraw& d, const Seen& seen) const {
    if (pri != 1 || !have_view || drawn || fish.empty()) return;
    const uint64_t last = seen.frame;
    if (!last || frame < last || frame - last > SHAPES_LAST) return;
    // the eye above the water (under it the game draws them itself)
    if (-(view[3][0] * view[1][0] + view[3][1] * view[1][1] + view[3][2] * view[1][2]) <= 0) return;
    m3::Scene& s = d.scene();
    vp = uint32_t(s.viewports.size());
    first = uint32_t(s.opaque.size());
    first_alpha = uint32_t(s.alpha.size());
    first_instance = s.instances.size();
    drawn = true;
    for (size_t i = 0; i < fish.size(); i++) {
        const Fish& f = fish[i];
        const float w = -(f.at[0] * view[0][2] + f.at[1] * view[1][2] + f.at[2] * view[2][2] + view[3][2]);
        const float x = f.at[0] * view[0][0] + f.at[1] * view[1][0] + f.at[2] * view[2][0] + view[3][0];
        // (the picture is about half as wide as deep at 16:9)
        if (w < 80.0f || std::fabs(x) > w || d.room() < 4) continue;
        // moved nearer along the lines of sight and made as much smaller (the
        // same on the screen): the mirrored bank, which is not really there,
        // would hide a fish swimming close to it
        const float near = w > 4 * NEARER ? 1.0f - NEARER / w : 1.0f;
        float base[4][4];
        std::memcpy(base, view, sizeof base);
        for (auto& row : base) for (int j = 0; j < 3; j++) row[j] *= near;

        const float cy = std::cos(f.yaw), sy = std::sin(f.yaw), cp = std::cos(f.pitch), sp = std::sin(f.pitch);
        const float body[3][3] = {{-sy * cp, sp, -cy * cp}, {sy * sp, cp, cy * sp}, {cy, 0, -sy}};   // back, up, side in the world
        // the joints: where each is and which way the body goes on behind it
        // (back and side only: a fish's tail beats sideways)
        float bend[5] = {}, from[5][2] = {};   // the angle; a point on the piece's own line (back, side)
        const float beat = float(double(frame) * BEAT - std::floor(double(frame) * BEAT / TURN) * TURN) + float(i) * 2.4f;
        for (int j = 0; j < 4; j++) {
            bend[j + 1] = JOINT_SWING[j] * std::sin(beat - 0.6f * float(j));
            const float run = JOINT_BACK[j] - (j ? JOINT_BACK[j - 1] : 0.0f);
            from[j + 1][0] = from[j][0] + run * std::cos(bend[j]);
            from[j + 1][1] = from[j][1] + run * std::sin(bend[j]);
        }
        const size_t v0 = s.opaque.size(), a0 = s.alpha.size();
        d.push(nullptr, base);
        for (size_t k = 0; k < std::size(PARTS); k++) {
            const Part& p = PARTS[k];
            const float c = std::cos(bend[p.joint]), sn = std::sin(bend[p.joint]);
            const float along = p.at[0] - (p.joint ? JOINT_BACK[p.joint - 1] : 0.0f);
            const float at[3] = {from[p.joint][0] + along * c - p.at[2] * sn - HEAD_FORWARD, p.at[1] + HEAD_UP,
                                 from[p.joint][1] + along * sn + p.at[2] * c};
            float m[12];
            for (int j = 0; j < 3; j++) {
                for (int q = 0; q < 3; q++) {
                    const float* o = p.rows[q];
                    m[q * 3 + j] = SIZE * ((o[0] * c - o[2] * sn) * body[0][j] + o[1] * body[1][j] + (o[0] * sn + o[2] * c) * body[2][j]);
                }
                m[9 + j] = f.at[j] + SIZE * (at[0] * body[0][j] + at[1] * body[1][j] + at[2] * body[2][j]);
            }
            d.draw(nullptr, p.node, m, uint64_t(i * std::size(PARTS) + k + 1) << 40, true);
        }
        d.pop();
        // its share of the fog (16: all)
        const float depth = std::clamp(-f.at[1] / DEEP, 0.0f, 1.0f);
        const uint32_t share = uint32_t(std::lround(16.0f * (VEIL_TOP + (VEIL_DEEP - VEIL_TOP) * depth)));
        for (size_t v = v0; v < s.opaque.size(); v++) s.opaque[v].flags = (s.opaque[v].flags & ~0x1f00u) | share << 8;
        for (size_t v = a0; v < s.alpha.size(); v++) s.alpha[v].flags = (s.alpha[v].flags & ~0x1f00u) | share << 8;
    }
    count = uint32_t(s.opaque.size()) - first;
    alpha_count = uint32_t(s.alpha.size()) - first_alpha;
}

void Bass::own_viewport(m3::Scene& s, bool under) const {
    if (!drawn || !count || vp >= s.viewports.size()) return;
    m3::SceneViewport& from = s.viewports[vp];
    if (from.first_opaque + from.opaque_count != first + count || from.first_alpha + from.alpha_count != first_alpha + alpha_count) return;
    m3::SceneViewport own = from;
    from.opaque_count -= count;
    from.alpha_count -= alpha_count;
    own.first_opaque = first;
    own.opaque_count = count;
    own.first_alpha = first_alpha;
    own.alpha_count = alpha_count;
    std::copy(WATER, WATER + 3, own.fog);
    own.fog_density = 0;
    own.fog_start = 1;
    own.fog_ambient = 1;
    if (under) for (uint32_t k = first; k < first + count; k++) s.opaque[k].flags |= m3::WATER_UNDER;
    s.viewports.insert(s.viewports.begin() + vp + 1, own);
    for (size_t i = 0; i < s.instances.size(); i++)
        if (s.instances[i].viewport > vp || (s.instances[i].viewport == vp && i >= first_instance)) s.instances[i].viewport++;
}

} // namespace reel
