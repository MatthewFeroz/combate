from pathlib import Path
import numpy as np
from scipy.spatial.transform import Rotation
from scipy.optimize import least_squares

source=Path('.build/source')
rig=np.load(source/'rig.npz')
surface=np.load(source/'lod0.npz')
inverse=rig['inverse_bind_pose']
rest=Rotation.from_quat(inverse[:,3:7]).inv()
centers=rest.apply(-inverse[:,:3])*.01
parents=rig['joint_parents']
names=list(rig['parameter_names'])
landmarks=[1,36,37,110,113,75,76,78,2,3,4,39,40,42,18,19,20]
skin_count=115

def normalize(vector):
    return vector/np.maximum(1e-10,np.linalg.norm(vector,axis=-1,keepdims=True))

def smooth(low,high,value):
    amount=np.clip((value-low)/(high-low),0,1)
    return amount*amount*(3-2*amount)

def parameters(values):
    controls=np.zeros(len(names))
    for name,value in values.items(): controls[names.index(name)]=value
    return (rig['parameter_transform']@controls).reshape(-1,7)[:,3:6]

def finger_pose():
    curl={}
    for digit,angle in [('index',1.53),('middle',1.58),('ring',1.61),('pinky',1.65)]:
        for part,amount in enumerate([angle,1.73,1.19]): curl[digit+str(part+1)+'_rz']=amount
    basis=rest[78].as_matrix()
    forward=normalize(centers[88]-centers[78]); palm=basis[:,1]
    lateral=normalize(np.cross(palm,forward))
    key=['thumb0_ry','thumb0_rz','thumb1_rx','thumb1_ry','thumb1_rz','thumb2_rz','thumb3_rz']
    initial=np.array([.38,.28,.1,.15,.61,.60,.72])
    def residual(controls):
        angles=np.array([[0,controls[0],controls[1]],controls[2:5],[0,0,controls[5]],[0,0,controls[6]]])
        bend=rest[96:100]*Rotation.from_euler('xyz',angles)*rest[96:100].inv()
        origin=centers[96]; twist=Rotation.identity();errors=[]
        for part,goal in enumerate([(23,25,29),(49,44,33),(66,61,20),(71,62,-2)]):
            twist=twist*bend[part]
            origin=origin+twist.apply(centers[97+part]-centers[96+part])
            local=(origin-centers[78])@np.stack([forward,palm,lateral],axis=1)
            errors.extend(local*1000-goal)
        return np.r_[errors,(controls-initial)*7]
    fitted=least_squares(residual,initial,bounds=([-1,-1,-.5,-.5,-.2,-.3,-.3],[1,1,.5,.5,1,1.57,1.57]))
    curl.update(zip(key,fitted.x))
    return parameters({side+'_'+key:value for side in ['l','r'] for key,value in curl.items()})

def pose_offsets(angles):
    rotations=Rotation.from_euler('xyz',angles[2:]).as_matrix()-np.eye(3)
    features=rotations[:,:,:2].transpose(0,2,1).reshape(-1)
    rows,columns=rig['0.sparse_indices']
    return np.maximum(0,np.bincount(rows,weights=rig['0.sparse_weight']*features[columns],minlength=3000))

def corrections(grip):
    elbow=parameters({side+'_elbow_bend':1.61 for side in ['l','r']})
    shoulder=parameters({side+'_'+key:angle for side in ['l','r'] for key,angle in [('uparm_rz',.88),('clavicle_rz',.21),('clavicle_ry',.13)]})
    coeff=np.stack([pose_offsets(sample) for sample in [elbow,shoulder,grip]])
    result=np.zeros((3,len(surface['base_shape']),3),dtype=np.float32)
    entry=surface.zip.getinfo('corrective_blendshapes.npy')
    with (source/'lod0.npz').open('rb') as stream:
        stream.seek(entry.header_offset+26)
        filename,extra=np.fromfile(stream,'<u2',2)
        stream.seek(int(filename+extra),1)
        version=np.lib.format.read_magic(stream)
        shape,fortran,dtype=np.lib.format.read_array_header_1_0(stream) if version==(1,0) else np.lib.format.read_array_header_2_0(stream)
        assert not fortran and shape==(3000,len(surface['base_shape']),3) and entry.compress_type==0
        offsets=np.memmap(stream,mode='r',offset=stream.tell(),shape=shape,dtype=dtype)
        for index in np.flatnonzero(coeff.max(axis=0)>1e-6):
            result+=coeff[:,index,None,None]*offsets[index]
    return result*.01

def hull_samples(points):
    index=np.arange(64)
    height=(index+.5)/32-1
    radius=np.sqrt(1-height*height)
    angle=index*np.pi*(3-np.sqrt(5))
    directions=np.stack([np.cos(angle)*radius,height,np.sin(angle)*radius])
    return points[np.argmax(points@directions,axis=0)]

def product(first,second):
    return np.column_stack([first[:,3:]*second[:,:3]+second[:,3:]*first[:,:3]+np.cross(first[:,:3],second[:,:3]),first[:,3]*second[:,3]-(first[:,:3]*second[:,:3]).sum(axis=1)])

def contact_hulls(skin,joints,weights,angles,delta):
    head=skin[(weights[:,113]+weights[:,114]>.78)&(skin[:,1]>joints[113,1]-.022)]
    samples=[hull_samples(head-joints[113])]
    for wrist in [78,42]:
        knuckle=normalize(joints[wrist+10]-joints[wrist])
        mask=(weights[:,wrist:wrist+23].sum(axis=1)>.55)&((skin-joints[wrist])@knuckle>.005)
        centers=skin[mask]+delta[mask]
        orientation=Rotation.identity(skin_count)
        shift=np.zeros((skin_count,3))
        for index in range(wrist+1,wrist+23):
            parent=parents[index]
            orientation[index]=orientation[parent]*Rotation.from_rotvec(angles[index])
            shift[index]=orientation[parent].apply(joints[index])+shift[parent]-orientation[index].apply(joints[index])
        spin=orientation.as_quat()
        dual=product(np.column_stack([shift,np.zeros(skin_count)]),spin)*.5
        bones=np.argsort(-weights[mask],axis=1)[:,:4]
        local=spin[bones]
        shares=np.take_along_axis(weights[mask],bones,axis=1)
        shares[np.einsum('ijk,ik->ij',local,local[:,0,:])<0]*=-1
        rotation=np.einsum('ijk,ij->ik',local,shares)
        magnitude=np.linalg.norm(rotation,axis=1,keepdims=True)
        rotation/=magnitude
        translation=product(np.einsum('ijk,ij->ik',dual[bones],shares)/magnitude,rotation*[-1,-1,-1,1])[:,:3]*2
        closed=Rotation.from_quat(rotation).apply(centers)+translation
        samples.append(hull_samples(closed-joints[wrist]))
    return np.vstack(samples)

def build_body(heavy,grip,correction):
    scale=(1.89 if heavy else 1.77)/1.72643
    skin=surface['base_shape']*.01
    shape=surface['shape_vectors'][:4]
    skin+=np.einsum('i,ijk->jk',[.78 if heavy else -.1,-1.45,-1.45,.40],shape)*.01
    weights=np.zeros((len(skin),skin_count),dtype=np.float32)
    np.add.at(weights,(np.arange(len(skin))[:,None],surface['skin_indices']),surface['skin_weights'])
    joints=centers.copy()
    groups=np.zeros((len(skin),3))
    torso=weights[:,[1,34,35,36,37,38,74]].sum(axis=1)
    waist=torso*(1-smooth(1.08,1.32,skin[:,1]))
    skin[:,0]*=1-waist*.14
    skin[:,2]*=1-waist*(.30 if heavy else .27)
    skin[:,2]-=torso*.023*(1-smooth(1.21,1.40,skin[:,1]))
    for side,offset in [(1,0),(-1,-36)]:
        shoulder,elbow,wrist=joints[np.array([75,76,78])+offset]
        upper=weights[:,105+offset:110+offset].sum(axis=1)
        lower=weights[:,101+offset:105+offset].sum(axis=1)
        fingers=weights[:,77+offset:101+offset].sum(axis=1)
        groups[:,2]+=fingers
        groups[:,1]+=weights[:,74+offset]+upper
        for start,end,mask,bulk in [(shoulder,elbow,upper,.09 if heavy else .05),(elbow,wrist,lower,.075 if heavy else .04)]:
            axis=end-start
            along=(skin-start)@axis/(axis@axis)
            radial=skin-start-along[:,None]*axis
            skin+=radial*(mask*(bulk+.105*np.exp(-((along-.38)/.29)**2)))[:,None]
        groups[:,0]+=lower+upper*smooth(.35,.76,(skin-shoulder)@(elbow-shoulder)/np.linalg.norm(elbow-shoulder)**2)
        expand=.023 if heavy else .012
        shift=np.array([side*expand,0,0])
        skin+=shift*(upper+lower+fingers+.45*weights[:,74+offset])[:,None]
        joints[75+offset:110+offset]+=shift
        palm_scale=1.092 if heavy else 1.063
        skin+=(skin-joints[78+offset])*fingers[:,None]*(palm_scale-1)
        joints[79+offset:101+offset]=joints[78+offset]+(joints[79+offset:101+offset]-joints[78+offset])*palm_scale
    joints*=scale; skin*=scale
    joints[:,1]+=.00056*scale; skin[:,1]+=.00056*scale
    angles=(rest*Rotation.from_euler('xyz',grip)*rest.inv()).as_rotvec()
    palms=[rest[78].as_matrix()[:,1],-rest[42].as_matrix()[:,1]]
    eyes=(joints[122]+joints[124])*.5-joints[113]
    header=np.vstack([joints[landmarks],eyes,*palms,joints[:skin_count],angles[79:101],angles[43:65]])
    region=groups.argmax(axis=1)
    groups[:,1]*=1-np.minimum(1,groups[:,0])
    delta=np.einsum('ij,jik->ik',groups,correction)*scale
    header=np.vstack([header,contact_hulls(skin,joints,weights,angles,delta)])
    return skin,weights,header,delta,region
