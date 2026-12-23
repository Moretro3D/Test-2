#!/usr/bin/env python3
"""Calcule la taille d'affichage des 386 Pokemon et ecrit battle_sprite_layout.h.

Taille voulue = taille et poids officiels (pokedex_sizes.csv), compresses pour
rester lisibles sur 466 px : Chenipan reste visible, Wailord tient a l'ecran.
Elle porte sur la surface reellement dessinee, pas sur le plus grand cote : une
longue queue ou de grandes ailes ne retrecissent plus le reste du Pokemon.
"""
import csv
import struct
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
EXPONENT = 0.46        # au-dessus de 1 m / 13 kg
EXPONENT_SMALL = 0.58  # en dessous : les petits se distinguent davantage
SMALLEST = 0.58        # mais restent lisibles
# Ajustements manuels en %, a remplir si un Pokemon merite une exception.
MANUAL = {
    25: 92,   # Pikachu : ses oreilles et sa queue le faisaient paraitre trop grand
    # Ailes deployees : la taille du Pokedex ignore l'envergure, le corps restait minuscule.
    144: 120, 145: 115, 146: 120, 380: 110, 381: 110,
}


def silhouette(dex):
    """Largeur, hauteur et surface visibles de la premiere image Idle."""
    data = (ROOT / f"tools/sdcard/mons/p{dex:03d}.bin").read_bytes()
    pos = 7 + 2 * struct.unpack_from("<H", data, 5)[0]
    for _ in range(data[4]):
        action, w, h, frames = data[pos:pos + 4]
        pos += 4 + frames * 2
        if action == 0:
            points = [divmod(i, w) for i, v in enumerate(data[pos:pos + w * h]) if v != 255]
            rows, cols = zip(*points)
            return max(cols) - min(cols) + 1, max(rows) - min(rows) + 1, len(points)
        pos += w * h * frames
    raise SystemExit(f"#{dex:03d} : Idle absent")


def percent(dex, height, weight):
    w, h, area = silhouette(dex)
    bulk = (height * (weight / 13) ** (1 / 3)) ** 0.5   # 1.0 = 1 m et 13 kg
    factor = max(SMALLEST, bulk ** (EXPONENT if bulk > 1 else EXPONENT_SMALL))
    longest = max(w, h)
    visual = (longest * area ** 0.5 * 1.25) ** 0.5
    # 255 = maximum d'un octet ; l'ecran borne deja ces geants plus bas.
    return min(255, round(100 * factor * longest / visual * MANUAL.get(dex, 100) / 100))


def table():
    with (ROOT / "tools/pokedex_sizes.csv").open(encoding="utf-8") as fh:
        return [percent(int(r["dex"]), float(r["taille_m"]), float(r["poids_kg"]))
                for r in csv.DictReader(fh, delimiter=";")]


def main():
    values = table()
    assert len(values) == 386 and 50 <= min(values) and max(values) <= 255
    path = ROOT / "battle_sprite_layout.h"
    text = path.read_text(encoding="utf-8")
    begin, end = "// <TAILLES>\n", "// </TAILLES>\n"
    rows = "".join("  " + ",".join(map(str, values[i:i + 20])) + ",\n" for i in range(0, 386, 20))
    head, rest = text.split(begin)
    tail = rest.split(end)[1]
    sides = [max(silhouette(dex)[:2]) for dex in range(1, 387)]
    rows2 = "".join("  " + ",".join(map(str, sides[i:i + 20])) + ",\n" for i in range(0, 386, 20))
    path.write_text(head + begin + "static const uint8_t POKEMON_SIZE_PERCENT[386] = {\n" + rows + "};\n"
                    "// Plus grand cote de la vue de face : les autres vues gardent le meme zoom.\n"
                    "static const uint8_t POKEMON_FRONT_SIDE[386] = {\n" + rows2 + "};\n" + end + tail,
                    encoding="utf-8")
    print(f"Tailles 386 : {min(values)} a {max(values)} %")


if __name__ == "__main__":
    main()
