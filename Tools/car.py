"""Splits the local racing car model into moving groups with a few textured finishes. The model itself stays untouched.

Usage: car.py V27-Twin.glb folder. Writes Car.bin, the finish maps, the print on the tyres and the shade below the car. Local axes: +x right, +y up, +z nose, metres.
The opacity of the vertex colours holds how much daylight reaches the point."""
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import json
import re
import struct
import sys
import numpy as np
from numpy.typing import NDArray
from scipy.spatial import cKDTree
from PIL import Image, ImageDraw, ImageFont
from scipy.ndimage import gaussian_filter, gaussian_filter1d
from cutout import halve, write_dds

Field = NDArray[np.float64]
RADIUS, AXLE = .36, 1.68
# Metres across and along that the shade below the car covers, as in Garage::add().
SHADE = (3.2, 6.4)
# Finish: name, metres per repeat of its maps.
FINISHES = (('paint', .5), ('accent', .5), ('decal', .5), ('carbon', .032), ('metal', .25), ('matt', .25), ('rubber', .5655), ('glow', 1.0), ('lamp', 1.0), ('disc', .25), ('head', 1.0))
PAINT, ACCENT, DECAL, CARBON, METAL, MATT, RUBBER, GLOW, LAMP, DISC, HEAD = range(11)
# Finish and linear colour of every material in the model. Paint and accent take the colour of the team.
TABLE: dict[str, tuple[int, tuple[float, float, float]]] = {
    'Midnight Cobalt': (PAINT, (1, 1, 1)), 'Pacific': (PAINT, (1, 1, 1)),
    'Yellow': (ACCENT, (1, 1, 1)), 'Vermilion': (ACCENT, (1, 1, 1)), 'Signal': (ACCENT, (1, 1, 1)),
    'Ivory': (DECAL, (.80, .76, .66)), 'Rosso': (DECAL, (.45, .006, .008)), 'Iridium': (DECAL, (.004, .010, .020)),
    'Carbon': (CARBON, (1, 1, 1)), 'Composite': (CARBON, (.85, .95, 1.0)), 'Display': (GLOW, (.01, .05, .09)), 'Shift': (GLOW, (.06, 1, .6)), 'Brake': (LAMP, (.55, .012, .01)),
    'Slick': (RUBBER, (1, 1, 1)), 'Void': (MATT, (.006, .006, .006)), 'Harness': (MATT, (.40, .008, .006)), 'Anthracite': (MATT, (.035, .037, .043)),
}
GROUPS = ('body', 'helm', 'wheel FL', 'wheel FR', 'wheel RL', 'wheel RR', 'hub FL', 'hub FR', 'driver')
Part = tuple[str, str, Field, Field, NDArray[np.int64]]
# The visor and the bands lie one millimetre above the helmet. This lifts them clear of it, in metres.
LIFT: dict[str, float] = {'Driver Visor': .0035, 'Driver Band': .0022, 'Driver Band.001': .0022, 'Driver Band.002': .0022}


def matrix(node: dict) -> Field:
    """Local transform of a glTF node."""
    if 'matrix' in node:
        return np.array(node['matrix'], float).reshape(4, 4).T
    x, y, z, w = node.get('rotation', [0, 0, 0, 1])
    turn = np.array([[1-2*(y*y+z*z), 2*(x*y-z*w), 2*(x*z+y*w)], [2*(x*y+z*w), 1-2*(x*x+z*z), 2*(y*z-x*w)], [2*(x*z-y*w), 2*(y*z+x*w), 1-2*(x*x+y*y)]])
    out = np.eye(4)
    out[:3, :3] = turn*np.array(node.get('scale', [1, 1, 1]))
    out[:3, 3] = node.get('translation', [0, 0, 0])
    return out


class Model:
    """Read-only view of the binary glTF file."""
    head: dict
    data: bytes

    def __init__(self, path: Path) -> None:
        raw = path.read_bytes()
        if raw[:4] != b'glTF':
            raise ValueError(f'{path} is not a binary glTF file')
        size = struct.unpack_from('<I', raw, 12)[0]
        self.head = json.loads(raw[20:20+size])
        self.data = raw[20+size+8:]

    def read(self, index: int) -> NDArray[np.generic]:
        a = self.head['accessors'][index]
        view = self.head['bufferViews'][a['bufferView']]
        kind = {5121: '<u1', 5123: '<u2', 5125: '<u4', 5126: '<f4'}[a['componentType']]
        wide = {'SCALAR': 1, 'VEC2': 2, 'VEC3': 3, 'VEC4': 4}[a['type']]
        if view.get('byteStride', np.dtype(kind).itemsize*wide) != np.dtype(kind).itemsize*wide:
            raise ValueError('Interleaved vertex data')
        return np.frombuffer(self.data, kind, a['count']*wide, view.get('byteOffset', 0)+a.get('byteOffset', 0)).reshape(-1, wide)

    def parts(self) -> list[tuple[str, str, Field, Field, NDArray[np.int64]]]:
        """Path, material, positions, normals and triangles of every part, in the order of the file."""
        out: list[tuple[str, str, Field, Field, NDArray[np.int64]]] = []

        def walk(index: int, above: Field, path: str) -> None:
            node = self.head['nodes'][index]
            here, name = above@matrix(node), path+'/'+str(node.get('name'))
            if 'mesh' in node:
                for q in self.head['meshes'][node['mesh']]['primitives']:
                    p = self.read(q['attributes']['POSITION'])@here[:3, :3].T+here[:3, 3]
                    n = self.read(q['attributes']['NORMAL'])@np.linalg.inv(here[:3, :3])
                    n = n/np.maximum(np.linalg.norm(n, axis=1), 1e-9)[:, None]
                    t = self.read(q['indices']).astype(np.int64).reshape(-1, 3)
                    if np.linalg.det(here[:3, :3]) < 0:
                        t = t[:, ::-1]
                    out.append((name, self.head['materials'][q['material']]['name'], p, n, t))
            for child in node.get('children', []):
                walk(child, here, name)
        for root in self.head['scenes'][self.head.get('scene', 0)]['nodes']:
            walk(root, np.eye(4), '')
        return out


def group(name: str, low: Field, high: Field, still: bool) -> int:
    """Which moving group a part belongs to. Coordinates are those of the model: nose at -x, left at +z."""
    if '03 | Wheel' in name or '02 | Spindle' in name:
        return 2 if name.startswith('/PORT') else 3
    if '01 | Upright' in name:
        return 6 if name.startswith('/PORT') else 7
    middle = (low+high)/2
    reach = np.hypot(np.maximum(abs(low[0]-AXLE), abs(high[0]-AXLE)), np.maximum(abs(low[1]-RADIUS), abs(high[1]-RADIUS)))
    if reach < .55 and .56 < abs(middle[2]) < 1.02 and not still and np.hypot(middle[0]-AXLE, middle[1]-RADIUS)+(high-low)[:2].max()/2 < .37:
        return 4 if middle[2] > 0 else 5
    if name.rsplit('/', 1)[1].startswith('Driver '):
        return 8
    if low[0] > -.30 and high[0] < -.13 and low[1] > .41 and high[1] < .63 and max(abs(low[2]), abs(high[2])) < .17 and 'Harness' not in name:
        return 1
    return 0


def tailpipe(old: Field) -> tuple[Field, Field, NDArray[np.int64]]:
    """A round pipe with an open end in place of the closed twelve-sided drum of the model. old holds its vertices."""
    a, b = (old[np.argsort(old[:, 0])[k]] for k in (slice(None, len(old)//4), slice(-(len(old)//4), None)))
    start, end = (a.min(0)+a.max(0))/2, (b.min(0)+b.max(0))/2
    axis = (end-start)/np.linalg.norm(end-start)
    long, wide = float(np.linalg.norm(end-start)), float(np.hypot(*(a-start)[:, 1:].T).max())
    # Distance along the pipe and radius: outside with three weld seams, a rolled lip, then back along the inside.
    line: list[tuple[float, float]] = [(0, wide*1.02)]
    for at in (.10, .27, .66):
        line += [(long*at-.005, wide), (long*at-.002, wide+.0022), (long*at+.002, wide+.0022), (long*at+.005, wide)]
    line += [(long-.022, wide*.985), (long-.012, wide*.99), (long-.007, wide+.0035), (long-.002, wide+.0045), (long, wide+.002), (long-.001, wide-.004), (long-.012, wide-.007), (long-.10, wide-.009), (long-.24, wide-.012), (long-.24, .001)]
    ring, turn = np.array(line), np.linspace(0, 2*np.pi, 73)
    # Edges stay crisp because every stretch has vertices of its own.
    p, n, t = [], [], []
    side = np.cross(axis, [0, 1, 0])
    side /= np.linalg.norm(side)
    up = np.cross(side, axis)
    out = np.cos(turn)[:, None]*side+np.sin(turn)[:, None]*up
    for (s0, r0), (s1, r1) in zip(ring[:-1], ring[1:]):
        first = sum(len(q) for q in p)
        slope = np.array([s1-s0, r1-r0])/np.hypot(s1-s0, r1-r0)
        for s, r in ((s0, r0), (s1, r1)):
            p.append(start+axis*s+out*r)
            n.append(out*slope[0]-axis*slope[1])
        k = first+np.arange(72)
        t.append(np.concatenate((np.stack((k, k+73, k+1), 1), np.stack((k+1, k+73, k+74), 1))))
    q, m, faces = np.concatenate(p), np.concatenate(n), np.concatenate(t)
    # Outer faces of the model turn counterclockwise.
    c = np.cross(q[faces[:, 1]]-q[faces[:, 0]], q[faces[:, 2]]-q[faces[:, 0]])
    if (c*m[faces[:, 0]]).sum() < 0:
        faces = faces[:, ::-1]
    return q, m, faces


def fittings() -> list[tuple[int, Field, Field, Field, NDArray[np.int64]]]:
    """Lights for the night in the axes of the game: a pod on each side of the nose and a strip on each end plate of the rear wing.

    Finish, positions, normals, colours, triangles. White marks the glass of a pod, which Game/Bodywork.hlsli fills with lamps."""
    out = []
    for side in (-1., 1.):
        # Rings along the pod: metres from the front, share of the full radius, glass or shell. The tail runs into the nose cone.
        rings = [(.000, .02, 1), (.003, .45, 1), (.009, .72, 1), (.018, .88, 1), (.018, .88, 0), (.018, .99, 0), (.024, 1.05, 0), (.032, 1.04, 0), (.050, 1.02, 0), (.10, .97, 0), (.16, .80, 0), (.22, .52, 0), (.27, .22, 0), (.29, .02, 0)]
        turn = np.linspace(0, 2*np.pi, 33)
        p, tone = [], []
        for back, r, glass in rings:
            pull = max(0., back-.05)*.16
            p.append(np.column_stack((side*(.206-pull)+.040*r*np.cos(turn), .402-pull*.3+.050*r*np.sin(turn), np.full(33, 2.150-back))))
            tone.append(np.full((33, 3), 1. if glass else .02))
        q, faces = np.concatenate(p), []
        for k in range(len(rings)-1):
            if k == 3:
                continue
            a = k*33+np.arange(32)
            faces += [np.column_stack((a, a+1, a+33)), np.column_stack((a+1, a+34, a+33))]
        t = np.concatenate(faces)
        n = np.zeros_like(q)
        flat = np.cross(q[t[:, 1]]-q[t[:, 0]], q[t[:, 2]]-q[t[:, 0]])
        middle = np.array([side*.206, .402, 0])
        # Outwards is away from the axis of the pod, or ahead on the glass.
        way = q[t].mean(1)-middle
        way[:, 2] = 0
        turned = (flat*(way+[0, 0, .02])).sum(1) < 0
        flat[turned] *= -1
        for k in range(3):
            np.add.at(n, t[:, k], flat)
        seam = np.arange(len(rings))*33
        n[seam] += n[seam+32]
        n[seam+32] = n[seam]
        out.append((HEAD, q, n/np.maximum(np.linalg.norm(n, axis=1), 1e-12)[:, None], np.concatenate(tone), t))
        # Strip behind the end plate, with short edges.
        x0, x1, y0, y1, z0, z1 = side*.525-.010, side*.525+.010, .660, .912, -2.306, -2.3205
        corner = np.array([[x, y, z] for z in (z0, z1) for y in (y0, y1) for x in (x0, x1)])
        q, n, t = [], [], []
        for ids, face in (((4, 5, 6, 7), (0, 0, -1)), ((0, 4, 2, 6), (-1, 0, 0)), ((1, 5, 3, 7), (1, 0, 0)), ((2, 3, 6, 7), (0, 1, 0)), ((0, 1, 4, 5), (0, -1, 0))):
            k = 4*len(q)
            q.append(corner[list(ids)])
            n.append(np.tile(np.array(face, float), (4, 1)))
            t.append([[k, k+1, k+2], [k+1, k+3, k+2]])
        out.append((LAMP, np.concatenate(q), np.concatenate(n), np.full((20, 3), TABLE['Brake'][1]), np.concatenate(t)))
    # Triangles turn like those of the model once it is in the axes of the game.
    done = []
    for finish, q, n, color, t in out:
        area = (np.cross(q[t[:, 1]]-q[t[:, 0]], q[t[:, 2]]-q[t[:, 0]])*n[t].sum(1)).sum(1)
        t = np.where((area < 0)[:, None], t[:, ::-1], t)
        done.append((finish, q, n, color, t))
    return done


def split(p: Field, n: Field, t: NDArray[np.int64], limit: float) -> tuple[Field, Field, NDArray[np.int64]]:
    """Halves every edge longer than the limit until none is left, so that large flat faces can hold shade."""
    for _ in range(8):
        edge = np.sort(np.stack((t, np.roll(t, -1, 1)), 2).reshape(-1, 2), 1)
        pair, back = np.unique(edge, axis=0, return_inverse=True)
        cut = np.linalg.norm(p[pair[:, 0]]-p[pair[:, 1]], axis=1) > limit
        if not cut.any():
            break
        fresh = np.full(len(pair), -1)
        fresh[cut] = len(p)+np.arange(cut.sum())
        p = np.concatenate((p, p[pair[cut]].mean(1)))
        middle = n[pair[cut]].sum(1)
        n = np.concatenate((n, middle/np.maximum(np.linalg.norm(middle, axis=1), 1e-9)[:, None]))
        mid = fresh[back].reshape(-1, 3)
        count = (mid >= 0).sum(1)
        # Turn the corners so that a single cut edge comes first and a single whole edge comes last.
        turn = np.where(count == 1, (mid >= 0).argmax(1), np.where(count == 2, ((mid < 0).argmax(1)+1) % 3, 0))
        order = (np.arange(3)[None]+turn[:, None]) % 3
        t, mid = np.take_along_axis(t, order, 1), np.take_along_axis(mid, order, 1)
        (a, b, c), (x, y, z) = t.T, mid.T
        k1, k2, k3 = count == 1, count == 2, count == 3
        t = np.concatenate((t[count == 0],
            np.stack((a, x, c), 1)[k1], np.stack((x, b, c), 1)[k1],
            np.stack((x, b, y), 1)[k2], np.stack((a, x, y), 1)[k2], np.stack((a, y, c), 1)[k2],
            np.stack((a, x, z), 1)[k3], np.stack((x, b, y), 1)[k3], np.stack((z, y, c), 1)[k3], np.stack((x, y, z), 1)[k3]))
    return p, n, t


def dots(p: Field, t: NDArray[np.int64], gap: float) -> NDArray[np.float32]:
    """Points on all triangles, no further apart than the gap."""
    v = p[t].astype(np.float32)
    count = np.ceil(np.max([np.linalg.norm(v[:, k]-v[:, k-1], axis=1) for k in range(3)], axis=0)/gap).astype(int).clip(1)
    out = []
    for k in np.unique(count):
        i, j = np.mgrid[0:k, 0:k]
        inside = i+j < k
        w = np.stack(((i[inside]+1/3)/k, (j[inside]+1/3)/k), 1).astype(np.float32)
        out.append(np.einsum('ij,njk->nik', np.column_stack((1-w.sum(1), w)), v[count == k]).reshape(-1, 3))
    return thin(np.concatenate(out))


def thin(p: NDArray[np.float32]) -> NDArray[np.float32]:
    """One point in every cube of 5 mm."""
    i = np.floor(p/.005).astype(np.int64)+4096
    return p[np.unique((i[:, 0] << 26)+(i[:, 1] << 13)+i[:, 2], return_index=True)[1]]


def daylight(p: Field, n: Field, blockers: NDArray[np.float32], road: bool, count: int = 96) -> Field:
    """Share of the light from all around that reaches each vertex past the car. The road sends back a part of it."""
    cell = .008
    k = np.arange(count)+.5
    y, a = 1-2*k/count, k*np.pi*(1+5**.5)
    way = np.column_stack((np.sqrt(1-y*y)*np.cos(a), y, np.sqrt(1-y*y)*np.sin(a)))
    from_ = (p+n*.004).astype(np.float32)

    def ray(d: Field) -> tuple[Field, Field]:
        side = np.cross(d, [0, 0, 1] if abs(d[2]) < .9 else [1, 0, 0])
        side /= np.linalg.norm(side)
        frame = np.stack((side, np.cross(d, side), d)).astype(np.float32)
        # The matrix product of numpy starts threads of its own and crashes inside this pool.
        b, q = np.einsum('ij,kj->ik', blockers, frame), np.einsum('ij,kj->ik', from_, frame)
        low = np.minimum(b[:, :2].min(0), q[:, :2].min(0))-2*cell
        size = np.ceil((np.maximum(b[:, :2].max(0), q[:, :2].max(0))-low)/cell).astype(int)+3
        top = np.full(size[0]*size[1], -np.inf, np.float32)
        at = ((b[:, :2]-low)/cell).astype(np.int64)
        np.maximum.at(top, at[:, 0]*size[1]+at[:, 1], b[:, 2])
        g = (q[:, :2]-low)/cell-.5
        i = np.floor(g).astype(np.int64)
        f = g-i
        free = np.zeros(len(q), np.float32)
        for du in (0, 1):
            for dv in (0, 1):
                w = (f[:, 0] if du else 1-f[:, 0])*(f[:, 1] if dv else 1-f[:, 1])
                free += w*(q[:, 2] >= top[(i[:, 0]+du)*size[1]+i[:, 1]+dv]-.010)
        weight = np.maximum(np.einsum('ij,j->i', n, d), 0)
        if road and d[1] < 0:
            # Asphalt is dark, and darker still in the shadow below the car.
            reach = np.maximum(p[:, 1], 0)/-d[1]
            x, z = p[:, 0]+d[0]*reach, p[:, 2]+d[2]*reach
            free = free*np.where((abs(x) < .95) & (abs(z) < 2.5), .06, .32)
        return weight*free, weight
    with ThreadPoolExecutor(6) as pool:
        rays = list(pool.map(ray, way))
    return np.clip(sum(r[0] for r in rays)/np.maximum(sum(r[1] for r in rays), 1e-6), 0, 1)


def shade_below(folder: Path, blockers: NDArray[np.float32]) -> None:
    """Car_shade.dds: opacity of the soft shade on the ground below the car. It covers SHADE metres, nose at the top, left side on the left."""
    wide, high = 128, 256
    x = ((np.arange(wide)+.5)/wide-.5)*SHADE[0]
    z = (.5-(np.arange(high)+.5)/high)*SHADE[1]
    p = np.column_stack((np.tile(x, high), np.zeros(wide*high), np.repeat(z, wide)))
    light = daylight(p, np.tile([0., 1., 0.], (len(p), 1)), blockers, False, 360).reshape(high, wide)
    dark = gaussian_filter(1-light, .8)
    # Around the car the sun still reaches the road, so the outskirts stay lighter than under a grey sky.
    dark = dark**1.25*.95
    border = np.minimum(np.minimum(np.arange(wide), np.arange(wide)[::-1])[None, :], np.minimum(np.arange(high), np.arange(high)[::-1])[:, None])
    dark = (dark*np.clip(border/8, 0, 1))[..., None]
    if not .7 < dark.max() <= 1 or dark[high//2, wide//2, 0] < .6:
        raise ValueError(f'Unexpected shade below the car: {dark.max():.2f}')
    mips = []
    while True:
        mips.append(np.round(np.dstack((np.zeros(dark.shape[:2]+(3,)), dark))*255).astype(np.uint8))
        if min(dark.shape[:2]) <= 4:
            break
        dark = halve(dark)
    write_dds(folder/'Car_shade.dds', mips)


def print_(folder: Path) -> None:
    """Raised print on the wall of a tyre: once round from left to right, outwards from bottom to top."""
    # Letters are drawn wider than they are, because the map is squeezed along the tyre.
    wide, high = 7200, 96
    image = Image.new('L', (wide, high))
    draw, face = ImageDraw.Draw(image), ImageFont.truetype(str(folder/'Serein.ttf'), 52)
    # The name of the maker is on top of the wheel, at a quarter of the way round.
    for at, text in ((.055, 'SERIES S 7'), (.455, '305 / 720 R 18'), (.565, 'FOR COMPETITION USE ONLY'), (.715, 'TUBELESS   RADIAL'), (.845, 'LAC SEREIN'), (.945, 'ROTATION')):
        box = draw.textbbox((0, 0), text, font=face)
        draw.text((wide*at-(box[2]-box[0])/2, high/2-(box[1]+box[3])/2), text, font=face, fill=255)
    for k in range(5):
        x = wide*(.972+.0032*k)
        draw.polygon([(x, 30), (x+9, 48), (x, 66)], fill=255)
    rng = np.random.default_rng(5)
    x = wide*.635
    while x < wide*.665:
        bar = float(rng.integers(2, 7))
        draw.rectangle([x, 22, x+bar, 74], fill=255)
        x += bar+float(rng.integers(3, 7))
    image.resize((4096, high), Image.Resampling.LANCZOS).save(folder/'Car_print.png')


def save(path: Path, image: NDArray[np.float64]) -> None:
    Image.fromarray(np.clip(image*255+.5, 0, 255).astype(np.uint8)).save(path)


def bump(height: Field, strength: float) -> Field:
    """OpenGL normal map of a tileable height field."""
    dx = (np.roll(height, -1, 1)-np.roll(height, 1, 1))*strength
    dy = (np.roll(height, -1, 0)-np.roll(height, 1, 0))*strength
    n = np.dstack((-dx, dy, np.ones_like(dx)))
    return n/np.linalg.norm(n, axis=2)[..., None]*.5+.5


def surfaces(folder: Path) -> None:
    """Colour, normal and occlusion-roughness-metal maps. The vertex colour tints them."""
    rng = np.random.default_rng(27)
    n = 256
    # Carbon: 2 x 2 twill, eight tows each way. Every tow is a rounded band of fibres.
    y, x = np.mgrid[0:n, 0:n]/n*8
    warp = (np.floor(x)+np.floor(y)).astype(int) % 4 < 2
    across = np.where(warp, x, y) % 1-.5
    along = np.where(warp, y, x)
    fibre = gaussian_filter1d(rng.normal(size=(n, 1)), 1, axis=0, mode='wrap')
    fibre = np.where(warp, fibre[np.mgrid[0:n, 0:n][1], 0], fibre[np.mgrid[0:n, 0:n][0], 0])
    arch = np.sqrt(np.maximum(1-(2*across)**2, 0))
    tone = np.where(warp, .23, .17)*(.75+.25*arch)+.018*fibre
    save(folder/'Car_carbon.png', np.dstack((tone, tone*1.01, tone*1.04)))
    save(folder/'Car_carbon_n.png', bump(arch*.9+.12*fibre+.12*np.sin(along*np.pi), 1.1))
    save(folder/'Car_carbon_s.png', np.dstack((.8+.2*arch, np.where(warp, .34, .46)+.03*fibre, np.full((n, n), .25))))
    n = 512
    # Paint: metal flakes below the lacquer and a faint film of road dust.
    flake = rng.normal(size=(n, n))
    dust = gaussian_filter(rng.normal(size=(n, n)), 22, mode='wrap')
    dust = (dust-dust.min())/np.ptp(dust)
    speck = gaussian_filter((rng.random((n, n)) > .9985).astype(float), .8, mode='wrap')*4
    tone = .93+.028*flake-.07*dust-.10*np.minimum(speck, 1)
    save(folder/'Car_paint.png', np.dstack((tone, tone*.997, tone*.99)))
    save(folder/'Car_paint_n.png', bump(gaussian_filter(flake, .6, mode='wrap')*.10+gaussian_filter(rng.normal(size=(n, n)), 9, mode='wrap')*.9, .5))
    save(folder/'Car_paint_s.png', np.dstack((np.ones((n, n)), .28+.16*dust+.25*np.minimum(speck, 1), np.full((n, n), .42))))
    # Metal: fine turning marks one way, scattered scratches the other.
    mark = gaussian_filter1d(rng.normal(size=(n, n)), 26, axis=1, mode='wrap')
    mark /= mark.std()
    worn = gaussian_filter(rng.normal(size=(n, n)), 12, mode='wrap')
    worn /= worn.std()
    tone = .86+.035*mark+.04*worn
    save(folder/'Car_metal.png', np.dstack((tone, tone, tone)))
    save(folder/'Car_metal_n.png', bump(mark*.12+worn*.3, .5))
    save(folder/'Car_metal_s.png', np.dstack((np.ones((n, n)), .33+.05*mark+.05*worn, np.full((n, n), .86))))
    # Matt plastic and webbing: a leather-like grain.
    grain = gaussian_filter(rng.normal(size=(n, n)), 1.6, mode='wrap')
    grain /= grain.std()
    tone = .86+.05*grain+.03*worn
    save(folder/'Car_matt.png', np.dstack((tone, tone, tone)))
    save(folder/'Car_matt_n.png', bump(grain*.45, .5))
    save(folder/'Car_matt_s.png', np.dstack((.95+.03*grain, .62+.05*grain, np.full((n, n), .08))))
    # Rubber: u runs round the tyre, v across it. Scrubbed streaks, small tears and picked up marbles.
    streak = gaussian_filter(rng.normal(size=(n, n)), (1.2, 40), mode='wrap')
    streak /= streak.std()
    tear = gaussian_filter(rng.normal(size=(n, n)), (5, 1.3), mode='wrap')
    tear /= tear.std()
    crumb = gaussian_filter((rng.random((n, n)) > .996).astype(float), 1.5, mode='wrap')*9
    tone = .155+.014*streak+.012*tear+.05*np.minimum(crumb, 1)
    save(folder/'Car_rubber.png', np.dstack((tone, tone*.985, tone*.96)))
    save(folder/'Car_rubber_n.png', bump(tear*.35+streak*.12+np.minimum(crumb, 1)*1.2, .5))
    save(folder/'Car_rubber_s.png', np.dstack((np.full((n, n), .95), .80+.05*streak-.08*np.minimum(crumb, 1), np.zeros((n, n)))))


def main(source: Path, folder: Path) -> None:
    model = Model(source)
    base = {m['name']: m.get('pbrMetallicRoughness', {}).get('baseColorFactor', [1, 1, 1, 1])[:3] for m in model.head['materials']}
    piles: dict[tuple[int, int], list[tuple[Field, Field, Field, Field, NDArray[np.int64]]]] = {}
    low, high = np.full(3, 1e9), np.full(3, -1e9)
    kept = dropped = quiet = 0
    piped = False
    # Points that block daylight: the whole car, and every wheel on its own because it turns.
    walls: list[tuple[int, NDArray[np.float32]]] = []
    for name, material, p, n, t in model.parts():
        if name == '/Void.626':
            continue
        if name == '/Alloy.174':
            p, n, t = tailpipe(p)
            piped = True
        a, b = p.min(0), p.max(0)
        title = name.rsplit('/', 1)[1]
        # The six unnamed parts after a rear caliper belong to it. They stay still while the wheel turns.
        quiet = 7 if re.fullmatch(r'R[LR] Caliper', title) else max(quiet-1, 0)
        still = quiet > 0 or bool(re.search(r'Caliper|Carrier|Upright|housing|Retainer', title))
        where = group(name, a, b, still)
        # Screw heads, drilled holes and the rolling elements inside the bearings are smaller than a pixel on screen.
        size = b-a
        p = p+n*LIFT.get(title, 0)
        if size.max() < .022 or '04 | Cage' in name or 'Hex lock' in title or (material == 'Void' and size.max() < .05):
            dropped += len(t)
            continue
        finish, tint = TABLE.get(material, (METAL, tuple(base[material])))
        if title.endswith('Rotor'):
            finish = DISC
        if finish not in (RUBBER, DECAL) and size.max() > .09:
            p, n, t = split(p, n, t, .065)
        # Bold rings on the tyre walls carry the colour of the compound.
        if where in (2, 3, 4, 5) and finish == ACCENT:
            finish, tint = DECAL, (.80, .42, .02)
        # To the axes of the game, which also turns the mirrored winding the right way round.
        q, m = np.column_stack((-p[:, 2], p[:, 1], -p[:, 0])), np.column_stack((-n[:, 2], n[:, 1], -n[:, 0]))
        low, high = np.minimum(low, q.min(0)), np.maximum(high, q.max(0))
        walls.append((where, dots(q, t, .005)))
        if finish == RUBBER and where in (2, 3, 4, 5):
            # Unrolled round the axle. Triangles across the seam take the angle beyond the full turn.
            z = q[:, 2]-(AXLE if where < 4 else -AXLE)
            turn = np.arctan2(q[:, 1]-RADIUS, z)[t]
            turn = np.where(turn.max(1, keepdims=True)-turn > np.pi, turn+2*np.pi, turn)
            corner = q[t]
            uv = np.dstack((turn/(2*np.pi)*4, (corner[..., 0]+np.hypot(corner[..., 1]-RADIUS, z[t]))/FINISHES[RUBBER][1]))
        else:
            # Laid flat along the axis each triangle faces.
            corner = q[t]
            axis = np.abs(np.cross(corner[:, 1]-corner[:, 0], corner[:, 2]-corner[:, 0])).argmax(1)
            u = np.where((axis == 0)[:, None], corner[..., 2], corner[..., 0])
            v = np.where((axis == 1)[:, None], corner[..., 2], corner[..., 1])
            uv = np.dstack((u, v))/FINISHES[finish][1]
        # Join corners again where position, normal and texture agree.
        flat = np.column_stack((q[t].reshape(-1, 3), m[t].reshape(-1, 3), uv.reshape(-1, 2)))
        _, first, back = np.unique(np.round(flat, 5), axis=0, return_index=True, return_inverse=True)
        flat = flat[first]
        color = np.repeat(np.array([tint], float), len(flat), 0)
        piles.setdefault((where, finish), []).append((flat[:, :3], flat[:, 3:6], flat[:, 6:], color, back.reshape(-1, 3)))
        kept += len(t)
    for finish, q, n, color, t in fittings():
        piles.setdefault((0, finish), []).append((q, n, np.zeros((len(q), 2)), color, t))
        kept += len(t)
    if not piped:
        raise ValueError('The exhaust pipe is missing')
    everything = thin(np.concatenate([w for _, w in walls]))
    counts = np.zeros(len(GROUPS), int)
    shade: dict[int, Field] = {}
    for where in range(len(GROUPS)):
        rows = [r for (g, _), pile in sorted(piles.items()) if g == where for r in pile]
        turning = where in (2, 3, 4, 5)
        near = np.concatenate([w for g, w in walls if g == where or g == where+4 and where < 4]) if turning else everything
        shade[where] = daylight(np.concatenate([r[0] for r in rows]), np.concatenate([r[1] for r in rows]), near, not turning)
        # Lettering lies on the paint and sinks below it here and there. It takes the light of the surface around it.
        ink = np.concatenate([np.full(len(r[0]), f == DECAL) for (g, f), pile in sorted(piles.items()) if g == where for r in pile])
        p, n = np.concatenate([r[0] for r in rows]), np.concatenate([r[1] for r in rows])
        if ink.any() and not ink.all():
            gap, k = cKDTree(p[~ink]).query(p[ink], 16)
            weight = np.maximum(np.einsum('ij,ikj->ik', n[ink], n[~ink][k]), .02)**4/(gap+.006)
            shade[where][ink] = (weight*shade[where][~ink][k]).sum(1)/weight.sum(1)
    used = np.zeros(len(GROUPS), int)
    with (folder/'Car.bin').open('wb') as out:
        out.write(b'CAR2')
        np.array([len(piles)], '<u4').tofile(out)
        for (where, finish), rows in sorted(piles.items()):
            start = np.cumsum([0]+[len(r[0]) for r in rows])
            p, n, uv, color = (np.concatenate([r[k] for r in rows]) for k in range(4))
            # Whole repeats can go, half precision coordinates stay exact that way.
            if finish != RUBBER:
                uv = uv-np.floor(uv.mean(0))
            index = np.concatenate([r[4]+s for r, s in zip(rows, start)])
            counts[where] += len(index)
            np.array([where, finish, len(p), index.size], '<u4').tofile(out)
            light = shade[where][used[where]:used[where]+len(p)]
            used[where] += len(p)
            p.astype('<f4').tofile(out)
            n.astype('<f4').tofile(out)
            uv.astype('<f4').tofile(out)
            np.round(np.clip(np.column_stack((color, light)), 0, 1)*255).astype(np.uint8).tofile(out)
            index.astype('<u4').tofile(out)
    if not (4.4 < high[2]-low[2] < 5.2 and 1.8 < high[0]-low[0] < 2.2) or min(counts) < 100:
        raise ValueError(f'Unexpected car: {low} to {high}, triangles {counts}')
    surfaces(folder)
    print_(folder)
    shade_below(folder, everything)
    print('Car %.2f x %.2f x %.2f m, %d triangles kept, %d dropped' % (*(high-low), kept, dropped))
    print('  '+', '.join('%s %d' % pair for pair in zip(GROUPS, counts)))
    print('  daylight '+', '.join('%s %.2f' % (g, shade[k].mean()) for k, g in enumerate(GROUPS))+', %d points' % len(everything))


if __name__ == '__main__':
    main(Path(sys.argv[1]), Path(sys.argv[2]))
