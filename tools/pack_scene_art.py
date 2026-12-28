#!/usr/bin/env python3
"""Exporte sur la microSD les images qui remplissaient le firmware.

Les *.h restent la source mais ne sont plus compiles. Format scene_*.art :
  char[4] "PTC1", u16 couleurs, u32 octets, u16 palette[couleurs], donnees
La foret reste dans le firmware (radar_forest.h) : le demarrage l'affiche avant
que la microSD soit prete, et elle remplace un decor manquant.
"""
import re
import struct
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "tools/sdcard/backgrounds"


def arrays(header):
    text = re.sub(r"//.*", "", (ROOT / header).read_text(encoding="utf-8"))
    found = {}
    for kind, name, body in re.findall(r"const\s+(uint8_t|uint16_t)\s+(\w+)\s*\[[^=]*?\]\s*PROGMEM\s*=\s*\{(.*?)\}\s*;", text, re.S):
        values = [int(v, 0) for v in re.findall(r"0x[\da-fA-F]+|\d+", body)]
        found[name] = values, (bytes(values) if kind == "uint8_t" else struct.pack(f"<{len(values)}H", *values))
    return found


def scenes():
    """Tous les fichiers {nom: (palette, donnees)}."""
    result = {}
    radar = arrays("radar_biomes.h")
    for i, name in enumerate(("PRAIRIE", "PLAGE", "FORET", "VOLCAN", "MONTAGNE", "NEIGE", "CIEL")):
        if name != "FORET":
            result[f"scene_biome_{i}"] = radar[f"RADAR_{name}_PALETTE"][0], radar[f"RADAR_{name}_RUNS"][1]
    home = arrays("home_habitat_sprites.h")
    for i, name in enumerate(("MEADOW", "WATER", "FOREST", "VOLCANO", "MOUNTAIN", "SNOW")):
        result[f"scene_habitat_{i}"] = home[f"HOME_{name}_PALETTE"][0], home[f"HOME_{name}_PIXELS"][1]
    box = arrays("box_backgrounds.h")
    for i in range(16):
        result[f"scene_box_{i}"] = box[f"BOX_BG_{i}_PAL"][0], box[f"BOX_BG_{i}_RLE"][1]
    thumbs = arrays("biome_thumbnails.h")
    names = ("PRAIRIE", "PLAGE", "FORET", "VOLCAN", "MONTAGNE", "NEIGE", "CIEL")
    result["scene_thumbs_0"] = (sum((thumbs[f"BIOME_{n}_PALETTE"][0] for n in names), []),
                                b"".join(thumbs[f"BIOME_{n}_PIXELS"][1] for n in names))
    gym = arrays("home_gym_sprite.h")
    result["scene_gym_0"] = gym["HOME_GYM_PALETTE"][0], gym["HOME_GYM_PIXELS"][1]
    bases = arrays("battle_bases.h")
    for i in range(7):
        for side, code in (("foe", "E"), ("own", "P")):
            result[f"scene_{side}_{i}"] = bases[f"BATTLE_BASE_{code}_{i}_PAL"][0], bases[f"BATTLE_BASE_{code}_{i}_RLE"][1]
    result.update(maps())
    result.update(homes())
    return result


def homes():
    """Decors de l'accueil, deja compresses par generate_home_scenes.py."""
    blob, at, found = (ROOT / "assets/home_scenes.bin").read_bytes(), 0, {}
    while at < len(blob):
        size, = struct.unpack_from("<I", blob, at)
        colors, count = struct.unpack_from("<HI", blob, at + 8)
        start = at + 14
        found[f"scene_home_{len(found)}"] = (list(struct.unpack_from(f"<{colors}H", blob, start)),
                                             blob[start + colors * 2:start + colors * 2 + count])
        at += 4 + size
    return found


def maps():
    """Carte de region, recherche et combats de nuit : pixels compresses (mini_inflate.h)."""
    text = (ROOT / "biome_maps.h").read_text(encoding="utf-8")
    part = [tuple(map(int, p)) for p in re.findall(r"\{(\d+),(\d+)\}", text.split("BIOME_MAP_PART", 1)[1].split(";", 1)[0])]
    found = arrays("biome_maps.h")
    colors, data = found["BIOME_MAP_PALETTES"][0], found["BIOME_MAP_DATA"][1]
    return {f"scene_map_{i}": (colors[i * 64:i * 64 + 64], data[at:at + size]) for i, (at, size) in enumerate(part)}


def region_header():
    """L'ile de jour reste dans le firmware : la page marche meme sans microSD a jour."""
    colors, data = maps()["scene_map_14"]
    rows = lambda v: ",\n  ".join(",".join(map(str, v[i:i + 40])) for i in range(0, len(v), 40))
    return ("#pragma once\n#include <Arduino.h>\n// Genere par tools/pack_scene_art.py depuis biome_maps.h.\n"
            f"static const uint16_t REGION_PALETTE[64] PROGMEM = {{\n  {rows(colors)}\n}};\n"
            f"static const uint8_t REGION_DATA[{len(data)}] PROGMEM = {{\n  {rows(data)}\n}};\n")


def encode(palette, data):
    return b"PTC1" + struct.pack(f"<HI{len(palette)}H", len(palette), len(data), *palette) + data


def forest_header():
    source = (ROOT / "radar_biomes.h").read_text(encoding="utf-8")
    parts = [re.search(rf"static const uint16_t {n}\[.*?\n\}};\n", source, re.S).group(0)
             for n in ("RADAR_FORET_PALETTE", "RADAR_FORET_RUNS")]
    return ("#pragma once\n#include <Arduino.h>\n// Genere par tools/pack_scene_art.py depuis radar_biomes.h.\n"
            "#define RADAR_BIOME_W 233\n#define RADAR_BIOME_H 233\n#define RADAR_BIOME_COLORS 64\n\n" + "\n".join(parts))


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    total = 0
    for name, (palette, data) in scenes().items():
        blob = encode(palette, data)
        (OUT / f"{name}.art").write_bytes(blob)
        total += len(blob)
    (ROOT / "radar_forest.h").write_text(forest_header(), encoding="utf-8")
    (ROOT / "region_map.h").write_text(region_header(), encoding="utf-8")
    print(f"Decors microSD : {len(scenes())} fichiers, {total / 1024:.0f} Ko sortis du firmware")


if __name__ == "__main__":
    main()
