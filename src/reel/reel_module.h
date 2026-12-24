// Reel603: Get Bass on core603 (app::GameModule, core game_module.h). Core
// split phase 3 (docs/plans/CORE_SPLIT.md): the headless tool, and in the
// window (reel603) the cabinet's controls (item 3b, reel_cabinet.cpp) and the
// Game options (item 3c: reel_settings.h, reel_rows.h, written into the
// EEPROM in eeprom_in), the logo (item 3d, reel_look.h) and the menus'
// music (a second sound board, reel_module.cpp).
// Our code (MIT).
#pragma once
#include "reel_bass.h"
#include <memory>
#include "core/app/game_module.h"
#include "core/sound/sound_board.h"
#include "core/video/wide_layout.h"
#include "reel_headless.h"
#include "reel_rows.h"
#include "reel_settings.h"
#include <atomic>
#include <mutex>

namespace reel {

class Module : public app::GameModule {
public:
    // ---- identity
    std::string name() const override { return "Reel603"; }
    std::string version() const override;
    ui::ProgramText program_text() const override;
    std::vector<app::GameSet> sets() const override;
    std::vector<std::string> prepare_sets() const override { return {"getbassur"}; }
    std::string romsets() const override;
    std::string window_title(const std::string&) const override { return "Reel603"; }
    std::string roms_title(const std::string&) const override { return "Get Bass: Sega Bass Fishing (Upright)"; }
    std::string roms_hint(const std::string&) const override { return "(bass.zip?)"; }
    std::string usage() const override { return ""; }
    app::HeadlessGame* headless() override { return &head; }
    // ---- set-up
    bool bloom_by_default() const override { return true; }   // the glow is tuned for the lake (TECHNICAL 14; the maintainer, 2026-12-23)
    void register_looks() override;                        // reel_module.cpp
    const ui::ActionSet* actions() override;               // reel_cabinet.cpp
    void cabinet(const ui::ActionState&, m3::Inputs&) override;
    ui::GameLines* lines() override { return &opts; }
    ui::GameRows* rows() override { return &game_rows; }
    std::unique_ptr<m3::WideLayout> wide_layout() override { return nullptr; }
    void render_flags() override {}
    void prepare(app::Shell& sh) override;                 // reel_module.cpp
    std::vector<std::string> prepare_tags() override { return {}; }
    void prep_looked() override {}
    void attach(m3::Model3&) override;
    void save_moved(const std::string&) override {}
    void board_ready() override;
    void stop() override { take_arcade(); }               // (the settings are saved after it)
    // ---- board life (empty until step 3)
    app::Link link() const override { return app::Link::NONE; }
    bool before_restart(m3::Model3&) override { return true; }
    void set_loaded(m3::Model3&) override {}
    void eeprom_in(m3::Model3&, bool) override;
    void link_start(m3::Model3&) override {}
    void music(int mode) override;
    bool hold(m3::Model3&) override { return false; }
    // the boot draws nothing until about frame 440 (two ~2.5 s delay loops
    // and its self-tests; TECHNICAL 9): run fast until then
    bool booted(m3::Model3& b) override;                   // reel_cabinet.cpp
    bool fast(m3::Model3&) override { return false; }
    void inputs(m3::Model3&) override;                     // reel_cabinet.cpp
    void after_frame(m3::Model3&) override;               // the test menu's changes to the settings
    void scene(m3::Model3&, m3::Scene&) override;          // Water: Clear (reel_water.h)
    std::string slow_status(m3::Model3&) override { return ""; }
    void numbers(m3::Model3&, app::GameNumbers&) override {}
    std::string dump_state(m3::Model3&) override { return ""; }
    void dump(FILE*, m3::Model3&, const m3::Scene*) override {}
    bool audio(m3::Model3&, int) override { return false; }
    void sheets(m3::Model3&, app::SheetCopy&, bool) override {}
    std::unique_ptr<app::FrameExtra> new_extra() override { return nullptr; }
    void publish(m3::Model3&, m3::TileMem&, app::FrameExtra*) override {}
    // ---- the picture
    int layers_key(int) override { return 0; }
    void below(const app::FrameExtra*, const m3::Scene*, uint32_t*, int, int) override {}
    void above(const app::FrameExtra*, uint32_t*, int) override {}
    const uint32_t* overlay(const app::FrameExtra*, int) override { return nullptr; }
    const void* graft_sheets(const m3::Scene*, const uint16_t* [2], std::shared_ptr<const void>&) override { return nullptr; }
    // ---- main thread
    void frame_start(double) override { take_arcade(); }
    bool frame_input(double) override { return true; }
    void screen_input(float, bool, bool, bool, ui::Input&) override {}
    void request(double) override {}
    void settings_changed() override;
    void arcade_changed() override;
    void game_chosen() override {}
    void game_changed() override {}
    void quit_to_menu() override {}
    bool pad_racing() override { return false; }
    bool pad_selecting() override { return false; }
private:
    Headless head;
    // the settings (main thread: the menus) and the arcade's, as last handed
    // to the game thread (arcade_changed) for eeprom_in, under arcade_mu
    Options opts;
    Rows game_rows{opts};
    BassSettings arcade;
    std::mutex arcade_mu;
    // back from the game's test menu (TECHNICAL 15g): the EEPROM as last looked
    // at (game thread), and the change put into `arcade`, for the menus to take
    void take_arcade();                                    // main thread
    uint16_t ee_seen[64] = {};
    BassSettings board_has;
    bool board_known = false;                              // board_has is set
    std::atomic<bool> arcade_back{false};
    std::atomic<int>* mode = nullptr;                      // the shell's (app::Mode)
    app::Shell* sh = nullptr;
    // the menus' music: a sound board of our own (game thread; the 68000 core
    // is shared, each board with its own context, and the board's sound thread
    // is idle between frames: TECHNICAL 15h), the track
    // chosen (main thread: settings_changed) and the one playing (-1 none)
    m3::SoundBoard menu_sound;
    bool have_menu_sound = false;
    std::atomic<int> shadows{0};                          // Settings' Shadows (as water)
    std::atomic<int> water{0};                            // Settings' Water (main thread: settings_changed)
    std::shared_ptr<Bass::Seen> bass_seen = std::make_shared<Bass::Seen>();   // Clear water's (reel_bass.h)
    std::atomic<int> menu_track{-1};
    std::atomic<float> music_gain{1.0f};                  // Settings' music volume, 0..1
    int track_playing = -1;
    std::vector<int16_t> tune_buf;
    // the cabinet's positions (main thread) for inputs() (game thread):
    // rod and lure stick -1..1 (right / down positive), the reel 0..1
    struct Positions { float rod_x = 0, rod_y = 0, stick_x = 0, stick_y = 0, reel = 0; };
    std::mutex pos_mu;
    Positions pos;
    float mouse_x = 0, mouse_y = 0;   // the mouse rod's place, -1..1 (main thread)
};

} // namespace reel
