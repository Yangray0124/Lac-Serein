"""Trees of the maple pass in late October: eight kinds from the builders of the first circuit, with autumn leaves.

Cedar, cypress, golden larch, copper beech, red pine, yellow birch, red maple and orange maple. Writes Boughs, TreeViews and
Trees.bin into the folder of this map. The bark is the same as in Build/Vegetation."""
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path
import math
import os
import random
import sys
os.environ.setdefault('OPENBLAS_NUM_THREADS', '1')
import numpy as np
from numpy.typing import NDArray
from PIL import Image, ImageDraw
import boughs
import trees
from boughs import Canvas, Sprite
from cutout import Bytes, linear, pyramid, sheet, write_dds

Floats = NDArray[np.float32]
Tone = tuple[int, int, int]


class Name(str):
    """A builder of the first circuit with the place of a kind on this map. Two kinds may share a builder."""
    place: int

    def __new__(cls, text: str, place: int = 0) -> 'Name':
        name = super().__new__(cls, text)
        name.place = place
        return name


class Kinds(tuple[Name, ...]):
    def index(self, kind: str) -> int:    # type: ignore[override]
        return kind.place if isinstance(kind, Name) else super().index(kind)


class Table:
    """Values by place where trees.py looks them up by name."""
    def __init__(self, *rows: object) -> None:
        self.rows = rows

    def __getitem__(self, kind: Name) -> object:
        return self.rows[kind.place]


# The order of Game/Vegetation.h: cedar, cypress, larch, beech, red pine, birch, red maple, orange maple.
KINDS = Kinds(Name(text, k) for k, text in enumerate(('spruce', 'fir', 'larch', 'beech', 'pine', 'birch', 'maple', 'maple')))
trees.KINDS = KINDS
trees.HEIGHTS = Table((7., 11., 15., 19., 23., 27., 31.), (10., 14., 18., 22.), (10., 14., 18., 22.), (12., 15., 18., 21.), (9., 12., 15., 18.),
                      (8., 11., 14., 16., 18.), (4.6, 5.8, 7., 8.2, 9.6, 11.), (5.5, 7., 9., 11., 13., 15.))
trees.STRIP = Table(0, 0, 1, 3, 1, 2, 3, 3)
trees.SOFT = Table(0, 0, 1, 2, 1, 3, 2, 2)


def palm(rng: random.Random, tone: Tone, edge: Tone) -> Sprite:
    """A maple leaf with seven narrow pointed lobes. The colour runs from tone at the veins to edge at the tips."""
    size, big = 192, 768
    mask = Image.new('L', (big, big))
    draw = ImageDraw.Draw(mask)
    foot, reach = (big*.5, big*.60), big*.56
    colour = np.zeros((big, big, 3), 'f4')
    flat = np.zeros((big, big, 3), 'f4')
    flat[..., 2] = 1
    y, x = np.mgrid[0:big, 0:big].astype('f4')
    best = np.full((big, big), 9., 'f4')
    for turn, long in ((0., 1.), (.66, .93), (-.66, .93), (1.32, .74), (-1.32, .74), (2.04, .42), (-2.04, .42)):
        a, l = turn+rng.uniform(-.07, .07), reach*long*rng.uniform(.93, 1.05)
        ax, ay = math.sin(a), -math.cos(a)
        rim: list[tuple[float, float]] = []
        for way in (1, -1):
            row = []
            for k in range(23):
                t = k/22
                # Slim at the foot, widest before the middle, drawn out into a point, with fine teeth.
                wide = l*.155*(math.sin(math.pi*min(1, t**.74))**.9+.20*(1-t))*(1+.10*(k % 2))
                row.append((foot[0]+ax*l*t-ay*wide*way, foot[1]+ay*l*t+ax*wide*way))
            rim += row if way == 1 else row[::-1]
        draw.polygon(rim, fill=255)
        along, off = (x-foot[0])*ax+(y-foot[1])*ay, -(x-foot[0])*ay+(y-foot[1])*ax
        share = np.clip(along/l, 0, 1)
        side = np.abs(off)/(l*.17)
        mine = (along > -big*.02) & (side < best)
        best[mine] = side[mine]
        mix = np.clip(.15+.85*share*.8+.35*side-.2, 0, 1)[..., None]
        shade = np.array(tone, 'f4')*(1-mix)+np.array(edge, 'f4')*mix
        # Fine side veins and a pale one in the middle.
        ribs = 1+.07*np.sin(along/big*150+np.abs(off)/big*190)+.26*np.exp(-(off/(big*.0045))**2)
        colour[mine] = (shade*ribs[..., None])[mine]
        fold = np.sign(off)*.34*np.clip(np.abs(off)/(big*.012), 0, 1)
        flat[mine] = np.dstack((-ay*fold, -ax*fold, np.ones_like(fold)))[mine]
    stem = Image.new('L', (big, big))
    ImageDraw.Draw(stem).line((foot[0], foot[1], foot[0]+big*rng.uniform(-.05, .05), big*.995), fill=255, width=int(big*.018))
    stalk = np.asarray(stem) > 128
    colour[stalk] = (120, 34, 26)
    alpha = np.maximum(np.asarray(mask), np.asarray(stem))
    solid = alpha > 128
    colour = boughs.bleed(colour, solid)
    flat = boughs.bleed((flat/np.linalg.norm(flat, axis=2, keepdims=True)*127+128).astype('f4'), solid)
    picture = Image.fromarray(np.dstack((np.clip(colour, 0, 255), alpha)).astype('u1')).resize((size, size), Image.Resampling.BOX)
    return Sprite(picture, Image.fromarray(np.clip(flat, 0, 255).astype('u1')).resize((size, size), Image.Resampling.BOX))


def dyed(s: Sprite, tone: Tone, keep: float) -> Sprite:
    """A green scan in autumn colour. Veins and shading stay, keep is the share of its own colour."""
    v = np.asarray(s.colour).astype('f4')
    solid = v[..., 3] > 128
    light = v[..., :3].mean(2, keepdims=True)
    light = light/light[solid].mean()
    v[..., :3] = v[..., :3]*keep+np.array(tone, 'f4')*light**.8*(1-keep)
    return Sprite(Image.fromarray(np.clip(v, 0, 255).astype('u1')), s.normal, s.foot)


def near(rng: random.Random, tone: Tone, play: float) -> Tone:
    light = rng.uniform(1-play, 1+play*.6)
    return tuple(int(max(0, min(255, v*light*rng.uniform(1-play*.35, 1+play*.35)))) for v in tone)    # type: ignore[return-value]


def leaves(place: int, rng: random.Random, scan: list[Sprite]) -> list[Sprite]:
    if place == 6:
        pairs = [((158, 16, 14), (196, 30, 16)), ((140, 12, 16), (176, 20, 18)), ((182, 30, 14), (214, 66, 18)), ((166, 18, 12), (206, 44, 14))]
        return [palm(rng, near(rng, a, .14), near(rng, b, .14)) for a, b in pairs*3]
    if place == 7:
        pairs = [((206, 92, 16), (222, 66, 14)), ((222, 128, 24), (226, 88, 16)), ((196, 120, 26), (224, 104, 18)), ((150, 126, 34), (214, 120, 24))]
        return [palm(rng, near(rng, a, .12), near(rng, b, .12)) for a, b in pairs*3]
    tones: list[Tone] = [(214, 158, 30), (226, 176, 44), (190, 134, 26)] if place == 5 else [(160, 98, 36), (138, 78, 30), (184, 126, 44), (122, 84, 40)]
    return [dyed(s, near(rng, t, .10), .10) for s in scan for t in tones]


def tinted(canvas: Canvas, gain: tuple[float, float, float]) -> Canvas:
    v = np.asarray(canvas.colour).astype('f4')
    v[..., :3] *= np.array(gain, 'f4')
    canvas.colour = Image.fromarray(np.clip(v, 0, 255).astype('u1'))
    return canvas


def golden(canvas: Canvas) -> Canvas:
    """Larch needles before they fall. The twigs are redder than green and stay."""
    v = np.asarray(canvas.colour).astype('f4')
    green = np.clip((v[..., 1]-v[..., 0]*1.02)/12, 0, 1)[..., None]
    light = v[..., :3].mean(2, keepdims=True)/88
    v[..., :3] = v[..., :3]*(1-green)+np.array((206, 142, 42), 'f4')*light*green
    canvas.colour = Image.fromarray(np.clip(v, 0, 255).astype('u1'))
    return canvas


def tile(job: tuple[int, int, Path]) -> list[tuple[Bytes, Bytes]]:
    place, variant, source = job
    rng = random.Random(4100+place*7+variant)
    if place == 2:
        canvas = golden(boughs.larch(rng))
    elif place in (0, 1, 4):
        # Cedars turn a little bronze when the nights get cold.
        gain = {0: (.98, .90, .74), 1: (1.02, 1.02, .78), 4: (1., 1., .92)}[place]
        canvas = tinted(boughs.conifer(KINDS[place], source, rng), gain)
    else:
        # The twigs of the birch tile carry many small leaves, which suits maples here as well.
        scan = boughs.cut('Birch' if place == 5 else 'Beech') if place in (3, 5) else []
        ready = leaves(place, rng, scan)
        cut, graded = boughs.cut, boughs.graded
        boughs.cut, boughs.graded = (lambda name: ready), (lambda s, gain, flat=0.: s)
        canvas = boughs.leafy('beech' if place == 3 else 'birch', rng)
        boughs.cut, boughs.graded = cut, graded
    colour = np.asarray(canvas.colour).astype('f4')/255
    alpha = colour[..., 3].copy()
    alpha[:2] = 0
    alpha[:, :2] = alpha[:, -2:] = 0
    normal = np.asarray(canvas.normal).astype('f4')/127.5-1
    full = pyramid(linear(colour[..., :3]), normal, alpha, boughs.LEVELS+1, .07 if place in (0, 1, 2, 4) else .04)
    return full[1:]


def bake(job: tuple[int, int, Path]) -> tuple[trees.Tree, list[list[tuple[Bytes, Bytes]]]]:
    return BAKE((KINDS[job[0].place], job[1], job[2]))    # type: ignore[attr-defined]


BAKE = trees.bake
trees.bake = bake    # type: ignore[assignment]


def main(source: Path, target: Path) -> None:
    jobs = [(k, v, source) for k in range(len(KINDS)) for v in range(2)]
    with ProcessPoolExecutor(5) as pool:
        tiles = list(pool.map(tile, jobs))
    colour, normal = sheet(tiles, boughs.COLUMNS)
    write_dds(target/'Boughs.dds', colour)
    write_dds(target/'BoughNormals.dds', normal, True)
    with np.load(source/'Boughs.npz') as shared:
        np.savez(target/'Boughs.npz', leaf=colour[2], bark=shared['bark'])
    print('Boughs', len(jobs), 'cover', [round(float(t[0][0][..., 3].mean()/255), 2) for t in tiles])
    trees.main(target)


if __name__ == '__main__':
    main(Path(sys.argv[1]), Path(sys.argv[2]))
