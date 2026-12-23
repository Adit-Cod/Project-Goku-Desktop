"""Bake indexed mesh animation clips. The app projects, shades and draws these at runtime."""
import struct
from pathlib import Path
import numpy as np
from scene import draw

clips=[('run',20),('sprint',20),('brace',8),('burst',10),('release',4),
       ('stretch',20),('pushup',12),('look',9),('salute',16),
       ('box',45),('meditate',31),('gather',19),('fire',21),('recover',12)]
out=Path(__file__).resolve().parents[2]/'assets'/'adult.mesh'
temp=out.with_suffix('.tmp')
with temp.open('wb') as file:
    file.write(b'GOK4')
    for action,count in clips:
        for i in range(count):
            phase=i/(count if action in ('run','sprint','pushup') else count-1)
            rows,idx=draw(action,phase)
            assert len(rows)<=16000 and idx.max()<len(rows)
            colors=np.rint(rows[:,6:]*255).astype('u1').tobytes()
            if i==0:
                topology=idx
                materials=colors
                print(action,len(rows),'vertices',len(idx)//3,'triangles')
                file.write(struct.pack('<III',count,len(rows),len(idx)))
                file.write(idx.astype('<u2').tobytes())
                file.write(colors)
            assert np.array_equal(idx,topology) and materials==colors
            xyz=np.rint(rows[:,:3]*5000)
            assert np.max(np.abs(xyz))<32767
            normals=rows[:,3:6]
            normals/=np.maximum(np.linalg.norm(normals,axis=1,keepdims=True),1e-8)
            data=np.zeros(len(rows),dtype=[('xyz','<i2',3),('norm','i1',3),('pad','u1')])
            data['xyz']=xyz
            data['norm']=np.rint(normals*127)
            file.write(data.tobytes())
temp.replace(out)
print(out,out.stat().st_size)
