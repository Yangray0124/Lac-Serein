"""Fit pedestrian access, shoreline growth and woodland edges to Lac Serein."""
from pathlib import Path
import sys
import numpy as np
from scipy.spatial import cKDTree
from scipy.ndimage import map_coordinates
from meadow import FLOOR, SPAN, STEP, rasterize
import transit


def bake(folder: Path) -> None:
    rng=np.random.default_rng(9138)
    h=np.fromfile(folder/'AlpineLake.bin','<f4',1024**2,offset=12).reshape(1024,1024)
    def levels(q: np.ndarray) -> np.ndarray:
        return map_coordinates(h,[(2500-q[:,1])*1023/5000,(2500+q[:,0])*1023/5000],order=3)
    road=np.fromfile(folder/'Circuit.bin','<f4').reshape(-1,3)
    houses=np.vstack([np.fromfile(folder/(n+'.bin'),'<f4').reshape(-1,5) for n in ['Houses','Village']])
    count_chalets=(folder/'Houses.bin').stat().st_size//20
    homes=cKDTree(houses[:,:2])
    route=cKDTree(road[:,::2])
    docks=np.fromfile(folder/'Piers.bin','<f4').reshape(-1,5)
    # Variably wide footpaths join nearby sites, without crossing cliffs or water.
    paths: list[np.ndarray]=[]
    # Match Frame::pt and the two centred entrances in Scenery.h.
    def entry(index: int, toward: np.ndarray) -> np.ndarray:
        x,z,_,u,v=houses[index]
        face=np.array([-v,u])
        if face@toward<0:
            face=-face
        j=index-count_chalets
        depth=4.55 if j<0 else 3.94 if j%11==2 else 4.55 if j%3==1 else 3.42
        return houses[index,:2]+face*np.linspace(depth,8.,7)[:,None]

    # Garden fences in Scenery.h: two spans at local v=6.3 with a central gate.
    yards=np.array([row for j,row in enumerate(houses[count_chalets:]) if j%4!=2])
    def fenced(q: np.ndarray) -> bool:
        dx,dz=q[:,0,None]-yards[:,0],q[:,1,None]-yards[:,1]
        across=dx*yards[:,3]+dz*yards[:,4]
        depth=-dx*yards[:,4]+dz*yards[:,3]
        return bool(((abs(depth-6.3)<.3)&(abs(across)>1.6)&(abs(across)<7)).any())

    for i,row in enumerate(houses):
        a=row[:2]
        d,k=route.query(a)
        options=[(d,road[k,::2],-1)]
        for j in homes.query(a,k=6)[1][1:]:
            if j<i:
                options.append((np.linalg.norm(a-houses[j,:2]),houses[j,:2],int(j)))
        for distance,b,end in sorted(options,key=lambda item:item[0]):
            if distance>155:
                continue
            f=(b-a)/distance
            normal=np.array([-f[1],f[0]])
            t=np.linspace(0,1,int(distance)+1)[:,None]
            left=entry(i,f)
            right=entry(end,-f)[::-1] if end>=0 else (b-7.3*f)[None,:]
            join=left[-1]*(1-t)+right[0]*t+normal*np.sin(t*np.pi)*rng.uniform(-2.3,2.3)
            if homes.query(join)[0].min()<7.7 or np.linalg.norm(join[0]-join[-1])<5:
                continue
            mid=np.vstack((left,join[1:-1],right))
            for _ in range(3):
                mid[1:-1]=.5*mid[1:-1]+.25*(mid[:-2]+mid[2:])
            normals=np.gradient(mid,axis=0)[:,::-1]*[-1,1]
            normals/=np.linalg.norm(normals,axis=1)[:,None]
            pair=mid[:,None,:]+normals[:,None,:]*np.array([-1,1])[None,:,None]*rng.uniform(.79,1.01)
            if route.query(pair.reshape(-1,2))[0].min()<6.85:
                continue
            t=np.linspace(0,1,4)[:,None,None,None]
            if fenced((pair[None,:-1]*(1-t)+pair[None,1:]*t).reshape(-1,2)) or fenced(pair.mean(1)):
                continue
            y=levels(pair.reshape(-1,2)).reshape(-1,2)
            if y.min()<1.0 or abs(np.diff(y,axis=0)).max()>.33 or abs(y[:,1]-y[:,0]).max()>.56:
                continue
            path=np.concatenate((pair[:,:,:1],y[:,:,None]+.092,pair[:,:,1:]),axis=2)
            paths.append(np.concatenate((path[:-1],path[1:]),axis=1))
            break
    with (folder/'Land.tri').open('rb') as f:
        f.seek(4)
        count,size=map(int,np.fromfile(f,'<u4',2))
        f.seek(16)
        pos=np.fromfile(f,'<f4',count*3).reshape(-1,3)
        colors=np.fromfile(f,'u1',count*4).reshape(-1,4)
        faces=np.fromfile(f,'<u4',size).reshape(-1,3)
    # Paths were chosen on the coarse height map. Lay them on the final triangles, or they float beside the road.
    slabs=np.vstack(paths).reshape(-1,3)
    beside=cKDTree(slabs[:,::2]).query(pos[:,::2],distance_upper_bound=9,workers=4)[0]<9
    height,_,_=rasterize(pos,colors,faces[beside[faces].any(1)])
    level=map_coordinates(height.reshape(int(SPAN/STEP),-1),(slabs[:,[2,0]].T+SPAN/2)/STEP-.5,order=1)
    assert level.min()>FLOOR+4
    print('Footpaths',len(paths),'height corrected by up to %.2f m'%abs(level+.092-slabs[:,1]).max())
    slabs[:,1]=level+.055
    slabs.reshape(-1,12).astype('<f4').tofile(folder/'Paths.bin')
    patches: list[np.ndarray]=[]
    for kind,mask,cap in [
        (0,(pos[:,1]>-.25)&(pos[:,1]<.6),2500),
        (1,(pos[:,1]>2)&(pos[:,1]<160),2400),
        (2,(pos[:,1]>2)&(pos[:,1]<110),920),
        (3,(pos[:,1]>2)&(pos[:,1]<100),2800),
        (4,(pos[:,1]>-.47)&(pos[:,1]<.1),80)]:
        pool=pos[mask]
        sample=pool[rng.choice(len(pool),min(len(pool),240000),replace=False)]
        q=sample[:,::2]
        d=route.query(q)[0]
        ok=(homes.query(q)[0]>12)&(cKDTree(docks[:,:2]).query(q)[0]>13)
        if kind in (0,4):
            ok &= (d>24)&(np.sin(q[:,0]/21)+np.cos(q[:,1]/31)>.17)
        elif kind==3:
            ok &= (d>7.4)&(d<11.5)
        else:
            ok &= (d>16)&(d<95)&(np.sin(q[:,0]/25)+np.cos(q[:,1]/13)>0)
        roots=sample[ok][:cap]
        rows=np.column_stack((roots,np.full(len(roots),kind),rng.uniform(0,6.28,len(roots)),rng.uniform(.62,1.36,len(roots))))
        # Ferns now come from shrubs.py. Drawing their numbers keeps the other placements unchanged.
        if kind!=1:
            patches.append(rows)
    out=np.vstack(patches)
    out=out[~transit.blocked(out[:,[0,2]].astype(float),road,1)]
    assert np.isfinite(out).all()
    print('Reeds, none, deadwood, scree, driftwood',np.bincount(out[:,3].astype(int)))
    out.astype('<f4').tofile(folder/'Habitat.bin')


if __name__=='__main__':
    bake(Path(sys.argv[1]))
