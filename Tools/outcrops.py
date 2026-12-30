"""Convert the static CC0 boulder scan, place fallen blocks, verge rocks and waterline stones."""
import json
import struct
import sys
from pathlib import Path
import numpy as np
from scipy.spatial import cKDTree
import transit


def convert(folder: Path, name: str) -> None:
    root = Path(__file__).resolve().parents[1]/"Assets/Serein"
    doc = json.loads((root/(name+"_1k.gltf")).read_text(encoding="utf8"))
    buf = (root/(name+".bin")).read_bytes()
    data: list[np.ndarray] = []
    for acc in doc["accessors"]:
        view = doc["bufferViews"][acc["bufferView"]]
        channels = {"VEC3":3, "VEC2":2, "SCALAR":1}[acc["type"]]
        dtype = {5126:"<f4", 5123:"<u2", 5125:"<u4"}[acc["componentType"]]
        if "byteStride" in view or acc.get("byteOffset", 0):
            raise ValueError("Unsupported scan layout")
        data.append(np.frombuffer(buf, dtype, channels*acc["count"], view.get("byteOffset",0)).reshape(-1,channels))
    p, n, uv, indices = data
    faces = indices.reshape(-1,3)
    assert p.shape == n.shape and len(p)==len(uv) and faces.max()<len(p)
    # Clockwise triangles in the local Y-up world.
    a,b,c=p[faces].transpose(1,0,2)
    if np.sum(np.cross(c-a,b-a)*n[faces[:,0]])<0:
        faces=faces[:,::-1]
    with (folder/(name+".mesh")).open("wb") as dst:
        dst.write(struct.pack("<II", len(p), faces.size))
        for item in (p,n,uv):
            item.tofile(dst)
        faces.astype("<u4").tofile(dst)


def generate(folder: Path) -> None:
    convert(folder,"boulder_01")
    rng=np.random.default_rng(2378)
    road=np.fromfile(folder/"Circuit.bin","<f4").reshape(-1,3)
    centre=cKDTree(road[:,::2])
    sites=np.vstack([np.fromfile(folder/(x+".bin"),"<f4").reshape(-1,5)[:,:2] for x in ("Houses","Village","Piers")])
    avoid=cKDTree(sites)
    with (folder/"Land.tri").open("rb") as f:
        _,count,size,_=struct.unpack("<4sIIf",f.read(16))
        pos=np.fromfile(f,"<f4",count*3).reshape(-1,3)
        f.seek(count*4,1)
        ids=np.fromfile(f,"<u4",size).reshape(-1,3)
    selected=ids[rng.integers(len(ids),size=180000)]
    a,b,c=pos[selected].transpose(1,0,2)
    normal=np.cross(c-a,b-a)
    normal/=np.linalg.norm(normal,axis=1)[:,None]
    d=centre.query(a[:,::2])[0]
    clear=avoid.query(a[:,::2])[0]
    y=a[:,1]
    # Scree mask from Tools/massif.py. Blocks belong where the walls shed them.
    grid=np.fromfile(folder/"Relief.bin","u1").reshape(2,1024,1024)[1]
    cell=np.rint(np.stack([2500-a[:,2],a[:,0]+2500])*1023/5000).astype(int).clip(0,1023)
    scree=grid[cell[0],cell[1]]>105
    used: set[tuple[int,int,int]]=set()
    items: list[list[float]]=[]
    for kind,mask,step,limit in [
        (0,scree&(normal[:,1]>.58)&(y>30)&(y<620)&(d<560),11,420),
        (1,(normal[:,1]<.93)&(normal[:,1]>.78)&(y>9)&(d<115),14,370),
        (2,(abs(y-.15)<.57)&(d>25),15,310)]:
        for i in np.flatnonzero(mask):
            x,h,z=a[i]
            key=(kind,int(x//step),int(z//step))
            if key in used:
                continue
            s=.8+3.6*rng.random()**2.4 if kind==0 else rng.uniform(.4,2.25) if kind==1 else rng.uniform(.24,1.28)
            reach=1.4*s
            if d[i]<reach+10 or clear[i]<reach+16:
                continue
            used.add(key)
            angle=rng.uniform(-3.14,3.14)
            items.append([x,h,z,angle,s,float(kind),float(rng.uniform(-.5,0))])
            limit-=1
            if not limit:
                break
    out=np.array(items,dtype="<f4")
    out=out[~transit.blocked(out[:,[0,2]].astype(float),road,3)]
    assert np.isfinite(out).all() and set(out[:,5])=={0,1,2}
    out.tofile(folder/"Crags.bin")
    print("Crags, talus, shore", np.bincount(out[:,5].astype(int)))


if __name__=="__main__":
    generate(Path(sys.argv[1]))
