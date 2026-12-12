from pathlib import Path
from io import BytesIO
from zipfile import ZipFile
import json
import struct
import re
import numpy as np
from PIL import Image
from scipy.spatial import cKDTree
from scipy.interpolate import RBFInterpolator
from anatomy import build_body, corrections, finger_pose, hull_samples, normalize, skin_count, smooth, surface

source=Path('.build/source')
output=Path('assets')
bundle=ZipFile(source/'outfits.zip')
rig=json.loads((source/'default.mhskel').read_text())
assert rig['license']=='CC0'

def parse(data,group=None):
    points=[]; uv=[]; triangles=[]; current=''
    for line in data.splitlines():
        if line.startswith('v '): points.append(list(map(float,line.split()[1:4])))
        if line.startswith('vt '): uv.append(list(map(float,line.split()[1:3])))
        if line.startswith('g '): current=line.split()[1]
        if line.startswith('f ') and (group is None or group==current):
            corners=[tuple(int(part)-1 for part in pair.split('/')[:2]) for pair in line.split()[1:]]
            for index in range(2,len(corners)): triangles.append([corners[0],corners[index-1],corners[index]])
    return np.array(points),np.array(uv),np.array(triangles)

base,uv,faces=parse((source/'base.obj').read_text(),'body')
body=np.unique(faces[:,:,0])
joint_names=['spine05','spine02','spine01','neck01','head']
for suffix in ['.L','.R']:
    joint_names += [part+suffix for part in ['upperarm01','lowerarm01','wrist','upperleg01','lowerleg01','foot']]
def morph(name):
    differences=np.loadtxt(source/(name+'.target'))
    result=np.zeros_like(base)
    result[differences[:,0].astype(int)]=differences[:,1:]
    return result

def asset(name):
    return bundle.read(name)

def texture(name):
    return Image.open(BytesIO(asset(name)))

def proxy(name,points):
    prefix=name+'/'+name.split('/')[-1]
    config=asset(prefix+'.mhclo').decode()
    assert 'CC0' in config
    reference,coords,triangles=parse(asset(prefix+'.obj').decode())
    coords3d=[];scale=np.ones(3);hidden=set()
    for row in config.splitlines():
        parts=row.split()
        if not parts or parts[0].startswith('#'): continue
        if parts[0].endswith('_scale'):
            axis='xyz'.index(parts[0][0]); scale[axis]=abs(points[int(parts[1]),axis]-points[int(parts[2]),axis])/float(parts[3])
        elif parts[0]=='delete_verts': break
        elif parts[0].isdigit():
            if len(parts)==1: coords3d.append(points[int(parts[0])]); continue
            ids=np.asarray(parts[:3],int); factors=np.asarray(parts[3:6],float)
            coords3d.append(np.dot(factors,points[ids])+scale*np.asarray(parts[6:9],float))
    if 'delete_verts' in config:
        for start,stop in re.findall(r'(\d+)(?:\s*-\s*(\d+))?',config.split('delete_verts')[1]):
            hidden.update(range(int(start),int(stop or start)+1))
    assert len(coords3d)==len(reference),(name,len(coords3d),len(reference))
    return np.array(coords3d),coords,triangles,hidden

def refine(points,tex,triangles,influence):
    def split(channel,values):
        segments=np.stack([channel,np.roll(channel,-1,axis=1)],axis=2)
        edges,lookup=np.unique(np.sort(segments.reshape(-1,2),axis=1),axis=0,return_inverse=True)
        ids=lookup.reshape(-1,3)+len(values)
        corners=np.stack([channel,ids,np.roll(ids,1,axis=1)],axis=2)
        faces=np.concatenate([corners.reshape(-1,3),ids],axis=0)
        expanded=np.vstack([values,values[edges].mean(axis=1)])
        return expanded,faces,edges
    coords,uv_faces,_=split(triangles[:,:,1],tex)
    positions,point_faces,edges=split(triangles[:,:,0],points)
    mapping=np.vstack([influence,influence[edges].mean(axis=1)])
    indices=point_faces.ravel()
    average=np.zeros_like(positions)
    np.add.at(average,indices,np.repeat(positions[point_faces].mean(axis=1),3,axis=0))
    counts=np.bincount(indices,minlength=len(positions))
    smoothed=average/np.maximum(counts[:,None],1)
    positions+=np.where((counts>=5)[:,None],.62*(smoothed-positions),0)
    return positions,coords,np.stack([point_faces,uv_faces],axis=2),mapping

def surface_normals(points,corners):
    normals=np.zeros_like(points)
    first,second,third=points[corners].transpose((1,0,2))
    surface=np.cross(second-first,third-first)
    for index in range(3): np.add.at(normals,corners[:,index],surface)
    return normalize(normals)

def tailor(model,skin,weights,delta,driver,target,heavy):
    scale=target[0,1]/.924
    points=skin/scale
    lateral,vertical,depth=points.T
    arms=weights[:,39:74].sum(axis=1)+weights[:,75:110].sum(axis=1)
    shoulder,elbow=target[5:7]/scale
    axis=normalize(elbow-shoulder)
    along=(np.column_stack([np.abs(lateral),vertical,depth])-shoulder)@axis
    sleeve=(.156 if heavy else .140)-along
    sleeve=np.maximum(sleeve,.181-np.abs(lateral))
    collar=np.sqrt((lateral*.88)**2+(depth-.004)**2)-.090+(1.446-vertical)*.49
    collar=np.minimum(collar,1.488-vertical-.045*smooth(.05,.1,depth))
    bottom=vertical-(.945+.007*np.cos(19*lateral+8*depth)-.012*smooth(.03,.17,np.abs(lateral)))
    seam=np.minimum(np.minimum(collar,sleeve),bottom)
    corners=surface['faces']
    positive=seam[corners]>=0
    inside=corners[np.all(positive,axis=1)]
    cut=corners[np.any(positive,axis=1)&~np.all(positive,axis=1)]
    edges={};added=[];polygons=[];boundaries=[]
    for triangle in cut:
        polygon=[];boundary=[]
        for first,second in zip(triangle,np.roll(triangle,-1)):
            if seam[first]>=0:polygon.append(first)
            if (seam[first]>=0)==(seam[second]>=0):continue
            key=tuple(sorted([first,second]))
            if key not in edges:
                edges[key]=len(points)+len(added)
                added.append((first,second,seam[first]/(seam[first]-seam[second])))
            polygon.append(edges[key]);boundary.append(edges[key])
        for index in range(2,len(polygon)): polygons.append([polygon[0],polygon[index-1],polygon[index]])
        if polygon[(polygon.index(boundary[0])+1)%len(polygon)]!=boundary[1]: boundary.reverse()
        boundaries.append(boundary)
    start,end,ratio=zip(*added)
    def interpolate(values):
        factor=np.array(ratio)[:,None]
        return np.vstack([values,values[list(start)]*(1-factor)+values[list(end)]*factor])
    normals=surface_normals(points,corners)
    ribbing=.0022*np.exp(-((seam-.011)/.005)**2)
    drape=smooth(.84,1.01,vertical)*(1-smooth(1.21,1.38,vertical))
    wrinkle=.0025*np.sin(vertical*97+lateral*31+np.sin(depth*28)*2.9)*drape
    wrinkle+=.0014*np.cos(along*123+depth*57)*arms
    ease=.011+ribbing+wrinkle+.010*(1-smooth(.88,1.2,vertical))
    garment=skin+normals*ease[:,None]*scale
    hem=1-smooth(.97,1.16,vertical)
    angle=np.arctan2(lateral/.18,(depth+.013)/.134)
    width=(.212 if heavy else .202)+.004*np.cos(14*angle+vertical*34)
    garment[:,0]+=hem*(np.sin(angle)*width*scale-garment[:,0])
    garment[:,2]+=hem*((np.cos(angle)*(.158 if heavy else .15)+.006)*scale-garment[:,2])
    shirt=interpolate(garment)
    waist=1-smooth(.95,1.10,vertical)
    assignment=weights*(1-waist[:,None]);assignment[:,1]+=waist
    mapping=interpolate(assignment)
    correction=interpolate(delta)
    drives=np.r_[driver,driver[list(start)]]
    coords=np.r_[seam,np.zeros(len(added))]
    cuff=np.arange(len(skin),len(shirt))
    lining=interpolate(garment-normals*.016*scale)[cuff]
    shirt=np.vstack([shirt,lining]);mapping=np.vstack([mapping,mapping[cuff]])
    correction=np.vstack([correction,correction[cuff]]);drives=np.r_[drives,drives[cuff]]
    coords=np.r_[coords,np.zeros(len(cuff))]
    for first,second in boundaries:
        polygons.extend([[second,first,first+len(cuff)],[second,first+len(cuff),second+len(cuff)]])
    faces=np.vstack([inside,np.array(polygons)])
    used,faces=np.unique(faces,return_inverse=True)
    uv=np.column_stack([np.clip(coords[used]*20,0,1),np.zeros(len(used))])
    model.add(shirt[used],uv,np.repeat(faces.reshape(-1,3,1),2,axis=2),mapping[used],4,(0,0,1024),corrective=(correction[used],drives[used]))
    visible=(seam<.018)&(vertical>.995)&((arms>.1)|(vertical>1.34))
    return np.any(visible[corners],axis=1)

class Model:
    def __init__(self,bind):
        self.bind=bind
        self.streams=[];self.indices=[];self.count=0
        self.atlas=Image.new('RGB',(2048,1536),(40,35,32))
        self.detail=Image.new('RGB',self.atlas.size,(128,128,255))

    def add(self,points,tex,triangles,influence,kind,region,image=None,normal=None,ao=None,corrective=None):
        left,top,width=region
        if kind==1: points,tex,triangles,influence=refine(points,tex,triangles,influence)
        corners=triangles[:,:,0]
        normals=surface_normals(points,corners)
        pairs,indices=np.unique(triangles.reshape(-1,2),axis=0,return_inverse=True)
        used,texture_ids=pairs.T
        coords=np.clip(tex[texture_ids]*[1,-1]+[0,1],0,1)
        if image:
            rgba=image.convert('RGBA').resize((width,width),Image.Resampling.LANCZOS)
            pixels=np.asarray(rgba.convert('RGB'),dtype=float)
            if kind==1: pixels[:430]=204
            if ao: pixels*=(.5+.5*np.asarray(ao.convert('L').resize((width,width)))[:,:,None]/255)
            if kind==3: pixels*=.36
            self.atlas.paste(Image.fromarray(np.uint8(pixels)),(left,top))
            if normal: detail=normal.convert('RGB').resize((width,width))
            else:detail=Image.new('RGB',(width,width),(128,128,255))
            self.detail.paste(Image.merge('RGB',(detail.getchannel(0),detail.getchannel(1),rgba.getchannel(3))),(left,top))
        if isinstance(influence,int): influence=np.tile(np.eye(skin_count)[influence],(len(points),1))
        influence=influence/np.maximum(1e-6,influence.sum(axis=1,keepdims=True))
        tension=np.zeros(len(points))
        if kind in [0,1,4]:
            for side,offset in [(5,0),(11,-36)]:
                shoulder,elbow,wrist=self.bind[side:side+3]
                axis=elbow-shoulder
                along=(points-shoulder)@axis/(axis@axis)
                forward=normalize(wrist-elbow-normalize(axis)*(normalize(axis)@(wrist-elbow)))
                face=np.clip(normals@forward,0,1)
                upper=influence[:,105+offset:110+offset].sum(axis=1)
                tension+=upper*(.002+.0075*face)*np.exp(-((along-.57)/.235)**2)
                lower=wrist-elbow
                length=(points-elbow)@lower/(lower@lower)
                tension+=influence[:,101+offset:105+offset].sum(axis=1)*.0025*np.exp(-((length-.34)/.24)**2)
        if corrective is not None:
            delta,driver=corrective
        else:
            delta=np.zeros_like(points);driver=np.zeros(len(points))
        normal_delta=surface_normals(points+normals*tension[:,None]+delta,corners)-normals
        influence=influence[used]
        dominant=np.argsort(-influence,axis=1)[:,:4]
        values=np.take_along_axis(influence,dominant,axis=1)
        values[:,0]+=1e-6
        values=np.round(values/np.sum(values,axis=1,keepdims=True)*255).astype(int)
        values[:,0]+=255-values.sum(axis=1)
        stream=np.zeros(len(used),dtype=[('pos','<3f'),('norm','<3f'),('color','3u1'),('kind','u1'),('bones','4u1'),('mix','4u1'),('uv','<2u2'),('flex','4i1'),('pose','4i1')])
        stream['pos']=points[used];stream['norm']=normals[used];stream['color']=255
        if kind in [0,1,4]:
            unique=np.unique(used)
            distances,neighbors=cKDTree(points[unique]).query(points[used],k=32,distance_upper_bound=.065)
            directions=points[unique[np.minimum(neighbors,len(unique)-1)]]-points[used,None,:]
            occlusion=np.maximum(0,np.sum(normalize(directions)*normals[used,None,:],axis=2)-.05)
            ambient=np.mean(occlusion*np.exp(-distances*12),axis=1)
            stream['color'][:]=np.uint8((np.clip(1-ambient*2.5,.45,1)*255)[:,None])
        stream['flex'][:,:3]=np.clip(normal_delta[used]*127,-127,127).round()
        stream['flex'][:,3]=np.clip(tension[used]*5000,0,127).round()
        stream['pose'][:,:3]=np.clip(delta[used]*5000,-127,127).round()
        stream['pose'][:,3]=driver[used]*60
        stream['kind']=kind;stream['bones']=dominant;stream['mix']=values
        stream['uv']=np.uint16(((coords*(width-2)+[left+1,top+1])/[2048,1536])*65535)
        self.streams.append(stream);self.indices.append(indices.ravel()+self.count);self.count+=len(used)

    def save(self,name,bind):
        indices=np.concatenate(self.indices)
        assert indices.max()<self.count and len(bind)==499
        with (output/(name+'.mesh')).open('wb') as file:
            file.write(struct.pack('<II',self.count,indices.size));file.write(np.array(bind,'<f4').tobytes())
            file.write(np.concatenate(self.streams).tobytes());file.write(np.array(indices,'<u4').tobytes())
        print(name,self.count,indices.size//3)
        self.atlas.save(output/(name+'.jpg'),quality=94)
        self.detail.save(output/(name+'_detail.jpg'),quality=90,subsampling=0)

def athlete(heavy,grip,correction):
    muscle=morph('universal-male-young-maxmuscle-averageweight')
    mass=morph('universal-male-young-maxmuscle-maxweight')
    first=morph('asian-male-young');second=morph('caucasian-male-young');third=morph('african-male-young')
    points=base+(first+second+third)/3+(muscle*1.04 if not heavy else muscle*.85+mass*.27)
    strength=.81 if heavy else .74
    for side in ('l','r'):
        for target,amount in [('upperarm-muscle',1.08),('upperarm-shoulder-muscle',.52),('lowerarm-muscle',.82),('upperleg-muscle',.61),('lowerleg-muscle',.32),('hand-scale',.56)]:
            points+=morph(side+'-'+target+'-incr')*strength*amount
    points+=strength*(morph('torso-muscle-pectoral-incr')*.55+morph('torso-muscle-dorsi-incr')*.58+morph('torso-vshape-incr')*.63)
    points[:,1]-=np.min(points[body,1]);points*=(1.89 if heavy else 1.77)/np.max(points[body,1]);points[:,0]*=1.035 if heavy else 1.005
    def joint(name,end='head'):
        return points[rig['joints'][rig['bones'][name][end]]].mean(axis=0)
    bind=np.array([joint(name) for name in joint_names])
    for elbow in (6,12): bind[elbow]+=.079*(bind[elbow+1]-bind[elbow])
    skin,weights,header,delta,driver=build_body(heavy,grip,correction)
    target=header[:17]
    model=Model(target)
    anchors=[0,1,2,5,6,7,8,9,10,11,12,13,14,15,16]
    adjustment=target[anchors]-bind[anchors]
    adjustment[2]=[0,.003,-.022]
    adjustment[6]=adjustment[12]=[0,0,-.005]
    warp=RBFInterpolator(bind[anchors],adjustment,smoothing=.002)
    tree=cKDTree(skin)
    for kind,name,region in [(1,'clothes/male_casualsuit06',(1024,0,1024)),(2,'clothes/shoes0'+('3' if heavy else '5'),(0,1024,512)),(3,'hair/short0'+('2' if heavy else '1'),(512,1024,512))]:
        cloth,coords,triangles,_=proxy(name,points)
        prefix=name+'/'+name.split('/')[1]
        diffuse=texture(prefix+'_diffuse.png')
        detail=texture(prefix+'_normal.png') if prefix+'_normal.png' in bundle.namelist() else None
        ambient=texture(prefix+'_ao.png') if prefix+'_ao.png' in bundle.namelist() else None
        if kind==1:
            triangles=triangles[np.all(coords[triangles[:,:,1],1]<.58,axis=1)]
            cloth+=warp(cloth)
            width=.11+.04*heavy
            cloth[:,0]+=width*(cloth[:,0]-np.sign(cloth[:,0])*np.interp(cloth[:,1],target[[10,9,8],1],target[[10,9,8],0]))
            cloth[:,2]+=(cloth[:,2]+.02)*(.16+.12*smooth(.3,.9,cloth[:,1]))
            belt=smooth(.87,1.04,cloth[:,1]*.924/target[0,1])
            cloth[:,[0,2]]*=1-.14*belt[:,None]
            distances,neighbors=tree.query(cloth,k=14)
            interpolation=1/np.maximum(.008,distances)**2
            influence=np.einsum('ij,ijk->ik',interpolation,weights[neighbors])
            influence/=np.maximum(1e-6,influence.sum(axis=1,keepdims=True))
            connections=triangles[:,:,0].ravel()
            for iteration in range(3):
                filtered=np.zeros_like(influence)
                adjacent=influence[triangles[:,:,0]].mean(axis=1)
                np.add.at(filtered,connections,np.repeat(adjacent,3,axis=0))
                influence=.35*influence+.65*filtered/np.maximum(1e-6,filtered.sum(axis=1,keepdims=True))
            influence*=1-belt[:,None];influence[:,1]+=belt
        elif kind==2:
            cloth[:,1]-=cloth[:,1].min()
            triangles=triangles[np.all(cloth[triangles[:,:,0],1]<(.15 if heavy else .118),axis=1)]
            for side,sign in [(10,1),(16,-1)]:
                cloth[cloth[:,0]*sign>0]+=(target[side]-bind[side])*[1,0,1]
                shoe=cloth[np.unique(triangles[:,:,0])]
                local=shoe[shoe[:,0]*sign>0]-target[side]
                support=hull_samples(local)
                support[0]=local[local[:,1].argmin()]
                header=np.vstack([header,support])
            influence=np.eye(skin_count)[np.where(cloth[:,0]>0,5,21)]
        else:
            eyes=(joint('eye.L')+joint('eye.R'))*.5
            cloth=(cloth-eyes)*[1.04,1.04,1.035]+target[4]+header[17]
            influence=113
        model.add(cloth,coords,triangles,influence,kind,region,diffuse,detail,ambient)
    triangles=np.stack([surface['faces'],surface['texcoord_faces']],axis=2)
    visible=triangles[tailor(model,skin,weights,delta,driver,target,heavy)]
    tone=Image.new('RGB',(1024,1024),(176,126,101))
    model.add(skin,surface['texcoords'],visible,weights,0,(0,0,1024),tone,corrective=(delta,driver))
    model.save('rook' if heavy else 'kai',header)

if __name__=='__main__':
    grip=finger_pose()
    correction=corrections(grip)
    for heavy in [False,True]: athlete(heavy,grip,correction)
