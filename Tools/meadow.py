"""Bake ground height every 1.25 m and cover every 0.625 m, so blades and stones sit on the rendered triangles.

Cover below 128 is grass, from 128 on it is loose stone."""
from pathlib import Path
import sys
import numpy as np
from scipy.ndimage import map_coordinates
from scipy.spatial import cKDTree
import transit

SPAN=5000.
CELLS=4000
STEP=SPAN/CELLS
# Heights are stored in steps of 1/64 m, starting this far below the lake.
FLOOR=-8.


def smooth(low: float, high: float, value: np.ndarray) -> np.ndarray:
    t=np.clip((value-low)/(high-low),0,1)
    return t*t*(3-2*t)


def rasterize(pos: np.ndarray, colors: np.ndarray, faces: np.ndarray) -> tuple[np.ndarray,np.ndarray,np.ndarray]:
    """Height, slope and tint at every cell centre, from the triangle above it."""
    height=np.full(CELLS*CELLS,FLOOR,dtype='<f4')
    slope=np.zeros(CELLS*CELLS,dtype='<f4')
    tint=np.full(CELLS*CELLS,255,dtype='<f4')
    pale=np.minimum(colors[:,0],colors[:,2]).astype('<f4')
    for start in range(0,len(faces),200000):
        ids=faces[start:start+200000]
        a,b,c=(pos[ids[:,k]] for k in range(3))
        normal=np.cross(c-a,b-a)
        lean=normal[:,1]/np.linalg.norm(normal,axis=1)
        # Cell centres lie at (k+.5)*STEP.
        grid=[(p[:,[0,2]]+SPAN/2)/STEP-.5 for p in (a,b,c)]
        low=np.ceil(np.minimum(np.minimum(*grid[:2]),grid[2])-1e-4).astype(int)
        high=np.floor(np.maximum(np.maximum(*grid[:2]),grid[2])+1e-4).astype(int)
        size=high-low+1
        for dz in range(int(size[:,1].max())):
            for dx in range(int(size[:,0].max())):
                use=np.flatnonzero((dx<size[:,0])&(dz<size[:,1]))
                q=low[use]+[dx,dz]
                e,f,p=(g[use] for g in grid)
                area=(f[:,0]-e[:,0])*(p[:,1]-e[:,1])-(f[:,1]-e[:,1])*(p[:,0]-e[:,0])
                v=((q[:,0]-e[:,0])*(p[:,1]-e[:,1])-(q[:,1]-e[:,1])*(p[:,0]-e[:,0]))/area
                w=((f[:,0]-e[:,0])*(q[:,1]-e[:,1])-(f[:,1]-e[:,1])*(q[:,0]-e[:,0]))/area
                ok=(v>-1e-3)&(w>-1e-3)&(v+w<1.001)&(q>=0).all(1)&(q<CELLS).all(1)
                use,v,w=use[ok],v[ok],w[ok]
                key=q[ok][:,1]*CELLS+q[ok][:,0]
                height[key]=a[use,1]*(1-v-w)+b[use,1]*v+c[use,1]*w
                slope[key]=lean[use]
                tint[key]=pale[ids[use,0]]*(1-v-w)+pale[ids[use,1]]*v+pale[ids[use,2]]*w
    return height,slope,tint


def buildings(folder: Path) -> list[tuple[np.ndarray,float,float]]:
    """Site rows with half width and half depth, matching the shapes in Game/Scenery.h."""
    out: list[tuple[np.ndarray,float,float]]=[]
    for i,row in enumerate(np.fromfile(folder/'Houses.bin','<f4').reshape(-1,5)):
        out.append((row,4.8+.43*(i%4),3.8))
    for i,row in enumerate(np.fromfile(folder/'Village.bin','<f4').reshape(-1,5)):
        out.append((row,5.5,3.9) if i%11==2 else (row,4.8+.43*(i%4),3.8) if i%3==1 else (row,4.5,3.4))
    return out


def bake(folder: Path) -> None:
    with (folder/'Land.tri').open('rb') as f:
        assert f.read(4)==b'TRI1'
        n,count=np.fromfile(f,'<u4',2)
        f.read(4)
        pos=np.fromfile(f,'<f4',int(n)*3).reshape(-1,3)
        colors=np.fromfile(f,'u1',int(n)*4).reshape(-1,4)
        faces=np.fromfile(f,'<u4',int(count)).reshape(-1,3)
    height,slope,tint=rasterize(pos,colors,faces)
    centre=(np.arange(CELLS)+.5)*STEP-SPAN/2
    height=transit.finish(folder,np.column_stack((np.tile(centre,CELLS),np.repeat(centre,CELLS))),height)
    missing=int((height==FLOOR).sum())
    assert missing<CELLS*8, f'{missing} cells have no ground'
    # The same limits as the grass layer in Game/SurfacePolicy.hlsli.
    cover=smooth(.60,.77,slope)*(1-smooth(60,76,tint))*smooth(2.,5.,height)*(1-smooth(505,675,height))
    # Soil collects between the kerb and any wall behind it, however steep the terrain is there.
    verge=cKDTree(np.fromfile(folder/'Circuit.bin','<f4').reshape(-1,3)[:,::2])
    bare=np.flatnonzero((cover<.8)&(slope>.25)&(height>2))
    bare=bare[verge.query(np.column_stack(((bare%CELLS+.5)*STEP-SPAN/2,(bare//CELLS+.5)*STEP-SPAN/2)),distance_upper_bound=12,workers=4)[0]<9.4]
    cover[bare]=.8
    live=np.flatnonzero(cover>0)
    at=np.column_stack(((live%CELLS+.5)*STEP-SPAN/2,(live//CELLS+.5)*STEP-SPAN/2))
    keep=cover[live]
    talus=np.fromfile(folder/'Relief.bin','u1').reshape(2,1024,1024)[1]/255.
    scree=map_coordinates(talus,[(SPAN/2-at[:,1])*1023/SPAN,(at[:,0]+SPAN/2)*1023/SPAN],order=1)
    gap=np.minimum(verge.query(at,distance_upper_bound=20,workers=4)[0],20)
    keep*=1-smooth(.16,.42,scree*1.3-.12)*smooth(12,40,height[live])*smooth(9,11,gap)
    # Loose stone fills the bare half of those slopes, down to the angle where it would roll away.
    loose=np.flatnonzero((slope>.52)&(tint<76)&(height>12)&(height<700))
    where=np.column_stack(((loose%CELLS+.5)*STEP-SPAN/2,(loose//CELLS+.5)*STEP-SPAN/2))
    rubble=np.zeros(CELLS*CELLS,dtype='f4')
    rubble[loose]=smooth(.12,.38,map_coordinates(talus,[(SPAN/2-where[:,1])*1023/SPAN,(where[:,0]+SPAN/2)*1023/SPAN],order=1)*1.3-.12)
    rubble[loose]*=smooth(12,40,height[loose])*smooth(.52,.62,slope[loose])
    rubble[loose[verge.query(where,distance_upper_bound=12,workers=4)[0]<9.4]]=0
    # A mown strip follows the kerb and grows out into the meadow.
    keep*=.55+.45*smooth(8.5,13.,gap)
    # Little light reaches the forest floor.
    trees=np.vstack([np.fromfile(folder/(name+'.bin'),'<f4').reshape(-1,3) for name in ('Forest','Fir')])[:,::2]
    shade=cKDTree(trees).query(at,k=3,distance_upper_bound=16,workers=4)[0]
    keep*=.42+.58*smooth(3.5,11.,np.minimum(shade[:,2],16))
    near=cKDTree(at)
    sites=buildings(folder)
    for row,_,_ in sites:
        ids=np.asarray(near.query_ball_point(row[:2],17),dtype=int)
        if len(ids):
            keep[ids]*=.42+.58*smooth(10,16,np.hypot(*(at[ids]-row[:2]).T))
    cover[:]=0
    cover[live]=keep
    # Edges need half the spacing. Kerbs, footpaths and walls cut the finer grid.
    packed=np.where(rubble>np.maximum(cover,.15),128+np.rint(rubble*127),np.rint(cover*127)).astype('u1')
    fine=packed.reshape(CELLS,CELLS).repeat(2,0).repeat(2,1).ravel()
    way=cKDTree(np.fromfile(folder/'Paths.bin','<f4').reshape(-1,4,3)[:,:,::2].mean(1))

    def children(ids: np.ndarray) -> tuple[np.ndarray,np.ndarray]:
        col,row=live[ids]%CELLS*2,live[ids]//CELLS*2
        col=np.concatenate((col,col+1,col,col+1))
        row=np.concatenate((row,row,row+1,row+1))
        return row*2*CELLS+col,(np.column_stack((col,row))+.5)*STEP/2-SPAN/2

    key,q=children(np.flatnonzero(gap<9))
    fine[key[verge.query(q,workers=4)[0]<7.25]]=0
    key,q=children(np.flatnonzero(way.query(at,distance_upper_bound=3,workers=4)[0]<3))
    fine[key[way.query(q,workers=4)[0]<1.25]]=0
    # Track bed and paving of the railway and the cable car.
    lane=np.fromfile(folder/'Circuit.bin','<f4').reshape(-1,3)
    ids=np.flatnonzero(transit.blocked(at,lane,2))
    key,q=children(ids)
    fine[key[transit.bare(q,np.tile(height[live[ids]],4),lane)]]=0
    for row,wide,deep in sites:
        key,q=children(np.asarray(near.query_ball_point(row[:2],11),dtype=int))
        d=q-row[:2]
        across=abs(d[:,0]*row[3]+d[:,1]*row[4])
        depth=abs(-d[:,0]*row[4]+d[:,1]*row[3])
        # Lawn up to the walls. The doorsteps stay free.
        fine[key[((across<wide-.1)&(depth<deep-.1))|((across<1.4)&(depth<deep+1.8))]]=0
    levels=np.clip(np.rint((height-FLOOR)*64),0,65535).astype('<u2')
    with (folder/'Meadow.bin').open('wb') as out:
        out.write(b'MDW3')
        np.array([CELLS],'<u4').tofile(out)
        np.array([STEP,FLOOR],'<f4').tofile(out)
        levels.tofile(out)
        fine.tofile(out)
    print('Meadow km2',round(float(((fine>12)&(fine<128)).mean())*SPAN**2/1e6,2),'loose stone',round(float((fine>127).mean())*SPAN**2/1e6,2),'cells without ground',missing)


if __name__=='__main__':
    bake(Path(sys.argv[1]))
