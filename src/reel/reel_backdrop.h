// The title picture's water (ROADMAP 2 step 3; TECHNICAL 13 "The title
// picture's water moves"): the tutorial's bite scene has a plain blue
// backdrop. It is taken out here, and the core draws moving water in its
// place (ui::TitleWater): a depth gradient, soft light shafts, the game's own
// caustic texture on the surface overhead in perspective, and a few motes
// (the look: the user's choice, mock-up J2 of tools/dev/title_backdrop_mock.py).
// Our code (MIT).
#pragma once
#include "core/ui/arcade_look.h"
#include <cstdint>
#include <vector>

namespace reel {

// core's ArcadeLook::title_split: rgba 0xAABBGGRR, w x h; sheet0 the title's
// first texture sheet (2048x1024). False, the picture left as it is, when it
// has no plain backdrop or the sheet lacks the texture.
bool title_split(std::vector<uint32_t>& rgba, int w, int h, const std::vector<uint16_t>& sheet0,
                 const std::vector<uint16_t>& sheet1, ui::TitleLight& light);
ui::TitleWater title_water();

} // namespace reel
