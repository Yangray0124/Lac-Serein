"""Convert the two static CC0 scans, place cliffs, talus and waterline stones."""
import json
import struct
import sys
from pathlib import Path
import numpy as np
from scipy.spatial import cKDTree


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
    if name=="rock_face_01":
        # Tilt the scan toward the steep wall. Fold the ragged boundary back
        # into the slope so it cannot show a paper-thin lip against the sky.
        angle=.64
        c,s=np.cos(angle),np.sin(angle)
        tilt=np.array([[1,0,0],[0,c,s],[0,-s,c]])
        p=((p-[.32,1.65,-1.86])@tilt).astype("<f4")
        n=(n@tilt).astype("<f4")
        radii=np.array([2.37,2.22])
        r=np.linalg.norm(p[:,:2]/radii,axis=1)
        fold=np.clip((r-.52)/.48,0,1)
        p[:,2]+=.13-1.55*fold**2
        # Inverse-transpose of the edge deformation, preserving scan detail.
        deriv=3.1*fold*(r<1)/(.48*np.maximum(r,1e-5))
        n[:,:2]+=n[:,2:3]*deriv[:,None]*p[:,:2]/radii**2
        n/=np.linalg.norm(n,axis=1)[:,None]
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
    for name in ("rock_face_01","boulder_01"):
        convert(folder,name)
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
    used: set[tuple[int,int,int]]=set()
    items: list[list[float]]=[]
    for kind,mask,step,limit in [
        (0,(normal[:,1]<.62)&(y>65)&(y<755)&(d<660),64,330),
        (1,(normal[:,1]<.89)&(y>9)&(d<115),14,370),
        (2,(abs(y-.15)<.57)&(d>25),15,310)]:
        for i in np.flatnonzero(mask):
            x,h,z=a[i]
            key=(kind,int(x//step),int(z//step))
            if key in used:
                continue
            s=rng.uniform(3.4,10.5) if kind==0 else rng.uniform(.4,2.25) if kind==1 else rng.uniform(.24,1.28)
            reach=(5 if kind==0 else 1.4)*s
            if d[i]<reach+10 or clear[i]<reach+16:
                continue
            used.add(key)
            angle=np.arctan2(normal[i,0],normal[i,2])+rng.uniform(-.12,.12) if kind==0 else rng.uniform(-3.14,3.14)
            items.append([x,h,z,angle,s,float(kind),0.])
            limit-=1
            if not limit:
                break
    out=np.array(items,dtype="<f4")
    # Fit a tangent plane over each rock's footprint. A single triangle
    # normal captures tiny bumps and can leave a whole overhang exposed.
    surface=cKDTree(pos[:,::2])
    for row in out:
        if row[5]!=0:
            continue
        region=surface.query_ball_point(row[[0,2]],r=1.85*row[4])
        local=pos[region]-row[:3]
        if len(local)<5:
            raise ValueError("Missing cliff neighbours")
        _,_,basis=np.linalg.svd(local-local.mean(0),full_matrices=False)
        nx,ny,nz=basis[-1]
        if nx*np.sin(row[3])+nz*np.cos(row[3])<0:
            nx,ny,nz=-nx,-ny,-nz
        row[3]=np.arctan2(nx,nz)
        row[6]=-np.arcsin(np.clip(ny,0,.94))
    assert np.isfinite(out).all() and set(out[:,5])=={0,1,2}
    out.tofile(folder/"Crags.bin")
    print("Crags, talus, shore", np.bincount(out[:,5].astype(int)))


if __name__=="__main__":
    generate(Path(sys.argv[1]))
