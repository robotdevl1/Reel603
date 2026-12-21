#!/usr/bin/env python3
# A mock-up of the title picture's backdrop (ROADMAP 2 step 3): a 3D-only shot of
# frame 10816 (`M3_NO_LAYERS=1 ... --shot 10816 --gpu 1920x1080 --wide`), flipped,
# its flat blue backdrop (RGB 37,140,255) replaced: A gradient, B rays, C
# caustics, D haze and motes, E the first mix; F-I the shimmer reworked as a
# caustic net (I4), J the game's own caustic texture (J2 proposed; user 2026-12-21: E a good start, the
# shimmer to be more real but still arcade). Pictures to out/ only (made
# from the ROMs). Our code (MIT). Usage: title_backdrop_mock.py SHOT.png OUTDIR
import sys, numpy as np
from PIL import Image, ImageFilter
src, outdir = sys.argv[1], sys.argv[2]
im = np.asarray(Image.open(src).convert('RGB')).astype(np.float32)[:, ::-1]   # flipped
H, W, _ = im.shape
bg = np.array([37, 140, 255], np.float32)
d = np.abs(im - bg).sum(2)
mask = np.clip(1 - d / 60, 0, 1)[..., None]            # 1 on the backdrop, soft at edges
y = np.linspace(0, 1, H)[:, None, None]; x = np.linspace(0, 1, W)[None, :, None]
rng = np.random.default_rng(3)
def noise(scale, seed):
    r = np.random.default_rng(seed).random((H // scale + 2, W // scale + 2)).astype(np.float32)
    return np.asarray(Image.fromarray((r * 255).astype(np.uint8)).resize((W, H), Image.BICUBIC)).astype(np.float32)[..., None] / 255
# A: depth gradient, light from the surface
top, deep = np.array([120, 200, 255]), np.array([6, 40, 95])
A = top * (1 - y) ** 1.6 + deep * (1 - (1 - y) ** 1.6)
A = A * np.ones((1, W, 1))
# B: A + god rays from top left
ang = np.arctan2(x * W - W * 0.25, y * H + H * 0.3)
rays = (np.sin(ang * 23) * 0.5 + 0.5) ** 6 + (np.sin(ang * 41 + 1.3) * 0.5 + 0.5) ** 8
rays = rays * (1 - y) ** 1.2
B = A + rays * np.array([90, 120, 110]) * 0.55
# C: B + caustic shimmer near the surface (ridged noise)
n = noise(40, 5) * 0.6 + noise(17, 9) * 0.4
ridge = (1 - np.abs(n * 2 - 1)) ** 8
C = B + ridge * np.array([140, 180, 170]) * (1 - y) ** 3 * 0.9
# D: C + distant haze shapes (blurred rocks/weeds silhouettes) and particles
far = noise(120, 11)
far = (far > 0.55).astype(np.float32) * (y > 0.45)
far = np.asarray(Image.fromarray((far[..., 0] * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(25))).astype(np.float32)[..., None] / 255
D = C * (1 - far * 0.35) + np.array([10, 50, 90]) * far * 0.35
p = np.zeros((H, W), np.float32)
for _ in range(260):
    py, px, r = rng.integers(0, H), rng.integers(0, W), rng.uniform(1, 3.5)
    p[max(0, int(py - r)):int(py + r) + 1, max(0, int(px - r)):int(px + r) + 1] = rng.uniform(0.3, 1)
p = np.asarray(Image.fromarray((p * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(1.2))).astype(np.float32)[..., None] / 255
D = D + p * 120
for name, bgimg in (('A', A), ('B', B), ('C', C), ('D', D)):
    o = im * (1 - mask) + np.clip(bgimg, 0, 255) * mask
    Image.fromarray(np.clip(o, 0, 255).astype(np.uint8)).save(f'{outdir}/{name}.png')
Image.fromarray(im.astype(np.uint8)).save(f'{outdir}/0.png')
# E: A + few soft rays + faint caustic at the very top + a few motes
ang = np.arctan2(x * W - W * 0.35, y * H + H * 0.6)
r = (np.sin(ang * 9) * 0.5 + 0.5) ** 4 * 0.6 + (np.sin(ang * 17 + 2.1) * 0.5 + 0.5) ** 6 * 0.4
r = np.asarray(Image.fromarray((r[..., 0] * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(18))).astype(np.float32)[..., None] / 255
E = A + r * (1 - y) ** 1.8 * np.array([70, 95, 90])
E = E + ridge * np.array([110, 150, 140]) * np.clip(1 - y * 4, 0, 1) ** 2 * 0.5
E = E + p * 60 * (p > 0.5)
o = im * (1 - mask) + np.clip(E, 0, 255) * mask
Image.fromarray(np.clip(o, 0, 255).astype(np.uint8)).save(f'{outdir}/E.png')

# F: E with the shimmer as the surface seen from below: a caustic net (cell
# edges of jittered points: the second-nearest minus the nearest distance),
# in perspective (cells large overhead, smaller and fainter toward the
# horizon), two layers, crisp lines with a soft glow
def worley_edges(u, v, seed):
    rs = np.random.default_rng(seed)
    G = 64
    jit = rs.random((G, G, 2)).astype(np.float32)
    iu, iv = np.floor(u).astype(int), np.floor(v).astype(int)
    f1 = np.full(u.shape, 9.0, np.float32); f2 = f1.copy()
    for dy in (-1, 0, 1):
        for dx in (-1, 0, 1):
            cu, cv = iu + dx, iv + dy
            j = jit[cv % G, cu % G]
            d = np.hypot(cu + j[..., 0] - u, cv + j[..., 1] - v)
            f2 = np.where(d < f1, f1, np.minimum(f2, d)); f1 = np.minimum(f1, d)
    return f2 - f1
def caustic(horizon, scale, line, glow, seeds=(21, 22)):
    yy, xx = np.mgrid[0:H, 0:W].astype(np.float32)
    t = np.clip(yy / (H * horizon), 0, 0.97)               # 0 overhead .. 1 at the horizon
    depth = 1 / (1 - t)                                     # distance along the surface
    u = (xx - W * 0.5) / W * depth * scale; v = depth * scale * 0.9
    e = worley_edges(u, v, seeds[0]) * 0.65 + worley_edges(u * 1.7 + 3.1, v * 1.7 + 1.3, seeds[1]) * 0.35
    lines = np.clip(1 - e / line, 0, 1) ** 3                # thin bright lines on the cell edges
    soft = np.asarray(Image.fromarray((lines * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(6))).astype(np.float32) / 255
    fade = (1 - t) ** 1.5 * (yy < H * horizon)
    return ((lines + soft * glow) * fade)[..., None]
for name, (hz, sc, ln, gl, k) in {'F1': (0.42, 5, 0.10, 1.2, 1.0), 'F2': (0.48, 4, 0.08, 1.6, 1.15), 'F3': (0.36, 7, 0.12, 0.9, 0.85)}.items():
    c = caustic(hz, sc, ln, gl)
    F = A + r * (1 - y) ** 1.8 * np.array([70, 95, 90]) + c * np.array([150, 215, 235]) * k + p * 60 * (p > 0.5)
    o = im * (1 - mask) + np.clip(F, 0, 255) * mask
    Image.fromarray(np.clip(o, 0, 255).astype(np.uint8)).save(f'{outdir}/{name}.png')

# G: the caustic net with a gentle perspective (cells at most ~2.5x smaller
# toward the horizon), so the net stays readable: arcade, not a simulation
def caustic2(horizon, cells, line, glow, squash, seeds=(31, 32)):
    yy, xx = np.mgrid[0:H, 0:W].astype(np.float32)
    t = np.clip(yy / (H * horizon), 0, 1)
    k = 1 + 1.5 * t                                         # the cells' shrink toward the horizon
    u = (xx - W * 0.5) / W * cells * k
    v = (t + 0.75 * t * t) * cells * horizon * H / W * squash
    e = worley_edges(u, v, seeds[0]) * 0.7 + worley_edges(u * 2.1 + 5.3, v * 2.1 + 2.7, seeds[1]) * 0.3
    lines = np.clip(1 - e / line, 0, 1) ** 2.5
    soft = np.asarray(Image.fromarray((lines * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(5))).astype(np.float32) / 255
    fade = np.clip(1 - t, 0, 1) ** 1.3
    return ((lines * 0.9 + soft * glow) * fade)[..., None]
for name, (hz, cells, ln, gl, sq, kk) in {'G1': (0.45, 9, 0.09, 1.0, 1.8, 1.0), 'G2': (0.40, 12, 0.08, 0.8, 2.2, 0.9), 'G3': (0.50, 7, 0.11, 1.3, 1.5, 1.1)}.items():
    c = caustic2(hz, cells, ln, gl, sq)
    G = A + r * (1 - y) ** 1.8 * np.array([70, 95, 90]) + c * np.array([150, 220, 240]) * kk + p * 60 * (p > 0.5)
    o = im * (1 - mask) + np.clip(G, 0, 255) * mask
    Image.fromarray(np.clip(o, 0, 255).astype(np.uint8)).save(f'{outdir}/{name}.png')

# H: as G, but each net's lines drawn whole and the two laid over each other
# (the brighter wins), so the lines stay joined
def caustic3(horizon, cells, line, glow, squash, second, seeds=(41, 42)):
    yy, xx = np.mgrid[0:H, 0:W].astype(np.float32)
    t = np.clip(yy / (H * horizon), 0, 1)
    k = 1 + 1.2 * t
    u = (xx - W * 0.5) / W * cells * k
    v = (t + 0.6 * t * t) * cells * horizon * H / W * squash
    l1 = np.clip(1 - worley_edges(u, v, seeds[0]) / line, 0, 1) ** 2
    l2 = np.clip(1 - worley_edges(u * 2.3 + 5.3, v * 2.3 + 2.7, seeds[1]) / (line * 1.3), 0, 1) ** 2
    lines = np.maximum(l1, l2 * second)
    soft = np.asarray(Image.fromarray((lines * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(5))).astype(np.float32) / 255
    fade = np.clip(1 - t, 0, 1) ** 1.3
    return ((lines * 0.85 + soft * glow) * fade)[..., None]
for name, (hz, cells, ln, gl, sq, sec, kk) in {'H1': (0.45, 8, 0.07, 0.9, 1.6, 0.45, 0.9), 'H2': (0.42, 11, 0.06, 0.8, 2.0, 0.35, 0.85), 'H3': (0.50, 6, 0.08, 1.1, 1.4, 0.5, 1.0)}.items():
    c = caustic3(hz, cells, ln, gl, sq, sec)
    Hh = A + r * (1 - y) ** 1.8 * np.array([70, 95, 90]) + c * np.array([150, 220, 240]) * kk + p * 60 * (p > 0.5)
    o = im * (1 - mask) + np.clip(Hh, 0, 255) * mask
    Image.fromarray(np.clip(o, 0, 255).astype(np.uint8)).save(f'{outdir}/{name}.png')

# I: as H, with the net bent by a smooth wave field (wobbly, joined lines)
# and its brightness varied along them (patches of brighter light)
def caustic4(horizon, cells, line, glow, squash, second, warp, seeds=(51, 52)):
    yy, xx = np.mgrid[0:H, 0:W].astype(np.float32)
    t = np.clip(yy / (H * horizon), 0, 1)
    k = 1 + 1.2 * t
    u = (xx - W * 0.5) / W * cells * k
    v = (t + 0.6 * t * t) * cells * horizon * H / W * squash
    wu = (noise(90, seeds[0] + 7)[..., 0] - 0.5) + (noise(45, seeds[0] + 8)[..., 0] - 0.5) * 0.5
    wv = (noise(90, seeds[0] + 9)[..., 0] - 0.5) + (noise(45, seeds[0] + 10)[..., 0] - 0.5) * 0.5
    u2, v2 = u + wu * warp, v + wv * warp
    l1 = np.clip(1 - worley_edges(u2, v2, seeds[0]) / line, 0, 1) ** 2
    l2 = np.clip(1 - worley_edges(u2 * 2.3 + 5.3 + wv * warp, v2 * 2.3 + 2.7 + wu * warp, seeds[1]) / (line * 1.3), 0, 1) ** 2
    lines = np.maximum(l1, l2 * second) * (0.55 + 0.9 * noise(150, seeds[1] + 3)[..., 0])
    lines = np.clip(lines, 0, 1.2)
    soft = np.asarray(Image.fromarray((np.clip(lines, 0, 1) * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(5))).astype(np.float32) / 255
    fade = np.clip(1 - t, 0, 1) ** 1.3
    return ((lines * 0.85 + soft * glow) * fade)[..., None]
for name, (hz, cells, ln, gl, sq, sec, wp, kk) in {'I1': (0.45, 8, 0.07, 0.9, 1.6, 0.4, 1.6, 0.9), 'I2': (0.42, 11, 0.06, 0.8, 2.0, 0.3, 2.2, 0.85), 'I3': (0.48, 7, 0.08, 1.1, 1.5, 0.45, 1.2, 0.95)}.items():
    c = caustic4(hz, cells, ln, gl, sq, sec, wp)
    Ii = A + r * (1 - y) ** 1.8 * np.array([70, 95, 90]) + c * np.array([150, 220, 240]) * kk + p * 60 * (p > 0.5)
    o = im * (1 - mask) + np.clip(Ii, 0, 255) * mask
    Image.fromarray(np.clip(o, 0, 255).astype(np.uint8)).save(f'{outdir}/{name}.png')
# I4: a gentler bend (between H2's straight net and I2's)
c = caustic4(0.42, 10, 0.065, 0.85, 1.9, 0.35, 0.9)
Ii = A + r * (1 - y) ** 1.8 * np.array([70, 95, 90]) + c * np.array([150, 220, 240]) * 0.9 + p * 60 * (p > 0.5)
o = im * (1 - mask) + np.clip(Ii, 0, 255) * mask
Image.fromarray(np.clip(o, 0, 255).astype(np.uint8)).save(f'{outdir}/I4.png')

# J: the game's own caustic texture (tex0 0x9230: 128x128, ARGB1555, sheet 0;
# the tutorial's lake floor and the intro's surface overhead) on the surface
# overhead, in perspective, over E's gradient and shafts. Needs the .pic:
# third argument (the frame's --dump-3d file).
if len(sys.argv) > 3:
    s = np.fromfile(sys.argv[3], np.uint16, 2048 * 1024, offset=4 + 0x900000).reshape(1024, 2048)[256:384, 1536:1664].astype(np.uint32)
    tex = np.stack([(s >> 10) & 31, (s >> 5) & 31, s & 31], -1).astype(np.float32) * 255 / 31
    def surface(horizon, tiles, squash, k_s):
        yy, xx = np.mgrid[0:H, 0:W].astype(np.float32)
        t = np.clip(yy / (H * horizon), 0, 0.999)
        depth = 1 / (1 - 0.8 * t)                           # at most 5x farther at the horizon
        u = ((xx - W * 0.5) / W * tiles * depth) * 128
        v = (depth * tiles * squash) * 128
        # bilinear, tiled
        u0, v0 = np.floor(u), np.floor(v); fu, fv = (u - u0)[..., None], (v - v0)[..., None]
        u0, v0 = u0.astype(int) % 128, v0.astype(int) % 128; u1, v1 = (u0 + 1) % 128, (v0 + 1) % 128
        c = (tex[v0, u0] * (1 - fu) + tex[v0, u1] * fu) * (1 - fv) + (tex[v1, u0] * (1 - fu) + tex[v1, u1] * fu) * fv
        fade = ((1 - t) ** 1.4 * (yy < H * horizon))[..., None]
        return c, fade
    for name, (hz, tiles, sq, kk) in {'J1': (0.42, 3.0, 0.9, 1.0), 'J2': (0.45, 2.2, 0.8, 1.0), 'J3': (0.40, 4.0, 1.0, 0.85)}.items():
        c, fade = surface(hz, tiles, sq, kk)
        lum = c.mean(2, keepdims=True) / 255
        lit = np.clip((lum - 0.55) * 2.2, 0, 1)               # the bright lines only
        J = A + r * (1 - y) ** 1.8 * np.array([70, 95, 90])
        J = J * (1 - fade * 0.55) + c * fade * 0.55 + lit * fade * np.array([120, 170, 180]) * kk + p * 60 * (p > 0.5)
        o = im * (1 - mask) + np.clip(J, 0, 255) * mask
        Image.fromarray(np.clip(o, 0, 255).astype(np.uint8)).save(f'{outdir}/{name}.png')
