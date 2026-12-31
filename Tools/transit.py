"""Alignment of the mountain railway and the cable car. Terrain, planting, checks and the viewer all read it from here. Metres."""
from pathlib import Path
import numpy as np
from numpy.typing import NDArray
from scipy.interpolate import CubicSpline
from scipy.ndimage import gaussian_filter1d, map_coordinates
from scipy.spatial import cKDTree

Field = NDArray[np.float64]
SPAN = 5000.0
STEP = 2.0

# Rail level at each control point. The line leaves the southern massif, rounds a bowl on a curved viaduct, runs under
# a ridge, crosses the next valley on a taller one and disappears into the northern flank.
KNOTS = [(-1752, -800, 141), (-1776, -690, 141), (-1832, -570, 140.5), (-1905, -478, 140), (-1970, -390, 139.5), (-2003, -295, 139),
         (-2005, -200, 138), (-1985, -90, 134), (-1950, 20, 129.5), (-1915, 110, 125.5), (-1885, 205, 121.5),
         (-1855, 300, 117.5), (-1815, 400, 113.5), (-1745, 505, 110), (-1650, 590, 107), (-1560, 680, 105)]
# Tunnel mouths, given by a point nearby, the direction of travel in which the tunnel begins and how far to set it into the slope.
MOUTHS = [((-1910, -473), -1, 8), ((-2006, -210), 1, 6), ((-1940, 48), -1, 4), ((-1822, 385), 1, 2)]

# Cable car: from a terrace level with the road up to the eastern summit. Rope ends, then tower positions along the line.
VALLEY = (1582.0, -363.0)
SUMMIT = (2110.0, -342.0)
TOWERS = (.165, .885)
VALLEY_LEVEL, SUMMIT_LEVEL = 29.95, 346.0
# Rope height above a station floor, and above the ground at each tower.
HANG = 6.1
MASTS = (31.0, 33.0)
SAG = .000085


def ease(v: Field) -> Field:
    u = np.clip(v, 0, 1)
    return u*u*(3-2*u)


def sample(h: Field, x: Field, z: Field) -> Field:
    k = (len(h)-1)/SPAN
    return map_coordinates(h, [(SPAN/2-np.asarray(z, float))*k, (np.asarray(x, float)+SPAN/2)*k], order=1, mode='nearest')


def railway() -> Field:
    """Rail level every two metres: x, y, z."""
    knots = np.array(KNOTS, float)
    t = np.r_[0, np.cumsum(np.hypot(*np.diff(knots[:, :2], axis=0).T))]
    curve = CubicSpline(t, knots[:, :2])
    fine = np.linspace(0, t[-1], 20001)
    run = np.r_[0, np.cumsum(np.hypot(*np.diff(curve(fine), axis=0).T))]
    u = np.interp(np.arange(0, run[-1], STEP), run, fine)
    level = gaussian_filter1d(np.interp(u, t, knots[:, 2]), 16, mode='nearest')
    x, z = curve(u).T
    return np.column_stack((x, level, z))


def mouths(line: Field) -> list[tuple[int, int]]:
    """Index of the headwall and the direction in which its tunnel runs."""
    return [(int(cKDTree(line[:, ::2]).query(p)[1])+way*back//2, way) for p, way, back in MOUTHS]


def frame(line: Field) -> tuple[Field, Field]:
    """Unit direction and the horizontal normal to its left, seen along the line."""
    d = np.gradient(line[:, ::2], axis=0)
    d /= np.linalg.norm(d, axis=1)[:, None]
    return d, np.column_stack((-d[:, 1], d[:, 0]))


def tunnels(line: Field) -> NDArray[np.bool_]:
    """True where the line is underground."""
    a, b, c, d = (i for i, _ in mouths(line))
    k = np.arange(len(line))
    return (k <= a) | ((k >= b) & (k <= c)) | (k >= d)


def axis() -> tuple[Field, Field, float]:
    """Start, unit direction and length of the rope line in plan."""
    a, b = np.array(VALLEY), np.array(SUMMIT)
    return a, (b-a)/np.linalg.norm(b-a), float(np.linalg.norm(b-a))


def supports(h: Field) -> Field:
    """Distance along the line, rope height and ground height at both stations and every tower."""
    a, u, size = axis()
    rows = [(0., VALLEY_LEVEL+HANG, VALLEY_LEVEL)]
    for share, tall in zip(TOWERS, MASTS):
        x, z = a+u*share*size
        ground = float(sample(h, np.array([x]), np.array([z]))[0])
        rows.append((share*size, ground+tall, ground))
    return np.array(rows+[(size, SUMMIT_LEVEL+HANG, SUMMIT_LEVEL)])


def rope(s: Field, posts: Field) -> Field:
    """Rope height. Every span hangs in a parabola."""
    k = np.clip(np.searchsorted(posts[:, 0], s, side='right')-1, 0, len(posts)-2)
    a, b = posts[k], posts[k+1]
    t = (s-a[:, 0])/(b[:, 0]-a[:, 0])
    return a[:, 1]+(b[:, 1]-a[:, 1])*t-SAG*4*(s-a[:, 0])*(b[:, 0]-s)


# Level platforms: centre, direction of the long side, half length, half depth, height.
def pads() -> list[tuple[Field, Field, float, float, float]]:
    a, u, size = axis()
    return [(a-u*11, u, 14.5, 9.0, VALLEY_LEVEL), (a+u*(size+13), u, 15.5, 9.5, SUMMIT_LEVEL)]


def outside(q: Field, pad: tuple[Field, Field, float, float, float]) -> Field:
    """Distance beyond the edge of a platform, zero on it."""
    centre, u, long, deep, _ = pad
    d = q-centre
    along, across = np.abs(d@u)-long, np.abs(d@np.array([-u[1], u[0]]))-deep
    return np.hypot(np.maximum(along, 0), np.maximum(across, 0))


# Parking and turning space between the road and the valley station: route metres, then depth from the centreline.
YARD = np.array([(1886, 7), (1893, 19), (1903, 26), (1912.5, 28.4), (1940, 27), (1948, 19), (1954, 7)], float)


# Shops beside the road, from Game/Districts.h.
COURTS = (900., 8970.)


def courts(road: Field) -> list[tuple[Field, Field, float, float, float]]:
    """Platforms of the two shops, in the same form as pads()."""
    run = np.r_[0, np.cumsum(np.linalg.norm(np.diff(road[:, ::2], axis=0), axis=1))]
    out = []
    for metres in COURTS:
        i = int(np.searchsorted(run, metres))
        t = road[i+1, ::2]-road[i-1, ::2]
        t /= np.linalg.norm(t)
        out.append((road[i, ::2]+np.array([t[1], -t[0]])*16.27, t, 21.2, 9.6, float(road[i, 1])))
    return out


# Bus shelters on the right-hand side, from Game/Districts.h.
STOPS = (535., 2170., 4495., 6920., 8370.)


def stops(road: Field) -> list[tuple[Field, Field, float, float, float]]:
    """Floor slabs of the bus shelters, in the same form as pads()."""
    run = np.r_[0, np.cumsum(np.linalg.norm(np.diff(road[:, ::2], axis=0), axis=1))]
    out = []
    for metres in STOPS:
        i = int(np.searchsorted(run, metres))
        t = road[i+1, ::2]-road[i-1, ::2]
        t /= np.linalg.norm(t)
        out.append((road[i, ::2]+np.array([t[1], -t[0]])*9.6, t, 2.65, 1.84, float(road[i, 1])))
    return out


# Race equipment on the start straight: metres along the road from and to, metres to its right from and to. See Game/Raceway.h.
# The road climbs by 4 % here, so every tent of the service park has a level of its own.
TENTS = tuple(414.+15*k for k in range(6))
STANDS = ((208., 266., 8., 25.), (264., 322., 8., 25.), (320., 382., 8., 25.), (380., 406.5, 8., 22.))+tuple((s-7.5, s+7.5, 8., 16.5) for s in TENTS)


def stands(road: Field) -> list[tuple[Field, Field, float, float, float]]:
    """Ground below grandstands, race control and service park, in the same form as pads()."""
    run = np.r_[0, np.cumsum(np.linalg.norm(np.diff(road[:, ::2], axis=0), axis=1))]
    out = []
    for low, high, near, far in STANDS:
        i = int(np.searchsorted(run, (low+high)/2))
        t = road[i+1, ::2]-road[i-1, ::2]
        t /= np.linalg.norm(t)
        out.append((road[i, ::2]+np.array([t[1], -t[0]])*(near+far)/2, t, (high-low)/2, (far-near)/2, float(road[i, 1])))
    return out


def tents(road: Field) -> list[tuple[Field, Field, float, float, float]]:
    """Paving below the tents of the service park, in the same form as pads()."""
    run = np.r_[0, np.cumsum(np.linalg.norm(np.diff(road[:, ::2], axis=0), axis=1))]
    out = []
    for s in TENTS:
        i = int(np.searchsorted(run, s))
        t = road[i+1, ::2]-road[i-1, ::2]
        t /= np.linalg.norm(t)
        out.append((road[i, ::2]+np.array([t[1], -t[0]])*12.4, t, 4.3, 2.8, float(road[i, 1])))
    return out


def yard(q: Field, road: Field) -> tuple[Field, Field]:
    """Distance outside the parking area and the road height next to it."""
    near, k = cKDTree(road[:, ::2]).query(q, distance_upper_bound=70)
    found = np.isfinite(near)
    k = np.where(found, k, 0)
    run = np.r_[0, np.cumsum(np.linalg.norm(np.diff(road[:, ::2], axis=0), axis=1))]
    ahead = np.roll(road, -1, 0)[k]-np.roll(road, 1, 0)[k]
    ahead = ahead[:, ::2]/np.linalg.norm(ahead[:, ::2], axis=1)[:, None]
    gap = q-road[k, ::2]
    side = gap[:, 0]*ahead[:, 1]-gap[:, 1]*ahead[:, 0]
    s = run[k]+(gap*ahead).sum(1)
    depth = np.interp(s, YARD[:, 0], YARD[:, 1])
    beyond = np.hypot(np.maximum(np.maximum(YARD[0, 0]-s, s-YARD[-1, 0]), 0), np.maximum(side-depth, 0))
    return np.where(found & (side > 5), beyond, 1e3), road[k, 1]


def shape(x: Field, y: Field, z: Field, road: Field, posts: Field) -> Field:
    """Ground after the earthworks. posts come from supports() on the untouched ground.
     Only heights change, so the mesh and everything placed on it keep their order."""
    y = y.copy()
    q = np.column_stack((x, z))
    line = railway()
    d, left = frame(line)
    tree = cKDTree(line[:, ::2])
    near = np.flatnonzero(np.isfinite(tree.query(q, distance_upper_bound=60, workers=3)[0]))
    for at, way in mouths(line):
        gap = q[near]-line[at, ::2]
        s = (gap@d[at])*way
        # Follow the curve of the track on both sides of the headwall.
        k = np.clip(at+np.rint(gap@d[at]/STEP).astype(int), 0, len(line)-1)
        v = np.abs(((q[near]-line[k, ::2])*left[k]).sum(1))
        rail = line[k, 1]
        use = (s > -34) & (s < 30) & (v < 40)
        ids = near[use]
        s, v, rail = s[use], v[use], rail[use]
        # Wider than the finished cutting, because these triangles are up to six metres long.
        cut = np.minimum(y[ids], rail-1.35+np.maximum(v-4.9, 0)*3.2)
        # Game/Transit.h splits this ground again, sharpens the cut and adds the fill above the tunnel.
        y[ids] = np.where(s < .4, cut, y[ids])
    # Cabins leave the valley station through a shallow cutting.
    a, u, _ = axis()
    s, side = (q-a)@u, np.abs((q-a)@np.array([-u[1], u[0]]))
    ids = np.flatnonzero((s > -4) & (s < 72) & (side < 30))
    cut = rope(np.maximum(s[ids], 0), posts)-8.2+np.maximum(side[ids]-6, 0)*.9+np.maximum(side[ids]-11, 0)*1.3+np.maximum(s[ids]-58, 0)*.8
    y[ids] = np.minimum(y[ids], cut+np.maximum(3.5-s[ids], 0)*1.6)
    # A ledge for every mast, cut into the slope and filled on its lower side.
    for s, _, level in posts[1:-1]:
        gap = outside(q, (a+u*s, u, 4.4, 4.4, level))
        ids = np.flatnonzero(gap < 25)
        y[ids] = np.clip(y[ids], np.minimum(level-.3-gap[ids]*1.3, y[ids]+4.5), level+.3+gap[ids]*1.7)
    for pad in pads():
        gap = outside(q, pad)
        ids = np.flatnonzero(gap < 45)
        level = pad[4]
        # Built up on the valley side, cut back behind a retaining wall or bare rock.
        low, high = (1.7, 1.9) if level > 200 else (.62, 1.05)
        behind = np.where(gap[ids] > 1.1, 3.0+np.maximum(gap[ids]-1.1, 0)*high, 0)
        # Little fill. Where the slope drops away the station stands on its own foundation.
        floor = np.minimum(level-.22-np.maximum(gap[ids]-1.5, 0)*low, y[ids]+3)
        y[ids] = np.clip(y[ids], floor, level-.22+behind)
    # Ground under the two shop forecourts stays clear of the asphalt, which follows the road and then levels out.
    # A bank of earth reaches up to the kerbs, so the paving does not end as a bare wall.
    for court in courts(road):
        gap = outside(q, court)
        ids = np.flatnonzero(gap < 14)
        near = cKDTree(road[:, ::2]).query(q[ids])[1]
        away = np.linalg.norm(q[ids]-road[near, ::2], axis=1)
        top = road[near, 1]+(court[4]-road[near, 1])*ease((away-7)/9.2)
        fill = np.minimum(top-.12-np.maximum(gap[ids]-.9, 0)*.42, y[ids]+3)
        y[ids] = np.where(gap[ids] < .05, np.minimum(y[ids], top-.3), np.where(away > 6.4, np.clip(y[ids], fill, top-.12+np.maximum(gap[ids]-.5, 0)*.6), y[ids]))
    # Bus shelters and the tents of the service park stand level with the verge.
    for stop in stops(road)+tents(road):
        gap = outside(q, stop)
        ids = np.flatnonzero(gap < 9)
        near = cKDTree(road[:, ::2]).query(q[ids])[1]
        away = np.linalg.norm(q[ids]-road[near, ::2], axis=1)
        top = road[near, 1]+(stop[4]-road[near, 1])*ease((away-6.9)/1.)-.07
        y[ids] = np.where(away > 6.5, np.clip(y[ids], np.minimum(top-np.maximum(gap[ids]-.7, 0)*.4, y[ids]+2), top+np.maximum(gap[ids]-.5, 0)*.7), y[ids])
    beyond, level = yard(q, road)
    ids = np.flatnonzero(beyond < 30)
    y[ids] = np.clip(y[ids], level[ids]-.26-np.maximum(beyond[ids]-1, 0)*.55, level[ids]-.26+np.maximum(beyond[ids]-.6, 0)*.85)
    return y


def blocked(q: Field, road: Field, margin: float, h: Field | None = None) -> NDArray[np.bool_]:
    """Places that must stay free of plants and rocks. With heights, tall trees below the rope go as well."""
    line = railway()
    open_air = line[~tunnels(line)][:, ::2]
    # Crowns reach out four or five metres, so trees stand farther back from the wires.
    wide = 10.5 if h is not None else margin+3
    out = cKDTree(open_air).query(q, distance_upper_bound=wide+1, workers=3)[0] < wide
    gates = np.array([line[i, ::2]+frame(line)[0][i]*way*5 for i, way in mouths(line)])
    out |= cKDTree(gates).query(q, distance_upper_bound=margin+15, workers=3)[0] < margin+14
    for pad in pads()+stops(road)+stands(road):
        out |= outside(q, pad) < margin+.8
    out |= yard(q, road)[0] < margin+.8
    if h is not None:
        a, u, size = axis()
        s = (q-a)@u
        side = np.abs((q-a)@np.array([-u[1], u[0]]))
        clear = rope(np.clip(s, 0, size), supports(h))-sample(h, q[:, 0], q[:, 1])
        out |= (s > -30) & (s < size+30) & (side < 5.5+margin) & (clear < 40)
    return out


def bare(q: Field, ground: Field, road: Field) -> NDArray[np.bool_]:
    """Track bed and paving, where no grass grows."""
    line = railway()
    near, k = cKDTree(line[:, ::2]).query(q, distance_upper_bound=3.4, workers=3)
    found = np.isfinite(near)
    out = found & (np.abs(line[np.where(found, k, 0), 1]-ground) < 3)
    gates = np.array([line[i, ::2] for i, _ in mouths(line)])
    out |= cKDTree(gates).query(q, distance_upper_bound=12, workers=3)[0] < 11.5
    for pad in pads():
        out |= outside(q, pad) < .4
    for stop in stops(road):
        out |= outside(q, stop) < .2
    # Grass stays short of the seats and the tents.
    for place in stands(road):
        out |= outside(q, place) < -2.6
    for tent in tents(road):
        out |= outside(q, tent) < .15
    return out | (yard(q, road)[0] < .3)


# Masonry viaducts between the tunnel mouths: spans of about this length.
BAY = 25.0


def piers(line: Field, h: Field) -> Field:
    """Viaduct number, distance along the line and the height at which each pier or abutment meets solid ground."""
    ports = [i for i, _ in mouths(line)]
    d, left = frame(line)
    rows = []
    for number, (a, b) in enumerate(((ports[0], ports[1]), (ports[2], ports[3]))):
        # Abutments stand where the ground comes within three metres of the arch springing.
        first, last = a*STEP+5, b*STEP-5
        bays = max(2, round((last-first)/BAY))
        for s in np.linspace(first, last, bays+1):
            k = int(round(s/STEP))
            corners = np.array([line[k, ::2]+d[k]*i+left[k]*j for i in (-3.4, 0, 3.4) for j in (-4, 0, 4)])
            rows.append((number, s, float(sample(h, *corners.T).min())-2.5))
    return np.array(rows)


# Spacing of the exact ground heights around every building site. The terrain mesh alone is too coarse for kerbs and walls.
FINE = .25
Site = tuple[float, float, Field]


def ground(pos: Field, faces: NDArray[np.int64], x: Field, z: Field) -> Field:
    """Height of the triangle mesh on a grid with the columns x and the rows z."""
    out = np.full((len(z), len(x)), np.nan)
    corners = pos[faces]
    low, high = corners[:, :, [0, 2]].min(1), corners[:, :, [0, 2]].max(1)
    for a, b, c in corners[(high[:, 0] >= x[0]) & (low[:, 0] <= x[-1]) & (high[:, 1] >= z[0]) & (low[:, 1] <= z[-1])]:
        i = slice(*np.searchsorted(x, (min(a[0], b[0], c[0])-1e-6, max(a[0], b[0], c[0])+1e-6)))
        j = slice(*np.searchsorted(z, (min(a[2], b[2], c[2])-1e-6, max(a[2], b[2], c[2])+1e-6)))
        px, pz = np.meshgrid(x[i]-a[0], z[j]-a[2])
        e, f = b-a, c-a
        area = e[0]*f[2]-e[2]*f[0]
        v, w = (px*f[2]-pz*f[0])/area, (e[0]*pz-e[2]*px)/area
        inside = (v > -1e-5) & (w > -1e-5) & (v+w < 1.00001)
        out[j, i][inside] = (a[1]+e[1]*v+f[1]*w)[inside]
    if np.isnan(out).any():
        raise ValueError('A building site reaches beyond the terrain')
    return out


def sites(road: Field, posts: Field, pos: Field, faces: NDArray[np.int64]) -> list[Site]:
    """South-west corner and finished height of the ground around every building site. pos is the mesh before the earthworks."""
    a, u, _ = axis()
    run = np.r_[0, np.cumsum(np.linalg.norm(np.diff(road[:, ::2], axis=0), axis=1))]
    boxes = [(pad[0]-pad[2]-extra, pad[0]+pad[2]+extra) for pad, extra in zip(pads(), (26, 14))]
    edge = road[(run > YARD[0, 0]-6) & (run < YARD[-1, 0]+6), ::2]
    boxes[0] = (np.minimum(boxes[0][0], edge.min(0)-3), np.maximum(boxes[0][1], edge.max(0)+3))
    boxes += [(a+u*row[0]-15, a+u*row[0]+15) for row in posts[1:-1]]
    boxes += [(court[0]-28, court[0]+28) for court in courts(road)]
    boxes += [(stop[0]-12, stop[0]+12) for stop in stops(road)+tents(road)]
    out = []
    for low, high in boxes:
        low = np.floor(low)
        nx, nz = np.ceil((high-low)/FINE).astype(int)+1
        x, z = low[0]+FINE*np.arange(nx), low[1]+FINE*np.arange(nz)
        px, pz = np.meshgrid(x, z)
        out.append((float(low[0]), float(low[1]), shape(px.ravel(), ground(pos, faces, x, z).ravel(), pz.ravel(), road, posts).reshape(nz, nx)))
    return out


def finish(folder: Path, q: Field, y: Field) -> Field:
    """Heights with the finished sites filled in, the same way as Game/Transit.h does."""
    y = y.copy()
    with (folder/'Sites.bin').open('rb') as src:
        for _ in range(int(np.fromfile(src, '<u4', 1)[0])):
            x, z = np.fromfile(src, '<f4', 2)
            nx, nz = np.fromfile(src, '<u4', 2).astype(int)
            level = np.fromfile(src, '<f4', nx*nz).reshape(nz, nx)
            ids = np.flatnonzero((q[:, 0] > x) & (q[:, 0] < x+(nx-1)*FINE) & (q[:, 1] > z) & (q[:, 1] < z+(nz-1)*FINE))
            y[ids] = map_coordinates(level, [(q[ids, 1]-z)/FINE, (q[ids, 0]-x)/FINE], order=1)
    return y


def write(folder: Path, h: Field, areas: list[Site]) -> None:
    with (folder/'Sites.bin').open('wb') as out:
        np.array([len(areas)], '<u4').tofile(out)
        for x, z, level in areas:
            np.array([x, z], '<f4').tofile(out)
            np.array(level.shape[::-1], '<u4').tofile(out)
            level.astype('<f4').tofile(out)
    line = railway()
    with (folder/'Transit.bin').open('wb') as out:
        posts = supports(h)
        a, u, size = axis()
        table = np.column_stack((a[0]+u[0]*posts[:, 0], posts[:, 1], a[1]+u[1]*posts[:, 0], posts[:, 2]))
        gates = np.array([(i*STEP, way) for i, way in mouths(line)])
        edge = np.array([YARD[:, 0], YARD[:, 1]]).T
        for block in (line, gates, piers(line, h), table, edge):
            np.array([block.size], '<u4').tofile(out)
            block.astype('<f4').tofile(out)


def report(folder: Path) -> None:
    """Heights of track and rope over the finished ground."""
    h = np.fromfile(folder/'AlpineLake.bin', '<f4', 1024**2, offset=12).reshape(1024, 1024).astype(float)
    line = railway()
    d, left = frame(line)
    turn = np.abs(np.gradient(np.unwrap(np.arctan2(d[:, 1], d[:, 0])), STEP))
    print('Railway %.0f m, tightest curve %.0f m, steepest %.1f %%' % (len(line)*STEP, 1/turn[3:-3].max(), 100*np.abs(np.diff(line[:, 1])/STEP).max()))
    gap = np.stack([line[:, 1]-sample(h, *(line[:, ::2]+left*o).T) for o in (-3, 0, 3)])
    under = tunnels(line)
    print('Highest above ground %.0f m, least cover in tunnels %.1f m' % (gap[:, ~under].max(), -gap[1, under][8:-8].max()))
    for row in piers(line, h):
        print('pier', int(row[0]), round(row[1]), 'height %.1f' % (line[int(round(row[1]/STEP)), 1]-row[2]))
    a, u, size = axis()
    posts = supports(h)
    s = np.linspace(0, size, 200)
    ground = np.max([sample(h, *(a+u*s[:, None]+np.array([-u[1], u[0]])*o).T) for o in (-5, 0, 5)], axis=0)
    clear = rope(s, posts)-ground
    print('Rope', posts.round(1).tolist(), 'length %.0f m' % np.hypot(np.diff(s), np.diff(rope(s, posts))).sum())
    print('Rope over ground every 20 m', clear[::7].round(1).tolist())


if __name__ == '__main__':
    report(Path(__file__).resolve().parents[1]/'Build/Serein')
