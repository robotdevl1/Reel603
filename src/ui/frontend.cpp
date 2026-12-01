// The front end (see frontend.h).
#include "frontend.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>

namespace ui {

namespace {
const Color ACCENT = Color::hex(0xFFB454);
const Color INK = Color::hex(0xF4F1EA);
const Color PANEL = Color::hex(0x0B1222, 0.74f);
const float OUT_PLAY = 0.7f, OUT_QUIT = 0.35f, TITLE_DUR = 0.9f;
}

const std::vector<FrontEnd::Item>& FrontEnd::items() const {
    static const std::vector<Item> main_items = {
        {"Play", "Boot the arcade board, then cast to start fishing.", BUTTON, PLAY},
        {"Settings", "Display, sound and the menu's music.", BUTTON, OPEN_SETTINGS},
        {"Game options", "The arcade board's own settings: language, free play, difficulty, time.", BUTTON, OPEN_ARCADE},
        {"Controls", "See and change the keys and gamepad buttons.", BUTTON, OPEN_CONTROLS},
        {"Credits", "Who made what, and the licences.", BUTTON, OPEN_CREDITS},
        {"Quit", "Back to the desktop.", BUTTON, QUIT},
    };
    static const std::vector<Item> pause_items = {
        {"Resume", "Back to the lake.", BUTTON, RESUME},
        {"Settings", "Display, sound and the menu's music.", BUTTON, OPEN_SETTINGS},
        {"Game options", "The arcade board's own settings (they apply when the game next starts).", BUTTON, OPEN_ARCADE},
        {"Controls", "See and change the keys and gamepad buttons.", BUTTON, OPEN_CONTROLS},
        {"Quit to menu", "End this game and go back to the main menu.", BUTTON, QUIT_TO_MENU},
        {"Quit game", "Back to the desktop.", BUTTON, QUIT},
    };
    static const std::vector<Item> settings_items = {
        {"Display", "", SECTION, NONE},
        {"Fullscreen", "Fill the whole screen. F11 or Alt+Enter also switch it.", TOGGLE, FULLSCREEN},
        {"Widescreen", "The 3D fills a wide screen; the HUD keeps the arcade's 4:3. F9 also switches it.", TOGGLE, WIDESCREEN},
        {"Show frame rate", "A small counter in the corner while you play.", TOGGLE, SHOW_FPS},
        {"Sound", "", SECTION, NONE},
        {"Volume", "Everything: the game and the menus.", SLIDER, VOLUME},
        {"Menu music", "A piece of the game's own music, played by its sound board, for the menus.", CHOICE, MENU_MUSIC},
        {"Music volume", "How loud the menu music plays.", SLIDER, MUSIC_VOLUME},
        {"Back", "Settings are saved as you change them.", BUTTON, BACK},
    };
    static const std::vector<Item> arcade_items = {
        {"Language", "", SECTION, NONE},
        {"Region", "Japan shows the game's Japanese text; USA, Export and Australia its English text (USA adds an FBI screen).", CHOICE, REGION},
        {"Play", "", SECTION, NONE},
        {"Free play", "No coins needed: cast to start a game. Off: insert a coin first (5 or Back).", TOGGLE, FREE_PLAY},
        {"Difficulty", "How hard the bass are to land.", CHOICE, DIFFICULTY},
        {"Game time", "The time on the clock when a game starts.", CHOICE, GAME_TIME},
        {"Continue time", "The time a continue adds.", CHOICE, CONTINUE_TIME},
        {"Attract sound", "Sound in the attract mode, between games.", TOGGLE, ATTRACT_SOUND},
        {"Back", "Kept in the board's EEPROM, as on the cabinet; they apply when the game starts.", BUTTON, BACK},
    };
    static const std::vector<Item> controls_items = [] {
        const char* bind_hint = "Select, then press the key or the gamepad button (or move a stick) to use. Esc cancels, Delete unbinds.";
        std::vector<Item> v;
        auto sec = [&](const char* name) { v.push_back({name, "", SECTION, NONE}); };
        auto bind = [&](int a) { v.push_back({action_label(a), bind_hint, BIND, BIND_ACTION, a}); };
        sec("Rod and reel");
        for (int a : {ROD_LEFT, ROD_RIGHT, ROD_UP, ROD_DOWN, REEL, CAST, SELECT}) bind(a);
        sec("Lure stick");
        for (int a : {LURE_LEFT, LURE_RIGHT, LURE_UP, LURE_DOWN}) bind(a);
        sec("Cabinet");
        for (int a : {START, COIN, TEST, SERVICE}) bind(a);
        sec("");
        v.push_back({"Reset to defaults", "Every key and button back to how it came.", BUTTON, RESET_BINDS});
        v.push_back({"Back", "Esc or the pad's Start: pause menu. F9 widescreen, F11 fullscreen, M: the rod with the mouse.", BUTTON, BACK});
        return v;
    }();
    static const std::vector<Item> back_only = {{"Back", "", BUTTON, BACK}};
    switch (screen) {
    case MAIN: return main_items;
    case PAUSE: return pause_items;
    case SETTINGS: return settings_items;
    case ARCADE: return arcade_items;
    case CONTROLS: return controls_items;
    default: return back_only;
    }
}

void FrontEnd::show_title() {
    pause_mode = false;
    stack.clear();
    screen = TITLE;
    sel = 0;
    t_screen = 0;
    title_out = -1;
    out_t = -1;
    music_fade = 0;
    hits.clear();
}

void FrontEnd::show_main() {
    pause_mode = false;
    stack.clear();
    go(MAIN, false);
    title_out = -1;
    out_t = -1;
    music_fade = 0;
}

void FrontEnd::show_pause() {
    pause_mode = true;
    stack.clear();
    go(PAUSE, false);
    title_out = -1;
    out_t = -1;
}

void FrontEnd::go(Screen s, bool push) {
    if (push) stack.push_back(screen);
    screen = s;
    t_screen = 0;
    sel = first_selectable(0, 1);
    hl_y = -1;
    item_anim.assign(items().size(), 0.0f);
    knob_anim.assign(items().size(), -1.0f);
    hits.clear();
    capture = -1;
    scroll = scroll_target = 0;
}

void FrontEnd::back() {
    if (screen == PAUSE) { out_req = Request::Resume; out_t = 0; return; }
    if (screen == MAIN) { // Back on the main menu moves to Quit
        sel = int(items().size()) - 1;
        return;
    }
    if (stack.empty()) return;
    Screen prev = stack.back();
    stack.pop_back();
    Screen from = screen;
    go(prev, false);
    // come back to the item that opened the screen
    Id want = from == SETTINGS ? OPEN_SETTINGS : from == CONTROLS ? OPEN_CONTROLS : from == ARCADE ? OPEN_ARCADE : OPEN_CREDITS;
    for (size_t i = 0; i < items().size(); i++)
        if (items()[i].id == want) sel = int(i);
}

int FrontEnd::first_selectable(int from, int dir) const {
    const auto& it = items();
    int n = int(it.size());
    for (int k = 0; k < n; k++) {
        int i = ((from + k * dir) % n + n) % n;
        if (it[size_t(i)].kind != SECTION) return i;
    }
    return 0;
}

std::string FrontEnd::value_text(const Item& it) const {
    switch (it.id) {
    case VOLUME: return std::to_string(settings->volume);
    case MUSIC_VOLUME: return std::to_string(settings->music_volume);
    case MENU_MUSIC: {
        if (settings->menu_track < 0) return "Off";
        char b[32];
        snprintf(b, sizeof b, "Track %02X", settings->menu_track);
        return b;
    }
    case REGION: {
        static const char* names[] = {"Japan", "USA", "Export", "Australia"};
        return names[std::clamp(settings->region, 0, 3)];
    }
    case DIFFICULTY: {
        static const char* names[] = {"Very easy", "Medium easy", "Normal", "Medium hard", "Very hard"};
        return names[std::clamp(settings->difficulty, 0, 4)];
    }
    case GAME_TIME: case CONTINUE_TIME: {
        int secs = 60 + 10 * (it.id == GAME_TIME ? settings->game_time : settings->continue_time);
        char b[16];
        snprintf(b, sizeof b, "%d:%02d", secs / 60, secs % 60);
        return b;
    }
    default: return "";
    }
}

bool FrontEnd::toggle_value(Id id) const {
    switch (id) {
    case FULLSCREEN: return settings->fullscreen;
    case WIDESCREEN: return settings->widescreen;
    case SHOW_FPS: return settings->show_fps;
    case FREE_PLAY: return settings->free_play;
    case ATTRACT_SOUND: return settings->attract_sound;
    default: return false;
    }
}

Request FrontEnd::activate(const Item& it, int dir, float mx) {
    switch (it.id) {
    case PLAY: out_req = Request::Play; out_t = 0; return Request::None;
    case QUIT: out_req = Request::Quit; out_t = 0; return Request::None;
    case QUIT_TO_MENU: out_req = Request::QuitToMenu; out_t = 0; return Request::None;
    case RESUME: out_req = Request::Resume; out_t = 0; return Request::None;
    case OPEN_SETTINGS: go(SETTINGS); return Request::None;
    case OPEN_CONTROLS: go(CONTROLS); return Request::None;
    case OPEN_CREDITS: go(CREDITS); return Request::None;
    case OPEN_ARCADE: go(ARCADE); return Request::None;
    case BIND_ACTION:
        for (size_t i = 0; i < items().size(); i++)
            if (items()[i].id == BIND_ACTION && items()[i].action == it.action) capture = int(i);
        capture_t = 0;
        return Request::None;
    case RESET_BINDS: settings->bind = Bindings(); return Request::ControlsChanged;
    case FREE_PLAY: settings->free_play = !settings->free_play; return Request::ArcadeChanged;
    case ATTRACT_SOUND: settings->attract_sound = !settings->attract_sound; return Request::ArcadeChanged;
    case REGION: case DIFFICULTY: case GAME_TIME: case CONTINUE_TIME: {
        if (mx >= 0 && choice_w > 0) dir = mx < choice_x + choice_w * 0.4f ? -1 : 1;
        if (!dir) dir = 1;
        int& v = it.id == REGION ? settings->region : it.id == DIFFICULTY ? settings->difficulty
               : it.id == GAME_TIME ? settings->game_time : settings->continue_time;
        int n = it.id == REGION ? 4 : it.id == DIFFICULTY ? 5 : 18;
        v = (v + dir + n) % n;
        return Request::ArcadeChanged;
    }
    case BACK: back(); return Request::None;
    case FULLSCREEN: settings->fullscreen = !settings->fullscreen; return Request::SettingsChanged;
    case WIDESCREEN: settings->widescreen = !settings->widescreen; return Request::SettingsChanged;
    case SHOW_FPS: settings->show_fps = !settings->show_fps; return Request::SettingsChanged;
    case VOLUME: case MUSIC_VOLUME: {
        int& v = it.id == VOLUME ? settings->volume : settings->music_volume;
        if (mx >= 0 && slider_w > 0 && mx >= slider_x - 12 && mx <= slider_x + slider_w + 12)
            v = std::clamp(int(std::lround((mx - slider_x) / slider_w * 20.0f)) * 5, 0, 100);
        else if (dir) v = std::clamp(v + dir * 5, 0, 100);
        else return Request::None;
        return Request::SettingsChanged;
    }
    case MENU_MUSIC: {
        if (mx >= 0 && choice_w > 0) dir = mx < choice_x + choice_w * 0.4f ? -1 : 1;
        if (!dir) dir = 1;
        // the choices: Off, then the tracks
        std::vector<int> opts = {-1};
        for (int t : MENU_TRACKS) opts.push_back(t);
        int at = 0;
        for (size_t i = 0; i < opts.size(); i++) if (opts[i] == settings->menu_track) at = int(i);
        at = (at + dir + int(opts.size())) % int(opts.size());
        settings->menu_track = opts[size_t(at)];
        return Request::MusicChanged;
    }
    default: return Request::None;
    }
}

Request FrontEnd::update(float dt, const Input& in) {
    frame_dt = std::min(dt, 0.1f);
    t_total += frame_dt;
    t_screen += frame_dt;
    music_fade = std::min(1.0f, music_fade + frame_dt / 2.5f);
    if (!in.nav.empty() || in.any_press) pad_hints = in.pad;
    else if (in.mouse_moved || in.mouse_click) pad_hints = false;

    // a closing fade: the request goes out when it has finished
    if (out_t >= 0) {
        out_t += frame_dt;
        float dur = out_req == Request::Play ? OUT_PLAY : out_req == Request::Resume ? 0.12f : OUT_QUIT;
        if (out_t >= dur) { Request r = out_req; out_req = Request::None; out_t = -1; return r; }
        return Request::None;
    }
    if (title_out >= 0) {
        title_out += frame_dt;
        if (title_out >= TITLE_DUR) title_out = -1;
    }
    if (screen == TITLE) {
        if (in.any_press || in.mouse_click) {
            go(MAIN, false);
            title_out = 0;
        }
        return Request::None;
    }

    // waiting for the key or button for a control
    if (capture >= 0) {
        capture_t += frame_dt;
        Binding& b = settings->bind[items()[size_t(capture)].action];
        if (in.cancel || in.mouse_click || capture_t > 8.0f) { capture = -1; return Request::None; }
        if (in.clear) { b.key.clear(); b.pad.clear(); capture = -1; return Request::ControlsChanged; }
        if (!in.key_name.empty() && !key_reserved(in.key_name)) { b.key = in.key_name; capture = -1; return Request::ControlsChanged; }
        if (!in.pad_name.empty() && !pad_reserved(in.pad_name)) { b.pad = in.pad_name; capture = -1; return Request::ControlsChanged; }
        return Request::None;
    }

    Request r = Request::None;
    const auto& it = items();
    // the mouse picks what it is over
    int over = -1;
    for (const Hit& h : hits)
        if (in.mouse_x >= h.x && in.mouse_x < h.x + h.w && in.mouse_y >= h.y && in.mouse_y < h.y + h.h) over = h.index;
    if (in.mouse_moved && over >= 0 && it[size_t(over)].kind != SECTION) sel = over;
    if (in.mouse_click && over >= 0 && it[size_t(over)].kind != SECTION) {
        sel = over;
        return activate(it[size_t(over)], 0, in.mouse_x);
    }
    for (Nav n : in.nav) {
        const auto& cur = items();
        if (sel >= int(cur.size())) sel = first_selectable(0, 1);
        const Item& item = cur[size_t(sel)];
        switch (n) {
        case Nav::Up: sel = first_selectable(sel - 1, -1); break;
        case Nav::Down: sel = first_selectable(sel + 1, 1); break;
        case Nav::Left: case Nav::Right: {
            int dir = n == Nav::Left ? -1 : 1;
            if (item.kind == TOGGLE) {
                if ((dir > 0) != toggle_value(item.id)) r = activate(item, dir);
            } else if (item.kind == SLIDER || item.kind == CHOICE) {
                r = activate(item, dir);
            }
            break;
        }
        case Nav::Accept:
            if (item.kind != SLIDER) r = activate(item, 1);
            break;
        case Nav::Back: back(); break;
        }
        if (r != Request::None || out_t >= 0) break;
    }
    return r;
}

float FrontEnd::music_level() const {
    float k = music_fade;
    if (out_t >= 0 && (out_req == Request::Play || out_req == Request::Quit)) k *= std::max(0.0f, 1.0f - out_t / OUT_PLAY);
    return k * k;
}

float FrontEnd::content_x(const Canvas& c) const {
    float safe = std::min(c.W(), c.H() * 16.0f / 9.0f);
    return (c.W() - safe) * 0.5f + 128.0f * c.s();
}

// ---- drawing

void FrontEnd::draw_left_shade(Canvas& c, float x0, float strength) {
    float s = c.s();
    Color d = Color::hex(0x050912);
    c.rect_h(0, 0, x0 + 520 * s, c.H(), d.alpha(0.82f * strength), d.alpha(0.55f * strength));
    c.rect_h(x0 + 520 * s, 0, 640 * s, c.H(), d.alpha(0.55f * strength), d.alpha(0.0f));
    c.rect_v(0, c.H() - 190 * s, c.W(), 190 * s, d.alpha(0.0f), d.alpha(0.55f * strength));
}

void FrontEnd::draw_logo(Canvas& c, float x, float y, float w, float alpha) {
    float s = c.s();
    if (c.logo_ok()) {
        float h = w * float(c.logo.h) / float(c.logo.w);
        c.image(c.logo, x + 3 * s, y + 9 * s, w, h, Color(0.02f, 0.04f, 0.10f, 0.35f * alpha));
        c.image(c.logo, x, y, w, h, Color(1, 1, 1, alpha));
    } else { // no logo extracted: the name in type
        float k = w / (560 * s);
        c.text(ui::TITLE, x, y, "GET BASS", INK.alpha(alpha));
        c.text(HEADING, x + 4 * s * k, y + c.line_h(ui::TITLE), "SEGA BASS FISHING", ACCENT.alpha(alpha), LEFT, 3);
    }
}

void FrontEnd::draw_list(Canvas& c, float x0, float y0, float alpha) {
    float s = c.s(), dt = frame_dt;
    const auto& it = items();
    float item_h = 70 * s, pill_w = 470 * s, pill_h = 58 * s;
    hits.clear();
    float sel_y = y0 + float(sel) * item_h;
    if (hl_y < 0) hl_y = sel_y;
    hl_y = approach(hl_y, sel_y, 22.0f, dt);
    // the highlight: a soft pill with an accent mark
    c.rect_h(x0 - 30 * s, hl_y, pill_w, pill_h, Color(0.05f, 0.08f, 0.16f, 0.55f * alpha), Color(0.05f, 0.08f, 0.16f, 0.10f * alpha), pill_h / 2);
    c.rect_h(x0 - 30 * s, hl_y, pill_w, pill_h, Color(1, 1, 1, 0.16f * alpha), Color(1, 1, 1, 0.03f * alpha), pill_h / 2);
    c.rect(x0 - 30 * s, hl_y, pill_w, pill_h, Color(1, 1, 1, 0.14f * alpha), pill_h / 2, 1.2f * s);
    c.rect(x0 - 12 * s, hl_y + pill_h * 0.5f - 13 * s, 5 * s, 26 * s, ACCENT.alpha(alpha), 2.5f * s);
    for (size_t i = 0; i < it.size(); i++) {
        float y = y0 + float(i) * item_h;
        float& a = item_anim[i];
        a = approach(a, int(i) == sel ? 1.0f : 0.0f, 14.0f, dt);
        float ty = y + (pill_h - c.line_h(ITEM)) * 0.5f - 1 * s;
        Color col = Color(INK.r, INK.g, INK.b, (0.62f + 0.38f * a) * alpha);
        c.text(ITEM, x0 + 14 * s + a * 10 * s + 1.5f * s, ty + 2.5f * s, it[i].label, Color(0.01f, 0.02f, 0.06f, 0.45f * alpha));
        c.text(ITEM, x0 + 14 * s + a * 10 * s, ty, it[i].label, col);
        hits.push_back(Hit{x0 - 30 * s, y, pill_w, item_h - 4 * s, int(i)});
    }
    // what the selected item does
    if (sel < int(it.size()) && !it[size_t(sel)].hint.empty()) {
        float hy = y0 + float(it.size()) * item_h + 26 * s;
        c.text(BODY, x0 - 10 * s + 1.2f * s, hy + 2 * s, it[size_t(sel)].hint, Color(0.01f, 0.02f, 0.06f, 0.5f * alpha));
        c.text(BODY, x0 - 10 * s, hy, it[size_t(sel)].hint, INK.alpha(0.72f * alpha));
    }
}

void FrontEnd::draw_panel_rows(Canvas& c, float x, float y, float w, float alpha) {
    float s = c.s(), dt = frame_dt;
    const auto& it = items();
    bool binds = screen == CONTROLS;
    float row_h = (binds ? 56 : 64) * s, sec_h = (binds ? 48 : 54) * s;
    auto height = [&](const Item& i) { return i.kind == SECTION ? (i.label.empty() ? sec_h * 0.4f : sec_h) : row_h; };
    float content = 20 * s;
    for (const Item& i : it) content += height(i);
    content += 16 * s;
    // a long list scrolls inside a panel that fits the window
    float view = std::min(content, c.H() - y - 150 * s);
    float sel_top = 20 * s, sel_hh = row_h;
    for (size_t i = 0; i < it.size(); i++) {
        if (int(i) == sel) { sel_hh = height(it[i]); break; }
        sel_top += height(it[i]);
    }
    if (content > view) {
        float margin = row_h * 1.5f;
        if (sel_top - scroll_target < margin) scroll_target = sel_top - margin;
        if (sel_top + sel_hh - scroll_target > view - margin) scroll_target = sel_top + sel_hh - view + margin;
        scroll_target = std::clamp(scroll_target, 0.0f, content - view);
    } else {
        scroll_target = 0;
    }
    scroll = approach(scroll, scroll_target, 18.0f, dt);
    float total = view;
    c.shadow(x, y + 14 * s, w, total, 26 * s, 46 * s, Color(0, 0, 0, 0.45f * alpha));
    c.rect(x, y, w, total, PANEL.alpha(alpha), 26 * s);
    c.rect(x, y, w, total, Color(1, 1, 1, 0.08f * alpha), 26 * s, 1.2f * s);
    hits.clear();
    // rows show inside the panel, fading out at its edges
    float top = y + 6 * s, bottom = y + total - 6 * s;
    auto vis = [&](float ry, float rh) {
        float inside = std::min(ry + rh - top, bottom - ry) / rh; // 1: wholly inside
        return std::clamp((inside - 0.6f) / 0.4f, 0.0f, 1.0f);
    };
    float sel_y = y + sel_top - scroll;
    if (hl_y < 0) hl_y = sel_y;
    hl_y = approach(hl_y, sel_y, 22.0f, dt);
    float hv = vis(hl_y, row_h) * alpha;
    if (hv > 0) {
        c.rect_h(x + 14 * s, hl_y + 4 * s, w - 28 * s, row_h - 8 * s, Color(1, 1, 1, 0.13f * hv), Color(1, 1, 1, 0.05f * hv), 16 * s);
        c.rect(x + 22 * s, hl_y + row_h * 0.5f - 12 * s, 4.5f * s, 24 * s, ACCENT.alpha(hv), 2.25f * s);
    }

    float yy = y + 20 * s - scroll;
    float right = x + w - 40 * s;
    float wid = 290 * s;
    float key_x = right - 470 * s, pad_x = right - 230 * s; // the Controls screen's two columns
    if (binds) {
        float hy = y - c.line_h(CAPTION) - 12 * s;
        c.text(CAPTION, key_x, hy, "KEYBOARD", ACCENT.alpha(0.9f * alpha), LEFT, 3.5f);
        c.text(CAPTION, pad_x, hy, "GAMEPAD", ACCENT.alpha(0.9f * alpha), LEFT, 3.5f);
    }
    for (size_t i = 0; i < it.size(); i++) {
        const Item& item = it[i];
        float h = height(item);
        float va = vis(yy, h) * alpha;
        if (item.kind == SECTION) {
            if (va > 0 && !item.label.empty()) {
                std::string up;
                for (char ch : item.label) up += char(toupper(ch));
                c.text(CAPTION, x + 40 * s, yy + sec_h - c.line_h(CAPTION) - 10 * s, up, ACCENT.alpha(0.9f * va), LEFT, 3.5f);
            }
            yy += h;
            continue;
        }
        float& a = item_anim[i];
        a = approach(a, int(i) == sel ? 1.0f : 0.0f, 14.0f, dt);
        if (va <= 0) { yy += h; continue; }
        float cy = yy + row_h * 0.5f;
        Color lab = INK.alpha((0.66f + 0.34f * a) * va);
        c.text(BODY, x + 40 * s + a * 6 * s, cy - c.line_h(BODY) * 0.5f, item.label, lab);
        float& k = knob_anim[i];
        switch (item.kind) {
        case TOGGLE: {
            bool on = toggle_value(item.id);
            if (k < 0) k = on ? 1.0f : 0.0f;
            k = approach(k, on ? 1.0f : 0.0f, 16.0f, dt);
            float tw = 62 * s, th = 34 * s, tx = right - tw, ty = cy - th / 2;
            Color off = Color(1, 1, 1, 0.16f);
            Color mix = Color(off.r + (ACCENT.r - off.r) * k, off.g + (ACCENT.g - off.g) * k, off.b + (ACCENT.b - off.b) * k, (0.16f + 0.84f * k) * va);
            c.rect(tx, ty, tw, th, mix, th / 2);
            float kx = tx + th / 2 + k * (tw - th);
            c.shadow(kx - 12 * s, cy - 12 * s + 2 * s, 24 * s, 24 * s, 12 * s, 4 * s, Color(0, 0, 0, 0.35f * va));
            c.circle(kx, cy, 12.5f * s, Color(1, 1, 1, va));
            c.text(SMALL, tx - 16 * s, cy - c.line_h(SMALL) * 0.5f, on ? "On" : "Off", INK.alpha(0.55f * va), RIGHT);
            break;
        }
        case SLIDER: {
            int v = item.id == VOLUME ? settings->volume : settings->music_volume;
            float target = float(v) / 100.0f;
            if (k < 0) k = target;
            k = approach(k, target, 18.0f, dt);
            float sw = wid - 70 * s, sx = right - sw;
            slider_x = sx; slider_w = sw;
            c.rect(sx, cy - 3 * s, sw, 6 * s, Color(1, 1, 1, 0.16f * va), 3 * s);
            c.rect_h(sx, cy - 3 * s, std::max(sw * k, 6 * s), 6 * s, ACCENT.alpha(0.75f * va), ACCENT.alpha(va), 3 * s);
            c.shadow(sx + sw * k - 11 * s, cy - 9 * s, 22 * s, 22 * s, 11 * s, 4 * s, Color(0, 0, 0, 0.35f * va));
            c.circle(sx + sw * k, cy, (10.0f + 2.0f * a) * s, Color(1, 1, 1, va));
            c.text(SMALL, sx - 22 * s, cy - c.line_h(SMALL) * 0.5f, value_text(item), INK.alpha(0.8f * va), RIGHT);
            break;
        }
        case CHOICE: {
            float cx0 = right - wid;
            choice_x = cx0; choice_w = wid;
            c.rect(cx0, cy - 20 * s, wid, 40 * s, Color(1, 1, 1, (0.05f + 0.05f * a) * va), 20 * s);
            c.text(HEADING, cx0 + 18 * s, cy - c.line_h(HEADING) * 0.5f - 2 * s, "‹", INK.alpha((0.35f + 0.5f * a) * va));
            c.text(HEADING, right - 18 * s, cy - c.line_h(HEADING) * 0.5f - 2 * s, "›", INK.alpha((0.35f + 0.5f * a) * va), RIGHT);
            c.text(BODY, cx0 + wid * 0.5f, cy - c.line_h(BODY) * 0.5f, value_text(item), INK.alpha(va), CENTER);
            break;
        }
        case BIND: {
            const Binding& b = settings->bind[item.action];
            if (capture == int(i)) {
                float pulse = 0.55f + 0.45f * std::sin(t_total * 5.0f);
                c.rect(key_x - 12 * s, cy - 21 * s, right - key_x + 24 * s, 42 * s, ACCENT.alpha(0.16f * va), 21 * s);
                c.rect(key_x - 12 * s, cy - 21 * s, right - key_x + 24 * s, 42 * s, ACCENT.alpha(0.7f * pulse * va), 21 * s, 1.5f * s);
                c.text(SMALL, key_x + 8 * s, cy - c.line_h(SMALL) * 0.5f, "Press a key or a gamepad button…", INK.alpha(va));
            } else {
                Color kc = INK.alpha((b.key.empty() ? 0.35f : 0.95f) * va);
                if (b.key.empty()) c.text(BODY, key_x, cy - c.line_h(BODY) * 0.5f, "—", kc);
                else c.keycap(key_x, cy - 17 * s, key_label(b.key), kc);
                Color pc = INK.alpha((b.pad.empty() ? 0.35f : 0.95f) * va);
                if (b.pad.empty()) c.text(BODY, pad_x, cy - c.line_h(BODY) * 0.5f, "—", pc);
                else c.keycap(pad_x, cy - 17 * s, pad_label(b.pad), pc);
            }
            break;
        }
        default: break;
        }
        if (va > 0.5f) hits.push_back(Hit{x + 14 * s, yy, w - 28 * s, row_h, int(i)});
        yy += h;
    }
    // where the list stands, when it scrolls
    if (content > view + 1) {
        float th = view * view / content, ty = y + (view - th) * (scroll / (content - view));
        c.rect(x + w - 12 * s, ty + 14 * s, 4 * s, th - 28 * s, Color(1, 1, 1, 0.22f * alpha), 2 * s);
    }
    if (sel < int(it.size()) && !it[size_t(sel)].hint.empty())
        c.text(SMALL, x + 8 * s, y + total + 22 * s, it[size_t(sel)].hint, INK.alpha(0.62f * alpha));
}

void FrontEnd::draw_credits(Canvas& c, float x, float y, float w, float alpha) {
    float s = c.s();
    struct Line { Style st; const char* text; bool accent; };
    static const Line lines[] = {
        {CAPTION, "THE GAME", true},
        {BODY, "Get Bass: Sega Bass Fishing  © SEGA 1997", false},
        {SMALL, "The program, the music and the logo you see come from your own ROMs.", false},
        {CAPTION, "THIS PORT", true},
        {BODY, "SegaBassNative: our own PowerPC, Model 3 board, Real3D, SCSP and front end,", false},
        {BODY, "drawn with Vulkan, with SDL3 for the window, sound and controls.", false},
        {CAPTION, "WITH THANKS", true},
        {SMALL, "MAME (BSD-3-Clause): the hardware reference. R. Belmont, Ville Linde, ElSemi and the MAME team.", false},
        {SMALL, "Musashi 68000 core by Karl Stenerud (MIT)  ·  stb_truetype and stb_image by Sean Barrett.", false},
        {SMALL, "Outfit typeface by the Outfit Project Authors (SIL Open Font License 1.1).", false},
        {SMALL, "SDL3 (zlib licence)  ·  Vulkan headers by Khronos.", false},
    };
    float total = 40 * s;
    for (const Line& l : lines) total += l.st == CAPTION ? 52 * s : c.line_h(l.st) + 8 * s;
    total += 24 * s;
    c.shadow(x, y + 14 * s, w, total, 26 * s, 46 * s, Color(0, 0, 0, 0.45f * alpha));
    c.rect(x, y, w, total, PANEL.alpha(alpha), 26 * s);
    c.rect(x, y, w, total, Color(1, 1, 1, 0.08f * alpha), 26 * s, 1.2f * s);
    float yy = y + 22 * s;
    for (const Line& l : lines) {
        if (l.st == CAPTION) {
            yy += 22 * s;
            c.text(CAPTION, x + 40 * s, yy, l.text, ACCENT.alpha(0.9f * alpha), LEFT, 3.5f);
            yy += 30 * s;
        } else {
            c.text(l.st, x + 40 * s, yy, l.text, INK.alpha((l.st == BODY ? 0.92f : 0.7f) * alpha));
            yy += c.line_h(l.st) + 8 * s;
        }
    }
}

void FrontEnd::draw_hints(Canvas& c, float alpha) {
    float s = c.s();
    float y = c.H() - 64 * s;
    float x = c.W() - content_x(c) + 40 * s;
    // right-aligned: built from the right
    struct H { std::string key, what; };
    std::vector<H> hs;
    const auto& it = items();
    bool adjust = (screen == SETTINGS || screen == ARCADE) && sel < int(it.size()) && (it[size_t(sel)].kind == SLIDER || it[size_t(sel)].kind == CHOICE || it[size_t(sel)].kind == TOGGLE);
    bool only_back = screen == CREDITS;
    if (capture >= 0) {
        hs.push_back({"Del", "Unbind"});
        hs.push_back({pad_hints ? "Start" : "Esc", "Cancel"});
    } else if (only_back) {
        hs.push_back({pad_hints ? "B" : "Esc", "Back"});
    } else if (pad_hints) {
        if (screen != TITLE) hs.push_back({"B", "Back"});
        hs.push_back({"A", screen == TITLE ? "Start" : "Select"});
        if (adjust) hs.push_back({"←→", "Change"});
        hs.push_back({"↑↓", "Move"});
    } else {
        if (screen != TITLE) hs.push_back({"Esc", "Back"});
        hs.push_back({"Enter", screen == TITLE ? "Start" : "Select"});
        if (adjust) hs.push_back({"←→", "Change"});
        hs.push_back({"↑↓", "Move"});
    }
    if (screen == TITLE) hs = {};
    for (const H& h : hs) {
        float tw = c.measure(SMALL, h.what);
        x -= tw;
        c.text(SMALL, x, y + (34 * s - c.line_h(SMALL)) * 0.5f, h.what, INK.alpha(0.7f * alpha));
        float kw = std::max(34 * s, c.measure(KEY, h.key) + 22 * s);
        x -= kw + 10 * s;
        c.keycap(x, y, h.key, INK.alpha(0.9f * alpha));
        x -= 30 * s;
    }
    c.text(CAPTION, content_x(c) - 10 * s, y + (34 * s - c.line_h(CAPTION)) * 0.5f,
           "SegaBassNative  ·  Get Bass: Sega Bass Fishing (upright, 1997)", INK.alpha(0.45f * alpha));
}

void FrontEnd::draw(Canvas& c, float time, bool over_game) {
    float s = c.s();
    float x0 = content_x(c);
    float enter = ease_out(t_screen / 0.45f);
    float slide = (1.0f - enter) * 28 * s;
    if (over_game) c.rect(0, 0, c.W(), c.H(), Color(0.01f, 0.02f, 0.05f, 0.55f));
    else c.background();

    float bob = std::sin(time * 0.9f) * 4 * s;
    if (screen == TITLE || title_out >= 0) {
        float p = screen == TITLE ? 0.0f : ease_in_out(title_out / TITLE_DUR);
        // the logo moves from the middle of the title screen to the menu's corner
        float tw = 780 * s, mw = 560 * s;
        float ratio = c.logo_ok() ? float(c.logo.h) / float(c.logo.w) : 0.45f;
        float tx = (c.W() - tw) * 0.5f, ty = c.H() * 0.42f - tw * ratio * 0.5f;
        float mx = x0 - 10 * s, my = 64 * s;
        float lw = tw + (mw - tw) * p;
        draw_left_shade(c, x0, p);
        c.rect_v(0, c.H() * 0.55f, c.W(), c.H() * 0.45f, Color(0.02f, 0.03f, 0.07f, 0.0f), Color(0.02f, 0.03f, 0.07f, 0.45f * (1 - p)));
        draw_logo(c, tx + (mx - tx) * p, ty + (my - ty) * p + bob, lw, 1.0f);
        float pulse = 0.55f + 0.45f * std::sin(time * 2.4f);
        float ta = (1 - p) * std::min(1.0f, t_screen / 1.2f);
        c.text(SMALL, c.W() * 0.5f, ty + tw * ratio + 70 * s, "PRESS ANY BUTTON", INK.alpha(pulse * ta), CENTER, 6);
        c.text(CAPTION, c.W() * 0.5f, c.H() - 64 * s, "SegaBassNative  ·  a native port of the 1997 arcade game", INK.alpha(0.4f * ta), CENTER);
        if (screen == MAIN) {
            float a = ease_out((title_out - 0.35f) / 0.55f);
            draw_list(c, x0, my + mw * ratio + 70 * s, a);
            draw_hints(c, a);
        }
    } else if (screen == MAIN || screen == PAUSE) {
        draw_left_shade(c, x0, over_game ? 1.15f : 1.0f);
        float lw = screen == PAUSE ? 420 * s : 560 * s;
        float ratio = c.logo_ok() ? float(c.logo.h) / float(c.logo.w) : 0.45f;
        draw_logo(c, x0 - 10 * s, 64 * s + bob * (screen == PAUSE ? 0.0f : 1.0f), lw, 1.0f);
        float ly = 64 * s + lw * ratio + 70 * s;
        if (screen == PAUSE) {
            c.text(CAPTION, x0 - 10 * s, ly - 46 * s, "PAUSED", ACCENT.alpha(enter), LEFT, 5);
        }
        draw_list(c, x0 + slide, ly, enter);
        draw_hints(c, enter);
    } else {
        draw_left_shade(c, x0, over_game ? 1.15f : 1.0f);
        const char* title = screen == SETTINGS ? "Settings" : screen == ARCADE ? "Game options" : screen == CONTROLS ? "Controls" : "Credits";
        c.text(ui::TITLE, x0 - 10 * s + slide, 70 * s, title, INK.alpha(enter));
        float py = 70 * s + c.line_h(ui::TITLE) + 30 * s;
        if (screen == SETTINGS || screen == ARCADE) draw_panel_rows(c, x0 - 30 * s + slide, py, 860 * s, enter);
        else if (screen == CONTROLS) draw_panel_rows(c, x0 - 30 * s + slide, py + 10 * s, 1040 * s, enter);
        else draw_credits(c, x0 - 30 * s + slide, py, std::min(1240 * s, c.W() - 2 * x0 + 60 * s), enter);
        if (screen == CREDITS) {
            // Back is the only item: the whole screen is its target
            hits.clear();
            hits.push_back(Hit{0, 0, c.W(), c.H(), 0});
        }
        draw_hints(c, enter);
    }
    // the closing fade to black (Play, Quit, Quit to menu)
    if (out_t >= 0 && out_req != Request::Resume) {
        float dur = out_req == Request::Play ? OUT_PLAY : OUT_QUIT;
        c.rect(0, 0, c.W(), c.H(), Color(0, 0, 0, ease_in_out(out_t / dur)));
    }
    // a fade in from black when the menu opens from nothing
    if (!over_game && t_total < 0.8f) c.rect(0, 0, c.W(), c.H(), Color(0, 0, 0, 1.0f - ease_out(t_total / 0.8f)));
}

} // namespace ui
