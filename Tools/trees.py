"""Model 40 trees of eight kinds, and bake each one into three flat views for distant forest.

Both come from the same triangles, so a tree keeps its outline and light when it changes detail.
"""
from concurrent.futures import ProcessPoolExecutor
from dataclasses import dataclass, field
from pathlib import Path
import os
import struct
import sys
# One thread per worker. Otherwise every process reserves memory for all cores.
os.environ.setdefault('OPENBLAS_NUM_THREADS','1')
import numpy as np
from numpy.typing import NDArray
from PIL import Image
from scipy.ndimage import distance_transform_edt, gaussian_filter, map_coordinates
from boughs import KINDS
from cutout import Bytes, linear, pyramid, sheet, write_dds

Floats=NDArray[np.float64]
VIEWS, COLUMNS, LEVELS=3, 16, 6
# Extent of a baked tile in tree heights, and its size in pixels. Its width differs per tree.
BOTTOM, TOP=-.03, 1.03
WIDE, TALL, SCALE=160, 320, 2
HEIGHTS: dict[str,tuple[float,...]]={
    'spruce':(5.2,9.,12.,14.5,17.,19.5,22.5,26.),'fir':(11.,15.,18.,21.,25.),'larch':(8.,12.,15.,18.,21.),
    'arolla':(7.,10.,12.5,15.),'pine':(9.,12.,15.,17.),'birch':(7.,9.,11.,13.,15.),
    'maple':(8.,11.,14.,16.,18.),'beech':(9.,12.,15.,18.)}
STRIP={'spruce':0,'fir':0,'larch':1,'arolla':1,'pine':1,'birch':2,'maple':3,'beech':3}
# How loosely leaves hang. They flutter on birches and hold still on spruces.
SOFT={'spruce':0,'fir':0,'larch':1,'arolla':0,'pine':1,'birch':3,'maple':2,'beech':2}


@dataclass
class Tree:
    kind: str
    height: float
    # Crown radius that moves with the full weight of a bough.
    span: float=1.
    half: float=0.
    turn: float=0.
    pos: list[Floats]=field(default_factory=list)
    normal: list[Floats]=field(default_factory=list)
    tangent: list[Floats]=field(default_factory=list)
    uv: list[tuple[float,float]]=field(default_factory=list)
    color: list[Floats]=field(default_factory=list)
    wind: list[float]=field(default_factory=list)
    phase: list[float]=field(default_factory=list)
    bark: list[int]=field(default_factory=list)
    leaves: list[int]=field(default_factory=list)
    # Triangle corners that remain when performance mode leaves out the last fifth of the boughs.
    bark_cut: int=0
    leaf_cut: int=0

    def add(self, p: Floats, n: Floats, t: Floats, uv: tuple[float,float], color: Floats, wind: float, phase: float) -> int:
        self.pos.append(p)
        self.normal.append(n/max(1e-6,float(np.linalg.norm(n))))
        self.tangent.append(np.append(t/max(1e-6,float(np.linalg.norm(t))),1.))
        self.uv.append(uv)
        self.color.append(color)
        self.wind.append(wind)
        self.phase.append(phase)
        return len(self.pos)-1


def vec(x: float, y: float, z: float) -> Floats:
    return np.array([x,y,z],dtype='f8')


def unit(v: Floats) -> Floats:
    return v/max(1e-9,float(np.linalg.norm(v)))


UP=vec(0,1,0)
Curve=NDArray[np.float64]


def sway(tree: Tree, p: Floats) -> float:
    """Boughs bend like rods, so their tips move far more than their feet."""
    return float(min(1.,np.hypot(p[0],p[2])/tree.span)**1.5)


def tube(tree: Tree, line: Curve, radii: list[float], sides: int, color: Floats, phase: float, stiff: bool=False, ridge: float=0.) -> None:
    strip=STRIP[tree.kind]
    # Painted strips are four times as long as wide. Scans are square.
    length=(4. if strip>1 else 1.6)*2*np.pi*max(radii)
    before, run=-1, 0.
    for k in range(len(line)):
        ahead=unit(line[min(k+1,len(line)-1)]-line[max(k-1,0)])
        side=unit(np.cross(ahead,vec(.31,.2,.93)))
        other=np.cross(side,ahead)
        if k:
            run+=float(np.linalg.norm(line[k]-line[k-1]))
        first=len(tree.pos)
        for i in range(sides+1):
            a=2*np.pi*i/sides
            n=side*np.cos(a)+other*np.sin(a)
            p=line[k]+n*radii[k]*(1+ridge*np.sin(5*a))
            tree.add(p,n,ahead,((strip+.02+.96*i/sides)/4,-run/length),color,0. if stiff else sway(tree,p),phase)
        if before>=0:
            for i in range(sides):
                j, l=first+i, before+i
                tree.bark+=[l,j,l+1,l+1,j,j+1]
        before=first


def spray(tree: Tree, line: Curve, across: Floats, half: float, variant: int, normal: list[Floats], color: list[Floats], phase: float) -> None:
    """One bent card with a whole branch on it."""
    tile=KINDS.index(tree.kind)*2+variant
    k=len(tree.pos)
    last=len(line)-1
    for i in range(last+1):
        u=i/last
        for side in (-1.,1.):
            p=line[i]+across*half*side
            uv=((tile%4+.5+.492*side)/4,(tile//4+.992-.984*u)/4)
            tree.add(p,normal[i]+across*side*.35,across,uv,color[i],sway(tree,p),phase)
    for i in range(last):
        a=k+2*i
        tree.leaves+=[a,a+1,a+2,a+2,a+1,a+3]


def trunk(tree: Tree, radius: float, top: float, bend: float, rng: np.random.Generator, color: Floats, upper: Floats|None=None) -> Curve:
    h, a, b=tree.height, rng.uniform(0,2*np.pi), rng.uniform(0,2*np.pi)
    steps=np.array([-.03,.02,.10,.24,.40,.56,.72,.86,1.])*top
    steps[0]=-.03
    line=np.array([vec(bend*h*(np.sin(2.1*t+a)-np.sin(a))*np.cos(b),h*t,bend*h*(np.sin(2.6*t+b)-np.sin(b))*np.cos(a)) for t in steps])
    radii=[radius*(1.55 if i==0 else 1.12 if i==1 else 1.)*(1-.95*max(0,t)/top) for i,t in enumerate(steps)]
    if upper is None:
        tube(tree,line,radii,10,color,0.,True,.07)
    else:
        # The bark of old pines turns orange in the upper half.
        tube(tree,line[:5],radii[:5],10,color,0.,True,.07)
        tube(tree,line[4:],radii[4:],8,upper,0.,True,.03)
    # Buttress roots taper into the ground around mature trunks.
    if h>12:
        for j in range(5):
            angle=a+1.2566*j+rng.uniform(-.3,.3)
            out=vec(np.cos(angle),0,np.sin(angle))
            tube(tree,np.array([out*radius*.45+UP*radius*2.1,out*radius*1.25+UP*radius*.35,out*radius*2.3-UP*.25]),[radius*.50,radius*.36,radius*.12],4,color,0.,True)
    return line


def follow(line: Curve, y: float) -> Floats:
    return np.array([np.interp(y,line[:,1],line[:,k]) for k in range(3)])


def conifer(tree: Tree, rng: np.random.Generator) -> None:
    h, kind=tree.height, tree.kind
    # share: crown radius per height. foot: lowest bough. drop: slope of boughs at the bottom and at the top. curl: upturned tips.
    share,foot,boughs,drop,curl,thick=dict(
        spruce=((.135,.195),.10,66,(.40,-.20),.34,.0135),fir=((.160,.215),.13,62,(.16,-.24),.10,.0145),
        larch=((.150,.210),.17,52,(.26,-.34),.36,.0125),arolla=((.200,.260),.09,58,(.12,-.62),.30,.0190),
        pine=((.190,.250),.50,34,(.02,-.62),.18,.0150))[kind]
    width=h*rng.uniform(*share)
    if h<10 and kind!='pine':
        width*=1.18
    tree.span=width*1.15
    hue=rng.random()
    wood=np.array({'spruce':(.80,.76,.70),'fir':(.92,.92,.90),'larch':(.72,.68,.64),'arolla':(.80,.80,.78),'pine':(.62,.60,.58)}[kind])
    line=trunk(tree,h*thick,1.,{'pine':.030,'arolla':.018,'larch':.012}.get(kind,.005),rng,wood,np.array([1.,.66,.42]) if kind=='pine' else None)
    # Inside the crown the stem is dark, or it would shine through distant trees as a bright line.
    for k,p in enumerate(tree.pos):
        if kind!='pine' and p[1]>h*foot*1.2:
            tree.color[k]=tree.color[k]*.45
    phase=rng.uniform(0,2*np.pi)

    def profile(f: float) -> float:
        if kind=='fir':
            # Old firs carry a blunt crown.
            return 1.02-.86*f**2.1
        if kind=='arolla':
            return (.70+.38*np.sin(np.pi*min(1.,f*1.2+.08)))*(1-.80*f**3.2)
        if kind=='pine':
            return (.52+.62*np.sin(np.pi*min(1.,f+.22)))*(1-.55*f**4)
        if kind=='larch':
            return 1.02-.94*f**1.02
        return 1.04-.975*f**1.10
    for number,i in enumerate(rng.permutation(boughs)):
        if number==int(boughs*.8):
            tree.bark_cut, tree.leaf_cut=len(tree.bark), len(tree.leaves)
        f=i/boughs
        t=foot+(.985-foot)*f+rng.random()*.012
        a=phase+2.39996*i+rng.uniform(-.30,.30)
        out=vec(np.cos(a),0,np.sin(a))
        flat=vec(-out[2],0,out[0])
        # An uneven outline: some boughs reach far out and others broke off.
        reach=width*profile(f)*min(1.,.70+5*f)*rng.uniform(*((.52,1.30) if kind in ('pine','larch') else (.70,1.22)))
        slope=drop[0]+(drop[1]-drop[0])*f+rng.uniform(-.07,.07)
        base=follow(line,t*h)
        sag=.0 if kind in ('arolla','pine') else .10*(1-f)

        def bough(u: float) -> Floats:
            return base+out*reach*u+UP*reach*(-slope*u-sag*np.sin(np.pi*u)+curl*u*u*(1-.5*f))
        beat=rng.random()
        thickness=.010+.013*reach
        steps=(0.,.45,.85) if kind in ('pine','larch') else (0.,.8)
        tube(tree,np.array([bough(u) for u in steps]),[thickness*(1-.8*u) for u in steps],3,wood*np.array([.78,.70,.62]),beat)
        shade=rng.uniform(.84,1.)*(.86+.14*f)
        tint=np.array([.86+.14*hue,1.,.88+.10*rng.random()])*shade
        # The first card carries the end of the bough, the others hang beside it.
        layout=[(.16,0.,.92,.50),(.04,.62,.66,.62),(.04,-.62,.66,.62),(.40,.80,.52,.62),(.40,-.80,.52,.62)]
        if kind=='pine':
            layout=[(.42,0.,.62,.74),(.36,.75,.52,.80),(.36,-.75,.52,.80),(.66,.5,.42,.86),(.66,-.5,.42,.86)]
        if kind=='larch':
            layout=layout[:4]
        for j,(start,tilt,share_,fan) in enumerate(layout):
            if tilt:
                tilt+=rng.uniform(-.16,.16)
            way=unit(out*np.cos(tilt)+flat*np.sin(tilt))
            side=vec(-way[2],0,way[0])
            size=reach*share_*rng.uniform(.88,1.14)
            # Firs spread flat combs. Spruce and larch let their twigs hang to all sides.
            roll={'fir':rng.uniform(-.55,.55),'arolla':rng.uniform(-1.1,1.1),'pine':rng.uniform(-1.0,1.0)}.get(kind,1.05 if j==0 else rng.uniform(-.85,.85))
            across=side*np.cos(roll)+UP*np.sin(roll)
            hang={'spruce':.24,'larch':.30,'fir':.10}.get(kind,-.20)
            origin=bough(start)
            curve=np.array([origin+way*size*u+UP*size*(-(slope+hang)*u+(curl*.8+hang*.5)*u*u) for u in (0.,.5,1.)])
            normal=[unit(out*.55+way*.35+UP*.75)]*3
            depth=[.62+.38*min(1.,(start+share_*u)) for u in (0.,.5,1.)]
            spray(tree,curve,across,size*fan,int(rng.integers(2)),normal,[tint*d for d in depth],beat)
    # A slim leader ends in a point.
    top=line[-1]
    for j in range(3):
        a=phase+2.1*j
        side=vec(np.cos(a),0,np.sin(a))
        size=h*(.050 if kind!='arolla' else .07)
        if kind=='pine':
            break
        curve=np.array([top+UP*size*(1.15*u-.85) for u in (0.,.5,1.)])
        spray(tree,curve,side,size*.30,j%2,[unit(side*.2+UP)]*3,[np.array([.95,1.,.92])]*3,0.)


def broadleaf(tree: Tree, rng: np.random.Generator) -> None:
    h, kind=tree.height, tree.kind
    share,low,limbs,outer,inner,rise,droop,thick=dict(
        birch=((.200,.250),.20,9,46,14,.95,.55,.0095),maple=((.330,.390),.20,8,52,16,.80,.12,.0165),
        beech=((.290,.350),.17,9,52,16,.90,.06,.0155))[kind]
    width=h*rng.uniform(*share)
    tree.span=width
    white=np.array([1.,1.,1.]) if kind=='birch' else np.array([.80,.78,.74]) if kind=='maple' else np.array([1.,1.,1.])
    line=trunk(tree,h*thick,.86,.022,rng,white)
    middle, tall=h*(low+1)/2, h*(1-low)/2
    lobe=rng.uniform(0,2*np.pi,4)

    def shell(f: float, a: float, rho: float) -> Floats:
        """Point in the crown. f runs from the lower to the upper pole."""
        y=2*f-1
        # Widest below the middle, with lumps where strong limbs grow.
        r=np.sqrt(max(0.,1-y*y))*(1-.16*y)*(1+.17*np.sin(2*a+lobe[0]+2*y)+.13*np.sin(3*a+lobe[1]-3*y)+.10*np.sin(5*y+lobe[2]+a))
        c=follow(line,middle+tall*y*.8)
        return vec(c[0]+width*r*rho*np.cos(a),middle+tall*y*(rho*.25+.75),c[2]+width*r*rho*np.sin(a))
    arms: list[tuple[Curve,float]]=[]
    start=rng.uniform(0,2*np.pi)
    for i in range(limbs):
        f=(i+.5)/limbs
        a=start+2.39996*i
        base=follow(line,h*(low*.9+(.72-low)*f))
        tip=shell(min(.97,.30+.66*f+rng.uniform(-.05,.05)),a,.66)
        out=vec(np.cos(a),0,np.sin(a))
        # Limbs leave the trunk steeply and level out.
        knee=base+(tip-base)*.45+UP*float(np.linalg.norm(tip-base))*.13*rise-out*width*.05
        curve=np.array([(1-u)**2*base+2*u*(1-u)*knee+u*u*tip for u in (0.,.3,.65,1.)])
        beat=rng.random()
        r=h*thick*(.50-.22*f)
        tube(tree,curve,[r,r*.72,r*.44,r*.16],5,white*np.array([.88,.84,.80]),beat)
        arms.append((np.array([(1-u)**2*base+2*u*(1-u)*knee+u*u*tip for u in np.linspace(.25,1,8)]),beat))
    clumps=[(shell((i+.5)/outer,start+.7+2.39996*i+rng.uniform(-.2,.2),rng.uniform(.70,.90)),1.) for i in range(outer)]
    clumps+=[(shell(.15+.75*(i+.5)/inner,start+2.39996*i,rng.uniform(.25,.50)),.72) for i in range(inner)]
    centre=vec(0,middle-tall*.25,0)
    done=0
    for index in rng.permutation(len(clumps)):
        if done==int(len(clumps)*.8):
            tree.bark_cut, tree.leaf_cut=len(tree.bark), len(tree.leaves)
        done+=1
        spot,light=clumps[index]
        best=min(((float(np.linalg.norm(spot-p))+max(0.,float(p[1]-spot[1]))*(.2 if kind=='birch' else 1.2),p,b) for curve,b in arms for p in curve),key=lambda v: v[0])
        _,foot,beat=best
        reach=float(np.linalg.norm(spot-foot))
        mid=(foot+spot)/2+UP*reach*.10
        tube(tree,np.array([foot,mid,spot]),[.012+.010*reach,.010+.006*reach,.006],3,white*np.array([.72,.66,.60]),beat)
        out=unit(spot-centre)
        size=width*(.40 if kind!='birch' else .46)*rng.uniform(.84,1.18)*(.8+.2*light)
        for j in range(7):
            v=rng.normal(size=3)
            way=unit(out*.85+unit(v)*.95+UP*(.25-droop*.6))
            side=unit(np.cross(way,unit(rng.normal(size=3)+UP*.8)))
            base=spot-way*size*.28
            curve=np.array([base+way*size*u-UP*size*(droop*.55+.10)*u*u for u in (0.,.5,1.)])
            soft=unit(out*.9+way*.4+UP*.35)
            tone=np.array([rng.uniform(.86,1.),1.,rng.uniform(.82,.98)])*rng.uniform(.84,1.)*light
            spray(tree,curve,side,size*.50,int(rng.integers(2)),[soft]*3,[tone*d for d in (.66,.86,1.)],beat)


def grow(kind: str, number: int) -> Tree:
    rng=np.random.default_rng(3547+97*KINDS.index(kind)+number)
    tree=Tree(kind,HEIGHTS[kind][number],turn=2.39996*(number+KINDS.index(kind)*5))
    (broadleaf if kind in ('birch','maple','beech') else conifer)(tree,rng)
    pos=np.array(tree.pos)
    # Boughs above the trunk must not push the top out of its tile.
    pos[:,1]=np.where(pos[:,1]>0,pos[:,1]*tree.height/pos[:,1].max(),pos[:,1])
    tree.pos=list(pos)
    tree.half=float(np.hypot(pos[:,0],pos[:,2]).max())/tree.height*1.03
    return tree


def openness(tree: Tree, pos: Floats) -> Floats:
    """Share of the sky each cell of the crown sees through the leaves around it."""
    size=np.array([26,56,26])
    low, high=np.array([-tree.half,BOTTOM,-tree.half])*tree.height, np.array([tree.half,TOP,tree.half])*tree.height
    a, b, c=(pos[np.array(tree.leaves).reshape(-1,3)[:,k]] for k in range(3))
    area=np.linalg.norm(np.cross(b-a,c-a),axis=1)/2
    rng=np.random.default_rng(5)
    pick=rng.choice(len(a),60000,p=area/area.sum())
    u, v=rng.random((2,60000,1))
    root=np.sqrt(u)
    points=a[pick]*(1-root)+b[pick]*root*(1-v)+c[pick]*root*v
    step=(high-low)/size
    cell=np.clip(((points-low)/step).astype(int),0,size-1)
    leaf=np.zeros(size)
    # Two thirds of a card are gaps. Units are leaf area per volume, so the product with a path length is optical depth.
    np.add.at(leaf,tuple(cell.T),area.sum()*.36/60000/step.prod())
    grid=np.stack(np.meshgrid(*[np.arange(n) for n in size],indexing='ij'),axis=-1).reshape(-1,3).astype('f8')
    seen, total=np.zeros(len(grid)), 0.
    march=tree.height*.024
    for i in range(20):
        up=(i+.5)/20
        turn=2.39996*i
        way=np.array([np.sqrt(1-up*up)*np.cos(turn),up,np.sqrt(1-up*up)*np.sin(turn)])
        depth=np.zeros(len(grid))
        for s in range(1,13):
            depth+=map_coordinates(leaf,(grid+way/step*march*s).T,order=1,mode='constant')
        weight=.35+up
        seen+=weight*np.exp(-.5*depth*march)
        total+=weight
    return (seen/total).reshape(size)


def bake(job: tuple[str,int,Path]) -> tuple[Tree,list[list[tuple[Bytes,Bytes]]]]:
    kind, number, folder=job
    tree=grow(kind,number)
    pos, normal, uv=np.array(tree.pos), np.array(tree.normal), np.array(tree.uv)
    with np.load(folder/'Boughs.npz') as small:
        leaf, bark=(small[k].astype('f8')/255 for k in ('leaf','bark'))
    for picture in (leaf,bark):
        picture[...,:3]=linear(picture[...,:3])
    sky=openness(tree,pos)
    extent=np.array([tree.half*2,TOP-BOTTOM,tree.half*2])*tree.height/np.array(sky.shape)

    def seen(p: Floats) -> Floats:
        return map_coordinates(sky,((p-np.array([-tree.half,BOTTOM,-tree.half])*tree.height)/extent-.5).T,order=1,mode='nearest')
    # Boughs shade each other. Near trees carry the soft part of it in their vertex colours.
    sky_at=np.clip(seen(pos)/.62,0,1)
    wood=np.zeros(len(pos),bool)
    wood[tree.bark]=True
    # Stems stand deeper in the shade than the needles in front of them.
    color=np.array(tree.color)*np.where(wood,.16+.84*sky_at,.50+.50*sky_at)[:,None]
    tree.color=list(color)
    faces=np.array(tree.bark+tree.leaves).reshape(-1,3)
    first=len(tree.bark)//3
    w, t=WIDE*SCALE, TALL*SCALE
    out: list[list[tuple[Bytes,Bytes]]]=[]
    for view in range(VIEWS):
        turn=tree.turn+view*np.pi/VIEWS
        d, front=vec(np.cos(turn),0,np.sin(turn)), vec(-np.sin(turn),0,np.cos(turn))
        px=(pos@d/(tree.half*tree.height)*.5+.5)*w
        py=(1-(pos[:,1]/tree.height-BOTTOM)/(TOP-BOTTOM))*t
        away=pos@front
        depth=np.full((t,w),-1e9)
        rgb, nrm=np.zeros((t,w,3)), np.zeros((t,w,3))
        for index,(a,b,c) in enumerate(faces):
            det=(px[b]-px[a])*(py[c]-py[a])-(px[c]-px[a])*(py[b]-py[a])
            if abs(det)<1e-6:
                continue
            x0, x1=max(0,int(np.ceil(min(px[a],px[b],px[c])-.5))), min(w-1,int(np.floor(max(px[a],px[b],px[c])-.5)))
            y0, y1=max(0,int(np.ceil(min(py[a],py[b],py[c])-.5))), min(t-1,int(np.floor(max(py[a],py[b],py[c])-.5)))
            if x1<x0 or y1<y0:
                continue
            gx, gy=np.arange(x0,x1+1)+.5-px[a], (np.arange(y0,y1+1)+.5-py[a])[:,None]
            v=(gx*(py[c]-py[a])-gy*(px[c]-px[a]))/det
            q=(gy*(px[b]-px[a])-gx*(py[b]-py[a]))/det
            o=1-v-q
            z=o*away[a]+v*away[b]+q*away[c]
            box=(slice(y0,y1+1),slice(x0,x1+1))
            ok=(o>=0)&(v>=0)&(q>=0)&(z>depth[box])
            if not ok.any():
                continue
            picture=leaf if index>=first else bark
            iy=((o*uv[a,1]+v*uv[b,1]+q*uv[c,1])*picture.shape[0]).astype(int)%picture.shape[0]
            ix=((o*uv[a,0]+v*uv[b,0]+q*uv[c,0])*picture.shape[1]).astype(int)%picture.shape[1]
            if index>=first:
                ok&=picture[iy,ix,3]>.5
            tint=(o[...,None]*color[a]+v[...,None]*color[b]+q[...,None]*color[c])[ok]
            n=(o[...,None]*normal[a]+v[...,None]*normal[b]+q[...,None]*normal[c])[ok]
            depth[box][ok]=z[ok]
            rgb[box][ok]=picture[iy,ix,:3][ok]*tint
            nrm[box][ok]=np.column_stack((n@d,n[:,1],n@front))
        hit=depth>-1e8
        # Leaves deep in the crown also lie in the sun shadow of the others, which distant trees do not compute.
        rows, cols=np.nonzero(hit)
        point=((cols+.5)/w*2-1)[:,None]*tree.half*tree.height*d+depth[rows,cols][:,None]*front
        point[:,1]=(BOTTOM+(1-(rows+.5)/t)*(TOP-BOTTOM))*tree.height
        rgb[rows,cols]*=(.34+.66*np.clip(seen(point)/.62,0,1))[:,None]
        # Clumps of leaves in front stand out against the gaps between them.
        near=distance_transform_edt(~hit,return_distances=False,return_indices=True)
        filled=depth[tuple(near)]
        behind=(gaussian_filter(filled,5*SCALE)-filled)/(tree.height*.022)
        rgb*=np.clip(1.08-.38*behind,.40,1.45)[...,None]
        alpha=hit.astype('f4')
        alpha[:SCALE]=alpha[-SCALE:]=0
        alpha[:,:SCALE]=alpha[:,-SCALE:]=0
        out.append(pyramid(rgb.astype('f4'),nrm.astype('f4'),alpha,LEVELS+1)[1:])
    return tree, out


def main(folder: Path) -> None:
    jobs=[(kind,number,folder) for kind in KINDS for number in range(len(HEIGHTS[kind]))]
    with ProcessPoolExecutor(5) as pool:
        done=list(pool.map(bake,jobs))
    tiles=[tile for _,views in done for tile in views]
    colour, normal=sheet(tiles,COLUMNS)
    write_dds(folder/'TreeViews.dds',colour)
    write_dds(folder/'TreeNormals.dds',normal,True)
    with (folder/'Trees.bin').open('wb') as out:
        out.write(b'TRE2'+struct.pack('<4I2f',len(done),VIEWS,COLUMNS,-(-len(tiles)//COLUMNS),BOTTOM,TOP))
        for tree,_ in done:
            n=len(tree.pos)
            out.write(struct.pack('<I3f5I',KINDS.index(tree.kind),tree.height,tree.half,tree.turn,n,len(tree.bark),len(tree.leaves),tree.bark_cut,tree.leaf_cut))
            for data in (tree.pos,tree.normal,tree.tangent,tree.uv):
                np.array(data).astype('<f4').tofile(out)
            # Phase of the bough and stiffness of the leaves, then the height of the tree. Game/Wind.hlsli reads both.
            np.column_stack((SOFT[tree.kind]+.98*np.array(tree.phase),np.full(n,tree.height/64))).astype('<f4').tofile(out)
            np.column_stack((np.clip(np.array(tree.color),0,1)*255+.5,np.full(n,255))).astype('u1').tofile(out)
            (np.clip(np.array(tree.wind),0,1)*255+.5).astype('<u4').tofile(out)
            np.array(tree.bark+tree.leaves,dtype='<u4').tofile(out)
    for kind in KINDS:
        group=[t for t,_ in done if t.kind==kind]
        print(kind,len(group),'triangles',[(len(t.bark)+len(t.leaves))//3 for t in group],'half width',[round(t.half,2) for t in group])


if __name__=='__main__':
    main(Path(sys.argv[1]))
