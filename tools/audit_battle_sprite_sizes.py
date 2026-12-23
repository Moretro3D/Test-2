#!/usr/bin/env python3
"""Verifie les tailles d'affichage des 386 Pokemon sur chaque ecran."""
import argparse
import csv
import re
from pathlib import Path

import make_sprite_sizes as sizes

parser = argparse.ArgumentParser()
parser.add_argument("--partial", action="store_true", help="conserve pour compatibilite")
parser.parse_args()
ROOT = Path(__file__).resolve().parents[1]
text = (ROOT / "battle_sprite_layout.h").read_text(encoding="utf-8")
block = re.search(r"POKEMON_SIZE_PERCENT\[386\] = \{(.*?)\};", text, re.S).group(1)
table = [int(v) for v in re.findall(r"\d+", block)]
if table != sizes.table():
    raise SystemExit("FAIL TAILLES: battle_sprite_layout.h perime, relancer tools/make_sprite_sizes.py")

# Memes references et limites que TamaPoke.ino : (reference, largeur, hauteur, minimum lisible).
SCREENS = {"accueil": (132, 230, 200, 64), "fiche": (95, 196, 128, 45), "pokedex": (132, 250, 180, 64),
           "adversaire": (84, 147, 121, 38), "joueur": (104, 182, 150, 48)}
rows = []
for dex, scale in enumerate(table, 1):
    w, h, _ = sizes.silhouette(dex)
    row = [dex, w, h, scale]
    for name, (reference, max_w, max_h, smallest) in SCREENS.items():
        zoom = min(reference * scale * 256 // 100 // max(w, h), max_w * 256 // w, max_h * 256 // h)
        dw, dh = w * zoom // 256, h * zoom // 256
        if dw > max_w or dh > max_h or max(dw, dh) < smallest:
            raise SystemExit(f"FAIL TAILLES: #{dex:03d} {name} {dw}x{dh}")
        row += [dw, dh]
    rows.append(row)

with (ROOT / "assets/battle-sprite-size-audit.csv").open("w", newline="", encoding="utf-8-sig") as fh:
    writer = csv.writer(fh, delimiter=";")
    writer.writerow(["dex", "source_largeur", "source_hauteur", "taille_pourcent"] +
                    [f"{n}_{c}" for n in SCREENS for c in ("largeur", "hauteur")])
    writer.writerows(rows)

# Ordres de grandeur attendus : (petit, grand).
area = {r[0]: r[4] * r[5] for r in rows}
for small, large in ((172, 25), (25, 26), (25, 6), (129, 130), (50, 248), (74, 95), (320, 321), (246, 248), (333, 384), (151, 150)):
    if area[small] >= area[large]:
        raise SystemExit(f"FAIL TAILLES: #{small:03d} n'est pas plus petit que #{large:03d}")
print(f"AUDIT TAILLES OK : 386 Pokemon, {min(table)} a {max(table)} %, {len(SCREENS)} ecrans")
