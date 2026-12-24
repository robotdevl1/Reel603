// Reel603's module (reel_module.h). Our code (MIT).
#include "reel_module.h"
#include "version.h"
#include "reel_look.h"
#include "reel_water.h"
#include "core/video/scene.h"
#include "core/ui/frontend.h"
#include "core/board/model3.h"
#include "core/ui/prepare.h"
#include <algorithm>
#include <cstdio>
#include <cstring>

// tools/romsets.json, embedded at build time (core tools/embed.cmake)
extern "C" { extern const unsigned char romsets_json[]; extern const size_t romsets_json_size; }

namespace reel {

std::string Module::version() const { return reel603_version(); }

ui::ProgramText Module::program_text() const {
    ui::ProgramText p;
    p.name = name();
    p.version = version();
    p.tagline = "a native port of the 1997 arcade game";
    p.arcade_tag = "A NATIVE PORT  SEGA";
    p.caption = "Get Bass: Sega Bass Fishing (Model 3, 1997)";
    p.credits = {
        {ui::CAPTION, "THE GAME", true},
        {ui::BODY, "Get Bass: Sega Bass Fishing  © SEGA 1997", false},
        {ui::SMALL, "The program and everything you see and hear come from your own ROMs, on your machine.", false},
        {ui::CAPTION, "THIS PORT", true},
        {ui::BODY, "Reel603, on core603: our own PowerPC interpreter, Model 3 board, Real3D and SCSP,", false},
        {ui::BODY, "drawn with Vulkan, with SDL3 for the window, sound and controls.", false},
    };
    p.resume_help = "Back to the game.";
    p.arcade_help = "The arcade's own settings: difficulty, game time, free play, region, the attract's sound.";
    p.controls_help = "See and change the keys and the gamepad's buttons and sticks.";
    p.lighting_help = "Enhanced: light worked out for every pixel, and the Real3D's own shine on the angler, the lures and the boat. Arcade: as MAME draws it.";
    p.bloom_help = "A soft glow where the sun is brightest on the water, seen from above and from below. Off: the arcade's picture.";
    p.music_help = "The menu's music. The game's own goes with Effects: one board plays it all.";
    p.effects_help = "All that the game itself plays: its sounds, its voices and its music.";
    p.program = "reel603";
    p.headless = "reel603_headless";
    p.zips = "your Get Bass zip (MAME's getbassur)";
    p.zip_names = "getbassur.zip or bass.zip";
    p.app_id = "org.reel603.app";
    return p;
}

std::vector<app::GameSet> Module::sets() const {
    return {{"getbassur", "Get Bass: Sega Bass Fishing"}};
}

void Module::register_looks() { reel::register_looks(); }

// a blank EEPROM (a first start): the shell runs the board until the game has
// written its own settings (Model3::single_if_new), so ours always find them
// to change. Bass has no link: make_single leaves them as they are
void Module::attach(m3::Model3& b) { b.hooks = board_hooks(); }

void Module::prepare(app::Shell& s) {
    sh = &s;
    mode = &s.mode;
    s.prep.logo_board = logo_board();   // the logo's run (reel_look.h)
    arcade_changed();                   // settings.ini is read
    settings_changed();
}

// main thread: the menu's track and level for music(), the water for scene()
void Module::settings_changed() {
    menu_track = opts.menu_track;
    water = opts.water;
    shadows = opts.shadows;
    music_gain = float(sh->settings.music_volume) / 100.0f;
}

// game thread: a new 3D scene, before it is built (the scene thread builds it)
void Module::scene(m3::Model3& b, m3::Scene& s) {
    const int w = water;
    if (!w) s.extras = std::make_shared<Glow>(shadows);
    else s.extras = std::make_shared<ClearWater>(b, bass_seen, w == 2, shadows);
}

// game thread: the menus' music board, from the game's own sound ROMs
void Module::board_ready() {
    std::string e;
    have_menu_sound = menu_sound.load(sh->data_root + "/getbassur", e);
    if (!have_menu_sound) fprintf(stderr, "menu music: %s\n", e.c_str());
}

// the menu music is quiet next to the game (its own level); lifted to sit well
// (the old program's MENU_MUSIC_GAIN)
constexpr float MENU_MUSIC_GAIN = 3.0f;

// game thread, each loop: in the menus our board plays the chosen track
// (SoundBoard::play_track, TECHNICAL 11a), ~80 ms kept queued, as the old program
void Module::music(int m) {
    const int want = m == app::MENU && sh->has_audio && have_menu_sound ? menu_track.load() : -1;
    if (want != track_playing) {
        sh->clear_audio();
        if (want >= 0) menu_sound.play_track(want);
        track_playing = want;
    }
    if (want < 0) return;
    const int bytes = m3::SoundBoard::SAMPLE_RATE * 4 * 8 / 100;
    const int queued = sh->audio_queued();
    if (queued >= bytes) return;
    tune_buf.clear();
    menu_sound.run((bytes - queued) / 4 + 64, tune_buf);
    const float g = MENU_MUSIC_GAIN * music_gain.load();
    for (int16_t& v : tune_buf) v = int16_t(std::clamp(int(float(v) * g), -32768, 32767));
    sh->put_audio(tune_buf);
}

// main thread: the menus' settings for the board's next start
void Module::arcade_changed() {
    arcade_back = false;   // (the player's change here is the later one)
    std::lock_guard<std::mutex> l(arcade_mu);
    opts.into(arcade);
}

// game thread: the board's EEPROM loaded, before it powers on: ours into it
// (the shell saves it with the board's next save)
void Module::eeprom_in(m3::Model3& b, bool) {
    std::lock_guard<std::mutex> l(arcade_mu);
    if (!set_settings(b.eeprom, arcade)) fprintf(stderr, "reel603: the EEPROM holds no settings: the game's own kept\n");
    board_known = get_settings(b.eeprom, board_has);
    memcpy(ee_seen, b.eeprom.mem, sizeof ee_seen);
}

// game thread: the EEPROM written by the game (its test menu left): what it
// changed becomes ours too. Half written, its CRC is wrong: looked at again
// with its next word
void Module::after_frame(m3::Model3& b) {
    static_assert(sizeof ee_seen == sizeof b.eeprom.mem);
    if (!memcmp(ee_seen, b.eeprom.mem, sizeof ee_seen)) return;
    memcpy(ee_seen, b.eeprom.mem, sizeof ee_seen);
    BassSettings now;
    if (!board_known || !get_settings(b.eeprom, now)) return;
    std::lock_guard<std::mutex> l(arcade_mu);
    if (take_changes(now, board_has, arcade)) arcade_back = true;
}

// main thread: those changes into the menus' settings and settings.ini
void Module::take_arcade() {
    if (!arcade_back) return;
    {
        std::lock_guard<std::mutex> l(arcade_mu);
        arcade_back = false;
        opts.from(arcade);
    }
    sh->save_settings();
    printf("reel603: settings changed in the game's test menu, kept\n");
}

std::string Module::romsets() const { return std::string((const char*)romsets_json, romsets_json_size); }

} // namespace reel
