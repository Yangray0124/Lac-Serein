from pathlib import Path
import numpy as np
import struct

def validate(path: Path) -> None:
    with path.open("rb") as f:
        sig,n,m,span = struct.unpack("<4sIIf", f.read(16))
        assert sig==b"TRI1" and span==5000
        p=np.fromfile(f,"<f4",n*3).reshape(-1,3)
        f.seek(n*4,1)
        t=np.fromfile(f,"<u4",m).reshape(-1,3)
    assert t.max()<n and p[:,1].max()==1000 and np.isfinite(p).all()
    for batch in np.array_split(t,32):
        a,b,c=p[batch].transpose(1,0,2)
        assert np.all(np.cross(c-a,b-a)[:,1]>0)
    edges=np.empty((3,len(t)),np.uint64)
    for i in range(3):
        a,b=t[:,i],t[:,(i+1)%3]
        edges[i]=np.minimum(a,b).astype(np.uint64)*n+np.maximum(a,b)
    edge,counts=np.unique(edges,return_counts=True)
    assert counts.max()==2
    outer=edge[counts==1]
    ends=p[np.stack((outer//n,outer%n),axis=1)][:,:,[0,2]]
    assert (((abs(ends[:,0])==span/2)&(ends[:,0]==ends[:,1])).any(axis=1)).all()
    assert n-len(edge)+len(t)==1
    print(n,len(t),len(outer),p[:,1].max(),"OK")
    near=p[np.hypot(p[:,0]+222,p[:,2]+936.5)<1.3]
    if len(near): print("shore elevation",near[:,1].min(),near[:,1].max())

if __name__=="__main__":
    validate(Path(__file__).resolve().parents[1]/"Build/Lake271/Land.tri")

