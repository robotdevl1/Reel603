// The title picture's backdrop (ROADMAP 2 step 3; TECHNICAL 13 "The game's
// caustic texture"): the tutorial's bite scene has a plain blue backdrop;
// it is painted over with a depth gradient, soft light shafts, the game's own
// caustic texture on the surface overhead in perspective, and a few motes
// (the user's choice, mock-up J2 of tools/dev/title_backdrop_mock.py). Our
// code (MIT).
#pragma once
#include <cstdint>
#include <vector>

namespace reel {

// core's ArcadeLook::title_finish: rgba 0xAABBGGRR, w x h, already mirrored;
// sheet0 the title's first texture sheet (2048x1024). Leaves the picture
// as it is when it has no plain backdrop or the sheet lacks the texture.
void title_backdrop(std::vector<uint32_t>& rgba, int w, int h, const std::vector<uint16_t>& sheet0,
                    const std::vector<uint16_t>& sheet1);

} // namespace reel
