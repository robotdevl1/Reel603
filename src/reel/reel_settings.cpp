// Reel603's own lines in settings.ini (see reel_settings.h). Our code (MIT).
#include "reel_settings.h"
#include <algorithm>
#include <cstring>

namespace reel {

void Options::into(BassSettings& g) const {
    g.country = region;
    g.difficulty = difficulty;
    g.game_time = game_time;
    g.continue_time = continue_time;
    g.advertise = attract_sound ? 1 : 0;
    // free play off: our coin rate
    g.coin_setting = free_play ? BassSettings::FREE_PLAY : coin_setting;
}

void Options::from(const BassSettings& g) {
    region = g.country;
    difficulty = g.difficulty;
    game_time = g.game_time;
    continue_time = g.continue_time;
    attract_sound = g.advertise != 0;
    free_play = g.coin_setting == BassSettings::FREE_PLAY;
    if (!free_play) coin_setting = g.coin_setting;
}

bool Options::load_line(const char* key, const std::string&, int v) {
    if (!strcmp(key, "menu_track")) menu_track = std::clamp(v, -1, 0x3f);
    else if (!strcmp(key, "clear_water")) water = v != 0;   // (before Enhanced: Arcade or Clear)
    else if (!strcmp(key, "water")) water = std::clamp(v, 0, 2);
    else if (!strcmp(key, "shadows")) shadows = std::clamp(v, 0, 2);
    else if (!strcmp(key, "region")) region = std::clamp(v, 0, 3);
    else if (!strcmp(key, "free_play")) free_play = v != 0;
    else if (!strcmp(key, "difficulty")) difficulty = std::clamp(v, 0, 4);
    else if (!strcmp(key, "game_time")) game_time = std::clamp(v, 0, 17);
    else if (!strcmp(key, "continue_time")) continue_time = std::clamp(v, 0, 17);
    else if (!strcmp(key, "attract_sound")) attract_sound = v != 0;
    else if (!strcmp(key, "coin_setting")) coin_setting = std::clamp(v, 1, 26);
    else return false;
    return true;
}

void Options::save_lines(FILE* f) const {
    fprintf(f, "menu_track = %d\nwater = %d\nshadows = %d\n", menu_track, water, shadows);
    fprintf(f, "region = %d\nfree_play = %d\ndifficulty = %d\ngame_time = %d\ncontinue_time = %d\nattract_sound = %d\ncoin_setting = %d\n",
            region, int(free_play), difficulty, game_time, continue_time, int(attract_sound), coin_setting);
}

} // namespace reel
