// The front end: the title screen, the main menu, settings, controls,
// credits and the pause menu over the game. Keyboard, gamepad and mouse.
// Our code. TECHNICAL.md 13.
#pragma once
#include "canvas.h"
#include "settings.h"
#include <string>
#include <vector>

namespace ui {

enum class Nav { Up, Down, Left, Right, Accept, Back };

struct Input {
    std::vector<Nav> nav;
    bool any_press = false;        // any key or button (the title screen)
    float mouse_x = -1, mouse_y = -1;
    bool mouse_moved = false, mouse_click = false;
    bool pad = false;              // the last input came from a gamepad (button hints)
    // for changing the controls: what was pressed this frame, by SDL's names
    std::string key_name;          // a key went down ("Z", "Left Shift")
    std::string pad_name;          // a pad button went down or a stick/trigger moved far ("a", "leftx-")
    bool cancel = false;           // Esc or the pad's Start: stop waiting for a press
    bool clear = false;            // Delete: unbind
};

enum class Request {
    None,
    Play,             // leave the menu, start (or restart) the game
    Resume,           // close the pause menu
    QuitToMenu,       // from the pause menu: stop the game, back to the main menu
    Quit,             // leave the program
    SettingsChanged,  // apply and save (display, sound)
    MusicChanged,     // the menu's music changed: start the new piece
    ArcadeChanged,    // the arcade board's settings changed (saved; used when the game starts)
    ControlsChanged,  // a key or pad binding changed (saved; used at once)
};

class FrontEnd {
public:
    void init(Settings* s) { settings = s; }
    void show_title();
    void show_main();
    void show_pause();
    bool in_pause() const { return pause_mode; }
    bool closing() const { return out_t >= 0; }
    bool capturing() const { return capture >= 0; }

    Request update(float dt, const Input& in);
    // over_game: the game's picture is under the menu (pause)
    void draw(Canvas& c, float time, bool over_game);
    // the menu music's level 0..1 (fades)
    float music_level() const;

private:
    enum Screen { TITLE, MAIN, SETTINGS, CONTROLS, CREDITS, PAUSE, ARCADE };
    enum Kind { BUTTON, TOGGLE, SLIDER, CHOICE, SECTION, BIND };
    enum Id { PLAY, OPEN_SETTINGS, OPEN_CONTROLS, OPEN_CREDITS, OPEN_ARCADE, QUIT, RESUME, QUIT_TO_MENU,
              FULLSCREEN, WIDESCREEN, SHOW_FPS, VOLUME, MENU_MUSIC, MUSIC_VOLUME,
              REGION, FREE_PLAY, DIFFICULTY, GAME_TIME, CONTINUE_TIME, ATTRACT_SOUND,
              BIND_ACTION, RESET_BINDS, BACK, NONE };
    struct Item { std::string label, hint; Kind kind; Id id; int action = -1; };
    struct Hit { float x, y, w, h; int index; };

    void go(Screen s, bool push = true);
    void back();
    const std::vector<Item>& items() const;
    int first_selectable(int from, int dir) const;
    Request activate(const Item& it, int dir, float mouse_x = -1);
    std::string value_text(const Item& it) const;
    bool toggle_value(Id id) const;

    void draw_left_shade(Canvas& c, float x0, float strength);
    void draw_logo(Canvas& c, float x, float y, float w, float alpha);
    void draw_list(Canvas& c, float x0, float y0, float alpha);
    void draw_panel_rows(Canvas& c, float x, float y, float w, float alpha);
    void draw_hints(Canvas& c, float alpha);
    void draw_credits(Canvas& c, float x, float y, float w, float alpha);
    float content_x(const Canvas& c) const;

    Settings* settings = nullptr;
    Screen screen = TITLE;
    std::vector<Screen> stack;
    bool pause_mode = false;
    int sel = 0;
    float t_screen = 0;      // seconds on this screen
    float t_total = 0;
    float title_out = -1;    // title -> main transition time (-1: not started)
    float out_t = -1;        // closing fade (Play / Quit / Resume): seconds since
    Request out_req = Request::None;
    float hl_y = -1, hl_h = 0;      // the highlight's animated position
    std::vector<float> item_anim;   // per item: selected 0..1
    std::vector<float> knob_anim;   // per item: toggle knobs, slider positions
    std::vector<Hit> hits;          // last frame's clickable rows
    bool pad_hints = false;
    float music_fade = 0;
    float frame_dt = 0;
    float slider_x = 0, slider_w = 0, choice_x = 0, choice_w = 0; // last frame's widgets (mouse)
    int capture = -1;               // the Controls row waiting for a key or button
    float capture_t = 0;
    float scroll = 0, scroll_target = 0; // the panel's scroll (long lists)
};

} // namespace ui
