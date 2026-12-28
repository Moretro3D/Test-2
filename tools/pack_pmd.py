#!/usr/bin/env python3
"""Empaquetador de sprites PMD (SpriteCollab) para la pantalla principal.

Genera /mons/pNNN.bin (y psNNN.bin shiny) en formato TPK2 multi-accion:

  char[4] "TPK2"
  u8  nActs
  u16 palCount
  u16 pal[palCount]                  (RGB565)
  por accion:
    u8 id, u8 w, u8 h, u8 nFrames
    u16 ms[nFrames]
    u8 data[w*h*nFrames]             (indices, 0xFF transparente)

Acciones: 0 Idle, 1 WalkL, 2 WalkR, 3 Sleep, 4 Eat, 5 Hurt, 6 Attack,
7 Pose, 8 Hop, 9 Nod, 10 DeepBreath, 11 Sit. Las que falten se omiten.

  python3 tools/pack_pmd.py             # los 386, normal + shiny
  python3 tools/pack_pmd.py 7 25        # dex concretos
  python3 tools/pack_pmd.py normal 1 4  # solo normales
"""
import math
import os
import struct
import sys
import urllib.request
import xml.etree.ElementTree as ET
from PIL import Image

OUT = os.path.join(os.path.dirname(__file__), 'sdcard', 'mons')
CACHE = os.path.join(os.path.dirname(__file__), 'pmd_cache')
BASE = 'https://raw.githubusercontent.com/PMDCollab/SpriteCollab/master/sprite'
SLOW = 1.4          # el ritmo original de PMD se siente rapido en el tamagotchi
MIN_MS = 70
ALPHA_T = 128

# (id, nombre de accion, fila del sheet) — fila None = 0 si solo hay una
# direcciones del sheet: 0 abajo, 2 DERECHA, 6 IZQUIERDA (verificado en placa)
ACTIONS = [
    (0, 'Idle', 0),
    (1, 'Walk', 6),   # izquierda
    (2, 'Walk', 2),   # derecha
    (3, 'Sleep', 0),
    (4, 'Eat', 0),
    (5, 'Hurt', 0),
    (6, 'Attack', 0),
    (7, 'Pose', 0),
    (8, 'Hop', 0),
    (9, 'Nod', 0),
    (10, 'DeepBreath', 0),
    (11, 'Sit', 0),
]


def fetch(url, dest):
    if os.path.exists(dest):
        return True
    os.makedirs(os.path.dirname(dest), exist_ok=True)
    try:
        req = urllib.request.Request(url, headers={'User-Agent': 'Mozilla/5.0'})
        data = urllib.request.urlopen(req, timeout=30).read()
        open(dest, 'wb').write(data)
        return True
    except Exception:
        return False


def rgb565(r, g, b):
    return (r >> 3) << 11 | (g >> 2) << 5 | (b >> 3)


def load_animdata(folder):
    path = os.path.join(folder, 'AnimData.xml')
    anims = {}
    tree = ET.parse(path)
    for a in tree.getroot().find('Anims'):
        name = a.find('Name').text
        if a.find('FrameWidth') is None:
            # alias (CopyOf): apunta a otra animacion
            copy = a.find('CopyOf')
            if copy is not None:
                anims[name] = ('copy', copy.text)
            continue
        anims[name] = (int(a.find('FrameWidth').text), int(a.find('FrameHeight').text),
                       [int(d.text) for d in a.find('Durations')], name)
    # resuelve alias (el PNG es el de la animacion original)
    for k, v in list(anims.items()):
        if isinstance(v, tuple) and v[0] == 'copy':
            anims[k] = anims.get(v[1])
    return anims


# Rayquaza : ses pas sont enroules sur eux-memes. On prend la pose deployee de
# son attaque de profil et on fait nager tout le corps : la colonne est pliee par
# une vague qui part de la tete et grandit jusqu'au bout de la queue.
STRETCHED = {384: dict(action='Attack', frame=6, steps=12, spine=[
    (8, 8), (14, 18), (18, 26), (19, 34), (23, 42), (31, 49), (44, 48),
    (54, 53), (64, 56), (75, 54), (90, 49), (104, 48), (116, 52)])}


def epx(im):
    """Agrandit x2 en gardant des contours nets (Scale2x)."""
    w, h = im.size
    px = im.load()
    out = Image.new('RGBA', (w * 2, h * 2))
    q = out.load()
    at = lambda x, y: px[min(max(x, 0), w - 1), min(max(y, 0), h - 1)]
    for y in range(h):
        for x in range(w):
            p, u, r, d, l = px[x, y], at(x, y - 1), at(x + 1, y), at(x, y + 1), at(x - 1, y)
            q[2*x, 2*y] = u if l == u and l != d and u != r else p
            q[2*x+1, 2*y] = r if u == r and u != l and r != d else p
            q[2*x, 2*y+1] = l if d == l and d != r and l != u else p
            q[2*x+1, 2*y+1] = d if r == d and r != u and d != l else p
    return out


def swim(pose, spine, steps):
    """Images de nage : chaque pixel suit le point de la colonne le plus proche."""
    # Colonne lissee, un point tous les 1,5 px, de la queue vers la tete.
    fine = []
    for i in range(len(spine) - 1):
        p = [spine[max(0, i - 1)], spine[i], spine[i + 1], spine[min(len(spine) - 1, i + 2)]]
        for k in range(12):
            u = k / 12
            fine.append(tuple(.5 * (2*p[1][c] + (p[2][c]-p[0][c])*u + (2*p[0][c]-5*p[1][c]+4*p[2][c]-p[3][c])*u*u
                                    + (3*p[1][c]-p[0][c]-3*p[2][c]+p[3][c])*u**3) for c in (0, 1)))
    fine.append(spine[-1])
    rest, left = [fine[0]], 1.5
    for a, b in zip(fine, fine[1:]):
        gap = math.dist(a, b)
        while gap >= left:
            a = (a[0] + (b[0]-a[0]) * left / gap, a[1] + (b[1]-a[1]) * left / gap)
            rest.append(a)
            gap, left = math.dist(a, b), 1.5
        left -= gap
    n = len(rest)
    turn = [math.atan2(rest[min(n-1, i+1)][1] - rest[max(0, i-1)][1], rest[min(n-1, i+1)][0] - rest[max(0, i-1)][0]) for i in range(n)]
    big = epx(epx(pose))
    src = big.load()
    pad = 14
    chest = int(n * .72)                         # la poitrine sert d'appui
    frames = []
    for step in range(steps):
        phase = 2 * math.pi * step / steps
        bend = [turn[i] + (.10 + .42 * (1 - i / n) ** .8) * math.sin(2 * math.pi * i * 1.5 / 82 + phase) for i in range(n)]
        pts = [None] * n
        pts[chest] = (rest[chest][0], rest[chest][1] + 1.6 * math.sin(phase + 1))
        for i in range(chest, n - 1):
            pts[i+1] = (pts[i][0] + 1.5 * math.cos(bend[i]), pts[i][1] + 1.5 * math.sin(bend[i]))
        for i in range(chest, 0, -1):
            pts[i-1] = (pts[i][0] - 1.5 * math.cos(bend[i]), pts[i][1] - 1.5 * math.sin(bend[i]))
        out = Image.new('RGBA', (pose.width + 2 * pad, pose.height + 2 * pad))
        dst = out.load()
        for y in range(out.height):
            for x in range(out.width):
                X, Y = x - pad + .5, y - pad + .5
                i = min(range(0, n, 3), key=lambda k: (pts[k][0]-X)**2 + (pts[k][1]-Y)**2)
                i = min(range(max(0, i-3), min(n, i+4)), key=lambda k: (pts[k][0]-X)**2 + (pts[k][1]-Y)**2)
                dx, dy = X - pts[i][0], Y - pts[i][1]
                if dx*dx + dy*dy > 28*28:
                    continue
                c, s = math.cos(turn[i] - bend[i]), math.sin(turn[i] - bend[i])
                sx, sy = int((rest[i][0] + dx*c - dy*s) * 4), int((rest[i][1] + dx*s + dy*c) * 4)
                if 0 <= sx < big.width and 0 <= sy < big.height and src[sx, sy][3] >= ALPHA_T:
                    dst[x, y] = src[sx, sy]
        frames.append(out)
    boxes = [f.getbbox() for f in frames]
    box = (min(b[0] for b in boxes), min(b[1] for b in boxes), max(b[2] for b in boxes), max(b[3] for b in boxes))
    return [f.crop(box) for f in frames]


def stretched_frames(dexnum, sheet, fw, fh):
    s = STRETCHED[dexnum]
    pose = sheet.crop((s['frame'] * fw, 2 * fh, (s['frame'] + 1) * fw, 3 * fh))
    x0, y0, x1, y1 = pose.getbbox()
    return swim(pose.crop((x0 - 2, y0 - 4, x1 + 2, y1 + 4)), s['spine'], s['steps'])


def pack(dexnum, shiny=False):
    sub = '/0000/0001' if shiny else ''
    folder = os.path.join(CACHE, f'{dexnum:04d}{"s" if shiny else ""}')
    base = f'{BASE}/{dexnum:04d}{sub}'
    if not fetch(f'{base}/AnimData.xml', os.path.join(folder, 'AnimData.xml')):
        raise RuntimeError('sin AnimData.xml')
    anims = load_animdata(folder)

    colmap, pal = {}, []
    packed = []
    for aid, name, row in ACTIONS:
        if name not in anims or anims[name] is None:
            continue
        fw, fh, durs, srcname = anims[name]
        stretched = STRETCHED.get(dexnum) if name == 'Walk' else None
        if stretched:
            fw, fh, _, srcname = anims[stretched['action']]
        png = os.path.join(folder, f'{srcname}-Anim.png')
        if not fetch(f'{base}/{srcname}-Anim.png', png):
            continue
        im = Image.open(png).convert('RGBA')
        rows = im.size[1] // fh
        r = row if rows > row else 0
        nf = min(len(durs), im.size[0] // fw, 24)
        data = bytearray()
        if stretched:
            swimming = stretched_frames(dexnum, im, fw, fh)   # profil droit ; le gauche est son miroir
            nf, durs = len(swimming), [5] * len(swimming)
            fw, fh = swimming[0].size
            if row == 6:
                swimming = [f.transpose(Image.Transpose.FLIP_LEFT_RIGHT) for f in swimming]
        for i in range(nf):
            fr = swimming[i] if stretched else im.crop((i * fw, r * fh, (i + 1) * fw, (r + 1) * fh))
            for px in fr.getdata():
                if px[3] < ALPHA_T:
                    data.append(0xFF)
                    continue
                k = px[:3]
                if k not in colmap:
                    if len(pal) >= 255:
                        # cercano (raro en PMD, paletas cortas)
                        k2 = min(colmap, key=lambda c: sum((a-b)**2 for a, b in zip(c, k)))
                        colmap[k] = colmap[k2]
                    else:
                        colmap[k] = len(pal)
                        pal.append(k)
                data.append(colmap[k])
        ms = [max(MIN_MS, round(d * 1000 / 60 * SLOW)) for d in durs[:nf]]
        packed.append((aid, fw, fh, nf, ms, bytes(data)))

    if not any(p[0] == 0 for p in packed):
        raise RuntimeError('sin Idle')

    os.makedirs(OUT, exist_ok=True)
    path = os.path.join(OUT, f'p{"s" if shiny else ""}{dexnum:03d}.bin')
    with open(path, 'wb') as f:
        f.write(b'TPK2')
        f.write(struct.pack('<BH', len(packed), len(pal)))
        for r, g, b in pal:
            f.write(struct.pack('<H', rgb565(r, g, b)))
        for aid, fw, fh, nf, ms, data in packed:
            f.write(struct.pack('<4B', aid, fw, fh, nf))
            f.write(struct.pack(f'<{nf}H', *ms))
            f.write(data)
    kb = os.path.getsize(path) / 1024
    print(f"  -> p{'s' if shiny else ''}{dexnum:03d}.bin: {len(packed)} acciones, "
          f"{len(pal)} colores, {kb:.0f} KB")


if __name__ == '__main__':
    args = sys.argv[1:]
    solo_normal = 'normal' in args
    nums = [int(a) for a in args if a.isdigit()] or list(range(1, 387))
    fallos = []
    for n in nums:
        for sh in ([False] if solo_normal else [False, True]):
            try:
                print(f"#{n:03d}{' shiny' if sh else ''}")
                pack(n, sh)
            except Exception as e:
                print(f"  FALLO: {e}")
                fallos.append((n, sh))
    print(f"FALLOS: {fallos}" if fallos else "TODOS EMPAQUETADOS")
