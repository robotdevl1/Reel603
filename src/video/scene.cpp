// Real3D scene walk (see scene.h). Row-vector convention: p = v * M.
#include "scene.h"
#include "../board/real3d.h"
#include <cmath>
#include <cstring>
#include <algorithm>
#include <cstdio>
#include <cstdlib>

namespace m3 {

namespace {
struct Mat { float m[4][4]; };

Mat identity() { Mat r{}; for (int i = 0; i < 4; i++) r.m[i][i] = 1; return r; }
Mat mul(const Mat& a, const Mat& b) {
    Mat r{};
    for (int i = 0; i < 4; i++)
        for (int j = 0; j < 4; j++)
            r.m[i][j] = a.m[i][0] * b.m[0][j] + a.m[i][1] * b.m[1][j] + a.m[i][2] * b.m[2][j] + a.m[i][3] * b.m[3][j];
    return r;
}
inline float f32(uint32_t w) { float f; memcpy(&f, &w, 4); return f; }

struct Walker {
    const Real3D& r;
    Scene& s;
    Mat stack[64];
    int sp = 0;
    int list_depth = 0;
    int node_depth = 0;
    uint32_t matrix_base = 0;
    Mat coord{};                 // the viewport's coordinate system (matrix 0)
    float light[3] = {0, 0, 0};
    float light_intensity = 0, ambient = 0;
    SceneViewport* vp = nullptr;
    int dump_polys = 0;

    // node / display list memory: addresses with bit 0x800000 are in the display list RAM
    const uint32_t* mem(uint32_t addr, uint32_t words) const {
        if (addr & 0x800000) {
            uint32_t a = addr & 0x7fffff;
            if (a + words > r.display_list_ram.size()) return nullptr;
            return &r.display_list_ram[a];
        }
        if (addr + words > r.culling_ram.size()) return nullptr;
        return &r.culling_ram[addr];
    }
    bool load_matrix(uint32_t n, Mat& out) const {
        const uint32_t* p = mem(matrix_base + n * 12, 12);
        if (!p) return false;
        out = Mat{};
        // translation in words 0-2, the 3x3 part column by column in 3-11
        out.m[0][0] = f32(p[3]); out.m[0][1] = f32(p[6]); out.m[0][2] = f32(p[9]);
        out.m[1][0] = f32(p[4]); out.m[1][1] = f32(p[7]); out.m[1][2] = f32(p[10]);
        out.m[2][0] = f32(p[5]); out.m[2][1] = f32(p[8]); out.m[2][2] = f32(p[11]);
        out.m[3][0] = f32(p[0]); out.m[3][1] = f32(p[1]); out.m[3][2] = f32(p[2]);
        out.m[3][3] = 1;
        return true;
    }

    void model(uint32_t addr);
    void block(uint32_t addr);
    void link(uint32_t link);
    void list(uint32_t addr);
    void viewport(int pri, uint32_t addr, int depth);
};

void Walker::link(uint32_t l) {
    if (l == 0 || l == 0x0fffffff || l == 0x00800800 || l == 0x01000000) return;
    switch (l >> 24) {
    case 0x00: block(l & 0xffffff); break;
    case 0x01: case 0x03: model(l & 0xffffff); break;
    case 0x04: list(l & 0xffffff); break;
    default: break;
    }
}

void Walker::list(uint32_t addr) {
    if (list_depth > 2) return;
    const uint32_t* p = mem(addr, 1);
    if (!p) return;
    list_depth++;
    // find the end (bit 0x02000000 marks the last entry), then draw backwards
    int n = 0;
    for (; n < 4096; n++) {
        const uint32_t* e = mem(addr + n, 1);
        if (!e) break;
        uint32_t a = *e;
        if (a & 0x02000000) { n++; break; }
        if (a == 0 || (a >> 24) != 0) break;
    }
    while (n > 0) {
        uint32_t a = *mem(addr + --n, 1) & 0xffffff;
        if (a != 0 && a != 0x800800) block(a);
    }
    list_depth--;
}

void Walker::block(uint32_t addr) {
    // Step 1.0 nodes lack the two words Step 1.5+ have after word 0
    const int off = 2;
    const uint32_t* node = mem(addr, 9 - off);
    if (!node || node_depth > 48 || sp >= 62) return;
    s.nodes++;
    node_depth++;
    uint32_t child = node[7 - off];
    uint32_t mat_index = node[3 - off] & 0xfff;
    sp++;
    stack[sp] = stack[sp - 1];
    if (node[0] & 0x10) {
        Mat t = identity();
        t.m[3][0] = f32(node[4 - off]); t.m[3][1] = f32(node[5 - off]); t.m[3][2] = f32(node[6 - off]);
        stack[sp] = mul(t, stack[sp]);
    } else if (mat_index != 0) {
        Mat m;
        if (load_matrix(mat_index, m)) stack[sp] = mul(m, stack[sp]);
    }
    if (node[0] & 0x08) { // pointer list (LOD): the first entry
        const uint32_t* l = mem(child & 0xffffff, 1);
        if (l) model(*l & 0xffffff);
    } else link(child);
    sp--;
    if ((node[0] & 7) != 6) link(node[8 - off]);
    node_depth--;
}

void Walker::model(uint32_t addr) {
    // polygon RAM below word 0x100000, VROM above
    const uint32_t* base;
    uint32_t limit;
    if (addr < 0x100000) { base = r.polygon_ram.data() + addr; limit = uint32_t(r.polygon_ram.size()) - addr; }
    else { if (addr >= r.vrom_words) return; base = r.vrom + addr; limit = r.vrom_words - addr; }
    s.models++;

    Mat mv = mul(stack[sp], coord);
    struct V { float x, y, z, u, v, nx, ny, nz; } prev[4] = {}, cur[4];
    uint32_t i = 0;
    bool first = true;
    const float fixed = 1.0f / 128.0f; // Step 1.0 positions: 17.7 fixed point
    for (int guard = 0; guard < 100000; guard++) {
        if (i + 7 > limit) return;
        const uint32_t* h = base + i;
        i += 7;
        if (first && (h[0] & 0x0f)) return;
        first = false;
        if (h[6] == 0) return;
        bool last = h[1] & 4;
        if ((h[0] & 0x300) == 0x300) return;
        int nv = (h[0] & 0x40) ? 4 : 3;
        float uvscale = (h[1] & 0x40) ? 1.0f : 1.0f / 8.0f;
        int k = 0;
        for (int v = 0; v < 4; v++) if (h[0] & (1 << v)) cur[k++] = prev[v];
        for (; k < nv; k++) {
            if (i + 4 > limit) return;
            uint32_t xw = base[i], yw = base[i + 1], zw = base[i + 2], uvw = base[i + 3];
            i += 4;
            cur[k].x = float(int32_t(xw) >> 8) * fixed;
            cur[k].y = float(int32_t(yw) >> 8) * fixed;
            cur[k].z = float(int32_t(zw) >> 8) * fixed;
            cur[k].u = float(uint16_t(uvw >> 16));
            cur[k].v = float(uint16_t(uvw));
            cur[k].nx = float(int8_t(xw)) / 127.0f;
            cur[k].ny = float(int8_t(yw)) / 127.0f;
            cur[k].nz = float(int8_t(zw)) / 127.0f;
        }
        memcpy(prev, cur, sizeof prev);
        s.polygons++;
        if (dump_polys && dump_polys > 0) {
            dump_polys--;
            fprintf(stderr, "poly @%06x: %08x %08x %08x %08x %08x %08x %08x  table[%03x]=%08x\n", addr, h[0], h[1], h[2], h[3], h[4], h[5], h[6],
                    (h[4] >> 8) & 0x7ff, r.polygon_ram[0x400 + ((h[4] >> 8) & 0x7ff)]);
        }

        uint32_t color;
        if (h[1] & 2) color = (h[4] >> 8) & 0xffffff;
        else {
            uint32_t ci = (h[4] >> 8) & 0x7ff;
            color = r.polygon_ram[0x400 + ci] & 0xffffff;
        }
        // colour words are RGB with R in bits 16-23; the vertex wants R in the low byte
        uint32_t rgb = ((color >> 16) & 0xff) | (color & 0xff00) | ((color & 0xff) << 16);
        bool opaque = h[6] & 0x800000;
        uint32_t trans = opaque ? 31 : ((h[6] >> 18) & 0x1f);
        uint32_t alpha8 = trans * 255 / 31;

        uint32_t tex0 = 0, flags = 0;
        if (h[6] & 0x400) {
            uint32_t tx = ((h[4] & 0x1f) << 1) | ((h[5] >> 7) & 1);
            uint32_t ty = h[5] & 0x1f;
            uint32_t tw = (h[3] >> 3) & 7, th = h[3] & 7;
            uint32_t fmt = (h[6] >> 7) & 7;
            if (tw >= 6 || th >= 6) { if (last) return; continue; }
            uint32_t page = (h[4] & 0x40) ? 1 : 0;
            tex0 = tx | (ty << 6) | (tw << 11) | (th << 14) | (fmt << 17) | (page << 20);
            flags |= 1;
            if (fmt != 7 && (h[3] & 0x80)) flags |= 16;
        }
        if (h[2] & 2) flags |= 2;
        if (h[2] & 1) flags |= 4;
        if (h[6] & 0x80000000u) flags |= 8;
        bool alpha = (h[6] & 1) || !opaque;
        if (alpha) flags |= 32;

        SceneVertex out[4];
        for (int v = 0; v < nv; v++) {
            const V& c = cur[v];
            float p[3];
            for (int j = 0; j < 3; j++)
                p[j] = c.x * mv.m[0][j] + c.y * mv.m[1][j] + c.z * mv.m[2][j] + mv.m[3][j];
            // vertex normal by the node matrices (rotation part, as MAME does)
            const Mat& t = mv;
            float n0 = c.nx * t.m[0][0] + c.ny * t.m[0][1] + c.nz * t.m[0][2];
            float n1 = c.nx * t.m[1][0] + c.ny * t.m[1][1] + c.nz * t.m[1][2];
            float n2 = c.nx * t.m[2][0] + c.ny * t.m[2][1] + c.nz * t.m[2][2];
            float intensity = 1.0f;
            if (!(h[6] & 0x10000)) {
                float d = std::max(0.0f, n0 * light[0] + n1 * light[1] + n2 * light[2]);
                intensity = std::clamp(d * light_intensity + ambient, 0.0f, 1.0f);
            }
            SceneVertex& o = out[v];
            o.pos[0] = p[0]; o.pos[1] = p[1]; o.pos[2] = p[2];
            o.uv[0] = c.u * uvscale; o.uv[1] = c.v * uvscale;
            o.shade = intensity;
            o.color = rgb | (alpha8 << 24);
            o.tex0 = tex0;
            o.flags = flags;
        }
        auto& dst = alpha ? s.alpha : s.opaque;
        for (int v = 2; v < nv; v++) {
            dst.push_back(out[0]);
            dst.push_back(out[v - 1]);
            dst.push_back(out[v]);
        }
        if (last) return;
    }
}

void Walker::viewport(int pri, uint32_t addr, int depth) {
    const uint32_t* node = mem(addr, 0x30);
    if (!node || depth > 32) return;
    uint32_t next = node[1];
    if (next != 0x01000000 && next != 0) viewport(pri, next, depth + 1);
    if (int((node[0] >> 3) & 3) != pri) return;

    SceneViewport v{};
    v.priority = pri;
    v.x = float(node[26] & 0xffff) / 16.0f;
    v.y = float((node[26] >> 16) & 0xffff) / 16.0f;
    v.w = float(node[20] & 0xffff) / 4.0f;
    v.h = float((node[20] >> 16) & 0xffff) / 4.0f;
    // frustum from the clip plane normals (MAME's construction)
    float left = std::atan2(f32(node[12]), f32(node[13]));
    float right = -std::atan2(f32(node[16]), -f32(node[17]));
    float top = std::atan2(f32(node[14]), f32(node[15]));
    float bottom = -std::atan2(f32(node[18]), -f32(node[19]));
    float l = std::tan(left * 0.5f), rr = std::tan(right * 0.5f);
    float t = std::tan(top * 0.5f), b = std::tan(bottom * 0.5f);
    v.sx = 2.0f / (l - rr);
    v.sy = 2.0f / (t - b);
    matrix_base = node[22];
    light[0] = f32(node[5]); light[1] = f32(node[6]); light[2] = f32(node[4]);
    light_intensity = f32(node[7]);
    if (!std::isfinite(light_intensity)) light_intensity = 0;
    ambient = float(uint8_t(node[36] >> 8)) / 256.0f;
    load_matrix(0, coord);
    Mat c{};
    c.m[0][0] = coord.m[0][1];
    c.m[1][1] = coord.m[1][2];
    c.m[2][2] = -coord.m[2][0];
    c.m[3][3] = 1;
    coord = c;

    v.first_opaque = uint32_t(s.opaque.size());
    v.first_alpha = uint32_t(s.alpha.size());
    sp = 0;
    stack[0] = identity();
    list_depth = 0;
    link(node[2]);
    v.opaque_count = uint32_t(s.opaque.size()) - v.first_opaque;
    v.alpha_count = uint32_t(s.alpha.size()) - v.first_alpha;
    if (v.opaque_count || v.alpha_count) s.viewports.push_back(v);
}
}

void Scene::build(const Real3D& r, int dump) {
    opaque.clear();
    alpha.clear();
    viewports.clear();
    models = polygons = nodes = 0;
    Walker w{r, *this};
    w.dump_polys = dump;
    for (int pri = 0; pri < 4; pri++) w.viewport(pri, 0x800000, 0);
}

} // namespace m3
