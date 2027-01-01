"""Build a conforming adaptive grid. Grid coordinates increase right and down."""
from pathlib import Path
import struct
import numpy as np
from numpy.typing import NDArray
from scipy.ndimage import map_coordinates, gaussian_filter

Grid = NDArray[np.float32]
Indices = NDArray[np.int64]

def refine(target: Path, h: Grid, rgba: NDArray[np.uint8], span: float, close: NDArray[np.bool_] | None = None) -> None:
    """close marks grid points whose cells are split once in any case."""
    n = len(h)
    step = span / (n - 1)
    # Twelve ticks allow midpoints in both the 2x and 6x grids.
    stride = (n - 1)*12 + 1
    corners = np.stack([h[j:j+n-1, i:i+n-1] for i in range(2) for j in range(2)])
    low, high = corners.min(0), corners.max(0)
    density = np.ones_like(low, dtype=np.int32)
    density[(high-low > 6) & (high > 10)] = 2
    density[(low < 7) & (high > 0)] = 2
    density[(low < 1.8) & (high > 0)] = 6
    if close is not None:
        density[close[:-1, :-1] & (density == 1)] = 2
    pad = np.pad(density, 1, mode="edge")
    edges = [pad[1:-1,:-2], pad[2:,1:-1], pad[1:-1,2:], pad[:-2,1:-1]]
    chunks: list[Indices] = []
    # Split only edges shared with a finer cell. A center fan joins the extra
    # vertices with identical keys on both sides, avoiding T-junctions.
    for d in (1, 2, 6):
        rows, cols = np.nonzero(density == d)
        base = (rows*stride+cols)*12
        tick = 12//d
        for y in range(d):
            for x in range(d):
                a = base + (y*stride+x)*tick
                b, c = a+tick, a+stride*tick
                v = [a,c,c+tick,b]
                border = [x==0,y==d-1,x==d-1,y==0]
                split = [np.maximum(1,edge[rows,cols]//d) if flag and d<6 else np.ones_like(a)
                         for edge,flag in zip(edges,border)]
                fan = np.maximum.reduce(split)>1
                chunks.append(np.stack((a,c,b,b,c,c+tick),axis=1)[~fan].reshape(-1,3))
                if not fan.any():
                    continue
                center = a + (stride+1)*(tick//2)
                for k,parts in enumerate(split):
                    for m in np.unique(parts[fan]):
                        use = fan & (parts==m)
                        start = v[k][use]
                        delta = (v[(k+1)%4][use]-start)//m
                        for j in range(int(m)):
                            chunks.append(np.stack((center[use],start+j*delta,start+(j+1)*delta),axis=1))
    keys, indices = np.unique(np.concatenate(chunks).ravel(),return_inverse=True)
    row, col = np.divmod(keys, stride)
    grid = np.stack((row,col))/12
    # A mild low pass near water softens the hard shelf. Limit spline overshoot.
    blend = np.clip(1-np.abs(h)/5,0,1)
    smooth = h + blend*(gaussian_filter(np.clip(h,-5,6),.58)-h)*.54
    # Round abrupt ridges on lower slopes without moving the waterline or summit.
    steep = np.hypot(*np.gradient(h, step))
    # Keep bedrock rims crisp. Only soil slopes are rounded.
    weight = np.clip((h-3)/6,0,1)*np.clip((280-h)/130,0,1)*np.clip((1.1-steep)/.35,0,1)
    for _ in range(2):
        delta = gaussian_filter(smooth,.86)-smooth
        smooth += weight*np.clip(delta,-1.15,1.15)*.74
    linear = map_coordinates(smooth,grid,order=1)
    cubic = map_coordinates(smooth,grid,order=3,mode='nearest')
    z = np.clip(cubic,linear-.38,linear+.38)
    xw, zw = grid[1]*step, grid[0]*step
    detail = (np.sin(xw*1.3+zw*.63)+np.sin(zw*2.11-xw*.56)+np.sin(zw*.53+xw*.37)) / 3
    z += detail*.16*np.clip(1-np.abs(z)/3,0,1)
    z = np.clip(z, -4.4, 1000)
    z[(row%12==0)&(col%12==0)&(linear==1000)] = 1000
    if z.max()!=1000 or not np.isfinite(z).all():
        raise ValueError("Invalid terrain elevations")
    colors = np.stack([map_coordinates(rgba[:,:,i],grid,order=1) for i in range(4)],axis=1)
    pos = np.stack((xw-span/2,z,span/2-zw),axis=1).astype('<f4')
    with target.open("wb") as out:
        out.write(struct.pack("<4sIIf",b"TRI1",len(pos),indices.size,span))
        out.write(pos.tobytes())
        out.write(colors.tobytes())
        out.write(indices.astype('<u4').tobytes())
    print("Adaptive mesh",len(pos),indices.size//3,"cells",np.unique(density,return_counts=True))

