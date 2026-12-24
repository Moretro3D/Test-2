#!/usr/bin/env python3
"""Cartes originales (233x233, affichees x2) : une par biome, plus la region peinte de jour et de nuit (assets/biome-region-*.png).
Tout est calcule ici, aucune image externe. Ecrit biome_maps.h."""
import math, sys
from pathlib import Path
import numpy as np
N = 233
yy, xx = np.mgrid[0:N, 0:N].astype(float)
H = lambda h: int(h, 16)
def noise(seed, scale):
    """Bruit doux 2D, -1..1, pour des contours naturels."""
    r = np.random.default_rng(seed); g = r.uniform(-1, 1, (N//scale+3, N//scale+3))
    u, v = xx/scale, yy/scale; i, j = u.astype(int), v.astype(int); a, b = u-i, v-j
    a, b = a*a*(3-2*a), b*b*(3-2*b)
    return (g[j, i]*(1-a)+g[j, i+1]*a)*(1-b)+(g[j+1, i]*(1-a)+g[j+1, i+1]*a)*b
def seg(a, b):
    ax, ay = a; dx, dy = b[0]-ax, b[1]-ay; t = np.clip(((xx-ax)*dx+(yy-ay)*dy)/(dx*dx+dy*dy), 0, 1)
    return np.hypot(xx-ax-t*dx, yy-ay-t*dy)
def curve(pts):
    """Distance a une courbe lisse passant par les points."""
    q = [pts[0]]+list(pts)+[pts[-1]]; out = []
    for k in range(1, len(q)-2):
        p0, p1, p2, p3 = map(np.array, q[k-1:k+3])
        for s in range(6):
            t = s/6; out.append(.5*((2*p1)+(-p0+p2)*t+(2*p0-5*p1+4*p2-p3)*t*t+(-p0+3*p1-3*p2+p3)*t**3))
    out.append(np.array(q[-2], float)); return np.min([seg(a, b) for a, b in zip(out, out[1:]) if tuple(a) != tuple(b)], 0)
def ell(cx, cy, rx, ry, seed=1, amp=.12): return np.hypot((xx-cx)/rx, (yy-cy)/ry)+amp*noise(seed, 11)
def shift(m, dy):
    o = np.zeros_like(m)
    if dy > 0: o[dy:] = m[:-dy]
    elif dy < 0: o[:dy] = m[-dy:]
    else: o = m.copy()
    return o
class Map:
    def __init__(s, base, seed): s.im = np.full((N, N), H(base), np.int64); s.r = np.random.default_rng(seed); s.block = np.zeros((N, N), bool)
    def px(s, x, y, c):
        if 0 <= x < N and 0 <= y < N: s.im[y, x] = H(c)
    def fill(s, m, c): s.im[m] = H(c)
    def stamp(s, rows, x, y, key):
        for j, r in enumerate(rows):
            for i, ch in enumerate(r):
                if ch in key: s.px(x+i, y+j, key[ch])
    def scatter(s, rows, key, step, mask, jitter=5):
        for j in range(0, N, step):
            for i in range(0, N, step):
                x, y = i+(j//step % 2)*step//2+int(s.r.integers(0, jitter)), j+int(s.r.integers(0, jitter))
                w, h = max(map(len, rows)), len(rows)
                if x+w < N and y+h < N and mask[y:y+h, x:x+w].all(): s.stamp(rows, x, y, key)
    def path(s, d, w, c, grass):
        d = d+.9*np.sin(xx*.9)*np.cos(yy*.8)
        s.fill(d < w+1.6, grass); s.fill(d < w, c[0]); s.fill(d < w-1.4, c[1]); s.fill(d < w-3.4, c[2]); m = d < w-4
        s.scatter(['ab'], dict(a=c[1], b=c[1]), 9, m, 7); s.scatter(['aa', '.b'], dict(a=c[3], b=c[0]), 23, m, 15); return d < w
    def pool(s, d, c, dy=3, waves=True):
        """c : herbe, rive claire, rive sombre, fond d'ombre, eau, eau claire, reflet"""
        s.fill(d < 1.12, c[0]); s.fill(d < 1.07, c[1]); s.fill(d < 1.0, c[2]); m = d < .95; s.fill(m, c[3]); u = shift(d, dy)+0; u[:dy] = 9
        s.fill(m & (u < .95), c[4]); s.fill(m & (u < .70), c[5])
        if waves: s.scatter(['..aaaaa..', 'aa.....aa'], dict(a=c[6]), 19, m & (u < .85), 9)
        return d < 1.1
    def cliff(s, top, h, c, rim, grass=None):
        """Plateau vu de dessus avec sa paroi au sud. c : 5 teintes du clair au sombre."""
        face = np.zeros((N, N), bool); depth = np.zeros((N, N), int)
        for k in range(h, 0, -1):
            m = shift(top, k) & ~top; face |= m; depth[m] = k
        sh = np.zeros((N, N), bool)
        for k in range(1, 5): sh |= shift(face | top, k)
        if grass: s.fill(sh & ~face & ~top, grass)
        col = np.zeros((N, N), int); g = s.r.integers(0, 1000, N)
        # colonnes de roche de 5 a 9 pixels, eclairees a gauche
        x = 0; tone = np.zeros(N, int)
        while x < N:
            w = int(s.r.integers(5, 10)); 
            for i in range(w):
                if x+i < N: tone[x+i] = 0 if i == 0 else 1 if i < w*.45 else 2 if i < w-1 else 4
            x += w
        band = ((yy.astype(int)+(xx.astype(int)//13)*5) % 9 == 0)
        v = tone[xx.astype(int)]+(depth > h*.62).astype(int)+(band & (tone[xx.astype(int)] < 4)).astype(int); v = np.clip(v, 0, 4)
        for q in range(5): s.fill(face & (v == q), c[q])
        s.fill(face & (depth == 1), c[4]); s.fill(face & (depth >= h), c[4])
        edge = top & ~(shift(top, -1) & shift(top, -2)); s.fill(edge, rim)
        up = shift(top, 1); up[0] = True; o = top & ~(np.roll(top, 1, 1) & np.roll(top, -1, 1) & up); o[:, 0] = o[:, -1] = False; s.fill(o & ~edge, c[3])
        s.block |= face; return face
    def rock(s, cx, cy, rx, ry, c, sh):
        for j in range(-ry-2, ry+4):
            for i in range(-rx-2, rx+4):
                if (i/(rx+2.))**2+((j-ry*.75)/(ry*.6))**2 < 1: s.px(cx+i+1, cy+j, sh)
        for j in range(-ry, ry+1):
            for i in range(-rx, rx+1):
                a = math.atan2(j/ry, i/rx); r = math.hypot(i/rx, j/ry)*(1+.06*math.cos(a*5+cx))
                if r > 1: continue
                # trois facettes : dessus, face, flanc
                f = 0 if j < -ry*.15-.35*i*ry/rx and r < .8 else 1 if i < rx*.35 else 2
                k = c[4] if r > 1-1.25/max(rx, ry)*1.0 and (j > 0 or i > 0) else c[f] if r < .93 else c[3]
                s.px(cx+i, cy+j, k)
        for i in range(rx//2): s.px(cx+i//2-1, cy-ry//4+i, c[3])
    def tree(s, x, y, g, k=('4a2f2c', '80543c', 'ab7a50'), sh=None, scale=1., snow=None):
        """Arbre a trois etages, lumiere en haut a gauche. g : 5 verts du sombre au clair."""
        if sh:
            for j in range(-3, 4):
                for i in range(-13, 14):
                    if (i/13)**2+(j/3.4)**2 < 1 and 0 <= x+i+1 < N and 0 <= y+j < N and not s.block[y+j, x+i+1]: s.px(x+i+1, y+j, sh)
        for j in range(8):
            for i in range(-3, 4): s.px(x+i, y-7+j, k[0] if abs(i) >= 3 or j < 2 else k[2] if i < -1 else k[1])
        for n, (cy, rx, ry) in enumerate(((-12, 14., 9.5), (-20, 12.4, 9.), (-28, 9.6, 8.6))):
            lay = {}
            for j in range(-12, 12):
                for i in range(-17, 18):
                    a = math.atan2(j/ry, i/rx); r = math.hypot(i/rx, j/ry); lim = 1+.075*math.cos(a*9+n*1.7)
                    if r > lim: continue
                    v = -.55*i/rx-.85*j/ry; q = (j+20)//4; u = (i+40+(q % 2)*3) % 6
                    v += .30*((1 if (j+20) % 4 == 0 and 1 <= u <= 4 else 0)-(1 if (j+20) % 4 == 3 and u in (0, 5) else 0))
                    lay[i, j] = g[0] if r > lim-.13 and v < .55 else g[4] if v > .82 else g[3] if v > .28 else g[2] if v > -.42 else g[1]
            for (i, j), c in lay.items(): s.px(x+i, y+cy+j, c)
    def pine(s, x, y, g, sh, snow=None, k=('3a2a30', '6a4a40')):
        """Sapin pointu ; snow : (neige, neige ombree)."""
        for j in range(-3, 4):
            for i in range(-11, 13):
                if (i/11.5)**2+(j/3.2)**2 < 1 and 0 <= x+i < N and 0 <= y+j < N and not s.block[y+j, x+i]: s.px(x+i+1, y+j, sh)
        for j in range(6):
            for i in range(-2, 3): s.px(x+i, y-5+j, k[0] if abs(i) == 2 else k[1])
        for n, (b, w, h) in enumerate(((-4, 13, 13), (-12, 11, 12), (-20, 8.5, 11), (-27, 6, 10))):
            for j in range(h):
                hw = w*(j+1)/h; hw += (1.3 if (j % 3 == 2) else 0)
                for i in range(-15, 16):
                    if abs(i) > hw: continue
                    low = b-(h-1-j)+(1 if abs(i) > hw*.6 else 0)
                    e = abs(i) > hw-1.2 or j == h-1
                    v = 1 if i > hw*.25 else 2 if i > -hw*.35 else 3
                    if (i+j*2+n) % 5 == 0 and v > 1: v -= 1
                    c = g[0] if e and (i > 0 or j == h-1) else g[v]
                    if snow and j < h*.62 and not (e and i > 0): c = snow[0] if i < hw*.2 else snow[1]
                    if snow and j >= h*.62 and (i*3+j+n) % 7 < 2 and not e: c = snow[1]
                    s.px(x+i, y+low, c)
    def palm(s, x, y, sh, flip=1):
        for j in range(-3, 4):
            for i in range(-10, 11):
                if (i/10)**2+(j/3)**2 < 1: s.px(x+i+3, y+j, sh)
        top = (0, 0)
        for j in range(30):
            bx = x+flip*int(round(5*math.sin(j/30*1.5))); w = 3 if j < 6 else 2
            for i in range(-w, w+1): s.px(bx+i, y-j, '5a3a2c' if abs(i) == w else 'c08c58' if i < 0 else '96643c')
            if j % 4 == 0:
                for i in range(-w+1, w): s.px(bx+i, y-j, '6e4630')
            top = (bx, y-j)
        for a0, L in ((-2.9, 17), (-.25, 17), (-2.35, 16), (-.8, 16), (2.75, 14), (.4, 14), (-1.57, 11)):
            px0, py0 = top
            for t in range(L*2):
                u = t/(L*2); X = top[0]+math.cos(a0)*L*u; Y = top[1]+math.sin(a0)*L*.75*u+9*u*u; w = 3.6*math.sin(math.pi*min(1, u*.9+.12))
                for q in range(-4, 5):
                    if abs(q) > w: continue
                    if q > 0 and t % 5 == 0 and u > .25: continue
                    s.px(int(X), int(Y+q), '1c5c3c' if q >= w-1 else '2f8a4c' if q > 0 else '58b45a' if q > -w+1 else '9cdc74')
        for i, j in ((-2, 2), (2, 3), (0, 4)):
            for a in range(3):
                for b in range(3): s.px(top[0]+i+a-1, top[1]+j+b-1, 'e0a060' if a+b == 0 else '7a4a2c')
TG = ['..a...a.', '.ab..ab.', 'aab.aab.', 'abbaabba', 'cbbccbbc', 'dcbddcbd', 'ddccddcc', 'edddeddd']
def tall(m, x0, y0, nx, ny, g, skip=()):
    for j in range(ny):
        for i in range(nx):
            if (i, j) in skip: continue
            if j and (i, j-1) not in skip: m.im[y0+j*8:y0+j*8+4, x0+i*8:x0+i*8+8] = H(g[2])
            m.stamp(TG, x0+i*8, y0+j*8, dict(a=g[4], b=g[3], c=g[3], d=g[2], e=g[1]))
def flowers(m, pts, cols):
    for i, (x, y) in enumerate(pts):
        c = cols[i % len(cols)]; m.stamp(['.a.', 'aba', '.a.', '.s.'], x, y, dict(a=c, b='ffd84c' if c != 'ffd84c' else 'e84850', s='3f8a48'))
G = ('173f38', '1f6244', '2f8450', '4ea85a', '7fcb68'); SAND = ('b08a56', 'd8b87c', 'ecd29a', 'f8e6b8'); GREY = ('d4d8e0', 'a4a8b6', '7a7e90', '5c6070', '3c4052')
WAT = ('3f8a48', 'd8b87c', 'b08a56', '2a62b0', '3f8be0', '6cb4f4', 'c4ecff')
def tufts(m, mask, lo, hi, step=15):
    m.scatter(['l...', 'ld.l', '.dd.'], dict(l=hi, d=lo), step, mask, 4)
def prairie():
    m = Map('7cc65c', 3); m.fill(noise(4, 26) > .30, '86d062'); tufts(m, np.ones((N, N), bool), '5fae4e', 'a6e07c')
    m.path(curve([(-8, 150), (50, 128), (104, 146), (150, 112), (190, 96), (242, 110)]), 10, SAND, '3f8a48'); m.path(curve([(112, 142), (122, 180), (110, 240)]), 8, SAND, '3f8a48')
    d = curve([(112, 142), (122, 180), (110, 240)]); 
    m.pool(ell(172, 172, 32, 20, 5), WAT)
    tall(m, 22, 66, 7, 4, G, {(0, 0), (6, 0), (6, 3)}); tall(m, 28, 168, 6, 4, G, {(5, 0), (0, 3)}); tall(m, 146, 128, 5, 2, G, {(4, 1)})
    # champ de fleurs en rangees
    for j in range(4):
        for i in range(8): flowers(m, [(92+i*9+(j % 2)*4, 72+j*9)], [('e84850', 'f490c0', 'ffffff', 'ffd84c')[j]])
    # barriere
    for x in range(86, 172, 10):
        for j in range(9):
            for i in range(3): m.px(x+i, 58+j, '4a2f2c' if i == 2 or j == 8 else 'e8c890' if i == 0 else 'c09060')
        for i in range(3, 10):
            if x < 162:
                for j, c in ((2, 'e8c890'), (3, 'c09060'), (4, '6a4632'), (6, 'c09060'), (7, '6a4632')): m.px(x+i, 58+j, c)
    for x, y in ((30, 46), (62, 40), (196, 48), (222, 66), (12, 60), (204, 150), (226, 164), (8, 226), (76, 228), (150, 226), (190, 222), (216, 208), (96, 34), (132, 30), (166, 36)): m.tree(x, y, G, sh='4f9a4a')
    m.rock(134, 196, 6, 5, GREY, '4f9a4a'); flowers(m, [(14, 104), (24, 110), (76, 110), (84, 170), (90, 200), (140, 214), (210, 128), (200, 84)], ('ffffff', 'ffd84c', 'f490c0')); return m
def plage():
    m = Map('ecd29a', 5); all_ = np.ones((N, N), bool); m.fill(noise(8, 20) > .25, 'f3dca8'); m.scatter(['ab'], dict(a='d8b87c', b='d8b87c'), 9, all_, 7); m.scatter(['aa', '.b'], dict(a='fff4cc', b='d8b87c'), 21, all_, 13)
    e = (yy-74)+.42*(xx-60)*-1+9*np.sin(xx*.045)+5*noise(9, 14)      # mer en haut a droite
    for lim, c in ((16, 'dcbc84'), (9, 'c8a46c'), (5, 'f4fcff'), (2, 'a8e8f4'), (-6, '7cdcec'), (-20, '50c0e8'), (-44, '3098dc'), (-76, '2478c8')): m.fill(e < lim, c)
    for o, L in ((-12, 26), (-31, 34), (-58, 30)):
        w = np.abs(e-o+2*np.sin(xx*.16)) < 1; m.fill(w & (np.sin(xx*.13+o) > -.1), 'e0f8ff')
    m.scatter(['..aaaaa..', 'aa.....aa'], dict(a='6cb8ec'), 25, e < -46, 12)
    for x, y, a, b in ((150, 52, 11, 8), (170, 60, 7, 5), (206, 100, 9, 7), (64, 26, 7, 5)):
        m.fill(np.hypot((xx-x)/(a+4), (yy-y-b*.5)/(b*.8+2)) < 1, 'e0f8ff'); m.rock(x, y, a, b, ('c8b8a8', '988878', '706458', '584c48', '3a3438'), '3098dc')
    g = ell(14, 214, 64, 34, 3, .2); m.fill(g < 1.05, 'b08a56'); m.fill(g < 1, '5fae4e'); m.fill(g < .94, '7cc65c'); tufts(m, g < .85, '5fae4e', 'a6e07c', 12)
    for x, y, f in ((26, 118, 1), (58, 138, -1), (20, 190, 1), (54, 214, 1), (196, 206, -1), (222, 190, -1)): m.palm(x, y, 'c8a46c', f)
    # coquillages, etoiles de mer, chateau de sable
    for x, y in ((112, 128), (150, 160), (92, 176), (180, 172)): m.stamp(['.aaa.', 'abaca', 'abaca', '.bbb.'], x, y, dict(a='fff0f0', b='f09090', c='f8b8b0'))
    for x, y in ((128, 152), (106, 200), (206, 160)): m.stamp(['..a..', '..a..', 'aabaa', '.aba.', '.a.a.'], x, y, dict(a='f07848', b='ffb070'))
    m.stamp(['..r......r..', '..rr.....rr.', '..k......k..', '.aaa.aa.aaa.', '.aab.ab.aab.', '.aabaabaaab.', '.aabaakkaab.', '.aabaakkaab.', 'ccccccccccccc'], 138, 178, dict(r='e84850', k='6a4632', a='fbe8b8', b='c8a46c', c='c8a46c'))
    m.rock(84, 208, 7, 5, ('e8d8c0', 'b8a48c', '8c7a68', '6a5c50', '4a403c'), 'c8a46c'); return m
def foret():
    g2 = ('123430', '1a5040', '26704a', '3f9454', '70bc60'); m = Map('5a9e4a', 9); m.fill(noise(3, 24) > .05, '64aa50'); m.fill(noise(3, 24) > .42, '78bc58'); tufts(m, np.ones((N, N), bool), '468a42', '92d06c', 12)
    m.path(curve([(116, 242), (100, 190), (134, 150), (106, 112), (124, 76), (112, 40)]), 9, ('7a6040', 'a88858', 'c0a070', 'd8bc8c'), '3a7a40')
    m.pool(ell(168, 178, 24, 15, 6), ('3a7a40', 'a88858', '7a6040', '1c4c78', '2c74a8', '4c9cc4', 'a8e0ec'))
    tall(m, 36, 138, 5, 4, g2, {(0, 0), (4, 3)}); tall(m, 146, 114, 5, 3, g2, {(4, 0), (0, 2)}); tall(m, 64, 84, 3, 2, g2)
    # tronc couche et champignons
    for j in range(9):
        for i in range(30): m.px(58+i, 196+j, '3a2620' if j in (0, 8) else '9a6a44' if j < 3 else '7a5034' if j < 6 else '5a3a2a')
    for j in range(9):
        for i in range(7):
            r = math.hypot((i-3)/3.5, (j-4)/4.6)
            if r < 1: m.px(85+i, 196+j, '3a2620' if r > .8 else 'e0b880' if r > .5 else 'b88850')
    for i in range(4, 24): m.px(58+i, 196, '58a44c'); m.px(58+i, 197, '3f8444' if i % 4 else '58a44c')
    def shroom(x, y, c): m.stamp(['..kkk..', '.kcwck.', 'kcccwck', 'kwccccK', '.kssk..', '..sS...', '..sS...'], x, y, dict(k='6a2028' if c == 'e04848' else '6a4a20', K='6a2028', c=c, w='ffffff', s='f4e4cc', S='c8b090'))
    for x, y, c in ((92, 208, 'e04848'), (80, 172, 'e0a040'), (146, 146, 'e04848'), (150, 200, 'e0a040'), (88, 126, 'e04848')): shroom(x, y, c)
    pts = [(a, b) for b, row in ((34, (14, 38, 62, 86, 138, 162, 186, 212)), (54, (4, 28, 52, 78, 150, 176, 202, 226)), (78, (12, 38, 176, 200, 224)), (106, (4, 28, 206, 230)), (136, (14, 204, 226)), (166, (6, 28, 214)), (196, (18, 40, 216, 232)), (222, (30, 60, 150, 178, 204))) for a in row]
    for x, y in sorted(pts, key=lambda p: p[1]): m.tree(x, y, g2, sh='3a7a40')
    return m
def volcan():
    m = Map('5c4650', 4); a = np.ones((N, N), bool); m.fill(noise(6, 22) > .15, '66505a'); m.fill(noise(7, 9) > .55, '523e4a'); m.scatter(['a..', '.aa', '..a'], dict(a='46323e'), 13, a, 9); m.scatter(['ab'], dict(a='7c646c', b='46323e'), 11, a, 7)
    ROC = ('a08088', '7c5e6a', '5c4452', '40303e', '281c2a')
    # cratere au nord
    top = ell(116, 34, 92, 34, 12, .16) < 1; m.fill(top, '705862'); m.scatter(['ab'], dict(a='846c74', b='54404a'), 9, top, 6); m.cliff(top, 19, ROC, '9a7c84', '40303e')
    LAV = ('40303e', '2c1e2a', '7a2418', 'c83818', 'f0701c', 'fcb030', 'fff0a0')
    m.pool(ell(116, 28, 50, 15, 13, .1), LAV, 3)
    def flow(d, w):
        d = d+1.4*noise(15, 7)
        for q, c in ((w+3, '40303e'), (w+1.6, '2c1e2a'), (w, 'a02c18'), (w-1.6, 'e0501c'), (w-3.6, 'f88c24'), (w-6, 'fcc040')): m.fill(d < q, c)
        m.scatter(['aa.', '.aa'], dict(a='fff0a0'), 13, d < w-5, 9)
    # la lave deborde de la falaise puis serpente
    d = np.where(yy > 38, curve([(150, 34), (152, 86), (128, 112), (150, 144), (196, 158), (244, 176)]), 99); flow(d, 9)
    d2 = np.where(yy > 38, curve([(74, 34), (70, 84), (40, 108), (46, 150), (10, 184), (-12, 196)]), 99); flow(d2, 7.5)
    for cx, cy, rx, ry, sd in ((112, 192, 26, 14, 21), (204, 214, 22, 12, 22)): m.pool(ell(cx, cy, rx, ry, sd), LAV, 3)
    for x, y, a_, b in ((98, 132, 10, 8), (112, 140, 6, 5), (184, 116, 12, 9), (200, 124, 7, 5), (74, 178, 9, 7), (160, 178, 9, 7), (150, 204, 6, 5), (20, 130, 8, 6), (36, 214, 11, 8), (62, 222, 7, 5), (222, 140, 9, 7), (80, 206, 5, 4), (18, 84, 8, 6), (216, 78, 10, 8)): m.rock(x, y, a_, b, ROC, '3a2a36')
    def crack(x, y, n):
        for i in range(n):
            m.px(x, y, 'f0701c' if i % 5 else 'fcb030'); m.px(x, y+1, '7a2418'); x += 1; y += int(m.r.integers(-1, 2))
    for x, y in ((90, 156), (176, 136), (188, 192), (20, 158), (108, 218), (66, 128)): crack(x, y, 15)
    return m
def montagne():
    ROC = ('d8bc94', 'b4906c', '8c6a52', '664a40', '42302e'); m = Map('c4a478', 6); a = np.ones((N, N), bool); m.fill(noise(5, 20) > .2, 'ccae82'); m.scatter(['ab'], dict(a='a88862', b='a88862'), 10, a, 8); m.scatter(['aa', '.b'], dict(a='dcc49c', b='a08058'), 19, a, 13)
    # trois terrasses
    for cy, ry, cx, rx, sd in ((20, 74, 150, 150, 31), (10, 52, 90, 128, 32), (-6, 40, 150, 104, 33)):
        top = ell(cx, cy, rx, ry, sd, .14) < 1; m.fill(top, 'ceb084'); m.fill(top & (noise(sd, 16) > .2), 'd6ba8e'); m.scatter(['ab'], dict(a='b09068', b='e0c8a0'), 10, top, 8); m.cliff(top, 21, ROC, 'ecd8b0', '9a7a58')
    # grotte et escalier
    def cave(x, y):
        for j in range(-14, 1):
            for i in range(-11, 12):
                r = math.hypot(i/11, j/14)
                if r < 1: m.px(x+i, y+j, '42302e' if r > .86 else '8c6a52' if r > .72 and i < 0 else '5c4440' if r > .72 else '1a1420' if j < -3 else '2c2028')
    f = m.im
    cave(78, 82)
    for j in range(24):
        for i in range(18): m.px(160+i, 76+j, '664a40' if i in (0, 17) else 'e8d4ac' if j % 4 == 0 else 'c4a478' if j % 4 < 3 else '8c6a52')
    GR = ('3a5c38', '4c7c40', '6c9c4c', '8cb85c', 'b4d47c')
    for cx, cy, rx, ry, sd in ((36, 142, 38, 18, 41), (196, 196, 44, 24, 42), (100, 214, 30, 14, 43)):
        d = ell(cx, cy, rx, ry, sd, .25); m.fill(d < 1, '7c9a50'); m.fill(d < .93, '8cb85c'); tufts(m, d < .85, '6c9c4c', 'b4d47c', 10)
    tall(m, 176, 184, 5, 3, GR, {(0, 0), (4, 2)}); m.pool(ell(120, 158, 30, 14, 45), ('a88862', 'dcc49c', '8c6a52', '2a62a0', '3f8bd0', '6cb4e8', 'c4ecff'))
    B = ('e0ccb0', 'b49c84', '8a7466', '665450', '40343a')
    for x, y, r, b in ((22, 118, 11, 9), (38, 126, 7, 5), (206, 140, 13, 10), (190, 150, 7, 5), (76, 186, 10, 8), (92, 194, 6, 4), (150, 206, 8, 6), (24, 186, 9, 7), (224, 160, 8, 6), (56, 216, 10, 7), (158, 128, 6, 5), (206, 28, 9, 7), (40, 26, 9, 7), (118, 20, 7, 5)): m.rock(x, y, r, b, B, '9a7a58')
    for x, y in ((20, 164), (54, 156), (222, 222), (176, 224)): m.pine(x, y, ('1c3a34', '2c5c40', '3f7c48', '64a054'), '8a7448')
    flowers(m, [(30, 146), (98, 212), (200, 208), (112, 218)], ('ffffff', 'f490c0')); return m
def neige():
    m = Map('e8f2fc', 7); a = np.ones((N, N), bool); m.fill(noise(4, 24) > .12, 'f4fafe'); m.fill(noise(5, 18) < -.42, 'd8e6f6'); m.scatter(['aaa', '.aa'], dict(a='d0e0f2'), 17, a, 11); m.scatter(['a'], dict(a='ffffff'), 9, a, 7)
    ICE = ('f8fcff', 'c8d8f0', '98b0d8', '7088b8', '485c90')
    top = (ell(60, 16, 104, 34, 51, .16) < 1) | (ell(196, 18, 78, 44, 52, .16) < 1); m.fill(top, 'f8fcff'); m.scatter(['aaa'], dict(a='dceaf8'), 13, top, 9); m.cliff(top, 19, ICE, 'ffffff', 'b8cce8')
    # cascade gelee
    for j in range(24):
        for i in range(20): m.px(98+i, 42+j, '5880c0' if i in (0, 19) else ('e8fcff', 'b0e4f8', '80c8f0', 'b0e4f8', 'd0f4ff')[(i+(j//7)) % 5])
    m.path(curve([(116, 242), (130, 204), (84, 176), (40, 156), (-10, 160)]), 9, ('a8bcdc', 'c4d4ec', 'd4e2f4', 'f4fafe'), 'ffffff')
    d = ell(132, 116, 56, 30, 53, .1); m.fill(d < 1.1, 'ffffff'); m.fill(d < 1.03, 'b0c8e8'); m.fill(d < .98, '5c98d0'); u = shift(d, 3); u[:3] = 9; m.fill((d < .98) & (u < .98), '94d0f0'); m.fill(u < .78, 'b0e2f8')
    st = ((xx+yy*1.3) % 47 < 7) | ((xx+yy*1.3) % 47 > 43); m.fill((u < .74) & st, 'd4f4ff')
    for x, y, s in ((110, 108, 1), (148, 124, -1), (134, 102, 1), (120, 128, 1)):
        for i in range(12): m.px(x+i, y+(i*s)//3, '5c98d0'); m.px(x+i, y+(i*s)//3+1, 'f4ffff')
        for i in range(6): m.px(x+5, y+i, '5c98d0')
    for i, (x, y) in enumerate(((104, 224), (112, 214), (118, 206), (110, 196), (98, 190), (86, 184), (72, 176), (58, 170), (44, 164), (28, 162))): m.stamp(['aa', 'aa', '.b'], x+(i % 2)*5, y, dict(a='a0b4d8', b='ffffff'))
    PG = ('1c3c4c', '2a5c5c', '3c7c6c', '5c9c7c'); SN = ('ffffff', 'c4d8f0')
    for x, y in sorted(((20, 104), (44, 112), (10, 130), (210, 104), (226, 128), (196, 160), (218, 172), (168, 178), (190, 196), (222, 210), (156, 218), (24, 204), (50, 214), (76, 226), (8, 224), (60, 136), (182, 228)), key=lambda p: p[1]): m.pine(x, y, PG, 'b0c8e8', SN)
    for x, y, r, b in ((80, 148, 9, 7), (176, 146, 7, 5), (146, 190, 8, 6), (62, 92, 8, 6)): m.rock(x, y, r, b, ('ffffff', 'b8c4d8', '8494b4', '64749c', '485478'), 'b0c8e8')
    # bonhomme de neige
    for cy, r in ((160, 8), (149, 6)):
        for j in range(-r, r+1):
            for i in range(-r, r+1):
                q = math.hypot(i, j)
                if q <= r: m.px(110+i, cy+j, '7890c0' if q > r-1 else 'ffffff' if i+j < r*.4 else 'd0e0f4')
    for x, y, c in ((108, 147, '283048'), (112, 147, '283048'), (110, 149, 'f08030'), (111, 149, 'f08030'), (110, 157, '283048'), (110, 161, '283048')): m.px(x, y, c)
    for i in range(-5, 6): m.px(110+i, 154, 'e04848'); m.px(110+i, 155, 'a82c3c')
    return m
def ciel():
    m = Map('58a8f0', 8); m.fill(noise(3, 40) > .1, '64b4f4'); m.fill(noise(3, 40) > .45, '74c0f8')
    def cloud(cx, cy, w, sd, c=('ffffff', 'e0f0ff', 'b4d8fa', '8cc0f2')):
        r = np.random.default_rng(sd); b = [(cx+(i/(w//9)-.5)*w*1.5, cy-r.uniform(0, 5)*(1-abs(i/(w//9)-.5)*1.6), r.uniform(.22, .32)*w*(1.15-abs(i/(w//9)-.5)*1.1)) for i in range(w//9+1)]
        f = lambda dx, dy: np.min([np.hypot(xx-x-dx, (yy-y-dy)*1.35)-q for x, y, q in b], 0)
        d = f(0, 0); m.fill(d < 0, c[3]); m.fill((d < 0) & (f(-1, -3) < 0), c[2]); m.fill((d < 0) & (f(-2, -6) < 0), c[1]); m.fill((d < 0) & (f(-3, -9) < -1), c[0])
    for a in ((40, 62, 46, 1), (196, 30, 52, 2), (120, 118, 40, 3), (20, 140, 40, 4), (214, 128, 38, 5), (120, 14, 40, 9)): cloud(*a)
    ROC = ('d8bc94', 'b4906c', '8c6a52', '664a40', '42302e')
    def island(cx, cy, rx, ry, sd, h):
        t = ell(cx, cy, rx, ry, sd, .13) < 1
        # dessous en pointe : la paroi se retrecit vers le bas
        for k in range(h, 0, -1):
            f = 1-(k/h)**1.7*.86; e = (np.hypot((xx-cx)/(rx*f), (yy-cy-k)/(ry*max(f, .25)))+.13*noise(sd, 11)) < 1; e &= ~t; q = ((xx+sd)//1 % 9)
            for c, z in ((ROC[2], q < 9), (ROC[1], q < 5), (ROC[0], q < 1), (ROC[4], q == 8)): m.fill(e & z & (yy-cy < k+ry*.9), c if k < h*.6 else {ROC[2]: ROC[3], ROC[1]: ROC[2], ROC[0]: ROC[1], ROC[4]: ROC[4]}[c])
        m.fill(shift(t, 2) & ~t, ROC[4]); m.fill(t, '7cc65c'); m.fill(t & (noise(sd+3, 15) > .2), '8ad466'); e = t & ~(shift(t, -1) & shift(t, -3)); m.fill(e, '3f8a48'); m.fill(t & ~shift(t, 1), 'b4ec8c'); tufts(m, t & (shift(t, -5)), '5fae4e', 'a6e07c', 11); return t
    # ponts
    def bridge(x0, x1, y):
        for x in range(x0, x1):
            u = (x-x0)/(x1-x0); s = int(6*math.sin(math.pi*u))
            for j in range(11): m.px(x, y+s+j, '6a4632' if (x-x0) % 5 == 4 or j in (0, 10) else 'e0b880' if j < 4 else 'c09060')
            m.px(x, y+s-4, '4a2f2c'); m.px(x, y+s-3, 'e8c890')
            if (x-x0) % 10 == 0:
                for j in range(-6, 2): m.px(x, y+s+j, '4a2f2c'); m.px(x+1, y+s+j, 'c09060')
    island(62, 88, 50, 21, 61, 46); island(180, 88, 42, 19, 62, 40); island(120, 176, 64, 24, 63, 50); island(28, 28, 26, 11, 64, 26); island(150, 34, 24, 10, 65, 24)
    bridge(106, 144, 82)
    # cascade tombant de l'ile du sud
    m.pool(ell(130, 174, 22, 9, 66, .08), WAT, 2, False)
    for j in range(46):
        for i in range(11): 
            if j < 40 or (i+j) % 3: m.px(130+i, 180+j, '3f8be0' if i in (0, 10) else ('c4ecff', '6cb4f4', 'a0d8ff', '6cb4f4')[(i+(j//5)) % 4])
    # colonnes de ruines
    def column(x, y, h):
        for i in range(-6, 8): m.px(x+i, y+1, '5fae4e')
        for j in range(h):
            for i in range(-4, 5):
                cap = j < 3 or j > h-4
                if abs(i) > (4 if cap else 3): continue
                m.px(x+i, y-h+1+j, '6c7494' if abs(i) == (4 if cap else 3) else 'ffffff' if i < -1 else 'dce4f0' if i < 1 else 'b0bcd4' if (i % 2) else '98a4c4')
    column(38, 84, 26); column(58, 78, 20); column(82, 86, 12)
    for x, y in ((166, 86), (202, 90), (84, 178), (20, 30)): m.tree(x, y, G, sh='4f9a4a')
    m.rock(178, 96, 5, 4, GREY, '4f9a4a'); m.rock(158, 180, 6, 5, GREY, '4f9a4a'); flowers(m, [(48, 94), (70, 96), (186, 88), (104, 184), (112, 166), (168, 170), (148, 34)], ('ffffff', 'f490c0', 'ffd84c'))
    cloud(18, 214, 52, 6); cloud(214, 212, 58, 7); cloud(98, 120, 24, 10); return m
def reduce64(im):
    """Fusionne les teintes les plus proches jusqu'a 64 couleurs."""
    v, n = np.unique(im, return_counts=True); v, n = v.tolist(), n.tolist()
    while len(v) > 64:
        p = np.array([[c >> 16, c >> 8 & 255, c & 255] for c in v], float); d = ((p[:, None]-p[None])**2*np.array([.6, 1., .4])).sum(-1); d *= np.minimum.outer(np.array(n, float), np.array(n, float))**.35; np.fill_diagonal(d, 1e18)
        i, j = np.unravel_index(d.argmin(), d.shape); i, j = (i, j) if n[i] < n[j] else (j, i); im = np.where(im == v[i], v[j], im); n[j] += n[i]; del v[i], n[i]
    return im
def painted(name, kind='biome'):
    """Image carree d'assets/, ramenee a 233x233 et 60 couleurs, ou None si elle n'existe pas."""
    from PIL import Image, ImageFilter
    p = Path(__file__).resolve().parents[2]/f'assets/{kind}-{name}.png'
    if not p.exists(): return None
    a = Image.open(p).convert('RGB')
    if a.width != N: a = a.resize((N, N), Image.LANCZOS).filter(ImageFilter.UnsharpMask(1, 90, 0))
    q = np.array(a.quantize(60, Image.MEDIANCUT, 6, Image.Dither.NONE).convert('RGB')).astype(np.int64)
    m = Map('000000', 1); m.im = q[..., 0] << 16 | q[..., 1] << 8 | q[..., 2]; return m
def scene(name, drawn):
    """Decor peint s'il est fourni, sinon la carte dessinee ici."""
    f = lambda: painted(name) or drawn()
    f.__name__ = name; return f
def fight(name):
    f = lambda: painted(name+'-nuit', 'combat')
    f.__name__ = 'combat-'+name; return f
def region(name, board):
    """Carte de region peinte (assets/biome-region-*.png) et panneau du titre."""
    m = painted(f'region-{name}')
    for j in range(17):
        for i in range(105):
            e = min(i, 104-i); f = min(j, 16-j)
            if e+f >= 2: m.px(64+i, 13+j, board[0] if e == 0 or f == 0 or e+f == 2 else board[3] if j == 1 else board[1] if j in (14, 15) else board[2])
    return m
def region_jour(): return region('jour', ('4a2f2c', '80543c', 'ab7a50', 'e0b880'))
def region_nuit(): return region('nuit', ('1c1420', '4c3238', '6e4a48', 'b08468'))
DAYS = (prairie, plage, foret, volcan, montagne, neige, ciel)
MAPS = [scene(f.__name__, f) for f in DAYS]+[scene(f.__name__+'-nuit', lambda: None) for f in DAYS]+[region_jour, region_nuit]+[fight(f.__name__) for f in DAYS]
if __name__ == '__main__':
    import zlib
    out = Path(sys.argv[1]) if len(sys.argv) > 1 else Path(__file__).resolve().parents[2]/'biome_maps.h'
    hid = np.hypot(xx-116.25, yy-116.25) > 118; pals, data, start, prev = [], b'', [], []
    r565 = lambda c: (c >> 19 & 31) << 11 | (c >> 10 & 63) << 5 | (c >> 3 & 31)
    for k, f in enumerate(MAPS):
        m = f()
        if m is None:      # nuit pas encore peinte : on montre le jour
            pals.append(pals[k-7]); start.append(start[k-7]); print(f.__name__, '= jour'); continue
        im = m.im; im[hid] = im[4, 116] if k in (14, 15) else im[116, 116]; im = reduce64(im)
        v, n = np.unique(im, return_counts=True); v = v.tolist(); v.sort(key=lambda c: (c >> 16)*3+(c >> 8 & 255)*6+(c & 255)); ix = {c: i for i, c in enumerate(v)}
        q = np.vectorize(ix.get)(im).astype(np.uint8).tobytes(); best = None
        for s in (0, 1, 2, 4):
            z = zlib.compressobj(9, zlib.DEFLATED, -15, 9, s); b = z.compress(q)+z.flush()
            if (b[0] >> 1 & 3) and (best is None or len(b) < len(best)): best = b
        assert zlib.decompress(best, -15) == q
        pals.append([r565(c) for c in v]+[0]*(64-len(v))); start.append((len(data), len(best))); data += best; prev.append(im); print(f.__name__, len(v), 'couleurs', len(best), 'octets')
    lines = lambda v, w, n: ',\n  '.join(','.join(w % x for x in v[k:k+n]) for k in range(0, len(v), n))
    out.write_text('#pragma once\n// Genere par tools/biome_page/make_biome_maps.py : ne pas modifier a la main.\n'
        '// 0-6 biomes de jour, 7-13 de nuit, 14 region de jour, 15 region de nuit, 16-22 combats de nuit.\n'
        f'static const uint32_t BIOME_MAP_PART[{len(MAPS)}][2] = {{ {", ".join("{%d,%d}" % s for s in start)} }};\nstatic const uint16_t BIOME_MAP_PALETTES[{len(MAPS)}][64] PROGMEM = {{\n'+',\n'.join('  { '+','.join(f'0x{x:04X}' for x in p)+' }' for p in pals)+'\n};\n'
        f'static const uint8_t BIOME_MAP_DATA[{len(data)}] PROGMEM = {{\n  {lines(data, "%d", 40)}\n}};\n'); print('total', len(data))
