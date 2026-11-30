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
    board.reset();
    if (tr.count) {
        tr.f = fopen((out + "/trace.txt").c_str(), "w");
        board.cpu.trace = trace_fn;
        board.cpu.trace_user = &tr;
    }
    std::vector<uint32_t> rgba;
    uint64_t last3d = 0;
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
        board.run_frame();
        // the scene as the last display list of this frame left it
        if (gpu_w && board.frame_3d_ready) { scene.build(board.real3d); board.frame_3d_ready = false; }
        bool shot = shots.count(board.frame) || (shot_every && board.frame % shot_every == 0);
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
    if (gpu_w) gpu.shutdown();
    return 0;
}
