// The player's settings (see settings.h).
#include "settings.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace ui {

bool Settings::load(const std::string& path) {
    FILE* f = fopen(path.c_str(), "r");
    if (!f) return false;
    char line[256];
    while (fgets(line, sizeof line, f)) {
        char key[64], val[128];
        if (sscanf(line, " %63[^= ] = %127s", key, val) != 2) continue;
        int v = int(strtol(val, nullptr, 0));
        if (!strcmp(key, "fullscreen")) fullscreen = v != 0;
        else if (!strcmp(key, "widescreen")) widescreen = v != 0;
        else if (!strcmp(key, "show_fps")) show_fps = v != 0;
        else if (!strcmp(key, "volume")) volume = std::clamp(v, 0, 100);
        else if (!strcmp(key, "music_volume")) music_volume = std::clamp(v, 0, 100);
        else if (!strcmp(key, "menu_track")) menu_track = std::clamp(v, -1, 0x3f);
        else if (!strcmp(key, "region")) region = std::clamp(v, 0, 3);
        else if (!strcmp(key, "free_play")) free_play = v != 0;
        else if (!strcmp(key, "difficulty")) difficulty = std::clamp(v, 0, 4);
        else if (!strcmp(key, "game_time")) game_time = std::clamp(v, 0, 17);
        else if (!strcmp(key, "continue_time")) continue_time = std::clamp(v, 0, 17);
        else if (!strcmp(key, "attract_sound")) attract_sound = v != 0;
        else if (!strcmp(key, "coin_setting")) coin_setting = std::clamp(v, 1, 26);
    }
    fclose(f);
    return true;
}

bool Settings::save(const std::string& path) const {
    FILE* f = fopen(path.c_str(), "w");
    if (!f) return false;
    fprintf(f, "# Sega Bass Fishing (SegaBassNative) settings\n");
    fprintf(f, "fullscreen = %d\nwidescreen = %d\nshow_fps = %d\nvolume = %d\nmusic_volume = %d\nmenu_track = %d\n",
            fullscreen, widescreen, show_fps, volume, music_volume, menu_track);
    fprintf(f, "# the arcade board's settings (written into its EEPROM when the game starts)\n");
    fprintf(f, "region = %d\nfree_play = %d\ndifficulty = %d\ngame_time = %d\ncontinue_time = %d\nattract_sound = %d\ncoin_setting = %d\n",
            region, free_play, difficulty, game_time, continue_time, attract_sound, coin_setting);
    fclose(f);
    return true;
}

} // namespace ui
