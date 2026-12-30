from pathlib import Path
import numpy as np
from scipy.ndimage import laplace

def audit(path: Path) -> None:
    with path.open('rb') as f:
        f.read(4)
        count=int(np.fromfile(f,'<u4',1)[0])
        f.read(8)
        pos=np.fromfile(f,'<f4',3*count).reshape(-1,3)
    grid=(pos[:,[0,2]]*[1,-1]+2500)*1023/5000
    selected=np.max(abs(grid-np.rint(grid)),axis=1)<.001
    assert selected.sum()==1024**2
    h=pos[selected,1].reshape(1024,1024)
    z,x=np.mgrid[2500:-2500:1024j,-2500:2500:1024j]
    error=abs(laplace(h))*.25
    for name,mask in [('all',(h>5)&(h<150)),('shore',(np.hypot(x+444,z-764)<180)&(h>5)),('prior',(np.hypot(x+154,z-261)<180)&(h>5))]:
        peak=np.unravel_index(np.argmax(error*mask),h.shape)
        print(name,round(float(error[peak]),3),int((mask&(error>2)).sum()),round(x[peak]),round(z[peak]))
    print('water',int((h<=0).sum()),'peak',h.max())

if __name__=='__main__':
    for folder in ['Build/Lake271']:
        audit(Path(__file__).resolve().parents[1]/folder/'Land.tri')

