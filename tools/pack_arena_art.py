"""Export the original indexed arena backdrops into the managed SD assets."""
import re
import struct
from pathlib import Path

root = Path(__file__).resolve().parents[1]
out = root / "tools/sdcard/backgrounds"
side = 233
out.mkdir(parents=True, exist_ok=True)
def arrays_from(header):
    text = (root / header).read_text(encoding="utf-8")
    arrays = re.findall(r"PROGMEM\s*=\s*\{(.*?)\};", text, re.S)
    return [[int(v, 0) for v in re.findall(r"0x[\da-fA-F]+|\d+", a)] for a in arrays]

def write_sprite(name, w, h, pixels):
    assert len(pixels) == w*h
    (out / f"arena_{name}.art").write_bytes(
        struct.pack(f"<4sBB{w*h}H", b"PTS1", w, h, *pixels)
    )

for region in ("kanto", "johto"):
    pixels, colors = arrays_from(f"{region}_canva_backgrounds.h")
    assert len(pixels) == 8 * side**2 and len(colors) == 8 * 256, region
    for i in range(8):
        palette = colors[i*256:(i+1)*256]
        scene = pixels[i*side**2:(i+1)*side**2]
        (out / f"arena_{region}_{i}.art").write_bytes(
            b"PTA1" + struct.pack("<256H", *palette) + bytes(scene)
        )
    a, b = arrays_from(f"{region}_leader_sprites.h")
    w, h, n, indices, palettes = (128,112,127,b,a) if region == "kanto" else (104,121,255,a,b)
    assert len(indices) == 8*w*h and len(palettes) == 8*n
    for i in range(8):
        tile = indices[i*w*h:(i+1)*w*h]
        if region == "kanto":
            visible = [(p%w,p//w) for p,v in enumerate(tile) if v]
            left = min(x for x,y in visible)
            right = max(x for x,y in visible)+1
            bottom = max(y for x,y in visible)+1
        else:
            left,right,bottom = 0,w,h
        write_sprite(f"{region}_leader_{i}",right-left,bottom,
                     [(palettes[i*n+v-1] or 1) if v else 0
                      for y in range(bottom) for v in tile[y*w+left:y*w+right]])
    for size, header in ((32, f"{region}_badge_sprites.h"), (64, f"{region}_badges_large.h")):
        badges, = arrays_from(header)
        assert len(badges) == 8*size**2
        for i in range(8):
            write_sprite(f"{region}_badge{size}_{i}",size,size,badges[i*size**2:(i+1)*size**2])

from PIL import Image, ImageFilter

# Hoenn : tout part des PNG de assets/design (decors : make_hoenn_arenas.py),
# sans en-tete intermediaire.
def c565(r, g, b):
    return (r >> 3) << 11 | (g >> 2) << 5 | b >> 3

design = root / "assets/design"
def cells(name, w, h, mode):
    with Image.open(design / name) as sheet:
        assert sheet.size == (8 * w, h), name
        return [sheet.convert(mode).crop((i*w, 0, (i+1)*w, h)) for i in range(8)]

def sprite_pixels(tile):
    return [(c565(r, g, b) or 1) if a >= 128 else 0 for r, g, b, a in zip(*[c.tobytes() for c in tile.split()])]

for i, scene in enumerate(cells("hoenn-arenes.png", side, side, "RGB")):
    indexed = scene.quantize(colors=256, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE)
    rgb = (indexed.getpalette() + [0]*768)[:768]
    (out / f"arena_hoenn_{i}.art").write_bytes(
        b"PTA1" + struct.pack("<256H", *map(c565, rgb[::3], rgb[1::3], rgb[2::3])) + indexed.tobytes())
for i, leader in enumerate(cells("champions-hoenn-integres.png", 128, 126, "RGBA")):
    write_sprite(f"hoenn_leader_{i}", 128, 126, sprite_pixels(leader))
for i, badge in enumerate(cells("badges-hoenn-integres.png", 64, 64, "RGBA")):
    write_sprite(f"hoenn_badge64_{i}", 64, 64, sprite_pixels(badge))
    write_sprite(f"hoenn_badge32_{i}", 32, 32, sprite_pixels(badge.resize((32, 32), Image.Resampling.BOX)))

with Image.open(root / "assets/design/local-exchange-clean.png") as original:
    assert original.width == original.height
    margin = round(original.width * 0.0475)
    room = original.convert("RGB").crop((margin, margin, original.width-margin, original.height-margin))
    room = room.resize((466, 466), Image.Resampling.LANCZOS)
    room = room.filter(ImageFilter.UnsharpMask(radius=0.7, percent=70, threshold=3))
    samples = room.get_flattened_data() if hasattr(room,"get_flattened_data") else room.getdata()
    colors = [(r >> 3) << 11 | (g >> 2) << 5 | (b >> 3) for r, g, b in samples]
    (out / "arena_local_0.art").write_bytes(b"PTF1" + struct.pack(f"<{len(colors)}H", *colors))

with Image.open(root / "assets/design/local-battle-aligned.png") as original:
    room = original.convert("RGB").resize((466, 466), Image.Resampling.LANCZOS)
    samples = room.get_flattened_data() if hasattr(room,"get_flattened_data") else room.getdata()
    colors = [(r >> 3) << 11 | (g >> 2) << 5 | (b >> 3) for r, g, b in samples]
    (out / "arena_local_1.art").write_bytes(b"PTF1" + struct.pack(f"<{len(colors)}H", *colors))

with Image.open(root / "assets/design/local-lobby.png") as original:
    lobby = original.convert("RGB").crop((29, 26, 771, 768))
    lobby = lobby.resize((466, 466), Image.Resampling.LANCZOS)
    colors = [(r >> 3) << 11 | (g >> 2) << 5 | (b >> 3)
              for r, g, b in zip(*[c.tobytes() for c in lobby.split()])]
    (out / "arena_local_2.art").write_bytes(b"PTF1" + struct.pack(f"<{len(colors)}H", *colors))

# Popup : 1 pixel de l'image = 1 pixel de l'ecran. Memes dimensions que
# LOCAL_POPUP_W/H dans TamaPoke.ino ; 0xF81F marque la transparence.
POPUP_SIZE = (244, 241)
POPUP_KEY = 0xF81F
with Image.open(root / "assets/design/local-popup.png") as original:
    popup = original.convert("RGBA")
    solid = popup.getchannel("A").point(lambda v: 255 if v >= 128 else 0)
    # Retire les filaments laisses par le detourage autour du cadre.
    solid = solid.filter(ImageFilter.MinFilter(13)).filter(ImageFilter.MaxFilter(13))
    box = solid.getbbox()
    flat = Image.new("RGB", popup.size, (5, 12, 35))
    flat.paste(popup.convert("RGB"), mask=solid)
    flat = flat.crop(box).resize(POPUP_SIZE, Image.Resampling.LANCZOS)
    mask = solid.crop(box).resize(POPUP_SIZE, Image.Resampling.BOX)
    pixels = []
    for r, g, b, a in zip(*[c.tobytes() for c in flat.split()], mask.tobytes()):
        color = (r >> 3) << 11 | (g >> 2) << 5 | (b >> 3)
        pixels.append(POPUP_KEY if a < 128 else color if color != POPUP_KEY else 0xF81E)
    assert POPUP_KEY in pixels and any(v != POPUP_KEY for v in pixels)
    (out / "arena_local_3.art").write_bytes(
        b"PTT2" + struct.pack(f"<HH{len(pixels)}H", *POPUP_SIZE, *pixels))
