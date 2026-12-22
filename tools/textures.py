from pathlib import Path
from PIL import Image
from scipy.ndimage import gaussian_filter
import numpy as np
import imagecodecs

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
