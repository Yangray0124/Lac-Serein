"""Find faces of buildings, bridges and vehicles that share a plane and overlap. The two would flicker.

Run the viewer with the arguments shots faces first. It writes Build/faces.bin, about 220 MB, which may be deleted afterwards."""
from collections import defaultdict
from pathlib import Path
import sys
import numpy as np
from numpy.typing import NDArray

Field = NDArray[np.float64]
CELL = 6.
# Faces closer than this fight over the same pixels.
NEAR = .0006
# Leaves cross each other everywhere, and nobody sees it.
# Finishes whose grain is laid out in world coordinates.
FLAT = (b'stone_wall_05', b'concrete_pavement_02', b'gravel_stones', b'gravel_ground_01', b'Lakeside', b'Road engineering', b'Railway', b'Cable car', b'Rolling stock', b'Cabin paint', b'Boat paint')
PLANTS = (b'Tree', b'Shrubs', b'Planting', b'Meadow grass', b'Loose stone')
KIND = np.dtype([('mesh', '<u4'), ('name', 'S24'), ('p', '<f4', (4, 3)), ('color', '<u4')])


def clip(a: Field, b: Field) -> float:
    """Area shared by two convex outlines."""
    turn = np.sign(sum(b[i-1, 0]*b[i, 1]-b[i, 0]*b[i-1, 1] for i in range(len(b))))
    out = list(a)
    for i in range(len(b)):
        p, q = b[i-1], b[i]
        side = [turn*((q[0]-p[0])*(r[1]-p[1])-(q[1]-p[1])*(r[0]-p[0])) for r in out]
        new = []
        for k in range(len(out)):
            if side[k-1]*side[k] < 0:
                new.append(out[k-1]+(out[k]-out[k-1])*side[k-1]/(side[k-1]-side[k]))
            if side[k] >= 0:
                new.append(out[k])
        out = new
        if len(out) < 3:
            return 0.
    return abs(sum(out[i-1][0]*out[i][1]-out[i][0]*out[i-1][1] for i in range(len(out))))/2


def pairs(p: Field, n: Field, mesh: NDArray[np.uint32], alike: NDArray[np.int64]) -> NDArray[np.int64]:
    """Faces of one mesh that lie in the same plane and whose boxes touch. alike is -1 or marks scans laid out in the same place."""
    low, high = p.min(1), p.max(1)
    first, last = np.floor(low/CELL).astype(int), np.floor(high/CELL).astype(int)
    span = last-first+1
    count = span.prod(1)
    count[count > 400] = 0
    face = np.repeat(np.arange(len(p)), count)
    turn = np.arange(count.sum())-np.repeat(np.cumsum(count)-count, count)
    wide = span[face]
    cell = first[face]+np.column_stack((turn//(wide[:, 1]*wide[:, 2]), turn//wide[:, 2] % wide[:, 1], turn % wide[:, 2]))
    # Depth is measured from the cell, or single precision would not be enough far from the origin.
    depth = ((p[face, 0]-cell*CELL)*n[face]).sum(1)
    code = np.round(n[face]*50).astype(int)+50
    place = cell-cell.min(0)
    size = place.max(0)+1
    key = (place[:, 0]*size[1]+place[:, 1])*size[2]+place[:, 2]
    key = ((key*101+code[:, 0])*101+code[:, 1])*101+code[:, 2]
    order = np.lexsort((depth, key))
    face, depth, key = face[order], depth[order], key[order]
    out = []
    for s in range(1, 200):
        near = np.flatnonzero((key[s:] == key[:-s]) & (depth[s:]-depth[:-s] < NEAR))
        if not len(near):
            break
        i, j = face[near], face[near+s]
        ok = (mesh[i] == mesh[j]) & ((alike[i] < 0) | (alike[i] != alike[j])) & ((n[i]*n[j]).sum(1) > .9998)
        ok &= (low[i] < high[j]+NEAR).all(1) & (low[j] < high[i]+NEAR).all(1)
        out.append(np.sort(np.column_stack((i[ok], j[ok])), axis=1))
    return np.unique(np.concatenate(out), axis=0) if out else np.zeros((0, 2), int)


def main(path: Path, least: float) -> int:
    faces = np.fromfile(path, KIND)
    faces = faces[~np.isin(faces['name'], PLANTS)]
    p = faces['p'].astype(float)
    n = np.cross(p[:, 2]-p[:, 0], p[:, 1]-p[:, 0])
    size = np.linalg.norm(n, axis=1)
    keep = size > 1e-3
    faces, p, n = faces[keep], p[keep], n[keep]/size[keep, None]
    print('Faces', len(faces), 'meshes', len(np.unique(faces['mesh'])))
    # The same scan with the same tint looks identical where two pieces meet.
    _, kind = np.unique(faces['name'], return_inverse=True)
    alike = np.where(np.isin(faces['name'], FLAT), kind.astype(np.int64)*2**32+faces['color'], -1)
    found: dict[tuple[str, str], list[tuple[float, Field]]] = defaultdict(list)
    for a, b in pairs(p, n, faces['mesh'], alike).tolist():
        axis = int(np.argmax(np.abs(n[a])))
        flat = [k for k in range(3) if k != axis]
        q, r = (p[a]-p[a, 0])[[0, 1, 3, 2]][:, flat], (p[b]-p[a, 0])[[0, 1, 3, 2]][:, flat]
        if (q.max(0) < r.min(0)).any() or (r.max(0) < q.min(0)).any():
            continue
        area = clip(q, r)/abs(n[a, axis])
        if area > least:
            title = sorted((faces['name'][a].decode(), faces['name'][b].decode()))
            small = a if np.ptp(p[a], 0).sum() < np.ptp(p[b], 0).sum() else b
            found[title[0], title[1]].append((area, np.r_[p[small].mean(0), n[a]]))
    total = 0
    for names, rows in sorted(found.items(), key=lambda t: -sum(r[0] for r in t[1])):
        rows.sort(key=lambda r: -r[0])
        total += len(rows)
        print('%-22s %-22s %5d  %.2f m2' % (*names, len(rows), sum(r[0] for r in rows)))
        for area, at in rows[:6]:
            print('      %.3f m2 at %.1f %.1f %.1f facing %.2f %.2f %.2f' % (area, *at))
    print('Overlapping pairs', total)
    return total


if __name__ == '__main__':
    root = Path(__file__).resolve().parents[1]
    sys.exit(main(root/'Build/faces.bin', float(sys.argv[1]) if len(sys.argv) > 1 else .004) > 0)
