#!/usr/bin/env python3
"""Decors de l'accueil en pleine definition, sous le ciel dynamique.

Part des originaux haute definition de assets/radar-biomes (jour) et des
versions assets/combat-*-nuit, retire leur ciel, puis ecrit
assets/home_scenes.bin (0-6 de jour, 7-13 de nuit) que pack_scene_art.py copie
sur la microSD en scene_home_N.art. Image 466x312, couleur 0 = ciel visible ;
le decor Vol a 76 lignes de plus avec ses trois iles flottantes.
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
S, H, STRIP = 466, 312, 76
NAMES = ("prairie", "plage", "foret", "volcan", "montagne", "neige", "ciel")
TOP = (-45, -28, -45, -95, -72, -100, 45)          # ligne de l'image placee en haut de l'ecran
# Iles du decor Vol : x0, x1, y0, y1 dans l'image, puis ligne de depart dans la bande.
ISLES = ((384, 466, 122, 198, 0), (64, 104, 200, 238, 0), (326, 370, 194, 228, 0))
RIDGE = {
    3: ((0, 43), (20, 43), (26, 60), (28, 73), (37, 64), (40, 52), (60, 52), (61, 80), (68, 84), (80, 79), (90, 77),
        (100, 75), (113, 67), (125, 75), (139, 77), (150, 82), (165, 88), (180, 90), (193, 85), (205, 90), (220, 86),
        (236, 78), (250, 82), (262, 79), (275, 70), (285, 62), (291, 60), (344, 60), (355, 66), (370, 75), (380, 80),
        (393, 76), (405, 80), (420, 78), (432, 78), (447, 67), (460, 72), (466, 73)),
    4: ((0, 41), (10, 44), (14, 50), (26, 56), (31, 64), (37, 58), (45, 60), (55, 70), (70, 71), (77, 75), (80, 95),
        (84, 99), (100, 97), (112, 96), (122, 94), (133, 87), (143, 94), (155, 97), (170, 100), (187, 98), (200, 101),
        (210, 99), (225, 96), (238, 88), (247, 84), (258, 92), (268, 93), (275, 88), (283, 90), (292, 83), (300, 80),
        (309, 71), (320, 79), (330, 75), (345, 65), (361, 55), (375, 64), (390, 76), (405, 83), (420, 88), (430, 92),
        (440, 85), (453, 78), (466, 86)),
    5: ((0, 84), (95, 82), (105, 75), (118, 73), (130, 68), (142, 73), (155, 80), (165, 78), (178, 76), (190, 70),
        (200, 67), (208, 71), (220, 66), (232, 58), (240, 54), (250, 55), (262, 45), (272, 38), (280, 40), (290, 33),
        (303, 27), (315, 33), (330, 43), (345, 53), (355, 57), (370, 53), (382, 59), (398, 67), (413, 62), (425, 66),
        (466, 74)),
}


def load(path, size=S):
    return np.array(Image.open(ROOT / "assets" / path).convert("RGB").resize((size, size), Image.LANCZOS)).astype(float)


def picture(b, night):
    day = load(f"radar-biomes/{NAMES[b]}.png")
    if not night:
        return day
    # La nuit existe en 200x200 : ses couleurs, avec le detail fin de l'image de jour.
    dark = load(f"combat-{NAMES[b]}-nuit.png")
    small = np.array(Image.fromarray(day.astype("uint8")).resize((200, 200), Image.BOX).resize((S, S), Image.LANCZOS)).astype(float)
    detail = (day.sum(-1) + 60) / (small.sum(-1) + 60)
    return np.clip(dark * np.clip(detail, .65, 1.5)[..., None], 0, 255)


def flatten(img, hole, sea=181, last=392, rows=H - 209):
    """Plage vue plus bas sur l'horizon : la mer se resserre et le sable remonte."""
    low = Image.fromarray(img[sea:last].astype("uint8")).resize((S, rows), Image.LANCZOS)
    out, open_ = img.copy(), hole.copy()
    out[sea:sea + rows], open_[sea:sea + rows] = np.array(low), False
    return out, open_


def components(mask, smallest):
    label, count = ndimage.label(mask)
    if not count:
        return mask
    size = ndimage.sum(mask, label, range(1, count + 1))
    return np.isin(label, 1 + np.where(size >= smallest)[0])


def sky(b, a):
    """Pixels du ciel d'origine, remplaces par le ciel dynamique."""
    r, g, c = np.moveaxis(a, -1, 0)
    y, x = np.mgrid[:S, :S]
    pale = (c >= g - 6) & (g >= r - 14) & (c > 150)
    if b == 0:
        s = pale & (y < 178) & ~((c < 215) & (y > 150))
        s[:150] = True
    elif b == 1:
        s = pale & (y < 181)
        s |= (y < 181) & ~components(~s & (y < 181), 90)
        s |= (y < 168 + 4 * np.sin(x / 9.)) & (x < 240)            # le palmier cachait le ciel
        s |= (y < 181) & ~components(~s & (y < 181), 90)
    elif b == 6:
        s = (c > r + 62) & (c > 190)
        land = ~s
        s |= ~components(land, 1500) & (y < 300)
    else:
        line = np.interp(np.arange(S), *zip(*RIDGE[b]))[None, :]
        near = np.abs(y - line) <= 5
        if b == 3:
            looks = (r - c > 70) & (r > 150)
        elif b == 4:
            looks = (c > 225) & (r < 125) & (c - r > 95)
        else:
            looks = (c > 215) & (r > 120) & (r < 178) & (c - r > 62)
        if b == 5:
            near = np.zeros_like(near)               # neige et ciel se ressemblent : trace seul
        if b == 3:
            near &= (x < 288) | (x > 347)            # le cratere est fume par le firmware
        s = np.where(near, looks | (y < line - 3), y < line)
        if b == 5:
            tree = ndimage.binary_closing(a.sum(-1) < 400, iterations=6)
            tree = ndimage.binary_fill_holes(tree) & ((x < 112) | (x > 360))
            s &= ~components(tree, 60)
        if b == 4:
            s &= ~((g > c) & (y > 40))
        s |= ~components(~s, 400)
    if b in (1, 3, 4):                             # un trou ferme n'est jamais du ciel
        label, _ = ndimage.label(s)
        s = label == label[0, S // 2]
    return s


# Sapins du decor de neige (1254x1254) : cadre, sommet et demi-largeur au pied.
FIRS = ((0, 12, 168, 288, 70, 98), (172, 156, 304, 328, 231, 74), (1108, 102, 1254, 312, 1178, 74), (1036, 180, 1150, 312, 1094, 62))


def fir(index, height, night, haze=0.0):
    """Un sapin deneige : la neige devient de jeunes aiguilles vert clair."""
    x0, y0, x1, y1, top, half = FIRS[index]
    a = np.array(Image.open(ROOT / "assets/radar-biomes/neige.png").convert("RGB").crop((x0, y0, x1, y1))).astype(float)
    h, w = a.shape[:2]
    y, x = np.mgrid[:h, :w]
    r, g, c = np.moveaxis(a, -1, 0)
    light = a.sum(-1) / 765
    inside = np.abs(x - (top - x0)) <= 12 + half * y / h
    dark = inside & (light < .44) & ~((c > r + 60) & (light > .36))
    # Contour gauche et droit de chaque ligne ; les trous et la pointe, dont le
    # trait est trop clair, sont completes d'apres les lignes voisines.
    edge = np.full((h, 2), np.nan)
    for row in range(h):
        found = np.where(dark[row])[0]
        if len(found) > 1:
            edge[row] = found[0], found[-1]
    width = np.nan_to_num(edge[:, 1] - edge[:, 0])
    good = width >= np.maximum(8, .72 * ndimage.maximum_filter1d(ndimage.median_filter(width, 9), 9))
    foot = y[:, 0] > h * .86                             # le tronc est etroit : on le garde tel quel
    good |= foot & (width > 0)
    good[:6], edge[0], good[0] = False, (top - x0 - 2, top - x0 + 2), True
    rows = np.arange(h)
    left, right = (np.interp(rows, rows[good], edge[good, k]) for k in (0, 1))
    solid = (x >= left[:, None]) & (x <= right[:, None])
    solid &= ~((y > h * .84) & (light > .55))              # neige du sol
    solid = components(solid, 60)
    wood = (r > g + 8) & (r > c + 8) & (y > h * .8)
    k = np.clip((light - .16) / .78, 0, 1)[..., None]
    shades = np.array(((14, 44, 40), (28, 84, 52), (62, 132, 60), (122, 184, 78), (166, 212, 96.)))
    at = k[..., 0] * 4
    n = np.minimum(at.astype(int), 3)
    green = shades[n] + (shades[n + 1] - shades[n]) * (at - n)[..., None]
    a = np.where(wood[..., None], a, green)
    if night:
        a = a * (.26, .44, .66) + (4, 12, 30)
    a = a * (1 - haze) + np.array((26, 60, 96) if night else (120, 186, 196.)) * haze
    size = (max(1, round(w * height / h)), height)
    pic = np.array(Image.fromarray(a.astype("uint8")).resize(size, Image.LANCZOS)).astype(float)
    alpha = np.array(Image.fromarray((solid * 255).astype("uint8")).resize(size, Image.LANCZOS)) > 127
    return pic, alpha, round((top - x0) * height / h)


def fir_wood(night):
    """Petite foret de sapins : lisiere au fond, grands arbres sur les cotes, clairiere."""
    img, day = picture(0, night), picture(0, False)
    hole = sky(0, day)
    img = img * ((.80, .86, .84) if not night else (.86, .92, .92))
    # (sapin, x, pied, hauteur, brume) : du plus loin au plus proche.
    plan = [(k % 4, 6 + k * 21 + (k * 7) % 9, 180 + (k * 5) % 4, 40 + (k * 13) % 15, .38) for k in range(23)]
    plan += [((k + 1) % 4, 4 + k * 35 + (k * 11) % 13, 190 + (k * 3) % 5, 54 + (k * 17) % 18, .14) for k in range(14)]
    plan += [(1, 118, 203, 82, 0), (3, 352, 202, 78, 0), (0, 74, 214, 112, 0), (2, 398, 213, 108, 0), (1, 28, 226, 128, 0), (0, 446, 224, 130, 0)]
    for index, x, foot, height, haze in plan:
        pic, alpha, axis = fir(index, height, night, haze)
        if not haze:                                     # ombre douce au pied
            yy, xx = np.mgrid[:S, :S]
            img = np.where((((xx - x - 6) / (height * .34)) ** 2 + ((yy - foot) / 6.) ** 2 < 1)[..., None], img * .72, img)
        h, w = alpha.shape
        left, top = x - axis, foot - h
        a, b = max(0, left), min(S, left + w)
        part = alpha[:, a - left:b - left]
        img[top:foot, a:b][part] = pic[:, a - left:b - left][part]
        hole[top:foot, a:b][part] = False
    return img, hole


def scene(b, night):
    if b == 2:
        img, hole = fir_wood(night)
    else:
        day, img = picture(b, False), picture(b, night)
        hole = sky(b, day)
    if b == 1:
        img, hole = flatten(img, hole)
    rows = H + (STRIP if b == 6 else 0)
    out, solid = np.zeros((rows, S, 3)), np.zeros((rows, S), bool)
    if b == 6:
        r, g, c = np.moveaxis(day, -1, 0)
        land = ~((c > 228) & (r < 140)) & ~((r > 160) & (c > 210))
        for x0, x1, y0, y1, at in ISLES:
            zone = np.zeros((S, S), bool)
            zone[y0:y1, x0:x1] = True
            near = ndimage.binary_closing(components(land & zone, 40), iterations=2) & zone
            strip = slice(H + at, H + at + y1 - y0)
            out[strip, x0:x1], solid[strip, x0:x1] = img[y0:y1, x0:x1], near[y0:y1, x0:x1]
            hole = hole | ndimage.binary_dilation(near, iterations=2)
        hole |= ~components(~hole, 1500)
    first = max(0, -TOP[b])
    src = slice(first + TOP[b], H + TOP[b])
    out[first:H], solid[first:H] = img[src], ~hole[src]
    if b == 3:                                      # le cratere etait coupe tout droit : levre creusee, lave au fond
        for x in range(288, 347):
            u = (x - 288) / 58
            lip = 154 + round(5 * np.sin(np.pi * u) ** .6 + 1.2 * np.sin(x * .9)) - (3 if u < .07 else 1 if u > .93 else 0)
            low = min(lip, 154)
            out[low:lip + 3, x] = out[158, x] * .55 if night else (58, 28, 48)
            solid[low:lip, x], solid[lip:160, x] = False, True
            if .1 < u < .9:
                out[lip + 2:lip + 4, x] = (255, 176, 56) if np.sin(x * .7) > -.4 else (232, 84, 32)
    if b == 6:                                      # la mer de nuages remonte sous le Pokemon
        lift, start = 98, 268
        low, open_ = img[start:H + lift], hole[start:H + lift]
        y0 = start - lift
        fill = np.zeros_like(open_)
        bumps = 231 - 11 * np.abs(np.sin(np.arange(S) / 15.))
        fill |= np.arange(y0, H)[:, None] >= bumps[None, :]
        tone = np.array((60, 92, 150) if night else (196, 220, 250.))
        low = np.where((open_ & fill)[..., None], low * .3 + tone * .7, low)
        keep = ~open_ | fill
        solid[:H] = False                          # seules les iles flottent dans le ciel
        out[y0:H][keep], solid[y0:H] = low[keep], solid[y0:H] | keep
    return out, solid


def encode(out, solid):
    flat = np.clip(out, 0, 255).astype("uint8")
    used = Image.fromarray(flat[solid].reshape(-1, 1, 3))
    table = used.quantize(255, method=Image.Quantize.MEDIANCUT, kmeans=2, dither=Image.Dither.NONE)
    im = Image.fromarray(flat).quantize(palette=table, dither=Image.Dither.NONE)
    colors = np.array((table.getpalette() + [0] * 765)[:765]).reshape(255, 3)
    pal = [0] + [int((r >> 3) << 11 | (g >> 2) << 5 | b >> 3) for r, g, b in colors]
    idx = np.where(solid, np.minimum(np.array(im), 254).astype(int) + 1, 0).astype("uint8").tobytes()
    z = zlib.compressobj(9, zlib.DEFLATED, -15)
    return pack.encode(pal, z.compress(idx) + z.flush())


if __name__ == "__main__":
    blobs = [encode(*scene(b, night)) for night in (False, True) for b in range(7)]
    (ROOT / "assets/home_scenes.bin").write_bytes(b"".join(struct.pack("<I", len(x)) + x for x in blobs))
    print(len(blobs), "decors,", sum(map(len, blobs)) // 1024, "Ko")
