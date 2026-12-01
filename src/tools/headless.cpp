// bass_headless: runs the game without a window, for tests and comparison
// with MAME. TECHNICAL.md 6.
//
//   bass_headless [--data DIR] [--frames N] [--shot-every K] [--shot F,F,..]
//                 [--out DIR] [--trace FROM:COUNT] [--log-io]
//                 [--press FRAME-UNTIL:NAME,...]   (coin start cast select test service,
//                  left right up down reel reelback stickleft/right/up/down: analog held
//                  full on the game's calibration; aN=HEX: channel N raw)
#include "../board/model3.h"
#include "../video/tilegen.h"
#include "../video/scene.h"
#include "../video/vk_renderer.h"
#include "image.h"
#include "../ui/logo.h"
#include "../ui/canvas.h"
#include "../ui/frontend.h"
#include "../ui/settings.h"
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include <set>
#include <map>
#include <algorithm>
#include <cmath>
#include <sys/stat.h>

namespace {
struct TraceCtx { uint64_t from, count, n = 0; FILE* f; };
void trace_fn(ppc::Cpu& c, uint32_t pc, uint32_t op, void* user) {
    auto* t = static_cast<TraceCtx*>(user);
    uint64_t i = t->n++;
    if (i < t->from) return;
    if (i >= t->from + t->count) { c.trace = nullptr; return; }
    fprintf(t->f, "%08X %08X %08X %08X %08X: %08X\n", c.s.r[3], c.s.r[4], c.s.r[5], c.s.lr, pc, op);
}

// unique PCs over a frame range (compare with tools/mame/pcs.lua)
std::set<uint32_t>* g_pcs = nullptr;
void pcs_fn(ppc::Cpu&, uint32_t pc, uint32_t, void*) { g_pcs->insert(pc); }

struct Press { uint64_t from, until; std::string name; };
void apply_inputs(m3::Model3& b, const std::vector<Press>& presses) {
    b.inputs.in0 = 0xff; b.inputs.in1 = 0xff; b.inputs.in2 = 0xff;
    float rx = 0, ry = 0, reel = 0, sx = 0, sy = 0;
    for (auto& p : presses) {
        if (b.frame < p.from || b.frame > p.until) continue;
        if (p.name == "left") rx = -1; else if (p.name == "right") rx = 1;
        else if (p.name == "up") ry = -1; else if (p.name == "down") ry = 1;
        else if (p.name == "reel") reel = 1; else if (p.name == "reelback") reel = -1;
        else if (p.name == "stickleft") sx = -1; else if (p.name == "stickright") sx = 1;
        else if (p.name == "stickup") sy = -1; else if (p.name == "stickdown") sy = 1;
    }
    b.set_analog(rx, ry, reel, sx, sy); // on the game's calibration
    for (auto& p : presses) {
        if (b.frame < p.from || b.frame > p.until) continue;
        if (p.name == "coin") b.inputs.in0 &= ~0x01;
        else if (p.name == "test") b.inputs.in0 &= ~0x04;
        else if (p.name == "service") b.inputs.in0 &= ~0x08;
        else if (p.name == "start") b.inputs.in0 &= ~0x10;
        else if (p.name == "cast") b.inputs.in2 &= ~0x01;
        else if (p.name == "select") b.inputs.in2 &= ~0x02;
        // raw analog values (after the named ones above)
        else if (p.name.size() > 3 && p.name[0] == 'a' && p.name[2] == '=') // aN=HEX: channel N set
            b.inputs.analog[(p.name[1] - '0') & 7] = uint8_t(strtol(p.name.c_str() + 3, nullptr, 16));
    }
}
}

static void write_wav(const std::string& path, const std::vector<int16_t>& wav) {
    FILE* f = fopen(path.c_str(), "wb");
    if (!f) return;
    uint32_t bytes = uint32_t(wav.size() * 2);
    auto u32 = [&](uint32_t v) { fwrite(&v, 4, 1, f); };
    auto u16 = [&](uint16_t v) { fwrite(&v, 2, 1, f); };
    fwrite("RIFF", 1, 4, f); u32(36 + bytes); fwrite("WAVEfmt ", 1, 8, f); u32(16); u16(1); u16(2);
    u32(44100); u32(44100 * 4); u16(4); u16(16); fwrite("data", 1, 4, f); u32(bytes);
    fwrite(wav.data(), 2, wav.size(), f);
    fclose(f);
}

// the front end offscreen: a scripted walk through its screens, a PNG at
// each point of interest (pause_at: the pause menu over that game frame)
static int run_menu_shots(m3::Model3& board, const std::string& data, const std::string& out, int w, int h, uint64_t pause_at) {
    std::string err;
    m3::VkRenderer gpu;
    if (!gpu.init({}, err)) { fprintf(stderr, "%s\n", err.c_str()); return 1; }
    m3::RenderSettings rs;
    rs.width = w; rs.height = h; rs.widescreen = true;
    gpu.set_output(rs);
    ui::Canvas canvas;
    if (!canvas.init(err)) { fprintf(stderr, "%s\n", err.c_str()); return 1; }
    std::vector<uint32_t> logo;
    int lw = 0, lh = 0;
    if (ui::load_png(data + "/logo.png", logo, lw, lh)) canvas.set_logo(logo, lw, lh);
    if (canvas.layout(w, h)) gpu.set_ui_atlas(canvas.atlas().data(), canvas.atlas_w(), canvas.atlas_h());
    ui::Settings st;
    ui::FrontEnd fe;
    fe.init(&st);
    struct Step { float t; int what; const char* shot; }; // what: 0 none, 1 any, 2.. nav
    enum { NONE, ANY, UP, DOWN, LEFT, RIGHT, ACCEPT, BACK, KEY_Q };
    std::vector<Step> script;
    m3::Scene scene;
    bool over_game = false;
    if (pause_at) {
        // the game to that frame, then its picture under the pause menu
        board.sound_enabled = false;
        board.reset();
        board.rtc.fixed = 1764590400;
        while (board.frame < pause_at) {
            board.run_frame();
            if (board.frame_3d_ready) { scene.build(board.real3d); board.frame_3d_ready = false; }
        }
        int layer_w = (int(496.0 * (double(w) / h) / (4.0 / 3.0)) + 1) & ~1;
        std::vector<uint32_t> below(size_t(layer_w) * 384, 0), above(size_t(layer_w) * 384, 0);
        m3::TileGen::draw(board, false, below.data(), layer_w);
        m3::TileGen::draw(board, true, above.data(), layer_w);
        gpu.set_layers(below.data(), above.data(), layer_w);
        fe.show_pause();
        over_game = true;
        script = {{0.8f, NONE, "pause"}, {1.0f, DOWN, nullptr}, {1.1f, DOWN, nullptr}, {1.1f, DOWN, nullptr}, {1.6f, NONE, "pause-quit"}};
    } else {
        fe.show_title();
        script = {{2.6f, NONE, "title"}, {3.0f, ANY, nullptr}, {3.45f, NONE, "title-to-main"}, {4.4f, NONE, "main"},
                  {4.6f, DOWN, nullptr}, {5.2f, NONE, "main-settings"}, {5.4f, ACCEPT, nullptr}, {6.2f, NONE, "settings"},
                  {6.4f, DOWN, nullptr}, {6.5f, DOWN, nullptr}, {6.6f, DOWN, nullptr}, {6.7f, DOWN, nullptr}, {7.3f, NONE, "settings-music"},
                  {7.5f, BACK, nullptr}, {7.7f, DOWN, nullptr}, {7.8f, ACCEPT, nullptr},
                  {8.1f, DOWN, nullptr}, {8.2f, DOWN, nullptr}, {8.9f, NONE, "arcade"},
                  {9.1f, BACK, nullptr}, {9.3f, DOWN, nullptr}, {9.4f, ACCEPT, nullptr}, {10.2f, NONE, "controls"}};
        // down the Controls list to "Insert a coin", change its key to Q
        for (int i = 0; i < 12; i++) script.push_back({10.4f + 0.05f * float(i), DOWN, nullptr});
        std::vector<Step> rest = {{11.6f, NONE, "controls-scrolled"}, {11.7f, ACCEPT, nullptr}, {12.2f, NONE, "controls-capture"},
                  {12.4f, KEY_Q, nullptr}, {12.9f, NONE, "controls-bound"},
                  {13.1f, BACK, nullptr}, {13.3f, DOWN, nullptr}, {13.4f, ACCEPT, nullptr}, {14.2f, NONE, "credits"}};
        script.insert(script.end(), rest.begin(), rest.end());
    }
    const float dt = 1.0f / 60.0f;
    size_t k = 0;
    std::vector<uint32_t> rgba;
    for (int f = 0; k < script.size(); f++) {
        float t = float(f) * dt;
        ui::Input in;
        std::vector<const char*> shots;
        while (k < script.size() && script[k].t <= t) {
            switch (script[k].what) {
            case ANY: in.any_press = true; break;
            case UP: in.nav.push_back(ui::Nav::Up); break;
            case DOWN: in.nav.push_back(ui::Nav::Down); break;
            case LEFT: in.nav.push_back(ui::Nav::Left); break;
            case RIGHT: in.nav.push_back(ui::Nav::Right); break;
            case ACCEPT: in.nav.push_back(ui::Nav::Accept); break;
            case BACK: in.nav.push_back(ui::Nav::Back); break;
            case KEY_Q: in.key_name = "Q"; break;
            }
            if (script[k].shot) shots.push_back(script[k].shot);
            k++;
        }
        fe.update(dt, in);
        canvas.begin(t);
        fe.draw(canvas, t, over_game);
        if (shots.empty()) continue;
        gpu.draw(over_game ? &scene : nullptr, over_game ? &board.real3d : nullptr, &canvas.frame());
        gpu.read_back(rgba);
        for (const char* name : shots) {
            std::string path = out + "/" + name + ".png";
            write_png(path.c_str(), rgba.data(), w, h);
            printf("%s (%zu vertices)\n", path.c_str(), canvas.frame().verts.size());
        }
    }
    gpu.shutdown();
    return 0;
}

int main(int argc, char** argv) {
    std::string data = "data", out = "out/headless";
    uint64_t frames = 600, shot_every = 0;
    std::set<uint64_t> shots;
    bool log_io = false;
    TraceCtx tr{0, 0, 0, nullptr};
    std::vector<Press> presses;
    int gpu_w = 0, gpu_h = 0;
    std::string wav_path;
    bool no_sound = false;
    std::string dump_ram;
    unsigned long long pcs_from = 0, pcs_to = 0;
    std::set<uint32_t> pcs;
    g_pcs = &pcs;
    bool wide = false;
    std::vector<int> jukebox;
    std::string logo_path;
    bool menu_shots = false;
    std::string nvram_dir, set_spec;
    bool save_nvram_at_end = false;
    uint64_t pause_at = 0;
    double jukebox_s = 30;
    for (int i = 1; i < argc; i++) {
        std::string a = argv[i];
        auto next = [&]() -> std::string { if (i + 1 >= argc) { fprintf(stderr, "%s needs a value\n", a.c_str()); exit(2); } return argv[++i]; };
        if (a == "--data") data = next();
        else if (a == "--frames") frames = strtoull(next().c_str(), nullptr, 0);
        else if (a == "--shot-every") shot_every = strtoull(next().c_str(), nullptr, 0);
        else if (a == "--shot") { std::string v = next(); for (char* p = v.data(); *p;) { shots.insert(strtoull(p, &p, 0)); if (*p == ',') p++; } }
        else if (a == "--out") out = next();
        else if (a == "--log-io") log_io = true;
        else if (a == "--gpu") { if (sscanf(next().c_str(), "%dx%d", &gpu_w, &gpu_h) != 2) { fprintf(stderr, "--gpu WxH\n"); return 2; } }
        else if (a == "--wide") wide = true;
        else if (a == "--wav") wav_path = next();
        else if (a == "--no-sound") no_sound = true;
        else if (a == "--jukebox") { std::string v = next(); for (char* p = v.data(); *p;) { jukebox.push_back(int(strtol(p, &p, 0))); if (*p == ',') p++; } }
        else if (a == "--seconds") jukebox_s = atof(next().c_str());
        else if (a == "--extract-logo") logo_path = next();
        else if (a == "--menu-shots") menu_shots = true;
        else if (a == "--nvram") nvram_dir = next();
        else if (a == "--set") set_spec = next();
        else if (a == "--save-nvram") save_nvram_at_end = true;
        else if (a == "--pause-at") pause_at = strtoull(next().c_str(), nullptr, 0);
        else if (a == "--dump-ram") dump_ram = next();
        else if (a == "--pcs") { std::string v = next(); sscanf(v.c_str(), "%llu-%llu", &pcs_from, &pcs_to); }
        else if (a == "--trace") { std::string v = next(); tr.from = strtoull(v.c_str(), nullptr, 0); auto c = v.find(':'); tr.count = c == std::string::npos ? 100000 : strtoull(v.c_str() + c + 1, nullptr, 0); }
        else if (a == "--press") {
            std::string v = next();
            size_t pos = 0;
            while (pos < v.size()) {
                size_t comma = v.find(',', pos); if (comma == std::string::npos) comma = v.size();
                std::string item = v.substr(pos, comma - pos);
                Press p{}; char name[32] = {};
                unsigned long long f0 = 0, f1 = 0;
                if (sscanf(item.c_str(), "%llu-%llu:%31s", &f0, &f1, name) == 3) { p.from = f0; p.until = f1; p.name = name; presses.push_back(p); }
                else if (sscanf(item.c_str(), "%llu:%31s", &f0, name) == 2) { p.from = f0; p.until = f0 + 5; p.name = name; presses.push_back(p); }
                pos = comma + 1;
            }
        }
        else { fprintf(stderr, "unknown option %s\n", a.c_str()); return 2; }
    }
    mkdir("out", 0755);
    mkdir(out.c_str(), 0755);
    static m3::Model3 board;
    std::string err;
    if (!board.load(data, err)) { fprintf(stderr, "%s\n", err.c_str()); return 1; }
    if (!jukebox.empty()) { // the sound board alone: each track to out/trackNN.wav
        for (int t : jukebox) {
            board.sound.play_track(t);
            std::vector<int16_t> pcm;
            board.sound.run(int(jukebox_s * m3::SoundBoard::SAMPLE_RATE), pcm);
            char nm[256];
            snprintf(nm, sizeof nm, "%s/track%02x.wav", out.c_str(), t);
            write_wav(nm, pcm);
            int peak = 0; double sum = 0;
            for (int16_t v : pcm) { peak = std::max(peak, std::abs(int(v))); sum += double(v) * v; }
            printf("track %02x: peak %d rms %.0f (bytes in %llu out %llu)\n", t, peak, std::sqrt(sum / double(std::max<size_t>(pcm.size(), 1))), (unsigned long long)board.sound.bytes_in, (unsigned long long)board.sound.bytes_out);
            fflush(stdout);
        }
        return 0;
    }
    if (menu_shots) return run_menu_shots(board, data, out, gpu_w ? gpu_w : 1920, gpu_h ? gpu_h : 1080, pause_at);
    if (!logo_path.empty()) { // run the attract mode to its title screen, cut the logo out
        board.sound_enabled = false;
        board.reset();
        board.rtc.fixed = 1764590400;
        for (uint64_t f = 0; f < ui::LOGO_FRAME + 300; f++) {
            board.run_frame();
            if (board.frame >= ui::LOGO_FRAME && board.frame % 30 == 0) {
                std::vector<uint32_t> px;
                int w = 0, h = 0;
                if (ui::extract_logo(board, px, w, h)) {
                    if (!write_png(logo_path.c_str(), px.data(), w, h, true)) { fprintf(stderr, "cannot write %s\n", logo_path.c_str()); return 1; }
                    printf("logo: %dx%d from frame %llu -> %s\n", w, h, (unsigned long long)board.frame, logo_path.c_str());
                    return 0;
                }
            }
        }
        fprintf(stderr, "the logo was not found on the title screen\n");
        return 1;
    }
    board.log_io = log_io;
    board.sound_enabled = !no_sound;
    if (!nvram_dir.empty()) board.load_nvram(nvram_dir);
    if (!set_spec.empty()) { // e.g. country=1,difficulty=3: the game's settings in the EEPROM
        m3::GameSettings g;
        if (!board.get_game_settings(g)) { fprintf(stderr, "--set: the EEPROM holds no settings yet (boot once with --nvram DIR --save-nvram)\n"); return 1; }
        for (char* p = set_spec.data(); *p;) {
            char key[32] = {}; int v = 0, n = 0;
            if (sscanf(p, "%31[a-z_]=%d%n", key, &v, &n) != 2) break;
            std::string k = key;
            if (k == "country") g.country = v; else if (k == "difficulty") g.difficulty = v; else if (k == "mode") g.game_mode = v;
            else if (k == "advertise") g.advertise = v; else if (k == "game_time") g.game_time = v; else if (k == "continue") g.continue_time = v;
            else if (k == "tournament") g.tournament = v; else if (k == "coin") g.coin_setting = v;
            p += n; if (*p == ',') p++;
        }
        board.set_game_settings(g);
    }
    board.reset();
    board.rtc.fixed = 1764590400; // 2025-12-01 12:00 UTC: the same run every time
    if (const char* e = getenv("BASS_RTC")) board.rtc.fixed = atoll(e); // 0 = the host's clock
    if (const char* e = getenv("BASS_LOG_IO_FRAMES")) {
        unsigned long long a = 0, b = 0;
        sscanf(e, "%llu-%llu", &a, &b);
        board.io.log_from = a; board.io.log_until = b; board.io.log_frame = &board.frame;
    }
    if (tr.count) {
        tr.f = fopen((out + "/trace.txt").c_str(), "w");
        board.cpu.trace = trace_fn;
        board.cpu.trace_user = &tr;
    }
    std::vector<uint32_t> rgba;
    uint64_t last3d = 0;
    std::vector<int16_t> wav;
    // GPU shots: the Vulkan renderer offscreen, read back
    m3::VkRenderer gpu;
    m3::Scene scene;
    int layer_w = 496;
    std::vector<uint32_t> below, above;
    if (gpu_w) {
        if (!gpu.init({}, err)) { fprintf(stderr, "%s\n", err.c_str()); return 1; }
        m3::RenderSettings rs;
        rs.width = gpu_w; rs.height = gpu_h; rs.widescreen = wide;
        gpu.set_output(rs);
        if (wide) layer_w = (int(496.0 * (double(gpu_w) / gpu_h) / (4.0 / 3.0)) + 1) & ~1;
        printf("GPU: %s, %dx%d%s\n", gpu.device_name.c_str(), gpu_w, gpu_h, wide ? " widescreen" : "");
    }
    bool first_boot_reset = getenv("BASS_FIRST_BOOT_RESET") != nullptr;
    { m3::GameSettings g; if (board.get_game_settings(g)) first_boot_reset = false; }
    for (uint64_t f = 0; f < frames; f++) {
        apply_inputs(board, presses);
        if (pcs_to && board.frame == pcs_from) board.cpu.trace = pcs_fn;
        if (pcs_to && board.frame == pcs_to) {
            board.cpu.trace = nullptr;
            FILE* pf = fopen((out + "/pcs.txt").c_str(), "w");
            for (uint32_t pc : pcs) fprintf(pf, "%08X\n", pc);
            fclose(pf);
        }
        board.run_frame();
        if (first_boot_reset) { // as SegaBass on a blank EEPROM: boot again once it is written
            m3::GameSettings g;
            if (board.get_game_settings(g)) { first_boot_reset = false; printf("reset at frame %llu\n", (unsigned long long)board.frame); board.power_on(); }
        }
        if (!wav_path.empty()) wav.insert(wav.end(), board.audio.begin(), board.audio.end());
        board.audio.clear();
        // the scene as the last display list of this frame left it
        if (gpu_w && board.frame_3d_ready) { scene.build(board.real3d); board.frame_3d_ready = false; }
        if (getenv("BASS_WATCH_LINESCROLL")) { // frames where a layer enables its line table, or the tables change
            static uint32_t last_regs[4], last_hash;
            uint32_t h = 2166136261u;
            for (int i = 0; i < 0x1000; i++) h = (h ^ board.char_ram[0xf6000 + i]) * 16777619u;
            for (int L = 0; L < 4; L++) {
                uint64_t reg = board.layer_scroll[L >> 1];
                uint32_t v = __builtin_bswap32((L & 1) ? uint32_t(reg) : uint32_t(reg >> 32));
                if ((v ^ last_regs[L]) & 0x8000) printf("linescroll: frame %llu layer %d reg %08x\n", (unsigned long long)board.frame, L, v);
                last_regs[L] = v;
            }
            if (h != last_hash) printf("linescroll: frame %llu tables changed\n", (unsigned long long)board.frame);
            last_hash = h;
        }
        bool shot = shots.count(board.frame) || (shot_every && board.frame % shot_every == 0);
        if (shot && getenv("BASS_SCENE_STATS")) {
            m3::Scene sc;
            sc.build(board.real3d, getenv("BASS_DUMP_POLYS") ? atoi(getenv("BASS_DUMP_POLYS")) : 0);
            std::map<std::string, int> h;
            auto add = [&](const std::vector<m3::SceneVertex>& v, const char* kind) {
                for (size_t i = 0; i < v.size(); i += 3) {
                    char k[160];
                    const auto& x = v[i];
                    snprintf(k, sizeof k, "%s tex0 %06x flags %02x color %08x", kind, x.tex0, x.flags, x.color);
                    h[k]++;
                }
            };
            add(sc.opaque, "opaque"); add(sc.alpha, "alpha ");
            for (auto& [k, n] : h) printf("  %5d x %s\n", n, k.c_str());
        }
        if (shot && getenv("BASS_DUMP_SHEETS")) { // texture pages decoded as ARGB1555, alpha as black
            for (int pg = 0; pg < 2; pg++) {
                std::vector<uint32_t> img(2048 * 1024);
                for (int i = 0; i < 2048 * 1024; i++) {
                    uint16_t t = board.real3d.texture_ram[pg][i];
                    uint32_t r = (t >> 10) & 31, g = (t >> 5) & 31, bl = t & 31;
                    if (t & 0x8000) { r = g = bl = 0; }
                    img[i] = 0xff000000u | (bl << 19) | (g << 11) | (r << 3);
                }
                char nm[256];
                snprintf(nm, sizeof nm, "%s/sheet%d_f%llu.png", out.c_str(), pg, (unsigned long long)board.frame);
                write_png(nm, img.data(), 2048, 1024);
            }
        }
        if (shot && getenv("BASS_DUMP_TILEGEN")) { // scroll registers, line tables, stencil masks (runs of equal lines)
            char nm[256];
            snprintf(nm, sizeof nm, "%s/tilegen_f%llu.txt", out.c_str(), (unsigned long long)board.frame);
            FILE* tf = fopen(nm, "w");
            fprintf(tf, "scroll %016llx %016llx priority %08x\n", (unsigned long long)board.layer_scroll[0],
                    (unsigned long long)board.layer_scroll[1], board.layer_priority);
            for (int L = 0; L < 4; L++) {
                uint64_t reg = board.layer_scroll[L >> 1];
                uint32_t v = __builtin_bswap32((L & 1) ? uint32_t(reg) : uint32_t(reg >> 32));
                fprintf(tf, "layer %d reg %08x\n", L, v);
            }
            auto le16 = [&](uint32_t a) { return unsigned(board.char_ram[a] | board.char_ram[a + 1] << 8); };
            auto le32 = [&](uint32_t a) { return unsigned(le16(a) | le16(a + 2) << 16); };
            for (int L = 0; L < 4; L++) {
                int y0 = 0;
                for (int y = 1; y <= 512; y++)
                    if (y == 512 || le16(0xf6000 + 2 * (L * 0x200 + y)) != le16(0xf6000 + 2 * (L * 0x200 + y0))) {
                        fprintf(tf, "linescroll L%d y %3d-%3d: %04x\n", L, y0, y - 1, le16(0xf6000 + 2 * (L * 0x200 + y0)));
                        y0 = y;
                    }
            }
            int y0 = 0;
            for (int y = 1; y <= 512; y++)
                if (y == 512 || le32(0xf7000 + 4 * y) != le32(0xf7000 + 4 * y0)) {
                    fprintf(tf, "mask y %3d-%3d: %08x\n", y0, y - 1, le32(0xf7000 + 4 * y0));
                    y0 = y;
                }
            fclose(tf);
        }
        if (shot && getenv("BASS_SHOW_TILEGEN")) {
            for (int dbg : {0, 2, 6}) for (int L = 0; L < 4; L++) {
                std::vector<uint32_t> img(496 * 384, 0);
                m3::TileGen::draw_one(board, L, img.data(), 496, dbg);
                int n = 0;
                for (uint32_t px : img) if (px) n++;
                char nm[256];
                snprintf(nm, sizeof nm, "%s/layer%d_dbg%d_f%llu.png", out.c_str(), L, dbg, (unsigned long long)board.frame);
                write_png(nm, img.data(), 496, 384);
                printf("  layer %d debug %d: %d pixels\n", L, dbg, n);
            }
            printf("tilegen frame %llu: scroll %016llx %016llx priority %04x vid_reg0 %016llx mod %08x %08x\n",
                   (unsigned long long)board.frame, (unsigned long long)board.layer_scroll[0], (unsigned long long)board.layer_scroll[1],
                   board.layer_priority, (unsigned long long)board.vid_reg0, board.layer_mod1, board.layer_mod2);
        }
        if (shot) {
            char name[256];
            snprintf(name, sizeof name, "%s/f%06llu.png", out.c_str(), (unsigned long long)board.frame);
            if (gpu_w) {
                below.assign(size_t(layer_w) * 384, 0);
                above.assign(size_t(layer_w) * 384, 0);
                m3::TileGen::draw(board, false, below.data(), layer_w);
                m3::TileGen::draw(board, true, above.data(), layer_w);
                gpu.set_layers(below.data(), above.data(), layer_w);
                gpu.draw(scene, board.real3d);
                gpu.read_back(rgba);
                write_png(name, rgba.data(), gpu_w, gpu_h);
            } else {
                m3::TileGen::draw_all(board, rgba);
                write_png(name, rgba.data(), m3::TileGen::W, m3::TileGen::H);
            }
        }
        if (board.frame % 300 == 0) {
            m3::Scene sc;
            sc.build(board.real3d);
            printf("  scene: %zu viewports, %u nodes, %u models, %u polygons, %zu/%zu opaque/alpha vertices\n",
                   sc.viewports.size(), sc.nodes, sc.models, sc.polygons, sc.opaque.size(), sc.alpha.size());
            for (auto& v : sc.viewports)
                printf("    vp pri %d at %.1f,%.1f size %.1fx%.1f sx %.3f sy %.3f  %u+%u tris\n", v.priority, v.x, v.y, v.w, v.h, v.sx, v.sy, v.opaque_count / 3, v.alpha_count / 3);
        }
        if (board.frame % 60 == 0) {
            int peak = 0;
            for (size_t k = wav.size() > 1533 ? wav.size() - 1533 : 0; k < wav.size(); k++) peak = std::max(peak, std::abs(int(wav[k])));
            printf("  sound: %llu samples, link in/out %llu/%llu bytes, peak (last frame) %d\n",
                   (unsigned long long)board.sound.samples_run, (unsigned long long)board.sound.bytes_in,
                   (unsigned long long)board.sound.bytes_out, peak);
            printf("  irq enable %02x state %02x msr %08x\n", board.irq_enable_value(), board.irq_state_value(), board.cpu.s.msr);
            printf("frame %llu pc %08x 3d-frames %llu (+%llu) tex %llu dma-words %llu scsi %llu unknown r/w %llu/%llu\n",
                   (unsigned long long)board.frame, board.cpu.s.pc, (unsigned long long)board.real3d.frames,
                   (unsigned long long)(board.real3d.frames - last3d), (unsigned long long)board.real3d.texture_uploads,
                   (unsigned long long)board.dma_words, (unsigned long long)board.scsi_runs,
                   (unsigned long long)board.unknown_reads, (unsigned long long)board.unknown_writes);
            last3d = board.real3d.frames;
            fflush(stdout);
        }
    }
    if (tr.f) fclose(tr.f);
    if (getenv("BASS_SHOW_EEPROM")) {
        printf("EEPROM (dirty %d):", int(board.eeprom.dirty));
        for (int i = 0; i < 64; i++) printf("%s%04x", i % 16 ? " " : "\n  ", board.eeprom.mem[i]);
        printf("\nbackup first bytes:");
        for (int i = 0; i < 64; i++) printf("%s%02x", i % 32 ? " " : "\n  ", board.backup[i]);
        printf("\n");
    }
    if (!dump_ram.empty()) { // work RAM at the end of the run (8 MB, big-endian)
        FILE* f = fopen(dump_ram.c_str(), "wb");
        fwrite(board.ram.data(), 1, board.ram.size(), f);
        fclose(f);
    }
    if (!wav_path.empty()) write_wav(wav_path, wav);
    if (save_nvram_at_end && !nvram_dir.empty()) board.save_nvram(nvram_dir);
    if (gpu_w) gpu.shutdown();
    return 0;
}
