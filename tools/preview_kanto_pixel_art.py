#!/usr/bin/env python3
"""Planche de controle hors firmware: badges, champions et Pokemon des 8 arenes."""
from pathlib import Path
import struct
import re
import sys
from PIL import Image, ImageDraw, ImageFont

ROOT=Path(__file__).resolve().parents[1]
DEX=[95,121,26,45,110,65,59,112]
LEADERS=["PIERRE","ONDINE","MAJOR BOB","ERIKA","KOGA","MORGANE","AUGUSTE","GIOVANNI"]
MONS=["ONIX","STAROSS","RAICHU","RAFFLESIA","SMOGOGO","ALAKAZAM","ARCANIN","RHINOFEROS"]

def rgb565(v):
    return (((v>>11)&31)*255//31,((v>>5)&63)*255//63,(v&31)*255//31,255)

def idle(dex):
    buf=(ROOT/f"tools/sdcard/mons/p{dex:03d}.bin").read_bytes()
    nacts=buf[4]; palcount=struct.unpack_from('<H',buf,5)[0]
    pal=list(struct.unpack_from(f'<{palcount}H',buf,7)); p=7+palcount*2
    for _ in range(nacts):
        aid,w,h,nf=buf[p:p+4]; p+=4+nf*2
        if aid==0:
            data=buf[p:p+w*h]; out=Image.new('RGBA',(w,h))
            out.putdata([(0,0,0,0) if i==255 else rgb565(pal[i]) for i in data])
            return out
        p+=w*h*nf
    raise ValueError(dex)

if "--firmware" in sys.argv:
    def values(file):
        return [int(v,16) for v in re.findall(r"0x([0-9a-fA-F]+)",(ROOT/file).read_text())]
    leader_data=values("kanto_leader_sprites.h")
    palettes=leader_data
    leader_source=(ROOT/"kanto_leader_sprites.h").read_text()
    indices=[int(v) for v in re.findall(r"\d+",leader_source.split("KANTO_LEADER_PIXELS")[1].split("{")[1].split("}")[0])]
    assert len(indices)==8*64*56 and len(palettes)==8*15
    badge_data=values("kanto_badge_sprites.h")[-8*32*32:]
    ino=(ROOT/"TamaPoke.ino").read_text(encoding="utf-8")
    bg=ino.split("void drawKantoArenaBackground(uint8_t index) {")[1].split("index%=8")[0]
    colors=[tuple(int(v,16) for v in m) for m in re.findall(r"C565\(0x(..),0x(..),0x(..)\)",bg)]
    levels=[int(v) for v in re.findall(r"\d+",ino.split("KANTO_LEADER_LEVEL[8] = {")[1].split("}")[0])]
    from arena_scene_preview import arena_scenes
    new_sheet = "--new-sheet" in sys.argv
    if new_sheet:
        sheet=Image.open(ROOT/"assets/design/kanto-canva-large-view.png").convert("RGB")
        tw,th=sheet.width//4,sheet.height//2
        assert sheet.size==(tw*4,th*2) and tw==th
        scenes=(sheet.crop(((i%4)*tw,(i//4)*th,(i%4+1)*tw,(i//4+1)*th))
                .resize((233,233),Image.Resampling.BOX) for i in range(8))
    else:
        scenes=iter(arena_scenes(ROOT,"kanto"))
    canvas=Image.new("RGB",(1224,640),"#101727")
    mask=Image.new("L",(466,466))
    ImageDraw.Draw(mask).ellipse((0,0,465,465),fill=255)
    for i in range(8):
        card=Image.new("RGB",(466,466),colors[i])
        d=ImageDraw.Draw(card)
        floor=colors[16+i]
        d.rectangle((0,72,465,295),fill=colors[8+i])
        d.rectangle((0,296,465,359),fill=floor)
        for n in range(9):
            x,y=34+n*52,96+n%3*48
            c=colors[i]
            if i==0: d.rectangle((x,y,x+37,y+29),outline=c); d.line((x,y+15,x+37,y+15),fill=floor)
            elif i in (1,7): d.line((x,y+8,x+36,y+8),fill=c,width=2); d.line((x+8,y+14,x+35,y+14),fill=c)
            elif i in (2,6): d.polygon([(x+7,y+28),(x+18,y+4),(x+32,y+28)],fill=c)
            elif i in (3,4): d.ellipse((x+4,y+4,x+21,y+21),fill=c if i==3 else None,outline=c); d.ellipse((x+21,y+14,x+34,y+27),outline=c)
            else: d.rectangle((x+8,y+5,x+28,y+25),outline=c); d.line((x+8,y+5,x+28,y+25),fill=c)
        scene=next(scenes)
        card.paste(scene.resize((466,466),Image.Resampling.NEAREST))
        for x,y,w,h in [(42,72,164,32),(254,72,166,66)]:
            d.rounded_rectangle((x,y,x+w,y+h),10,fill=floor)
        champ=Image.new("RGBA",(64,56))
        stride=len(palettes)//8
        champ.putdata([rgb565(palettes[i*stride+v-1]) if v else (0,0,0,0) for v in indices[i*3584:(i+1)*3584]])
        champ=champ.resize((128,112),Image.Resampling.NEAREST)
        if new_sheet:
            champ=champ.crop(champ.getbbox())
            card.paste(champ,(96-champ.width//2,365-champ.height),champ)
        else:
            card.paste(champ,(50,223),champ)
        badge=Image.new("RGBA",(32,32))
        badge.putdata([rgb565(v) if v else (0,0,0,0) for v in badge_data[i*1024:(i+1)*1024]])
        badge=badge.resize((64,64),Image.Resampling.NEAREST)
        card.paste(badge,(201,201),badge)
        mon=idle(DEX[i])
        mon=mon.crop(mon.getbbox())
        mon.thumbnail((108,108),Image.Resampling.NEAREST)
        scale=92/max(mon.size)
        mon=mon.resize(tuple(round(v*scale) for v in mon.size),Image.Resampling.NEAREST)
        mx,my=(371,365) if new_sheet else (352,335)
        card.paste(mon,(mx-mon.width//2,my-mon.height),mon)
        d.rounded_rectangle((183,302,283,348),12,fill="#b43250")
        for x,y,label,size in [(124,90,LEADERS[i],24),(334,96,MONS[i],19),(334,121,f"NIV. {levels[i]}",17),(233,325,"COMBATTRE ?",12),(233,380,"‹       RETOUR       ›",21)]:
            d.text((x,y),label,anchor="mm",font=ImageFont.load_default(size=size),fill="white")
        canvas.paste(card.resize((290,290)),(12+i%4*306,45+i//4*295),mask.resize((290,290)))
    ImageDraw.Draw(canvas).text((20,12),"KANTO — RECONSTITUTION DU FIRMWARE LOCAL",font=ImageFont.load_default(size=20),fill="white")
    canvas.save(ROOT/"release"/("APERCU-KANTO-CADRAGE-LARGE.png" if new_sheet else "APERCU-KANTO-SOCLES-ECARTES.png"))
    sys.exit(0)

canvas=Image.new('RGB',(1200,650),(17,21,35)); d=ImageDraw.Draw(canvas)
d.text((36,22),"APERÇU PIXEL ART — ARÈNES KANTO",fill=(255,255,255),font=ImageFont.load_default())
leaders=Image.open(ROOT/'assets/design/champions-kanto-recolores.png').convert('RGBA')
badges=Image.open(ROOT/'assets/design/badges-kanto-originaux.png').convert('RGBA')
badge_boxes=[
    (150,145,410,390), (660,145,890,390), (1100,125,1390,405), (1600,125,1920,405),
    (150,495,425,765), (650,490,900,750), (1135,480,1410,750), (1625,485,1955,785),
]

for i in range(8):
    col=i%4; row=i//4; x=35+col*290; y=70+row*280
    d.rounded_rectangle((x,y,x+260,y+245),18,fill=(31,39,61),outline=(81,102,145),width=2)
    badge=badges.crop(badge_boxes[i])
    alpha=badge.getchannel('A').getbbox()
    badge=badge.crop(alpha)
    badge.thumbnail((54,54),Image.Resampling.NEAREST)
    canvas.paste(badge,(x+18,y+16),badge)
    champ=leaders.crop((i*64,0,i*64+64,56)).resize((128,112),Image.Resampling.NEAREST)
    canvas.paste(champ,(x+8,y+80),champ)
    mon=idle(DEX[i]); scale=min(4,130//max(mon.width,mon.height))
    mon=mon.resize((mon.width*scale,mon.height*scale),Image.Resampling.NEAREST)
    canvas.paste(mon,(x+185-mon.width//2,y+145-mon.height//2),mon)
    d.text((x+78,y+20),LEADERS[i],fill=(255,255,255),font=ImageFont.load_default())
    d.text((x+145,y+202),MONS[i],fill=(108,220,255),font=ImageFont.load_default())

out=ROOT.parent/'APERCU-PIXEL-ART-ARENES-KANTO.png'
canvas.save(out,optimize=True)
print(out)
