#!/usr/bin/env python3
"""Vignette ARENE de l'accueil : la vignette Local en miroir, en dore, avec une arene.

Dessin original en pixels ; relancer puis executer pack_home_tabs.py.
"""
import colorsys
from pathlib import Path
from PIL import Image, ImageOps

DESIGN = Path(__file__).resolve().parents[1] / "assets/design"
ICON = """
.........KK.........
........KWWK........
.......KRRRRK.......
......KRrrrrRK......
....KKRrrrrrrRKK....
..KKRRrrrrrrrrRRKK..
.KRRRRRRRRRRRRRRRRK.
KKKKKKKKKKKKKKKKKKKK
.KSSSSSSKKKKSSSSSSK.
.KSBBSSKRRRRKSSBBSK.
.KSBBSKRRRRRRKSBBSK.
.KSSSSKKKWWKKKSSSSK.
.KSBBSKWWWWWWKSBBSK.
.KSBBSSKWWWWKSSBBSK.
.KssssssKKKKssssssK.
KKKKKKKKKKKKKKKKKKKK
""".split()
INK = {"K": (24, 20, 34), "W": (255, 252, 240), "R": (232, 66, 62), "r": (255, 116, 96),
       "S": (236, 232, 220), "s": (188, 182, 176), "B": (92, 196, 232)}

tab = Image.open(DESIGN / "home-tab-local.png").convert("RGBA")
w, h = tab.size
# Efface les fleches : chaque ligne reprend sa couleur de fond.
for y in range(12, 40):
    row = [tab.getpixel((x, y)) for x in range(w)]
    solid = [x for x in range(w) if row[x][3] > 200]
    base = row[solid[0] + 5]
    for x in solid[5:]:
        if max(row[x][:3]) > max(base[:3]) + 18:
            tab.putpixel((x, y), base)
tab = ImageOps.mirror(tab)
for y in range(h):
    for x in range(w):
        r, g, b, a = tab.getpixel((x, y))
        if a:
            _, s, v = colorsys.rgb_to_hsv(r / 255, g / 255, b / 255)
            r, g, b = colorsys.hsv_to_rgb(0.105 - 0.05 * (1 - v), min(1, 0.35 + s * 0.6), min(1, v * 1.45))
            tab.putpixel((x, y), (int(r * 255), int(g * 255), int(b * 255), a))
for j, line in enumerate(ICON):
    for i, c in enumerate(line):
        if c != ".":
            tab.putpixel((37 + i, 19 + j), INK[c] + (255,))
tab.save(DESIGN / "home-tab-arena.png")
