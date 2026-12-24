// Reel603's own lines in settings.ini (core split phase 3 item 3c): the
// arcade's settings (its test menu's GAME and COIN ASSIGNMENTS), written into
// the board's EEPROM before it powers on (bass_eeprom.h, TECHNICAL 3c), the
// menu's music, the water's look and the shadows. The keys are the old program's (src/ui/settings.*), so its
// settings.ini reads the same (but `water`). The core's ui::Settings reads and writes them
// through ui::GameLines. Our code (MIT).
#pragma once
#include "core/ui/settings.h"
#include "bass_eeprom.h"

namespace reel {

// the game's long pieces of music offered for the menu (TECHNICAL 11a)
constexpr int MENU_TRACKS[] = {0x18, 0x02, 0x03, 0x12, 0x14, 0x04, 0x00, 0x15, 0x16, 0x19};

struct Options : ui::GameLines {
    int menu_track = 0x18;    // the game's music played in the menus; -1 none
    int water = 0;            // Settings > Water: 0 Arcade, 1 Clear, 2 Enhanced (reel_water.h)
    int shadows = 0;          // Settings > Shadows: 0 Arcade (none), 1 Live, 2 Live, high (reel_shadow.h)
    int region = 2;           // 0 Japan, 1 USA, 2 export, 3 Australia (1-3: English text)
    bool free_play = true;
    int difficulty = 2;       // 0 very easy .. 4 very hard
    int game_time = 3;        // 0-17: 1:00 + 10 s each
    int continue_time = 2;    // 0-17: the same
    bool attract_sound = true;
    int coin_setting = 1;     // 1-26: kept for when free play is turned off

    // the EEPROM's settings with ours in them
    void into(BassSettings& g) const;
    // the other way (the game's test menu changed some); free play leaves our coin rate
    void from(const BassSettings& g);
    bool load_line(const char* key, const std::string& text, int v) override;
    void save_lines(FILE* f) const override;
};

} // namespace reel
