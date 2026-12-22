from pathlib import Path
import sys
from PIL import Image

root = Path(__file__).resolve().parents[1]
region = sys.argv[1] if len(sys.argv)>1 else "kanto"
assert region in ("kanto","johto")
source = "kanto-canva-large-view.png" if region == "kanto" else "johto-canva.png"
src = Image.open(root / "assets/design" / source).convert("RGB")
w, h = src.size
assert w % 4 == 0 and h % 2 == 0 and w == h * 2
size = 233
tag = region.upper()
rows = ["#pragma once", "#include <Arduino.h>",
        f"static const uint8_t {tag}_SCENES[8][233*233] PROGMEM = {{"]
palettes = []
for i in range(8):
    x, y = i % 4 * (w//4), i // 4 * (h//2)
    inset = 2 if region == "johto" else 0
    tile = src.crop((x+inset,y+inset,x+w//4-inset,y+h//2-inset)).resize((size,size),Image.Resampling.BOX)
    tile = tile.quantize(colors=256, dither=Image.Dither.NONE)
    colors = tile.getpalette()
    colors += [0] * (768-len(colors))
    palettes.append([((r>>3)<<11)|((g>>2)<<5)|(b>>3)
                     for r,g,b in zip(colors[::3],colors[1::3],colors[2::3])])
    values = list(tile.getdata())
    rows.append("  {")
    for j in range(0,len(values),16):
        rows.append("    "+",".join(str(v) for v in values[j:j+16])+",")
    rows.append("  },")
rows.append("};")
rows.append(f"static const uint16_t {tag}_SCENE_PALETTES[8][256] PROGMEM = {{")
for palette in palettes:
    rows.append("  {"+",".join(f"0x{v:04x}" for v in palette)+"},")
rows.append("};")
(root/f"{region}_canva_backgrounds.h").write_text("\n".join(rows)+"\n", encoding="ascii")
