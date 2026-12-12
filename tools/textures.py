from pathlib import Path
from PIL import Image,ImageDraw,ImageFont
from scipy.ndimage import distance_transform_edt,gaussian_filter
import numpy as np
import imagecodecs
import struct

source=Path('.build/source')
output=Path('assets')
sky=imagecodecs.rgbe_decode((source/'harbor.hdr').read_bytes())
sky=sky[490:2054,2700:6480].copy()
sky=np.minimum(sky,24)
sky=gaussian_filter(sky,(1.7,1.7,0))*.75+gaussian_filter(sky,(6,6,0))*.25
sky=sky/(sky+1.4)
Image.fromarray(np.uint8(np.sqrt(sky)*255)).resize((3072,1280),Image.Resampling.LANCZOS).save(output/'harbor.jpg',quality=95,subsampling=0)
normal=Image.open(source/'nor_gl.jpg')
color=Image.open(source/'diff.jpg').convert('L')
rough=Image.open(source/'rough.jpg').convert('L')
Image.merge('RGB',(normal.getchannel(0),normal.getchannel(1),color)).resize((1536,1536),Image.Resampling.LANCZOS).save(output/'stone.jpg',quality=93,subsampling=0)
rough.resize((768,768)).save(output/'wear.jpg',quality=90)
atlas=Image.new('L',(2048,1024))
with (output/'type.bin').open('wb') as metrics:
    pen=0; row=0
    for face in ['SemiBold','BlackItalic','Black']:
        font=ImageFont.truetype(str(output/('Poppins-'+face+'.ttf')),120)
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
