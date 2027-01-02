"""Plant shrubs in groups where they grow in the Alps: forest edges, scree margins, gullies and shores. Ferns fill the shade."""
from pathlib import Path
import sys
import numpy as np
from numpy.typing import NDArray
from scipy.ndimage import gaussian_filter, map_coordinates, uniform_filter
from scipy.spatial import cKDTree
import transit
from meadow import CELLS, FLOOR, SPAN, STEP, smooth

Floats=NDArray[np.float64]
PINE,ROSE,WILLOW,BERRY,FERN=range(5)


def plant(folder: Path) -> None:
    rng=np.random.default_rng(5150)
    with (folder/'Meadow.bin').open('rb') as f:
        f.seek(16)
        height=(np.fromfile(f,'<u2',CELLS*CELLS)/64+FLOOR).reshape(CELLS,CELLS)
        cover=np.fromfile(f,'u1',4*CELLS*CELLS).reshape(2*CELLS,2*CELLS)[::2,::2]
    stones=uniform_filter((cover>127).astype('f4'),13)
    grassy=uniform_filter(((cover>12)&(cover<128)).astype('f4'),5)
    gz,gx=np.gradient(gaussian_filter(height,1.5).astype('f4'),STEP)
    slope=np.hypot(gx,gz)

    def cell(q: Floats) -> tuple[NDArray[np.int64],NDArray[np.int64]]:
        i=np.clip(((q+SPAN/2)/STEP).astype(int),0,CELLS-1)
        return i[:,1],i[:,0]

    road=cKDTree(np.fromfile(folder/'Circuit.bin','<f4').reshape(-1,3)[:,::2])
    trees=cKDTree(np.vstack([np.fromfile(folder/(n+'.bin'),'<f4').reshape(-1,3) for n in ('Forest','Fir')])[:,::2])
    homes=cKDTree(np.vstack([np.fromfile(folder/(n+'.bin'),'<f4').reshape(-1,5) for n in ('Houses','Village')])[:,:2])
    piers=cKDTree(np.fromfile(folder/'Piers.bin','<f4').reshape(-1,5)[:,:2])
    paths=cKDTree(np.fromfile(folder/'Paths.bin','<f4').reshape(-1,4,3)[:,:,::2].mean(1))
    noise=rng.random((130,130))

    q=rng.uniform(-SPAN/2+20,SPAN/2-20,(1500000,2))
    at=cell(q)
    y=height[at]
    away=road.query(q,distance_upper_bound=340,workers=4)[0]
    keep=(y>.7)&(y<520)&(slope[at]<1.05)&((away<330)|(y<5))
    q,y,away=q[keep],y[keep],away[keep]
    at=cell(q)
    trunk=np.minimum(trees.query(q,distance_upper_bound=60,workers=4)[0],60)
    patch=map_coordinates(noise,(q.T+SPAN/2)/SPAN*126+1,order=3)
    edge=smooth(3,6,trunk)*(1-smooth(11,24,trunk))
    rubble=stones[at]
    margin=smooth(.06,.25,rubble)*(1-smooth(.55,.9,rubble))
    shore=(1-smooth(2.5,5.5,y))*(patch>.5)
    steep=smooth(.50,.72,slope[at])*grassy[at]
    # Open pasture is grazed and stays almost empty.
    wish=np.maximum.reduce([.75*edge,margin,.8*shore,.40*steep,np.full(len(q),.010)])
    wish*=smooth(.36,.62,patch)*(1-.55*smooth(120,330,np.minimum(away,340)))*(grassy[at]+rubble>.25)
    chosen=np.flatnonzero(rng.random(len(q))<wish*.10)
    # Keep groups apart. Even spacing between single shrubs is what makes a slope look dotted.
    _,first=np.unique(np.floor(q[chosen]/11).astype(int),axis=0,return_index=True)
    chosen=np.sort(chosen[first])
    lean=np.column_stack((2.2*margin+.9*smooth(170,330,y)+.35*steep, (1.1*edge+.55*steep)*(.45+.55*smooth(30,130,y)), 2.2*shore+.75*edge*(y<130)+.5*margin*(y<90), .80*edge+.50*steep+.12))[chosen]
    lean*=rng.uniform(.35,1,lean.shape)
    lead=lean.argmax(1)
    rows: list[NDArray[np.float32]]=[]
    for i,kind in zip(chosen,lead):
        n=2+int(rng.poisson((5.5,6.5,2.6,7.5)[kind]))
        spread=(2.3,1.7,2.0,1.5)[kind]
        spots=q[i]+rng.normal(0,spread,(n,2))*rng.uniform(.6,1.25,2)
        middle=np.hypot(*(spots-q[i]).T)/spread
        kinds=np.where(rng.random(n)<.17,rng.integers(0,4,n),kind)
        kinds[(kinds==WILLOW)&(kind!=WILLOW)]=BERRY
        size=np.clip(1.22-.24*middle,.45,1.25)*rng.uniform(.72,1.22,n)
        rows.append(np.column_stack((spots[:,0],np.zeros(n),spots[:,1],kinds,size,rng.uniform(0,2*np.pi,n))).astype('<f4'))
    # Ferns keep to the half shade between trunks. On open slopes they look like stray house plants.
    stand=np.minimum(trees.query(q,k=4,distance_upper_bound=30,workers=4)[0][:,3],30)
    damp=map_coordinates(rng.random((260,260)),(q.T+SPAN/2)/SPAN*256+1,order=3)
    wish=(1-smooth(6,11,stand))*smooth(.50,.70,damp)*(1-smooth(70,130,away))*(y>3)*(y<430)*(rubble<.3)
    chosen=np.flatnonzero(rng.random(len(q))<wish*.5)
    _,first=np.unique(np.floor(q[chosen]/4.5).astype(int),axis=0,return_index=True)
    for i in np.sort(chosen[first])[:]:
        n=2+int(rng.poisson(2.6))
        spots=q[i]+rng.normal(0,1.25,(n,2))
        rows.append(np.column_stack((spots[:,0],np.zeros(n),spots[:,1],np.full(n,FERN),rng.uniform(.62,1.30,n),rng.uniform(0,2*np.pi,n))).astype('<f4'))
    out=np.vstack(rows)
    flat=out[:,[0,2]]
    fits=(road.query(flat,workers=4)[0]>10.6)&(homes.query(flat)[0]>11)&(piers.query(flat)[0]>13)
    fits&=(paths.query(flat)[0]>2.6)&(trees.query(flat,workers=4)[0]>np.where(out[:,3]==FERN,.7,1.7))&(abs(flat)<SPAN/2-10).all(1)
    grid=(flat.T[::-1]+SPAN/2)/STEP-.5
    out[:,1]=map_coordinates(height,grid,order=1,mode='nearest')
    fits&=(out[:,1]>.6)&(cover[cell(flat)]>0)
    lane=np.fromfile(folder/'Circuit.bin','<f4').reshape(-1,3)
    fits&=~transit.blocked(flat.astype(float),lane,1)
    out=out[fits]
    if not 4000<len(out)<45000 or not np.isfinite(out).all():
        raise ValueError(f'Unexpected shrub count {len(out)}')
    out.tofile(folder/'Shrubs.bin')
    print('Shrub groups',len(chosen),'shrubs',len(out),'pine, alpenrose, willow, berry, fern',np.bincount(out[:,3].astype(int),minlength=5))


if __name__=='__main__':
    plant(Path(sys.argv[1]))
