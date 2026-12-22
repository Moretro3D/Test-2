from collections import deque
from pathlib import Path
from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / "assets" / "design" / "champions-johto-canvas.png"
PREVIEW = ROOT / "assets" / "design" / "champions-johto-integres.png"
HEADER = ROOT / "johto_leader_sprites.h"
CELL_W, CELL_H = 104, 121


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
active = [source.getchannel("A").crop((x,0,x+1,source.height)).point(lambda a: 255 if a>=128 else 0).getbbox() is not None
          for x in range(source.width)]
edges = [x for x,v in enumerate(active+[False]) if v != (active[x-1] if x else False)]
assert len(edges)==16, edges
for i in range(8):
    left,right=edges[2*i:2*i+2]
    part = source.crop((left, 0, right, source.height))
    bbox = part.getchannel("A").point(lambda a:255 if a>=128 else 0).getbbox()
    if not bbox:
        raise SystemExit(f"Champion Johto {i + 1} vide")
    part = part.crop(bbox)
    scale = min(CELL_W / part.width, (118,111,113,120,112,113,104,121)[i] / part.height)
    size = (max(1, round(part.width * scale)), max(1, round(part.height * scale)))
    part = part.resize(size, Image.Resampling.LANCZOS)
    sheet.alpha_composite(part, (i * CELL_W + (CELL_W - size[0]) // 2, CELL_H - size[1]))

sheet.save(PREVIEW)
pixels = []
palettes = []
for i in range(8):
    cell = sheet.crop((i * CELL_W, 0, (i + 1) * CELL_W, CELL_H))
    indexed = cell.convert("RGB").quantize(colors=255,dither=Image.Dither.NONE)
    palette = indexed.getpalette()
    palette += [0]*(765-len(palette))
    palettes.append([rgb565(r,g,b) for r,g,b in zip(palette[::3],palette[1::3],palette[2::3])])
    pixels.extend(v+1 if a>=128 else 0 for v,a in zip(indexed.getdata(),cell.getchannel("A").getdata()))

lines = [
    "#pragma once",
    "#include <Arduino.h>",
    "#define JOHTO_LEADER_W 104",
    "#define JOHTO_LEADER_H 121",
    "static const uint8_t JOHTO_LEADER_PIXELS[8 * JOHTO_LEADER_W * JOHTO_LEADER_H] PROGMEM = {",
]
for pos in range(0, len(pixels), 16):
    lines.append("  " + ", ".join(f"0x{v:04X}" for v in pixels[pos:pos + 16]) + ",")
lines += ["};", "static const uint16_t JOHTO_LEADER_PALETTES[8][255] PROGMEM = {"]
lines += ["  {"+", ".join(f"0x{v:04X}" for v in palette)+"}," for palette in palettes]
lines += ["};", ""]
HEADER.write_text("\n".join(lines), encoding="utf-8")
print(PREVIEW)
print(HEADER)
