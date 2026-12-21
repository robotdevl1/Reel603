#!/usr/bin/env python3
# A mock-up of the title picture's backdrop (ROADMAP 2 step 3): a 3D-only shot of
# frame 10816 (`M3_NO_LAYERS=1 ... --shot 10816 --gpu 1920x1080 --wide`), flipped,
# its flat blue backdrop (RGB 37,140,255) replaced: A gradient, B rays, C
# caustics, D haze and motes, E the proposed mix. Pictures to out/ only (made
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
