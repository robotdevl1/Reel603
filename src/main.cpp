// SegaBass: the game in an SDL3 window, drawn by our Vulkan renderer.
// Runs from its folder: reads data/, writes save/. TECHNICAL.md 9.
#include "board/model3.h"
#include "video/scene.h"
#include "video/tilegen.h"
#include "video/vk_renderer.h"
#include "sound/sound_board.h"
#include <SDL3/SDL.h>
#include <SDL3/SDL_vulkan.h>
#include <algorithm>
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

uint8_t to_axis(float v) { return uint8_t(std::clamp(int(std::lround(128 + v * 127)), 0, 255)); }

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
    b.inputs.analog[0] = to_axis(c.rod_y);
    b.inputs.analog[1] = to_axis(c.rod_x);
    b.inputs.analog[3] = uint8_t(std::clamp(int(c.reel * 255), 0, 255));
    b.inputs.analog[4] = to_axis(c.stick_y);
    b.inputs.analog[5] = to_axis(c.stick_x);
}

std::string exe_dir() {
    const char* base = SDL_GetBasePath();
    return base ? std::string(base) : std::string("./");
}

void usage() {
    printf("SegaBass [--data DIR] [--save DIR] [--windowed] [--size WxH] [--4:3] [--frames N]\n"
           "  keys: arrows rod, Z cast, X select, Space reel, 1 start, 5 coin, F2 test, F3 service,\n"
           "        F9 widescreen on/off, F11 fullscreen, Esc quit\n");
}

} // namespace

int main(int argc, char** argv) {
    std::string root = exe_dir();
    std::string data = root + "data", save = root + "save";
    bool windowed = false, wide = true;
    int win_w = 1280, win_h = 720;
    long long max_frames = -1;
    for (int i = 1; i < argc; i++) {
        std::string a = argv[i];
        auto next = [&]() -> std::string { return i + 1 < argc ? argv[++i] : ""; };
        if (a == "--data") data = next();
        else if (a == "--save") save = next();
        else if (a == "--windowed") windowed = true;
        else if (a == "--size") { sscanf(next().c_str(), "%dx%d", &win_w, &win_h); windowed = true; }
        else if (a == "--4:3") wide = false;
        else if (a == "--frames") max_frames = atoll(next().c_str());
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
    board.load_nvram(save);
    board.reset();

    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD | SDL_INIT_AUDIO)) { fprintf(stderr, "SDL: %s\n", SDL_GetError()); return 1; }
    SDL_WindowFlags flags = SDL_WINDOW_VULKAN | SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY;
    if (!windowed) flags |= SDL_WINDOW_FULLSCREEN;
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

    auto set_output = [&](int w, int h) {
        m3::RenderSettings rs;
        // the picture is drawn at the window's size; 4:3 picture when not widescreen
        rs.width = std::max(w, 64); rs.height = std::max(h, 48);
        rs.widescreen = wide;
        if (!wide) rs.width = std::min(rs.width, rs.height * 4 / 3);
        gpu.set_output(rs);
    };
    set_output(pw, ph);

    // sound: 44.1 kHz stereo from the sound board, queued to SDL
    SDL_AudioSpec aspec{SDL_AUDIO_S16, 2, m3::SoundBoard::SAMPLE_RATE};
    SDL_AudioStream* audio = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &aspec, nullptr, nullptr);
    if (audio) SDL_ResumeAudioStreamDevice(audio);
    else fprintf(stderr, "no sound: %s\n", SDL_GetError());

    m3::Scene scene;
    std::vector<uint32_t> below, above;
    Controls keys, pad;
    bool mouse_rod = false;
    float mouse_x = 0, mouse_y = 0;
    std::vector<SDL_Gamepad*> pads;

    const double frame_s = 1.0 / m3::Model3::FRAME_HZ;
    Uint64 freq = SDL_GetPerformanceFrequency();
    Uint64 t0 = SDL_GetPerformanceCounter();
    double game_time = 0;
    bool running = true;
    uint64_t frames_run = 0;
    Uint64 fps_t = t0;
    uint64_t fps_frames = 0;

    while (running) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            switch (e.type) {
            case SDL_EVENT_QUIT: running = false; break;
            case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
                gpu.resize_swapchain(e.window.data1, e.window.data2);
                set_output(e.window.data1, e.window.data2);
                break;
            case SDL_EVENT_GAMEPAD_ADDED: if (SDL_Gamepad* g = SDL_OpenGamepad(e.gdevice.which)) pads.push_back(g); break;
            case SDL_EVENT_GAMEPAD_REMOVED:
                for (auto it = pads.begin(); it != pads.end(); ++it)
                    if (SDL_GetGamepadID(*it) == e.gdevice.which) { SDL_CloseGamepad(*it); pads.erase(it); break; }
                break;
            case SDL_EVENT_MOUSE_MOTION:
                if (mouse_rod) {
                    mouse_x = std::clamp(mouse_x + e.motion.xrel / 200.0f, -1.0f, 1.0f);
                    mouse_y = std::clamp(mouse_y + e.motion.yrel / 200.0f, -1.0f, 1.0f);
                }
                break;
            case SDL_EVENT_KEY_DOWN: case SDL_EVENT_KEY_UP: {
                bool down = e.type == SDL_EVENT_KEY_DOWN;
                switch (e.key.key) {
                case SDLK_ESCAPE: if (down) running = false; break;
                case SDLK_Z: keys.cast = down; break;
                case SDLK_X: keys.select = down; break;
                case SDLK_1: keys.start = down; break;
                case SDLK_5: keys.coin = down; break;
                case SDLK_F2: keys.test = down; break;
                case SDLK_F3: keys.service = down; break;
                case SDLK_SPACE: keys.reel = down ? 1.0f : 0.0f; break;
                case SDLK_LEFT: keys.rod_x = down ? -1.0f : (keys.rod_x < 0 ? 0 : keys.rod_x); break;
                case SDLK_RIGHT: keys.rod_x = down ? 1.0f : (keys.rod_x > 0 ? 0 : keys.rod_x); break;
                case SDLK_UP: keys.rod_y = down ? -1.0f : (keys.rod_y < 0 ? 0 : keys.rod_y); break;
                case SDLK_DOWN: keys.rod_y = down ? 1.0f : (keys.rod_y > 0 ? 0 : keys.rod_y); break;
                case SDLK_M:
                    if (down) { mouse_rod = !mouse_rod; SDL_SetWindowRelativeMouseMode(win, mouse_rod); mouse_x = mouse_y = 0; }
                    break;
                case SDLK_F9:
                    if (down) { wide = !wide; SDL_GetWindowSizeInPixels(win, &pw, &ph); set_output(pw, ph); }
                    break;
                case SDLK_F11:
                    if (down) SDL_SetWindowFullscreen(win, !(SDL_GetWindowFlags(win) & SDL_WINDOW_FULLSCREEN));
                    break;
                case SDLK_RETURN:
                    if (down && (e.key.mod & SDL_KMOD_ALT)) SDL_SetWindowFullscreen(win, !(SDL_GetWindowFlags(win) & SDL_WINDOW_FULLSCREEN));
                    break;
                }
                break;
            }
            }
        }
        // gamepads: left stick rod, right stick the cabinet stick, right trigger reel
        pad = Controls{};
        for (SDL_Gamepad* g : pads) {
            auto ax = [&](SDL_GamepadAxis a) { float v = SDL_GetGamepadAxis(g, a) / 32767.0f; return std::fabs(v) < 0.12f ? 0.0f : v; };
            pad.rod_x += ax(SDL_GAMEPAD_AXIS_LEFTX);
            pad.rod_y += ax(SDL_GAMEPAD_AXIS_LEFTY);
            pad.stick_x += ax(SDL_GAMEPAD_AXIS_RIGHTX);
            pad.stick_y += ax(SDL_GAMEPAD_AXIS_RIGHTY);
            pad.reel = std::max(pad.reel, std::max(0.0f, ax(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER)));
            pad.cast |= SDL_GetGamepadButton(g, SDL_GAMEPAD_BUTTON_SOUTH);
            pad.select |= SDL_GetGamepadButton(g, SDL_GAMEPAD_BUTTON_EAST);
            pad.start |= SDL_GetGamepadButton(g, SDL_GAMEPAD_BUTTON_START);
            pad.coin |= SDL_GetGamepadButton(g, SDL_GAMEPAD_BUTTON_BACK);
            if (SDL_GetGamepadButton(g, SDL_GAMEPAD_BUTTON_DPAD_LEFT)) pad.stick_x = -1;
            if (SDL_GetGamepadButton(g, SDL_GAMEPAD_BUTTON_DPAD_RIGHT)) pad.stick_x = 1;
            if (SDL_GetGamepadButton(g, SDL_GAMEPAD_BUTTON_DPAD_UP)) pad.stick_y = -1;
            if (SDL_GetGamepadButton(g, SDL_GAMEPAD_BUTTON_DPAD_DOWN)) pad.stick_y = 1;
        }
        Controls c = keys;
        c.rod_x = std::clamp(keys.rod_x + pad.rod_x + mouse_x, -1.0f, 1.0f);
        c.rod_y = std::clamp(keys.rod_y + pad.rod_y + mouse_y, -1.0f, 1.0f);
        c.stick_x = std::clamp(keys.rod_x + pad.stick_x, -1.0f, 1.0f);
        c.stick_y = std::clamp(keys.rod_y + pad.stick_y, -1.0f, 1.0f);
        c.reel = std::max(keys.reel, pad.reel);
        c.cast |= pad.cast; c.select |= pad.select; c.start |= pad.start; c.coin |= pad.coin;
        if (mouse_rod) {
            SDL_MouseButtonFlags mb = SDL_GetMouseState(nullptr, nullptr);
            c.cast |= (mb & SDL_BUTTON_LMASK) != 0;
            if (mb & SDL_BUTTON_RMASK) c.reel = 1.0f;
        }
        apply(board, c);

        // game frames at the arcade's 57.52 Hz, the screen shown at its own rate
        double now = double(SDL_GetPerformanceCounter() - t0) / double(freq);
        int steps = 0;
        while (game_time + frame_s <= now && steps < 4) {
            board.run_frame();
            game_time += frame_s;
            steps++;
            frames_run++;
            if (board.frame_3d_ready) { scene.build(board.real3d); board.frame_3d_ready = false; }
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
        gpu.draw(scene, board.real3d);
        gpu.present();

        fps_frames++;
        Uint64 tn = SDL_GetPerformanceCounter();
        if (tn - fps_t > freq * 5) {
            char title[128];
            snprintf(title, sizeof title, "Sega Bass Fishing  (%.1f fps)", double(fps_frames) * double(freq) / double(tn - fps_t));
            SDL_SetWindowTitle(win, title);
            fps_t = tn; fps_frames = 0;
        }
    }
    double secs = double(SDL_GetPerformanceCounter() - t0) / double(freq);
    printf("%llu game frames in %.1f s (%.1f%% of arcade speed)\n", (unsigned long long)frames_run, secs,
           100.0 * double(frames_run) / (secs * m3::Model3::FRAME_HZ));
    board.save_nvram(save);
    if (audio) SDL_DestroyAudioStream(audio);
    gpu.shutdown();
    for (SDL_Gamepad* g : pads) SDL_CloseGamepad(g);
    SDL_DestroyWindow(win);
    SDL_Quit();
    return 0;
}
