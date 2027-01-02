"""The maple pass: a Japanese mountain road through a gorge, up to a pass and down six hairpins. Lengths are metres.

Usage: momiji.py folder          writes land, road, stream and far mountains.
       momiji.py folder plants   sets the trees.
       momiji.py folder <tool>   runs a tool of the first circuit with the places of this map, such as meadow, rails or race.
       momiji.py folder all      runs everything, trees and signs included, and then writes Ready.txt. This takes ten minutes.
The tools of the first circuit stay as they are, and so do its files."""
from concurrent.futures import ThreadPoolExecutor
from heapq import heapify, heappop, heappush
from importlib import import_module
from pathlib import Path
import struct
import subprocess
import sys
import numpy as np
from numpy.typing import NDArray
from PIL import Image
from scipy.ndimage import gaussian_filter, gaussian_filter1d, map_coordinates
from scipy.interpolate import LinearNDInterpolator
from scipy.spatial import cKDTree
import momiji_sites as sites
from momiji_sites import SPAN, Field, ease

CELLS = 1024
# Points across the water, and metres between two rows of it.
ACROSS, PACED = 15, sites.PACE
# Stretches of road, in metres from the line, that look at the volcano.
VIEWS = ((1420., 1630.), (2030., 2410.), (2640., 2850.))
# The volcano behind the pass: middle of the crater, height of its rim and radius there. Game/SurfacePolicy.hlsli knows the middle as well.
SUMMIT, PEAK, RIM = (-760., 2080.), 998., 94.
# Trees end below this height on it, and snow begins above. Relief.png holds the one below and the other above.
TREELINE, SNOW = 500., 520.
# The wooded mountains around it: x, z, height, width.
PEAKS = [(-1500, 1050, 420, 760), (350, 1560, 430, 700), (820, 1080, 400, 640), (1400, 480, 430, 720), (1350, -560, 340, 640),
         (-1450, 250, 430, 720), (-1400, -640, 300, 620), (150, 60, 170, 430), (-320, -1560, 330, 640), (700, -1480, 360, 680),
         (1900, 1250, 560, 900), (2150, -100, 520, 800), (1850, -1500, 480, 900), (-1150, -1980, 420, 800), (-2200, -450, 520, 820),
         (-2250, 1100, 560, 860), (300, -2350, 480, 900), (1300, 2250, 620, 900)]


def grid() -> tuple[Field, Field]:
    z, x = np.mgrid[SPAN/2:-SPAN/2:CELLS*1j, -SPAN/2:SPAN/2:CELLS*1j]
    return x, z


def noise(x: Field, z: Field, scale: float, rng: np.random.Generator) -> Field:
    k = int(SPAN/scale)+8
    return map_coordinates(rng.uniform(-1, 1, (k, k)), [(SPAN/2-z)/scale+3, (x+SPAN/2)/scale+3], order=3, mode='nearest')


def flood(h: Field, fixed: NDArray[np.bool_]) -> Field:
    """Fills every basin up to its lowest way out, with a slight fall towards it. All water then reaches the fixed places."""
    n = len(h)
    flat, done = h.ravel().tolist(), fixed.ravel().tolist()
    heap = [(flat[i], i) for i in np.flatnonzero(fixed.ravel()).tolist()]
    heapify(heap)
    while heap:
        high, i = heappop(heap)
        y, x = divmod(i, n)
        for b in range(max(y-1, 0), min(y+2, n)):
            for a in range(max(x-1, 0), min(x+2, n)):
                j = b*n+a
                if not done[j]:
                    done[j] = True
                    flat[j] = max(flat[j], high+.02)
                    heappush(heap, (flat[j], j))
    return np.array(flat).reshape(n, n)


def rivers(h: Field, lift: Field, fixed: NDArray[np.bool_], step: float, turns: int) -> tuple[Field, Field]:
    """Mountains as rain cuts them: the land rises, water gathers from cell to cell and wears its way down to the fixed places.
    Every slope ends up in a valley and every valley in the stream. Returns the height and the area that drains through every cell."""
    n = len(h)
    h, lift, hold = h.ravel().copy(), lift.ravel(), fixed.ravel()
    own = np.arange(n*n)
    row, col = np.divmod(own, n)
    ways = [(dy, dx, step*float(np.hypot(dy, dx))) for dy in (-1, 0, 1) for dx in (-1, 0, 1) if dy or dx]
    area = np.full(n*n, step*step)
    for _ in range(turns):
        # Water leaves every cell towards its lowest neighbour.
        best, to, size = np.zeros(n*n), own.copy(), np.ones(n*n)
        for dy, dx, long in ways:
            other = np.clip(row+dy, 0, n-1)*n+np.clip(col+dx, 0, n-1)
            fall = (h-h[other])/long
            better = fall > best
            best[better], to[better], size[better] = fall[better], other[better], long
        to[hold] = own[hold]
        depth, jump = (to != own).astype(np.int64), to.copy()
        while True:
            more = depth[jump]
            if not more.any():
                break
            depth += more
            jump = jump[jump]
        order = np.argsort(depth, kind='stable')
        edge = np.searchsorted(depth[order], np.arange(1, depth.max()+2))
        levels = [order[i:j] for i, j in zip(edge[:-1], edge[1:])]
        area = np.full(n*n, step*step)
        for ids in reversed(levels):
            np.add.at(area, to[ids], area[ids])
        h = np.where(hold, h, h+lift)
        for ids in levels:
            pull = np.sqrt(area[ids])/size[ids]
            h[ids] = np.minimum((h[ids]+pull*h[to[ids]])/(1+pull), h[to[ids]]+.76*size[ids])
    return h.reshape(n, n), area.reshape(n, n)


def volcano(x: Field, z: Field, rng: np.random.Generator) -> tuple[Field, Field, Field]:
    """A young volcano like Fuji: a broad level top with a crater, steep below the rim and ever gentler towards the foot, and countless gullies
    that run straight down and join on the way. Returns the height, how deep a place lies in a gully from -1 to 1, and the distance from the middle."""
    far = np.hypot(x-SUMMIT[0], z-SUMMIT[1])
    turn = np.arctan2(x-SUMMIT[0], z-SUMMIT[1])/(2*np.pi)

    def around(count: int, rows: int, grow: float, sway: float) -> Field:
        """Noise with so many waves around the mountain, which changes slowly downhill."""
        table = rng.uniform(-1, 1, (count+5, rows))
        table[count:] = table[:5]
        at = (turn+sway*noise(x, z, 380, rng)*ease((far-RIM)/500)) % 1
        return map_coordinates(table, [at*count+1, np.clip(far/grow, 0, rows-3)+1], order=3, mode='nearest').clip(-1, 1)
    # The eight summits stand on the rim, the highest in the west, left for those who come up the road.
    rim = RIM*(1+.10*around(7, 4, 4000, 0))
    below = np.maximum(far-rim, 0)
    west = .5+.5*np.cos(2*np.pi*turn-np.arctan2(-.88, -.47))
    teeth = around(17, 4, 4000, 0)
    top = PEAK-27+15*west**3+7*teeth+4*around(41, 4, 4000, 0)
    # Forty-four degrees below the rim, eighteen at the foot: a little steeper than the real one, because the road lies so close to it.
    cone = top-1250*(1-np.exp(-below/1315))
    # The outer lip is rounded, and the crater is a bowl with a flat floor.
    cone -= 5*np.exp(-below/16)*(far > rim)
    inside = np.clip((rim-far)/(.62*RIM), 0, 1)
    cone = np.where(far < rim, top-5-66*ease(inside*.5+.5*inside**2)*(1+.12*teeth), cone)
    depth = np.zeros_like(x)
    for count, rows, high, grow, start, sway in ((11, 6, 25., 620., 760., .020), (27, 8, 15., 380., 420., .012), (58, 10, 8., 260., 230., .007), (118, 12, 4., 190., 420., .004)):
        wave = around(count, rows, grow, sway)
        # Gullies are narrow and deep, the ribs between them broad.
        cut = 1.35*(1-np.abs(wave))**2.2-.50
        cone -= high*ease(below/start)*(1-.75*ease((below-900)/700))*cut
        depth += high*cut*(.35+.65*ease(below/start))
    return cone, np.clip(depth/26, -1, 1), far


def relief(road: Field, water: Field) -> tuple[Field, dict[str, Field]]:
    """Height of the land on the coarse grid, with the marks that the rain leaves."""
    from massif import erode
    rng = np.random.default_rng(77)
    x, z = grid()
    step = SPAN/(CELLS-1)
    flat = np.column_stack((x.ravel(), z.ravel()))
    near, k = cKDTree(road[:, ::2]).query(flat, workers=4)
    base, near = road[k, 1].reshape(x.shape), near.reshape(x.shape)
    # Close to the road the height follows from all its parts around, far away it does not matter.
    knot = road[::8]
    about = np.flatnonzero(near.ravel() < 300)
    d, i = cKDTree(knot[:, ::2]).query(flat[about], k=90, workers=4)
    w = 1/(d+7)**2.7
    w /= w.sum(1, keepdims=True)
    base.ravel()[about] = (w*knot[i, 1]).sum(1)
    base = gaussian_filter(base, 1.2)
    gap, k = cKDTree(water[:, [0, 2]]).query(flat, workers=4)
    gap, level = (gap-water[k, 3]).reshape(x.shape), water[k, 4].reshape(x.shape)
    wx = x+78*noise(x, z, 420, rng)+24*noise(x, z, 150, rng)
    wz = z+78*noise(x, z, 400, rng)+24*noise(x, z, 140, rng)
    mountains = np.zeros_like(x)
    for px, pz, high, width in PEAKS:
        mountains = np.maximum(mountains, high*ease(1-np.hypot(wx-px, wz-pz)/width/1.25))
    # How fast the land rises. Gentle ground below the village street, and the valley with the road stays open.
    lift = (13+.115*mountains+8*noise(x, z, 330, rng)).clip(5)*(.30+.70*ease((near-25)/330))*(.40+.60*ease((gap-10)/160))
    h = level+.05*gap+34*noise(x, z, 560, rng)+17*noise(x, z, 210, rng)+3*rng.random(x.shape)
    # The bridges hold the stream high above the valley that the rain would make beside it. A ridge parts the two, or the water would stand on a bank.
    above = k.reshape(x.shape) < int(np.argmax(cKDTree(road[:, ::2]).query(water[:, [0, 2]])[0] < 4))
    place, crest = 112+34*noise(x, z, 230, rng), 30+15*noise(x, z, 170, rng)
    divide = np.where(gap < place, crest*ease(.5*gap/place+.5*(gap/place)**2), crest-.58*(gap-place))+5*noise(x, z, 75, rng)*ease(gap/50)
    divide = np.where(above, level+.3+gaussian_filter(divide, 1.6), -99)
    for every, turns in ((4, 60), (2, 14)):
        part = np.s_[::every, ::every]
        water_, road_ = gap[part] < 3*every-4, near[part] < 9+3.5*every
        hold = water_ | road_
        # Away from the road the valley follows the stream, however high that comes from.
        bottom = np.where(near[part] < 150, np.minimum(level[part], base[part]), level[part])
        start = np.where(water_, bottom, np.where(road_, base[part], h[part]))
        small, area = rivers(flood(start, hold), lift[part], hold, step*every, turns)
        at = np.mgrid[0:CELLS, 0:CELLS]/every
        h = map_coordinates(small, at, order=3, mode='nearest')
        h += ease((near-50)/110)*(7*np.logaddexp(h/7, divide/7)-h)
    flow = map_coordinates(gaussian_filter(np.log(area), .7), at, order=1, mode='nearest')
    # The hillside passes through the road: above it on one side, below on the other. It falls the way the land around it does.
    broad = gaussian_filter(h, 60/step)
    down, right = np.gradient(broad, step)
    fall = np.column_stack([sites.sample(v, knot[:, 0], knot[:, 2]) for v in (right, -down)])
    ahead = np.roll(knot[:, ::2], -1, 0)-np.roll(knot[:, ::2], 1, 0)
    ahead /= np.linalg.norm(ahead, axis=1, keepdims=True)
    fall = gaussian_filter1d(fall-ahead*(fall*ahead).sum(1, keepdims=True), 6, axis=0, mode='wrap')
    steep = np.linalg.norm(fall, axis=1)
    run = sites.metres(road)[::8]
    town = ease((run-660)/220)*ease((6560-run)/160)
    fall *= ((.27+.24*ease(steep/.35))*ease(steep/.045)*(.12+.88*town)/np.maximum(steep, 1e-6))[:, None]
    across = ((flat[about, None]-knot[i, ::2])*fall[i]).sum(2)/(1+(d/105)**2)
    base.ravel()[about] = (w*(knot[i, 1]+across)).sum(1)
    base = gaussian_filter(base, 1.)
    side = ease((near-26)/190)
    h = gaussian_filter(base+side*(h-base), .7)
    # Away from the road the ridges wander, or they would follow the eight directions of the grid.
    drift = ease((np.minimum(near, gap)-20)/120)/step
    h = map_coordinates(h, [np.arange(CELLS)[:, None]-drift*(16*noise(x, z, 170, rng)+6*noise(x, z, 62, rng)), np.arange(CELLS)+drift*(16*noise(x, z, 180, rng)+6*noise(x, z, 66, rng))],
                        order=1, mode='nearest')
    h += ease((near-14)/80)*ease((gap-6)/70)*(6*noise(x, z, 90, rng)+2.5*noise(x, z, 31, rng))
    cone, gully, away = volcano(x, z, np.random.default_rng(1707))
    soft = 22.
    h = soft*np.logaddexp(h/soft, (cone-45)/soft)
    # Rain wears everything but the top.
    weight = ease((near-15)/70)*ease((gap-10)/40)*ease((away-170)/260)
    worn, visits, settled = erode(h, weight, step, rng, batches=14, drops=26000, life=50)
    h = h+weight*(worn-h)
    # The foot sinks into the range, the upper half stands as it is.
    h += ease((cone-470)/130)*(cone-h)
    h = np.maximum(h, 11)
    crown = np.unravel_index(int(np.argmax(np.where(away < 1.3*RIM, h, 0))), h.shape)
    flow = np.maximum(ease((flow-np.log(2500))/4.5), .8*ease(np.log1p(gaussian_filter(visits, .6))/np.log1p(np.percentile(visits, 99.6))))
    # Bare rubble in the steepest gullies of the cone and along the water.
    slope = np.hypot(*np.gradient(gaussian_filter(h, 1.2), step))
    slides = ease((h-360)/120)*ease((1500-away)/200)*(.45+.55*ease((gully+.2)/.6))
    talus = np.maximum(np.maximum(slides, .95*(1-ease((gap-1)/5))), .7*ease(gaussian_filter(settled, 1.1)/2.6-.5)*weight*ease((slope-.55)/.2))
    print(f'Volcano {h[crown]:.0f} m at x {x[crown]:.0f}, z {z[crown]:.0f}')
    # Where the first snow of the year lies: a cap with long tongues in the gullies, and dark ribs between them. One half is its edge.
    line = 640-88*gully+26*noise(x, z, 300, rng)
    snow = np.where((away < 1400) & (h > SNOW), .5+(h-line)/250*ease((h-SNOW)/16), 0)
    return h, {'flow': flow, 'talus': talus.clip(0, 1), 'snow': snow.clip(0, 1)}


def paint(h: Field, x: Field, z: Field, snow: Field) -> NDArray[np.uint8]:
    """Ground colour. Bright blue and red together mean snow for the tools that look at it."""
    rng = np.random.default_rng(31)
    slope = np.hypot(*np.gradient(h, SPAN/(CELLS-1)))
    rock = ease((slope-.62)/.5)
    base = np.array([34, 42, 16])+rock[..., None]*[24, 12, 34]+noise(x, z, 121, rng)[..., None]*[8, 6, 4]
    rgba = np.full((CELLS, CELLS, 4), 255, np.uint8)
    rgba[:, :, :3] = np.clip(base+ease((snow-.35)/.3)[..., None]*[155, 161, 171], 0, 255)
    return rgba


def far(folder: Path, h: Field) -> None:
    """Mountains outside the map. The shape comes from the first circuit, lower and wooded up to the top."""
    from bake import backdrop
    target = folder/'Ridges.bin'
    backdrop(target, h.astype('<f4'))
    raw = target.read_bytes()
    _, side, _ = struct.unpack('<4sIf', raw[:12])
    height = np.frombuffer(raw, '<f4', side*side, 12).reshape(side, side)
    rng = np.random.default_rng(5)
    height = np.where(height > -40, -40+(height+40)*.74, height)
    lift = gaussian_filter(rng.uniform(-1, 1, (side, side)), 3)
    color = np.full((side, side, 4), 255, np.uint8)
    color[..., :3] = np.clip(np.array([38, 40, 16])+(lift*90)[..., None]*[1, .6, .3], 8, 90)
    target.write_bytes(raw[:12]+height.astype('<f4').tobytes()+color.tobytes())


def land(folder: Path) -> None:
    from refine import refine
    folder.mkdir(parents=True, exist_ok=True)
    road = sites.route()
    road.astype('<f4').tofile(folder/'Circuit.bin')
    water = sites.stream(road)
    x, z = grid()
    h, marks = relief(road, water)
    h = sites.shape(x.ravel(), h.ravel(), z.ravel(), road, water).reshape(h.shape)
    rgba = paint(h, x, z, marks['snow'])
    np.rint(marks['snow']*255).astype('u1').tofile(folder/'Snow.bin')
    np.rint(np.stack([marks[k] for k in ('flow', 'talus')]).clip(0, 1)*255).astype('u1').tofile(folder/'Relief.bin')
    # Cells of two and a half metres near the road and the water, where the earthworks are.
    flat = np.column_stack((x.ravel(), z.ravel()))
    close = (cKDTree(road[:, ::2]).query(flat, workers=4)[0] < 62) | (cKDTree(water[:, [0, 2]]).query(flat, workers=4)[0] < 30)
    # The mesh tool wants its highest point at 1000 m, as on the first circuit. The volcano lends it one, which goes back below.
    lent = h.copy()
    top = np.unravel_index(int(h.argmax()), h.shape)
    lent[top] = 1000
    refine(folder/'Land.tri', lent.astype('<f4'), rgba, SPAN, close.reshape(h.shape))
    with (folder/'Land.tri').open('rb') as src:
        src.seek(4)
        count, corners = map(int, np.fromfile(src, '<u4', 2))
        src.seek(16+count*16)
        faces = np.fromfile(src, '<u4', corners).reshape(-1, 3).astype(np.int64)
    vertices = np.memmap(folder/'Land.tri', dtype='<f4', offset=16, mode='r+', shape=(count, 3))
    touched = np.hypot(vertices[:, 0]-x[top], vertices[:, 2]-z[top]) < 2*SPAN/(CELLS-1)
    vertices[touched, 1] = sites.sample(h, vertices[touched, 0].astype(float), vertices[touched, 2].astype(float))
    vertices[:, 1] = sites.shape(*vertices.T.astype(float), road, water)
    if not PEAK-30 < vertices[:, 1].max() < PEAK+15 or vertices[:, 1].min() < 8:
        raise ValueError(f'Unexpected heights: {vertices[:, 1].min():.1f} to {vertices[:, 1].max():.1f} m')
    vertices.flush()
    # No ground may stand in the road.
    d, k = cKDTree(road[:, ::2]).query(vertices[:, ::2], distance_upper_bound=sites.BENCH, workers=3)
    near = np.isfinite(d)
    high = float((vertices[near, 1]-road[k[near], 1]).max())
    if high > -.1:
        raise ValueError(f'The ground stands {high:.2f} m in the road')
    with (folder/'AlpineLake.bin').open('wb') as out:
        out.write(struct.pack('<4sIf', b'ALP1', CELLS, SPAN))
        out.write(h.astype('<f4').tobytes())
        out.write(rgba.tobytes())
    below = sites.shape(road[:, 0], road[:, 1].copy(), road[:, 2], road, water)
    bridges = sites.spans(road, below)
    bridges.astype('<f4').tofile(folder/'Bridges.bin')
    sites.table(road).astype('<f4').tofile(folder/'Places.bin')
    # Nothing of the first circuit stands here: its houses, piers, paths and plants of the shore.
    for name in ('Houses', 'Village', 'Piers', 'Paths', 'Habitat', 'Crags'):
        (folder/f'{name}.bin').write_bytes(b'')
    brook(folder, vertices, road, water, stones(folder, vertices, faces, road, water))
    far(folder, h)
    print(f'Road {sites.metres(road)[-1]:.0f} m, {road[:, 1].min():.0f} to {road[:, 1].max():.0f} m high, bridges', bridges.round().tolist())


def stones(folder: Path, vertices: NDArray[np.float32], faces: NDArray[np.int64], road: Field, water: Field) -> Field:
    """Boulders in the bed of the stream and fallen blocks beside the road: x, y, z and size."""
    rng = np.random.default_rng(9)
    line = water[:, [0, 2]]
    ahead = np.gradient(line, axis=0)
    ahead /= np.linalg.norm(ahead, axis=1, keepdims=True)
    away = cKDTree(road[:, ::2]).query(line)[0]
    rows: list[Field] = []
    # Blocks as high as a man hold the rapids up. Smaller ones lie everywhere, most of them on the gravel and along the edges.
    for per, low, high, lean in ((.34, .75, 1.95, 1), (.55, .34, .85, .5), (.9, .16, .42, 0)):
        chance = PACED*per*(1-lean+lean*water[:, 8])*ease((520-away)/90)*(.55+.45*ease((260-away)/80))
        k = np.flatnonzero(rng.random(len(water)) < chance)
        side = rng.uniform(-1, 1, len(k))
        side = np.sign(side)*np.abs(side)**(.9 if lean == 1 else .55)*1.08
        size = low+(high-low)*rng.random(len(k))**1.9
        q = line[k]+np.column_stack((ahead[k, 1], -ahead[k, 0]))*(side*water[k, 3])[:, None]+ahead[k]*rng.uniform(-.6, .6, (len(k), 1))
        rows.append(np.column_stack((q[:, 0], water[k, 1]+sites.bed(side.clip(-1, 1), q[:, 0], q[:, 1], water[k]), q[:, 1], size)))
    bed = np.vstack(rows)
    # None touches another by more than a third, the large ones come first.
    keep: list[int] = []
    tree = cKDTree(bed[:, ::2])
    taken = np.zeros(len(bed), bool)
    for i in np.argsort(-bed[:, 3], kind='stable'):
        if not taken[i]:
            keep.append(int(i))
            around = np.array(tree.query_ball_point(bed[i, ::2], bed[i, 3]*1.9))
            taken[around[np.hypot(*(bed[around][:, ::2]-bed[i, ::2]).T) < .72*(bed[around, 3]+bed[i, 3])]] = True
    bed = bed[np.sort(keep)]
    bed = bed[cKDTree(road[:, ::2]).query(bed[:, ::2])[0] > 1]
    spot = rng.integers(len(faces), size=900000)
    p = vertices[faces[spot]].mean(1).astype(float)
    dry = cKDTree(road[:, ::2]).query(p[:, ::2], distance_upper_bound=40, workers=3)[0]
    wet = np.full(len(p), np.inf)
    ids, _, gap, _ = sites.beds(p[:, ::2], water, 40)
    wet[ids] = gap
    bank = np.flatnonzero((dry > 10.5) & (dry < 30) & (wet > 6))
    _, first = np.unique(np.floor(p[bank][:, ::2]/17).astype(int), axis=0, return_index=True)
    bank = bank[np.sort(first)]
    bank = bank[rng.random(len(bank)) < .45]
    # Cobbles on the banks, most of them close to the water and only a few high up.
    # Only where somebody on the road could see them.
    beside = cKDTree(road[:, ::2]).query(p[:, ::2], distance_upper_bound=170, workers=3)[0]
    shore = np.flatnonzero((wet > -.3) & (wet < 11) & (beside < 165))
    shore = rng.choice(shore, 60000)
    u, v = np.sqrt(rng.random((len(shore), 1))), rng.random((len(shore), 1))
    a, b, c = (vertices[faces[spot[shore], k]].astype(float) for k in range(3))
    p = np.vstack((p, a*(1-u)+b*u*(1-v)+c*u*v))
    wet = np.r_[wet, wet[shore]]
    shore = np.arange(len(p)-len(shore), len(p))
    shore = shore[rng.random(len(shore)) < np.exp(-np.maximum(wet[shore], 0)/2.6)]
    _, first = np.unique(np.floor(p[shore][:, ::2]/.8).astype(int), axis=0, return_index=True)
    shore = shore[np.sort(first)]
    shore = shore[rng.permutation(len(shore))[:5400]]
    cobble = np.column_stack((p[shore], (.14+.52*rng.random(len(shore))**2.6)*(1-.05*np.maximum(wet[shore], 0))))
    all_ = np.vstack((bed, cobble, np.column_stack((p[bank], rng.uniform(.3, 1.3, len(bank))))[:700]))
    all_.astype('<f4').tofile(folder/'Stones.bin')
    print('Boulders in the stream', len(bed), 'on its banks', len(cobble), 'beside the road', len(all_)-len(bed)-len(cobble))
    return bed


def brook(folder: Path, vertices: NDArray[np.float32], road: Field, water: Field, rocks: Field) -> None:
    """Stream.bin: the surface of the water as rows from bank to bank. Every row holds x, y, z, the direction of the current, how steeply it falls and
    half its width, then at ACROSS places the depth, the white water that the boulders make, and how far the place lies up or down the current, so that
    no fall is a straight line. Rows lie closer where drivers can see them."""
    line = water[:, [0, 2]]
    ahead = np.gradient(gaussian_filter1d(line, 2, axis=0, mode='nearest'), axis=0)
    ahead /= np.linalg.norm(ahead, axis=1, keepdims=True)
    away = cKDTree(road[:, ::2]).query(line)[0]
    pick = [0]
    for i in range(1, len(water)):
        if i-pick[-1] >= (1 if away[i] < 330 else 4) or i == len(water)-1:
            pick.append(i)
    row, way = water[pick], ahead[pick]
    wide = row[:, 3]+2.2
    spot = np.linspace(-1, 1, ACROSS)
    run = np.array(pick)*sites.PACE
    rng = np.random.default_rng(23)
    slip = sum(far*map_coordinates(rng.uniform(-1, 1, (int(run[-1]/long)+4, 9)), np.meshgrid(run/long+1, (spot+1)*wave+1, indexing='ij'), order=3)
               for far, long, wave in ((2.6, 11., 1.3), (1.1, 6., 2.9)))
    q = row[:, None, [0, 2]]+np.column_stack((way[:, 1], -way[:, 0]))[:, None]*(wide[:, None]*spot)[..., None]+way[:, None]*slip[..., None]
    near = vertices[cKDTree(line).query(vertices[:, ::2], distance_upper_bound=22, workers=4)[0] < 22].astype(float)
    ground = LinearNDInterpolator(near[:, ::2], near[:, 1])(q.reshape(-1, 2)).reshape(q.shape[:2])
    deep = row[:, 1, None]-ground
    if not np.isfinite(deep).all():
        raise ValueError('The stream leaves the land')
    fall = gaussian_filter1d(-np.gradient(water[:, 1], sites.PACE), 1.5)[pick]
    foam = np.zeros(deep.shape)
    for x, _, z, size in rocks[rocks[:, 3] > .3]:
        k = np.flatnonzero(np.abs(row[:, [0, 2]]-[x, z]).max(1) < 14)
        to = q[k]-[x, z]
        down = (to*way[k][:, None]).sum(2)/size
        across = (to[..., 0]*way[k, 1, None]-to[..., 1]*way[k, 0, None])/size
        # A cushion in front of every stone and a white tail behind it.
        tail = np.exp(-np.square(across/(.85+.16*np.maximum(down, 0))))*np.where(down > 0, np.exp(-down/3.4), np.exp(-np.square(down/.95)))
        foam[k] = np.maximum(foam[k], tail*ease((fall[k, None]-.004)/.10)*min(1, size/.8))
    data = np.column_stack((row[:, :3], way, fall, wide, deep, foam, slip)).astype('<f4')
    data.tofile(folder/'Stream.bin')
    seen = away[pick] < 330
    print(f'Stream {len(data)} rows, {100*(deep[seen] > 0).mean():.0f} % of the bed near the road under water, {deep[seen].max():.1f} m deep, fall up to {fall.max():.2f}')


def outlook(p: Field, road: Field) -> NDArray[np.bool_]:
    """Trees that would hide the volcano where the road runs towards it. Nothing grows there but grass and shrubs."""
    hides = np.zeros(len(p), bool)
    run = np.r_[0, np.cumsum(np.hypot(*np.diff(road[:, ::2], axis=0).T))]
    for first, last in VIEWS:
        for at in np.arange(first, last, 10.):
            eye = road[np.searchsorted(run, at)]
            to = np.array(SUMMIT)-eye[::2]
            away = np.hypot(*to)
            to /= away
            d = p-eye
            ahead, aside = d[:, 0]*to[0]+d[:, 2]*to[1], np.abs(d[:, 0]*to[1]-d[:, 2]*to[0])
            # The lower edge of the cinders, 660 m from the middle of the mountain.
            sight = (545-eye[1])/(away-660)
            hides |= (ahead > 0) & (ahead < 520) & (aside < 5+.15*ahead) & (d[:, 1]+17 > sight*ahead)
    return hides


def plants(folder: Path) -> None:
    """Forest.bin holds the wood on the mountains, Fir.bin the trees near the road and Orchard.bin the maples along road and stream."""
    rng = np.random.default_rng(8107)
    road = np.fromfile(folder/'Circuit.bin', '<f4').reshape(-1, 3).astype(float)
    water = sites.stream(road)
    with (folder/'Land.tri').open('rb') as src:
        src.seek(4)
        count, corners = map(int, np.fromfile(src, '<u4', 2))
        src.seek(16)
        pos = np.fromfile(src, '<f4', count*3).reshape(-1, 3)
        src.seek(16+count*16)
        faces = np.fromfile(src, '<u4', corners).reshape(-1, 3)
    a, b, c = (pos[faces[:, k]] for k in range(3))
    normal = np.cross(c-a, b-a)
    size = np.linalg.norm(normal, axis=1)
    up, area = normal[:, 1]/size, normal[:, 1]/2
    middle = (a+b+c)/3
    way = cKDTree(road[:, ::2]).query(middle[:, ::2], workers=4)[0]
    x, y, z = middle.T.astype(float)
    # Small clearings, and none of the big trees on the slides of the volcano.
    gaps = .6*noise(x, z, 210, rng)+.4*noise(x, z, 70, rng)
    wood = ease((gaps+.78)/.30)*ease((up-.60)/.16)*(1-ease((y-690-150*gaps)/130))
    # On the volcano the wood thins out and ends, ragged, below the bare cinders.
    wood *= np.where(np.hypot(x-SUMMIT[0], z-SUMMIT[1]) < 1500, (1-ease((y-390-80*gaps)/90))*(y < TREELINE), 1)
    # One tree for every 34 square metres beside the road and for every 108 far away, where the crowns merge.
    each = 34+74*ease((way-380)/700)
    found: list[Field] = []
    for start in range(0, len(faces), 200000):
        part = slice(start, start+200000)
        rate = area[part]*wood[part]/each[part]*(way[part] > 9)
        n = np.floor(rate+rng.random(len(rate))).astype(int)
        ids = np.repeat(np.arange(len(rate)), n)
        u, v = rng.random((2, len(ids), 1))
        u = np.sqrt(u)
        found.append(a[part][ids]*(1-u)+b[part][ids]*u*(1-v)+c[part][ids]*u*v)
    p = np.concatenate(found).astype(float)
    rng.shuffle(p)
    # Trunks keep their distance from each other.
    _, first = np.unique(np.floor(p[:, ::2]/3.3).astype(int), axis=0, return_index=True)
    p = p[np.sort(first)]
    p = p[~sites.blocked(p[:, ::2], road, 1.5)]
    p = p[~outlook(p, road)]
    way = cKDTree(road[:, ::2]).query(p[:, ::2], workers=4)[0]
    wet = cKDTree(water[:, [0, 2]]).query(p[:, ::2], workers=4)[0]
    p, way, wet = p[way > 8.9], way[way > 8.9], wet[way > 8.9]
    share = ease((34-way)/26)*.72+.5*ease((26-wet)/14)*(way < 900)
    lot = rng.random(len(p))
    maple = lot < np.minimum(share, .85)
    close = ~maple & (way < 42)
    rest = ~maple & ~close
    forest = p[rest]
    if len(forest) > 290000:
        raise ValueError(f'{len(forest)} trees are too many')
    for name, part in (('Forest', forest), ('Fir', p[close]), ('Orchard', p[maple])):
        part.astype('<f4').tofile(folder/f'{name}.bin')
        print(name, len(part))


def shared(folder: Path, name: str) -> None:
    """Runs a tool of the first circuit here."""
    sys.modules['transit'] = sites
    tool = import_module(name)
    if name == 'race':
        tool.START, tool.SECTORS, tool.HALF = sites.START, sites.SECTORS, 3.35
        tool.NAME, tool.CLUB, tool.LINE = 'MOMIJI PASS', 'TOUGE CLUB', 'AUTUMN MOUNTAIN ROAD   6.77 KM'
    if name == 'lamps':
        # Only masts. The bridges get lanterns of their own.
        tool.ROOF, tool.NETS, tool.TERRACES, tool.DECK = (-2., -1.), (-2., -1.), (), 1
        every = tool.place

        def masts(where: Path) -> Field:
            rows = every(where)
            return rows[rows[:, 11] != tool.BRIDGE]
        tool.place = masts
    if name == 'rails':
        tool.SHELTERS, tool.DROP, tool.GRID = (), 2.2, 40
    if name == 'daylight':
        tool.bake(folder, Path(__file__).resolve().parents[1]/'Assets/Sky/moods.txt')
        # No crown stands above the line of the trees, so the channel of the crowns holds the snow up there.
        masks = np.array(Image.open(folder/'Relief.png'))
        h = np.fromfile(folder/'AlpineLake.bin', '<f4', CELLS*CELLS, offset=12).reshape(CELLS, CELLS)
        x, z = grid()
        up = (h > (TREELINE+SNOW)/2) & (np.hypot(x-SUMMIT[0], z-SUMMIT[1]) < 1500)
        masks[..., 2] = np.where(up, np.fromfile(folder/'Snow.bin', 'u1').reshape(CELLS, CELLS), masks[..., 2])
        Image.fromarray(masks).save(folder/'Relief.png', compress_level=3)
    elif name in ('race', 'rails'):
        tool.main(folder)
    elif name == 'meadow':
        tool.bake(folder)
        # The loose stone is made for wide slopes of scree. On the narrow banks of the stream lie the boulders and cobbles of stones() instead.
        raw = np.memmap(folder/'Meadow.bin', np.uint8, 'r+')
        side = int(np.frombuffer(raw[4:8].tobytes(), '<u4')[0])
        cover = raw[16+2*side*side:]
        loose = np.flatnonzero(cover > 127)
        at = np.column_stack((loose % (2*side), loose//(2*side)))
        ids = sites.beds((at+.5)*SPAN/(2*side)-SPAN/2, sites.stream(sites.route()), 30)[0]
        cover[loose[ids]] = 0
        raw.flush()
        print('Loose stone left out beside the stream', len(ids))
    else:
        {'shrubs': lambda: tool.plant(folder), 'cliffs': lambda: tool.build(folder),
         'lamps': lambda: tool.write(folder), 'skyline': lambda: tool.bake(folder), 'rockface': lambda: tool.bake(folder)}[name]()


def everything(folder: Path) -> None:
    """All steps in their order. Those that do not need each other run side by side."""
    here = Path(__file__).resolve().parent

    def run(*words: str) -> None:
        done = subprocess.run([sys.executable, '-B', str(here/words[0]), *words[1:]], capture_output=True, text=True, encoding='utf-8', errors='replace')
        print(*words[-1:], (done.stdout.strip().splitlines() or [''])[-1][:160], flush=True)
        if done.returncode:
            raise RuntimeError(f'{" ".join(words)} failed: {done.stderr[-800:]}')

    def steps(*names: str) -> None:
        for name in names:
            run('momiji.py', str(folder), name)

    folder.mkdir(parents=True, exist_ok=True)
    (folder/'Ready.txt').unlink(missing_ok=True)
    steps('land')
    with ThreadPoolExecutor(4) as side:
        first = [side.submit(steps, 'plants', 'meadow'), side.submit(steps, 'cliffs'), side.submit(steps, 'rockface', 'race'),
                 side.submit(lambda: [run('momiji_trees.py', str(folder.parent/'Vegetation'), str(folder)), run('momiji_signs.py', str(folder))])]
        for job in first:
            job.result()
        for job in [side.submit(steps, name) for name in ('rails', 'lamps', 'shrubs')]:
            job.result()
    steps('daylight', 'skyline')
    (folder/'Ready.txt').write_text('complete\n', encoding='utf-8')


if __name__ == '__main__':
    target = Path(sys.argv[1])
    task = sys.argv[2] if len(sys.argv) > 2 else 'land'
    if task == 'all':
        everything(target)
    elif task in ('land', 'plants'):
        {'land': land, 'plants': plants}[task](target)
    else:
        shared(target, task)
