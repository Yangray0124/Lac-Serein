"""Decides where the floodlights of the circuit stand and works out the light they throw on the land.

Usage: lamps.py folder. Writes Lamps.bin: b'LMP1', number of rows, range in metres, outer and inner cone in degrees, then rows of
foot, head and aim as x y z, metres along the road, metres to its right, kind and candela. Kind 0 is a mast, 1 the lamps on the bridge
and 2 a pole on a retaining wall. Game/Lighting.h turns the nearest ones into real lights, Tools/daylight.py bakes the rest."""
from pathlib import Path
import sys
import numpy as np
from numpy.typing import NDArray
from scipy.ndimage import map_coordinates
from scipy.spatial import cKDTree
import transit

Field = NDArray[np.float64]
MAST, BRIDGE, WALL = range(3)
SPACING, TALL, REACH = 42., 10.5, 72.
OUTER, INNER = 73., 46.
POWER = {MAST: 1750., BRIDGE: 520., WALL: 1500.}
# The bridge has lamps of its own, see Game/Scenery.h: every 30 m on the first and last 90 points of the road.
DECK, STEP, ARM = 90, 30., (6.55, 5.6, 4.99)
# Rockfall gallery with lamps inside, then the nets on the mountain side of the road before and after it.
ROOF, NETS = (3828., 4082.), (3640., 4210.)
# Lookouts over the lake from Game/Districts.h: metres along the road, on its left.
TERRACES = (980., 2405., 6130., 7735., 9130.)
# Brightest value of the baked map. Game/SurfacePolicy.hlsli uses the same number.
FULL = 16.


class Road:
    """Centre line with distances, and the ground beside it."""
    line: Field
    right: Field
    run: Field
    lap: float
    step: float
    land: Field

    def __init__(self, folder: Path) -> None:
        self.line = np.fromfile(folder/'Circuit.bin', '<f4').reshape(-1, 3).astype(float)
        ahead = np.roll(self.line, -1, 0)-np.roll(self.line, 1, 0)
        size = np.hypot(ahead[:, 0], ahead[:, 2])
        self.right = np.column_stack((ahead[:, 2]/size, -ahead[:, 0]/size))
        parts = np.hypot(*(np.roll(self.line, -1, 0)-self.line)[:, [0, 2]].T)
        self.run = np.r_[0, np.cumsum(parts)[:-1]]
        self.lap = float(parts.sum())
        with (folder/'Meadow.bin').open('rb') as source:
            if source.read(4) != b'MDW3':
                raise ValueError('Meadow.bin has another format')
            cells = int(np.fromfile(source, '<u4', 1)[0])
            self.step, low = (float(v) for v in np.fromfile(source, '<f4', 2))
            self.land = np.fromfile(source, '<u2', cells*cells).reshape(cells, cells)/64+low

    def at(self, s: float, side: float) -> Field:
        """Point at road level."""
        i = int(np.searchsorted(self.run, s % self.lap, 'right'))-1
        j = (i+1) % len(self.line)
        t = (s % self.lap-self.run[i])/((self.run[j]-self.run[i]) % self.lap)
        p = self.line[i]+(self.line[j]-self.line[i])*t
        r = self.right[i]+(self.right[j]-self.right[i])*t
        r /= np.linalg.norm(r)
        return np.array([p[0]+r[0]*side, p[1], p[2]+r[1]*side])

    def ground(self, p: Field) -> float:
        n = len(self.land)
        return float(map_coordinates(self.land, [[p[2]/self.step+n/2-.5], [p[0]/self.step+n/2-.5]], order=1)[0])


def place(folder: Path) -> Field:
    """Rows of Lamps.bin."""
    road = Road(folder)
    trees = cKDTree(np.concatenate([np.fromfile(folder/(k+'.bin'), '<f4').reshape(-1, 3) for k in ('Forest', 'Fir', 'Orchard')])[:, ::2])
    homes = cKDTree(np.concatenate([np.fromfile(folder/(k+'.bin'), '<f4').reshape(-1, 5) for k in ('Houses', 'Village')])[:, :2])
    centre = cKDTree(road.line[:, ::2])
    shops = transit.courts(road.line)
    rows: list[list[float]] = []

    def add(s: float, side: float, foot: Field, tall: float, reach: float, kind: int) -> None:
        head, aim = road.at(s, side-np.sign(side)*reach), road.at(s, -np.sign(side)*1.4)
        head[1] += tall
        rows.append([*foot, *head, *aim, s, side, kind, POWER[kind]])

    # The same steps as in Game/Scenery.h.
    due = 0.
    for i, s in enumerate(road.run):
        if s >= due:
            due += STEP
            if i < DECK or i >= len(road.run)-DECK:
                add(s, ARM[0], road.at(s, ARM[0]), ARM[1], ARM[0]-ARM[2], BRIDGE)
    first, last = road.run[DECK]+14, road.run[-DECK]-14
    count = round((last-first)/SPACING)
    walls = 0
    for k, s0 in enumerate(np.linspace(first, last, count+1)):
        if ROOF[0] < s0 < ROOF[1]:
            continue
        way = 1 if k % 2 else -1
        best: tuple[float, float, float, Field] | None = None
        for shift in np.arange(-14, 14.1, 2):
            for side in (10.7, -10.7, 9.1, -9.1):
                s = s0+shift
                p = road.at(s, side)
                g = road.ground(p)
                if not -4.5 < g-p[1] < 3 or g < .5:
                    continue
                if side < 0 and any(abs(s-t) < 11 for t in TERRACES) or side > 0 and NETS[0] < s < NETS[1]:
                    continue
                q = p[None, ::2]
                if transit.blocked(q, road.line, 1.)[0] or any(transit.outside(q, shop)[0] < 1.5 for shop in shops):
                    continue
                # Where the road bends back on itself the foot must not end up on the other part.
                if centre.query(q)[0][0] < abs(side)-.8:
                    continue
                near, house = trees.query(q)[0][0], homes.query(q)[0][0]
                if near < 2.4 or house < 11:
                    continue
                cost = abs(shift)*.12+(3. if side*way < 0 else 0)+(1.2 if abs(side) < 10 else 0)+abs(g-p[1])*.35+max(0, 5-near)*.8
                if best is None or cost < best[0]:
                    best = cost, s, side, np.array([p[0], g, p[2]])
        if best:
            _, s, side, foot = best
            add(s, side, foot, TALL, 1.9 if abs(side) > 10 else 1.2, MAST)
        else:
            # Steep on both sides: a pole on the wall beside the guard rail.
            walls += 1
            side = -7.95 if not NETS[0] < s0 < NETS[1] else -8.
            foot = road.at(s0, side)
            add(s0, side, foot, TALL-1.2, 1.4, WALL)
    out = np.array(rows)
    masts = np.sort(out[out[:, 11] != BRIDGE, 9])
    gaps = np.diff(masts)
    print(f'{len(masts)} floodlights, {walls} of them on walls, {len(out)-len(masts)} bridge lamps, widest gap {gaps.max():.0f} m, median {np.median(gaps):.0f} m')
    if len(masts) < 150 or np.sort(gaps)[-2] > 80:
        raise ValueError('Dark stretches along the circuit')
    return out


def write(folder: Path) -> None:
    rows = place(folder)
    with (folder/'Lamps.bin').open('wb') as out:
        out.write(b'LMP1')
        np.array([len(rows)], '<u4').tofile(out)
        np.array([REACH, OUTER, INNER], '<f4').tofile(out)
        rows.astype('<f4').tofile(out)


def read(folder: Path) -> Field:
    with (folder/'Lamps.bin').open('rb') as source:
        if source.read(4) != b'LMP1':
            raise ValueError('Lamps.bin has another format')
        n = int(np.fromfile(source, '<u4', 1)[0])
        np.fromfile(source, '<f4', 3)
        return np.fromfile(source, '<f4', n*13).reshape(n, 13).astype(float)


def spill(folder: Path, height: NDArray[np.float32], span: float) -> NDArray[np.float32]:
    """Light of the floodlights and, second, of the lamps at the houses on a height map whose first row is the north edge.
    It falls off like in the shader. Posts and trees stand upright, so slopes away from a lamp still get a share."""
    n = len(height)
    cell = span/(n-1)
    gz, gx = np.gradient(height, cell)
    size = np.sqrt(gx*gx+gz*gz+1)
    out = np.zeros((2, n, n), np.float32)
    inner, outer = np.cos(np.radians([INNER, OUTER]))

    def shine(layer: int, head: Field, aim: Field | None, power: float, reach: float) -> None:
        col, row = (head[0]+span/2)/cell, (span/2-head[2])/cell
        r = int(np.ceil(reach/cell))
        a, b = slice(max(int(row)-r, 0), min(int(row)+r+2, n)), slice(max(int(col)-r, 0), min(int(col)+r+2, n))
        z, x = np.mgrid[a, b]
        d = np.stack([head[0]-(x*cell-span/2), head[1]-height[a, b], head[2]-(span/2-z*cell)])
        far = np.maximum((d*d).sum(0), 1)
        d /= np.sqrt(far)
        shine_ = power*np.clip(1-(far/reach**2)**2, 0, 1)/far
        if aim is not None:
            way = (aim-head)/np.linalg.norm(aim-head)
            shine_ *= np.clip((-(d*way[:, None, None]).sum(0)-outer)/(inner-outer), 0, 1)**2
        # Rows run south, so the slope along z changes its sign.
        facing = np.clip((-gx[a, b]*d[0]+d[1]+gz[a, b]*d[2])/size[a, b], 0, 1)
        out[layer, a, b] += shine_*(.3+.7*facing)

    for row in read(folder):
        shine(0, row[3:6], row[6:9], row[12], REACH)
    # The lamps beside the doors, see Game/Scenery.h.
    for name, every, up, front in (('Houses', 1, 2.5, 5.2), ('Village', 2, 2.7, 5.4)):
        for x, z, y, tx, tz in np.fromfile(folder/(name+'.bin'), '<f4').reshape(-1, 5)[::every].astype(float):
            shine(1, np.array([x-tz*front, y+up, z+tx*front]), None, 46., 17.)
    return out


if __name__ == '__main__':
    write(Path(sys.argv[1]))
