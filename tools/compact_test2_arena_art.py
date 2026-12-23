"""Fit the Test-2 radio build without changing the flash partition layout."""
import re
import sys
from pathlib import Path

source_size = 233
size = 144
for region in ("kanto", "johto"):
    path = Path(sys.argv[1]) / f"{region}_canva_backgrounds.h"
    text = path.read_text(encoding="utf-8")
    start = text.index("PROGMEM = {") + len("PROGMEM = {")
    end = text.index("};", start)
    pixels = bytes(map(int, re.findall(r"\d+", text[start:end])))
    assert len(pixels) == 8 * source_size**2, path
    axis = [(2*i+1)*source_size//(2*size) for i in range(size)]
    scenes = []
    for scene in range(8):
        offset = scene * source_size**2
        data = [pixels[offset + y*source_size + x] for y in axis for x in axis]
        rows = [",".join(map(str, data[i:i+32])) for i in range(0, len(data), 32)]
        scenes.append("{\n" + ",\n".join(rows) + "\n}")
    head = text[:start].replace("[233*233]", f"[{size}*{size}]")
    path.write_text(head + "\n" + ",\n".join(scenes) + "\n" + text[end:], encoding="utf-8")
print(f"Test-2 : décors d'arène {size}x{size}, {16*(source_size**2-size**2):,} octets flash économisés.")
