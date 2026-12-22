import re
from PIL import Image

def arena_scenes(root, region):
    a,b=(root/f"{region}_canva_backgrounds.h").read_text().split("SCENE_PALETTES",1)
    indices=bytes(map(int,re.findall(r"\d+",a.split("= {",1)[1].split("};",1)[0])))
    colors=[int(v,16) for v in re.findall(r"0x([0-9a-f]{4})",b)]
    assert len(indices)==8*233*233 and len(colors)==8*256
    for i in range(8):
        tile=Image.frombytes("P",(233,233),indices[i*233*233:(i+1)*233*233])
        tile.putpalette([c for v in colors[i*256:(i+1)*256]
                         for c in ((v>>11)*255//31,((v>>5)&63)*255//63,(v&31)*255//31)])
        yield tile.convert("RGB")
