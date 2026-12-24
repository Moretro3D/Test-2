"""Verify that the installer delivers every migrated visual, intact."""
import struct
from pathlib import Path

import pack_scene_art

root = Path(__file__).resolve().parents[1]
expected = {f"backgrounds/arena_local_{i}.art" for i in range(4)}
for region in ("kanto", "johto", "hoenn"):
    for i in range(8):
        for kind in ("", "leader_", "badge32_", "badge64_"):
            expected.add(f"backgrounds/arena_{region}_{kind}{i}.art")

scenes = {f"backgrounds/{name}.art": pack_scene_art.encode(*art) for name, art in pack_scene_art.scenes().items()}
assert len(scenes) == 67
assert (root / "radar_forest.h").read_text(encoding="utf-8") == pack_scene_art.forest_header(), "radar_forest.h perime"
assert (root / "region_map.h").read_text(encoding="utf-8") == pack_scene_art.region_header(), "region_map.h perime"
with (root / "web/sprites.pak").open("rb") as pack:
    assert pack.read(4) == b"TPAK"
    count, = struct.unpack("<H", pack.read(2))
    entries = {}
    offset = 0
    for _ in range(count):
        length, = struct.unpack("<B", pack.read(1))
        name = pack.read(length).decode()
        size, = struct.unpack("<I", pack.read(4))
        assert name not in entries and name.split("/")[0] in {"mons", "backgrounds", "music"}, name
        assert ".." not in name.split("/") and "\\" not in name, name
        entries[name] = offset, size
        offset += size
    start = pack.tell()
    assert start + offset == pack.seek(0, 2), "Bundle length mismatch"
    assert expected <= entries.keys(), sorted(expected - entries.keys())
    for name in sorted(expected):
        offset, size = entries[name]
        pack.seek(start + offset)
        data = pack.read(size)
        assert data == (root / "tools/sdcard" / name).read_bytes(), name
        if name=="backgrounds/arena_local_3.art":
            assert data[:8]==b"PTT2"+struct.pack("<HH",244,241) and size==8+2*244*241, name
            assert struct.pack("<H",0xF81F)==data[8:10], name
        elif name.startswith("backgrounds/arena_local_"):
            assert data[:4] == b"PTF1" and size == 4 + 2*466*466, name
        elif any(kind in name for kind in ("leader_", "badge32_", "badge64_")):
            w, h = data[4:6]
            assert data[:4] == b"PTS1" and 0 < w <= 128 and 0 < h <= 128, name
            assert size == 6 + 2*w*h and any(data[6:]), name
            for badge_size in (32,64):
                if f"badge{badge_size}_" in name:
                    assert w == h == badge_size, name
        else:
            assert data[:4] == b"PTA1" and size == 4 + 512 + 233**2, name
    for name, blob in scenes.items():
        offset, size = entries[name]
        pack.seek(start + offset)
        assert pack.read(size) == blob, name
print(f"AUDIT MICROSD OK : {len(expected) + len(scenes)} visuels intacts, {count} ressources et aucun chemin de sauvegarde")
