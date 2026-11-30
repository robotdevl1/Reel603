// bass_headless: runs the game without a window, for tests and comparison
// with MAME. TECHNICAL.md 6.
//
//   bass_headless [--data DIR] [--frames N] [--shot-every K] [--shot F,F,..]
//                 [--out DIR] [--trace FROM:COUNT] [--log-io]
//                 [--press FRAME-UNTIL:NAME,...]
#include "../board/model3.h"
#include "../video/tilegen.h"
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
    for (int i = 1; i < argc; i++) {
        std::string a = argv[i];
        auto next = [&]() -> std::string { if (i + 1 >= argc) { fprintf(stderr, "%s needs a value\n", a.c_str()); exit(2); } return argv[++i]; };
        if (a == "--data") data = next();
        else if (a == "--frames") frames = strtoull(next().c_str(), nullptr, 0);
        else if (a == "--shot-every") shot_every = strtoull(next().c_str(), nullptr, 0);
        else if (a == "--shot") { std::string v = next(); for (char* p = v.data(); *p;) { shots.insert(strtoull(p, &p, 0)); if (*p == ',') p++; } }
        else if (a == "--out") out = next();
        else if (a == "--log-io") log_io = true;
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
    for (uint64_t f = 0; f < frames; f++) {
        apply_inputs(board, presses);
        board.run_frame();
        bool shot = shots.count(board.frame) || (shot_every && board.frame % shot_every == 0);
        if (shot) {
            m3::TileGen::draw_all(board, rgba);
            char name[256];
            snprintf(name, sizeof name, "%s/f%06llu.png", out.c_str(), (unsigned long long)board.frame);
            write_png(name, rgba.data(), m3::TileGen::W, m3::TileGen::H);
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
    return 0;
}
