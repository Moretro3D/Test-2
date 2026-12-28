#!/usr/bin/env python3
"""Decors de l'accueil : relief au loin + sol, sous le ciel dynamique.

Ecrit assets/home_scenes.bin (0-6 de jour, 7-13 de nuit), que pack_scene_art.py
copie sur la microSD en scene_home_N.art. Image 233x156 affichee x2, couleur 0 =
ciel visible ; le decor Vol a 56 lignes de plus, avec les deux iles flottantes.
A relancer seulement si les images changent (Pillow, numpy et scipy requis).
"""
import struct
import sys
import zlib
from pathlib import Path

import numpy as np
from PIL import Image
from scipy import ndimage

sys.path.insert(0, str(Path(__file__).resolve().parent))
import pack_scene_art as pack

ROOT = pack.ROOT
W, H, STRIP = 233, 156, 56
NAMES = ("prairie", "plage", "foret", "volcan", "montagne", "neige", "ciel")
GROUNDS = ("MEADOW", "WATER", "FOREST", "VOLCANO", "MOUNTAIN", "SNOW")
GROUND_Y = (96, 96, 96, 90, 94, 96)
rng = np.random.RandomState(5)


def art(b, night):
    im = Image.open(ROOT / f"assets/biome-{NAMES[b]}{'-nuit' if night else ''}.png").convert("RGB")
    return np.array(im.resize((W, W), Image.NEAREST)).astype(int)


def sky(b, a):
    """Ciel et nuages de l'image d'origine : ils deviennent transparents."""
    last, step = {5: 98, 6: 128}.get(b, 100), {3: 60, 5: 20}.get(b, 42)
    s = np.zeros((W, W), bool)
    todo = [(0, x) for x in range(W) if a[0, x, 2] > a[0, x, 0] + 12 or b == 3 and not 95 < x < 140]
    for p in todo:
        s[p] = True
    while todo:
        y, x = todo.pop()
        for v, u in ((y + 1, x), (y - 1, x), (y, x + 1), (y, x - 1)):
            if not (0 <= v < last and 0 <= u < W) or s[v, u] or abs(a[v, u] - a[y, x]).sum() >= step:
                continue
            r, g, c = a[v, u]
            if (r > 215 and g > 90) if b == 3 else (c >= g - 8 and c > r + 12):
                s[v, u] = True
                todo.append((v, u))
    label, count = ndimage.label(~s)
    for k in range(1, count + 1):
        if np.where(label == k)[0].max() < (62 if b in (3, 5) else 72):
            s |= label == k
    if b == 3:
        s[:104] |= (a[:104, :, 0] > 225) & (a[:104, :, 1] > 140) & (np.abs(np.arange(W) - 116) > 22)
        s[:58, 88:148] = True                       # la fumee est animee par le firmware
    return s


def relief(b, night):
    source = {1: 0, 2: 0}.get(b, b)
    day = art(source, False)
    s, a = sky(source, day), art(source, night)
    if b == 1:
        return a[:, ::-1], s[:, ::-1]
    if b == 2:                              # lisiere : deux rangs d'arbres
        out, hole = np.zeros_like(a), np.ones_like(s)
        solid = (day[..., 1] > day[..., 2] + 15) | (day.sum(-1) < 150)
        tree = np.zeros_like(s)
        tree[80:122, 2:74] = (solid & ~s)[80:122, 2:74]
        ys, xs = np.where(tree)
        for dy, step, first, tone in ((-13, 53, -30, .62), (2, 61, -8, .86)):
            for x0 in range(first, W, step):
                x, y = xs - 2 + x0, ys + dy
                ok = (x >= 0) & (x < W)
                out[y[ok], x[ok]] = a[ys[ok], xs[ok]] * tone
                hole[y[ok], x[ok]] = False
        for x in range(W):
            rows = np.where(~hole[:, x])[0]
            if len(rows):
                out[rows.max():130, x] = out[rows.max(), x]
                hole[rows.max():130, x] = False
        return out, hole
    return a, s


def ground(b, night):
    arrays = pack.arrays("home_habitat_sprites.h")
    pal = np.array(arrays[f"HOME_{GROUNDS[b]}_PALETTE"][0])
    idx = np.array(arrays[f"HOME_{GROUNDS[b]}_PIXELS"][0]).reshape(105, 250)
    c = pal[idx]
    rgb = np.stack([(c >> 11) * 255 // 31, (c >> 5 & 63) * 255 // 63, (c & 31) * 255 // 31], -1).astype(float)
    if night:
        lava = (rgb[..., 0] > 200) & (rgb[..., 2] < 90) & (b == 3)
        rgb = np.where(lava[..., None], rgb, rgb * (.38, .5, .62) + (8, 16, 44))
    return rgb.astype(int), idx > 0


def cloud_floor(night):
    """Mer de nuages du type Vol."""
    a, blue = art(6, night), art(6, False)[..., 0] < 165
    blue[:111] = False
    for y in range(118, 152):
        a[y, blue[y]] = a[47 + y, blue[y]]
    x = np.arange(W)
    top = np.full(W, 9.)
    for c, r, y in ((-2, 30, 12), (28, 20, 8), (52, 15, 9), (76, 13, 8), (98, 15, 10), (122, 16, 10), (146, 13, 8),
                    (170, 16, 9), (196, 19, 8), (222, 20, 6), (238, 28, 8)):
        q = np.abs(x - c) < r
        top[q] = np.minimum(top[q], y - np.sqrt(r * r - (x[q] - c) ** 2) * .8)
    top = np.round(top).astype(int)
    out, solid = np.zeros((H, W, 3), int), np.zeros((H, W), bool)
    for u in range(W):
        for y in range(101 + top[u], H):
            k = 158 + (y + u // 3) % 9 if y < 117 else 23 + y
            out[y, u] = a[k, u]
            solid[y, u] = True
        out[101 + top[u], u] = (90, 124, 186) if night else (190, 222, 248)
        out[102 + top[u]:104 + top[u], u] = (170, 196, 236) if night else (255, 255, 255)
    return out, solid


def scene(b, night):
    far, hole = relief(b, night)
    rows = H + (STRIP if b == 6 else 0)
    out, solid = np.zeros((rows, W, 3), int), np.zeros((rows, W), bool)
    if b < 6:
        out[:H], solid[:H] = far[:H], ~hole[:H]
        g, ok = ground(b, night)
        y0 = GROUND_Y[b]
        out[y0:H][ok[:H - y0, 9:9 + W]] = g[:H - y0, 9:9 + W][ok[:H - y0, 9:9 + W]]
        solid[y0:H] |= ok[:H - y0, 9:9 + W]
    else:
        day = art(6, False)
        middle = np.abs(np.arange(W) - 116) < 84
        water = (day[..., 0] < 150) & (day[..., 2] > 215)
        side = ~hole & ~middle
        side[:52] = False
        side = ndimage.binary_opening(side, np.ones((9, 9)), border_value=0) | (side & (np.abs(np.arange(W) - 116) > 107))
        out[:H - 22], solid[:H - 22] = far[22:H], side[22:H]
        g, ok = cloud_floor(night)
        out[:H][ok], solid[:H] = g[ok], solid[:H] | ok
        r, v, c = np.moveaxis(day[74:74 + STRIP], -1, 0)   # les iles : tout sauf le ciel, l'eau et les nuages
        solid_part = ~((c > r + 25) & (c > v + 8)) & ~((r > 225) & (c > 245))
        zone = np.zeros_like(solid_part)
        zone[:, 47:92] = zone[:, 148:184] = True
        label, count = ndimage.label(solid_part & zone)
        keep = np.zeros_like(solid_part)
        for k in range(1, count + 1):
            if (label == k).sum() > 60:
                keep |= label == k
        keep = ndimage.binary_fill_holes(keep)
        out[H:], solid[H:] = far[74:74 + STRIP], keep
    label, count = ndimage.label(solid[:H])
    for k in range(1, count + 1):
        if (label == k).sum() < 150:
            solid[:H] &= label != k
    return out, solid


def encode(out, solid):
    im = Image.fromarray(np.clip(out, 0, 255).astype("uint8")).quantize(255, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE)
    colors = np.array(im.getpalette()[:765] + [0] * 765)[:765].reshape(255, 3)
    pal = [0] + [int((r >> 3) << 11 | (g >> 2) << 5 | b >> 3) for r, g, b in colors]
    idx = np.where(solid, np.array(im).astype(int) + 1, 0).astype("uint8").tobytes()
    z = zlib.compressobj(9, zlib.DEFLATED, -15)
    return pack.encode(pal, z.compress(idx) + z.flush())


if __name__ == "__main__":
    blobs = [encode(*scene(b, night)) for night in (False, True) for b in range(7)]
    (ROOT / "assets/home_scenes.bin").write_bytes(b"".join(struct.pack("<I", len(x)) + x for x in blobs))
    print(len(blobs), "decors,", sum(map(len, blobs)) // 1024, "Ko")
