// The player's controls: for each of the cabinet's inputs one keyboard key
// and one gamepad input, changed in the Controls screen and kept in
// save/settings.ini. Stored as SDL's own names (key names such as "Left" or
// "Space"; gamepad strings such as "a", "leftx-", "righttrigger") so this
// part needs no SDL; main.cpp turns them into key codes and pad reads.
// Our code. TECHNICAL.md 13.
#pragma once
#include <string>

namespace ui {

enum Action {
    ROD_LEFT, ROD_RIGHT, ROD_UP, ROD_DOWN, REEL, CAST, SELECT,
    LURE_LEFT, LURE_RIGHT, LURE_UP, LURE_DOWN,
    START, COIN, TEST, SERVICE,
    ACTION_COUNT
};

struct Binding {
    std::string key;   // SDL key name; "" = none
    std::string pad;   // SDL gamepad button or axis (+ "-"/"+" for a direction); "" = none
};

struct Bindings {
    Binding b[ACTION_COUNT];
    Bindings();                         // the defaults
    Binding& operator[](int a) { return b[a]; }
    const Binding& operator[](int a) const { return b[a]; }
};

const char* action_label(int a);        // "Rod left"
const char* action_key(int a);          // "rod_left" (settings.ini)
// what a key cap or a pad label shows: arrows for the arrow keys, "LB",
// "L stick ←" and so on
std::string key_label(const std::string& key);
std::string pad_label(const std::string& pad);
// keys and pad inputs kept for the menus and the window (not bindable)
bool key_reserved(const std::string& key);
bool pad_reserved(const std::string& pad);

} // namespace ui
