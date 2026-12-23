#!/usr/bin/env python3
"""Icones d'objets 16x16 en couleur des pages (card_items.h). Dessins originaux.

Chaque dessin pose des aplats, le contour noir est ajoute automatiquement.
Lettres : voir itemColor() dans card_pages.h ; 1/2/3 = teinte de la page.
"""
import math
from pathlib import Path

class G:
    def __init__(s): s.g = [['.'] * 16 for _ in range(16)]
    def p(s, c, *pts):
        for x, y in pts:
            if 0 <= x < 16 and 0 <= y < 16: s.g[y][x] = c
        return s
    def r(s, c, x, y, w, h): return s.p(c, *[(x + i, y + j) for i in range(w) for j in range(h)])
    def e(s, c, cx, cy, rx, ry=None):
        ry = rx if ry is None else ry
        return s.p(c, *[(x, y) for x in range(16) for y in range(16) if ((x - cx) / rx) ** 2 + ((y - cy) / ry) ** 2 <= 1])
    def poly(s, c, *v):
        def inside(x, y):
            k = False
            for (a, b), (d, e) in zip(v, v[1:] + v[:1]):
                if (b > y) != (e > y) and x < (d - a) * (y - b) / (e - b) + a: k = not k
            return k
        return s.p(c, *[(x, y) for x in range(16) for y in range(16) if inside(x + .01, y + .01)])
    def l(s, c, x0, y0, x1, y1, w=1):
        n = max(abs(x1 - x0), abs(y1 - y0)) or 1
        for i in range(n + 1): s.r(c, round(x0 + (x1 - x0) * i / n), round(y0 + (y1 - y0) * i / n), w, w)
        return s
    def rows(s, x, y, *t):
        for j, row in enumerate(t):
            for i, c in enumerate(row):
                if c != ' ': s.p(c, (x + i, y + j))
        return s
    def out(s):
        o = [row[:] for row in s.g]
        for y in range(16):
            for x in range(16):
                if s.g[y][x] == '.' and any(0 <= x + a < 16 and 0 <= y + b < 16 and s.g[y + b][x + a] not in '.' for a, b in ((1, 0), (-1, 0), (0, 1), (0, -1))): o[y][x] = 'K'
        return [''.join(r) for r in o]

star = lambda R, k, cx=7.5, cy=8: [(cx + (R if i % 2 == 0 else k) * math.sin(i * math.pi / 5), cy - (R if i % 2 == 0 else k) * math.cos(i * math.pi / 5)) for i in range(10)]
I = {}
I['STAR'] = G().poly('Y', *star(7.6, 3.6)).poly('y', *star(4.6, 2.2, 6.8, 7.4)).p('O', (12, 13), (11, 12), (3, 13), (4, 12), (13, 7), (12, 8))
I['HEART'] = G().rows(1, 2, '  MMM    MMM  ', ' MmmMM  MMMMM ', 'MmWmMMMMMMMMMM', 'MmmMMMMMMMMMMX', 'MmMMMMMMMMMMMX', 'MMMMMMMMMMMMXX', ' MMMMMMMMMMXX ', '  MMMMMMMMXX  ', '   MMMMMMXX   ', '    MMMMXX    ', '     MMXX     ', '      XX      ')
I['POTION'] = G().r('w', 5, 1, 4, 2).r('W', 5, 1, 2, 1).r('R', 9, 1, 3, 2).r('w', 6, 3, 3, 2).poly('P', (4, 6), (11, 6), (12, 9), (12, 15), (3, 15), (3, 9)).r('W', 4, 9, 8, 4).r('p', 4, 7, 2, 2).r('R', 7, 9, 2, 4).r('R', 6, 10, 4, 2)
I['FLAME'] = G().rows(2, 1, '      R    ', '     RR    ', '    RRR  R ', '   RROR RR ', '  RROORRRR ', '  ROOOORRR ', ' RROOYOOORR', ' ROOYYOOOOR', ' ROOYYYYOOR', ' ROYYyyYYOR', ' RROYyyYOOR', '  ROYyyYOR ', '   ROOOOR  ')
I['CLOCK'] = G().e('B', 7.5, 8, 6.4).e('W', 7.5, 8, 4.6).p('K', (7, 5), (7, 6), (7, 7), (7, 8), (8, 8), (9, 9), (10, 9)).p('R', (7, 4), (7, 12), (3, 8), (11, 8)).p('b', (3, 4), (4, 3), (5, 2), (2, 6)).r('Y', 6, 0, 3, 1)
I['SWORD'] = G().poly('w', (12, 1), (15, 1), (15, 4), (7, 12), (4, 9)).l('W', 5, 9, 13, 1).l('W', 6, 9, 13, 2).l('Y', 2, 8, 7, 13, 2).l('N', 1, 14, 4, 11, 1).l('N', 2, 14, 4, 12).p('R', (1, 13), (1, 14), (2, 14))
I['GLOVE'] = G().rows(1, 1, '    RRRRRR   ', '   RrrrRRRR  ', '  RrrRRRRRRR ', '  RrRRRRRRRR ', ' RRRRRRRRRRRR', 'RrRRKRRRRRRRR', 'RRRRRKRRRRRRR', 'RRRRRKRRRRRRR', ' RRRRKRRRRRR ', '  RRRRRRRRR  ', '  WWWWWWWWW  ', '  wwwwwwwww  ', '  WWWWWWWWW  ')
I['SHIELD'] = G().rows(1, 1, 'BBBBBBBBBBBBBB', 'BbbbbbbWWWWWWB', 'BbbbbbbWWWWWWB', 'BbbbbbbWWWWWWB', 'BbbbbbbWWWWWwB', 'BbbbbbbWWWWWwB', 'BWWWWWWBBBBBBB', 'BWWWWWWBBBBBBB', ' BWWWWWBBBBBB ', ' BWWWWWBBBBBB ', '  BWWWWBBBBB  ', '   BWWWBBBB   ', '    BWWBBB    ', '      BB      ')
I['BOLT'] = G().poly('Y', (8, 1), (14, 1), (10, 6), (14, 6), (4, 15), (7, 9), (3, 9)).l('y', 8, 2, 5, 7).l('y', 9, 2, 6, 7).p('O', (12, 7), (11, 8), (10, 9), (9, 10), (8, 11), (7, 12))
I['BUBBLES'] = G().r('Y', 2, 8, 12, 6).r('y', 2, 8, 12, 2).p('O', (4, 11), (7, 12), (10, 11), (12, 12), (6, 10)).r('O', 2, 13, 12, 1).e('b', 5, 5, 2.6).e('b', 10, 4, 3.3).p('W', (4, 4), (9, 2), (8, 3), (9, 3)).p('b', (13, 7), (2, 2))
I['TOYBALL'] = G().e('W', 7.5, 7.5, 6.5).poly('R', (7.5, 7.5), (3, 0), (11, 0)).poly('Y', (7.5, 7.5), (14.5, 2), (14.5, 9)).poly('B', (7.5, 7.5), (12, 15), (5, 15)).poly('G', (7.5, 7.5), (0, 12), (0, 5)).p('W', (7, 7), (8, 7), (7, 8), (8, 8), (5, 2)).e('.', -9, -9, 1)
for y in range(16):
    for x in range(16):
        if (x - 7.5) ** 2 + (y - 7.5) ** 2 > 6.6 ** 2: I['TOYBALL'].g[y][x] = '.'
I['APPLE'] = G().e('R', 5.4, 9, 4.4, 5.2).e('R', 9.6, 9, 4.4, 5.2).e('r', 4, 7, 1.6, 2).p('W', (4, 6)).l('N', 7, 4, 8, 1).rows(9, 1, ' GG', 'GgG', 'GG ')
I['BACKPACK'] = G().r('N', 6, 1, 4, 1).p('N', (5, 2), (10, 2)).rows(2, 3, '   OOOOOO   ', '  OooOOOOO  ', ' OooOOOOOOO ', ' OoOOOOOOOO ', ' ONNNNNNNNO ', 'NOOOOYYOOOON', 'NOOOOYYOOOON', 'NONNNNNNNNON', 'NONooooooNON', 'NONooooooNON', ' ONNNNNNNNO ')
I['GEAR'] = G().e('s', 7.5, 7.5, 5.2).r('s', 6, 0, 4, 16).r('s', 0, 6, 16, 4).l('s', 2, 2, 12, 12, 2).l('s', 12, 2, 2, 12, 2).e('w', 7.5, 7.5, 4).e('B', 7.5, 7.5, 2.5).p('W', (6, 1), (7, 1), (4, 5), (5, 4), (1, 6)).p('b', (6, 6), (7, 6))
for x, y in ((0, 0),): pass
I['CRATE'] = G().r('b', 1, 2, 14, 4).r('B', 1, 6, 14, 8).r('W', 1, 2, 14, 1).r('w', 6, 5, 4, 5).r('Y', 7, 6, 2, 3).p('b', (2, 8), (2, 9), (2, 10), (3, 8)).r('K', 1, 6, 5, 1).r('K', 10, 6, 5, 1)
I['NOTE'] = G().r('P', 5, 1, 9, 3).r('p', 5, 1, 9, 1).r('P', 5, 1, 2, 11).r('P', 12, 1, 2, 9).e('P', 4, 12, 2.6, 2.2).e('P', 11, 10, 2.6, 2.2).p('p', (3, 11), (4, 11), (10, 9), (11, 9), (5, 5), (5, 6)).p('Y', (1, 3), (0, 4), (1, 4), (2, 4), (1, 5))
I['PAINTING'] = G().r('Y', 1, 1, 14, 14).r('y', 1, 1, 14, 1).r('y', 1, 1, 1, 14).r('O', 14, 2, 1, 13).r('O', 2, 14, 13, 1).r('K', 3, 3, 10, 10).r('b', 4, 4, 8, 8).e('y', 10, 5.5, 1.3).poly('G', (4, 12), (4, 9), (7, 6), (9, 9), (12, 8), (12, 12)).p('W', (5, 5), (6, 5)).p('g', (6, 8), (7, 8), (5, 9))
I['GLOBE'] = G().e('B', 7.5, 7, 6.2).rows(3, 2, '  gGG  ', ' gGGGG ', 'gGGG   ', ' GG  G ', '  G GGG', '   GGGG', '   GGG ', '    G  ').p('b', (3, 4), (4, 3), (2, 6)).r('N', 5, 14, 6, 1)
I['LEAF'] = G().poly('G', (15, 1), (14, 9), (9, 13), (4, 13), (3, 8), (7, 3)).poly('g', (13, 2), (7, 4), (4, 8), (5, 11)).l('D', 1, 14, 11, 4)
I['TRASH'] = G().r('s', 5, 1, 6, 1).r('w', 2, 2, 12, 2).r('W', 2, 2, 12, 1).poly('s', (3, 5), (13, 5), (12, 15), (4, 15)).r('w', 5, 6, 1, 8).r('w', 8, 6, 1, 8).r('w', 11, 6, 1, 7).r('R', 7, 2, 2, 1)
I['HELPBOOK'] = G().r('B', 2, 1, 12, 13).r('b', 2, 1, 2, 13).r('W', 3, 12, 11, 2).r('w', 3, 13, 11, 1).rows(6, 3, ' YYY ', 'YY YY', '   YY', '  YY ', '  Y  ', '     ', '  Y  ')
I['WARN'] = G().poly('Y', (7.5, 0.5), (15, 14.5), (0.5, 14.5)).poly('y', (7.5, 2), (9, 6), (4, 13), (2, 13)).r('K', 7, 5, 2, 5).r('K', 7, 11, 2, 2).r('O', 2, 14, 13, 1)
I['SCREEN'] = G().r('s', 1, 1, 14, 10).r('K', 2, 2, 12, 8).r('b', 3, 3, 10, 6).p('W', (4, 4), (5, 4), (4, 5)).p('B', (12, 6), (11, 7), (12, 7), (10, 8), (11, 8), (12, 8)).r('s', 6, 12, 4, 1).r('w', 4, 13, 8, 1).p('G', (13, 10)).r('w', 1, 1, 14, 1)
I['NET'] = G().l('N', 1, 14, 7, 8, 1).l('N', 2, 14, 7, 9).e('R', 10, 5, 4.6).e('W', 10, 5, 3.3).p('b', (9, 3), (11, 3), (8, 4), (10, 4), (12, 4), (9, 5), (11, 5), (8, 6), (10, 6), (12, 6), (9, 7), (11, 7))
I['SIMON'] = G().e('s', 7.5, 7.5, 7)
for x in range(16):
    for y in range(16):
        q = (x - 7.5) ** 2 + (y - 7.5) ** 2
        if 5 < q <= 36 and x not in (7, 8) and y not in (7, 8): I['SIMON'].g[y][x] = ('R' if y < 8 else 'Y') if x < 8 else ('G' if y < 8 else 'B')
        elif q <= 49: I['SIMON'].g[y][x] = 'K' if q > 5 else 'w'
I['SIMON'].p('r', (4, 3), (3, 4)).p('g', (10, 3), (11, 3)).p('y', (4, 10)).p('b', (10, 10))
I['TYPES'] = G().e('R', 7.5, 4, 3.2).e('B', 4, 10.5, 3.2).e('G', 11.2, 10.5, 3.2).p('Y', (7, 3), (8, 4), (7, 5), (8, 5), (7, 4)).p('W', (4, 9), (3, 10), (4, 10), (3, 11), (4, 11)).p('g', (12, 9), (11, 10), (12, 10), (10, 11), (11, 11))
I['SHOE'] = G().rows(1, 3, '  RRR        ', ' RrrRR       ', ' RrRRRW      ', 'RRrRRRRW     ', 'RRRRRRRRWR   ', 'RRRWRRRRRRRR ', 'RRWWWRRRRRRRR', 'RRRWWWWRRRRRR', 'WWWWWWWWWWWWW', 'wwwwwwwwwwwww').p('Y', (13, 3), (14, 3), (12, 5), (13, 5))
I['GRASS'] = G().poly('G', (1, 14), (0, 4), (5, 14)).poly('G', (3, 14), (5, 1), (8, 14)).poly('G', (6, 14), (11, 0), (11, 14)).poly('G', (9, 14), (15, 4), (14, 14)).r('G', 1, 12, 13, 3).l('g', 5, 4, 5, 11).l('g', 9, 6, 8, 11).l('g', 2, 8, 2, 11).l('g', 13, 8, 12, 11).r('D', 1, 14, 13, 1)
I['GIFT'] = G().r('R', 1, 5, 14, 3).r('r', 1, 5, 14, 1).r('R', 2, 8, 12, 6).r('r', 2, 8, 1, 6).r('Y', 7, 5, 2, 9).p('Y', (6, 4), (7, 4), (8, 4), (9, 4), (5, 3), (4, 3), (4, 2), (5, 1), (6, 2), (10, 3), (11, 3), (11, 2), (10, 1), (9, 2)).p('y', (7, 5), (7, 8))
# Croissant : bord eclaire a gauche, creux ombre, deux etoiles.
def moon(extra):
    g = G()
    for y in range(16):
        for x in range(16):
            if math.hypot(x - 7, y - 8) <= 6.6 and math.hypot(x - 10.6, y - 5.6) > 5.6:
                lit, dark = math.hypot(x - 8.4, y - 8.6), math.hypot(x - 10.6, y - 5.6)
                g.p('y' if lit > 6.7 else 'O' if dark < 6.7 else 'Y', (x, y))
    return g.p('W', (2, 6), (2, 7), (3, 5)).p('o', (4, 9), (5, 9), (4, 10), (7, 12), (8, 12)) if not extra else extra(g.p('W', (2, 6), (2, 7), (3, 5)))
I['MOON'] = moon(lambda g: g.p('W', (11, 4)).p('y', (11, 2), (11, 3), (9, 4), (10, 4), (12, 4), (13, 4), (11, 5), (11, 6)).p('b', (14, 8)))
I['MOONZ'] = moon(lambda g: g.r('b', 8, 1, 6, 1).p('b', (12, 2), (11, 3), (10, 4), (9, 5)).r('b', 8, 6, 6, 1).r('b', 12, 9, 3, 1).p('b', (13, 10)).r('b', 12, 11, 3, 1))
I['GAMEPAD'] = G().rows(1, 3, '  PPP    PPP  ', ' PppPPPPPPppP ', ' PPPPPPPPPPPP ', 'PPKPPPPPPPYPPP', 'PKKKPPwwPRPGPP', 'PPKPPPPPPPBPPP', 'PPPPPPPPPPPPPP', 'PPPPXXXXXXPPPP', 'PPPX      XPPP', 'PPX        XPP', ' X          X ').p('p', (1, 7), (1, 8))
for y in range(16):
    for x in range(16):
        if I['GAMEPAD'].g[y][x] == 'X': I['GAMEPAD'].g[y][x] = 'v'
I['WATER'] = G().poly('B', (6.5, 0), (11.5, 7.5), (1.5, 7.5)).e('B', 6.5, 9.5, 5).e('b', 5.6, 9.2, 3.3).poly('b', (6, 2.5), (8, 7), (4, 7)).p('W', (4, 8), (3, 9), (3, 10), (4, 11)).p('B', (8, 12), (9, 11), (9, 10)).p('b', (13, 2), (13, 3), (12, 4), (13, 4), (14, 4), (13, 5)).p('W', (13, 3))
old = Path(__file__).resolve().parents[1] / "card_items.h"
BASE = {}
BASE['BERRY'] = '''
........GG......
.......GgG.G....
....KKK.GKGG....
...K222KKGK.....
..K22111GK111K..
.K2W21111111K1K.
.K2W11111111111K
K22111111111111K
K21111111111111K
K11111111111111K
K11111111111111K
.K111111111111K.
.K111111111113K.
..K1111111133K..
...KK111333KK...
.....KKKKKK.....
'''.split()
BASE['SNACK'] = '''
................
......KKKK......
.....KWWWWK.....
....KWWWWWWK....
....KWWWWWWK....
...KWWWWWWWWK...
...KWWRWWWWWK...
..KWWWWWWWWWWK..
..KWWWWWWWRWWK..
.KWWWWKKKKWWWWK.
.KWWWKDDDDKWWWK.
KWWWWKDDDDKWWWWK
KWWWWKDDDDKWWWWK
KwwwwKDDDDKwwwwK
.KKKKKKKKKKKKKK.
................
'''.split()
BASE['TONIC'] = '''
......KKKK......
.....KYYYYK.....
.....KKKKKK.....
......KwWK......
......KwWK......
.....KWbbWK.....
....KWbbbbWK....
...KWbbbbbbBK...
..KWbbbYYbbbBK..
..KWbbYYbbbbBK..
..KWbYYYYYbbBK..
..KWbbbYYbbBBK..
..KWbbYYbbbBBK..
..KBbbbbbbBBBK..
...KBBBBBBBBK...
....KKKKKKKK....
'''.split()
BASE['KIT'] = '''
................
.....KKKKKK.....
....KwwwwwwK....
....Kw....wK....
.KKKKKKKKKKKKKK.
KGgggggggggggggK
KGGGGGKKKKGGGGGK
KGGGGKWWWWKGGGGK
KGGGGKWRRWKGGGGK
KGGGKWWRRWWKGGGK
KGGGKRRRRRRKGGGK
KGGGKRRRRRRKGGGK
KGGGKWWRRWWKGGGK
KGGGGKWRRWKGGGGK
KGGGGKKKKKKGGGGK
.KKKKKKKKKKKKKK.
'''.split()
BASE['DISC'] = '''
....KKKKKKKK....
..KKOOOOOOooKK..
.KOOOOOOOoooooK.
.KOOOOOOooooooK.
KOOOOOOooooWWooK
KOOOOOOoooWWoooK
KOOOOOKKKKoooooK
KOOOOKWWWWKooooK
KOOOOKWWWWKooOOK
KOoooooKKKKOOOOK
KooooooooOOOOOOK
KooWWoooOOOOOOOK
.KoWooooOOOOOOK.
.KoooooOOOOOOOK.
..KKoooOOOOOKK..
....KKKKKKKK....
'''.split()
BASE['DEX'] = '''
................
.KKKKKKKKKKKKK..
KRrrrrrrrrrrrRK.
KRKKKRRYRGRRRRK.
KKbWbKRRRRRRRRK.
KKbbbKRRRRRRRRK.
KRKKKRRRRRRRRRK.
KRRRRRRRRRRRRRK.
KRKKKKKKKKKKKRK.
KRKbWbbbbbbbKRK.
KRKWbbbbbbbbKRK.
KRKbbbbbbbbBKRK.
KRKbbbbbbbBBKRK.
KRKKKKKKKKKKKRK.
KRRRRRRRRRRRRRK.
.KKKKKKKKKKKKK..
'''.split()
BASE['GYM'] = '''
................
.......KK.......
......KWWK......
.....KRRRRK.....
....KRrrrrRK....
..KKRrrrrrrRKK..
.KRRRRRRRRRRRRK.
KKKKKKKKKKKKKKKK
.KWWWWKKKKWWWWK.
.KWbbKRRRRKbbWK.
.KWbbKKWWKKbbWK.
.KWWWKWWWWKWWWK.
.KWbbWKKKKWbbWK.
.KwwwwKBBKwwwwK.
.KwwwwKBBKwwwwK.
KKKKKKKKKKKKKKKK
'''.split()
BASE['SHINYDEX'] = '''
................
.KKKKKKKKKKKKK..
KPpppppppppppPK.
KPKKKPPYPGPPPPK.
KKbWbKPPPPPPPPK.
KKbbbKPPPPPPPPK.
KPKKKPPPPPPPPPK.
KPPPPPPPPPPPPPK.
KPKKKKKKKKKKKPK.
KPKBBBBYBBBBKPK.
KPKBBBYYYBBBKPK.
KPKBBYYYYYBBKPK.
KPKBBBBYBBBBKPK.
KPKKKKKKKKKKKPK.
KPPPPPPPPPPPPPK.
.KKKKKKKKKKKKK..
'''.split()

items = {**BASE, **{k: v.out() for k, v in I.items()}}
text = ["#pragma once", "// Genere par tools/make_card_items.py : ne pas modifier a la main.",
        "enum CardItem : uint8_t { " + ", ".join("IT_" + k for k in items) + " };", "static const char *const CARD_ITEMS[][16] = {"]
for k, v in items.items():
    assert len(v) == 16 and all(len(r) == 16 for r in v), k
    text.append("  { // " + k.lower() + "\n    " + ",\n    ".join(f'"{r}"' for r in v) + " },")
old.write_text("\n".join(text) + "\n};\n", encoding="ascii")
