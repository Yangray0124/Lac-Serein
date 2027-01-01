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
from scipy.ndimage import gaussian_filter, gaussian_filter1d, map_coordinates
from scipy.spatial import cKDTree
import momiji_sites as sites
from momiji_sites import SPAN, Field, ease

CELLS = 1024
# The volcano behind the pass and the wooded mountains around it: x, z, height, width.
SUMMIT = (-760., 2080.)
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
    gap, k = cKDTree(water[:, ::2]).query(flat, workers=4)
    gap, level = gap.reshape(x.shape), water[k, 1].reshape(x.shape)
    wx = x+78*noise(x, z, 420, rng)+24*noise(x, z, 150, rng)
    wz = z+78*noise(x, z, 400, rng)+24*noise(x, z, 140, rng)
    mountains = np.zeros_like(x)
    for px, pz, high, width in PEAKS:
        mountains = np.maximum(mountains, high*ease(1-np.hypot(wx-px, wz-pz)/width/1.25))
    # How fast the land rises. Gentle ground below the village street, and the valley with the road stays open.
    lift = (13+.115*mountains+8*noise(x, z, 330, rng)).clip(5)*(.30+.70*ease((near-25)/330))*(.40+.60*ease((gap-10)/160))
    h = level+.05*gap+34*noise(x, z, 560, rng)+17*noise(x, z, 210, rng)+3*rng.random(x.shape)
    for every, turns in ((4, 60), (2, 14)):
        part = np.s_[::every, ::every]
        water_, road_ = gap[part] < 3+3*every, near[part] < 9+3.5*every
        hold = water_ | road_
        start = np.where(water_, np.minimum(level[part], base[part]), np.where(road_, base[part], h[part]))
        small, area = rivers(flood(start, hold), lift[part], hold, step*every, turns)
        at = np.mgrid[0:CELLS, 0:CELLS]/every
        h = map_coordinates(small, at, order=3, mode='nearest')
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
    h += ease((near-14)/80)*(6*noise(x, z, 90, rng)+2.5*noise(x, z, 31, rng))
    # A cone with gullies of uneven width, like the sacred mountain above Nikko. Broad shoulders carry it into the range.
    away = np.hypot(x-SUMMIT[0], z-SUMMIT[1])
    angle = (np.arctan2(x-SUMMIT[0], z-SUMMIT[1])+.10*noise(x, z, 420, rng))/(2*np.pi) % 1
    far = away+30*noise(x, z, 260, rng)*ease(away/400)
    lines = [rng.uniform(-1, 1, (count+4, 6)) for count in (11, 29, 67)]
    grooves = np.zeros_like(x)
    for table, high, grow in zip(lines, (66., 24., 7.), (900., 560., 330.)):
        count = len(table)-4
        table[count:] = table[:4]
        # Ridges between the gullies are sharp, the gullies rounded.
        grooves -= high*ease(far/grow)*np.abs(map_coordinates(table, [angle*count+1.5, np.clip(far/700, 0, 4)+.5], order=3, mode='nearest'))**.8
    cone = 1000*np.clip(1-far/1820, 0, 1)**1.58+grooves*ease((1560-far)/600)
    soft = 22.
    h = soft*np.logaddexp(h/soft, (cone-45)/soft)
    weight = ease((near-15)/70)*ease((gap-10)/40)
    worn, visits, settled = erode(h, weight, step, rng, batches=14, drops=26000, life=50)
    h = h+weight*(worn-h)
    h = np.minimum(h, 985)
    crown = np.unravel_index(int(np.argmin(away)), away.shape)
    # A small crater rim ends in the highest point.
    top = 1000-away*.60-ease(away/40)*5
    h += (1-ease((away-40)/130))*(top-h)
    h = np.clip(h, 15, 994)
    h[crown] = 1000
    flow = np.maximum(ease((flow-np.log(2500))/4.5), .8*ease(np.log1p(gaussian_filter(visits, .6))/np.log1p(np.percentile(visits, 99.6))))
    # Bare rubble in the steepest gullies of the cone and along the water.
    slope = np.hypot(*np.gradient(gaussian_filter(h, 1.2), step))
    slides = ease((h-430)/160)*ease((slope-.62)/.25)*ease((flow-.35)/.35)
    talus = np.maximum(np.maximum(slides, .9*(1-ease((gap-sites.CHANNEL-1)/6))), .7*ease(gaussian_filter(settled, 1.1)/2.6-.5)*weight*ease((slope-.55)/.2))
    return h, {'flow': flow, 'talus': talus.clip(0, 1)}


def paint(h: Field, x: Field, z: Field) -> NDArray[np.uint8]:
    """Ground colour. Bright blue and red together mean snow for the shader: the first of the year, on the summit."""
    rng = np.random.default_rng(31)
    slope = np.hypot(*np.gradient(h, SPAN/(CELLS-1)))
    rock = ease((slope-.62)/.5)
    snow = ease((h-800+55*noise(x, z, 130, rng)+22*noise(x, z, 34, rng)-110*ease((slope-.75)/.5))/95)
    base = np.array([34, 42, 16])+rock[..., None]*[24, 12, 34]+noise(x, z, 121, rng)[..., None]*[8, 6, 4]
    rgba = np.full((CELLS, CELLS, 4), 255, np.uint8)
    rgba[:, :, :3] = np.clip(base+snow[..., None]*[155, 161, 171], 0, 255)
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
    rgba = paint(h, x, z)
    np.rint(np.stack([marks[k] for k in ('flow', 'talus')]).clip(0, 1)*255).astype('u1').tofile(folder/'Relief.bin')
    # Cells of two and a half metres near the road and the water, where the earthworks are.
    flat = np.column_stack((x.ravel(), z.ravel()))
    close = (cKDTree(road[:, ::2]).query(flat, workers=4)[0] < 62) | (cKDTree(water[:, ::2]).query(flat, workers=4)[0] < 30)
    refine(folder/'Land.tri', h.astype('<f4'), rgba, SPAN, close.reshape(h.shape))
    with (folder/'Land.tri').open('rb') as src:
        src.seek(4)
        count, corners = map(int, np.fromfile(src, '<u4', 2))
        src.seek(16+count*16)
        faces = np.fromfile(src, '<u4', corners).reshape(-1, 3).astype(np.int64)
    vertices = np.memmap(folder/'Land.tri', dtype='<f4', offset=16, mode='r+', shape=(count, 3))
    exact = sites.shape(*vertices.T.astype(float), road, water)
    peak = int(vertices[:, 1].argmax())
    vertices[:, 1] = exact
    if vertices[peak, 1] != 1000 or vertices[:, 1].min() < 8:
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
    water.astype('<f4').tofile(folder/'Stream.bin')
    sites.table(road).astype('<f4').tofile(folder/'Places.bin')
    # Nothing of the first circuit stands here: its houses, piers, paths and plants of the shore.
    for name in ('Houses', 'Village', 'Piers', 'Paths', 'Habitat', 'Crags'):
        (folder/f'{name}.bin').write_bytes(b'')
    stones(folder, vertices, faces, road, water)
    far(folder, h)
    print(f'Road {sites.metres(road)[-1]:.0f} m, {road[:, 1].min():.0f} to {road[:, 1].max():.0f} m high, bridges', bridges.round().tolist())


def stones(folder: Path, vertices: NDArray[np.float32], faces: NDArray[np.int64], road: Field, water: Field) -> None:
    """Boulders in the bed of the stream and fallen blocks beside the road: x, y, z and size."""
    rng = np.random.default_rng(9)
    p = vertices[faces[rng.integers(len(faces), size=900000)]].mean(1).astype(float)
    wet = cKDTree(water[:, ::2]).query(p[:, ::2], distance_upper_bound=40, workers=3)[0]
    dry = cKDTree(road[:, ::2]).query(p[:, ::2], distance_upper_bound=900, workers=3)[0]
    bed = np.flatnonzero((wet < sites.CHANNEL+2.5) & np.isfinite(dry))
    _, first = np.unique(np.floor(p[bed][:, ::2]/3.1).astype(int), axis=0, return_index=True)
    bed = bed[np.sort(first)]
    bed = bed[(dry[bed] > 9) | (wet[bed] < 6)]
    size = .30+1.5*rng.random(len(bed))**2.6
    rows = np.column_stack((p[bed], size))
    bank = np.flatnonzero((dry > 10.5) & (dry < 30) & (wet > sites.CHANNEL+6))
    _, first = np.unique(np.floor(p[bank][:, ::2]/17).astype(int), axis=0, return_index=True)
    bank = bank[np.sort(first)]
    bank = bank[rng.random(len(bank)) < .45]
    rows = np.vstack((rows[:2600], np.column_stack((p[bank], rng.uniform(.3, 1.3, len(bank))))[:700]))
    rows.astype('<f4').tofile(folder/'Stones.bin')
    print('Boulders', len(rows))


def plants(folder: Path) -> None:
    """Forest.bin holds the wood on the mountains, Fir.bin the trees near the road and Orchard.bin the maples along road and stream."""
    rng = np.random.default_rng(8107)
    road = np.fromfile(folder/'Circuit.bin', '<f4').reshape(-1, 3).astype(float)
    water = np.fromfile(folder/'Stream.bin', '<f4').reshape(-1, 3).astype(float)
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
    way = cKDTree(road[:, ::2]).query(p[:, ::2], workers=4)[0]
    wet = cKDTree(water[:, ::2]).query(p[:, ::2], workers=4)[0]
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
    elif name in ('race', 'rails'):
        tool.main(folder)
    else:
        {'meadow': lambda: tool.bake(folder), 'shrubs': lambda: tool.plant(folder), 'cliffs': lambda: tool.build(folder),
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
