#!/usr/bin/env python3
"""Decors de l'accueil propres a Johto, Hoenn et au feu de Kanto.

Part des dessins carres de assets/home-regions, retire leur ciel uni, puis
ecrit assets/home_regions.bin que pack_scene_art.py copie sur la microSD en
scene_home_14 a scene_home_27. Image 466x312, couleur 0 = ciel visible ; la
nuit est une simple palette dans home_sky.h.
A relancer seulement si les images changent (Pillow, numpy et scipy requis).
"""
import struct
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageEnhance, ImageFilter
from scipy import ndimage

sys.path.insert(0, str(Path(__file__).resolve().parent))
from generate_home_scenes import H, ROOT, S, encode

COLORS = 56
SRC = Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / "assets/home-regions"
# Nom, debut du sol (sur 200), ligne de l'ecran ou le poser, bas du ciel (sur 200).
SCENES = (("kanto-feu", 135, 240, 100), ("johto-prairie", 121, 238, 104), ("johto-plage", 118, 246, 92), ("johto-foret", 120, 238, 86),
          ("johto-feu", 122, 238, 100), ("johto-montagne", 145, 246, 100), ("johto-neige", 124, 240, 96), ("johto-ciel", 131, 240, 101),
          ("hoenn-prairie", 108, 238, 78), ("hoenn-plage", 141, 250, 81), ("hoenn-foret", 146, 240, 80), ("hoenn-montagne", 113, 236, 110),
          ("hoenn-neige", 130, 240, 95), ("hoenn-ciel", 131, 240, 88))


def scene(name, ground, line, low):
    im = Image.open(next(SRC.glob(name + ".*"))).convert("RGB")
    n = im.width
    if name == "johto-plage":                       # le phare passait sous le bouton Local
        cut = n * 24 // 200
        im = Image.fromarray(np.pad(np.asarray(im)[:, cut:], ((0, 0), (0, cut), (0, 0)), mode="reflect"))
    a = np.asarray(im).astype(float)
    y = np.arange(n)[:, None] * 200 / n
    # Ciel uni : la couleur de reference vient du haut de l'image, ligne par ligne.
    seed = np.median(a[:max(2, n // 40)], axis=(0, 1))
    ref = np.zeros((n, 3))
    for row in range(n):
        near = np.abs(a[row] - (ref[row - 1] if row else seed)).sum(1) < 40
        ref[row] = np.median(a[row][near], axis=0) if near.sum() > n // 50 else ref[row - 1]
    far = np.abs(a - ref[:, None]).sum(2)
    x = np.arange(n)[None, :] * 200 / n
    sky = (far < (40 if name == "hoenn-ciel" else 75)) & (y < low)
    label, _ = ndimage.label(sky)
    top = np.unique(label[0])
    hole = np.isin(label, top[top > 0]) | (sky & (far < 45))
    if name == "johto-prairie":                     # les eoliennes tournent : home_sky.h les dessine
        hole |= (y < 88) & (x > 66) & (x < 134)
    if name == "hoenn-ciel":
        hole |= (y < 88) & (x < 138)
        bumps = 88 + 5 * (1 - np.abs(np.sin(x / 7.3))) + 4 * (1 - np.abs(np.sin(x / 17 + 1)))
        hole |= (y < bumps) & (x < 200) & (a.min(2) > 150)
    if name == "kanto-feu":                         # vapeur peinte, remplacee par la vapeur animee
        steam = (y > 88) & (y < 138) & (a.max(2) - a.min(2) < 60) & (a.min(2) > 95) & (x > 85)
        hole |= steam & (y < 97)
        near = ndimage.distance_transform_edt(ndimage.binary_dilation(steam, iterations=max(2, n // 100)), return_distances=False, return_indices=True)
        a = a[near[0], near[1]]
    # Pixels doubles, comme ceux des Pokemon : tout se calcule en 233x233.
    solid = np.asarray(Image.fromarray((~hole * 255).astype("uint8")).resize((S // 2, S // 2), Image.BOX)) > 150
    label, count = ndimage.label(solid)               # miettes perdues dans le ciel
    solid &= np.isin(label, 1 + np.where(ndimage.sum(solid, label, range(1, count + 1)) > 60)[0])
    at = ndimage.distance_transform_edt(ndimage.binary_dilation(hole, iterations=max(1, n // 200)), return_distances=False, return_indices=True)
    a = a[at[0], at[1]]                              # les bords ne gardent pas de bleu
    small = Image.fromarray(np.clip(a, 0, 255).astype("uint8")).resize((S // 2, S // 2), Image.LANCZOS)
    small = small.filter(ImageFilter.UnsharpMask(1.2, 110, 0))
    small = ImageEnhance.Contrast(ImageEnhance.Color(small).enhance(1.16)).enhance(1.05)
    # Peu de couleurs, en aplats : le rendu des jeux sur console portable.
    flat = small.quantize(COLORS, method=Image.Quantize.MEDIANCUT, kmeans=4, dither=Image.Dither.NONE).convert("RGB")
    big = lambda q: np.repeat(np.repeat(q, 2, 0), 2, 1)
    img, solid = big(np.asarray(flat).astype(float)), big(solid)
    up = (round(ground * S / 200) - line) & ~1
    return img[up:up + H], solid[up:up + H]


if __name__ == "__main__":
    blobs = [encode(*scene(*s)) for s in SCENES]
    (ROOT / "assets/home_regions.bin").write_bytes(b"".join(struct.pack("<I", len(x)) + x for x in blobs))
    print(len(blobs), "decors,", sum(map(len, blobs)) // 1024, "Ko, le plus gros", max(map(len, blobs)) // 1024, "Ko")
