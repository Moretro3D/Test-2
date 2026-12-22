from pathlib import Path
from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / "assets" / "design" / "badges-johto-canvas.png"
PREVIEW = ROOT / "assets" / "design" / "badges-johto-integres.png"
HEADER = ROOT / "johto_badge_sprites.h"
CELL = 32


def rgb565(r, g, b):
    return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)


source = Image.open(SOURCE).convert("RGBA")
sheet = Image.new("RGBA", (CELL * 8, CELL), (0, 0, 0, 0))
segment_w = source.width / 8.0
for i in range(8):
    left = round(i * segment_w)
    right = round((i + 1) * segment_w)
    part = source.crop((left, 0, right, source.height))
    alpha = part.getchannel("A")
    bbox = alpha.getbbox()
    if not bbox:
        raise SystemExit(f"Badge Johto {i + 1} vide")
    part = part.crop(bbox)
    scale = min(30 / part.width, 30 / part.height)
    size = (max(1, round(part.width * scale)), max(1, round(part.height * scale)))
    # La source est une creation pixel-art HD : NEAREST conserve ses marches
    # franches et evite tout flou sur l'ecran 466 px.
    part = part.resize(size, Image.Resampling.NEAREST)
    x = i * CELL + (CELL - size[0]) // 2
    y = (CELL - size[1]) // 2
    sheet.alpha_composite(part, (x, y))

sheet.save(PREVIEW)
pixels = []
for i in range(8):
    cell = sheet.crop((i * CELL, 0, (i + 1) * CELL, CELL))
    for r, g, b, a in cell.getdata():
        pixels.append(0 if a < 96 else max(1, rgb565(r, g, b)))

lines = [
    "#pragma once",
    "#include <Arduino.h>",
    "#define JOHTO_BADGE_W 32",
    "#define JOHTO_BADGE_H 32",
    "static const uint16_t JOHTO_BADGE_PIXELS[8 * JOHTO_BADGE_W * JOHTO_BADGE_H] PROGMEM = {",
]
for pos in range(0, len(pixels), 16):
    lines.append("  " + ", ".join(f"0x{v:04X}" for v in pixels[pos:pos + 16]) + ",")
lines += ["};", ""]
HEADER.write_text("\n".join(lines), encoding="utf-8")
print(PREVIEW)
print(HEADER)
