"""Val Serein: a closed Swiss lake circuit. Coordinates and lengths are metres."""
from pathlib import Path
import sys
import struct
import numpy as np
from numpy.typing import NDArray
from scipy.ndimage import map_coordinates
from scipy.spatial import cKDTree
from scipy.interpolate import CubicSpline
from PIL import Image
from bake import backdrop
from refine import refine
from massif import carve
import transit

Field = NDArray[np.float64]


def ease(v: Field) -> Field:
    u = np.clip(v,0,1)
    return u*u*(3-2*u)


def radius(t: Field) -> Field:
    blend = ease((1-np.cos(t))/.093)
    return 1+blend*(.084*np.sin(3*t+.5)+.067*np.cos(5*t)+.037*np.sin(9*t)+.021*np.cos(14*t+.4))


def circuit() -> Field:
    t = np.linspace(0,2*np.pi,6144,endpoint=False)
    r = radius(t)
    x = 1680*r*np.sin(t)
    z = -1130*r*np.cos(t)
    approach = ease((1-np.cos(t))/.049)
    z = -1130+(z+1130)*approach
    y = 16+approach*(22*(1-np.cos(t))+7*np.sin(3*t)+3*np.sin(6*t))
    return np.column_stack((x,y,z))


def bake(folder: Path) -> None:
    folder.mkdir(parents=True,exist_ok=True)
    route = circuit()
    route.astype('<f4').tofile(folder/'Circuit.bin')
    n=1024
    z,x=np.mgrid[2500:-2500:1024j,-2500:2500:1024j]
    rng=np.random.default_rng(287)
    def noise(scale: float) -> Field:
        k=int(5000/scale)
        return map_coordinates(rng.uniform(-1,1,(k+4,k+4)),[1+(x+2500)*k/5000,1+(z+2500)*k/5000],order=3)

    angle=np.arctan2(x/1680,-z/1130)
    side=(np.hypot(x/1680,z/1130)-radius(angle))*1350
    # Independent shoreline survey knots, clockwise from the south inlet.
    knots=[.912,.91,.84,.90,.78,.89,.837,.816,.834,.944,.987,.79,
           .794,.716,.79,.948,.84,.909,.812,.954,.78,.735,.77,.919,.912]
    shore=CubicSpline(np.linspace(0,2*np.pi,len(knots)),knots,bc_type="periodic")
    coast=(np.hypot(x/1680,z/1130)-shore(angle)-.021)*1350+49*noise(290)+21*noise(105)+7*noise(31)
    dx=x+133*noise(390)+18*noise(72)
    dz=z+124*noise(410)+23*noise(93)
    mountains=np.zeros_like(x)
    for px,pz,high,width in [(-1890,1220,840,885),(-1040,1970,930,940),(92,2100,1160,970),
                              (1030,1810,1000,990),(2150,750,880,860),(2120,-860,740,900),
                              (-2110,-570,770,740),(-1180,-1920,630,930),(1390,-2120,700,890)]:
        mountains=np.maximum(mountains,high*np.clip(1-np.hypot(dx-px,dz-pz)/width,0,1)**1.32)
    folds=sum(amp*(.46-abs(noise(size))) for size,amp in [(355,177),(149,76),(61,29),(24,9),(11,2.5)])
    relief=np.maximum(0,mountains+folds+95+67*noise(550))
    # Vary the foot of the mountain independently of the waterline.
    foothill=124+82*np.sin(angle*4+.37)+68*noise(410)
    h=np.clip(coast*(.138+.042*np.sin(angle*3)), -4.4,58)+ease((coast-foothill)/515)*relief
    h+=ease(coast/45)*(3.6*noise(96)+.85*noise(24)+.23*noise(10))
    # Fold crests into asymmetric ribs without moving lake or road elevations.
    state=rng.bit_generator.state
    rib=abs(noise(65)+.29*noise(24))
    relief=ease((h-135)/410)*(47*(.45-rib)+17*(.43-abs(noise(22)))+5*noise(11))
    h+=relief+ease((h-27)/75)*(.43*noise(14)+.16*noise(8))
    rng.bit_generator.state=state
    h*=1000/h.max()
    h=np.maximum(h,-4.4)
    h[h.argmax()//n,h.argmax()%n]=1000
    # Limestone walls, ravines and scree. Its own random stream leaves the valley floor alone.
    h,layers=carve(h,ease((coast-foothill)/515))
    # One continuous inlet narrows beneath the viaduct and ends at the foothills.
    south=-z-1130
    bend=.29*south+12*np.sin(south/72)
    channel=(np.hypot((x+bend)/168,(south+217)/285)-1)*138+noise(68)*6
    h+= (1-ease((channel-30)/115))*(np.minimum(h,np.maximum(-4.4,channel*.29))-h)
    # Match the road bench to the nearest centreline sample. Leave the water open.
    tree=cKDTree(route[:,[0,2]])
    band=abs(side)<245
    dist,idx=tree.query(np.stack((x[band],z[band]),axis=1),workers=3)
    difference=route[idx,1]-.16-h[band]
    spread=np.clip(18+1.18*np.abs(difference)+8*np.sin(angle[band]*11),15,72)
    mix=(1-ease((dist-12)/spread))*np.where(z[band]<-850,ease((abs(x[band])-100)/45),1)
    h[band]+=mix*difference
    # Place small chalet groups only on usable terraces, clear of the road.
    sites: list[list[float]]=[]
    siting=np.random.default_rng(391)
    for i in siting.permutation(np.arange(130,6020,7)):
        if len(sites)>=24:
            break
        if min(abs(i-j) for j in (390,1180,2100,3050,3820,4700,5520))>128:
            continue
        tangent=route[i+1,[0,2]]-route[i-1,[0,2]]
        tx,tz=tangent/np.linalg.norm(tangent)
        spacing=siting.uniform(35,73)
        for offset in siting.permutation([36.,57.,85.])+siting.uniform(-5,7,3):
            px,pz=route[i,[0,2]]+np.array([tz,-tx])*offset
            if tree.query([px,pz])[0]<29 or any(np.hypot(px-a,pz-b)<spacing for a,b,*_ in sites):
                continue
            row,col=round((2500-pz)*1023/5000),round((2500+px)*1023/5000)
            area=np.s_[row-6:row+7,col-6:col+7]
            d=np.hypot(x[area]-px,z[area]-pz)
            level=float(h[row,col])
            if level<7 or np.ptp(h[area][d<10])>4.2 or abs(level-route[i,1])>14:
                continue
            h[area]+=(level-h[area])*(1-ease((d-10)/10))
            yaw=np.arctan2(tz,tx)+siting.uniform(-.51,.51)
            sites.append([px,pz,level,np.cos(yaw),np.sin(yaw)])
            break
    print("Chalets",len(sites))
    np.asarray(sites,dtype="<f4").tofile(folder/'Houses.bin')
    h=np.clip(h,-4.4,1000).astype('<f4')
    if h.max()!=1000:
        raise ValueError("Peak lost")
    gy,gx=np.gradient(h,5000/(n-1))
    rock=ease((np.hypot(gx,gy)-.32)/.61)
    # Snow settles on ledges and gullies. Sheer walls shed it at any height.
    sheer=ease((np.hypot(gx,gy)-1.05)/.9)
    snow=ease((h-526-95*rock-330*sheer+51*noise(82)+18*noise(23))/138)
    base=np.array([29,49,18])+rock[...,None]*[31,11,42]+noise(121)[...,None]*[7,7,5]
    rgba=np.full((n,n,4),255,np.uint8)
    rgba[:,:,:3]=np.clip(base+snow[...,None]*[155,161,171],0,255)
    np.rint(np.stack([layers[k] for k in ('flow','talus')]).clip(0,1)*255).astype('u1').tofile(folder/'Relief.bin')
    refine(folder/'Land.tri',h,rgba,5000.)
    # Spline refinement can push uphill vertices through the shoulder.
    with (folder/'Land.tri').open('rb') as src:
        src.seek(4)
        nverts,corners=map(int,np.fromfile(src,'<u4',2))
        src.seek(16+nverts*16)
        faces=np.fromfile(src,'<u4',corners).reshape(-1,3).astype(np.int64)
    vertices=np.memmap(folder/'Land.tri',dtype='<f4',offset=16,mode='r+',shape=(nverts,3))
    d,k=tree.query(vertices[:,[0,2]],distance_upper_bound=45,workers=3)
    road=d<13
    vertices[road,1]=np.minimum(vertices[road,1],route[k[road],1]-.15)
    # Tunnel mouths, station platforms and parking. Applied last, so the mesh keeps its layout and all placements stay put.
    posts=transit.supports(h)
    areas=transit.sites(route,posts,vertices.astype(float),faces)
    vertices[:,1]=transit.shape(*vertices.T.astype(float),route,posts)
    vertices.flush()
    h=transit.shape(x.ravel(),h.ravel().astype(float),z.ravel(),route,posts).reshape(n,n).astype('<f4')
    with (folder/'AlpineLake.bin').open('wb') as out:
        out.write(struct.pack('<4sIf',b'ALP1',n,5000))
        out.write(h.tobytes())
        out.write(rgba.tobytes())
    transit.write(folder,h.astype(float),areas)
    # Anchor boulders to actual mesh vertices, in irregular groups outside the verge.
    flat=map_coordinates(np.hypot(gx,gy),[(2500-vertices[:,2])*1023/5000,(vertices[:,0]+2500)*1023/5000],order=1)<.62
    candidates=np.flatnonzero((d>11)&(d<43)&(vertices[:,1]>4)&flat)
    rng.shuffle(candidates)
    stones: list[list[float]]=[]
    for key in candidates[:4500]:
        px,py,pz=vertices[key].astype(float)
        if np.sin(px/53)+np.cos(pz/37)<.9 or (abs(px)<175 and pz< -1000):
            continue
        if any(np.hypot(px-a,pz-b)<14 for a,b,*_ in sites):
            continue
        stones.append([px,py,pz,float(rng.uniform(.32,1.65))])
        if len(stones)>=440:
            break
    rocks=np.asarray(stones)
    rocks[~transit.blocked(rocks[:,[0,2]],route,2)].astype('<f4').tofile(folder/'Stones.bin')
    backdrop(folder/'Ridges.bin',h)
    v,u=np.mgrid[-1:1:64j,-1:1:64j]
    sprite=np.full((64,64,4),255,np.uint8)
    sprite[:,:,3]=(255*np.maximum(0,1-u*u-v*v)**3).astype('u1')
    Image.fromarray(sprite).save(folder/'Mist.png')


if __name__=='__main__':
    bake(Path(sys.argv[1]))

