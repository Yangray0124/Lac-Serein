"""Decides where the guard rail stands and writes Rails.bin: how high it is, 0 to 255, for both sides of every road point.

The rail stays along the lake, above steep ground, on bridges and in the shelters. Beside a gentle meadow it is left out, so
a car can leave the road there. The last metres of every rail lead down into the ground.
"""
import sys
from pathlib import Path

import numpy as np
from numpy.typing import NDArray
from scipy.ndimage import map_coordinates

Floats = NDArray[np.float64]
Flags = NDArray[np.bool_]
REACH, STEEP, SHORE, DROP = 23., .52, .7, 5.5     # Metres looked at beside the road, slope, height above the lake, height below the road.
OPEN, SHUT, RAMP = 70., 45., 9.                   # Shortest opening, shortest rail and the length of its end.
GRID = 100                                        # Road points before and behind the first one that always have a rail.
SHELTERS: tuple[tuple[float, float], ...] = ((3630, 4110),)


def runs(flags: Flags) -> list[tuple[int, int, bool]]:
    """Stretches of equal flags on the closed lap: first point, number of points, flag."""
    n = len(flags)
    edges = np.flatnonzero(flags != np.roll(flags, 1))
    if not len(edges):
        return [(0, n, bool(flags[0]))]
    return [(int(a), int((b-a) % n) or n, bool(flags[a])) for a, b in zip(edges, np.roll(edges, -1))]


def settle(free: Flags, step: float) -> Flags:
    """Short rails go first, then short openings close."""
    out = free.copy()
    for kind, least in ((False, SHUT*.5), (True, OPEN), (False, SHUT)):
        for start, count, flag in runs(out):
            if flag == kind and count*step < least:
                out[(start+np.arange(count)) % len(out)] = not kind
    return out


def main(folder: Path) -> None:
    line = np.fromfile(folder/'Circuit.bin', '<f4').reshape(-1, 3).astype(float)
    count = len(line)
    with (folder/'Meadow.bin').open('rb') as source:
        if source.read(4) != b'MDW3':
            raise ValueError('Meadow.bin has another format')
        cells = int(np.fromfile(source, '<u4', 1)[0])
        step, low = (float(v) for v in np.fromfile(source, '<f4', 2))
        land = np.fromfile(source, '<u2', cells*cells).reshape(cells, cells)/64+low
    ahead = np.roll(line, -1, 0)-np.roll(line, 1, 0)
    size = np.hypot(ahead[:, 0], ahead[:, 2])
    right = np.stack([ahead[:, 2]/size, -ahead[:, 0]/size], 1)
    parts = np.hypot(*(np.roll(line, -1, 0)-line)[:, [0, 2]].T)
    run = np.concatenate([[0.], np.cumsum(parts)[:-1]])
    lap = float(parts.sum())
    out = np.zeros((count, 2), np.uint8)
    away = np.arange(7.5, REACH+.1, 1.25)
    for k, side in enumerate((-1, 1)):
        x = line[:, 0, None]+side*right[:, 0, None]*away
        z = line[:, 2, None]+side*right[:, 1, None]*away
        high = map_coordinates(land, [z/step+cells/2-.5, x/step+cells/2-.5], order=1)
        rise = np.diff(high, axis=1)/1.25
        free: Flags = (np.abs(rise).max(1) < STEEP) & (high.min(1) > SHORE) & (high.min(1)-line[:, 1] > -DROP) & (np.abs(high[:, 0]-line[:, 1]) < 1.2)
        free[:GRID] = free[-GRID:] = False
        for a, b in SHELTERS:
            free[(run > a) & (run < b)] = False
        fixed = ~free
        free = settle(free, lap/count)
        # Closing small rails must not open a place that needs one for longer than a car.
        for start, n, flag in runs(fixed):
            if flag and n*lap/count > SHUT*.5:
                free[(start+np.arange(n)) % count] = False
        near = np.full(count, 1e9)
        spots = run[free]
        for shift in (-lap, 0, lap):
            if len(spots):
                at = np.searchsorted(spots+shift, run)
                for j in (np.clip(at-1, 0, len(spots)-1), np.clip(at, 0, len(spots)-1)):
                    near = np.minimum(near, np.abs(spots[j]+shift-run))
        out[:, k] = np.where(free, 0, np.clip(near/RAMP, .02, 1)*255).round()
        gaps = [(run[a], n*lap/count) for a, n, flag in runs(free) if flag]
        print('left' if side < 0 else 'right', f'open {free.mean()*100:.0f} % in {len(gaps)} places:', ', '.join(f'{a:.0f}+{n:.0f}' for a, n in gaps))
    (folder/'Rails.bin').write_bytes(out.tobytes())


if __name__ == '__main__':
    main(Path(sys.argv[1]))
