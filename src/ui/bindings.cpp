// The player's controls (see bindings.h).
#include "bindings.h"

namespace ui {

namespace {
struct Def { const char* label; const char* id; const char* key; const char* pad; };
// the defaults: the arrows move the rod and the lure stick alike, as before
// the controls could be changed; a pad's left stick is the rod, its right
// stick the lure stick
const Def DEFS[ACTION_COUNT] = {
    {"Rod left", "rod_left", "Left", "leftx-"},
    {"Rod right", "rod_right", "Right", "leftx+"},
    {"Rod up", "rod_up", "Up", "lefty-"},
    {"Rod down", "rod_down", "Down", "lefty+"},
    {"Reel in", "reel", "Space", "righttrigger"},
    {"Cast  ·  start a game", "cast", "Z", "a"},
    {"Choose a lure", "select", "X", "b"},
    {"Lure stick left", "lure_left", "Left", "rightx-"},
    {"Lure stick right", "lure_right", "Right", "rightx+"},
    {"Lure stick up", "lure_up", "Up", "righty-"},
    {"Lure stick down", "lure_down", "Down", "righty+"},
    {"Start", "start", "1", ""},
    {"Insert a coin", "coin", "5", "back"},
    {"Test (the arcade's menu)", "test", "F2", ""},
    {"Service", "service", "F3", ""},
};
}

Bindings::Bindings() {
    for (int a = 0; a < ACTION_COUNT; a++) { b[a].key = DEFS[a].key; b[a].pad = DEFS[a].pad; }
}

const char* action_label(int a) { return a >= 0 && a < ACTION_COUNT ? DEFS[a].label : ""; }
const char* action_key(int a) { return a >= 0 && a < ACTION_COUNT ? DEFS[a].id : ""; }

std::string key_label(const std::string& key) {
    if (key.empty()) return "—";
    if (key == "Left") return "←";
    if (key == "Right") return "→";
    if (key == "Up") return "↑";
    if (key == "Down") return "↓";
    return key;
}

std::string pad_label(const std::string& pad) {
    if (pad.empty()) return "—";
    struct N { const char* id; const char* label; };
    static const N names[] = {
        {"a", "A"}, {"b", "B"}, {"x", "X"}, {"y", "Y"}, {"back", "Back"}, {"guide", "Guide"}, {"start", "Start"},
        {"leftstick", "L3"}, {"rightstick", "R3"}, {"leftshoulder", "LB"}, {"rightshoulder", "RB"},
        {"dpup", "D-pad ↑"}, {"dpdown", "D-pad ↓"}, {"dpleft", "D-pad ←"}, {"dpright", "D-pad →"},
        {"misc1", "Misc"}, {"touchpad", "Touchpad"},
        {"paddle1", "Paddle 1"}, {"paddle2", "Paddle 2"}, {"paddle3", "Paddle 3"}, {"paddle4", "Paddle 4"},
        {"lefttrigger", "LT"}, {"righttrigger", "RT"},
        {"leftx-", "L stick ←"}, {"leftx+", "L stick →"}, {"lefty-", "L stick ↑"}, {"lefty+", "L stick ↓"},
        {"rightx-", "R stick ←"}, {"rightx+", "R stick →"}, {"righty-", "R stick ↑"}, {"righty+", "R stick ↓"},
    };
    for (const N& n : names) if (pad == n.id) return n.label;
    return pad;
}

bool key_reserved(const std::string& key) {
    return key == "Escape" || key == "F9" || key == "F11" || key == "M";
}

bool pad_reserved(const std::string& pad) { return pad == "start"; }

} // namespace ui
