// Get Bass's menu font (ROADMAP 2 step 2; TECHNICAL 13 "The ranking's
// letters made to show the whole set"): the BIG BASS RANKING's big letters,
// made on the player's machine on the core's logo run. Before the ranking
// scrolls, every entry's initials in backup SRAM are written so that all 41
// characters pass on screen; each row is cut from tile layer 1 as it passes.
// Our code (MIT); nothing of the game is in the program.
#pragma once
#include "core/ui/arcade_look.h"

namespace reel {

// the font's part of getbassur's ArcadeLook (font_step, font_cut, its form)
void font_look(ui::ArcadeLook& look);

} // namespace reel
