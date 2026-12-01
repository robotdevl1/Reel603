// The player's settings, kept in save/settings.ini (key = value lines).
#pragma once
#include "bindings.h"
#include <string>

namespace ui {

struct Settings {
    bool fullscreen = true;
    bool widescreen = true;
    bool show_fps = false;
    int volume = 80;          // the game and the menu, 0..100
    int music_volume = 70;    // the menu's music, 0..100
    int menu_track = 0x18;    // the game's music played in the menu; -1 none
    // the arcade board's own settings (its test menu's GAME and COIN
    // ASSIGNMENTS), written into its EEPROM when the game starts
    int region = 2;           // 0 Japan, 1 USA, 2 export, 3 Australia (1-3: English text)
    bool free_play = true;
    int difficulty = 2;       // 0 very easy .. 4 very hard
    int game_time = 3;        // 0-17: 1:00 + 10 s each
    int continue_time = 2;    // 0-17: the same
    bool attract_sound = true;
    int coin_setting = 1;     // kept for when free play is turned off
    Bindings bind;            // the controls (key_<action> and pad_<action> lines)

    bool load(const std::string& path);
    bool save(const std::string& path) const;
};

// the game's long pieces of music offered for the menu (TECHNICAL.md 11a)
constexpr int MENU_TRACKS[] = {0x18, 0x02, 0x03, 0x12, 0x14, 0x04, 0x00, 0x15, 0x16, 0x19};

} // namespace ui
