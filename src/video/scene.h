// Reads the Real3D's scene (viewports, culling nodes, models) into lists of
// triangles in view space, ready for the GPU. Our code; the formats as
// MAME 0.289's model3_v.cpp describes them (BSD-3-Clause, R. Belmont,
// Ville Linde). TECHNICAL.md 8.
#pragma once
#include <cstdint>
#include <vector>

namespace m3 {
struct Real3D;

struct SceneVertex {
    float pos[3];      // view space (after the node matrices and the coordinate system)
    float uv[2];       // texels
    float shade;       // light intensity 0..1
    uint32_t color;    // polygon colour RGB (bits 0-23: R low), alpha byte = translucency 0..255
    uint32_t tex0;     // texture: x/32 (0-5), y/32 (6-10), log2 w/32 (11-13), log2 h/32 (14-16), format (17-19), page (20)
    uint32_t flags;    // bit 0 textured, 1 mirror U, 2 mirror V, 3 contour (alpha test), 4 colour modulation,
                       // 5 translucent, 6 texture alpha used, 8-12 light modifier (fog taken, 16 = all)
};

struct SceneViewport {
    int priority;
    float x, y, w, h;               // on the 496x384 screen
    float sx, sy;                   // projection scales (x and y over w)
    float fog[3], fog_density, fog_start, fog_ambient; // fog = clamp(start + depth * density, 0, 1)
    float sun[3], sun_intensity, ambient;              // (for test printouts)
    uint32_t first_opaque, opaque_count; // ranges in Scene::opaque (triangles: 3 vertices each)
    uint32_t first_alpha, alpha_count;   // ranges in Scene::alpha (drawn last to first)
};

struct Scene {
    std::vector<SceneVertex> opaque, alpha;
    std::vector<SceneViewport> viewports;
    uint32_t models = 0, polygons = 0, nodes = 0;
    void build(const Real3D& r, int dump_polys = 0);  // dump_polys: print the first N polygon headers
};

} // namespace m3
