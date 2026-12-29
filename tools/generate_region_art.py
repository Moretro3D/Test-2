#!/usr/bin/env python3
"""Regions : cartes, ports, traversees et decors de combat en 466x466.

Lit assets/regions/*.webp et ecrit assets/region_art.bin, que pack_scene_art.py
copie sur la microSD (scene_region_N.art). Numeros :
  0-2 cartes, 3-5 ports, 6-8 cotes a l'arrivee, 9 bateau, 10 manoir, 11 glace,
  12 ilots, 13 tour, 14-34 decors (14 + region * 7 + biome), 35-37 petites
  cartes rondes du port, 38-42 ciels de traversee (soir, jour, orage,
  eclaircie, nuit), 43-44 mers (calme, orage).
Donnees : u16 largeur, u16 hauteur, pixels compresses. Couleur 255 = transparent.
"""
import struct
import sys
import zlib
from pathlib import Path

import numpy as np
from PIL import Image, ImageFilter

ROOT = Path(__file__).resolve().parents[1]
SRC = ROOT / "assets/regions"
OUT = ROOT / "assets/region_art.bin"
REGIONS = ("kanto", "johto", "hoenn")
BIOMES = ("prairie", "plage", "foret", "feu", "montagne", "neige", "ciel")
# Les sept decors d'origine gardent leur place.
OWN = {(0, 0): "prairie", (0, 1): "plage", (0, 2): "foret", (0, 4): "montagne", (0, 5): "neige", (0, 6): "ciel", (2, 3): "volcan"}


def crisp(im, w, h):
    return im.resize((w, h), Image.LANCZOS).filter(ImageFilter.UnsharpMask(.7, 70, 1))


def palette(px, count):
    """k-moyennes ponderees : une teinte vive mais rare (lave) garde sa place."""
    cells, n = np.unique(px // 6, axis=0, return_counts=True)
    c = cells * 6 + 3.
    w = n ** .5 * (1 + (c.max(1) - c.min(1)) / 110)
    rng = np.random.default_rng(1)
    if len(c) <= count:
        return c
    centers = c[rng.choice(len(c), count, False, w / w.sum())]
    for _ in range(14):
        near = nearest(c, centers)
        for i in range(count):
            q = near == i
            if q.any():
                centers[i] = (c[q] * w[q, None]).sum(0) / w[q].sum()
    return centers


def nearest(px, centers):
    # Ecarts calcules par paquets pour rester leger en memoire.
    cc = (centers ** 2).sum(1)
    return np.concatenate([(cc - 2 * part @ centers.T).argmin(1) for part in np.array_split(px.astype(np.float32), max(1, len(px) // 20000))])


def encode(rgb, alpha=None):
    h, w = rgb.shape[:2]
    flat = rgb.reshape(-1, 3).astype(int)
    solid = np.ones(h * w, bool) if alpha is None else alpha.reshape(-1)
    centers = palette(flat[solid], 255)
    index = np.full(h * w, 255, np.uint8)
    index[solid] = nearest(flat[solid], centers)
    c = np.clip(centers.round(), 0, 255).astype(int)
    pal = [(r >> 3) << 11 | (g >> 2) << 5 | b >> 3 for r, g, b in c] + [0] * (256 - len(c))
    z = zlib.compressobj(9, zlib.DEFLATED, -15)
    data = z.compress(index.tobytes()) + z.flush()
    return pal, struct.pack("<HH", w, h) + data


def sea(m, n, x, y):
    """Mer propre autour de l'ile : motif d'un coin de l'image, raccord fondu."""
    corners = [m[2:42, 2:42], m[2:42, n - 42:n - 2], m[n - 42:n - 2, 2:42], m[n - 42:n - 2, n - 42:n - 2]]
    c = min(corners, key=lambda q: q.astype(float).std((0, 1)).sum()).astype(float)
    c = np.concatenate([c, c[::-1]], 0)
    c = np.concatenate([c, c[:, ::-1]], 1)
    f = np.tile(c, (6, 6, 1))[:466, :466]
    yy, xx = np.mgrid[0:n, 0:n]
    w = np.clip(np.minimum.reduce([yy, xx, n - 1 - yy, n - 1 - xx]) / 16., 0, 1)[..., None]
    f[y:y + n, x:x + n] = f[y:y + n, x:x + n] * (1 - w) + m * w
    return f.astype(np.uint8)


def cut(name, width, trim=5, taper=False):
    """Detoure une image posee sur un fond magenta uni."""
    b = np.asarray(Image.open(SRC / f"{name}.webp").convert("RGB")).astype(int)
    g = b[3, 3]
    low = np.minimum(b[..., 0], b[..., 2]) - b[..., 1]
    a = 1 - np.clip((low / (min(g[0], g[2]) - g[1]) - .18) / .62, 0, 1)
    a[np.abs(b - g).sum(2) < 90] = 0
    c = b.astype(float)
    spill = np.clip(np.minimum(c[..., 0], c[..., 2]) - c[..., 1], 0, None) * (a < 1) * (a > 0)
    c[..., 0] -= spill
    c[..., 2] -= spill
    a[np.where((a > .5).sum(1) > 60)[0].max() + 1 - trim:] = 0
    ys, xs = np.where(a > .5)
    c, a = (q[ys.min():ys.max() + 1, xs.min():xs.max() + 1] for q in (c, a))
    h = max(1, round(width * c.shape[0] / c.shape[1]))
    size = lambda q: np.asarray(Image.fromarray(np.clip(q, 0, 255).astype(np.uint8)).resize((width, h), Image.LANCZOS)).astype(float)
    alpha = size(a * 255)
    rgb = np.clip(size(c * a[..., None]) / np.maximum(alpha, 1)[..., None] * 255, 0, 255).astype(np.uint8)
    rgb = np.asarray(Image.fromarray(rgb).filter(ImageFilter.UnsharpMask(.7, 60, 1)))
    solid = alpha > 125
    if taper:                      # les bords de l'image deviennent une cote
        for x in range(30):
            top = int(3 + x * 2.6 + 5 * np.sin(x * 1.1) + 2 * np.sin(x * 3.8))
            for q in (x, width - 1 - x):
                solid[:max(0, h - top), q] = False
    return rgb, solid


# Ciel : lignes gardees (sur 200) pour remplir 512x232, l'horizon en bas.
SKIES = (("ciel-soir", 92, 198), ("ciel-jour", 88, 196), ("ciel-orage", 62, 166), ("ciel-eclaircie", 0, 104), ("ciel-nuit", 14, 118))

# Ciels degages : lignes gardees, zone du soleil a effacer, son centre dans le dessin puis dans le jeu.
CLEAR = {"ciel-jour": (((22, 184), (184, 199)), (318, 508), (163, 94), (381, 92)),
         "ciel-eclaircie": (((14, 178), None), (0, 128), (23.5, 91), (118, 96))}


def part(name, top, low, w, h, left=0, right=200):
    im = Image.open(SRC / f"{name}.webp").convert("RGB")
    q = im.width / 200
    return np.asarray(crisp(im.crop((round(left * q), round(top * q), round(right * q), round(low * q))), w, h)).astype(float)


def voyages():
    for name, top, low in SKIES:
        a = part(name, top, low, 512, 232)
        if name in CLEAR:
            # Grand ciel resserre en hauteur ; le soleil garde ses proportions.
            (rows, foot), (l, r), (sx, sy), (cx, cy) = CLEAR[name]
            a = part(name, *rows, 512, 232 if foot is None else 196)
            if foot:
                a = np.concatenate([a, part(name, *foot, 512, 36)])
            x = np.linspace(0, 1, r - l)[None, :, None]                          # ciel nu a la place du soleil
            left, right = a[:, max(l - 8, 0):max(l, 1)].mean(1), a[:, r:r + 8].mean(1)
            if l == 0:
                left = right
            top = 60 if l == 0 else 0                                             # le nuage au-dessus reste
            a[top:196, l:r] = (left[:, None] * (1 - x) + right[:, None] * x)[top:196]
            sun = part(name, sy - 22, sy + 22, 104, 104, sx - 22, sx + 22)
            y, x = np.mgrid[:104, :104]
            fade = np.clip((51 - np.hypot(x - 52, y - 52)) / 16, 0, 1)[..., None]
            zone = np.s_[cy - 52:cy + 52, cx - 52:cx + 52]
            a[zone] = a[zone] * (1 - fade) + sun * fade
        if name == "ciel-nuit":                     # la lune sortait de l'ecran rond
            a = np.pad(a, ((0, 0), (56, 0), (0, 0)), mode="reflect")[:, :512]
        yield np.clip(a, 0, 255).astype(np.uint8), None
    for name in ("mer-calme", "mer-orage"):
        # 512 colonnes qui se raccordent, pour defiler sans fin.
        a = part(name, 8, 198, 576, 250)
        f = np.linspace(0, 1, 64)[None, :, None]
        a[:, :64] = a[:, :64] * f + a[:, 512:] * (1 - f)
        yield a[:, :512].astype(np.uint8), None


def build():
    items = []
    for name, n in zip(REGIONS, (408, 432, 400)):
        m = np.asarray(crisp(Image.open(SRC / f"carte-{name}.webp").convert("RGB"), n, n))
        items.append(encode(sea(m, n, (466 - n) // 2, min((466 - n) // 4 * 2, int((466 - n) / 2 * .75) * 2) if n != 432 else 16)))
    for name in REGIONS:
        items.append(encode(np.asarray(crisp(Image.open(SRC / f"port-{name}.webp").convert("RGB"), 466, 466))))
    for name in REGIONS:
        items.append(encode(*cut(f"cote-{name}", 496, taper=True)))
    for name, width, trim in (("bateau", 252, -1), ("manoir", 192, 15), ("glace", 176, 5), ("ilots", 184, 5), ("tour", 132, 5)):
        items.append(encode(*cut(name, width, trim)))
    for r, region in enumerate(REGIONS):
        for b, biome in enumerate(BIOMES):
            own = OWN.get((r, b))
            path = ROOT / f"assets/radar-biomes/{own}.png" if own else SRC / f"decor-{region}-{biome}.webp"
            items.append(encode(np.asarray(crisp(Image.open(path).convert("RGB"), 466, 466))))
    yy, xx = np.mgrid[0:108, 0:108]
    for name in REGIONS:
        items.append(encode(np.asarray(crisp(Image.open(SRC / f"carte-{name}.webp").convert("RGB"), 108, 108)), (xx - 53.5) ** 2 + (yy - 53.5) ** 2 < 54 ** 2))
    items += [encode(*view) for view in voyages()]
    return items


if __name__ == "__main__":
    items = build()
    OUT.write_bytes(b"".join(struct.pack("<I256H", len(d), *p) + d for p, d in items))
    print(len(items), "images,", OUT.stat().st_size // 1024, "Ko, la plus grosse", max(len(d) for _, d in items) // 1024, "Ko")
