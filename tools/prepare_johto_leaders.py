from collections import deque
from pathlib import Path
from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / "assets" / "design" / "champions-johto-canvas.png"
PREVIEW = ROOT / "assets" / "design" / "champions-johto-integres.png"
HEADER = ROOT / "johto_leader_sprites.h"
CELL_W, CELL_H = 64, 56


def rgb565(r, g, b):
    return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)


def remove_connected_background(image):
    image = image.convert("RGBA")
    px = image.load()
    seen = set()
    queue = deque()
    for x in range(image.width):
        queue.append((x, 0)); queue.append((x, image.height - 1))
    for y in range(image.height):
        queue.append((0, y)); queue.append((image.width - 1, y))
    while queue:
        x, y = queue.popleft()
        if (x, y) in seen or not (0 <= x < image.width and 0 <= y < image.height):
            continue
        seen.add((x, y))
        r, g, b, _ = px[x, y]
        # Le fond des cellules est blanc/gris tres clair. Le flood-fill ne
        # traverse pas les contours sombres et preserve donc les habits blancs.
        if min(r, g, b) < 218 or max(r, g, b) - min(r, g, b) > 22:
            continue
        px[x, y] = (0, 0, 0, 0)
        queue.extend(((x - 1, y), (x + 1, y), (x, y - 1), (x, y + 1)))
    return image


source = Image.open(SOURCE).convert("RGBA")
sheet = Image.new("RGBA", (CELL_W * 8, CELL_H), (0, 0, 0, 0))
for i in range(8):
    left = round(i * source.width / 8)
    right = round((i + 1) * source.width / 8)
    part = source.crop((left, 0, right, source.height))
    bbox = part.getchannel("A").getbbox()
    if not bbox:
        raise SystemExit(f"Champion Johto {i + 1} vide")
    part = part.crop(bbox)
    scale = min(58 / part.width, CELL_H / part.height)
    size = (max(1, round(part.width * scale)), max(1, round(part.height * scale)))
    part = part.resize(size, Image.Resampling.NEAREST)
    sheet.alpha_composite(part, (i * CELL_W + (CELL_W - size[0]) // 2, CELL_H - size[1]))

sheet.save(PREVIEW)
pixels = []
for i in range(8):
    cell = sheet.crop((i * CELL_W, 0, (i + 1) * CELL_W, CELL_H))
    for r, g, b, a in cell.getdata():
        pixels.append(0 if a < 96 else max(1, rgb565(r, g, b)))

lines = [
    "#pragma once",
    "#include <Arduino.h>",
    "#define JOHTO_LEADER_W 64",
    "#define JOHTO_LEADER_H 56",
    "static const uint16_t JOHTO_LEADER_PIXELS[8 * JOHTO_LEADER_W * JOHTO_LEADER_H] PROGMEM = {",
]
for pos in range(0, len(pixels), 16):
    lines.append("  " + ", ".join(f"0x{v:04X}" for v in pixels[pos:pos + 16]) + ",")
lines += ["};", ""]
HEADER.write_text("\n".join(lines), encoding="utf-8")
print(PREVIEW)
print(HEADER)
