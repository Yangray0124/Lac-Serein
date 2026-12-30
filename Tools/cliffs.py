"""Wrap steep ground beside the road in jointed limestone that grows out of the terrain mesh."""
from pathlib import Path
import struct
import sys
import numpy as np
from numpy.typing import NDArray
from scipy.ndimage import map_coordinates
from scipy.spatial import cKDTree
import transit

Array = NDArray[np.float32]
Index = NDArray[np.int64]


def ease(v: Array) -> Array:
    u = np.clip(v, 0, 1)
    return u*u*(3-2*u)


def split(pos: Array, extra: Array, faces: Index) -> tuple[Array, Array, Index, Index]:
    """One to four subdivision. Neighbours share their edge midpoints, so no seams open. Also returns each midpoint's edge."""
    edges = np.sort(np.concatenate([faces[:, [0, 1]], faces[:, [1, 2]], faces[:, [2, 0]]]), axis=1)
    keys, at = np.unique(edges[:, 0]*len(pos)+edges[:, 1], return_inverse=True)
    a, b = np.divmod(keys, len(pos))
    ab, bc, ca = (at+len(pos)).reshape(3, -1)
    i, j, k = faces.T
    out = np.concatenate([np.stack(t, axis=1) for t in ((i, ab, ca), (ab, j, bc), (ca, bc, k), (ab, bc, ca))])
    return np.concatenate((pos, (pos[a]+pos[b])/2)), np.concatenate((extra, (extra[a]+extra[b])/2)), out, np.column_stack((a, b))


def normals(pos: Array, faces: Index) -> Array:
    a, b, c = pos[faces].transpose(1, 0, 2)
    flat = np.cross(c-a, b-a)
    total = np.stack([np.bincount(faces.ravel(), np.repeat(flat[:, i], 3), len(pos)) for i in range(3)], axis=1)
    return (total/np.maximum(np.linalg.norm(total, axis=1), 1e-9)[:, None]).astype('f4')


def blocks(p: Array, size: Array, seed: int) -> tuple[Array, Array]:
    """Jittered cells. Every cell is a tilted facet with its own depth, split by open joints."""
    q = p/size
    base = np.floor(q).astype(np.int64)
    best = np.full(len(p), 9., 'f4')
    second = best.copy()
    depth = np.zeros(len(p), 'f4')
    for n in range(27):
        cell = base+np.array([n//9-1, n//3 % 3-1, n % 3-1])
        h = (cell*np.array([73856093, 19349663, 83492791])).sum(1)+seed*2654435761
        rnd = []
        for salt in range(7):
            v = (h ^ (h >> 13))*(1274126177+2*salt)+salt*974711
            v = (v ^ (v >> 16)) & 0xffff
            rnd.append(v.astype('f4')/65535)
        gap = q-(cell+.12+.76*np.stack(rnd[:3], axis=1))
        d = np.sqrt((gap*gap).sum(1)).astype('f4')
        near = d < best
        second = np.where(near, best, np.minimum(second, d))
        tilt = (gap*(np.stack(rnd[3:6], axis=1)-.5)).sum(1)
        depth = np.where(near, rnd[6]-.5+.95*tilt, depth)
        best = np.where(near, d, best)
    return depth.astype('f4'), ease((second-best)/.16)


def build(folder: Path) -> None:
    road = np.fromfile(folder/'Circuit.bin', '<f4').reshape(-1, 3)
    with (folder/'Land.tri').open('rb') as src:
        _, count, size, _ = struct.unpack('<4sIIf', src.read(16))
        pos = np.fromfile(src, '<f4', count*3).reshape(-1, 3)
        rgba = np.fromfile(src, 'u1', count*4).reshape(-1, 4)
        faces = np.fromfile(src, '<u4', size).reshape(-1, 3).astype(np.int64)
    line = cKDTree(road[:, ::2])
    reach = np.where(np.isfinite(line.query(pos[:, ::2], distance_upper_bound=300, workers=4)[0]), 1, 0)
    faces = faces[reach[faces].all(1)]
    a, b, c = pos[faces].transpose(1, 0, 2)
    flat = np.cross(c-a, b-a)
    up = flat[:, 1]/np.linalg.norm(flat, axis=1)
    faces = faces[(up < .80) & (a[:, 1] > 4)]
    used, faces = np.unique(faces, return_inverse=True)
    faces = faces.reshape(-1, 3)
    pos, colour = pos[used], rgba[used].astype('f4')
    away = line.query(pos[:, ::2], workers=4)[0].astype('f4')
    face_up = normals(pos, faces)
    # Open edges and gentle ground stay just below the terrain, which hides the seam.
    sides = np.sort(np.concatenate([faces[:, [0, 1]], faces[:, [1, 2]], faces[:, [2, 0]]]), axis=1)
    key, times = np.unique(sides[:, 0]*len(pos)+sides[:, 1], return_counts=True)
    rim = np.unique(np.stack(np.divmod(key[times == 1], len(pos))))
    weight = ease((.735-face_up[:, 1])/.13)*ease((away-15)/9)*ease((292-away)/70)
    weight[rim] = 0
    # Tunnel mouths and stations are cut to size. Blocks would lean into them.
    weight[transit.blocked(pos[:, ::2].astype(float), road, 6)] = 0
    extra = np.column_stack((colour, face_up, weight, away))
    print('Cliff base triangles', len(faces))
    hang = ends = np.empty(0, np.int64)
    for _ in range(2):
        # Fine joints matter near the road. Leave farther walls one level coarser.
        fine = extra[faces, 8].min(1) < 165
        if _ == 1:
            keep = faces[~fine]
            first = len(pos)
            pos, extra, faces, parents = split(pos, extra, faces[fine])
            # Midpoints on the edge of a coarse triangle must stay on that edge.
            rims = np.sort(np.concatenate([keep[:, [0, 1]], keep[:, [1, 2]], keep[:, [2, 0]]]), axis=1)
            hang = np.flatnonzero(np.isin(parents[:, 0]*first+parents[:, 1], rims[:, 0]*first+rims[:, 1]))
            ends = parents[hang]
            hang = hang+first
            faces = np.concatenate((faces, keep))
        else:
            pos, extra, faces, _edges = split(pos, extra, faces)
    grown = extra[:, 7]
    rng = np.random.default_rng(6107)
    folds = map_coordinates(rng.uniform(-1, 1, (24, 24)), (pos[:, [2, 0]].T+2500)/5000*20+1, order=3)
    beds = pos.copy()
    beds[:, 1] += .19*pos[:, 0]-.11*pos[:, 2]+24*folds.astype('f4')
    big, joint = blocks(beds, np.array([11.5, 8.6, 11.5], 'f4'), 11)
    small, crack = blocks(beds+big[:, None]*3, np.array([3.4, 2.6, 3.4], 'f4'), 29)
    push = .72+1.75*big+.62*small-.55*(1-joint)-.24*(1-crack)
    offset = np.where(grown > 0, grown*np.clip(push, -.2, 2.3)-.30*(1-grown), -.30)
    way = extra[:, 4:7]/np.maximum(np.linalg.norm(extra[:, 4:7], axis=1), 1e-6)[:, None]
    pos = (pos+way*offset[:, None]).astype('f4')
    pos[hang] = pos[ends].mean(1)
    shade = normals(pos, faces)
    shade[hang] = shade[ends].mean(1)
    # Drop parts that never rise above the terrain.
    faces = faces[(grown[faces] > .02).any(1)]
    used, faces = np.unique(faces, return_inverse=True)
    faces = faces.reshape(-1, 3)
    pos, extra, grown, shade = pos[used], extra[used], grown[used], shade[used]
    clear = line.query(pos[:, ::2], workers=4)[0].min()
    print('Cliff skin', len(pos), len(faces), 'closest to centreline %.2f m' % clear)
    if clear < 11 or not np.isfinite(pos).all():
        raise ValueError('Cliffs reach the road')
    with (folder/'Cliffs.bin').open('wb') as out:
        out.write(struct.pack('<II', len(pos), faces.size))
        pos.tofile(out)
        # Shade like the ground where the rock sinks into it, so no outline shows on grass.
        soft = ease((grown-.10)/.62)[:, None]
        shade = shade*soft+extra[:, 4:7]*(1-soft)
        (shade/np.linalg.norm(shade, axis=1)[:, None]).astype('<f4').tofile(out)
        np.rint(extra[:, :4]).clip(0, 255).astype('u1').tofile(out)
        faces.astype('<u4').tofile(out)


if __name__ == '__main__':
    build(Path(sys.argv[1]))
