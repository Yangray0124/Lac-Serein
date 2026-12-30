"""Geometric checks for the route, viewpoints and new scenery."""
from pathlib import Path
import numpy as np
from scipy.ndimage import map_coordinates
from scipy.spatial import cKDTree
import transit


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


def check_railway(folder: Path, ground: np.ndarray, road: cKDTree) -> None:
    """Track geometry, free space around the train, cover above the tunnels and pier footings."""
    line=transit.railway()
    ahead,left=transit.frame(line)
    gates=transit.mouths(line)
    turn=np.abs(np.gradient(np.unwrap(np.arctan2(ahead[:,1],ahead[:,0])),transit.STEP))
    grade=np.abs(np.diff(line[:,1])/transit.STEP)
    print("Railway radius %.0f m, grade %.1f %%, distance from road %.0f m"%(1/turn[3:-3].max(),100*grade.max(),road.query(line[:,::2])[0].min()))
    assert 1/turn[3:-3].max()>250 and grade.max()<.045 and road.query(line[:,::2])[0].min()>60
    k=np.arange(len(line))
    away=np.min([abs(k-i) for i,_ in gates],axis=0)*transit.STEP
    under=transit.tunnels(line)
    def over(rows: np.ndarray, offset: float) -> np.ndarray:
        return transit.sample(ground,*(line[rows,::2]+left[rows]*offset).T)-line[rows,1]
    # Game/Transit.h shapes the last metres at each mouth on a finer mesh.
    free=np.flatnonzero(~under&(away>8))
    clear=-np.max([over(free,o) for o in (-1.7,0,1.7)],axis=0)
    deep=np.flatnonzero(under&(away>16))
    cover=np.min([over(deep,o) for o in (-2.75,0,2.75)],axis=0)
    print("Rail above open ground %.1f m, cover above tunnel floor %.1f m"%(clear.min(),cover.min()))
    assert clear.min()>.5 and cover.min()>6.3
    # The train is 90.5 m long and turns round 34 m inside.
    assert min(gates[0][0],len(line)-1-gates[3][0])*transit.STEP>5*18.1+34
    piers=transit.piers(line,ground)
    for _,s,foot in piers:
        i=int(round(s/transit.STEP))
        spots=np.array([line[i,::2]+ahead[i]*u+left[i]*v for u in (-3,3) for v in (-4,4)])
        assert transit.sample(ground,*spots.T).min()>foot
    print("Piers",len(piers),"tallest %.0f m"%max(line[int(round(s/transit.STEP)),1]-foot for _,s,foot in piers))
    # Neither rocks, trees nor the rock skin may enter the space of the train.
    with (folder/"Cliffs.bin").open("rb") as src:
        count=int(np.fromfile(src,"<u4",2)[0])
        skin=np.fromfile(src,"<f4",3*count).reshape(-1,3)
    space=cKDTree(line[~under][:,::2])
    level=line[~under][:,1]
    plants=np.vstack([np.fromfile(folder/(name+".bin"),"<f4").reshape(-1,3) for name in ("Forest","Orchard","Fir")])
    for name,points,width in (("Rock skin",skin,2.2),("Trees",plants,10)):
        near,i=space.query(points[:,::2],distance_upper_bound=width)
        hit=np.isfinite(near)
        high=points[hit,1]-level[i[hit]]
        assert not np.any((high>-.3)&(high<5.5)),name
        assert name!="Trees" or not np.any(hit)
    print("Railway clearance OK")


def check_lift(folder: Path, ground: np.ndarray, road: cKDTree) -> None:
    """Cabins stay above the ground and inside the masts, and every foundation reaches the ground."""
    start,u,size=transit.axis()
    side=np.array([-u[1],u[0]])
    posts=transit.supports(ground)
    s=np.arange(5,size-3,1.)
    # Both cabins with a margin for sway: floor 6.05 m below the rope.
    spots=[transit.sample(ground,*(start+u*(s[:,None]+along)+side*(lane+across)).T) for lane in (-3.4,3.4) for across in (-1.6,1.6) for along in (-2.6,2.6)]
    gap=transit.rope(s,posts)-6.05-np.max(spots,axis=0)
    print("Cabin floor above ground %.1f m, lowest at %.0f m, steepest rope %.0f %%"%(gap.min(),s[gap.argmin()],100*np.abs(np.diff(transit.rope(s,posts))).max()))
    assert gap.min()>.5
    # Mast legs lean from 3.1 to 0.82 m. A cabin passes between 3.25 and 5.9 m below the rope.
    for x,rope,foot in posts[1:-1]:
        half=3.1-(3.1-.82)*(rope-foot-5.9)/(rope-foot)
        base=[float(transit.sample(ground,*(start+u*(x+i)+side*j)[:,None])[0]) for i in (-3.9,3.9) for j in (-3.9,3.9)]
        print("Mast %.0f m tall, beside the cabin %.2f m, footing below ground %.1f m"%(rope-foot,3.4-1.25-half,min(base)-foot+6))
        assert 3.4-1.25-half>.45 and min(base)>foot-6 and max(base)<foot+4
    # Foundations: 8 m deep in the valley, 26 m on the summit.
    for (centre,long,half,deep,level),depth in zip(transit.pads(),(8,26)):
        cross=np.array([-long[1],long[0]])
        rim=np.array([centre+long*half*i+cross*deep*j for i in np.linspace(-1,1,13) for j in np.linspace(-1,1,9)])
        base=transit.sample(ground,*rim.T)
        print("Station ground from %.1f to %.1f m around the floor"%(base.min()-level,base.max()-level))
        assert base.min()>level-depth+.5 and base.max()<level+3.6
    track=np.linspace(-26,size,400)
    assert road.query(start+u*track[:,None])[0].min()>9
    print("Lift OK, nearest to the road centre %.1f m"%road.query(start+u*track[:,None])[0].min())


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
    check_railway(folder,terrain.astype(float),sample)
    check_lift(folder,terrain.astype(float),sample)
    print("Ferry, lift, railway OK")


if __name__=="__main__":
    validate(Path(__file__).resolve().parents[1]/"Build/Serein")
