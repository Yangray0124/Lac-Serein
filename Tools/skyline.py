"""What a car sees around it on every stretch of the circuit, for the reflections in its paint.

Usage: skyline.py folder. Skyline.png holds 96 panoramas below each other, one every 64 points of the centre line.
Left to right: north, east, south, west. Bottom to top, starting with row 0: 12 degrees below to 42 above the horizon.
Colour is what the land reflects, opacity how clearly it stands against the sky."""
from pathlib import Path
import sys
import numpy as np
from numpy.typing import NDArray
from PIL import Image
from scipy.ndimage import map_coordinates

Field = NDArray[np.float32]
PLACES, WIDE, HIGH = 96, 256, 32
LOW, SPAN = np.radians(12), np.radians(54)
SIDE, OUTER = 5000.0, 12000.0


def sample(grid: Field, x: Field, z: Field, side: float) -> Field:
    """Bilinear value of a grid whose first row is the northern edge."""
    n = len(grid)-1
    return map_coordinates(grid, [(.5-z/side)*n, (x/side+.5)*n], order=1, mode='nearest')


def bake(folder: Path) -> None:
    n = 1024
    raw = np.fromfile(folder/'AlpineLake.bin', 'u1', offset=12)
    height = raw[:n*n*4].view('<f4').reshape(n, n)
    tone = (raw[n*n*4:].reshape(n, n, 4)[..., :3]/255).astype('f4')
    canopy = np.asarray(Image.open(folder/'Relief.png'), 'f4')[..., 2]/255
    size = 513
    ridge = np.fromfile(folder/'Ridges.bin', 'u1', offset=12)
    far, far_tone = ridge[:size*size*4].view('<f4').reshape(size, size), (ridge[size*size*4:].reshape(size, size, 4)[..., :3]/255).astype('f4')
    slope = np.hypot(*np.gradient(height, SIDE/(n-1)))
    # Steep ground is bare rock and closed crowns are almost black.
    rock = np.clip((slope-.75)/.5, 0, 1)[..., None]
    tone = tone*(1-rock)+np.array([.205, .205, .20], 'f4')*rock
    wood = np.clip(canopy*1.8-.25, 0, 1)[..., None]
    tone = tone*(1-wood)+np.array([.019, .031, .014], 'f4')*wood
    tone[height <= 0] = [.030, .085, .090]
    top = np.maximum(height, 0)+17*np.clip(canopy*1.6-.3, 0, 1)
    line = np.fromfile(folder/'Circuit.bin', '<f4').reshape(-1, 3)
    if len(line) % PLACES:
        raise ValueError('The centre line does not divide into the panoramas')
    away = np.geomspace(4, 8000, 170, dtype='f4')
    turn = (np.arange(WIDE, dtype='f4')+.5)/WIDE*2*np.pi
    bins = LOW*-1+(np.arange(HIGH, dtype='f4')+.5)/HIGH*SPAN
    out = np.zeros((PLACES*HIGH, WIDE, 4), 'f4')
    for k in range(PLACES):
        x0, y0, z0 = line[k*len(line)//PLACES]
        x, z = x0+np.sin(turn)[:, None]*away, z0+np.cos(turn)[:, None]*away
        inner = (abs(x) < SIDE/2) & (abs(z) < SIDE/2)
        h = np.where(inner, sample(top, x, z, SIDE), sample(far, x, z, OUTER))
        # The road and its verge are flat, and no tree stands on them.
        h[:, away < 11] = y0
        rise = np.maximum.accumulate(np.arctan2(h-y0-.55, away), axis=1)
        for b, angle in enumerate(bins):
            seen = rise >= angle
            hit = seen.any(1)
            j = seen.argmax(1)
            i = np.arange(WIDE)
            px, pz, near = x[i, j], z[i, j], inner[i, j]
            color = np.stack([np.where(near, sample(tone[..., c], px, pz, SIDE), sample(far_tone[..., c], px, pz, OUTER)) for c in range(3)], 1)
            gap = np.hypot(px[:, None]-line[::4, 0], pz[:, None]-line[::4, 2]).min(1)
            color[gap < 7.5] = [.052, .050, .047]
            out[k*HIGH+b, :, :3] = color
            out[k*HIGH+b, :, 3] = hit*np.exp(-away[j]/6500)
    # Colours of the sky side fade into the land below, so filtering never picks up black.
    for b in range(1, HIGH):
        empty = out[b::HIGH, :, 3] == 0
        out[b::HIGH][empty, :3] = out[b-1::HIGH][empty, :3]
    rgb = np.clip(out[..., :3], 0, 1)
    rgb = np.where(rgb <= .0031308, rgb*12.92, 1.055*np.maximum(rgb, 1e-9)**(1/2.4)-.055)
    Image.fromarray(np.rint(np.dstack((rgb, out[..., 3]))*255).astype('u1')).save(folder/'Skyline.png')
    print('Skyline: land covers %.0f %% of the panoramas, up to %.0f degrees' % (100*(out[..., 3] > 0).mean(), np.degrees(bins[(out[..., 3].reshape(PLACES, HIGH, WIDE) > 0).any((0, 2))].max())))


if __name__ == '__main__':
    bake(Path(sys.argv[1]))
