"""Alpine relief: crests with ribs and gullies down the fall line, erosion, broken beds and scree. Metres."""
import numpy as np
from numpy.typing import NDArray
from scipy.ndimage import gaussian_filter, map_coordinates, maximum_filter
from scipy.spatial import cKDTree

Field = NDArray[np.float64]
SPAN = 5000.0


def ease(v: Field) -> Field:
    u = np.clip(v, 0, 1)
    return u*u*(3-2*u)


def ground(h: Field, step: float) -> Field:
    """Rise over run of the steepest direction."""
    gy, gx = np.gradient(h, step)
    return np.hypot(gx, gy)


def beds(s: Field, rng: np.random.Generator) -> Field:
    """Squeeze every bed into a gentler ledge followed by a steeper step."""
    edges = [-400.0]
    while edges[-1] < 1700:
        edges.append(edges[-1]+float(rng.uniform(70, 260)))
    xs: list[float] = []
    ys: list[float] = []
    for low, high in zip(edges[:-1], edges[1:]):
        tread, rise = float(rng.uniform(.38, .62)), float(rng.uniform(.14, .30))
        xs += [low, low+tread*(high-low)]
        ys += [low, low+rise*(high-low)]
    return np.interp(s, xs, ys)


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
        cells: list[NDArray[np.int64]] = []
        parts: list[Field] = []
        paths: list[NDArray[np.int64]] = []
        waters: list[Field] = []
        rests: list[Field] = []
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
                cells.append(cell)
                parts.append(drop*share)
            paths.append(at)
            waters.append(water.copy())
            rests.append(np.maximum(drop, 0))
            speed = np.sqrt(np.maximum(speed*speed+fall*.35, .05))
            speed = np.minimum(speed, 5)
            water *= .972
            px, py = qx, qy
            if age % 6 == 5 or age == life-1:
                # Spread each group of steps so single cells cannot spike.
                change = np.bincount(np.concatenate(cells), np.concatenate(parts), n*n)
                h += np.clip(gaussian_filter(change.reshape(n, n), .75), -1.6, 1.6)
                path = np.concatenate(paths)
                visits += np.bincount(path, np.concatenate(waters), n*n)
                settled += np.bincount(path, np.concatenate(rests), n*n)
                for group in (cells, parts, paths, waters, rests):
                    group.clear()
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
# Neighbours joined by a crest that sags between them. The gaps stay open for the railway and the lift.
CRESTS = [(0, 1, .30), (1, 2, .36), (2, 3, .27), (3, 4, .38), (5, 6, .33), (7, 8, .36)]


def segment(x: Field, z: Field, a: tuple[float, ...], b: tuple[float, ...]) -> tuple[Field, Field]:
    dx, dz = b[0]-a[0], b[1]-a[1]
    t = np.clip(((x-a[0])*dx+(z-a[1])*dz)/(dx*dx+dz*dz), 0, 1)
    return np.hypot(x-a[0]-t*dx, z-a[1]-t*dz), t


def walls(x: Field, z: Field, bend: Field, rng: np.random.Generator) -> Field:
    """Serrated crests. Ribs and gullies start there and run down the fall line, as rock faces drain."""
    out = np.zeros_like(x)
    tables = [rng.uniform(-1, 1, (9, 400)) for _ in range(6)]
    start = 4000.0
    for i, j, dip in CRESTS:
        a, b = PEAKS[i], PEAKS[j]
        size = float(np.hypot(b[0]-a[0], b[1]-a[1]))
        dx, dz = (b[0]-a[0])/size, (b[1]-a[1])/size
        along = (x-a[0])*dx+(z-a[1])*dz
        across = np.abs((x-a[0])*dz-(z-a[1])*dx)
        t = np.clip(along/size, 0, 1)
        over = along-t*size
        d = np.hypot(across, over)
        # Position along the crest, continued around both end peaks.
        s = start+t*size+np.arctan2(over, across+1e-6)*230+bend*ease(d/160)
        start += size+900

        def strip(k: int, where: Field, down: Field, period: float, stretch: float) -> Field:
            return map_coordinates(tables[k], [1+np.clip(down/(period*stretch), 0, 6.9), (where/period+37*k) % 396+1.5], order=3)

        line = (a[2]*(1-t)+b[2]*t)*(1-dip*np.sin(np.pi*t)**.7)-14
        line += (62*strip(5, s, d*.2, 300, 9)+30*strip(5, s+9000, d*.2, 118, 9))*np.sin(np.pi*t)**.35
        grow = ease(d/210)*(1-.55*ease((d-330)/330))
        foot = 150+210*ease(.5+.9*strip(3, s, d, 310, 9))
        steep = 1.34+.30*strip(4, s, d, 260, 9)
        drop = steep*d-(steep-.62)*70*np.logaddexp(0, (d-foot)/70)
        ribs = ((10+74*grow)*(1-2.3*np.abs(strip(0, s, d, 205, 4)))
                + (7+17*grow)*(1-2.3*np.abs(strip(1, s, d, 88, 3)))
                + (3+3*grow)*(1-2.3*np.abs(strip(2, s, d, 37, 3))))
        out = np.maximum(out, line-drop+ribs)
    return out


def solid(x: Field, y: Field, z: Field, scale: float, rng: np.random.Generator) -> Field:
    """Noise in space. Plan noise would stretch down steep walls."""
    wide, tall = int(SPAN/scale)+5, int(1200/scale)+5
    table = rng.uniform(-1, 1, (wide, tall, wide)).astype('f4')
    at = np.stack([(x+SPAN/2)/scale+1, np.clip(y, 0, 1150)/scale+1, (z+SPAN/2)/scale+1])
    return map_coordinates(table, at, order=2, output='f4', mode='nearest')*1.25


def under(a: Field, b: Field, soft: float) -> Field:
    """Smooth minimum."""
    return -soft*np.logaddexp(-a/soft, -b/soft)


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
    wx, wz = x+125*noise(520)+38*noise(170)+9*noise(60), z+130*noise(480)+38*noise(150)+9*noise(60)
    rock = walls(wx, wz, 78*noise(260)+34*noise(115)+14*noise(52), rng)
    # Forested aprons steepen inland like a glacial trough. In places the wall comes right down.
    u = np.interp(inland, ease(np.linspace(0, 1, 2001)), np.linspace(0, 1, 2001))
    spur = .45-np.abs(noise(270)+.25*noise(110))
    bold = ease(noise(640)*1.6-.95)
    apron = 52+206*u+470*u**3.4+u*(150*spur+40*(.4-np.abs(noise(92))))+bold*ease(u/.45)*420
    apron = np.where(inland >= .999, 1e4, apron)
    gap = base+np.maximum(keep-75, 0)*1.05+u*60*spur
    rock = np.maximum(under(under(rock, apron, 28), gap, 20), 0)*ease(inland*9)
    behind = np.minimum(np.minimum(gaussian_filter(h, 6)*.70, h), np.minimum(.6*apron, gap))
    h = h+ease(inland/.35)*(np.maximum(rock, behind)-h)
    # Lift towers and viaduct abutments were placed on the original ground.
    h = base+ease((keep-45)/120)*(h-base)
    weight = np.maximum(weight, ease((h-90)/80)*ease((keep-55)/110)*ease((inland-.05)/.2))
    top = 1-ease((h-960)/60)
    # Large ravines first, on a coarse grid.
    coarse = gaussian_filter(h, .8)[::2, ::2]
    worn, _, _ = erode(coarse, (weight*top)[::2, ::2], step*2, rng, batches=12, drops=16000, life=70)
    h = h+1.25*map_coordinates(gaussian_filter(worn-coarse, .55), np.mgrid[0:n, 0:n]/2.0, order=1, mode='nearest')
    # Broken rock on steep ground.
    crack = 1.3*sum(size*(.4-np.abs(solid(wx, h, wz, scale, rng))) for scale, size in ((62, 15), (31, 10), (17, 6)))
    h = h+weight*top*crack*ease((ground(gaussian_filter(h, 1.5), step)-.55)/.5)
    # Beds are tilted, offset by faults and exposed only here and there. Continuous ones read as a layer cake.
    sites = rng.uniform(-2600, 2600, (170, 2))
    far, who = cKDTree(sites).query(np.column_stack((wx.ravel(), wz.ravel())), k=2, workers=4)
    throw = rng.uniform(-70, 70, len(sites))
    mix = .5+.5*ease((far[:, 1]-far[:, 0])/60)
    fault = (throw[who[:, 0]]*mix+throw[who[:, 1]]*(1-mix)).reshape(n, n)
    s = h+.19*x-.11*z+95*noise(900)+22*noise(300)+fault+18*noise(74)+11*noise(33)+6*noise(17)
    h = h+weight*top*.45*ease(.30+1.15*noise(430)+.5*noise(160))*(beds(s, rng)-s)
    h, visits, settled = erode(h, weight*(.3+.7*top)*.6, step, rng, batches=9, drops=30000, life=36)
    # Trim needles that stand far above their surroundings.
    h -= .8*np.maximum(h-gaussian_filter(h, 5)-34, 0)*weight
    h, talus = scree(h, weight, step)
    h = np.maximum(h, np.minimum(base, 60))
    crown = np.unravel_index(int(base.argmax()), base.shape)
    d = np.hypot(x-x[crown], z-z[crown])
    summit = 1000-d*1.12-ease(d/25)*(4+13*np.abs(noise(37))+9*np.abs(noise(19)))
    h = np.minimum(h, 985)
    h += (1-ease((d-45)/150))*(summit-h)
    h[crown] = 1000
    flow = ease(np.log1p(gaussian_filter(visits, .6))/np.log1p(np.percentile(visits, 99.6)))
    return h, {'flow': flow, 'talus': np.maximum(talus, ease(gaussian_filter(settled, 1.1)/2.4-.25)*weight)}
