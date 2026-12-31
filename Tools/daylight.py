"""Bake what the terrain does to daylight: sky visibility, sun visibility per mood, plus relief masks."""
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import sys
import numpy as np
from numpy.typing import NDArray
from scipy.ndimage import gaussian_filter, map_coordinates
from PIL import Image
from rockface import COARSE, resize
import lamps

Field = NDArray[np.float32]
SPAN = 5000.0


def moods(path: Path) -> dict[str, dict[str, list[str]]]:
    """Same small text format as Game/Mood.h."""
    table: dict[str, dict[str, list[str]]] = {}
    for line in path.read_text(encoding='utf8').splitlines():
        words = line.split()
        if not words or words[0].startswith('#'):
            continue
        if words[0] == 'mood':
            table[words[1]] = current = {}
        else:
            current[words[0]] = words[1:]
    if not table:
        raise ValueError('No moods')
    return table


def horizon(h: Field, bearing: float, steps: int, reach: float) -> Field:
    """Steepest rise seen from every cell toward a compass bearing in radians."""
    n = len(h)
    step = SPAN/(n-1)
    row, col = np.mgrid[0:n, 0:n].astype('f4')
    east, north = np.sin(bearing)/step, np.cos(bearing)/step
    rise = np.full_like(h, -1)
    for t in np.geomspace(step*1.5, reach, steps):
        far = map_coordinates(h, [row-north*t, col+east*t], order=1, mode='constant', cval=0)
        np.maximum(rise, (far-h)/t, out=rise)
    return rise


def bake(folder: Path, table: Path) -> None:
    n = 1024
    h = np.fromfile(folder/'AlpineLake.bin', '<f4', n*n, offset=12).reshape(n, n)
    h = np.maximum(h, 0)
    small = h[::2, ::2]
    # Shadows see the fine ribs that Tools/rockface.py adds to distant walls.
    fine = resize(h, COARSE, 3)+np.fromfile(folder/'Detail.bin', '<f2').reshape(COARSE, COARSE).astype('f4')
    # Cosine-weighted share of the sky left open by the surrounding walls.
    with ThreadPoolExecutor(6) as pool:
        rises = list(pool.map(lambda a: horizon(small, a, 15, 1500), np.linspace(0, 2*np.pi, 12, endpoint=False)))
    sky = np.mean([1-np.square(np.sin(np.arctan(np.maximum(r, 0)))) for r in rises], axis=0)
    grid = np.clip(np.mgrid[0:n, 0:n]/2, 0, n//2-1)
    sky = map_coordinates(sky, grid, order=1)
    # Cavities a few cells wide are lost at half resolution. Add them back.
    hollow = np.clip((gaussian_filter(h, 2.2)-h)/9, 0, 1)
    sky = np.clip(sky*(1-.45*hollow), 0, 1)
    flow, talus = np.fromfile(folder/'Relief.bin', 'u1').reshape(2, n, n)
    trees = np.concatenate([np.fromfile(folder/(k+'.bin'), '<f4').reshape(-1, 3) for k in ('Forest', 'Fir')])
    cell = np.rint(np.stack([2500-trees[:, 2], trees[:, 0]+2500])*(n-1)/SPAN).astype(int).clip(0, n-1)
    canopy = np.bincount(cell[0]*n+cell[1], minlength=n*n).reshape(n, n).astype('f4')
    # Crowns cover roughly 24 square metres each and shade the ground around them.
    canopy = np.clip(gaussian_filter(canopy, 1.15)*24/(SPAN/(n-1))**2*1.35, 0, 1)
    mask = np.stack([flow/255, talus/255, canopy, sky], axis=-1)
    Image.fromarray(np.rint(mask*255).astype('u1')).save(folder/'Relief.png', compress_level=3)

    glow = lamps.spill(folder, fine, SPAN)

    def light(item: tuple[str, dict[str, list[str]]]) -> str:
        name, mood = item
        bearing, height = np.radians([float(v) for v in mood['sun']])
        depth = float(mood['shade'][0])
        edge = np.tan(height)
        rise = horizon(fine, bearing, 72, min(4200, 1020/edge))
        lit = np.clip((edge-rise)/(.045+.10*edge)+.5, 0, 1)
        lit = gaussian_filter(lit*lit*(3-2*lit), .6)
        shade = np.rint((1-depth*(1-lit))*255).astype('u1')
        # After dark green and blue carry the lamps of the circuit and of the houses for the distance.
        if float(mood.get('night', ['0'])[0]) > 0:
            shade = np.stack([shade, *np.rint(np.sqrt(np.clip(glow/lamps.FULL, 0, 1))*255).astype('u1')], axis=-1)
        Image.fromarray(shade).save(folder/f'Sun-{name}.png', compress_level=3)
        # 16^3 display LUT. Tint shadows and highlights apart, then add a mild S curve.
        warm = np.array([float(v) for v in mood['grade'][:3]])
        g, b, r = np.mgrid[0:16, 0:16, 0:16]/15
        rgb = np.stack([r, g, b], axis=-1)
        lum = (rgb@[.2126, .7152, .0722])[..., None]
        rgb += rgb*(1-rgb)*(float(mood['grade'][3])*(lum-.5)+warm*(2*lum-1))
        Image.fromarray(np.rint(rgb.clip(0, 1)*255).astype('u1').reshape(16, 256, 3)).save(folder/f'Grade-{name}.png')
        return name+' land in sun %.0f%%' % (100*lit[fine > 1].mean())
    with ThreadPoolExecutor(5) as pool:
        print('\n'.join(pool.map(light, moods(table).items())))


if __name__ == '__main__':
    bake(Path(sys.argv[1]), Path(sys.argv[2]))
