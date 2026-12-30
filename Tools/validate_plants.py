import numpy as np
from pathlib import Path
from scipy.spatial import cKDTree

def validate(folder: Path) -> None:
    with (folder/"Meadow.bin").open("rb") as f:
        assert f.read(4)==b"MDW3"
        n=int(np.fromfile(f,"<u4",1)[0])
        step,low=np.fromfile(f,"<f4",2)
        height=np.fromfile(f,"<u2",n*n).reshape(n,n)/64+low
        cover=np.fromfile(f,"u1",4*n*n).reshape(2*n,2*n)
        assert not f.read(1) and abs(n*step-5000)<.01
    # Stones carry the top bit.
    stones=cover>127
    assert .001<stones.mean()<.2
    rows,cols=np.nonzero(cover)
    at=(np.column_stack((cols,rows))+.5)*step/2-2500
    road=np.fromfile(folder/"Circuit.bin","<f4").reshape(-1,3)
    # Tiles reach 0.31 m beyond their sample and the asphalt ends at 6.85 m.
    assert cKDTree(road[:,::2]).query(at,distance_upper_bound=12,workers=4)[0].min()>7.2
    assert height[rows//2,cols//2].min()>1.9
    # Baked heights have to match the triangles on screen. A grid shifted by one cell would miss the
    # corners of gentle slopes by 0.25 m or more. Vertical error grows on steep, broken ground.
    with (folder/"Land.tri").open("rb") as f:
        f.seek(4)
        count=int(np.fromfile(f,"<u4",1)[0])
        f.seek(16)
        pos=np.fromfile(f,"<f4",count*3).reshape(-1,3)
    pos=pos[np.random.default_rng(4).choice(count,200000,replace=False)]
    pos=pos[(abs(pos[:,::2])<2490).all(1)]
    q=(pos[:,::2]+2500)/step-.5
    i=np.floor(q).astype(int)
    f=q-i
    x,z=i.T
    near=(height[z,x]*(1-f[:,0])+height[z,x+1]*f[:,0])*(1-f[:,1])+(height[z+1,x]*(1-f[:,0])+height[z+1,x+1]*f[:,0])*f[:,1]
    gap=abs(near-pos[:,1])
    slope=np.hypot(height[z,x+1]-height[z,x],height[z+1,x]-height[z,x])/step
    grassy=(cover[2*z,2*x]>30)&(cover[2*z,2*x]<128)
    flat,gentle=gap[grassy&(slope<.2)],gap[grassy&(slope>=.2)&(slope<.5)]
    print("Meadow height error, flat 99 percent",np.percentile(flat,99).round(3),"gentle median",np.median(gentle).round(3))
    assert np.percentile(flat,99)<.15 and np.median(gentle)<.05
    trees=np.fromfile(folder/"Fir.bin","<f4").reshape(-1,3)
    assert np.isfinite(trees).all() and (trees[:,1]>5).all()
    for half in np.split(cover,2):
        for part in np.split(half,2,axis=1):
            assert np.count_nonzero(part)>0
    print(len(trees),"trees",np.count_nonzero(cover),"meadow cells OK")

if __name__=="__main__":
    validate(Path(__file__).resolve().parents[1]/"Build/Serein")
