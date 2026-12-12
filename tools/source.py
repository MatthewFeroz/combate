from pathlib import Path
from subprocess import run
from hashlib import sha256
from zipfile import ZipFile

cache=Path('.build/source')
cache.mkdir(parents=True,exist_ok=True)
def download(url,name):
    output=cache/name
    if output.exists(): return
    temp=output.with_suffix(output.suffix+'.part')
    run(['curl','-fsSL','--retry','3',url,'-o',str(temp)],check=True)
    temp.replace(output)

release='https://github.com/facebookresearch/MHR/releases/download/v1.2.2/'
for pack,member,digest in [('common','rig.npz','e8fa874ccdaa12a87ee830d5aac84581c68bde6dceb919836d75c39671c05724'),
                           ('lod0','lod0.npz','9fb40c41bb2a629c670c2133bde36341546ee37a08ed0128ea2cbe3eb8fb9183')]:
    download(release+'mhr-assets-v1-'+pack+'.zip',pack+'.zip')
    archive=cache/(pack+'.zip')
    with archive.open('rb') as stream:
        checksum=sha256()
        for chunk in iter(lambda:stream.read(1048576),b''): checksum.update(chunk)
    if checksum.hexdigest()!=digest: raise ValueError('MHR archive mismatch: '+pack)
    with ZipFile(archive) as bundle:
        if not (cache/member).exists() or (cache/member).stat().st_size!=bundle.getinfo(member).file_size:
            bundle.extract(member,cache)
        if pack=='common': Path('assets/MHR-LICENSE.txt').write_bytes(bundle.read('LICENSE.txt'))

base='https://raw.githubusercontent.com/makehumancommunity/makehuman/a8bc2d54ff0ac92e78ff71431b1023eda42bf482/makehuman/data/'
def fetch(path):
    download(base+path,Path(path).name)

for item in ('3dobjs/base.obj','rigs/default.mhskel','rigs/default_weights.mhw'): fetch(item)
for item in ('african','asian','caucasian'): fetch('targets/macrodetails/'+item+'-male-young.target')
for item in ('average','max'): fetch('targets/macrodetails/universal-male-young-maxmuscle-'+item+'weight.target')
for side in ('l','r'):
    for item in ('upperarm-muscle','upperarm-shoulder-muscle','lowerarm-muscle','upperleg-muscle','lowerleg-muscle','hand-scale'):
        fetch('targets/armslegs/'+side+'-'+item+'-incr.target')
for item in ('muscle-pectoral','muscle-dorsi','vshape'): fetch('targets/torso/torso-'+item+'-incr.target')
download('https://files.makehumancommunity.org/asset_packs/makehuman_system_assets/makehuman_system_assets_cc0.zip','outfits.zip')
haven='https://dl.polyhaven.org/file/ph-assets/'
download(haven+'HDRIs/hdr/8k/shanghai_bund_8k.hdr','harbor.hdr')
for item in ('diff','nor_gl','rough'):
    download(haven+'Textures/jpg/2k/concrete_floor_worn_02/concrete_floor_worn_02_'+item+'_2k.jpg',item+'.jpg')
