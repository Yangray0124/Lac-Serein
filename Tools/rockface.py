"""Bake rock relief for distant walls. Terrain meshes simplify with distance, these maps do not.

Rock.png is a plan view. It smears on steep walls, so it only holds the large smooth shapes.
Blocks.png is a repeating tile of broken faces that the shader projects from the sides."""
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import sys
import numpy as np
from numpy.typing import NDArray
from scipy.ndimage import gaussian_filter, map_coordinates
from scipy.spatial import cKDTree
from PIL import Image
from massif import ease, solid

Field = NDArray[np.float32]
SPAN = 5000.0
COARSE, TILE = 2048, 1024


def resize(a: Field, n: int, order: int = 1) -> Field:
    """Resample a corner-aligned square grid, split over threads."""
    at = np.linspace(0, len(a)-1, n, dtype='f4')

    def rows(part: NDArray[np.int64]) -> Field:
        grid = np.stack(np.meshgrid(at[part], at, indexing='ij'))
        return map_coordinates(a, grid, order=order, mode='nearest', output='f4')
    with ThreadPoolExecutor(6) as pool:
        return np.concatenate(list(pool.map(rows, np.array_split(np.arange(n), 24))))


def runnels(noise: Field, dx: Field, dy: Field, half: int) -> Field:
    """Smear noise along the fall line, so streaks and gullies follow the way water drains."""
    n = len(noise)
    row, col = np.mgrid[0:n, 0:n].astype('f4')

    def walk(sign: float) -> Field:
        total = np.zeros_like(noise)
        y, x = row.copy(), col.copy()
        for _ in range(half):
            iy, ix = np.rint(y).astype(np.int32).clip(0, n-1), np.rint(x).astype(np.int32).clip(0, n-1)
            total += noise[iy, ix]
            x += sign*1.3*dx[iy, ix]
            y += sign*1.3*dy[iy, ix]
        return total
    with ThreadPoolExecutor(2) as pool:
        out = sum(pool.map(walk, (1., -1.)))
    return (out/out.std()).astype('f4')


def facets(size: float, rng: np.random.Generator) -> tuple[Field, Field]:
    """Repeating tile of broken faces. Size is a share of the tile. Returns height in tiles and a tone per face.

    Each face is a tilted plane and the highest one wins, so faces meet in sharp edges without steps between them."""
    grid = np.stack(np.mgrid[0:TILE, 0:TILE], axis=-1).reshape(-1, 2)/TILE
    sway = np.stack([gaussian_filter(rng.standard_normal((TILE, TILE)), .3*size*TILE, mode='wrap', truncate=3).ravel() for _ in range(2)], axis=1)
    grid += sway/sway.std()*size*.07
    out, shade = np.zeros(len(grid)), np.zeros(len(grid))
    for sign in (1, -1):
        sites = rng.uniform(0, 1, (int(1/size**2), 2))
        # The curvature keeps far faces from winning, so ten neighbours are enough.
        _, who = cKDTree(sites, boxsize=1).query(grid % 1, k=10, workers=6)
        gap = (grid[:, None]-sites[who]+.5) % 1-.5
        tilt = rng.normal(0, .5, (len(sites), 2)).clip(-.8, .8)
        rise = rng.uniform(-.2, .2, len(sites))[who]*size+(gap*tilt[who]).sum(2)-.8*(gap*gap).sum(2)/size
        top = rise.argmax(1)[:, None]
        out += sign*np.take_along_axis(rise, top, 1)[:, 0]*.75
        shade += rng.uniform(-1, 1, len(sites))[np.take_along_axis(who, top, 1)[:, 0]]*.7
    return out.reshape(TILE, TILE).astype('f4'), shade.reshape(TILE, TILE).astype('f4')


def tile(folder: Path) -> None:
    """Three face sizes in one square, at 1/6, 1/15 and 1/38 of its width."""
    with ThreadPoolExecutor(3) as pool:
        parts = list(pool.map(lambda k: facets((.165, .066, .026)[k], np.random.default_rng(300+k)), range(3)))
    height = .5*sum(p[0]*w for p, w in zip(parts, (1., .85, .70)))
    rng = np.random.default_rng(41)
    # Ragged clefts and fine grain.
    for sigma, slope in ((22., .20), (9., .14), (3., .10), (1.1, .09)):
        grain = gaussian_filter(rng.standard_normal((TILE, TILE)), sigma, mode='wrap')
        height -= .5*np.abs(grain/grain.std())*slope*sigma/TILE
    # Rows follow the vertical axis of the wall, columns the horizontal one.
    gu, gv = [(np.roll(height, -1, k)-np.roll(height, 1, k))*TILE/2 for k in (1, 0)]
    hollow = sum((height-gaussian_filter(height, s, mode='wrap', truncate=3))*TILE/s*w for s, w in ((1.5, 1.3), (5., 1.2)))
    tone = .5+.5*sum(p[1]*w for p, w in zip(parts, (.22, .20, .16)))
    out = np.stack([gu/4+.5, gv/4+.5, .60+.62*hollow, tone], axis=-1)
    Image.fromarray(np.rint(out.clip(0, 1)*255).astype('u1')).save(folder/'Blocks.png', compress_level=1)
    print('Block tile slope %.2f rms, cavity %.2f +- %.2f' % (np.sqrt((gu*gu+gv*gv).mean()), out[..., 2].mean(), out[..., 2].std()))


def bake(folder: Path) -> None:
    rng = np.random.default_rng(9127)
    h = np.maximum(np.fromfile(folder/'AlpineLake.bin', '<f4', 1024**2, offset=12).reshape(1024, 1024), 0)
    step = SPAN/(COARSE-1)
    big = resize(h, COARSE, 3)
    gy, gx = np.gradient(gaussian_filter(big, 3), step)
    slope = np.hypot(gx, gy)
    steep = np.sqrt(1+slope*slope).astype('f4')
    rock = ease((slope-.52)/.42).astype('f4')
    # Steps shorten on steep ground, so a streak has the same length along any wall.
    dx, dy = (gx/(slope+1e-5)/steep).astype('f4'), (gy/(slope+1e-5)/steep).astype('f4')
    noise = rng.standard_normal((3, COARSE, COARSE)).astype('f4')
    wide = runnels(gaussian_filter(noise[0], 2.7), dx, dy, 11)
    thin = runnels(gaussian_filter(noise[1], .9), dx, dy, 6)
    stain = runnels(gaussian_filter(noise[2], 1.3), dx, dy, 15)
    patch = gaussian_filter(rng.standard_normal((256, 256)), 3)
    patch = resize((patch/patch.std()).astype('f4'), COARSE)
    # Water cuts shallow grooves. Joints and knobs, which have no direction, dominate.
    cut = (-.50*np.abs(wide)+.35*np.abs(thin))*rock*(1+.35*patch)
    z, x = np.mgrid[SPAN/2:-SPAN/2:COARSE*1j, -SPAN/2:SPAN/2:COARSE*1j].astype('f4')
    on = rock > .02
    for scale, metres in ((44., 3.4), (19., 1.9)):
        cut[on] -= metres*(np.abs(solid(x[on], big[on], z[on], scale, rng))*rock[on]*steep[on].clip(1, 3))
    cut -= gaussian_filter(cut, 24)
    detail = cut.astype('f4')
    full = big+detail
    # Slopes in world axes. Row 0 is the northern edge, so z falls as rows grow.
    ny, nx = np.gradient(full, step)
    size = np.sqrt(nx*nx+ny*ny+1)
    with ThreadPoolExecutor(3) as pool:
        hollow = list(pool.map(lambda s: full-gaussian_filter(full, s, truncate=3), (1.2, 3., 8.)))
    cavity = .60+rock*(hollow[0]/3+hollow[1]/7+hollow[2]/19)*1.5/steep
    tone = .20*np.clip(stain, -2, 2)*rock+.30*patch
    out = np.stack([-nx/size*.5+.5, ny/size*.5+.5, cavity, .5+.20*tone], axis=-1)
    Image.fromarray(np.rint(out.clip(0, 1)*255).astype('u1')).save(folder/'Rock.png', compress_level=1)
    detail.astype('<f2').tofile(folder/'Detail.bin')
    print('Rock relief %.1f m rms on walls' % detail[rock > .8].std())


if __name__ == '__main__':
    with ThreadPoolExecutor(2) as both:
        for job in [both.submit(work, Path(sys.argv[1])) for work in (tile, bake)]:
            job.result()
