// The Model 3 tile generator: four 64x64-tile layers (8x8 tiles, 4 or 8
// bits per pixel), RGB555 palette with a transparency bit, per-line scroll
// and per-line 32-pixel stencil masks. Drawn in software (our code; the
// behaviour as MAME 0.289's model3_v.cpp draws it, BSD-3-Clause,
// R. Belmont, Ville Linde). TECHNICAL.md 4.
#pragma once
#include <cstdint>
#include <vector>

namespace m3 {
class Model3;

struct TileGen {
    static constexpr int W = 496, H = 384;
    // draws the layers of one priority (false: below the 3D, true: above)
    // into rgba (width x H, 0xAABBGGRR), leaving transparent pixels as they
    // are; screen column x of the arcade picture lands at x + (width - W) / 2
    // (width > W: the layers continue sideways for widescreen)
    static void draw(const Model3& b, bool above_3d, uint32_t* rgba, int width = W);
    // one layer, for debugging (debug: 1 ignore enable, 2 ignore stencil, 4 ignore transparency)
    static void draw_one(const Model3& b, int layer, uint32_t* rgba, int width, int debug);
    // convenience: black, below-layers, (3D would go here), above-layers
    static void draw_all(const Model3& b, std::vector<uint32_t>& rgba);
};

} // namespace m3
