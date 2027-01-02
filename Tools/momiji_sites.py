"""Road, stream and building ground of the maple pass. Metres, x east, z north.

The shared tools ask Tools/transit.py where nothing may grow. On this map they get this module in its place, see Tools/momiji.py."""
from pathlib import Path
import numpy as np
from numpy.typing import NDArray
from scipy.interpolate import CubicSpline
from scipy.ndimage import gaussian_filter1d, map_coordinates
from scipy.spatial import cKDTree

Field = NDArray[np.float64]
Flags = NDArray[np.bool_]
Site = tuple[Field, Field, float, float, float]
SPAN = 5000.0

# Corners of the road: x, z and the radius that rounds them.
TURNS = [(-430, -705, 75), (215, -680, 85), (425, -570, 62), (385, -395, 46), (600, -300, 55), (650, -120, 52), (490, -10, 42),
         (690, 125, 50), (775, 310, 48), (575, 390, 36), (520, 555, 52), (270, 515, 75), (105, 665, 46), (-70, 590, 46), (-215, 690, 40),
         (-455, 640, 85), (-640, 655, 25), (-644, 605, 25), (-455, 572, 80), (-292, 533, 24), (-289, 485, 24), (-460, 474, 80),
         (-655, 428, 27), (-660, 374, 27), (-490, 350, 80), (-318, 306, 23), (-315, 260, 23), (-500, 242, 80), (-690, 192, 28),
         (-695, 136, 28), (-535, 118, 80), (-385, 72, 24), (-381, 24, 24), (-610, -48, 62), (-545, -215, 56), (-735, -325, 52),
         (-600, -470, 48), (-700, -610, 46)]
LOW, HIGH = 34., 226.
# Half of the asphalt, edge of the shoulder, and the distance at which the ground has to be free.
ASPHALT, VERGE, BENCH = 5., 5.85, 7.3
# The stream comes down the gorge in the east, runs below the road four times and passes the village.
STREAM = [(1700, 1900), (1480, 1500), (1250, 1150), (1090, 820), (930, 500), (820, 300), (735, 215), (655, 140), (602, 62), (592, -20), (575, -90),
          (535, -210), (500, -345), (515, -460), (545, -600), (440, -730), (250, -800), (0, -805), (-280, -795), (-560, -830), (-900, -960),
          (-1400, -1120), (-1900, -1210), (-2480, -1260)]
DEPTH, CHANNEL = 13., 7.5      # Road above the water where they meet, half width of the bed there.
# Height of the banks below the last bridge, where the stream leaves the road and passes under the village: x, z, height.
FALLS = [(515, -460, 45.), (545, -600, 38.), (440, -730, 32.), (250, -800, 28.5), (-560, -830, 23.)]
# Height of the source, and of the water 110 m before the first bridge above that bridge. The valley above is as flat as rain makes it there. If it
# were steeper, side streams would cut deeper than the stream itself and leave it on a ridge.
SOURCE, RUSH = 176., 11.8
# One row of stream() for every metre and a quarter.
PACE = 1.25
START = 262.
SECTORS = (2460., 4620.)
# What stands beside the road: kind, metres along the road, side (1 right, -1 left), half length along the road, half depth, metres from the middle
# of the road to the front. Game/Momiji.h builds them from Places.bin.
SHOP, INN, RYOKAN, BATH, FOOTBATH, SHRINE, TEA, REST = range(8)
STREET, PAVED = (52., 628.), 12.3
LOTS = [
    (SHOP, 76, -1, 5.0, 4.4, 12.8), (SHOP, 89, -1, 5.0, 4.4, 12.8), (SHOP, 102, -1, 5.0, 4.4, 12.8), (INN, 126, -1, 10.5, 5.0, 13.2), (BATH, 156, -1, 10.0, 5.6, 13.6),
    (SHOP, 183, -1, 5.0, 4.4, 12.8), (SHOP, 196, -1, 5.0, 4.4, 12.8), (SHOP, 226, -1, 5.0, 4.4, 12.8), (RYOKAN, 306, -1, 15.0, 5.6, 13.6), (SHOP, 335, -1, 5.0, 4.4, 12.8),
    (SHOP, 348, -1, 5.0, 4.4, 12.8), (INN, 372, -1, 10.5, 5.0, 13.2), (SHOP, 398, -1, 5.0, 4.4, 12.8), (REST, 414, -1, 5.0, 2.5, 12.8), (SHOP, 430, -1, 5.0, 4.4, 12.8),
    (INN, 462, -1, 10.5, 5.0, 13.2), (SHOP, 489, -1, 5.0, 4.4, 12.8), (SHOP, 502, -1, 5.0, 4.4, 12.8), (SHOP, 515, -1, 5.0, 4.4, 12.8), (SHRINE, 560, -1, 7.0, 6.4, 12.8),
    (INN, 84, 1, 10.5, 5.0, 13.2), (SHOP, 112, 1, 5.0, 4.4, 12.8), (SHOP, 125, 1, 5.0, 4.4, 12.8), (FOOTBATH, 150, 1, 6.5, 4.0, 13.0), (SHOP, 176, 1, 5.0, 4.4, 12.8),
    (REST, 196, 1, 5.0, 2.5, 12.8), (SHOP, 300, 1, 5.0, 4.4, 12.8), (SHOP, 313, 1, 5.0, 4.4, 12.8), (SHOP, 326, 1, 5.0, 4.4, 12.8), (RYOKAN, 358, 1, 15.0, 5.6, 13.6),
    (FOOTBATH, 392, 1, 6.5, 4.0, 13.0), (SHOP, 416, 1, 5.0, 4.4, 12.8), (SHOP, 429, 1, 5.0, 4.4, 12.8), (INN, 458, 1, 10.5, 5.0, 13.2), (SHOP, 486, 1, 5.0, 4.4, 12.8),
    (SHOP, 499, 1, 5.0, 4.4, 12.8), (INN, 530, 1, 10.5, 5.0, 13.2), (SHOP, 560, 1, 5.0, 4.4, 12.8), (SHOP, 573, 1, 5.0, 4.4, 12.8),
    (TEA, 3124, 1, 9.0, 4.6, 20.5), (REST, 3088, 1, 5.0, 2.5, 21.0)]
# Car park at the pass: from, to, and its outer edge to the right of the road.
PARK = (3066., 3162., 19.4)


def ease(v: Field) -> Field:
    u = np.clip(v, 0, 1)
    return u*u*(3-2*u)


def sample(h: Field, x: Field, z: Field) -> Field:
    k = (len(h)-1)/SPAN
    return map_coordinates(h, [(SPAN/2-np.asarray(z, float))*k, (np.asarray(x, float)+SPAN/2)*k], order=1, mode='nearest')


def route(n: int = 6144) -> Field:
    """Centre line with n equal steps: x, y, z. It starts at the western end of the village street and runs east."""
    corner = np.array([t[:2] for t in TURNS], float)
    parts = []
    for i, (_, _, radius) in enumerate(TURNS):
        a, b = corner[i-1]-corner[i], corner[(i+1) % len(corner)]-corner[i]
        la, lb = np.linalg.norm(a), np.linalg.norm(b)
        a, b = a/la, b/lb
        half = np.arccos(np.clip(a@b, -1, 1))/2
        cut = min(radius/np.tan(half), .498*la, .498*lb)
        r = cut*np.tan(half)
        if r < radius*.88:
            raise ValueError(f'No room for the bend at {corner[i]}: {r:.1f} of {radius} m')
        middle = (a+b)/np.linalg.norm(a+b)*r/np.sin(half)+corner[i]
        s, e = corner[i]+a*cut-middle, corner[i]+b*cut-middle
        turn = np.arctan2(s[0]*e[1]-s[1]*e[0], s@e)
        k = np.linspace(0, turn, max(3, int(abs(turn)*r)))[:, None]
        parts.append(middle+s*np.cos(k)+np.column_stack((-s[1], s[0]))*np.sin(k))
    p = np.vstack(parts)

    def even(p: Field) -> Field:
        q = np.vstack((p, p[:1]))
        d = np.r_[0, np.cumsum(np.linalg.norm(np.diff(q, axis=0), axis=1))]
        at = np.linspace(0, d[-1], n, endpoint=False)
        return np.column_stack([np.interp(at, d, q[:, k]) for k in (0, 1)])
    p = even(p)
    step = np.linalg.norm(p[1]-p[0])
    # Every bend begins gently.
    p = even(gaussian_filter1d(p, 7/step, axis=0, mode='wrap'))
    run = np.arange(n)*np.linalg.norm(np.roll(p, -1, 0)-p, axis=1).mean()

    def at(x: float, z: float) -> float:
        return float(run[np.argmin(np.hypot(p[:, 0]-x, p[:, 1]-z))])
    marks = [(0, LOW), (at(215, -680)-60, LOW+1), (at(425, -570), LOW+9), (at(600, -300), LOW+40), (at(490, -10), LOW+72), (at(775, 310), LOW+110),
             (at(520, 555), LOW+145), (at(105, 665), LOW+182), (at(-70, 590), HIGH), (at(-215, 690), HIGH-3), (at(-381, 24), LOW+51),
             (at(-545, -215), LOW+28), (at(-600, -470), LOW+8), (at(-700, -610), LOW+1), (run[-1]+run[1], LOW)]
    y = gaussian_filter1d(np.interp(run, *zip(*marks)), 55/step, mode='wrap')
    return np.column_stack((p[:, 0], y, p[:, 1]))


def metres(road: Field) -> Field:
    return np.r_[0, np.cumsum(np.linalg.norm(np.diff(road[:, ::2], axis=0), axis=1))]


KEPT: dict[float, Field] = {}


def stream(road: Field) -> Field:
    """Middle of the stream every few metres from the source to the edge of the map: x, water level, z."""
    # Tools ask for it at every single lamp.
    key = float(road[::97].sum())
    if key not in KEPT:
        KEPT[key] = flow(road)
    return KEPT[key]


def wander(at: Field, every: float, rng: np.random.Generator) -> Field:
    """Smooth random curve between -1 and 1 with a new value after every so many metres."""
    knots = np.arange(-2*every, at[-1]+3*every, every)
    return np.clip(CubicSpline(knots, rng.uniform(-1, 1, len(knots)))(at), -1, 1)


def flow(road: Field) -> Field:
    """Rows of x, water level, z, half width of the bed, level where the banks begin, and the shape of the bed: where between -1 and 1 the water is
    deepest, the share of the bed that is under water, the depth, and how much of a rapid it is. Still pools and rapids take turns."""
    rng = np.random.default_rng(411)
    knots = np.array(STREAM, float)
    t = np.r_[0, np.cumsum(np.hypot(*np.diff(knots, axis=0).T))]
    fine = CubicSpline(t, knots)(np.linspace(0, t[-1], 12001))

    def paces(line: Field) -> tuple[Field, Field]:
        run = np.r_[0, np.cumsum(np.hypot(*np.diff(line, axis=0).T))]
        at = np.arange(0, run[-1], PACE)
        return at, np.column_stack([np.interp(at, run, line[:, k]) for k in (0, 1)])
    way = cKDTree(road[:, ::2])
    at, p = paces(fine)
    # It winds a little, except under the bridges.
    ahead = np.gradient(p, axis=0)
    ahead /= np.linalg.norm(ahead, axis=1, keepdims=True)
    swing = (6*wander(at, 62, rng)+2.6*wander(at, 27, rng))*ease((way.query(p)[0]-26)/30)
    at, p = paces(p+np.column_stack((ahead[:, 1], -ahead[:, 0]))*swing[:, None])
    # Near the road the height of the road sets the level. Between the crossings the water falls evenly.
    away, k = way.query(p)
    dips = [i for i in range(1, len(p)-1) if away[i] < 4 and away[i] <= away[max(0, i-48):i+49].min()]
    marks = [(0., SOURCE)]
    for i in dips:
        level = road[k[i], 1]-DEPTH
        if level < marks[-1][1]-1:
            if len(marks) == 1:
                marks.append((at[i]-110, level+RUSH))
            marks.append((at[i], level))
    for x, z, level in FALLS:
        marks.append((float(at[np.argmin(np.hypot(p[:, 0]-x, p[:, 1]-z))]), level))
    marks.append((at[-1], 14.))
    places, heights = np.array(marks).T
    if (np.diff(places) <= 0).any() or (np.diff(heights) >= 0).any():
        raise ValueError('The stream would flow uphill')
    rim = gaussian_filter1d(np.interp(at, places, heights), 36/PACE, mode='nearest')
    # Pools of ten to twenty metres with a short rapid after each. Where the valley is flat, both are longer.
    steep = -np.gradient(gaussian_filter1d(rim, 40/PACE, mode='nearest'), PACE)
    rapid = np.zeros(len(at))
    here = 0.
    while here < at[-1]:
        size = 2-ease((steep[int(here/PACE)]-.02)/.06)
        pool, drop = rng.uniform(9, 21)*size, rng.uniform(4, 9)*size
        rapid[(at >= here+pool) & (at < here+pool+drop)] = 1
        here += pool+drop
    rapid = gaussian_filter1d(rapid, 2.7/PACE)
    share = np.r_[0, np.cumsum(.15+.85*rapid)]
    share = (share[:-1]+share[1:])/2
    level = gaussian_filter1d(np.interp(share, np.interp(places, at, share), heights), 2.2/PACE, mode='nearest')
    level = np.minimum(level-.9, rim-.25)
    wide = CHANNEL+2.1*wander(at, 41, rng)*ease((away-14)/25)
    wide *= .22+.78*ease(at/700)
    deep = (1.45-1.0*rapid)*(.55+.45*wide/CHANNEL)*(1+.25*wander(at, 23, rng))
    return np.column_stack((p[:, 0], level, p[:, 1], wide, rim, .36*wander(at, 47, rng), .84-.16*rapid+.12*wander(at, 33, rng), deep, rapid))


ROUGH: dict[float, Field] = {}


def rough(x: Field, z: Field, scale: float) -> Field:
    """The same uneven ground for everybody who asks, between -1 and 1."""
    if scale not in ROUGH:
        k = int(SPAN/scale)+8
        ROUGH[scale] = np.random.default_rng(int(scale*100)).uniform(-1, 1, (k, k))
    return map_coordinates(ROUGH[scale], [(SPAN/2-z)/scale+3, (x+SPAN/2)/scale+3], order=1, mode='nearest')


def bed(side: Field, x: Field, z: Field, rows: Field) -> Field:
    """Height of the ground above the water, from -1 at the left edge of the bed to 1 at the right one. Gravel banks lie on the shallow side."""
    half, middle, share, deep, rapid = rows[:, 3], rows[:, 5], rows[:, 6], rows[:, 7], rows[:, 8]
    q = np.abs(side-middle)/share
    lie = np.where(q < 1, -deep*(1-q*q), np.minimum(.30*(q-1)*share*half, .75))
    return lie+(.10+.16*rapid)*rough(x, z, 3.1)+.20*rough(x, z, 8.7)*np.minimum(1, .4+q)


def beds(q: Field, water: Field, reach: float) -> tuple[NDArray[np.int64], Field, Field, Field]:
    """Points within reach of the stream: which ones, their row of stream(), the distance from the edge of the bed and the place across it."""
    away, k = cKDTree(water[:, [0, 2]]).query(q, distance_upper_bound=reach, workers=3)
    ids = np.flatnonzero(np.isfinite(away))
    k = k[ids]
    ahead = np.gradient(water[:, [0, 2]], axis=0)
    to = q[ids]-water[k][:, [0, 2]]
    right = np.sign(ahead[k, 1]*to[:, 0]-ahead[k, 0]*to[:, 1])
    return ids, water[k], away[ids]-water[k, 3], right*away[ids]/water[k, 3]


def benches(road: Field) -> Field:
    """How far the level ground reaches on the left and on the right of every point of the road."""
    run = metres(road)
    lap = run[-1]+run[1]
    out = np.full((len(road), 2), BENCH)

    def widen(low: float, high: float, left: float, right: float) -> None:
        for k, reach in enumerate((left, right)):
            inside = np.minimum(run-low, high-run)
            out[:, k] = np.maximum(out[:, k], BENCH+(reach-BENCH)*ease(inside/14+1))
    # The street of the village with its houses, the place with the view on the pass, and the ground below gantry and arches.
    widen(40, 640, 27, 27)
    widen(lap-90, lap, 12, 12)
    widen(3060, 3170, 12, 31)
    for s in SECTORS:
        widen(s-4, s+4, 11.5, 11.5)
    return out


def shape(x: Field, y: Field, z: Field, road: Field, water: Field) -> Field:
    """Ground after the earthworks: cuttings and banks along the road, then the gorge, which the road crosses on bridges."""
    y = y.copy()
    q = np.column_stack((x, z))
    away, k = cKDTree(road[:, ::2]).query(q, distance_upper_bound=75, workers=3)
    ids = np.flatnonzero(np.isfinite(away))
    ahead = np.roll(road[:, ::2], -1, 0)-np.roll(road[:, ::2], 1, 0)
    to = q[ids]-road[k[ids], ::2]
    right = ahead[k[ids], 1]*to[:, 0]-ahead[k[ids], 0]*to[:, 1] > 0
    level, out = road[k[ids], 1]-.17, np.maximum(away[ids]-benches(road)[k[ids], right.astype(int)], 0)
    y[ids] = np.clip(y[ids], level-out*.62, level+out*1.05)
    ids, rows, out, side = beds(q, water, 100)
    px, pz = q[ids].T
    inside = bed(np.clip(side, -1, 1), px, pz, rows)+rows[:, 1]
    beyond = np.maximum(out, 0)
    wall = rows[:, 4]-.5+beyond*.9+.8*ease(out/2.5)
    # The gorge, and above all: water never stands higher than the land beside it.
    y[ids] = np.minimum(y[ids], np.minimum(wall, inside+beyond*1.5))
    bank = np.where(out < 0, inside, np.maximum(inside, rows[:, 1]+.45)+np.minimum(beyond, 16)*.05-np.maximum(beyond-16, 0)*.5)
    y[ids] = np.maximum(y[ids], bank)
    return y


def spans(road: Field, ground: Field) -> Field:
    """Where the road leaves the ground and needs a bridge: from and to in metres. ground is the height below every point of the line."""
    run = metres(road)
    free = road[:, 1]-ground > 1.1
    edge = np.flatnonzero(np.diff(np.r_[0, free.astype(int), 0]))
    rows = [[run[a]-4, run[min(b, len(run)-1)]+4] for a, b in zip(edge[::2], edge[1::2])]
    out: list[list[float]] = []
    for row in rows:
        if out and row[0]-out[-1][1] < 14:
            out[-1][1] = row[1]
        else:
            out.append(row)
    return np.array([r for r in out if r[1]-r[0] > 12])


def outside(q: Field, pad: Site) -> Field:
    """Distance beyond the edge of a level place, zero on it."""
    centre, u, long, deep, _ = pad
    d = q-centre
    along, across = np.abs(d@u)-long, np.abs(d@np.array([-u[1], u[0]]))-deep
    return np.hypot(np.maximum(along, 0), np.maximum(across, 0))


def beside(road: Field, low: float, high: float, near: float, far: float) -> Site:
    """Level place beside the road: from and to in metres along it, then metres to its right."""
    i = int(np.searchsorted(metres(road), (low+high)/2))
    t = road[i+1, ::2]-road[i-1, ::2]
    t /= np.linalg.norm(t)
    return road[i, ::2]+np.array([t[1], -t[0]])*(near+far)/2, t, (high-low)/2, abs(far-near)/2, float(road[i, 1])


def lots(road: Field) -> list[Site]:
    return [beside(road, s-half, s+half, side*front, side*(front+2*deep)) for _, s, side, half, deep, front in LOTS]


def paved(q: Field, road: Field, margin: float = 0) -> Flags:
    """Pavement on both sides of the street and the car park at the pass."""
    away, k = cKDTree(road[:, ::2]).query(q, distance_upper_bound=PARK[2]+margin+2, workers=3)
    near = np.flatnonzero(np.isfinite(away))
    out = np.zeros(len(q), bool)
    i, run = k[near], metres(road)
    ahead = np.roll(road[:, ::2], -1, 0)-np.roll(road[:, ::2], 1, 0)
    to = q[near]-road[i, ::2]
    right = ahead[i, 1]*to[:, 0]-ahead[i, 0]*to[:, 1] > 0
    street = (run[i] > STREET[0]-margin) & (run[i] < STREET[1]+margin) & (away[near] < PAVED+margin)
    park = (run[i] > PARK[0]-margin) & (run[i] < PARK[1]+margin) & right & (away[near] < PARK[2]+margin)
    out[near] = street | park
    return out


def table(road: Field) -> Field:
    """Rows for the game: kind, middle x, y, z, direction along the front x, z, half length and half depth. The front looks along (-dz, dx)."""
    rows = []
    for (kind, _, side, half, deep, _), (centre, u, _, _, level) in zip(LOTS, lots(road)):
        rows.append([kind, centre[0], level-.17, centre[1], side*u[0], side*u[1], half, deep])
    return np.array(rows)


def places(road: Field) -> list[Site]:
    """Ground that stays free of plants."""
    return lots(road)+[beside(road, START-6, START+6, 6.5, 10.5), beside(road, START-6, START+6, -10.5, -6.5)]


def courts(road: Field) -> list[Site]:
    return []


def blocked(q: Field, road: Field, margin: float, h: Field | None = None) -> Flags:
    """Places that must stay free of plants and rocks."""
    out = np.zeros(len(q), bool)
    ids, _, gap, _ = beds(q, stream(road), margin+14)
    out[ids] = gap < margin-1
    for pad in places(road):
        out |= outside(q, pad) < margin+.8
    return out | paved(q, road, margin)


def bare(q: Field, ground: Field, road: Field) -> Flags:
    """Deep water and paving, where neither grass nor loose stones lie."""
    out = np.zeros(len(q), bool)
    ids, rows, gap, side = beds(q, stream(road), 14)
    px, pz = q[ids].T
    out[ids] = (gap < 0) & (bed(np.clip(side, -1, 1), px, pz, rows) < -.55)
    for pad in places(road):
        out |= outside(q, pad) < .2
    return out | paved(q, road)


def finish(folder: Path, q: Field, y: Field) -> Field:
    """The mesh has its final height already."""
    return y
