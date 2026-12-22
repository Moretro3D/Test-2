from pathlib import Path
import sys
from PIL import Image

root = Path(__file__).resolve().parents[1]
region = sys.argv[1] if len(sys.argv)>1 else "kanto"
assert region in ("kanto","johto")
src = Image.open(root / f"assets/design/{region}-canva.png").convert("RGB")
w, h = src.size
assert w % 4 == 0 and h % 2 == 0 and w == h * 2
size = 233
rows = ["#pragma once", "#include <Arduino.h>",
        f"static const uint16_t {region.upper()}_SCENES[8][233*233] PROGMEM = {{"]
for i in range(8):
    x, y = i % 4 * (w//4), i // 4 * (h//2)
    tile = src.crop((x,y,x+w//4,y+h//2)).resize((size,size),Image.Resampling.BOX)
    values = [((r>>3)<<11)|((g>>2)<<5)|(b>>3) for r,g,b in tile.getdata()]
    rows.append("  {")
    for j in range(0,len(values),16):
        rows.append("    "+",".join(f"0x{v:04x}" for v in values[j:j+16])+",")
    rows.append("  },")
rows.append("};")
(root/f"{region}_canva_backgrounds.h").write_text("\n".join(rows)+"\n", encoding="ascii")
