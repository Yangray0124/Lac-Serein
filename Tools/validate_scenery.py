"""Geometric checks for the route, viewpoints and new scenery."""
from pathlib import Path
import numpy as np
from scipy.ndimage import map_coordinates
from scipy.spatial import cKDTree


def check_walks(folder: Path, data: np.ndarray) -> None:
    cabins, village = (np.fromfile(folder/(name+".bin"),"<f4").reshape(-1,5)
                        for name in ("Houses","Village"))
    buildings=np.vstack((cabins,village))
    edges=data.reshape(-1,2,2,3)[:,:,:,[0,2]]
    starts=np.r_[True,np.any(edges[1:,0]!=edges[:-1,1],axis=(1,2))]
    ends=np.r_[starts[1:],True]
    doors=edges[starts,0].mean(1)
    points=edges[ends,1].mean(1)
    sites=cKDTree(buildings[:,:2])
    doors=np.vstack((doors,points[sites.query(points)[0]<5]))
    distance,index=sites.query(doors)
    sideways=((doors-buildings[index,:2])*buildings[index,3:]).sum(1)
    assert distance.min()>3.35 and distance.max()<4.6
    assert np.abs(sideways).max()<.01
    # Timber fence is split into two spans with a central gate at local v=6.3.
    samples=np.vstack((edges.reshape(-1,2),edges.mean(2).reshape(-1,2)))
    hits=0
    for j,(x,z,_,u,v) in enumerate(village):
        if j%4==2:
            continue
        local=(samples-[x,z])@np.array([[u,-v],[v,u]])
        hits+=np.count_nonzero((abs(local[:,1]-6.3)<.16)&(abs(local[:,0])>1.7)&(abs(local[:,0])<6.9))
    print("Walks",starts.sum(),"entrances",len(doors),"max lateral error",np.abs(sideways).max(),"fence hits",hits)
    assert not hits


def validate(folder: Path) -> None:
    road=np.fromfile(folder/"Circuit.bin","<f4").reshape(-1,3)
    arc=np.r_[0,np.cumsum(np.linalg.norm(np.diff(road[:,::2],axis=0),axis=1))]
    sample=cKDTree(road[:,::2])
    t=np.roll(road,-1,axis=0)-np.roll(road,1,axis=0)
    right=t[:,[2,0]]*[1,-1]
    right/=np.linalg.norm(right,axis=1)[:,None]
    terrain=np.fromfile(folder/"AlpineLake.bin","<f4",1024**2,offset=12).reshape(1024,1024)
    def height(x: np.ndarray,z: np.ndarray) -> np.ndarray:
        return map_coordinates(terrain,[(2500-z)*1023/5000,(x+2500)*1023/5000],order=3)

    for stem,offset,half_w,half_d in [([900,8970],16.27,21,9.5),([535,2170,4495,6920,8370],9.6,3,1.86),
                                      ([980,2405,6130,7735,9130],-10.65,8,3.5)]:
        for metres in stem:
            i=np.searchsorted(arc,metres)
            x,z=right[i]
            corners=np.array([road[i,::2]+[x*(offset+v)+z*u,z*(offset+v)-x*u]
                              for u in (-half_w,0,half_w) for v in (-half_d,0,half_d)])
            assert sample.query(corners)[0].min()>6.1
            diff=height(*corners.T)-road[i,1]
            print("Platform",metres,"ground relative to deck",diff.min().round(2),diff.max().round(2))
    tunnel=(arc>=3840)&(arc<4070)
    for s in (-1,1):
        assert sample.query(road[tunnel,::2]+s*7.09*right[tunnel])[0].min()>7
    assert np.max(np.abs(np.diff(road[tunnel,1])))<.1
    print("Gallery",np.count_nonzero(tunnel),"sections, light clearance > 6m")

    for name,width in [("Paths",12),("Habitat",6),("Crags",7)]:
        data=np.fromfile(folder/(name+".bin"),"<f4").reshape(-1,width)
        assert len(data) and np.isfinite(data).all()
        if name=="Paths":
            d=sample.query(data.reshape(-1,3)[:,::2])[0]
            check_walks(folder,data)
        elif name=="Habitat":
            d=sample.query(data[:,[0,2]])[0]
        else:
            assert np.all((data[:,6]>=-np.pi/2)&(data[:,6]<=0))
            assert np.all(np.isin(data[:,5],[0,1,2]))
            d=sample.query(data[:,[0,2]])[0]-1.4*data[:,4]
        print(name,len(data),"minimum centre clearance",d.min())
        assert d.min()>6.75
    a=np.linspace(0,2*np.pi,1025)
    for offset in (-7,0,7):
        assert height(348*np.sin(a)+offset,171*np.cos(a)-187+offset).max()<-1
    t=np.linspace(.03,.97,513)
    u=6*t%1
    cabin=31+306*t-18*u*(1-u)-4.26
    print("Cabin minimum ground clearance",np.min(cabin-height(1550+600*t,np.full_like(t,-303))))
    assert np.all(cabin>height(1550+600*t,np.full_like(t,-303)))
    rail=np.c_[-2008.744+94.088*t,-204.586-272.197*t]
    assert sample.query(rail)[0].min()>30
    # Tower and station bases must stay buried, and both viaduct ends must meet rock.
    t=np.arange(7)/6
    foot=31+306*t-126
    foot[[0,-1]]+=58
    x=1550+600*t
    buried=np.min([height(x+i,np.full_like(x,-300+j)) for i in (-1,1) for j in (-1,1)],axis=0)-foot
    print("Lift bases below ground",buried.round(1))
    assert np.all(buried>0)
    ends=np.array([[-2008.744-3*94.088/288,-204.586+3*272.197/288],[-1914.656+3*94.088/288,-476.783-3*272.197/288]])
    ends=height(ends[:,0],ends[:,1])
    print("Viaduct abutments",ends.round(1))
    assert np.all((ends>134)&(ends<156))
    print("Ferry, lift, railway OK")


if __name__=="__main__":
    validate(Path(__file__).resolve().parents[1]/"Build/Serein")
