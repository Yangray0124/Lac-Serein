"""Bake fine rock relief for distant walls. Terrain meshes simplify with distance, this map does not."""
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import sys
import numpy as np
from numpy.typing import NDArray
from scipy.ndimage import gaussian_filter, map_coordinates
from scipy.spatial import cKDTree
from PIL import Image
from massif import ease

Field = NDArray[np.float32]
SPAN = 5000.0
COARSE, FINE = 2048, 4096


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


def facets(size: float, metres: float, rng: np.random.Generator, n: int = 1024) -> tuple[Field, Field]:
    """Periodic tile of tilted blocks. Returns height in block sizes and a tone per block."""
    span = n*metres
    sites = rng.uniform(0, span, (int((span/size)**2), 2))
    grid = np.stack(np.mgrid[0:n, 0:n], axis=-1).reshape(-1, 2)*metres
    # Bend the cell borders. Straight ones look like dried mud.
    for sway in (.55, .16):
        bend = np.stack([gaussian_filter(rng.standard_normal((n, n)), sway*size/metres, mode='wrap').ravel() for _ in range(2)], axis=1)
        grid += bend/bend.std()*size*sway*.42
    grid %= span
    far, who = cKDTree(sites, boxsize=span).query(grid, k=2, workers=6)
    gap = grid-sites[who[:, 0]]
    gap -= span*np.rint(gap/span)
    tilt = rng.normal(0, .42, (len(sites), 2))
    lift = rng.uniform(-.24, .24, len(sites))
    crack = 1-ease((far[:, 1]-far[:, 0])/(size*.17))
    height = lift[who[:, 0]]+(gap*tilt[who[:, 0]]).sum(1)/size-.16*crack
    tone = rng.uniform(-1, 1, len(sites))[who[:, 0]]*.7-.9*crack
    return height.reshape(n, n).astype('f4'), tone.reshape(n, n).astype('f4')


def bake(folder: Path) -> None:
    rng = np.random.default_rng(9127)
    h = np.maximum(np.fromfile(folder/'AlpineLake.bin', '<f4', 1024**2, offset=12).reshape(1024, 1024), 0)
    step = SPAN/(COARSE-1)
    big = resize(h, COARSE, 3)
    gy, gx = np.gradient(gaussian_filter(big, 3), step)
    slope = np.hypot(gx, gy)
    rock = ease((slope-.52)/.42).astype('f4')
    dx, dy = (gx/(slope+1e-5)).astype('f4'), (gy/(slope+1e-5)).astype('f4')
    noise = rng.standard_normal((5, COARSE, COARSE)).astype('f4')
    wide = runnels(gaussian_filter(noise[0], 2.7), dx, dy, 22)
    thin = runnels(gaussian_filter(noise[1], .9), dx, dy, 9)
    stain = runnels(gaussian_filter(noise[2], 1.3), dx, dy, 40)
    patch = gaussian_filter(rng.standard_normal((256, 256)), 3)
    patch = resize((patch/patch.std()).astype('f4'), COARSE)
    # Sharp ribs between the wide runnels, sharp notches along the thin ones.
    cut = -1.1*np.abs(wide)+.8*np.abs(thin)
    # Knobs and clefts without direction keep the walls from looking combed.
    for grain, sigma, metres in ((noise[3], 7., 1.0), (noise[4], 3., .7)):
        lump = gaussian_filter(grain, sigma)
        cut -= metres*np.abs(lump/lump.std())
    cut *= rock*(1+.35*patch)
    cut -= gaussian_filter(cut, 24)
    detail = resize(cut.astype('f4'), FINE)
    mask = resize(rock, FINE)
    metres = SPAN/(FINE-1)
    tone = resize((.38*np.clip(stain, -2, 2)*rock+.30*patch).astype('f4'), FINE)
    for size, depth, weight in ((64., 21., .20), (25., 11., .26), (9.5, 4.6, .28)):
        height, shade = facets(size, metres, rng)
        detail += mask*np.tile(height, (4, 4))*depth
        tone += mask*np.tile(shade, (4, 4))*weight
    full = resize(h, FINE, 3)+detail
    # Slopes in world axes. Row 0 is the northern edge, so z falls as rows grow.
    ny, nx = np.gradient(full, metres)
    size = np.sqrt(nx*nx+ny*ny+1)
    with ThreadPoolExecutor(3) as pool:
        hollow = list(pool.map(lambda s: full-gaussian_filter(full, s, truncate=3), (1.6, 5., 14.)))
    cavity = .60+mask*(hollow[0]/2.6+hollow[1]/7+hollow[2]/19)
    out = np.stack([-nx/size*.5+.5, ny/size*.5+.5, cavity, .5+.20*tone], axis=-1)
    Image.fromarray(np.rint(out.clip(0, 1)*255).astype('u1')).save(folder/'Rock.png', compress_level=1)
    detail[::2, ::2].astype('<f2').tofile(folder/'Detail.bin')
    print('Rock relief %.1f m rms on walls' % detail[mask > .8].std())


if __name__ == '__main__':
    bake(Path(sys.argv[1]))
