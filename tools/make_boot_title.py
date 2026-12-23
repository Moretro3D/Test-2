"""Convertit assets/design/demarrage-titre.png (233x233, un pixel = 2x2 a
l'ecran, lettrage en Lilita One, licence OFL) en boot_title.h."""
from pathlib import Path
from PIL import Image

root = Path(__file__).resolve().parents[1]
with Image.open(root / "assets/design/demarrage-titre.png") as source:
    image = source.convert("RGBA")
assert image.size == (233, 233)
box = image.getchannel("A").getbbox()
image = image.crop(box)
pixels = [((r >> 3) << 11 | (g >> 2) << 5 | b >> 3) if a >= 128 else None
          for r, g, b, a in zip(*[c.tobytes() for c in image.split()])]
colors = sorted({p for p in pixels if p is not None})
assert len(colors) <= 255
index = {None: 0, **{c: i + 1 for i, c in enumerate(colors)}}
rows = lambda values, n, form: "\n".join("  " + ", ".join(form(v) for v in values[i:i + n]) + "," for i in range(0, len(values), n))
(root / "boot_title.h").write_text(f"""#pragma once
// Genere par tools/make_boot_title.py : titre de l'ecran de demarrage.
#include <Arduino.h>
static constexpr uint8_t BOOT_TITLE_X={box[0]}, BOOT_TITLE_Y={box[1]}, BOOT_TITLE_W={image.width}, BOOT_TITLE_H={image.height};
static const uint16_t BOOT_TITLE_COLORS[{len(colors) + 1}] PROGMEM = {{
{rows([0] + colors, 12, lambda v: f"0x{v:04X}")}
}};
static const uint8_t BOOT_TITLE_PIXELS[{len(pixels)}] PROGMEM = {{
{rows([index[p] for p in pixels], 32, str)}
}};
""", encoding="utf-8")
print(image.size, len(colors), "couleurs")
