import numpy as np
from pathlib import Path

def validate(folder: Path) -> None:
    with (folder/"Grass.bin").open("rb") as f:
        assert f.read(4)==b"GRS3"
        offsets=np.fromfile(f,"<u4",102401)
        tops=np.fromfile(f,"<f4",102400)
        assert offsets[0]==0 and np.all(offsets[1:]>=offsets[:-1])
        assert np.diff(offsets).max()<=4096
        for row in range(320):
            i=320*row
            counts=np.diff(offsets[i:i+321])
            points=np.fromfile(f,"<f4",3*int(counts.sum())).reshape(-1,3)
            cells=np.floor(points[:,[0,2]]/16).astype(int)+160
            assert np.all(cells[:,1]==row)
            assert np.array_equal(cells[:,0],np.repeat(np.arange(320),counts))
            assert np.all((points[:,1]>1.35)&(points[:,1]<680))
            peak=np.zeros(320)
            np.maximum.at(peak,cells[:,0],points[:,1])
            assert np.array_equal(peak,tops[i:i+320])
        assert not f.read(1)
    trees=np.fromfile(folder/"Fir.bin","<f4").reshape(-1,3)
    assert np.isfinite(trees).all() and (trees[:,1]>5).all()
    for q in np.split(tops.reshape(320,320),2):
        for part in np.split(q,2,axis=1):
            assert np.count_nonzero(part)>0
    print(len(trees),offsets[-1],np.count_nonzero(tops),"OK")

if __name__=="__main__":
    validate(Path(__file__).resolve().parents[1]/"Build/Lake271")
