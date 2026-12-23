from pathlib import Path
from PIL import Image

root = Path(__file__).resolve().parents[1]
with Image.open(root / "assets/design/local-battle-aligned.png") as source:
    image = source.convert("RGB").resize((116, 116), Image.Resampling.LANCZOS).quantize(colors=128)
    palette = image.getpalette()
    colors = [(r >> 3) << 11 | (g >> 2) << 5 | (b >> 3)
              for r, g, b in zip(palette[::3], palette[1::3], palette[2::3])]
    pixels = image.tobytes()
lines = ["#pragma once", "static const uint16_t DUEL_COLORS[] PROGMEM = {",
         ",".join(map(str, colors)), "};",
         "static const uint8_t DUEL_PIXELS[116*116] PROGMEM = {"]
lines.extend(",".join(map(str, pixels[i:i+32])) + "," for i in range(0, len(pixels), 32))
(root / "local_duel_fallback.h").write_text("\n".join(lines + ["};", ""]), encoding="ascii")
