// Reel603's rows in the core's menus (core split phase 3 item 3c): the Game
// options page (the arcade's settings, with the old program's texts) and
// Settings' Water and Menu music (played from item 3d). The front end asks for them
// through ui::GameRows; the values live in reel::Options (reel_settings.h).
// Our code (MIT).
#pragma once
#include "core/ui/frontend.h"
#include "reel_settings.h"

namespace reel {

class Rows : public ui::GameRows {
public:
    explicit Rows(Options& o) : opt(o) {}
    void rows(Slot slot, const std::string& set, const ui::GameList& games, std::vector<ui::GameRow>& out) const override;
    int rows_key(const std::string&, const ui::GameList&) const override { return 0; }
    std::string value_text(const std::string& set, int id, int action) const override;
    bool toggle(const std::string& set, int id) const override;
    ui::Request activate(const std::string& set, int id, int action, int dir, ui::PageMove& move) override;
    // Settings' Quality has Shadows (it costs the graphics card), not Water (a taste, and nearly free: TECHNICAL 14)
    void set_quality(int level) override;
    bool quality_is(int level) const override;
    void keep_quality() override { kept_shadows = opt.shadows; }
    void restore_quality() override { opt.shadows = kept_shadows; }
    bool free_play(const std::string&) const override { return opt.free_play; }
    std::vector<ui::GameChoice> choices(const ui::GameList& games) const override;
    int chosen(const std::string&, const ui::GameList&) const override { return 0; }
    void choose(const ui::GameChoice&) override {}
    ui::GameNames names(const std::string&) const override { return {"GET BASS", "SEGA BASS FISHING", "1997"}; }
private:
    int kept_shadows = 0;   // a player's Custom, to step back to
    Options& opt;
};

} // namespace reel
