from base64 import b64encode
from io import BytesIO
from pathlib import Path
from subprocess import run
import gzip
import json
import numpy as np
from PIL import Image

def encode(data):
    return b64encode(gzip.compress(data,compresslevel=9,mtime=0)).decode('ascii')

def pack_mesh(path):
    data=path.read_bytes()
    count,size=np.frombuffer(data,'<u4',2).astype(int)
    header=len(data)-count*48-size*4
    raw=np.frombuffer(data,'u1',count*48,header).reshape(-1,48)
    geometry=raw.view('<f4')
    coords=(geometry[:,:3]*2000).round().astype('<i2')
    positions=np.diff(coords,axis=0,prepend=np.zeros((1,3),'<i2')).view('u1')
    normals=(geometry[:,3:6]*127).round().astype('i1').view('u1')
    attributes=raw[:,26:].copy()
    attributes[attributes[:,1]==0,10:14]=[0,64,0,64]
    vertices=np.column_stack((positions,normals,attributes))
    indices=np.frombuffer(data,'<u4',size,header+count*48).astype('<i2')
    assert count<32768
    deltas=np.diff(indices,prepend=np.zeros(1,'<i2')).view('u1').reshape(-1,2)
    return data[:header]+vertices.T.tobytes()+deltas.T.tobytes()

def resized(path,width,quality):
    source=Image.open(path)
    texture=source.resize((width,round(width*source.height/source.width)),Image.Resampling.LANCZOS)
    stream=BytesIO()
    if path.suffix=='.png':
        texture.quantize(16,dither=Image.Dither.NONE).save(stream,'PNG',bits=4,optimize=True)
    else:
        texture.save(stream,'JPEG',quality=quality,optimize=True)
    return stream.getvalue()

client=Path('lakebed/client')
run(['node','tools/compact.mjs'],check=True)
runtime=Path('.build/capsule.mjs').read_text()
assets={'game':Path('.build/capsule.wasm').read_bytes(),'type.bin':Path('assets/type.bin').read_bytes()}
for name in ['kai','rook']:
    assets[name+'.mesh']=pack_mesh(Path('.build/packing')/(name+'.mesh'))
    for suffix in ['.jpg','_detail.jpg']:
        filename='kai.jpg' if name=='kai' and suffix=='.jpg' else name+suffix
        assets[filename]=resized(Path('assets')/filename,896,78)
for name,width,quality in [('harbor.jpg',1280,80),('stone.jpg',512,66),('wear.jpg',256,65),('type.png',1024,0)]:
    assets[name]=resized(Path('assets')/name,width,quality)
payload={name:encode(data) for name,data in assets.items()}
notices='\n\n'.join(name+'\n'+(Path('assets')/name).read_text() for name in ('CREDITS.txt','MHR-LICENSE.txt','OFL.txt'))
(client/'runtime.ts').write_text(runtime)
(client/'data.ts').write_text('export const payload='+json.dumps(payload)+';\nexport const credits='+json.dumps(notices)+';\n')
print({name:len(data) for name,data in payload.items()},'total:',sum(map(len,payload.values())))
