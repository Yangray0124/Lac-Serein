"""Pictures for what a car leaves behind: rubber on the road, flames from the exhaust and tyre smoke.

Skid.dds: opacity of a tyre mark, across the tyre from left to right and two metres along it.
Flame.png: eight flames on black, four in a row, added to the picture. Smoke.png: one ragged puff.
Halo.png: glow around a lamp. Led.png: glass of a floodlight. Beam.png: how a headlight spreads its light.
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
    Image.fromarray((np.clip(coded(sheet), 0, 1)*255).round().astype(np.uint8)).save(folder/'Flame.png')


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


def coded(light: Floats) -> Floats:
    """Linear light as it is stored in a picture."""
    return np.where(light < .0031308, light*12.92, 1.055*np.clip(light, 1e-6, 1)**(1/2.4)-.055)


def halo(folder: Path) -> None:
    """Colour and opacity hold the root of the brightness each. Their product has fine steps where the glow fades out."""
    size = 256
    v, u = (np.mgrid[0:size, 0:size].astype(np.float32)+.5)/size*2-1
    r, a = np.hypot(u, v), np.arctan2(v, u)
    light = np.exp(-(r/.085)**2)+.060*np.exp(-(r/.22)**2)+.0085*np.exp(-(r/.48)**2)
    # The lens draws six thin rays.
    light += .055*np.exp(-r/.17)*np.exp(-(np.sin(3*(a+.35))/(.05+.02/np.maximum(r, .02)))**2)
    light *= np.clip((1-r)/.35, 0, 1)**2
    root = np.sqrt(np.clip(light, 0, 1))
    out = np.empty((size, size, 4), np.uint8)
    out[..., :3] = (coded(root)*255).round().astype(np.uint8)[..., None]
    out[..., 3] = (root*255).round().astype(np.uint8)
    Image.fromarray(out).save(folder/'Halo.png')


def led(folder: Path) -> None:
    """Twelve by eight lenses in a grey tray."""
    wide, high = 384, 256
    y, x = np.mgrid[0:high, 0:wide].astype(np.float32)+.5
    cell = 32
    r = np.hypot(x % cell-cell/2, y % cell-cell/2)/(cell/2)
    lens = np.clip((.82-r)/.10, 0, 1)
    tone = .20+lens*(.42+.38*np.exp(-(r/.42)**2))
    edge = np.minimum(np.minimum(x, wide-x), np.minimum(y, high-y))
    tone *= np.clip(edge/9, .25, 1)
    Image.fromarray((np.repeat(tone[..., None], 3, 2)*[250, 252, 255]).clip(0, 255).astype(np.uint8)).save(folder/'Led.png')


def beam(folder: Path) -> None:
    """Seen from the car, 38 degrees from the middle to the border. The road gets even light up to 18 metres and less beyond.

    Above the horizon only little is left, or cars ahead and signs would turn white."""
    size = 1024
    v, u = (np.mgrid[0:size, 0:size].astype(np.float32)+.5)/size*2-1
    side = np.degrees(np.arctan(u*np.tan(np.radians(38))))
    down = np.degrees(np.arctan(v*np.tan(np.radians(38))))
    # Race.h puts the lamp 1.5 m above the road, which it meets 18 m ahead at 4.8 degrees. Nearer places need less by the third power.
    road = np.minimum(1, (4.8/np.maximum(down, .1))**3)
    cut = np.clip((down+.6)/2.4, 0, 1)
    cut = cut*cut*(3-2*cut)
    wide = .50*np.exp(-(side/11)**2)+.50*np.exp(-(np.abs(side)/25)**3)
    # Far away only the road needs light. What passes beside it meets walls close by, straight on, and would turn them white.
    aside = 1.5*np.tan(np.radians(np.abs(side)))/np.tan(np.radians(np.maximum(down, .3)))
    # Two lamps never overlap quite evenly.
    wide *= 1-.10*np.exp(-(side/1.6)**2)
    light = wide*(cut*road/np.sqrt(1+(aside/6.5)**4)+.030*np.exp(-(np.minimum(down, 0)/7)**2)*(1-cut))
    light *= np.clip((1-np.maximum(np.abs(u), np.abs(v)))/.12, 0, 1)*np.clip((1.02-np.hypot(u, v))/.15, 0, 1)
    light /= light.max()
    Image.fromarray(np.repeat((coded(light)*255).round().astype(np.uint8)[..., None], 3, 2)).save(folder/'Beam.png')


def main(folder: Path) -> None:
    rng = np.random.default_rng(46)
    skid(rng, folder)
    flames(rng, folder)
    smoke(rng, folder)
    halo(folder)
    led(folder)
    beam(folder)
    print('Skid.dds, Flame.png, Smoke.png, Halo.png, Led.png, Beam.png')


if __name__ == '__main__':
    main(Path(sys.argv[1]))
