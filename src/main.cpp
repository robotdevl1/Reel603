// SegaBass: the game in an SDL3 window, drawn by our Vulkan renderer, with
// our front end (title, menus, settings, pause) around it.
// Runs from its folder: reads data/, writes save/. TECHNICAL.md 9 and 13.
#include "board/model3.h"
#include "video/scene.h"
#include "video/tilegen.h"
#include "video/vk_renderer.h"
#include "sound/sound_board.h"
#include "ui/canvas.h"
#include "ui/frontend.h"
#include "ui/logo.h"
#include "ui/settings.h"
#include "tools/image.h"
#include "tools/press.h"
#include <SDL3/SDL.h>
#include <SDL3/SDL_vulkan.h>
#include <algorithm>
#include <array>
#include <map>
#include <set>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include <sys/stat.h>

namespace {

struct Controls {
    // analog positions -1..1 and the reel 0..1, from keys, mouse and pads
    float rod_x = 0, rod_y = 0, stick_x = 0, stick_y = 0, reel = 0;
    bool cast = false, select = false, start = false, coin = false, test = false, service = false;
};

// the player's bindings (ui/bindings.h) turned into SDL scancodes and pad reads
struct PadInput { int button = -1, axis = -1; float sign = 1; };
struct ResolvedBindings {
    SDL_Scancode key[ui::ACTION_COUNT];
    PadInput pad[ui::ACTION_COUNT];
};

ResolvedBindings resolve(const ui::Bindings& b) {
    ResolvedBindings r;
    for (int a = 0; a < ui::ACTION_COUNT; a++) {
        r.key[a] = SDL_SCANCODE_UNKNOWN;
        if (!b[a].key.empty()) {
            SDL_Keycode k = SDL_GetKeyFromName(b[a].key.c_str());
            if (k != SDLK_UNKNOWN) r.key[a] = SDL_GetScancodeFromKey(k, nullptr);
        }
        PadInput p;
        std::string s = b[a].pad;
        if (!s.empty()) {
            char last = s.back();
            if (last == '+' || last == '-') {
                p.axis = SDL_GetGamepadAxisFromString(s.substr(0, s.size() - 1).c_str());
                p.sign = last == '-' ? -1.0f : 1.0f;
            } else {
                p.button = SDL_GetGamepadButtonFromString(s.c_str());
                if (p.button < 0) p.axis = SDL_GetGamepadAxisFromString(s.c_str()); // a trigger
            }
        }
        r.pad[a] = p;
    }
    return r;
}

// how far an action is pressed, 0..1: keys are all or nothing, sticks and
// triggers count from outside a dead zone
float action_value(const ResolvedBindings& rb, int a, const bool* kb, const std::vector<SDL_Gamepad*>& pads) {
    float v = 0;
    if (rb.key[a] != SDL_SCANCODE_UNKNOWN && kb[rb.key[a]]) v = 1;
    const PadInput& p = rb.pad[a];
    for (SDL_Gamepad* g : pads) {
        if (p.button >= 0 && SDL_GetGamepadButton(g, SDL_GamepadButton(p.button))) v = 1;
        if (p.axis >= 0) {
            float x = float(SDL_GetGamepadAxis(g, SDL_GamepadAxis(p.axis))) / 32767.0f * p.sign;
            v = std::max(v, std::clamp((x - 0.15f) / 0.85f, 0.0f, 1.0f));
        }
    }
    return v;
}

// the game's boot draws nothing until about frame 440 (two ~2.5 s delay
// loops and its self-tests; TECHNICAL.md 9): run it as fast as we can
constexpr uint64_t BOOT_FRAMES = 435;

void apply(m3::Model3& b, const Controls& c) {
    // the Upright starts a game with the rod's cast button (TECHNICAL.md 3a):
    // the start keys press it too, so "start" works as players expect
    b.inputs.in0 = 0xff;
    if (c.coin) b.inputs.in0 &= ~0x01;
    if (c.test) b.inputs.in0 &= ~0x04;
    if (c.service) b.inputs.in0 &= ~0x08;
    if (c.start) b.inputs.in0 &= ~0x10;
    b.inputs.in2 = 0xff;
    if (c.cast || c.start) b.inputs.in2 &= ~0x01;
    if (c.select) b.inputs.in2 &= ~0x02;
    // placed on the game's own calibration (its EEPROM), not on 0x80
    b.set_analog(c.rod_x, c.rod_y, c.reel, c.stick_x, c.stick_y);
}

std::string exe_dir() {
    const char* base = SDL_GetBasePath();
    return base ? std::string(base) : std::string("./");
}

void usage() {
    printf("SegaBass [--data DIR] [--save DIR] [--windowed] [--size WxH] [--4:3] [--no-menu] [--frames N]\n"
           "         [--press SCRIPT] [--shot-at F,F..] [--shot-dir DIR]   (tests: inputs as bass_headless, pictures)\n"
           "  default keys (change them in the menu's Controls): arrows rod, Z cast, X select, Space reel,\n"
           "        1 start, 5 coin, F2 test, F3 service; fixed: M mouse rod, F9 widescreen on/off,\n"
           "        F11 fullscreen, F12 picture (save/shots), Esc pause menu\n");
}

// the menu music is quiet next to the game (its own level); lifted to sit well
constexpr float MENU_MUSIC_GAIN = 3.0f;

enum class Mode { MENU, GAME, PAUSED };

} // namespace

int main(int argc, char** argv) {
    std::string root = exe_dir();
    std::string data = root + "data", save = root + "save";
    bool force_windowed = false, force_43 = false, no_menu = false;
    int win_w = 1280, win_h = 720;
    long long max_frames = -1;
    std::vector<m3::Press> script;          // --press: scripted inputs (tests)
    std::set<uint64_t> shot_at;              // --shot-at: game frames to save the picture of
    std::string shot_dir;
    for (int i = 1; i < argc; i++) {
        std::string a = argv[i];
        auto next = [&]() -> std::string { return i + 1 < argc ? argv[++i] : ""; };
        if (a == "--data") data = next();
        else if (a == "--save") save = next();
        else if (a == "--windowed") force_windowed = true;
        else if (a == "--size") { sscanf(next().c_str(), "%dx%d", &win_w, &win_h); force_windowed = true; }
        else if (a == "--4:3") force_43 = true;
        else if (a == "--no-menu") no_menu = true;
        else if (a == "--frames") { max_frames = atoll(next().c_str()); no_menu = true; }
        else if (a == "--press") { auto more = m3::parse_presses(next()); script.insert(script.end(), more.begin(), more.end()); }
        else if (a == "--shot-at") { std::string v = next(); for (char* p = v.data(); *p;) { shot_at.insert(strtoull(p, &p, 0)); if (*p == ',') p++; } }
        else if (a == "--shot-dir") shot_dir = next();
        else if (a == "--help" || a == "-h") { usage(); return 0; }
        else { fprintf(stderr, "unknown option %s\n", a.c_str()); usage(); return 2; }
    }

    static m3::Model3 board;
    std::string err;
    if (!board.load(data, err)) {
        fprintf(stderr, "%s\n", err.c_str());
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Sega Bass Fishing", err.c_str(), nullptr);
        return 1;
    }
    mkdir(save.c_str(), 0755);
    const std::string settings_path = save + "/settings.ini";
    ui::Settings settings;
    settings.load(settings_path);
    // options on the command line are for this run: what is saved keeps the player's own choice
    const ui::Settings stored = settings;
    if (force_windowed) settings.fullscreen = false;
    if (force_43) settings.widescreen = false;
    bool keep_fullscreen = force_windowed, keep_widescreen = force_43;

    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD | SDL_INIT_AUDIO)) { fprintf(stderr, "SDL: %s\n", SDL_GetError()); return 1; }
    SDL_WindowFlags flags = SDL_WINDOW_VULKAN | SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY;
    if (settings.fullscreen) flags |= SDL_WINDOW_FULLSCREEN;
    SDL_Window* win = SDL_CreateWindow("Sega Bass Fishing", win_w, win_h, flags);
    if (!win) { fprintf(stderr, "SDL window: %s\n", SDL_GetError()); return 1; }

    Uint32 next_count = 0;
    const char* const* sdl_exts = SDL_Vulkan_GetInstanceExtensions(&next_count);
    std::vector<const char*> exts(sdl_exts, sdl_exts + next_count);
    m3::VkRenderer gpu;
    if (!gpu.init(exts, err)) {
        fprintf(stderr, "%s\n", err.c_str());
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Sega Bass Fishing", err.c_str(), win);
        return 1;
    }
    VkSurfaceKHR surface;
    if (!SDL_Vulkan_CreateSurface(win, gpu.instance(), nullptr, &surface)) { fprintf(stderr, "surface: %s\n", SDL_GetError()); return 1; }
    int pw = 0, ph = 0;
    SDL_GetWindowSizeInPixels(win, &pw, &ph);
    if (!gpu.attach_surface(surface, pw, ph, err)) { fprintf(stderr, "%s\n", err.c_str()); return 1; }
    printf("GPU: %s\n", gpu.device_name.c_str());

    // the picture is always the window's size; 4:3 is pillarboxed inside it
    auto set_output = [&](int w, int h) {
        m3::RenderSettings rs;
        rs.width = std::max(w, 64); rs.height = std::max(h, 48);
        rs.widescreen = settings.widescreen;
        gpu.set_output(rs);
    };
    set_output(pw, ph);

    // the front end
    ui::Canvas canvas;
    if (!canvas.init(err)) { fprintf(stderr, "%s\n", err.c_str()); return 1; }
    {
        std::vector<uint32_t> logo;
        int lw = 0, lh = 0;
        if (ui::load_png(data + "/logo.png", logo, lw, lh)) canvas.set_logo(logo, lw, lh);
        else fprintf(stderr, "no %s/logo.png (./build.sh makes it): the menu shows the name instead\n", data.c_str());
    }
    auto layout = [&]() {
        if (canvas.layout(pw, ph)) gpu.set_ui_atlas(canvas.atlas().data(), canvas.atlas_w(), canvas.atlas_h());
    };
    layout();
    ui::FrontEnd fe;
    fe.init(&settings);

    // sound: 44.1 kHz stereo from the sound board, queued to SDL
    SDL_AudioSpec aspec{SDL_AUDIO_S16, 2, m3::SoundBoard::SAMPLE_RATE};
    SDL_AudioStream* audio = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &aspec, nullptr, nullptr);
    if (audio) SDL_ResumeAudioStreamDevice(audio);
    else fprintf(stderr, "no sound: %s\n", SDL_GetError());
    auto apply_volume = [&]() { if (audio) SDL_SetAudioStreamGain(audio, float(settings.volume) / 100.0f); };
    apply_volume();

    Mode mode = Mode::MENU;
    bool board_running = false;
    auto start_music = [&]() {
        if (audio) SDL_ClearAudioStream(audio);
        if (settings.menu_track >= 0) board.sound.play_track(settings.menu_track);
        else board.sound.stop_track();
    };
    auto save_settings = [&]() {
        ui::Settings out = settings;
        if (keep_fullscreen) out.fullscreen = stored.fullscreen;
        if (keep_widescreen) out.widescreen = stored.widescreen;
        out.save(settings_path);
    };

    m3::Scene scene;
    std::vector<uint32_t> below, above;
    ResolvedBindings bindings = resolve(settings.bind);
    std::map<SDL_JoystickID, std::array<float, SDL_GAMEPAD_AXIS_COUNT>> axis_prev;
    bool mouse_rod = false;
    float mouse_x = 0, mouse_y = 0;
    std::vector<SDL_Gamepad*> pads;

    const double frame_s = 1.0 / m3::Model3::FRAME_HZ;
    Uint64 freq = SDL_GetPerformanceFrequency();
    Uint64 t0 = SDL_GetPerformanceCounter();
    double game_time = 0;
    bool running = true;
    bool shot_now = false;           // F12
    uint64_t last_shot_frame = 0;
    uint64_t frames_run = 0;
    double game_secs = 0;
    Uint64 fps_t = t0;
    uint64_t fps_frames = 0;
    float fps_shown = 0;
    double last_t = 0;
    std::vector<int16_t> music;
    uint64_t menu_frames = 0;
    double menu_secs = 0;

    // the arcade board's own settings live in its EEPROM (TECHNICAL.md 3c):
    // ours are written into it when the game starts, and read back after
    // (so changes made in the game's test menu are kept)
    bool arcade_pending = false;
    double boot_started = 0, boot_done_at = -1;
    uint64_t boot_frames = 0, boot_this = 0; // all boots (not play), this boot
    bool arcade_edited = false; // changed in our menu during this game: ours win over the EEPROM's
    auto arcade_to_board = [&]() -> bool {
        m3::GameSettings g;
        if (!board.get_game_settings(g)) return false; // blank: the game writes its defaults first
        g.country = settings.region;
        g.difficulty = settings.difficulty;
        g.game_time = settings.game_time;
        g.continue_time = settings.continue_time;
        g.advertise = settings.attract_sound ? 1 : 0;
        if (settings.free_play) g.coin_setting = m3::GameSettings::FREE_PLAY;
        else if (g.coin_setting == m3::GameSettings::FREE_PLAY) g.coin_setting = settings.coin_setting;
        board.set_game_settings(g);
        return true;
    };
    auto board_to_arcade = [&]() {
        m3::GameSettings g;
        if (!board.get_game_settings(g)) return;
        settings.region = std::clamp(g.country, 0, 3);
        settings.difficulty = std::clamp(g.difficulty, 0, 4);
        settings.game_time = std::clamp(g.game_time, 0, 17);
        settings.continue_time = std::clamp(g.continue_time, 0, 17);
        settings.attract_sound = g.advertise != 0;
        settings.free_play = g.coin_setting == m3::GameSettings::FREE_PLAY;
        if (!settings.free_play) settings.coin_setting = std::clamp(g.coin_setting, 1, 26);
    };

    auto start_game = [&]() {
        board.load_nvram(save);
        arcade_pending = !arcade_to_board();
        arcade_edited = false;
        board.power_on();
        board.audio.clear();
        if (audio) SDL_ClearAudioStream(audio);
        scene = m3::Scene{};
        game_time = double(SDL_GetPerformanceCounter() - t0) / double(freq);
        board_running = true;
        boot_started = double(SDL_GetPerformanceCounter() - t0) / double(freq);
        boot_done_at = -1;
        boot_this = 0;
        mode = Mode::GAME;
        SDL_HideCursor();
    };
    auto stop_game = [&]() {
        if (board_running) {
            if (!arcade_edited) board_to_arcade();
            board.save_nvram(save);
            save_settings();
        }
        board_running = false;
    };
    auto open_pause = [&]() {
        mode = Mode::PAUSED;
        if (audio) SDL_ClearAudioStream(audio);
        if (mouse_rod) { mouse_rod = false; SDL_SetWindowRelativeMouseMode(win, false); }
        fe.show_pause();
        SDL_ShowCursor();
    };
    auto toggle_fullscreen = [&]() {
        settings.fullscreen = !settings.fullscreen;
        keep_fullscreen = false;
        SDL_SetWindowFullscreen(win, settings.fullscreen);
        save_settings();
    };

    if (no_menu) start_game();
    else { fe.show_title(); start_music(); }

    // gamepad stick -> menu steps, with repeat
    float stick_hold[4] = {0, 0, 0, 0};

    while (running) {
        double now = double(SDL_GetPerformanceCounter() - t0) / double(freq);
        float dt = float(now - last_t);
        last_t = now;
        ui::Input in;
        float density = SDL_GetWindowPixelDensity(win);
        bool menu = mode != Mode::GAME;

        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            switch (e.type) {
            case SDL_EVENT_QUIT: running = false; break;
            case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
                pw = e.window.data1; ph = e.window.data2;
                gpu.resize_swapchain(pw, ph);
                set_output(pw, ph);
                layout();
                break;
            case SDL_EVENT_WINDOW_ENTER_FULLSCREEN: case SDL_EVENT_WINDOW_LEAVE_FULLSCREEN:
                settings.fullscreen = e.type == SDL_EVENT_WINDOW_ENTER_FULLSCREEN;
                break;
            case SDL_EVENT_GAMEPAD_ADDED: if (SDL_Gamepad* g = SDL_OpenGamepad(e.gdevice.which)) pads.push_back(g); break;
            case SDL_EVENT_GAMEPAD_REMOVED:
                for (auto it = pads.begin(); it != pads.end(); ++it)
                    if (SDL_GetGamepadID(*it) == e.gdevice.which) { SDL_CloseGamepad(*it); pads.erase(it); break; }
                break;
            case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
                if (menu) {
                    in.pad = true;
                    in.any_press = true;
                    if (e.gbutton.button == SDL_GAMEPAD_BUTTON_START) in.cancel = true;
                    else if (const char* name = SDL_GetGamepadStringForButton(SDL_GamepadButton(e.gbutton.button))) in.pad_name = name;
                    switch (e.gbutton.button) {
                    case SDL_GAMEPAD_BUTTON_DPAD_UP: in.nav.push_back(ui::Nav::Up); break;
                    case SDL_GAMEPAD_BUTTON_DPAD_DOWN: in.nav.push_back(ui::Nav::Down); break;
                    case SDL_GAMEPAD_BUTTON_DPAD_LEFT: in.nav.push_back(ui::Nav::Left); break;
                    case SDL_GAMEPAD_BUTTON_DPAD_RIGHT: in.nav.push_back(ui::Nav::Right); break;
                    case SDL_GAMEPAD_BUTTON_SOUTH: in.nav.push_back(ui::Nav::Accept); break;
                    case SDL_GAMEPAD_BUTTON_EAST: in.nav.push_back(ui::Nav::Back); break;
                    case SDL_GAMEPAD_BUTTON_START:
                        in.nav.push_back(mode == Mode::PAUSED ? ui::Nav::Back : ui::Nav::Accept);
                        break;
                    default: break;
                    }
                } else if (e.gbutton.button == SDL_GAMEPAD_BUTTON_START) {
                    open_pause();
                }
                break;
            case SDL_EVENT_MOUSE_MOTION:
                if (mouse_rod && !menu) {
                    mouse_x = std::clamp(mouse_x + e.motion.xrel / 200.0f, -1.0f, 1.0f);
                    mouse_y = std::clamp(mouse_y + e.motion.yrel / 200.0f, -1.0f, 1.0f);
                }
                if (menu) { in.mouse_moved = true; in.mouse_x = e.motion.x * density; in.mouse_y = e.motion.y * density; }
                break;
            case SDL_EVENT_MOUSE_BUTTON_DOWN:
                if (menu && e.button.button == SDL_BUTTON_LEFT) {
                    in.mouse_click = true;
                    in.mouse_x = e.button.x * density; in.mouse_y = e.button.y * density;
                }
                break;
            case SDL_EVENT_KEY_DOWN: case SDL_EVENT_KEY_UP: {
                bool down = e.type == SDL_EVENT_KEY_DOWN;
                SDL_Keycode k = e.key.key;
                // keys that work everywhere
                if (down && !e.key.repeat) {
                    if (k == SDLK_F11 || (k == SDLK_RETURN && (e.key.mod & SDL_KMOD_ALT))) { toggle_fullscreen(); break; }
                    if (k == SDLK_F12) { shot_now = true; break; }
                    if (k == SDLK_F9) {
                        settings.widescreen = !settings.widescreen;
                        keep_widescreen = false;
                        SDL_GetWindowSizeInPixels(win, &pw, &ph);
                        set_output(pw, ph);
                        save_settings();
                        break;
                    }
                }
                if (menu) {
                    if (!down) break;
                    if (!e.key.repeat) {
                        in.any_press = true;
                        if (k == SDLK_ESCAPE) in.cancel = true;
                        else if (k == SDLK_DELETE) in.clear = true;
                        else if (const char* name = SDL_GetKeyName(k); name && *name) in.key_name = name;
                    }
                    in.pad = false;
                    switch (k) {
                    case SDLK_UP: case SDLK_W: in.nav.push_back(ui::Nav::Up); break;
                    case SDLK_DOWN: case SDLK_S: in.nav.push_back(ui::Nav::Down); break;
                    case SDLK_LEFT: case SDLK_A: in.nav.push_back(ui::Nav::Left); break;
                    case SDLK_RIGHT: case SDLK_D: in.nav.push_back(ui::Nav::Right); break;
                    case SDLK_RETURN: case SDLK_KP_ENTER: case SDLK_SPACE: case SDLK_Z:
                        if (!e.key.repeat) in.nav.push_back(ui::Nav::Accept);
                        break;
                    case SDLK_ESCAPE: case SDLK_BACKSPACE: case SDLK_X:
                        if (!e.key.repeat) in.nav.push_back(ui::Nav::Back);
                        break;
                    default: break;
                    }
                    break;
                }
                // the game's own inputs are read from the keyboard state (bindings)
                switch (k) {
                case SDLK_ESCAPE: if (down && !e.key.repeat) open_pause(); break;
                case SDLK_M:
                    if (down && !e.key.repeat) { mouse_rod = !mouse_rod; SDL_SetWindowRelativeMouseMode(win, mouse_rod); mouse_x = mouse_y = 0; }
                    break;
                default: break;
                }
                break;
            }
            }
        }
        if (!running) break;

        if (mode != Mode::GAME) {
            // ---- the front end
            // the left stick steps through the menus (with repeat)
            for (SDL_Gamepad* g : pads) {
                float ax = SDL_GetGamepadAxis(g, SDL_GAMEPAD_AXIS_LEFTX) / 32767.0f, ay = SDL_GetGamepadAxis(g, SDL_GAMEPAD_AXIS_LEFTY) / 32767.0f;
                bool dirs[4] = {ay < -0.55f, ay > 0.55f, ax < -0.55f, ax > 0.55f};
                const ui::Nav navs[4] = {ui::Nav::Up, ui::Nav::Down, ui::Nav::Left, ui::Nav::Right};
                for (int d = 0; d < 4; d++) {
                    if (!dirs[d]) { stick_hold[d] = 0; continue; }
                    float before = stick_hold[d];
                    stick_hold[d] += dt;
                    if (before == 0 || (stick_hold[d] > 0.4f && int((stick_hold[d] - 0.4f) / 0.11f) != int((before - 0.4f) / 0.11f) && before > 0.4f)
                        || (before <= 0.4f && stick_hold[d] > 0.4f)) {
                        in.nav.push_back(navs[d]);
                        in.pad = true;
                    }
                }
                break; // the first pad is enough for menus
            }
            // a stick or trigger pushed far (for changing the controls)
            for (SDL_Gamepad* g : pads) {
                auto& prev = axis_prev[SDL_GetGamepadID(g)];
                for (int a = 0; a < SDL_GAMEPAD_AXIS_COUNT; a++) {
                    float v = float(SDL_GetGamepadAxis(g, SDL_GamepadAxis(a))) / 32767.0f;
                    const char* name = SDL_GetGamepadStringForAxis(SDL_GamepadAxis(a));
                    bool trigger = a == SDL_GAMEPAD_AXIS_LEFT_TRIGGER || a == SDL_GAMEPAD_AXIS_RIGHT_TRIGGER;
                    if (name && v > 0.6f && prev[size_t(a)] <= 0.6f) { in.pad_name = std::string(name) + (trigger ? "" : "+"); in.pad = true; }
                    if (name && !trigger && v < -0.6f && prev[size_t(a)] >= -0.6f) { in.pad_name = std::string(name) + "-"; in.pad = true; }
                    prev[size_t(a)] = v;
                }
            }
            ui::Request rq = fe.update(dt, in);
            switch (rq) {
            case ui::Request::Play: start_game(); break;
            case ui::Request::Resume:
                mode = Mode::GAME;
                game_time = double(SDL_GetPerformanceCounter() - t0) / double(freq);
                SDL_HideCursor();
                break;
            case ui::Request::QuitToMenu:
                stop_game();
                mode = Mode::MENU;
                fe.show_main();
                start_music();
                break;
            case ui::Request::Quit: running = false; break;
            case ui::Request::SettingsChanged:
                if (settings.fullscreen != (force_windowed ? false : stored.fullscreen)) keep_fullscreen = false;
                if (settings.widescreen != (force_43 ? false : stored.widescreen)) keep_widescreen = false;
                if (bool(SDL_GetWindowFlags(win) & SDL_WINDOW_FULLSCREEN) != settings.fullscreen) SDL_SetWindowFullscreen(win, settings.fullscreen);
                set_output(pw, ph);
                apply_volume();
                save_settings();
                break;
            case ui::Request::ArcadeChanged:
                if (board_running) arcade_edited = true;
                save_settings();
                break;
            case ui::Request::ControlsChanged:
                bindings = resolve(settings.bind);
                save_settings();
                break;
            case ui::Request::MusicChanged:
                if (mode == Mode::MENU) start_music();
                save_settings();
                break;
            case ui::Request::None: break;
            }
            if (!running) break;
            if (mode == Mode::GAME) continue; // the game takes over from the next frame

            // the menu music: the sound board alone, ~80 ms queued
            if (mode == Mode::MENU && audio) {
                int queued = SDL_GetAudioStreamQueued(audio);
                int want = m3::SoundBoard::SAMPLE_RATE * 4 * 8 / 100;
                if (queued < want) {
                    int n = (want - queued) / 4 + 64;
                    music.clear();
                    board.sound.run(n, music);
                    float g = MENU_MUSIC_GAIN * float(settings.music_volume) / 100.0f * fe.music_level();
                    for (int16_t& v : music) v = int16_t(std::clamp(int(float(v) * g), -32768, 32767));
                    SDL_PutAudioStreamData(audio, music.data(), int(music.size() * sizeof(int16_t)));
                }
            }
            canvas.begin(float(now));
            fe.draw(canvas, float(now), mode == Mode::PAUSED);
            if (mode == Mode::PAUSED) gpu.draw(&scene, &board.real3d, &canvas.frame());
            else gpu.draw(nullptr, nullptr, &canvas.frame());
            gpu.present();
            menu_frames++;
            menu_secs += dt;
            continue;
        }

        // ---- the game
        const bool* kb = SDL_GetKeyboardState(nullptr);
        auto val = [&](int a) { return action_value(bindings, a, kb, pads); };
        Controls c;
        c.rod_x = std::clamp(val(ui::ROD_RIGHT) - val(ui::ROD_LEFT) + mouse_x, -1.0f, 1.0f);
        c.rod_y = std::clamp(val(ui::ROD_DOWN) - val(ui::ROD_UP) + mouse_y, -1.0f, 1.0f);
        c.stick_x = std::clamp(val(ui::LURE_RIGHT) - val(ui::LURE_LEFT), -1.0f, 1.0f);
        c.stick_y = std::clamp(val(ui::LURE_DOWN) - val(ui::LURE_UP), -1.0f, 1.0f);
        c.reel = val(ui::REEL);
        c.cast = val(ui::CAST) > 0.5f;
        c.select = val(ui::SELECT) > 0.5f;
        c.start = val(ui::START) > 0.5f;
        c.coin = val(ui::COIN) > 0.5f;
        c.test = val(ui::TEST) > 0.5f;
        c.service = val(ui::SERVICE) > 0.5f;
        if (mouse_rod) {
            SDL_MouseButtonFlags mb = SDL_GetMouseState(nullptr, nullptr);
            c.cast |= (mb & SDL_BUTTON_LMASK) != 0;
            if (mb & SDL_BUTTON_RMASK) c.reel = 1.0f;
        }
        apply(board, c);
        if (!script.empty()) m3::apply_presses(board, script);

        if (board.frame < BOOT_FRAMES) {
            // the boot shows nothing: run it as fast as we can (~12 ms of
            // work per screen frame, its silence dropped)
            Uint64 until = SDL_GetPerformanceCounter() + freq * 12 / 1000;
            while (board.frame < BOOT_FRAMES && SDL_GetPerformanceCounter() < until) {
                board.run_frame();
                frames_run++;
                boot_frames++;
                boot_this++;
                if (board.frame_3d_ready) { scene.build(board.real3d); board.frame_3d_ready = false; }
                if (arcade_pending && arcade_to_board()) { arcade_pending = false; board.power_on(); scene = m3::Scene{}; }
            }
            board.audio.clear();
            game_time = double(SDL_GetPerformanceCounter() - t0) / double(freq);
            canvas.begin(float(now)); // black, as the cabinet's boot
            gpu.draw(nullptr, nullptr, &canvas.frame());
            gpu.present();
            if (max_frames >= 0 && (long long)frames_run >= max_frames) running = false;
            continue;
        }
        if (boot_done_at < 0) {
            boot_done_at = now - boot_started;
            printf("boot: %llu frames in %.2f s\n", (unsigned long long)boot_this, boot_done_at);
        }
        game_secs += dt;

        // game frames at the arcade's 57.52 Hz, the screen shown at its own rate
        int steps = 0;
        while (game_time + frame_s <= now && steps < 4) {
            board.run_frame();
            game_time += frame_s;
            steps++;
            frames_run++;
            if (board.frame_3d_ready) { scene.build(board.real3d); board.frame_3d_ready = false; }
            // first boot with a blank EEPROM: once the game has written its
            // defaults (~2 s), put ours in and boot again
            if (arcade_pending && arcade_to_board()) { arcade_pending = false; board.power_on(); scene = m3::Scene{}; }
        }
        if (now - game_time > 0.25) game_time = now; // too slow: drop time rather than spiral
        if (audio && !board.audio.empty()) {
            // keep at most ~120 ms queued: drop the excess rather than lag behind the picture
            int queued = SDL_GetAudioStreamQueued(audio);
            if (queued < m3::SoundBoard::SAMPLE_RATE * 4 * 12 / 100)
                SDL_PutAudioStreamData(audio, board.audio.data(), int(board.audio.size() * sizeof(int16_t)));
        }
        board.audio.clear();
        if (max_frames >= 0 && (long long)frames_run >= max_frames) running = false;

        const auto& rs = gpu.output();
        int layer_w = 496;
        if (rs.widescreen) layer_w = (int(496.0 * (double(rs.width) / rs.height) / (4.0 / 3.0)) + 1) & ~1;
        layer_w = std::max(layer_w, 496);
        below.assign(size_t(layer_w) * 384, 0);
        above.assign(size_t(layer_w) * 384, 0);
        m3::TileGen::draw(board, false, below.data(), layer_w);
        m3::TileGen::draw(board, true, above.data(), layer_w);
        gpu.set_layers(below.data(), above.data(), layer_w);

        fps_frames++;
        Uint64 tn = SDL_GetPerformanceCounter();
        if (tn - fps_t > freq / 2) {
            fps_shown = float(double(fps_frames) * double(freq) / double(tn - fps_t));
            fps_t = tn; fps_frames = 0;
        }
        if (settings.show_fps) {
            canvas.begin(float(now));
            float s = canvas.s();
            char b[32];
            snprintf(b, sizeof b, "%.0f fps", double(fps_shown));
            float tw = canvas.measure(ui::SMALL, b);
            float x = canvas.W() - tw - 44 * s, y = 20 * s;
            canvas.rect(x - 16 * s, y, tw + 32 * s, 36 * s, ui::Color(0.02f, 0.04f, 0.08f, 0.6f), 18 * s);
            canvas.text(ui::SMALL, x, y + (36 * s - canvas.line_h(ui::SMALL)) * 0.5f, b, ui::Color(1, 1, 1, 0.85f));
            gpu.draw(&scene, &board.real3d, &canvas.frame());
        } else {
            gpu.draw(&scene, &board.real3d, nullptr);
        }
        // a picture of what the window shows (F12, --shot-at)
        bool shot_frame = false;
        for (uint64_t f : shot_at) if (f > last_shot_frame && f <= board.frame) shot_frame = true;
        if (shot_now || shot_frame) {
            last_shot_frame = board.frame;
            std::string dir = shot_dir.empty() ? save + "/shots" : shot_dir;
            mkdir(dir.c_str(), 0755);
            std::vector<uint32_t> px;
            gpu.read_back(px);
            char name[64];
            snprintf(name, sizeof name, "/f%06llu.png", (unsigned long long)board.frame);
            std::string path = dir + name;
            if (write_png(path.c_str(), px.data(), gpu.output().width, gpu.output().height)) printf("picture: %s\n", path.c_str());
            shot_now = false;
        }
        gpu.present();
    }
    if (frames_run) {
        uint64_t played = frames_run - boot_frames;
        printf("%llu game frames in %.1f s of play (%.1f%% of arcade speed)\n", (unsigned long long)played, game_secs,
               100.0 * double(played) / (std::max(game_secs, 1e-6) * m3::Model3::FRAME_HZ));
    }
    if (menu_frames > 30) printf("menus: %.1f frames per second\n", double(menu_frames) / std::max(menu_secs, 1e-6));
    stop_game();
    save_settings();
    if (audio) SDL_DestroyAudioStream(audio);
    gpu.shutdown();
    for (SDL_Gamepad* g : pads) SDL_CloseGamepad(g);
    SDL_DestroyWindow(win);
    SDL_Quit();
    return 0;
}
