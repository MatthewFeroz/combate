from pathlib import Path
import struct
import sys


def envelope(path):
    data=Path(path).read_bytes()
    count,indices=struct.unpack_from('<II',data)
    start=8+499*12
    assert len(data)==start+count*48+indices*4
    cells={}
    for index in range(count):
        offset=start+index*48
        kind=data[offset+27]
        if kind not in (1,2,3,4): continue
        lateral,height,depth=struct.unpack_from('<fff',data,offset)
        if kind==2:
            if height>.16: continue
        elif depth>.055 or height<.33: continue
        step=.016 if kind==1 else .025
        def project(axis,first,second,value):
            key=kind,data[offset+28],axis,int(first//step),int(second//step)
            if key not in cells or cells[key][0]<value: cells[key]=value,offset
        project('back',lateral,height,-depth)
        project('left' if lateral>0 else 'right',height,depth,abs(lateral))
        if kind==1 and height<.65: project('knee',height,depth,-abs(lateral))
        if kind!=3: project('bottom',lateral,depth,-height)
        if kind==4:
            project('oblique',lateral+depth,height,lateral-depth)
            project('reverse',lateral-depth,height,-lateral-depth)
        if kind==3: project('crown',lateral,depth,height)
    for offset in sorted({value[1] for value in cells.values()}):
        values=struct.unpack_from('<6f',data,offset)
        point=[round(value*10000) for value in values[:3]]
        normal=[round(value*127) for value in values[3:]]
        attributes=struct.unpack_from('<8B7x5b',data,offset+28)
        yield point,normal,attributes[:4],attributes[4:8],attributes[8:]


with Path(sys.argv[-1]).open('w') as output:
    for index,path in enumerate(sys.argv[1:-1]):
        print(f'static constexpr SupportPoint surface{index}[]={{',file=output)
        for point in envelope(path):
            groups=['{'+','.join(map(str,group))+'}' for group in point]
            print('    {'+','.join(groups)+'},',file=output)
        print('};',file=output)
