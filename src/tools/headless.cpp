// bass_headless: runs the game without a window, for tests and comparison
// with MAME. TECHNICAL.md 6.
//
//   bass_headless [--data DIR] [--frames N] [--shot-every K] [--shot F,F,..]
//                 [--out DIR] [--trace FROM:COUNT] [--log-io]
//                 [--press FRAME-UNTIL:NAME,...]
#include "../board/model3.h"
#include "../video/tilegen.h"
#include "../video/scene.h"
#include "../video/vk_renderer.h"
#include "image.h"
#include <cstdio>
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
    for (auto& p : presses) {
        if (b.frame < p.from || b.frame > p.until) continue;
        if (p.name == "coin") b.inputs.in0 &= ~0x01;
        else if (p.name == "test") b.inputs.in0 &= ~0x04;
        else if (p.name == "service") b.inputs.in0 &= ~0x08;
        else if (p.name == "start") b.inputs.in0 &= ~0x10;
        else if (p.name == "cast") b.inputs.in2 &= ~0x01;
        else if (p.name == "select") b.inputs.in2 &= ~0x02;
    }
}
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
    board.log_io = log_io;
    board.sound_enabled = !no_sound;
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
        if (!wav_path.empty()) wav.insert(wav.end(), board.audio.begin(), board.audio.end());
        board.audio.clear();
        // the scene as the last display list of this frame left it
        if (gpu_w && board.frame_3d_ready) { scene.build(board.real3d); board.frame_3d_ready = false; }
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
    if (!wav_path.empty()) {
        FILE* f = fopen(wav_path.c_str(), "wb");
        uint32_t bytes = uint32_t(wav.size() * 2);
        auto u32 = [&](uint32_t v) { fwrite(&v, 4, 1, f); };
        auto u16 = [&](uint16_t v) { fwrite(&v, 2, 1, f); };
        fwrite("RIFF", 1, 4, f); u32(36 + bytes); fwrite("WAVEfmt ", 1, 8, f); u32(16); u16(1); u16(2);
        u32(44100); u32(44100 * 4); u16(4); u16(16); fwrite("data", 1, 4, f); u32(bytes);
        fwrite(wav.data(), 2, wav.size(), f);
        fclose(f);
    }
    if (gpu_w) gpu.shutdown();
    return 0;
}
