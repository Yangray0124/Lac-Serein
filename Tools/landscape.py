"""Generate anchored vegetation, shore and hamlet placements from the final triangles."""
from pathlib import Path
import sys
import numpy as np
from scipy.spatial import cKDTree
from numpy.typing import NDArray


def landscape(folder: Path) -> None:
    rng=np.random.default_rng(8107)
    road=np.fromfile(folder/'Circuit.bin','<f4').reshape(-1,3)
    homes=np.fromfile(folder/'Houses.bin','<f4').reshape(-1,5)
    center=cKDTree(road[:,[0,2]])
    buildings=cKDTree(homes[:,:2])
    with (folder/'Land.tri').open('rb') as f:
        f.seek(4)
        n,count=map(int,np.fromfile(f,'<u4',2))
        f.read(4)
        pos=np.fromfile(f,'<f4',3*n).reshape(-1,3)
        f.seek(n*4,1)
        faces=np.fromfile(f,'<u4',count).reshape(-1,3)
    x,y,z=pos.T
    d=center.query(pos[:,[0,2]],distance_upper_bound=510,workers=3)[0]
    near=buildings.query(pos[:,[0,2]],distance_upper_bound=360,workers=3)[0]
    ground=cKDTree(pos[:,[0,2]])
    def height(q: NDArray[np.float64]) -> NDArray[np.float32]:
        return pos[ground.query(q)[1],1]
    # Select terrace footprints facing the lake and avoid cliffs and existing buildings.
    cabins: list[list[float]]=[]
    candidates=np.flatnonzero((d>38)&(d<410)&(near>27)&(near<350)&(y>6)&(y<260))
    rng.shuffle(candidates)
    # Favour hamlets around existing homes with occasional outlying farmsteads.
    priority=near[candidates]*rng.uniform(.2,1.4,len(candidates))
    candidates=candidates[np.argsort(priority)]
    for i in candidates[:45000]:
        px,pz=float(x[i]),float(z[i])
        spacing=rng.uniform(26,54)
        if any((px-u)**2+(pz-v)**2<spacing**2 for u,v,*_ in cabins):
            continue
        theta=np.arctan2(-px,pz)+rng.uniform(-.72,.72)
        tx,tz=np.cos(theta),np.sin(theta)
        corners=np.array([[px+j*tx-k*tz,pz+j*tz+k*tx] for j in (-6,0,6) for k in (-5,0,5)])
        levels=height(corners)
        if np.ptp(levels)>1.4:
            continue
        cabins.append([px,pz,float(levels.mean()),tx,tz])
        if len(cabins)>=88:
            break
    np.asarray(cabins,dtype='<f4').tofile(folder/'Village.bin')
    # The pier starts above water and extends 20 m into the main lake.
    piers: list[list[float]]=[]
    idx=np.flatnonzero((y>.45)&(y<.86)&(d>35)&(abs(x)>400)&(near<440))
    rng.shuffle(idx)
    for i in idx[:3500]:
        px,pz=float(x[i]),float(z[i])
        if any((px-u)**2+(pz-v)**2<340**2 for u,v,*_ in piers):
            continue
        direction=np.arctan2(-pz,-px)
        for a in direction+np.array([0,.58,-.58,1.1,-1.1]):
            tx,tz=np.cos(a),np.sin(a)
            q=np.array([[px+j*tx-k*tz,pz+j*tz+k*tx] for j in (6,12,18,24,32) for k in (-3,0,3)])
            if np.max(height(q))<-.22:
                piers.append([px,pz,float(y[i]),tx,tz])
                break
        if len(piers)>=7:
            break
    np.asarray(piers,dtype='<f4').tofile(folder/'Piers.bin')
    print('Village and docks',len(cabins),len(piers))
    if not cabins or not piers:
        raise ValueError('No usable sites')
    building=np.vstack((homes,np.asarray(cabins)))
    keep=cKDTree(building[:,:2])
    # Clustered stands with real openings, not uniform thinning across all slopes.
    from scipy.ndimage import gaussian_filter,map_coordinates
    grove_rng=np.random.default_rng(8021)
    def patch(period: float) -> NDArray[np.float64]:
        cells=int(5000/period)
        return map_coordinates(grove_rng.uniform(-1,1,(cells+4,cells+4)),
            [1+(x+2500)*cells/5000,1+(z+2500)*cells/5000],order=1)
    grove=.57*patch(360)+.28*patch(117)+.15*patch(41)
    stand=(d>53)&(y>18)&(y<760)&(near>16)
    # Closed stands with definite edges. Judge steepness over 25 m, so a single ledge or boulder neither
    # punches a hole in a forest nor grows one lonely tree on a wall.
    heights=np.fromfile(folder/'AlpineLake.bin','<f4',1024**2,offset=12).reshape(1024,1024)
    cell=5000/1023
    gy,gx=np.gradient(gaussian_filter(heights,2.4),cell)
    spot=[(2500-z)/cell,(x+2500)/cell]
    steep=map_coordinates(np.hypot(gx,gy),spot,order=1,mode='nearest')
    def ramp(v: NDArray[np.float64]) -> NDArray[np.float64]:
        u=np.clip(v,0,1)
        return u*u*(3-2*u)
    fertile=(1-ramp((steep-.93)/.36))*(1-ramp((y-500-grove*190)/110))
    wooded=ramp((grove+.56+.25*np.clip((330-y)/240,-1,1))/.30)
    density=.97*ramp((fertile*wooded-.30)/.30)
    # Take a root on the actual triangle. Area weighting removes subdivision bias.
    forest: list[NDArray[np.float32]]=[]
    for start in range(0,len(faces),120000):
        ids=faces[start:start+120000]
        ids=ids[stand[ids[:,0]]]
        a=pos[ids[:,0]]
        b=pos[ids[:,1]]-a
        c=pos[ids[:,2]]-a
        normal=np.cross(c,b)
        area=normal[:,1]*.5
        allowed=normal[:,1]>.55*np.linalg.norm(normal,axis=1)
        rate=area*density[ids[:,0]]*allowed/42
        chosen=grove_rng.random(len(a))<rate
        u,v=grove_rng.random((2,chosen.sum(),1))
        points=a[chosen]+np.sqrt(u)*((1-v)*b[chosen]+v*c[chosen])
        forest.append(points.astype('<f4'))
    roots=np.concatenate(forest)
    flat=roots[:,[0,2]]
    valid=(center.query(flat,workers=3)[0]>53)&(keep.query(flat)[0]>26)&(roots[:,1]>10)
    roots=roots[valid]
    grove_rng.shuffle(roots)
    _,unique=np.unique(np.floor(roots[:,[0,2]]/2.65).astype(int),axis=0,return_index=True)
    roots=roots[np.sort(unique)]
    # Far from the road, drop strays without a grove around them. They read as pasted props.
    trunks=cKDTree(roots[:,[0,2]])
    company=trunks.query(roots[:,[0,2]],k=7,workers=4)[0][:,-1]
    road_gap=center.query(roots[:,[0,2]],workers=4)[0]
    roots=roots[(company<17)|(road_gap<260)]
    print('Forest candidates',len(roots))
    roots=roots[:300000]
    roots.tofile(folder/'Forest.bin')
    # For the closest trees use the same streamed, fully modelled trunks as the verge.
    # Exact barycentric roots on shoulders. Avoid near-vertical cuts and the deck.
    for name,mask,rate,limit in [
        ('Verge',(d<35)&(y>1.4),.88,7.32),
        ('Brush',((d<58)|(y<5))&(y>.45),.018,10.4),
        ('Orchard',(near<230)&(y>3),.003,16)]:
        ids=faces[mask[faces[:,0]]]
        a=pos[ids[:,0]]
        b=pos[ids[:,1]]-a
        c=pos[ids[:,2]]-a
        normal=np.cross(c,b)
        area=.5*normal[:,1]
        use=normal[:,1]>.71*np.linalg.norm(normal,axis=1)
        which=np.repeat(np.arange(len(a)),np.floor(area*rate*use+rng.random(len(area))).astype(int))
        u,v=rng.random((2,len(which),1))
        p=a[which]+np.sqrt(u)*((1-v)*b[which]+v*c[which])
        q=p[:,[0,2]]
        dist=center.query(q,workers=3)[0]
        ok=(p[:,1]>.4)&(dist>limit)&(keep.query(q,workers=3)[0]>10)
        if name=='Verge':
            ok &= (dist<18) | (rng.random(len(p))<.2)
        else:
            ok &= (np.sin(q[:,0]/15)+np.cos(q[:,1]/17)>-.48)
        p[ok].astype('<f4').tofile(folder/(name+'.bin'))
        print(name,ok.sum())
    for name in ('Forest',):
        path=folder/(name+'.bin')
        roots=np.fromfile(path,'<f4').reshape(-1,3)
        print(name,len(roots))


if __name__=='__main__':
    landscape(Path(sys.argv[1]))
