"""Pictures for what a car leaves behind: rubber on the road, flames from the exhaust and tyre smoke.

Skid.dds: opacity of a tyre mark, across the tyre from left to right and two metres along it.
Flame.png: eight flames on black, four in a row, added to the picture. Smoke.png: one ragged puff.
"""
import sys
from pathlib import Path

import numpy as np
from numpy.typing import NDArray
from PIL import Image
from scipy.ndimage import gaussian_filter, map_coordinates, zoom

from cutout import halve, write_dds

Floats = NDArray[np.float32]


def field(rng: np.random.Generator, size: int, cells: int, octaves: int = 5) -> Floats:
    """Smooth noise that repeats at the borders, from about 0 to 1."""
    total = np.zeros((size, size), np.float32)
    for k in range(octaves):
        n = min(cells << k, size)
        grid = rng.random((n, n), dtype=np.float32)
        total += zoom(np.pad(grid, 2, mode='wrap'), size/n, order=3)[2*size//n:, 2*size//n:][:size, :size]*.5**k
    return (total-total.min())/np.ptp(total)


def skid(rng: np.random.Generator, folder: Path) -> None:
    wide, long = 128, 512
    x = (np.arange(wide, dtype=np.float32)+.5)/wide*2-1
    # The tread smears in lines that go on for the whole mark. Its shoulders carry most of the load.
    lines = gaussian_filter(rng.random(wide).astype(np.float32), .8)
    lines = (lines-lines.min())/np.ptp(lines)
    profile = (.50+.50*lines)*(.74+.30*np.abs(x)**3)*np.clip((1-np.abs(x))/.10, 0, 1)
    # Stones of the asphalt stand out of the film of rubber.
    grain = gaussian_filter(rng.random((long, wide)).astype(np.float32), (1.1, .8), mode='wrap')
    grain = (grain-grain.mean())/grain.std()
    smear = gaussian_filter(rng.random((long, wide)).astype(np.float32), (26, .9), mode='wrap')
    smear = (smear-smear.mean())/smear.std()
    alpha = np.clip(profile*(1+.13*smear)-.075*np.maximum(grain, 0)*1.6+.02*grain, 0, 1)[..., None].astype(np.float32)
    mips: list[NDArray[np.uint8]] = []
    while min(alpha.shape[:2]) >= 4:
        picture = np.full((*alpha.shape[:2], 4), 255, np.uint8)
        picture[..., 3] = (alpha[..., 0]*255).round().astype(np.uint8)
        mips.append(picture)
        alpha = halve(alpha)
    write_dds(folder/'Skid.dds', mips)


def heat(t: Floats) -> Floats:
    """Colour of burning fuel from the thin rim (0) to the core (1), linear."""
    stops = np.array([0, .16, .36, .60, .82, 1])
    tones = np.array([[0, 0, 0], [.16, .018, .001], [.78, .16, .012], [1, .46, .07], [1, .80, .38], [.92, .95, 1]])
    return np.stack([np.interp(t, stops, tones[:, k]) for k in range(3)], -1).astype(np.float32)


def flames(rng: np.random.Generator, folder: Path) -> None:
    size, over = 256, 1
    v, u = np.mgrid[-1:1:size*over*1j, -1:1:size*over*1j].astype(np.float32)
    sheet = np.zeros((2*size, 4*size, 3), np.float32)
    for k in range(8):
        # Tongues grow outwards: noise is read along the radius and pushed about by more noise.
        a, b, c = (field(rng, size, n) for n in (3, 4, 7))
        px, py = u+(a-.5)*.75, v+(b-.5)*.75
        r = np.hypot(px, py)*(1.18+.30*(c-.5))
        angle = np.arctan2(py, px)
        tongue = map_coordinates(c, [((r*.55) % 1)*(size-1), ((angle/(2*np.pi)*2) % 1)*(size-1)], order=1, mode='wrap')
        body = np.clip(1.06-r*(1.22+.95*(1-tongue)), 0, 1)
        body *= np.clip((1-np.hypot(u, v))/.22, 0, 1)
        tone = heat(np.clip(body*1.25, 0, 1))
        # A blue haze where the fuel is still thick.
        blue = np.exp(-(np.hypot(u, v)/.30)**2)*(.35+.65*a)
        tone += blue[..., None]*np.array([.05, .16, .55], np.float32)*.55
        sheet[k//4*size:(k//4+1)*size, k % 4*size:(k % 4+1)*size] = tone*np.clip((1-np.maximum(np.abs(u), np.abs(v)))/.06, 0, 1)[..., None]
    shown = np.where(sheet < .0031308, sheet*12.92, 1.055*np.clip(sheet, 1e-6, 1)**(1/2.4)-.055)
    Image.fromarray((np.clip(shown, 0, 1)*255).round().astype(np.uint8)).save(folder/'Flame.png')


def smoke(rng: np.random.Generator, folder: Path) -> None:
    size = 256
    v, u = np.mgrid[-1:1:size*1j, -1:1:size*1j].astype(np.float32)
    a, b, c = (field(rng, size, n) for n in (3, 4, 5))
    r = np.hypot(u+(a-.5)*.5, v+(b-.5)*.5)
    alpha = np.clip(1.30-r*1.42, 0, 1)**.9*np.clip(.10+.85*c, 0, .72)*np.clip((1-np.hypot(u, v))/.25, 0, 1)
    picture = np.full((size, size, 4), 255, np.uint8)
    picture[..., :3] = (225+30*gaussian_filter(c, 6))[..., None].clip(0, 255).astype(np.uint8)
    picture[..., 3] = (np.clip(alpha, 0, 1)*255).round().astype(np.uint8)
    Image.fromarray(picture).save(folder/'Smoke.png')


def main(folder: Path) -> None:
    rng = np.random.default_rng(46)
    skid(rng, folder)
    flames(rng, folder)
    smoke(rng, folder)
    print('Skid.dds, Flame.png, Smoke.png')


if __name__ == '__main__':
    main(Path(sys.argv[1]))
