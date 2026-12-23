#!/usr/bin/env python3
"""Vues de combat PMD SpriteCollab : /mons/bNNN.bin et bsNNN.bin (Shiny).

Meme format TPK2 que pack_pmd.py, avec deux actions animees :
  0 = de dos, tourne vers l'adversaire (joueur)
  1 = de trois quarts face, tourne vers le joueur (adversaire)
Fichiers separes des pNNN.bin : une microSD a jour ne recoit que ceux-ci.
"""
import os
import struct
import sys
from concurrent.futures import ThreadPoolExecutor

from PIL import Image

import pack_pmd as pmd

VIEWS = ((0, 3), (1, 7))  # (action, ligne de la planche : 3 haut-droite, 7 bas-gauche)


def pack(job):
    dex, shiny = job
    folder = os.path.join(pmd.CACHE, f'{dex:04d}{"s" if shiny else ""}')
    base = f'{pmd.BASE}/{dex:04d}{"/0000/0001" if shiny else ""}'
    if not pmd.fetch(f'{base}/AnimData.xml', os.path.join(folder, 'AnimData.xml')):
        raise RuntimeError(f'#{dex} AnimData absent')
    fw, fh, durations, source = pmd.load_animdata(folder)['Idle']
    sheet = os.path.join(folder, f'{source}-Anim.png')
    if not pmd.fetch(f'{base}/{source}-Anim.png', sheet):
        raise RuntimeError(f'#{dex} Idle absent')
    image = Image.open(sheet).convert('RGBA')
    count = min(len(durations), image.width // fw, 24)
    if image.height // fh < 8:
        raise RuntimeError(f'#{dex} sans 8 directions')
    palette, actions = {}, b''
    for action, row in VIEWS:
        frames = [image.crop((i * fw, row * fh, (i + 1) * fw, (row + 1) * fh)) for i in range(count)]
        boxes = [f.getchannel('A').point(lambda v: 255 if v >= pmd.ALPHA_T else 0).getbbox() for f in frames]
        boxes = [b for b in boxes if b]
        box = (min(b[0] for b in boxes), min(b[1] for b in boxes), max(b[2] for b in boxes), max(b[3] for b in boxes))
        data = bytearray()
        for frame in frames:
            raw = frame.crop(box).tobytes()
            for r, g, b, a in zip(raw[::4], raw[1::4], raw[2::4], raw[3::4]):
                data.append(0xFF if a < pmd.ALPHA_T else palette.setdefault(pmd.rgb565(r, g, b), len(palette)))
        ms = [max(pmd.MIN_MS, round(d * 1000 / 60 * pmd.SLOW)) for d in durations[:count]]
        actions += struct.pack('<4B', action, box[2] - box[0], box[3] - box[1], count)
        actions += struct.pack(f'<{count}H', *ms) + data
    if len(palette) > 255:
        raise RuntimeError(f'#{dex} trop de couleurs')
    blob = b'TPK2' + struct.pack('<BH', len(VIEWS), len(palette)) + struct.pack(f'<{len(palette)}H', *palette) + actions
    with open(os.path.join(pmd.OUT, f'b{"s" if shiny else ""}{dex:03d}.bin'), 'wb') as fh_:
        fh_.write(blob)
    return len(blob)


if __name__ == '__main__':
    wanted = [int(a) for a in sys.argv[1:]] or range(1, 387)
    with ThreadPoolExecutor(8) as pool:
        sizes = list(pool.map(pack, [(d, s) for d in wanted for s in (False, True)]))
    print(f'Vues de combat : {len(sizes)} fichiers, {sum(sizes) / 1048576:.1f} Mo, max {max(sizes) // 1024} Ko')
