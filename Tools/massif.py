"""Limestone relief: stepped strata, erosion gullies and scree over a smooth massif. Metres."""
import numpy as np
from numpy.typing import NDArray
from scipy.ndimage import gaussian_filter, map_coordinates, maximum_filter

Field = NDArray[np.float64]
SPAN = 5000.0


def ease(v: Field) -> Field:
    u = np.clip(v, 0, 1)
    return u*u*(3-2*u)


def ground(h: Field, step: float) -> Field:
    """Rise over run of the steepest direction."""
    gy, gx = np.gradient(h, step)
    return np.hypot(gx, gy)


def beds(s: Field, rng: np.random.Generator) -> tuple[Field, Field]:
    """Squeeze every bed into a gentle ledge followed by a wall. Also return the wall mask."""
    edges = [-300.0]
    while edges[-1] < 1500:
        edges.append(edges[-1]+float(rng.choice([46, 74, 118, 165, 232], p=[.14, .24, .28, .22, .12])*rng.uniform(.84, 1.18)))
    xs: list[float] = []
    ys: list[float] = []
    wall: list[float] = []
    for low, high in zip(edges[:-1], edges[1:]):
        tread, rise = float(rng.uniform(.54, .74)), float(rng.uniform(.12, .23))
        xs += [low, low+tread*(high-low)]
        ys += [low, low+rise*(high-low)]
        wall += [tread]
    mapped = np.interp(s, xs, ys)
    k = np.clip(np.searchsorted(edges, s, side='right')-1, 0, len(wall)-1)
    low, high = np.take(edges, k), np.take(edges, k+1)
    f = (s-low)/(high-low)-np.take(wall, k)
    return mapped, ease(f/.05+.5)*ease((1-np.take(wall, k)-f)/.04)


def erode(h: Field, weight: Field, step: float, rng: np.random.Generator,
          batches: int = 26, drops: int = 26000, life: int = 46) -> tuple[Field, Field, Field]:
    """Vectorised rain drops. Returns height, visits and settled depth."""
    n = len(h)
    h = h.copy()
    visits = np.zeros(n*n)
    settled = np.zeros(n*n)
    pool = np.flatnonzero((weight > .05).ravel())
    chance = (weight.ravel()[pool])
    chance = chance/chance.sum()
    guard = weight.ravel()
    for _ in range(batches):
        start = rng.choice(pool, drops, p=chance)
        y, x = np.divmod(start, n)
        px = np.clip(x+rng.random(drops), 1, n-2.01)
        py = np.clip(y+rng.random(drops), 1, n-2.01)
        dx = np.zeros(drops)
        dy = np.zeros(drops)
        speed = np.ones(drops)
        water = np.ones(drops)
        load = np.zeros(drops)
        flat = h.ravel()
        change = np.zeros(n*n)
        for age in range(life):
            ix, iy = px.astype(np.int64), py.astype(np.int64)
            fx, fy = px-ix, py-iy
            at = iy*n+ix
            a, b, c, d = flat[at], flat[at+1], flat[at+n], flat[at+n+1]
            gx = (b-a)*(1-fy)+(d-c)*fy
            gy = (c-a)*(1-fx)+(d-b)*fx
            here = a*(1-fx)*(1-fy)+b*fx*(1-fy)+c*(1-fx)*fy+d*fx*fy
            dx, dy = dx*.18-gx*.82, dy*.18-gy*.82
            size = np.maximum(np.hypot(dx, dy), 1e-9)
            dx /= size
            dy /= size
            qx, qy = np.clip(px+dx, 1, n-2.01), np.clip(py+dy, 1, n-2.01)
            jx, jy = qx.astype(np.int64), qy.astype(np.int64)
            ux, uy = qx-jx, qy-jy
            to = jy*n+jx
            there = (flat[to]*(1-ux)*(1-uy)+flat[to+1]*ux*(1-uy)
                     + flat[to+n]*(1-ux)*uy+flat[to+n+1]*ux*uy)
            fall = here-there
            room = np.maximum(fall/step, .012)*speed*water*2.6
            drop = np.where(fall < 0, np.minimum(-fall, load),
                            np.where(load > room, (load-room)*.24, -np.minimum((room-load)*.30, np.maximum(fall, 0)*.5)))
            drop *= guard[at]
            load -= drop
            for cell, share in ((at, (1-fx)*(1-fy)), (at+1, fx*(1-fy)), (at+n, (1-fx)*fy), (at+n+1, fx*fy)):
                part = np.bincount(cell, drop*share, n*n)
                change += part
            visits += np.bincount(at, water, n*n)
            settled += np.bincount(at, np.maximum(drop, 0), n*n)
            speed = np.sqrt(np.maximum(speed*speed+fall*.35, .05))
            speed = np.minimum(speed, 5)
            water *= .972
            px, py = qx, qy
            if age % 6 == 5 or age == life-1:
                # Spread each group of steps so single cells cannot spike.
                h += np.clip(gaussian_filter(change.reshape(n, n), .75), -1.6, 1.6)
                change[:] = 0
                flat = h.ravel()
    return h, visits.reshape(n, n), settled.reshape(n, n)


def scree(h: Field, weight: Field, step: float) -> tuple[Field, Field]:
    """Fill the foot of tall walls with aprons near the angle of repose."""
    slope = ground(h, step)
    cliff = maximum_filter(np.where(slope > 1.35, h, -1e3), 15)
    foot = ease((cliff-h-6)/30)*ease((1.02-slope)/.35)*weight
    fill = np.zeros_like(h)
    for size in (2.2, 4.5, 8.0):
        fill = np.maximum(fill, np.clip(gaussian_filter(h, size)-h, 0, 17))
    fill = gaussian_filter(fill*foot, .8)
    return h+fill, ease(gaussian_filter(foot*ease(fill/2.2+.15), 1.3)*1.25)


PEAKS = [(-1890, 1220, 840), (-1040, 1970, 930), (92, 2100, 1000), (1030, 1810, 1000), (2150, 750, 880),
         (2120, -860, 740), (1390, -2120, 700), (-2110, -570, 770), (-1180, -1920, 630)]
# Neighbours joined by a crest. The west and east gaps stay open for the railway and the lift.
CRESTS = [(0, 1, .30, 640), (1, 2, .36, 660), (2, 3, .27, 620), (3, 4, .38, 640), (5, 6, .33, 600), (7, 8, .36, 600)]


def segment(x: Field, z: Field, a: tuple[float, ...], b: tuple[float, ...]) -> tuple[Field, Field]:
    dx, dz = b[0]-a[0], b[1]-a[1]
    t = np.clip(((x-a[0])*dx+(z-a[1])*dz)/(dx*dx+dz*dz), 0, 1)
    return np.hypot(x-a[0]-t*dx, z-a[1]-t*dz), t


def carve(h: Field, inland: Field, seed: int = 4471) -> tuple[Field, dict[str, Field]]:
    """inland is 0 at the shore and 1 where the massif reaches its full height."""
    n = len(h)
    step = SPAN/(n-1)
    rng = np.random.default_rng(seed)
    z, x = np.mgrid[SPAN/2:-SPAN/2:n*1j, -SPAN/2:SPAN/2:n*1j]

    def noise(scale: float) -> Field:
        k = int(SPAN/scale)
        return map_coordinates(rng.uniform(-1, 1, (k+4, k+4)), [1+(x+SPAN/2)*k/SPAN, 1+(z+SPAN/2)*k/SPAN], order=3)

    base = h
    keep = np.minimum(segment(x, z, (-2009, -205), (-1915, -477))[0], segment(x, z, (1500, -300), (2200, -300))[0])
    # Lake shore, villages, engineered crossings and most of the road keep their surveyed ground.
    weight = ease((h-62-18*noise(260))/75)*ease((keep-55)/110)
    # Join the lone cones into long walls with saddles and spurs.
    wx, wz = x+120*noise(520)+42*noise(170), z+120*noise(480)+42*noise(150)
    crest = np.zeros_like(h)
    for i, j, dip, width in CRESTS:
        d, t = segment(wx, wz, PEAKS[i], PEAKS[j])
        line = (PEAKS[i][2]*(1-t)+PEAKS[j][2]*t)*(1-dip*np.sin(np.pi*t)**.7)
        crest = np.maximum(crest, line*np.clip(1-d/width, 0, 1)**1.12)
    spur = np.abs(noise(330)+.3*noise(140))
    crest = (crest+95*(.42-spur)+34*(.42-np.abs(noise(96))))*ease(inland*1.15)*ease((keep-90)/240)
    h = h+ease((crest-h)/60)*np.maximum(crest-h, 0)
    weight = np.maximum(weight, ease((h-90)/80)*ease((keep-55)/110)*ease((inland-.05)/.2))
    top = 1-ease((h-925)/70)
    # Large ravines first, on a coarse grid, so the beds step across them.
    coarse = gaussian_filter(h, 1.2)[::2, ::2]
    worn, _, _ = erode(coarse, (weight*top)[::2, ::2], step*2, rng, batches=9, drops=15000, life=60)
    grid = np.mgrid[0:n, 0:n]/2.0
    h = h+1.5*map_coordinates(gaussian_filter(worn-coarse, .7), grid, order=1, mode='nearest')
    # Tilted, gently folded beds. Short noise breaks the rims into pillars and clefts.
    slant = .105*x-.05*z+52*noise(980)+14*noise(300)
    rim = 16*noise(74)+10*noise(33)+5*noise(17)
    mapped, wall = beds(h+slant+rim, rng)
    strength = ease(.66+.95*noise(620)+.35*noise(210))
    pull = weight*top*(.16+.84*strength)
    h = h+pull*(mapped-(h+slant+rim))
    h, visits, settled = erode(h, weight*(.3+.7*top)*.55, step, rng, batches=9, drops=30000, life=34)
    h, talus = scree(h, weight, step)
    h = np.maximum(h, np.minimum(base, 60))
    crown = np.unravel_index(int(base.argmax()), base.shape)
    d = np.hypot(x-x[crown], z-z[crown])
    # A broad summit pyramid with broken edges, not a lone spike.
    summit = 1000-d*.92-ease(d/25)*(4+13*np.abs(noise(37))+9*np.abs(noise(19)))
    h = np.where(d < 330, np.maximum(np.minimum(h, 985), summit), np.minimum(h, 985))
    h[crown] = 1000
    flow = ease(np.log1p(gaussian_filter(visits, .6))/np.log1p(np.percentile(visits, 99.6)))
    return h, {'flow': flow, 'talus': np.maximum(talus, ease(gaussian_filter(settled, 1.1)/2.4-.25)*weight),
               'wall': wall*pull}
