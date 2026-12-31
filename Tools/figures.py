"""Dress, pose and slim the CC0 people of MakeHuman into Assets/People. Not part of the build.

Usage: python -B Tools/figures.py <folder with base.obj, default.mhskel, default_weights.mhw, *.target and the unpacked system
assets in sys/>. Needs Build/slim.dll. Tools/models.py packs the result and Game/Kit.h sets the people down.
"""
import ctypes
import json
import sys
from dataclasses import dataclass, field
from pathlib import Path
import cv2
import numpy as np
from numpy.typing import NDArray
from PIL import Image
from scipy.ndimage import distance_transform_edt
from scipy.sparse import coo_matrix
from scipy.sparse.csgraph import connected_components

F = NDArray[np.float64]
I = NDArray[np.int64]
ROOT = Path(__file__).resolve().parents[1]
SIZE = 1024
# Cells of the picture: left, top, width, height. The shader dyes TOP and CAP in a colour per person.
TOP, LEGS, HEAD = (0, 0, 512, 512), (512, 0, 512, 512), (0, 512, 512, 512)
HAIR, SHOES, BODY = (512, 512, 256, 256), (768, 512, 256, 256), (512, 768, 256, 256)
EYES, BROW, CAP = (768, 768, 128, 128), (768, 896, 128, 128), (896, 768, 128, 128)
# Triangles of the four levels.
LEVELS = (7600, 2100, 560, 200)


@dataclass
class Part:
    """Faces with their own texture. verts refer to at, uvs to uv."""
    at: F
    uv: F
    verts: I
    uvs: I
    weights: F
    picture: NDArray[np.uint8]
    bump: NDArray[np.uint8] | None = None
    cell: tuple[int, int, int, int] = LEGS


@dataclass
class Person:
    name: str
    race: str
    sex: str
    age: str
    skin: str
    suit: str
    shoes: str
    hair: str
    heavy: float = 0
    hue: tuple[float, float, float] = (1, 1, 1)
    legs: tuple[float, float, float] = (1, 1, 1)
    cap: bool = False
    work: bool = False


PEOPLE = [
    Person('ben', 'caucasian', 'male', 'young', 'young_caucasian_male', 'male_casualsuit04', 'shoes06', 'short02', 0, (.55, .42, .30)),
    Person('kofi', 'african', 'male', 'young', 'young_african_male', 'male_casualsuit06', 'shoes05', 'short04', .1, (.5, .5, .5), (.42, .42, .46)),
    Person('ken', 'asian', 'male', 'young', 'middleage_asian_male', 'male_casualsuit02', 'shoes02', '', 0, (1, 1, 1), (1, 1, 1), True),
    Person('otto', 'caucasian', 'male', 'old', 'old_caucasian_male', 'male_casualsuit03', 'shoes01', 'short02', .35, (2.1, 2.2, 2.3), (.75, .66, .52)),
    Person('urs', 'caucasian', 'male', 'old', 'middleage_caucasian_male', 'male_casualsuit04', 'shoes02', '', .85, (1, 1, 1), (.50, .50, .55), True),
    Person('raj', 'asian', 'male', 'young', 'young_asian_male', 'male_casualsuit05', 'shoes04', 'short02', .2, (.16, .15, .15)),
    Person('anna', 'caucasian', 'female', 'young', 'young_caucasian_female', 'female_casualsuit01', 'shoes06', 'ponytail01', 0, (1, .9, .8)),
    Person('zoe', 'african', 'female', 'young', 'young_african_female', 'female_casualsuit02', 'shoes05', 'afro01', .2),
    Person('mei', 'asian', 'female', 'young', 'young_asian_female', 'female_casualsuit01', 'shoes03', 'bob01', 0, (1, 1, 1), (.95, .85, .68)),
    Person('ruth', 'caucasian', 'female', 'old', 'old_caucasian_female', 'female_casualsuit01', 'shoes01', 'bob02', .45, (.92, .92, .95), (.55, .50, .50)),
    Person('lea', 'caucasian', 'female', 'young', 'middleage_caucasian_female', 'female_casualsuit01', 'shoes02', 'long01', .1, (1.1, .8, .55), (.36, .36, .40)),
    Person('tim', 'caucasian', 'male', 'child', 'young_caucasian_male2', 'male_casualsuit04', 'shoes06', '', 0, (1, 1, 1), (.9, .85, .8), True),
    Person('max', 'caucasian', 'male', 'young', 'young_caucasian_male2', 'male_worksuit01', 'shoes04', '', .1, (1, 1, 1), (1, 1, 1), True, True),
    Person('sam', 'african', 'male', 'old', 'middleage_african_male', 'male_worksuit01', 'shoes02', '', .3, (1, 1, 1), (1, 1, 1), True, True),
]


@dataclass
class Pose:
    """Directions of the limbs: x to the left of the figure, y up, z ahead. Left side first."""
    name: str
    seated: bool
    upper: tuple[tuple[float, float, float], tuple[float, float, float]]
    lower: tuple[tuple[float, float, float], tuple[float, float, float]]
    lean: float = 0
    twist: float = 0
    nod: float = 0
    curl: float = 25
    thigh: tuple[tuple[float, float, float], tuple[float, float, float]] = ((.10, -1, .02), (-.10, -1, .02))
    shin: tuple[tuple[float, float, float], tuple[float, float, float]] = ((.02, -1, -.04), (-.02, -1, -.04))


SIT = dict(thigh=((.16, -.06, 1), (-.16, -.06, 1)), shin=((.03, -1, .06), (-.03, -1, -.05)))
POSES = [
    # Hands on the thighs, looking to the road.
    Pose('rest', True, ((.22, -1, .32), (-.22, -1, .28)), ((-.12, -.42, 1), (.10, -.45, 1)), 4, 6, -2, **SIT),
    # Elbows on the knees.
    Pose('watch', True, ((.16, -.90, .50), (-.16, -.90, .50)), ((-.50, .02, .9), (.50, -.04, .9)), 40, -5, -24, **SIT),
    # Arms folded.
    Pose('fold', True, ((.24, -1, .34), (-.24, -1, .30)), ((-1, .12, .36), (1, .02, .42)), 2, -8, 0, 40, **SIT),
    # Clapping in front of the chest.
    Pose('clap', True, ((.34, -1, .55), (-.34, -1, .55)), ((-.60, .62, .75), (.60, .62, .75)), 7, 4, 3, 8, **SIT),
    # One fist up.
    Pose('shout', True, ((.42, .95, .22), (-.24, -1, .30)), ((-.10, 1, .10), (.10, -.35, 1)), 3, -10, 6, 70, **SIT),
    Pose('jubilee', False, ((.62, .95, .12), (-.62, .95, .12)), ((-.02, 1, .10), (.02, 1, .10)), -4, 3, 12, 30),
    Pose('salute', False, ((.30, -1, .10), (-.50, .92, .20)), ((-.10, -.80, .55), (.06, 1, .15)), 0, 8, 8, 65),
    Pose('stand', False, ((.24, -1, -.04), (-.24, -1, .0)), ((.05, -1, .22), (-.05, -1, .22)), 0, 5, 0),
    Pose('hips', False, ((.62, -1, -.30), (-.62, -1, -.30)), ((-.85, -.55, .62), (.85, -.55, .62)), 1, -6, 2, 45),
    # A tablet or a tool in both hands.
    Pose('work', False, ((.22, -1, .20), (-.22, -1, .20)), ((-.42, -.05, 1), (.42, -.05, 1)), 9, 0, -24, 45),
]
FANS = ('rest', 'watch', 'fold', 'clap', 'shout', 'jubilee', 'salute')
CREW = ('stand', 'hips', 'work')


def unit(v: F) -> F:
    return v/np.linalg.norm(v)


def about(axis: F, angle: float) -> F:
    x, y, z = unit(axis)
    k = np.array([[0, -z, y], [z, 0, -x], [-y, x, 0]])
    return np.eye(3)+np.sin(angle)*k+(1-np.cos(angle))*k@k


def towards(a: F, b: F) -> F:
    """Shortest rotation from direction a to direction b."""
    a, b = unit(a), unit(b)
    axis = np.cross(a, b)
    size = np.linalg.norm(axis)
    return np.eye(3) if size < 1e-6 else about(axis, float(np.arctan2(size, a@b)))


def wavefront(path: Path, keep: str | None = None) -> tuple[F, F, I, I]:
    points: list[list[float]] = []
    tiles: list[list[float]] = []
    faces: list[list[int]] = []
    seams: list[list[int]] = []
    group = ''
    for line in path.read_text(encoding='utf8').splitlines():
        word = line.split()
        if not word:
            continue
        if word[0] == 'v':
            points.append([float(x) for x in word[1:4]])
        elif word[0] == 'vt':
            tiles.append([float(x) for x in word[1:3]])
        elif word[0] == 'g':
            group = word[1] if len(word) > 1 else ''
        elif word[0] == 'f' and (keep is None or group == keep):
            pair = [w.split('/') for w in word[1:]]
            for k in range(1, len(pair)-1):
                corner = (pair[0], pair[k], pair[k+1])
                faces.append([int(c[0])-1 for c in corner])
                seams.append([int(c[1])-1 for c in corner])
    return np.array(points), np.array(tiles), np.array(faces), np.array(seams)


def shape(source: Path, name: str, at: F, strength: float = 1) -> None:
    for line in (source/f'{name}.target').read_text(encoding='utf8').splitlines():
        if line and line[0] != '#':
            word = line.split()
            at[int(word[0])] += strength*np.array([float(x) for x in word[1:4]])


@dataclass
class Fit:
    folder: Path
    mesh: Path
    refs: I
    shares: F
    offsets: F
    scale: list[tuple[int, int, float]]
    hidden: set[int] = field(default_factory=set)


def fitting(path: Path) -> Fit:
    refs: list[list[int]] = []
    shares: list[list[float]] = []
    offsets: list[list[float]] = []
    scale: list[tuple[int, int, float]] = [(0, 0, 0.)]*3
    hidden: set[int] = set()
    mesh, mode = path.with_suffix('.obj'), ''
    for line in path.read_text(encoding='utf8').splitlines():
        word = line.split()
        if not word or word[0][0] == '#':
            continue
        if word[0] in ('verts', 'delete_verts'):
            mode = word[0]
        elif word[0] == 'obj_file':
            mesh = path.parent/word[1]
        elif word[0] in ('x_scale', 'y_scale', 'z_scale'):
            scale['xyz'.index(word[0][0])] = (int(word[1]), int(word[2]), float(word[3]))
        elif mode == 'verts' and word[0].isdigit():
            if len(word) == 1:
                refs.append([int(word[0])]*3); shares.append([1, 0, 0]); offsets.append([0, 0, 0])
            else:
                refs.append([int(x) for x in word[:3]]); shares.append([float(x) for x in word[3:6]]); offsets.append([float(x) for x in word[6:9]])
        elif mode == 'delete_verts':
            k = 0
            while k < len(word):
                if k+2 < len(word) and word[k+1] == '-':
                    hidden.update(range(int(word[k]), int(word[k+2])+1)); k += 3
                else:
                    hidden.add(int(word[k])); k += 1
    return Fit(path.parent, mesh, np.array(refs), np.array(shares), np.array(offsets), scale, hidden)


def wear(fit: Fit, base: F, weights: F) -> tuple[F, F, F, I, I]:
    size = np.array([abs(base[a, k]-base[b, k])/d if d else 1 for k, (a, b, d) in enumerate(fit.scale)])
    at = np.einsum('nkj,nk->nj', base[fit.refs], fit.shares)+fit.offsets*size
    bones = np.einsum('nkj,nk->nj', weights[fit.refs], np.clip(fit.shares, 0, None))
    bones /= np.maximum(bones.sum(1, keepdims=True), 1e-6)
    points, uv, faces, seams = wavefront(fit.mesh)
    if len(points) != len(at):
        raise ValueError(f'{fit.mesh} does not match its fitting')
    return at, bones, uv, faces, seams


def picture(folder: Path, tail: str = '_diffuse.png') -> NDArray[np.uint8]:
    found = sorted(folder.glob('*'+tail))
    if not found:
        raise FileNotFoundError(f'{folder}/*{tail}')
    return np.asarray(Image.open(found[0]).convert('RGBA').resize((SIZE, SIZE), Image.LANCZOS))


def islands(uv: I, count: int) -> I:
    """Number of the connected piece of the texture for every face."""
    a, b = np.r_[uv[:, 0], uv[:, 1]], np.r_[uv[:, 1], uv[:, 2]]
    _, label = connected_components(coo_matrix((np.ones(len(a)), (a, b)), (count, count)), directed=False)
    return label[uv[:, 0]]


def covered(uv: F, tris: I) -> NDArray[np.bool_]:
    """Texels that some triangle uses."""
    mask = np.zeros((SIZE, SIZE), np.uint8)
    for t in np.rint(np.stack([uv[tris][..., 0], 1-uv[tris][..., 1]], -1)*SIZE).astype(np.int32):
        cv2.fillConvexPoly(mask, t, 1)
    return mask > 0


def cloth(rgba: NDArray[np.uint8], shade: NDArray[np.uint8] | None, used: NDArray[np.bool_]) -> NDArray[np.uint8]:
    """Grey cloth for the dye: the printed blue goes, folds and stitching stay."""
    rgb = rgba[..., :3].astype(np.float32)
    grey = rgb@np.array([.30, .59, .11], np.float32)
    blue = (rgb[..., 2] > rgb[..., 0]*1.45) & (rgb[..., 2] > 60)
    if blue.mean() > .12:
        # Lettering, logo and orange trim stand on blue cloth. Take them out.
        trim = cv2.dilate(((rgb[..., 0] > rgb[..., 2]*.80) & (rgba[..., 3] > 0)).astype(np.uint8), np.ones((9, 9), np.uint8))
        patch = cv2.inpaint(np.clip(grey, 0, 255).astype(np.uint8), trim*(cv2.dilate(blue.astype(np.uint8), np.ones((41, 41), np.uint8))), 5, cv2.INPAINT_TELEA)
        grey = patch.astype(np.float32)
    if shade is not None:
        grey = grey*(.35+.65*shade[..., 0]/255)
    body = grey[used & (rgba[..., 3] > 128)]
    grey = np.clip(grey/np.percentile(body[body > 12] if (body > 12).any() else body, 92), 0, 1.15)*200
    return np.dstack([grey, grey, grey, np.full_like(grey, 255)]).clip(0, 255).astype(np.uint8)


def dyed(rgba: NDArray[np.uint8], tone: tuple[float, float, float], shade: NDArray[np.uint8] | None = None, solid: bool = True) -> NDArray[np.uint8]:
    rgb = rgba[..., :3].astype(np.float32)*np.array(tone, np.float32)
    if max(tone) > 1.5 or max(tone) < .6:
        # Strong dyes also take the colour of the photograph away.
        grey = rgba[..., :3].astype(np.float32).mean(-1, keepdims=True)
        rgb = (.25*rgba[..., :3]+.75*grey)*np.array(tone, np.float32)
    if shade is not None:
        rgb *= (.35+.65*shade[..., :1]/255)
    return np.dstack([rgb.clip(0, 255), np.full(rgb.shape[:2], 255) if solid else rgba[..., 3]]).astype(np.uint8)


class Body:
    def __init__(self, source: Path) -> None:
        self.source = source
        self.rest, self.uv, self.faces, self.seams = wavefront(source/'base.obj', 'body')
        rig = json.loads((source/'default.mhskel').read_text(encoding='utf8'))
        self.joints: dict[str, list[int]] = rig['joints']
        self.bones: dict[str, dict[str, str | None]] = rig['bones']
        # Parents first.
        self.order: list[str] = []
        while len(self.order) < len(self.bones):
            self.order += [b for b, v in self.bones.items() if b not in self.order and (v['parent'] is None or v['parent'] in self.order)]
        table = json.loads((source/'default_weights.mhw').read_text(encoding='utf8'))['weights']
        self.weights = np.zeros((len(self.rest), len(self.order)))
        for bone, rows in table.items():
            if bone in self.bones:
                pairs = np.array(rows)
                self.weights[pairs[:, 0].astype(int), self.order.index(bone)] = pairs[:, 1]
        total = self.weights.sum(1, keepdims=True)
        self.weights = np.where(total > 0, self.weights/np.maximum(total, 1e-9), np.eye(len(self.order))[self.order.index('root')])

    def spot(self, at: F, bone: str, end: str) -> F:
        name = self.bones[bone][end]
        assert name
        return at[self.joints[name]].mean(0)

    def pose(self, at: F, p: Pose, rng: np.random.Generator) -> F:
        """One 3x4 matrix per bone, for points in the shape of this person."""
        jitter = lambda v: np.array(v)+rng.normal(0, .045, 3)
        aims: dict[str, F] = {}
        turns: dict[str, F] = {}
        x, y = np.array([1., 0, 0]), np.array([0., 1, 0])
        for bone in ('spine05', 'spine04', 'spine03', 'spine02', 'spine01'):
            turns[bone] = about(x, np.radians(p.lean/5))@about(y, np.radians(p.twist/5))
        for bone in ('neck01', 'neck02', 'head'):
            turns[bone] = about(x, np.radians(-p.nod/3-p.lean*.18))@about(y, np.radians(p.twist*.8+rng.normal(0, 5))/3)
        for k, side in enumerate('LR'):
            up = unit(np.array(p.upper[k]))
            lift = max(0., up[1]+.25)
            sign = 1 if side == 'L' else -1
            turns['clavicle.'+side] = about(np.array([0, 0, 1.]), sign*np.radians(22*lift))
            aims['upperarm01.'+side] = jitter(p.upper[k])
            aims['lowerarm01.'+side] = jitter(p.lower[k])
            aims['wrist.'+side] = aims['lowerarm01.'+side]+rng.normal(0, .08, 3)
            aims['upperleg01.'+side] = np.array(p.thigh[k])+rng.normal(0, .03, 3)
            aims['lowerleg01.'+side] = np.array(p.shin[k])+rng.normal(0, .03, 3)
            aims['foot.'+side] = np.array([sign*(.22+rng.normal(0, .08)), -.50, 1])
        ends = {'upperarm01': 'upperarm02', 'lowerarm01': 'lowerarm02', 'upperleg01': 'upperleg02', 'lowerleg01': 'lowerleg02', 'wrist': 'finger3-1', 'foot': 'foot'}
        world: dict[str, F] = {}
        for bone in self.order:
            parent = self.bones[bone]['parent']
            above = world[parent] if parent else np.eye(4)
            joint = self.spot(at, bone, 'head')
            turn = turns.get(bone, np.eye(3))
            stem, side = bone.split('.') if '.' in bone else (bone, '')
            if bone in aims:
                tip = self.spot(at, ends[stem]+'.'+side, 'head' if stem == 'wrist' else 'tail')
                # The target is given in the frame of the figure, so take the turn of the parent out.
                turn = towards(tip-joint, above[:3, :3].T@unit(aims[bone]))
            elif stem.startswith('finger'):
                finger = self.spot(at, bone, 'tail')-joint
                palm = np.cross(self.spot(at, 'finger2-1.'+side, 'head')-self.spot(at, 'wrist.'+side, 'head'), self.spot(at, 'finger5-1.'+side, 'head')-self.spot(at, 'wrist.'+side, 'head'))
                palm = unit(palm)*(1 if side == 'L' else -1)
                share = .35 if stem.startswith('finger1') else 1
                turn = about(np.cross(finger, palm), np.radians(p.curl*share*rng.uniform(.8, 1.2)))
            local = np.eye(4)
            local[:3, :3] = turn
            local[:3, 3] = joint-turn@joint
            world[bone] = above@local
        return np.stack([world[b][:3] for b in self.order])


def headgear(at: F, weights: F, faces: I, order: list[str]) -> tuple[F, F, I]:
    """A cap from the scalp itself, a finger thick, with a bent peak."""
    skull = np.flatnonzero(weights[:, order.index('head')] > .5)
    skull = skull[np.isin(skull, faces)]
    crown = at[skull, 1].max()
    near = skull[at[skull, 1] > crown-1.5]
    middle = np.array([0, crown, at[near, 2].mean()])
    line = lambda q: crown-.93+.13*(q[:, 2]-middle[2])
    normal = normals(at, faces)
    inside = np.zeros(len(at), bool)
    inside[skull] = at[skull, 1] > line(at[skull])
    pick = faces[inside[faces].all(1)]
    used, index = np.unique(pick, return_inverse=True)
    shell = at[used]+normal[used]*.10
    # Even out hairline and brow.
    links = index.reshape(-1, 3)
    for _ in range(4):
        total, count = np.zeros_like(shell), np.zeros((len(shell), 1))
        for a, b in ((0, 1), (1, 2), (2, 0), (1, 0), (2, 1), (0, 2)):
            np.add.at(total, links[:, a], shell[links[:, b]]); np.add.at(count, links[:, a], 1)
        shell = .5*shell+.5*total/np.maximum(count, 1)
    shell = middle+(shell-middle)*np.array([1.05, 1.05, 1.05])
    low = shell[shell[:, 1] < np.quantile(shell[:, 1], .25)]
    front = low[:, 2].max()
    half = np.abs(low[:, 0]).max()*.86
    rows, cols = 5, 13
    peak = []
    for r in range(rows):
        for c in range(cols):
            a = np.radians(-68+136*c/(cols-1))
            t = r/(rows-1)
            back = middle[2]+(front-middle[2])*np.cos(a)*.98
            reach = t*.72*np.cos(a*.98)**.5
            y = float(line(np.array([[0, 0, back]]))[0])+.13-.16*t-.10*(np.sin(a)**2)*(1+t)
            peak.append([half*np.sin(a)*(1-.04*t), y, back+reach])
    grid = np.arange(rows*cols).reshape(rows, cols)
    quads = np.stack([grid[:-1, :-1], grid[1:, :-1], grid[1:, 1:], grid[:-1, 1:]], -1).reshape(-1, 4)
    tris = np.r_[quads[:, [0, 1, 2]], quads[:, [0, 2, 3]]]
    points = np.r_[shell, np.array(peak)]
    tris = np.r_[links, tris+len(shell)]
    turn = np.arctan2(points[:, 0]-middle[0], points[:, 2]-middle[2])/np.pi
    high = (points[:, 1]-points[:, 1].min())/np.ptp(points[:, 1])
    return points, np.stack([.5+.48*turn*(1-.7*high), .02+.96*high], 1), tris


def normals(at: F, faces: I) -> F:
    out = np.zeros_like(at)
    face = np.cross(at[faces[:, 1]]-at[faces[:, 0]], at[faces[:, 2]]-at[faces[:, 0]])
    for k in range(3):
        np.add.at(out, faces[:, k], face)
    return out/np.maximum(np.linalg.norm(out, axis=1, keepdims=True), 1e-9)


def dress(body: Body, who: Person) -> tuple[F, list[Part]]:
    """Body in the shape of this person and all parts with their pictures, before posing."""
    source, assets = body.source, body.source/'sys'
    at = body.rest.copy()
    shape(source, f'{who.race}-{who.sex}-{who.age}', at)
    if who.heavy:
        shape(source, f'universal-{who.sex}-{who.age}-averagemuscle-maxweight', at, who.heavy)
    parts: list[Part] = []
    hidden: set[int] = set()
    waist = body.spot(at, 'spine05', 'head')[1]

    def add(folder: str, name: str, kind: str) -> None:
        fit = fitting(sorted((assets/folder/name).glob('*.mhclo'))[0])
        place, bones, uv, faces, seams = wear(fit, at, body.weights)
        hidden.update(fit.hidden)
        if kind == 'suit':
            image = picture(fit.folder)
            shade = picture(fit.folder, '_ao.png') if list(fit.folder.glob('*_ao.png')) else None
            bump = picture(fit.folder, '_normal.png')[..., :3] if list(fit.folder.glob('*_normal.png')) else None
            label = islands(seams, len(uv))
            height = place[faces].mean(1)[:, 1]
            upper = np.zeros(len(faces), bool)
            for k in np.unique(label):
                upper[label == k] = who.work or height[label == k].mean() > waist-.2
            for mask, cell in ((upper, TOP), (~upper, LEGS)):
                if mask.any():
                    look = cloth(image, shade, covered(uv, seams[mask])) if cell == TOP else dyed(image, who.legs, shade)
                    parts.append(Part(place, uv, faces[mask], seams[mask], bones, look, bump, cell))
        elif kind == 'shoes':
            # Socks stay well inside trousers.
            if who.suit != 'female_casualsuit02':
                for side in 'LR':
                    ankle, knee = body.spot(at, 'foot.'+side, 'head'), body.spot(at, 'lowerleg01.'+side, 'head')
                    leg = (np.sign(place[:, 0]) == np.sign(ankle[0])) & (place[:, 1] > ankle[1]+.12)
                    axis = ankle+(knee-ankle)*((place[leg, 1]-ankle[1])/(knee[1]-ankle[1]))[:, None]
                    place[leg] = axis+(place[leg]-axis)*.62
            parts.append(Part(place, uv, faces, seams, bones, dyed(picture(fit.folder), (1, 1, 1)), None, SHOES))
        elif kind == 'hair':
            parts.append(Part(place, uv, faces, seams, bones, dyed(picture(fit.folder), who.hue, None, False), None, HAIR))
        elif kind == 'eyes':
            image = np.asarray(Image.open(assets/'eyes/materials/brown_eye.png').convert('RGBA').resize((SIZE, SIZE)))
            parts.append(Part(place, uv, faces, seams, bones, dyed(image, (1, 1, 1)), None, EYES))
        elif kind == 'brow':
            image = np.asarray(Image.open(sorted(fit.folder.glob('*.png'))[0]).convert('RGBA').resize((SIZE, SIZE)))
            parts.append(Part(place, uv, faces, seams, bones, image, None, BROW))

    add('clothes', who.suit, 'suit')
    if who.suit not in ('male_casualsuit01', 'male_elegantsuit01'):
        add('clothes', who.shoes, 'shoes')
    if who.hair:
        add('hair', who.hair, 'hair')
    add('eyes', 'low-poly', 'eyes')
    add('eyebrows', 'eyebrow001' if who.sex == 'male' else 'eyebrow008', 'brow')
    if who.cap:
        points, uv, tris = headgear(at, body.weights, body.faces, body.order)
        bones = np.zeros((len(points), len(body.order)))
        bones[:, body.order.index('head')] = 1
        weave = np.full((SIZE, SIZE, 4), 200, np.uint8)
        v, u = np.mgrid[0:SIZE, 0:SIZE]/SIZE
        weave[..., :3] = (200*(1-.22*np.exp(-((np.mod(u*6, 1)-.5)/.03)**2))*(1-.25*np.exp(-((v-.93)/.012)**2)))[..., None].astype(np.uint8)
        weave[..., 3] = 255
        parts.append(Part(points, uv, tris, tris, bones, weave, None, CAP))
    # Bare skin that no garment covers: the head with its own cell, the rest in a small one.
    gone = np.zeros(len(at), bool)
    gone[list(hidden)] = True
    shown = ~gone[body.faces].all(1)
    skin = picture(assets/'skins'/who.skin, '.png')
    skin = dyed(skin, (1, 1, 1))
    head = body.weights[:, [body.order.index(b) for b in body.order if b in ('head', 'neck02', 'neck03', 'jaw') or 'oris' in b or 'ocul' in b or 'levator' in b or 'special' in b or 'temporalis' in b or 'risorius' in b or 'eye' in b or 'orbicularis' in b]].sum(1)
    high = head[body.faces].min(1) > .3
    for mask, cell in ((shown & high, HEAD), (shown & ~high, BODY)):
        if mask.any():
            parts.append(Part(at, body.uv, body.faces[mask], body.seams[mask], body.weights, skin, None, cell))
    return at, parts


def compose(parts: list[Part]) -> tuple[NDArray[np.uint8], NDArray[np.uint8], list[F]]:
    """Fill the sheet and return the texture coordinates of each part on it."""
    sheet = np.zeros((SIZE, SIZE, 4), np.uint8)
    relief = np.full((SIZE, SIZE, 3), (128, 128, 255), np.uint8)
    out: list[F] = []
    for part in parts:
        left, top, wide, high = part.cell
        used = part.uv[np.unique(part.uvs)]
        # Textures are stored from the top, coordinates from the bottom.
        low, big = used.min(0), used.max(0)
        low, big = np.clip(low, 0, 1), np.clip(big, 0, 1)
        box = [int(low[0]*SIZE), int((1-big[1])*SIZE), int(np.ceil(big[0]*SIZE)), int(np.ceil((1-low[1])*SIZE))]
        image = part.picture.copy()
        if part.cell not in (HAIR, BROW):
            # Bleed the used area outwards so that small copies show no seams.
            near = distance_transform_edt(~covered(part.uv, part.uvs), return_distances=False, return_indices=True)
            image = image[tuple(near)]
        gap = 3
        size = (wide-2*gap, high-2*gap)
        crop = cv2.resize(image[box[1]:box[3], box[0]:box[2]], size, interpolation=cv2.INTER_AREA)
        padded = cv2.copyMakeBorder(crop, gap, gap, gap, gap, cv2.BORDER_REPLICATE)
        sheet[top:top+high, left:left+wide] = padded
        if part.bump is not None:
            folds = cv2.resize(part.bump[box[1]:box[3], box[0]:box[2]], size, interpolation=cv2.INTER_AREA)
            relief[top:top+high, left:left+wide] = cv2.copyMakeBorder(folds, gap, gap, gap, gap, cv2.BORDER_REPLICATE)
        u = (part.uv[:, 0]*SIZE-box[0])/(box[2]-box[0])*size[0]+left+gap
        v = ((1-part.uv[:, 1])*SIZE-box[1])/(box[3]-box[1])*size[1]+top+gap
        out.append(np.stack([u, v], 1)/SIZE)
    return sheet, relief, out


def join(parts: list[Part], tiles: list[F], bones: F) -> tuple[F, F, F, I]:
    """Pose all parts and weld them into one mesh: points, normals, tiles, triangles."""
    points: list[F] = []
    shine: list[F] = []
    flat: list[F] = []
    tris: list[I] = []
    start = 0
    for part, uv in zip(parts, tiles):
        blend = np.einsum('nb,bij->nij', part.weights, bones)
        at = np.einsum('nij,nj->ni', blend[:, :, :3], part.at)+blend[:, :, 3]
        normal = normals(at, part.verts)
        pair, index = np.unique(np.stack([part.verts.ravel(), part.uvs.ravel()], 1), axis=0, return_inverse=True)
        points.append(at[pair[:, 0]]); shine.append(normal[pair[:, 0]]); flat.append(uv[pair[:, 1]])
        tris.append(index.reshape(-1, 3)+start)
        start += len(pair)
    return np.concatenate(points)*.1, np.concatenate(shine), np.concatenate(flat), np.concatenate(tris)


def slimmer() -> ctypes.CDLL:
    lib = ctypes.CDLL(str(ROOT/'Build/slim.dll'))
    lib.slim.restype = ctypes.c_size_t
    lib.order.restype = ctypes.c_size_t
    return lib


def levels(lib: ctypes.CDLL, at: F, normal: F, uv: F, tris: I, goals: tuple[int, ...], loose: int = 2) -> tuple[I, list[I]]:
    """Vertices that survive in the finest level, and the triangles of every level in terms of them."""
    points = np.ascontiguousarray(at, np.float32)
    extra = np.ascontiguousarray(np.hstack([normal, np.floor(uv[:, :1]*2)+2*np.floor(uv[:, 1:2]*2)]), np.float32)
    ref = lambda a: a.ctypes.data_as(ctypes.c_void_p)
    out: list[I] = []
    source = np.ascontiguousarray(tris.ravel(), np.uint32)
    # Far levels may close the seams of the texture: corners at one place become one.
    _, first, same = np.unique(points, axis=0, return_index=True, return_inverse=True)
    weld = first[same.ravel()].astype(np.uint32)
    for k, goal in enumerate(goals):
        if k == loose:
            source = np.ascontiguousarray(weld[source])
        target = np.empty_like(source)
        n = lib.slim(ref(target), ref(source), ctypes.c_size_t(source.size), ref(points), ref(extra), ctypes.c_size_t(len(points)), ctypes.c_size_t(goal*3), ctypes.c_float((.02, .05, .15, .5)[min(k, 3)]), int(k >= loose))
        target = np.ascontiguousarray(target[:n])
        lib.order(ref(target), ctypes.c_size_t(n), ctypes.c_size_t(len(points)))
        out.append(target.astype(np.int64))
        if k == 0:
            source = target
    used = np.unique(out[0])
    spot = np.zeros(len(points), np.int64)
    spot[used] = np.arange(len(used))
    return used, [spot[o] for o in out]


def main(source: Path, only: str = '') -> None:
    target = ROOT/'Assets/People'
    target.mkdir(exist_ok=True)
    lib = slimmer()
    body = Body(source)
    store: dict[str, NDArray[np.generic]] = {}
    names: list[str] = []
    for number, who in enumerate(PEOPLE):
        if only and who.name != only:
            continue
        at, parts = dress(body, who)
        sheet, relief, tiles = compose(parts)
        Image.fromarray(sheet).save(target/f'{who.name}.png', optimize=True)
        Image.fromarray(relief).save(target/f'{who.name}_bump.jpg', quality=90)
        for p in POSES:
            if p.name not in (CREW if who.work else FANS):
                continue
            rng = np.random.default_rng(number*100+POSES.index(p))
            points, normal, uv, tris = join(parts, tiles, body.pose(at, p, rng))
            if p.seated:
                # The seat touches the underside of the thighs, the trunk stands above the origin.
                hips = points[(np.abs(points[:, 2]-points[:, 2].min()) < .30) & (points[:, 1] < np.quantile(points[:, 1], .5))]
                near = points[(points[:, 2] > points[:, 2].min()+.05) & (points[:, 2] < points[:, 2].min()+.30)]
                points -= [np.median(near[:, 0]), near[:, 1].min()+.015, np.median(hips[:, 2])]
            else:
                points -= [np.median(points[:, 0]), points[:, 1].min(), np.median(points[:, 2])]
            used, lods = levels(lib, points, normal, uv, tris, LEVELS)
            key = f'{who.name}-{p.name}'
            names.append(key)
            store[key+'/at'] = np.rint(points[used]*14000).astype(np.int16)
            store[key+'/normal'] = np.rint(normal[used]*127).astype(np.int8)
            store[key+'/uv'] = np.rint(np.clip(uv[used], 0, 1)*65535).astype(np.uint16)
            for k, lod in enumerate(lods):
                store[f'{key}/{k}'] = lod.astype(np.uint16)
            print(key, len(tris), '->', [len(o)//3 for o in lods], 'height', round(float(np.ptp(points[:, 1])), 2), flush=True)
    store['names'] = np.array(names)
    if not only:
        np.savez_compressed(target/'figures.npz', **store)
    else:
        np.savez_compressed(ROOT/'Build/figures-test.npz', **store)


if __name__ == '__main__':
    main(Path(sys.argv[1]), sys.argv[2] if len(sys.argv) > 2 else '')
