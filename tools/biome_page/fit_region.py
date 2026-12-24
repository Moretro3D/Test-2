#!/usr/bin/env python3
"""Cale une image de carte carree dans l'ecran rond : fit_region.py source.png sortie.png echelle decalageY"""
import sys
import numpy as np
from PIL import Image
src, out, k, dy = sys.argv[1], sys.argv[2], float(sys.argv[3]), int(sys.argv[4])
a = Image.open(src).convert('RGB'); n = round(233*k)
s = a.resize((n, n), Image.LANCZOS if a.width < 400 else Image.BOX); s = np.array(s); p = max(0, (233-n)//2)+abs(dy)+2
# Autour de l'image : de la mer, prise dans son coin haut gauche puis raccordee en fondu.
sea = s[2:round(n*.115), 2:round(n*.5)]; sea = np.concatenate([sea, sea[::-1]]); sea = np.concatenate([sea, sea[:, ::-1]], 1)
m = n+2*p; w = np.tile(sea, (m//sea.shape[0]+1, m//sea.shape[1]+1, 1))[:m, :m].astype(float)
i = np.arange(n); e = np.minimum(i, n-1-i); e = np.clip(np.minimum.outer(e, e)/5., 0, 1)[..., None]
w[p:p+n, p:p+n] = w[p:p+n, p:p+n]*(1-e)+s*e; s = w.round().astype(np.uint8); c = m//2
s = s[c-116-dy:c+117-dy, c-116:c+117]; Image.fromarray(s).save(out)
