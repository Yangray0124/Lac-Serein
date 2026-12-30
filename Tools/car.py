"""Splits the local racing car model into moving groups with a few textured finishes. The model itself stays untouched.

Usage: car.py V27-Twin.glb folder. Writes Car.bin and the finish maps. Local axes: +x right, +y up, +z nose, metres."""
from pathlib import Path
import json
import re
import struct
import sys
import numpy as np
from numpy.typing import NDArray
from PIL import Image
from scipy.ndimage import gaussian_filter, gaussian_filter1d

Field = NDArray[np.float64]
RADIUS, AXLE = .36, 1.68
# Finish: name, metres per repeat of its maps.
FINISHES = (('paint', .5), ('accent', .5), ('decal', .5), ('carbon', .032), ('metal', .25), ('matt', .25), ('rubber', .5655), ('glow', 1.0), ('lamp', 1.0))
PAINT, ACCENT, DECAL, CARBON, METAL, MATT, RUBBER, GLOW, LAMP = range(9)
# Finish and linear colour of every material in the model. Paint and accent take the colour of the team.
TABLE: dict[str, tuple[int, tuple[float, float, float]]] = {
    'Midnight Cobalt': (PAINT, (1, 1, 1)), 'Pacific': (PAINT, (1, 1, 1)),
    'Yellow': (ACCENT, (1, 1, 1)), 'Vermilion': (ACCENT, (1, 1, 1)), 'Signal': (ACCENT, (1, 1, 1)),
    'Ivory': (DECAL, (.80, .76, .66)), 'Rosso': (DECAL, (.45, .006, .008)), 'Iridium': (DECAL, (.004, .010, .020)),
    'Carbon': (CARBON, (1, 1, 1)), 'Composite': (CARBON, (.85, .95, 1.0)), 'Display': (GLOW, (.01, .05, .09)), 'Shift': (GLOW, (.06, 1, .6)), 'Brake': (LAMP, (.55, .012, .01)),
    'Slick': (RUBBER, (1, 1, 1)), 'Void': (MATT, (.006, .006, .006)), 'Harness': (MATT, (.40, .008, .006)), 'Anthracite': (MATT, (.035, .037, .043)),
}
GROUPS = ('body', 'helm', 'wheel FL', 'wheel FR', 'wheel RL', 'wheel RR', 'hub FL', 'hub FR')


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
    if low[0] > -.30 and high[0] < -.13 and low[1] > .41 and high[1] < .63 and max(abs(low[2]), abs(high[2])) < .17 and 'Harness' not in name:
        return 1
    return 0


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
    for name, material, p, n, t in model.parts():
        a, b = p.min(0), p.max(0)
        title = name.rsplit('/', 1)[1]
        # The six unnamed parts after a rear caliper belong to it. They stay still while the wheel turns.
        quiet = 7 if re.fullmatch(r'R[LR] Caliper', title) else max(quiet-1, 0)
        still = quiet > 0 or bool(re.search(r'Caliper|Carrier|Upright|housing|Retainer', title))
        where = group(name, a, b, still)
        # Screw heads, drilled holes and the rolling elements inside the bearings are smaller than a pixel on screen.
        size = b-a
        if size.max() < .022 or '04 | Cage' in name or 'Hex lock' in title or (material == 'Void' and size.max() < .05):
            dropped += len(t)
            continue
        finish, tint = TABLE.get(material, (METAL, tuple(base[material])))
        # Bold rings on the tyre walls carry the colour of the compound.
        if where in (2, 3, 4, 5) and finish == ACCENT:
            finish, tint = DECAL, (.80, .42, .02)
        # To the axes of the game, which also turns the mirrored winding the right way round.
        q, m = np.column_stack((-p[:, 2], p[:, 1], -p[:, 0])), np.column_stack((-n[:, 2], n[:, 1], -n[:, 0]))
        low, high = np.minimum(low, q.min(0)), np.maximum(high, q.max(0))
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
    counts = np.zeros(len(GROUPS), int)
    with (folder/'Car.bin').open('wb') as out:
        out.write(b'CAR1')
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
            p.astype('<f4').tofile(out)
            n.astype('<f4').tofile(out)
            uv.astype('<f4').tofile(out)
            np.column_stack((np.round(np.clip(color, 0, 1)*255), np.full(len(color), 255))).astype(np.uint8).tofile(out)
            index.astype('<u4').tofile(out)
    if not (4.4 < high[2]-low[2] < 5.2 and 1.8 < high[0]-low[0] < 2.2) or min(counts) < 100:
        raise ValueError(f'Unexpected car: {low} to {high}, triangles {counts}')
    surfaces(folder)
    print('Car %.2f x %.2f x %.2f m, %d triangles kept, %d dropped' % (*(high-low), kept, dropped))
    print('  '+', '.join('%s %d' % pair for pair in zip(GROUPS, counts)))


if __name__ == '__main__':
    main(Path(sys.argv[1]), Path(sys.argv[2]))
