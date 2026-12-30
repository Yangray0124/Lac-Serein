from pathlib import Path
import numpy as np
from scipy.spatial import cKDTree
from scipy.ndimage import label
from validate_mesh import validate as mesh
from validate_plants import validate as plants


def validate(folder: Path) -> None:
    p=np.fromfile(folder/'Circuit.bin','<f4').reshape(-1,3).astype(float)
    assert len(p)==6144 and np.isfinite(p).all()
    v=np.roll(p,-1,0)-p
    ds=np.linalg.norm(v[:,[0,2]],axis=1)
    assert ds.min()>.5 and ds.max()<4
    grade=abs(v[:,1]/ds)
    assert grade.max()<.06
    xz=p[:,[0,2]]
    center=cKDTree(xz)
    pairs=center.query_pairs(14,output_type='ndarray')
    sep=np.abs(pairs[:,0]-pairs[:,1])
    assert np.minimum(sep,len(p)-sep).max()<25
    trees=np.fromfile(folder/'Fir.bin','<f4').reshape(-1,3)
    assert center.query(trees[:,[0,2]])[0].min()>10
    homes=np.fromfile(folder/'Houses.bin','<f4').reshape(-1,5)
    rocks=np.fromfile(folder/'Stones.bin','<f4').reshape(-1,4)
    assert len(homes) and len(rocks)
    assert np.isfinite(homes).all() and np.isfinite(rocks).all()
    assert np.allclose(np.linalg.norm(homes[:,3:],axis=1),1,atol=.0001)
    assert center.query(homes[:,:2])[0].min()>28
    assert (center.query(rocks[:,[0,2]])[0]-rocks[:,3]*1.6).min()>7
    assert cKDTree(homes[:,:2]).query(trees[:,[0,2]])[0].min()>11
    print("Chalets",len(homes),"rocks",len(rocks))
    village=np.fromfile(folder/'Village.bin','<f4').reshape(-1,5)
    piers=np.fromfile(folder/'Piers.bin','<f4').reshape(-1,5)
    all_sites=cKDTree(np.vstack((homes,village))[:,:2])
    assert len(piers)>0 and len(village)>45 and not all_sites.query_pairs(25)
    assert center.query(village[:,:2])[0].min()>35
    assert all_sites.query(trees[:,[0,2]])[0].min()>10
    for name,clear in [('Forest',52),('Orchard',15)]:
        roots=np.fromfile(folder/(name+'.bin'),'<f4').reshape(-1,3)
        assert np.isfinite(roots).all() and roots[:,1].min()>.39
        projected=roots[:,[0,2]]
        assert center.query(projected,workers=3)[0].min()>clear
        assert all_sites.query(projected,workers=3)[0].min()>9.95
        print(name,len(roots))
    shrubs=np.fromfile(folder/'Shrubs.bin','<f4').reshape(-1,6)
    assert np.isfinite(shrubs).all() and shrubs[:,1].min()>.5 and set(np.unique(shrubs[:,3]))=={0,1,2,3,4}
    assert center.query(shrubs[:,[0,2]],workers=3)[0].min()>10.5
    assert all_sites.query(shrubs[:,[0,2]],workers=3)[0].min()>10.9
    print('Shrubs',len(shrubs))
    h=np.fromfile(folder/'AlpineLake.bin','<f4',1024**2,offset=12).reshape(1024,1024)
    lake=label(h<=0)[0]
    # The water under the bridge belongs to the main lake. No southern basin.
    axis=np.linspace(2500,-2500,len(h))
    bridge_row=int(np.argmin(abs(axis+1130)))
    assert lake[bridge_row,512]==lake[512,512]!=0
    assert not lake[np.ix_(axis < -1250,abs(axis)<800)].any()
    print('Water km2',np.bincount(lake.ravel())[1:].max()*(5/1023)**2)
    print('Lap m',ds.sum(),'max grade',grade.max(),'bridge m',ds[:90].sum()+ds[-90:].sum())
    with (folder/'Land.tri').open('rb') as f:
        f.read(4)
        n,count=map(int,np.fromfile(f,'<u4',2))
        f.read(4)
        pos=np.fromfile(f,'<f4',n*3).reshape(-1,3)
        f.seek(4*n,1)
        faces=np.fromfile(f,'<u4',count).reshape(-1,3)
    near=np.isfinite(center.query(pos[:,[0,2]],distance_upper_bound=16,workers=3)[0])
    ground=cKDTree(pos[:,[0,2]])
    for u,z,_,tx,tz in piers:
        q=np.array([[u+j*tx-k*tz,z+j*tz+k*tx] for j in (15,20,26,29) for k in (-3,0,3)])
        assert pos[ground.query(q)[1],1].max()<0
    assert np.max(abs(pos[ground.query(homes[:,:2])[1],1]-homes[:,2]))<.25
    assert np.allclose(pos[ground.query(rocks[:,[0,2]])[1]],rocks[:,:3])
    tri=pos[faces[near[faces].any(1)]].astype(float)
    finder=cKDTree(tri.mean(1)[:,[0,2]])
    tang=np.roll(xz,-1,0)-np.roll(xz,1,0)
    side=tang[:,::-1]*[1,-1]/np.linalg.norm(tang,axis=1)[:,None]
    clearance=[]
    for offset in (-6,-3,0,3,6):
        q=xz+side*offset
        a,b,c=tri[finder.query(q,k=20)[1]].transpose(2,0,1,3)
        e=b-a
        f=c-a
        dx=q[:,0,None]-a[:,:,0]
        dz=q[:,1,None]-a[:,:,2]
        det=e[:,:,0]*f[:,:,2]-e[:,:,2]*f[:,:,0]
        u=(dx*f[:,:,2]-dz*f[:,:,0])/det
        w=(dz*e[:,:,0]-dx*e[:,:,2])/det
        ok=(u>=-1e-6)&(w>=-1e-6)&(u+w<=1.000001)
        assert ok.any(1).all()
        ground=np.where(ok,a[:,:,1]+u*e[:,:,1]+w*f[:,:,1],-np.inf).max(1)
        clearance.append(p[:,1]-ground)
    print('minimum clearance',np.min(clearance),'intrusions',np.sum(np.array(clearance)<=0))
    assert np.min(clearance)>.025
    mesh(folder/'Land.tri')
    plants(folder)


if __name__=='__main__':
    validate(Path(__file__).resolve().parents[1]/'Build/Serein')

