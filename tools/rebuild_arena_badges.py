from pathlib import Path
from PIL import Image, ImageDraw

root=Path(__file__).resolve().parents[1]
design=root/"assets/design"
sources={
    "kanto":("badges-kanto-originaux.png",[(165,155,400,384),(678,144,865,382),(1106,128,1390,401),(1620,129,1884,400),
        (174,503,412,739),(669,503,902,739),(1144,494,1378,734),(1644,501,1910,755)]),
    "johto":("badges-johto-canvas.png",[(a,0,b,725) for a,b in
        [(47,294),(309,545),(552,806),(817,1081),(1097,1356),(1371,1615),(1631,1866),(1881,2126)]]),
}
preview=Image.new("RGB",(960,246),"#172235")
d=ImageDraw.Draw(preview)
def main_shape(mask):
    remaining={(x,y) for y in range(mask.height) for x in range(mask.width) if mask.getpixel((x,y))}
    largest=[]
    while remaining:
        component=[remaining.pop()]
        for x,y in component:
            for dx in (-1,0,1):
                for dy in (-1,0,1):
                    point=(x+dx,y+dy)
                    if point in remaining:
                        remaining.remove(point)
                        component.append(point)
        if len(component)>len(largest): largest=component
    clean=Image.new("L",mask.size)
    for point in largest: clean.putpixel(point,255)
    return clean

for row,(region,(file,boxes)) in enumerate(sources.items()):
    source=Image.open(design/file).convert("RGBA")
    d.text((12,row*123+8),region.upper(),fill="white")
    for size in (32,64):
        pixels=[]
        tag=region.upper()+("_BADGE_LARGE" if size==64 else "_BADGE")
        for i,box in enumerate(boxes):
            part=source.crop(box)
            alpha=part.getchannel("A").point(lambda a:255 if a>=128 else 0)
            alpha=main_shape(alpha)
            assert alpha.getbbox()
            part.putalpha(alpha)
            part=part.crop(alpha.getbbox())
            part.thumbnail((size-4,size-4),Image.Resampling.NEAREST)
            cell=Image.new("RGBA",(size,size))
            cell.paste(part,((size-part.width)//2,(size-part.height)//2))
            assert cell.getbbox() and all(v>=2 for v in cell.getbbox()[:2])
            if size==64:
                pos=(28+i*119,32+row*123)
                preview.paste(cell,pos,cell)
                d.text((pos[0]+28,pos[1]+68),str(i+1),fill="white")
            pixels.extend(max(1,(r>>3)<<11|(g>>2)<<5|(b>>3)) if a else 0 for r,g,b,a in cell.getdata())
        lines=["#pragma once","#include <Arduino.h>",
            f"#define {tag}_W {size}",f"#define {tag}_H {size}",
            f"static const uint16_t {tag}_PIXELS[{len(pixels)}] PROGMEM = {{"]
        lines += ["  "+",".join(f"0x{v:04X}" for v in pixels[j:j+16])+"," for j in range(0,len(pixels),16)]
        lines += ["};",""]
        (root/(f"{region}_badges_large.h" if size==64 else f"{region}_badge_sprites.h")).write_text("\n".join(lines),encoding="ascii")
preview.save(root/"release/APERCU-BADGES-KANTO-JOHTO.png")
