from pathlib import Path
import sys
import re
import struct
from PIL import Image, ImageDraw, ImageFont, ImageFilter

root = Path(__file__).resolve().parents[1]
ino = (root / "TamaPoke.ino").read_text(encoding="utf-8")
def rgb(v):
    return ((v>>11)*255//31, ((v>>5)&63)*255//63, (v&31)*255//31, 255)

def cells(file, w, h):
    values = re.findall(r"0x([0-9A-Fa-f]{4})", (root/file).read_text())
    assert len(values) == 8*w*h
    for i in range(8):
        im = Image.new("RGBA", (w,h))
        im.putdata([rgb(int(v,16)) if int(v,16) else (0,0,0,0)
                    for v in values[i*w*h:(i+1)*w*h]])
        assert im.getbbox()
        yield im

def pokemon(dex):
    b = (root/f"tools/sdcard/mons/p{dex:03d}.bin").read_bytes()
    n = struct.unpack_from("<H", b, 5)[0]
    palette = struct.unpack_from(f"<{n}H",b,7)
    p = 7+2*n
    for _ in range(b[4]):
        act,w,h,count = b[p:p+4]
        p += 4+2*count
        if act == 0:
            im = Image.new("RGBA",(w,h))
            im.putdata([rgb(palette[i]) if i != 255 else (0,0,0,0) for i in b[p:p+w*h]])
            return im.crop(im.getbbox())
        p += w*h*count
    raise ValueError(dex)

def table(name):
    return [int(x) for x in re.findall(r"\d+",ino.split(name+"[8] = {")[1].split("}")[0])]

out = Image.new("RGB",(1224,645),"#101727")
mask = Image.new("L",(466,466))
ImageDraw.Draw(mask).ellipse((0,0,465,465),fill=255)
font = ImageFont.load_default(size=20)
names = ["Albert","Hector","Blanche","Mortimer","Chuck","Jasmine","Frédo","Sandra"]
mons = ["Roucoups","Insécateur","Écrémeuh","Ectoplasma","Tartard","Steelix","Cochignon","Hyporoi"]
colors = ["#4375a2","#2d713c","#b7577d","#3d3159","#1d6f85","#758691","#559ab2","#283c7b"]
badges = cells("johto_badges_large.h",64,64)
leaders_src = Image.open(root/"assets/design/champions-johto-integres.png")
leaders = (leaders_src.crop((i*104,0,(i+1)*104,121)) for i in range(8))
from arena_scene_preview import arena_scenes
new_sheet = "--new-sheet" in sys.argv
if new_sheet:
    sheet=Image.open(root/"assets/design/johto-canva-socles-source.png").convert("RGB")
    assert sheet.size == (1600,800)
    def fitted_scene(i):
        x,y=i%4*400,i//4*400
        tile=sheet.crop((x,y,x+400,y+400))
        # Raccourcit la bande des socles sans modifier la partie haute du décor.
        band=tile.crop((0,276,400,352)).resize((400,46),Image.Resampling.NEAREST)
        floor=tile.crop((0,352,400,400)).resize((400,78),Image.Resampling.NEAREST)
        tile.paste(band,(0,276))
        tile.paste(floor,(0,322))
        return tile.resize((233,233),Image.Resampling.BOX)
    scenes=(fitted_scene(i) for i in range(8))
else:
    scenes = iter(arena_scenes(root,"johto"))
for i,(dex,lv,badge,leader) in enumerate(zip(table("JOHTO_LEADER_DEX"),table("JOHTO_LEADER_LEVEL"),badges,leaders)):
    card = Image.new("RGB",(466,466),colors[i])
    d = ImageDraw.Draw(card)
    base=tuple(bytes.fromhex(colors[i][1:]))
    deep=tuple((a+b)//2 for a,b in zip(base,(10,16,30)))
    def shade(t):
        return tuple(round(a+(b-a)*t) for a,b in zip(base,deep))
    for y in range(72,360):
        d.line((0,y,466,y),fill=shade((y-72)/144 if y<216 else .30+.70*(y-216)/144))
    for x in range(16,466,64):
        light=tuple((a+255)//2 for a in base)
        if i==0:
            d.rounded_rectangle((x-37,116,x+37,131),7,fill=light)
            d.polygon([(x-36,216),(x,153),(x+51,216)],fill=deep)
        elif i==1:
            d.rectangle((x,96,x+10,216),fill=deep)
            d.ellipse((x-24,89,x+34,151),fill=light)
        elif i==2:
            d.polygon([(x-27,216),(x,112),(x+27,216)],fill=light)
            d.rectangle((x-12,156,x+12,216),fill=base)
        elif i==3:
            d.rounded_rectangle((x,106,x+38,206),19,outline=light,width=2)
            d.line((x+19,124,x+19,174),fill=light,width=4)
            d.line((x+8,137,x+30,137),fill=light,width=4)
        elif i in (4,5):
            d.rectangle((x,108,x+(10 if i==4 else 48),216),fill=deep)
            for y in range(118,210,14):
                d.line((x+8,y,x+46,y),fill=light)
        else:
            d.polygon([(x-10,216),(x+17,110),(x+52,216)],fill=light if i==6 else deep)
            d.line((x+17,112,x+29,209),fill=light if i==7 else base,width=3)
    for x in range(-160,641,80):
        d.line((233+(x-233)//4,216,x,359),fill=base)
    y=226
    while y<360:
        d.line((0,y,466,y),fill=base)
        y+=18+(y-216)//5
    d.rectangle((0,360,465,465),fill=deep)
    d.rounded_rectangle((248,248,420,274),13,fill=deep)
    d.rounded_rectangle((248,240,420,266),13,fill=shade(.4),outline=base)
    scene=next(scenes)
    card.paste(scene.resize((466,466),Image.Resampling.NEAREST))
    for x,label in [(334,mons[i])]:
        d.rounded_rectangle((x-82,72,x+82,108),10,fill="#19243b")
        d.text((x,90),label,anchor="mm",font=font,fill="white")
    d.text((334,122),f"Niv. {lv}",anchor="mm",font=font,fill="white")
    lx, ground = (110,339) if new_sheet else (78,335)
    card.paste(leader,(lx-leader.width//2,ground-leader.height),leader)
    card.paste(badge,(201,201),badge)
    d.rounded_rectangle((42,72,206,104),10,fill=shade(.4))
    d.text((124,90),names[i].upper(),anchor="mm",font=ImageFont.load_default(size=24),fill="white")
    mon=pokemon(dex)
    s=92/max(mon.size)
    mon=mon.resize(tuple(round(x*s) for x in mon.size),Image.Resampling.NEAREST)
    mx = 356 if new_sheet else 388
    card.paste(mon,(mx-mon.width//2,ground-mon.height),mon)
    d.rounded_rectangle((136,302,330,348),12,fill="#a33153")
    d.text((233,285),"COMBATTRE ?",anchor="mm",font=font,fill="white")
    d.text((233,325),"OK",anchor="mm",font=font,fill="white")
    d.text((233,384),"‹       RETOUR       ›",anchor="mm",font=font,fill="white")
    out.paste(card.resize((290,290)),(12+i%4*306,45+i//4*300),mask.resize((290,290)))
ImageDraw.Draw(out).text((20,12),"JOHTO — MAQUETTE DES CARTES · BADGES EN COULEUR",font=font,fill="white")
out.save(root/"release"/("APERCU-JOHTO-SOCLES-BAS.png" if new_sheet else "APERCU-JOHTO-BADGES-64.png"))
