// Reel603's rows in the core's menus (see reel_rows.h). Our code (MIT).
#include "reel_rows.h"
#include <algorithm>
#include <cstdio>

namespace reel {

namespace {
using ui::GameRow;
using ui::Request;

enum Id { MENU_MUSIC, WATER, SHADOWS, REGION, FREE_PLAY, DIFFICULTY, GAME_TIME, CONTINUE_TIME, ATTRACT_SOUND };
const int BACK = -1;   // the page's Back (ui::GameRow)

const std::vector<GameRow> display_rows = {
    {"Water", "Arcade: as the cabinet draws it. Clear: a clearer surface, and you see further under water. Enhanced: Clear, with moving ripples and reflections.", GameRow::CHOICE, WATER},
    {"Shadows", "Arcade: none. Live: the angler and all on the boat cast their own shapes on it, from the sun. Live, high: finer edges.", GameRow::CHOICE, SHADOWS},
};
const std::vector<GameRow> sound_rows = {
    {"Menu music", "A piece of the game's own music, played by its sound board, for the menus.", GameRow::CHOICE, MENU_MUSIC},
};
const std::vector<GameRow> arcade_rows = {
    {"Game", "", GameRow::SECTION, 0},
    {"Difficulty", "How hard the bass are to land.", GameRow::CHOICE, DIFFICULTY},
    {"Game time", "The time on the clock when a game starts.", GameRow::CHOICE, GAME_TIME},
    {"Continue time", "The time a continue adds.", GameRow::CHOICE, CONTINUE_TIME},
    {"Cabinet", "", GameRow::SECTION, 0},
    {"Free play", "No coins needed: cast to start a game. Off: insert a coin first (5 or Back).", GameRow::TOGGLE, FREE_PLAY},
    {"Region", "Japan shows the game's Japanese text; USA, Export and Australia its English text (USA adds an FBI screen).", GameRow::CHOICE, REGION},
    {"Attract sound", "Sound in the attract mode, between games.", GameRow::TOGGLE, ATTRACT_SOUND},
    {"Back", "Kept in the board's EEPROM, as on the cabinet; changed here, they apply when the board starts.", GameRow::BUTTON, BACK},
};

std::string clock_text(int step) {   // 0-17: 1:00 + 10 s each
    const int secs = 60 + 10 * step;
    char b[16];
    snprintf(b, sizeof b, "%d:%02d", secs / 60, secs % 60);
    return b;
}
} // namespace

void Rows::rows(Slot slot, const std::string&, const ui::GameList&, std::vector<GameRow>& out) const {
    switch (slot) {
    case Slot::Display: out = display_rows; return;
    case Slot::Sound: out = sound_rows; return;
    case Slot::Arcade: out = arcade_rows; return;
    default: out.clear(); return;
    }
}

std::string Rows::value_text(const std::string&, int id, int) const {
    switch (id) {
    case MENU_MUSIC: {
        if (opt.menu_track < 0) return "Off";
        char b[32];
        snprintf(b, sizeof b, "Track %02X", opt.menu_track);
        return b;
    }
    case WATER: return opt.water == 2 ? "Enhanced" : opt.water ? "Clear" : "Arcade";
    case SHADOWS: return opt.shadows == 2 ? "Live, high" : opt.shadows ? "Live" : "Arcade";
    case REGION: {
        static const char* names[] = {"Japan", "USA", "Export", "Australia"};
        return names[std::clamp(opt.region, 0, 3)];
    }
    case DIFFICULTY: {
        static const char* names[] = {"Very easy", "Medium easy", "Normal", "Medium hard", "Very hard"};
        return names[std::clamp(opt.difficulty, 0, 4)];
    }
    case GAME_TIME: return clock_text(opt.game_time);
    case CONTINUE_TIME: return clock_text(opt.continue_time);
    default: return "";
    }
}

bool Rows::toggle(const std::string&, int id) const {
    switch (id) {
    case FREE_PLAY: return opt.free_play;
    case ATTRACT_SOUND: return opt.attract_sound;
    default: return false;
    }
}

Request Rows::activate(const std::string&, int id, int, int dir, ui::PageMove&) {
    auto step = [&](int& v, int lo, int hi) { v = v + dir > hi ? lo : v + dir < lo ? hi : v + dir; };
    switch (id) {
    case MENU_MUSIC: {   // Off, then the tracks
        if (!dir) dir = 1;
        std::vector<int> opts = {-1};
        for (int t : MENU_TRACKS) opts.push_back(t);
        int at = 0;
        for (size_t i = 0; i < opts.size(); i++) if (opts[i] == opt.menu_track) at = int(i);
        at = (at + dir + int(opts.size())) % int(opts.size());
        opt.menu_track = opts[size_t(at)];
        return Request::SettingsChanged;
    }
    case WATER: step(opt.water, 0, 2); return Request::SettingsChanged;
    case SHADOWS: step(opt.shadows, 0, 2); return Request::SettingsChanged;
    case FREE_PLAY: opt.free_play = !opt.free_play; return Request::ArcadeChanged;
    case ATTRACT_SOUND: opt.attract_sound = !opt.attract_sound; return Request::ArcadeChanged;
    case REGION: step(opt.region, 0, 3); return Request::ArcadeChanged;
    case DIFFICULTY: step(opt.difficulty, 0, 4); return Request::ArcadeChanged;
    case GAME_TIME: step(opt.game_time, 0, 17); return Request::ArcadeChanged;
    case CONTINUE_TIME: step(opt.continue_time, 0, 17); return Request::ArcadeChanged;
    default: return Request::None;
    }
}

// Shadows at each of ui::Settings::QUALITIES, Lowest .. Highest; Medium: Options' own default
static constexpr int QUALITY_SHADOWS[ui::Settings::QUALITY_COUNT] = {0, 0, 0, 1, 2};

void Rows::set_quality(int level) { opt.shadows = QUALITY_SHADOWS[std::clamp(level, 0, ui::Settings::QUALITY_COUNT - 1)]; }

bool Rows::quality_is(int level) const {
    return level >= 0 && level < ui::Settings::QUALITY_COUNT && opt.shadows == QUALITY_SHADOWS[level];
}

std::vector<ui::GameChoice> Rows::choices(const ui::GameList& games) const {
    std::vector<ui::GameChoice> v;
    for (const auto& g : games) v.push_back({g.first, g.second, "Get Bass: Sega Bass Fishing, the arcade game (Upright).\nNeeds: getbassur.zip or bass.zip", 0, false});
    return v;
}

} // namespace reel
