from pathlib import Path
from PIL import Image

root = Path(__file__).resolve().parents[1]
im = Image.open(root / "assets/design/local-exchange-clean.png").convert("RGB")
assert im.width == im.height
margin = round(im.width * 0.0475)
im = im.crop((margin, margin, im.width-margin, im.height-margin)).resize((233, 233), Image.Resampling.BOX)
im = im.quantize(colors=256, dither=Image.Dither.NONE)
pal = (im.getpalette() + [0]*768)[:768]
colors = [(r>>3)<<11 | (g>>2)<<5 | b>>3 for r,g,b in zip(pal[::3],pal[1::3],pal[2::3])]
data = im.tobytes()
lines = ["#pragma once", "static const uint16_t LOCAL_ROOM_PALETTE[256] PROGMEM = {"]
lines += [",".join(map(str, colors))+"};", "static const uint8_t LOCAL_ROOM_PIXELS[233*233] PROGMEM = {"]
lines += [",".join(map(str,data[i:i+32]))+"," for i in range(0,len(data),32)]
(root/"local_exchange_art.h").write_text("\n".join(lines+["};",""]),encoding="ascii")
