from pathlib import Path
from PIL import Image

root = Path(__file__).resolve().parents[1]
lines = ["#pragma once"]
for name in ("local", "pokedex", "shinydex", "arena"):
    with Image.open(root / f"assets/design/home-tab-{name}.png") as source:
        image = source.convert("RGBA")
        assert image.size == (84, 54), (name, image.size)
        runs = []
        for y in range(image.height):
            for x in range(image.width):
                r, g, b, a = image.getpixel((x, y))
                if a >= 96:
                    runs.append(f"{{{x},{y},{(r>>3)<<11 | (g>>2)<<5 | (b>>3)}}}")
        lines.append(f"static const HomeTabPixel HOME_TAB_{name.upper()}[] PROGMEM = {{")
        lines.extend(",".join(runs[i:i+16])+"," for i in range(0,len(runs),16))
        lines.append("};")
(root / "home_tab_pixels.h").write_text("\n".join(lines)+"\n", encoding="ascii")
