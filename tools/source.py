from pathlib import Path
from subprocess import run

cache=Path('.build/source')
cache.mkdir(parents=True,exist_ok=True)
def download(url,name):
    output=cache/name
    if output.exists(): return
    temp=output.with_suffix(output.suffix+'.part')
    run(['curl','-fsSL','--retry','3',url,'-o',str(temp)],check=True)
    temp.replace(output)

haven='https://dl.polyhaven.org/file/ph-assets/'
download(haven+'HDRIs/hdr/8k/shanghai_bund_8k.hdr','harbor.hdr')
for item in ('diff','nor_gl'):
    download(haven+'Textures/jpg/2k/concrete_floor_worn_02/concrete_floor_worn_02_'+item+'_2k.jpg',item+'.jpg')
