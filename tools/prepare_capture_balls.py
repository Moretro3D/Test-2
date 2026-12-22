from pathlib import Path
from PIL import Image

root = Path(__file__).resolve().parents[1]
source = Image.open(root / "assets/design/capture-balls-source.png").convert("RGBA")
assert source.width >= 48 and source.height >= 16
rows = ["#pragma once", "#include <Arduino.h>",
        "static const uint16_t BONUS_BALL_PIXELS[3][256] PROGMEM = {"]
masks = []
for col in (2, 1, 0):  # Super, Hyper, Master: closed sprites, first row
    sprite = source.crop((col*16, 0, col*16+16, 16))
    pixels = list(sprite.getdata())
    # Keep the white shell; clear only the light background connected to the edges.
    pending = [i for i in range(256) if i%16 in (0,15) or i//16 in (0,15)]
    clear = set()
    while pending:
        i=pending.pop()
        if i in clear: continue
        r,g,b,a=pixels[i]
        if a>=128 and min(r,g,b)<247: continue
        clear.add(i)
        x,y=i%16,i//16
        pending.extend(ny*16+nx for nx,ny in ((x-1,y),(x+1,y),(x,y-1),(x,y+1)) if 0<=nx<16 and 0<=ny<16)
    colors=[(r>>3)<<11 | (g>>2)<<5 | (b>>3) for r,g,b,a in pixels]
    masks.append([sum(1<<j for j in range(8) if i+j not in clear and pixels[i+j][3]>=128) for i in range(0,256,8)])
    rows.append("  {")
    for i in range(0,256,16):
        rows.append("    "+",".join(f"0x{v:04x}" for v in colors[i:i+16])+",")
    rows.append("  },")
rows += ["};","static const uint8_t BONUS_BALL_MASK[3][32] PROGMEM = {"]
rows.extend("  {"+",".join(map(str,m))+"}," for m in masks)
rows += ["};",""]
(root/"capture_bonus_ball_sprites.h").write_text("\n".join(rows),encoding="ascii")
