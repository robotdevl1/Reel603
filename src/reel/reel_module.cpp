// Reel603's module (reel_module.h). Our code (MIT).
#include "reel_module.h"
#include "version.h"
#include "core/ui/frontend.h"
#include "core/board/model3.h"
#include <cstdio>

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

// a blank EEPROM (a first start): the shell runs the board until the game has
// written its own settings (Model3::single_if_new), so ours always find them
// to change. Bass has no link: make_single leaves them as they are
struct BassBoard : m3::BoardHooks {
    bool settings_written(const m3::Eeprom93C46& e) override { return ee_valid(e); }
};

void Module::attach(m3::Model3& b) { b.hooks = std::make_shared<BassBoard>(); }

void Module::prepare(app::Shell& sh) {
    mode = &sh.mode;
    arcade_changed();   // settings.ini is read
}

// main thread: the menus' settings for the board's next start
void Module::arcade_changed() {
    std::lock_guard<std::mutex> l(arcade_mu);
    opts.into(arcade);
}

// game thread: the board's EEPROM loaded, before it powers on: ours into it
// (the shell saves it with the board's next save)
void Module::eeprom_in(m3::Model3& b, bool) {
    std::lock_guard<std::mutex> l(arcade_mu);
    if (!set_settings(b.eeprom, arcade)) fprintf(stderr, "reel603: the EEPROM holds no settings: the game's own kept\n");
}

std::string Module::romsets() const { return std::string((const char*)romsets_json, romsets_json_size); }

} // namespace reel
