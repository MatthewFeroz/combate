from pathlib import Path
from PIL import Image,ImageDraw,ImageFont
from scipy.ndimage import distance_transform_edt
import numpy as np
import struct

output=Path('assets')
atlas=Image.new('L',(2048,1024))
with (output/'type.bin').open('wb') as metrics:
    pen=0; row=0
    for weight in [400,300,500]:
        font=ImageFont.truetype(str(output/'Jost.ttf'),120)
        font.set_variation_by_axes([weight])
        for code in range(32,127):
            char=chr(code)
            left,top,right,bottom=font.getbbox(char,anchor='ls')
            width=(right-left+1)//2+16; height=(bottom-top+1)//2+16
            if pen+width>2048: pen=0; row+=103
            assert row+height<=1024 and height<103
            glyph=Image.new('L',(width*2,height*2))
            ImageDraw.Draw(glyph).text((16-left,16-top),char,font=font,fill=255,anchor='ls')
            inside=np.array(glyph)>127
            signed=distance_transform_edt(inside)-distance_transform_edt(~inside)
            image=Image.fromarray(np.uint8(np.clip(128+signed*9,0,255)))
            atlas.paste(image.resize((width,height),Image.Resampling.LANCZOS),(pen,row))
            metrics.write(struct.pack('<7f',pen,row,width,height,left*.5-8,top*.5-8,font.getlength(char)/2))
            pen+=width+1
atlas.save(output/'type.png',optimize=True)
