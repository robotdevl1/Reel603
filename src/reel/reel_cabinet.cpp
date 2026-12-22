// Get Bass's cabinet on the core's controls (reel_module.h; TECHNICAL 15f):
// its actions (the first program's src/ui/bindings.cpp, branch old-program, same names and
// defaults) and their values turned into the board's bytes (the old
// apply() in src/main.cpp). Our code (MIT).
#include "reel_module.h"
#include "bass_eeprom.h"
#include "core/board/model3.h"
#include "core/ui/bindings.h"   // ui::ActionState (no SDL)
#include <algorithm>

namespace reel {

namespace {
enum { ROD_LEFT, ROD_RIGHT, ROD_UP, ROD_DOWN, REEL, CAST, SELECT,
       LURE_LEFT, LURE_RIGHT, LURE_UP, LURE_DOWN,
       START, COIN, TEST, SERVICE };
enum { ROD, LURE, CABINET };

ui::ActionSet bass_actions() {
    ui::ActionSet s;
    s.sections = {"Rod and reel", "Lure stick", "Cabinet"};
    s.start = START;
    // the arrows move the rod and the lure stick alike; a pad's left stick
    // is the rod, its right stick the lure stick
    s.actions = {
        {"rod_left", "Rod left", "Left", "leftx-", ROD},
        {"rod_right", "Rod right", "Right", "leftx+", ROD},
        {"rod_up", "Rod up", "Up", "lefty-", ROD},
        {"rod_down", "Rod down", "Down", "lefty+", ROD},
        {"reel", "Reel in", "Space", "righttrigger", ROD},
        {"cast", "Cast  ·  start a game", "Z", "a", ROD},
        {"select", "Choose a lure", "X", "b", ROD},
        {"lure_left", "Lure stick left", "Left", "rightx-", LURE},
        {"lure_right", "Lure stick right", "Right", "rightx+", LURE},
        {"lure_up", "Lure stick up", "Up", "righty-", LURE},
        {"lure_down", "Lure stick down", "Down", "righty+", LURE},
        {"start", "Start", "1", "", CABINET},
        {"coin", "Insert a coin", "5", "back", CABINET},
        {"test", "Test (the arcade's menu)", "F2", "", CABINET},
        {"service", "Service", "F3", "", CABINET},
    };
    return s;
}
}

const ui::ActionSet* Module::actions() {
    static const ui::ActionSet set = bass_actions();
    return &set;
}

// main thread, each frame: the switches into the bytes the shell copies to
// the board (IN0, IN2), the positions kept for inputs() (the analog bytes
// need the game's calibration, in the board's EEPROM: the game thread's)
void Module::cabinet(const ui::ActionState& st, m3::Inputs& in) {
    const float* v = st.val;
    const bool* on = st.on;
    in.in0 = 0xff;
    if (on[COIN]) in.in0 &= ~0x01;
    if (on[TEST]) in.in0 &= ~0x04;
    if (on[SERVICE]) in.in0 &= ~0x08;
    if (on[START]) in.in0 &= ~0x10;
    // the Upright starts a game with the rod's cast button (TECHNICAL 3a):
    // START presses it too, so "start" works as players expect
    in.in2 = 0xff;
    if (on[CAST] || on[START]) in.in2 &= ~0x01;
    if (on[SELECT]) in.in2 &= ~0x02;
    std::lock_guard<std::mutex> l(pos_mu);
    pos.rod_x = std::clamp(v[ROD_RIGHT] - v[ROD_LEFT], -1.0f, 1.0f);
    pos.rod_y = std::clamp(v[ROD_DOWN] - v[ROD_UP], -1.0f, 1.0f);
    pos.stick_x = std::clamp(v[LURE_RIGHT] - v[LURE_LEFT], -1.0f, 1.0f);
    pos.stick_y = std::clamp(v[LURE_DOWN] - v[LURE_UP], -1.0f, 1.0f);
    pos.reel = v[REEL];
}

// game thread, before each frame: the analog bytes on the game's own
// calibration (not 0x80); nobody at the cabinet outside a game (the shell's
// idle IN2 is a driving cabinet's lever: Get Bass's switches all off)
void Module::inputs(m3::Model3& b) {
    Positions p;
    const bool playing = mode && mode->load() == app::GAME;
    if (playing) { std::lock_guard<std::mutex> l(pos_mu); p = pos; }
    else b.inputs.in2 = 0xff;
    set_analog(b.eeprom, b.inputs.analog, p.rod_x, p.rod_y, p.reel, p.stick_x, p.stick_y);
    // the channels Get Bass has no control on: MAME's AN2, AN6, AN7 (unused, active low)
    b.inputs.analog[2] = b.inputs.analog[6] = b.inputs.analog[7] = 0xff;
}

bool Module::booted(m3::Model3& b) { return b.frame >= 435; }

} // namespace reel
