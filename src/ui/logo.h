// The game's logo for the front end: taken from the tile generator on the
// attract mode's title screen (layer 1: the logo, layer 2: the white shape
// behind it), saved to data/logo.png when the game is built (TECHNICAL.md 13).
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace m3 { class Model3; }

namespace ui {

// the attract mode shows the whole logo at this frame (fixed RTC, no inputs)
constexpr uint64_t LOGO_FRAME = 4680;

// cut the logo out of the layers as they are now; false when it is not on screen
bool extract_logo(const m3::Model3& b, std::vector<uint32_t>& rgba, int& w, int& h);
// a PNG to RGBA (0xAABBGGRR)
bool load_png(const std::string& path, std::vector<uint32_t>& rgba, int& w, int& h);

} // namespace ui
