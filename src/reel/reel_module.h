// Reel603: Get Bass on core603 (app::GameModule, core game_module.h). Core
// split phase 3 step 1 (docs/plans/CORE_SPLIT.md): the headless tool only;
// the window's hooks are empty until step 3. Our code (MIT).
#pragma once
#include "core/app/game_module.h"
#include "core/video/wide_layout.h"
#include "reel_headless.h"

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
    void register_looks() override {}
    ui::GameLines* lines() override { return nullptr; }
    ui::GameRows* rows() override { return nullptr; }
    std::unique_ptr<m3::WideLayout> wide_layout() override { return nullptr; }
    void render_flags() override {}
    void prepare(app::Shell&) override {}
    std::vector<std::string> prepare_tags() override { return {}; }
    void prep_looked() override {}
    void attach(m3::Model3&) override {}
    void save_moved(const std::string&) override {}
    void board_ready() override {}
    void stop() override {}
    // ---- board life (empty until step 3)
    app::Link link() const override { return app::Link::NONE; }
    bool before_restart(m3::Model3&) override { return true; }
    void set_loaded(m3::Model3&) override {}
    void eeprom_in(m3::Model3&, bool) override {}
    void link_start(m3::Model3&) override {}
    void music(int) override {}
    bool hold(m3::Model3&) override { return false; }
    bool booted(m3::Model3&) override { return true; }
    bool fast(m3::Model3&) override { return false; }
    void inputs(m3::Model3&) override {}
    void after_frame(m3::Model3&) override {}
    void scene(m3::Model3&, m3::Scene&) override {}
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
    void frame_start(double) override {}
    bool frame_input(double) override { return true; }
    void screen_input(float, bool, bool, bool, ui::Input&) override {}
    void request(double) override {}
    void settings_changed() override {}
    void arcade_changed() override {}
    void game_chosen() override {}
    void game_changed() override {}
    void quit_to_menu() override {}
    bool pad_racing() override { return false; }
    bool pad_selecting() override { return false; }
private:
    Headless head;
};

} // namespace reel
