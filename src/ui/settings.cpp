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
    fclose(f);
    return true;
}

} // namespace ui
