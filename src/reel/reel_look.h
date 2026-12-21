// Get Bass's arcade look for the core's menus (core arcade_look.h, logo.h):
// its logo, made from the attract's title screen (tile layer 1 the logo,
// layer 2 a white shape behind it; TECHNICAL 13, 15h), and the board the
// core's logo run uses. Core split phase 3 item 3d. Our code (MIT).
#pragma once
#include "core/board/model3.h"
#include "core/ui/logo.h"
#include <cstdint>
#include <memory>
#include <vector>

namespace reel {

// a blank EEPROM (a first start): the game's settings are there once the
// EEPROM is valid (Model3::single_if_new; Bass has no link)
std::shared_ptr<m3::BoardHooks> board_hooks();
// at start-up: getbassur's look (the logo's frame and maker)
void register_looks();
// the core's logo run: our hooks; after a new EEPROM's first boot, the game's
// settings must have been written
ui::LogoBoard logo_board();
// the logo from the board on the title screen (rgba 0xAABBGGRR); false when
// the layers do not hold it
bool make_logo(const m3::Model3& b, std::vector<uint32_t>& rgba, int& w, int& h);

} // namespace reel
