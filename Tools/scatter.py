"""Scatter on actual rendered triangles, with stable placement across runs."""
from pathlib import Path
import sys
import numpy as np


def scatter(folder: Path) -> None:
    rng = np.random.default_rng(2556)
    with (folder / "Land.tri").open("rb") as src:
        if src.read(4) != b"TRI1":
            raise ValueError("Invalid terrain")
        n, count = np.fromfile(src, "<u4", 2)
        src.read(4)
        pos = np.fromfile(src, "<f4", int(n)*3).reshape(-1, 3)
        colors = np.fromfile(src, "u1", int(n)*4).reshape(-1, 4)
        faces = np.fromfile(src, "<u4", int(count)).reshape(-1, 3)
    a = pos[faces[:, 0]]
    b = pos[faces[:, 1]] - a
    c = pos[faces[:, 2]] - a
    normal = np.cross(c, b)
    area = normal[:, 1] * .5
    slope = normal[:, 1] / np.linalg.norm(normal, axis=1)
    x, y, z = a.T
    green = np.minimum(colors[faces[:, 0], 0], colors[faces[:, 0], 2]) < 68
    # Patchy treeline, with sparse alpine meadows above the forest.
    from scipy.ndimage import map_coordinates
    uv = np.stack((x, z))/5000 + .5
    canopy = sum(map_coordinates(rng.random((k+3,k+3)), 1+uv*k, order=3)*weight
                 for k, weight in ((13,.52),(47,.31),(121,.17)))
    trees = area*.009*np.clip((canopy-.46)*4,0,1)*np.clip((520-y)/170,0,1)
    trees *= green & (slope > .826) & (y > 6)
    grass = area*(1.95-.95*np.clip(canopy,0,1))*np.clip((675-y)/170,0,1)
    grass *= (slope > .855) & (y > 1.35) & green
    route = folder / "Circuit.bin"
    if route.exists():
        from scipy.spatial import cKDTree
        line = np.fromfile(route,"<f4").reshape(-1,3)
        road=cKDTree(line[:,[0,2]])
        distance = road.query(a[:,[0,2]],distance_upper_bound=22,workers=3)[0]
        trees *= distance > 21
        grass *= np.where(distance<24,2.65,1.0)
        homes=folder/"Houses.bin"
        if homes.exists():
            sites=np.fromfile(homes,"<f4").reshape(-1,5)
            sites=np.vstack((sites,np.fromfile(folder/"Village.bin","<f4").reshape(-1,5)))
            clearance=cKDTree(sites[:,:2]).query(a[:,[0,2]],distance_upper_bound=19,workers=3)[0]
            trees *= clearance>18
            grass *= clearance>15
    for name, density, low in (("Fir",trees,5.),("Grass",grass,1.35)):
        # Sample in batches to bound temporary arrays on full-map builds.
        chunks: list[np.ndarray] = []
        for start in range(0,len(area),100000):
            d = density[start:start+100000]
            ids = start + np.repeat(np.arange(len(d)), np.floor(d+rng.random(len(d))).astype(int))
            u,v = rng.random((2,len(ids),1))
            samples = a[ids] + np.sqrt(u)*((1-v)*b[ids]+v*c[ids])
            valid=samples[:,1]>low
            if name=="Grass" and route.exists():
                close=distance[ids]<21
                valid[close] &= road.query(samples[close][:,[0,2]])[0]>7.28
            chunks.append(samples[valid].astype("<f4"))
        points = np.concatenate(chunks)
        chunks.clear()
        if not len(points) or not np.isfinite(points).all():
            raise ValueError(f"Invalid {name} scatter")
        if name == "Fir":
            rng.shuffle(points)
            points = points[:15500]
            points.tofile(folder / "Fir.bin")
        else:
            # 320 x 320 cells, random access by byte range at runtime.
            cells = np.floor(points[:,[0,2]]/16).astype(np.int32)+160
            keys = cells[:,0]+320*cells[:,1]
            counts = np.bincount(keys,minlength=320*320)
            offsets = np.concatenate(([0],np.cumsum(counts))).astype("<u4")
            with (folder / "Grass.bin").open("wb") as out:
                out.write(b"GRS3")
                offsets.tofile(out)
                tops = np.zeros(320*320,dtype="<f4")
                np.maximum.at(tops,keys,points[:,1])
                tops.tofile(out)
                points[np.argsort(keys,kind="stable")].tofile(out)
            print("Occupied meadow cells",np.count_nonzero(counts),"max",counts.max())
        print(name,len(points),points.min(axis=0),points.max(axis=0))


if __name__ == "__main__":
    scatter(Path(sys.argv[1]))
