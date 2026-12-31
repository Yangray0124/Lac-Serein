"""Pack the people of Assets/People and the props of Assets/Props into Serein/Kit.bin with four levels each.

Game/Kit.h reads the file. Pictures go to Serein/Kit as compressed DDS files with their own small copies.
"""
import json
import re
import struct
import sys
from concurrent.futures import ProcessPoolExecutor
from dataclasses import dataclass
from pathlib import Path
import numpy as np
from numpy.typing import NDArray
from PIL import Image
import cutout
from figures import levels, slimmer

F = NDArray[np.float64]
I = NDArray[np.int64]
ROOT = Path(__file__).resolve().parents[1]
# Parts of the downloads that are not wanted: second versions of the same thing next to the first.
SKIP = re.compile('rust|graffiti|screen_glass')
LARGE = 1024
# Small things need no large pictures.
SMALL = {'classic_laptop', 'plastic_crate_01', 'metal_jerrycan', 'security_camera_01', 'industrial_wall_lamp', 'watering_can_metal_01', 'korean_fire_extinguisher_01', 'old_tyre', 'cardboard_box_01', 'lifebuoy'}
STRIDE = {5120: ('i1', 127.), 5121: ('u1', 255.), 5122: ('<i2', 32767.), 5123: ('<u2', 65535.), 5125: ('<u4', 1.), 5126: ('<f4', 1.)}


@dataclass
class Model:
    name: str
    at: F
    normal: F
    uv: F
    # One list per level, with one array of triangles for every material.
    lods: list[list[I]]
    skins: list[str]


def turn(q: list[float]) -> F:
    x, y, z, w = q
    return np.array([[1-2*(y*y+z*z), 2*(x*y-z*w), 2*(x*z+y*w)], [2*(x*y+z*w), 1-2*(x*x+z*z), 2*(y*z-x*w)], [2*(x*z-y*w), 2*(y*z+x*w), 1-2*(x*x+y*y)]])


def prop(folder: Path) -> Model:
    doc = json.loads((folder/(folder.name+'.gltf')).read_text(encoding='utf8'))
    data = [(folder/b['uri']).read_bytes() for b in doc['buffers']]

    def read(index: int) -> NDArray[np.float64]:
        acc = doc['accessors'][index]
        view = doc['bufferViews'][acc['bufferView']]
        kind, scale = STRIDE[acc['componentType']]
        wide = {'SCALAR': 1, 'VEC2': 2, 'VEC3': 3, 'VEC4': 4}[acc['type']]
        size = np.dtype(kind).itemsize*wide
        step = view.get('byteStride', size)
        start = view.get('byteOffset', 0)+acc.get('byteOffset', 0)
        raw = np.frombuffer(data[view['buffer']], 'u1', step*(acc['count']-1)+size, start)
        rows = np.lib.stride_tricks.as_strided(raw, (acc['count'], size), (step, 1)).copy().view(kind)
        return rows.astype(float)/(scale if acc.get('normalized') else 1)

    groups: dict[str, list[tuple[F, F, F, I]]] = {}

    def visit(index: int, frame: F) -> None:
        node = doc['nodes'][index]
        if SKIP.search(node.get('name', '')):
            return
        local = np.eye(4)
        if 'matrix' in node:
            local = np.array(node['matrix'], float).reshape(4, 4).T
        else:
            local[:3, :3] = turn(node.get('rotation', [0, 0, 0, 1]))*np.array(node.get('scale', [1, 1, 1]))
            local[:3, 3] = node.get('translation', [0, 0, 0])
        frame = frame@local
        if 'mesh' in node:
            for part in doc['meshes'][node['mesh']]['primitives']:
                look = doc['materials'][part['material']]
                if look.get('alphaMode') == 'BLEND':
                    continue
                a = part['attributes']
                at = read(a['POSITION'])@frame[:3, :3].T+frame[:3, 3]
                normal = read(a['NORMAL'])@np.linalg.inv(frame[:3, :3])
                groups.setdefault(look['name'], []).append((at, normal/np.linalg.norm(normal, axis=1, keepdims=True), read(a['TEXCOORD_0']), read(part['indices']).astype(np.int64).reshape(-1, 3)))
        for child in node.get('children', []):
            visit(child, frame)

    for root in doc['scenes'][doc.get('scene', 0)]['nodes']:
        visit(root, np.eye(4))
    points: list[F] = []
    lods: list[list[I]] = [[], [], [], []]
    lib = slimmer()
    base = 0
    total = sum(len(t) for g in groups.values() for *_, t in g)
    for name, parts in groups.items():
        start = np.cumsum([0]+[len(p[0]) for p in parts])
        at, normal, uv = (np.concatenate([p[k] for p in parts]) for k in range(3))
        tris = np.concatenate([p[3]+s for p, s in zip(parts, start)])
        share = len(tris)/total
        goals = tuple(max(12, round(min(cap, total*part)*share)) for cap, part in ((9000, 1), (2600, .30), (700, .09), (170, .025)))
        used, some = levels(lib, at, normal, uv, tris, goals)
        points.append(np.hstack([at[used], normal[used], uv[used]]))
        for level, tri in zip(lods, some):
            level.append(tri.reshape(-1, 3)+base)
        base += len(used)
    whole = np.concatenate(points)
    if folder.name == 'steel_frame_shelves_01':
        # Ten times too large in the download.
        whole[:, :3] *= .1
    whole[:, 0] -= (whole[:, 0].max()+whole[:, 0].min())/2 if 'exterior' in folder.name or 'trash' in folder.name else 0
    return Model(folder.name, whole[:, :3], whole[:, 3:6], whole[:, 6:8], lods, [f'{folder.name}~{k}' for k in range(len(groups))])


def pictures(task: tuple[str, str, str]) -> str:
    """Colour, normals and surface values of one material as DDS files."""
    source, name, target = task
    out = Path(target)
    if source.startswith('people:'):
        sheet = np.asarray(Image.open(source[7:]).convert('RGBA')).astype('f4')/255
        bump = np.asarray(Image.open(source[7:].replace('.png', '_bump.jpg')).convert('RGB')).astype('f4')/127.5-1
        both = cutout.pyramid(cutout.linear(sheet[..., :3]), bump, sheet[..., 3], 9)
        cutout.write_dds(out/f'{name}_c.dds', [a for a, _ in both])
        cutout.write_dds(out/f'{name}_n.dds', [b for _, b in both], True)
        return name
    folder, material = source.split('|')
    root = Path(folder)
    doc = json.loads((root/(root.name+'.gltf')).read_text(encoding='utf8'))
    look = next(m for m in doc['materials'] if m['name'] == material)
    size = LARGE//2 if root.name in SMALL else LARGE
    def load(ref: dict[str, int] | None, plain: tuple[float, float, float]) -> cutout.Floats:
        if ref is None:
            return np.full((16, 16, 3), plain, 'f4')
        path = root/doc['images'][doc['textures'][ref['index']]['source']]['uri']
        return np.asarray(Image.open(path).convert('RGB').resize((size, size), Image.LANCZOS)).astype('f4')/255
    pbr = look['pbrMetallicRoughness']
    rough, metal = pbr.get('roughnessFactor', 1), pbr.get('metallicFactor', 1)
    tone = tuple(cutout.encoded(np.array(pbr.get('baseColorFactor', [1, 1, 1, 1])[:3], 'f4')))
    for tail, v in (('c', load(pbr.get('baseColorTexture'), tone)), ('n', load(look.get('normalTexture'), (.5, .5, 1))), ('s', load(pbr.get('metallicRoughnessTexture'), (1, rough, metal)))):
        mips: list[cutout.Bytes] = []
        v = cutout.linear(v) if tail == 'c' else v
        if tail == 's' and v[..., 0].mean() < .03:
            # Some downloads leave the occlusion channel black, which would hide all light from the sky.
            v = np.dstack((np.ones_like(v[..., 0]), v[..., 1:]))
        while min(v.shape[:2]) >= 4:
            shown = cutout.encoded(v) if tail == 'c' else v
            mips.append((np.clip(np.dstack((shown, np.ones(shown.shape[:2], 'f4'))), 0, 1)*255+.5).astype('u1'))
            v = cutout.halve(v)
        cutout.write_dds(out/f'{name}_{tail}.dds', mips, True)
    return name


def people(folder: Path) -> list[Model]:
    z = np.load(folder/'figures.npz')
    out: list[Model] = []
    for key in z['names']:
        lods = [[z[f'{key}/{k}'].astype(np.int64).reshape(-1, 3)] for k in range(4)]
        lively = key.split('-')[1] in ('jubilee', 'salute', 'shout', 'clap')
        out.append(Model(str(key), z[f'{key}/at']/14000., z[f'{key}/normal']/127., z[f'{key}/uv']/65535., lods, [key.split('-')[0]+('!' if lively else '')]))
    return out


def main(folder: Path) -> None:
    target = folder/'Kit'
    target.mkdir(exist_ok=True)
    jobs: list[tuple[str, str, str]] = [(f'people:{p}', p.stem, str(target)) for p in sorted((ROOT/'Assets/People').glob('*.png'))]
    models = people(ROOT/'Assets/People')
    for source in sorted((ROOT/'Assets/Props').iterdir()):
        if not source.is_dir():
            continue
        model = prop(source)
        models.append(model)
        doc = json.loads((source/(source.name+'.gltf')).read_text(encoding='utf8'))
        names: list[str] = []
        def order(index: int) -> None:
            node = doc['nodes'][index]
            if SKIP.search(node.get('name', '')):
                return
            if 'mesh' in node:
                for part in doc['meshes'][node['mesh']]['primitives']:
                    look = doc['materials'][part['material']]
                    if look.get('alphaMode') != 'BLEND' and look['name'] not in names:
                        names.append(look['name'])
            for child in node.get('children', []):
                order(child)
        for root in doc['scenes'][doc.get('scene', 0)]['nodes']:
            order(root)
        jobs += [(f'{source}|{n}', f'{source.name}~{k}', str(target)) for k, n in enumerate(names)]
        print(source.name, [sum(len(t) for t in level) for level in model.lods], 'size', np.round(np.ptp(model.at, axis=0), 2), 'low', round(float(model.at[:, 1].min()), 3), flush=True)
    with ProcessPoolExecutor(4) as pool:
        print(len(list(pool.map(pictures, jobs))), 'materials')
    text = lambda s: s.encode().ljust(40, b'\0')
    with (folder/'Kit.bin').open('wb') as out:
        out.write(b'KIT1'+struct.pack('<I', len(models)))
        for m in models:
            # The downloads are right-handed, the engine is left-handed.
            flip = np.array([-1., 1, 1])
            at, normal = m.at*flip, m.normal*flip
            out.write(text(m.name)+struct.pack('<2I', len(at), len(m.skins)))
            for s in m.skins:
                out.write(text(s))
            out.write(struct.pack(f'<{4*len(m.skins)}I', *[t.size for level in m.lods for t in level]))
            first = m.lods[0][0]
            a, b, c = at[first].transpose(1, 0, 2)
            wrong = float((np.cross(c-a, b-a)*normal[first[:, 0]]).sum()) < 0
            for v in (at, normal, m.uv):
                v.astype('<f4').tofile(out)
            for level in m.lods:
                for t in level:
                    (t[:, ::-1] if wrong else t).astype('<u4').tofile(out)


if __name__ == '__main__':
    main(Path(sys.argv[1]))
