"""Draws the typeface of the game and writes it as Serein.ttf and SereinSlant.ttf.

Heavy strokes, square bowls with round corners and flat ends, made for figures that change all the time: all of them are
equally wide. Every letter is put together from a few parts, so one number changes the whole typeface. Units are thousandths
of the size, the base line is at zero.
"""
import math
import struct
import sys
from pathlib import Path

from shapely import affinity
from shapely.geometry import LinearRing, MultiPolygon, Polygon, box
from shapely.geometry.polygon import orient
from shapely.ops import unary_union

Shape = Polygon | MultiPolygon
Glyph = tuple[Shape, float]
UNITS = 1000
CAP, LOW, DEEP = 700, 520, -165        # Heights of capitals and small letters, depth of a tail.
STEM, FLAT, SLIM = 146, 122, 132       # Upright, level and slanted strokes.
WIDE, FIGURE = 520, 500                # Width of an O and of a figure.
ROUND = 178                            # Outer corner.
GAP = 44                               # Free space on each side of a straight stem.
SLANT = math.tan(math.radians(10))


def bowl(x0: float, y0: float, x1: float, y1: float, corners: tuple[float, float, float, float]) -> Polygon:
    """Rectangle with its own radius at the lower left, lower right, upper right and upper left corner."""
    points: list[tuple[float, float]] = []
    for (cx, cy, sx, sy, start), r in zip(((x0, y0, 1, 1, 180), (x1, y0, -1, 1, 270), (x1, y1, -1, -1, 0), (x0, y1, 1, -1, 90)), corners):
        if r <= 0:
            points.append((cx, cy))
            continue
        for k in range(11):
            a = math.radians(start+9*k)
            # Slightly squarer than a circle.
            c, s = math.cos(a), math.sin(a)
            p = 2/2.35
            points.append((cx+sx*r+r*math.copysign(abs(c)**p, c), cy+sy*r+r*math.copysign(abs(s)**p, s)))
    return Polygon(points)


def ring(x0: float, y0: float, x1: float, y1: float, corners: tuple[float, float, float, float] | None = None, stem: float = STEM, flat: float = FLAT) -> Shape:
    c = corners or (ROUND,)*4
    most = min(x1-x0-2*stem, y1-y0-2*flat)/2-1
    inner = tuple(min(max(r-(stem+flat)*.46, 26), most) if r > 0 else 0 for r in c)
    return bowl(x0, y0, x1, y1, c).difference(bowl(x0+stem, y0+flat, x1-stem, y1-flat, inner))


def bar(x0: float, y0: float, x1: float, y1: float, wide: float) -> Polygon:
    """Slanted stroke with level ends. x0 and x1 are the middles of the ends."""
    long = math.hypot(x1-x0, y1-y0)
    half = wide*long/abs(y1-y0)/2
    return Polygon([(x0-half, y0), (x0+half, y0), (x1+half, y1), (x1-half, y1)])


def join(*parts: Shape) -> Shape:
    return unary_union(parts)


def capitals() -> dict[str, Glyph]:
    w, h, s, t = WIDE, CAP, STEM, FLAT
    mid = (h-t)/2
    o = ring(0, 0, w, h)
    out: dict[str, Glyph] = {'O': (o, w)}
    a = 566
    legs = join(bar(82, 0, a/2-52, h, SLIM), bar(a-82, 0, a/2+52, h, SLIM))
    out['A'] = (join(legs, box(120, 132, a-120, 132+t-8)).union(box(a/2-90, h-60, a/2+90, h)), a)
    b = 510
    out['B'] = (join(ring(0, mid, b-16, h, (0, 84, 158, 0)), ring(0, 0, b, mid+t, (0, ROUND-8, 84, 0))), b)
    out['C'] = (o.difference(box(w-s-2, 236, w+1, h-236)), w-8)
    out['D'] = (ring(0, 0, w, h, (0, ROUND+20, ROUND+20, 0)), w)
    e = 430
    out['E'] = (join(box(0, 0, s, h), box(0, 0, e, t), box(0, h-t, e, h), box(0, mid, e-34, mid+t)), e)
    out['F'] = (join(box(0, 0, s, h), box(0, h-t, e-6, h), box(0, mid-24, e-40, mid-24+t)), e-14)
    out['G'] = (join(o.difference(box(w-s-2, 338, w+1, h-226)), box(w/2+6, 338-t+18, w, 356), box(w-s, 150, w, 356)), w)
    out['H'] = (join(box(0, 0, s, h), box(w-s, 0, w, h), box(0, mid, w, mid+t)), w)
    out['I'] = (box(0, 0, s, h), s)
    j = 440
    out['J'] = (join(ring(0, 0, j, h).intersection(box(0, 0, j, 218)), box(j-s, 200, j, h)), j)
    k = 540
    out['K'] = (join(box(0, 0, s, h), bar(s+30, 276, k-88, h, SLIM+8), bar(k-78, 0, 233, 356, SLIM+10)), k)
    out['L'] = (join(box(0, 0, s, h), box(0, 0, 420, t)), 414)
    m = 660
    out['M'] = (join(box(0, 0, s, h), box(m-s, 0, m, h), bar(m/2, 170, 88, h, SLIM+16), bar(m/2, 170, m-88, h, SLIM+16)).intersection(box(0, 0, m, h)), m)
    n = 550
    out['N'] = (join(box(0, 0, s, h), box(n-s, 0, n, h), Polygon([(0, h), (s+34, h), (n, 0), (n-s-34, 0)])), n)
    p = 500
    out['P'] = (join(box(0, 0, s, h), ring(0, 232, p, h, (0, ROUND-16, ROUND-16, 0))), p-6)
    out['Q'] = (join(o, bar(w-52, -64, w/2+56, 208, SLIM)), w)
    r = 514
    out['R'] = (join(box(0, 0, s, h), ring(0, 252, r-14, h, (0, ROUND-20, ROUND-20, 0)), bar(r-76, 0, r/2-14, 300, SLIM+14)), r)
    out['S'] = (snake(500, h), 500)
    out['T'] = (join(box(0, h-t, 480, h), box(240-s/2, 0, 240+s/2, h)), 480)
    out['U'] = (join(ring(0, 0, w, h).intersection(box(0, 0, w, 300)), box(0, 260, s, h), box(w-s, 260, w, h)), w)
    v = 560
    out['V'] = (join(bar(v/2-50, 0, 82, h, SLIM), bar(v/2+50, 0, v-82, h, SLIM), box(v/2-88, 0, v/2+88, 50)), v)
    x = 800
    out['W'] = (join(*(bar(a0, 0, b0, h if abs(b0-x/2) > 60 else h-90, SLIM-2) for a0, b0 in ((232, 78), (232, x/2-34), (x-232, x/2+34), (x-232, x-78)))), x)
    out['X'] = (join(bar(88, 0, 462, h, SLIM+12), bar(462, 0, 88, h, SLIM+12)), 550)
    out['Y'] = (join(bar(270-26, 250, 84, h, SLIM+6), bar(270+26, 250, 456, h, SLIM+6), box(270-s/2, 0, 270+s/2, 330)), 540)
    out['Z'] = (join(box(0, h-t, 480, h), box(0, 0, 480, t), Polygon([(0, t-1), (178, t-1), (480, h-t+1), (302, h-t+1)])), 480)
    return out


def snake(w: float, h: float, stem: float = STEM, flat: float = FLAT) -> Shape:
    """An S: the upper bowl open to the right, the lower one open to the left."""
    mid = (h-flat)/2
    r = min(ROUND-12, (mid+flat)/2)
    end = flat+h*.077
    upper = ring(8, mid, w-8, h, (r, 0, r, r), stem, flat).difference(box(w-8-stem-2, mid-1, w, h-end))
    lower = ring(0, 0, w, mid+flat, (r, r, r, 0), stem, flat).difference(box(-1, end, stem+2, mid+flat+1))
    return join(upper, lower)


def curve(a: tuple[float, float], b: tuple[float, float], c: tuple[float, float]) -> list[tuple[float, float]]:
    return [tuple((1-t)**2*p+2*t*(1-t)*q+t*t*v for p, q, v in zip(a, b, c)) for t in (k/8 for k in range(9))]


def figures() -> dict[str, Glyph]:
    w, h, s, t = FIGURE, CAP, STEM, FLAT
    mid = (h-t)/2
    six = join(ring(0, 0, w, 440, (ROUND-10,)*4), ring(0, 0, w, h, (ROUND,)*4).difference(box(s, -1, w+1, h-t)).difference(box(w-s-2, 0, w+1, h-t-46)),
               ring(0, 0, w, h).intersection(box(0, h-190, w, h)).difference(box(w-s-2, 0, w+1, h-t-46)))
    two = join(ring(0, 250, w, h).difference(box(-1, 0, w-s, h-t-56)).difference(box(w-s-1, 0, w+1, 440)),
               ring(0, 250, w, h).intersection(box(0, h-190, s+30, h)),
               Polygon([*curve((w, 446), (w, 366), (w-64, 314)), (200, t-2), (0, t-2), *curve((w-s-44, 368), (w-s, 402), (w-s, 446))]), box(0, 0, w-4, t))
    out: dict[str, Shape] = {
        '0': ring(0, 0, w, h),
        '1': join(box(202, 0, 202+s, h), Polygon([(206, h), (206, h-168), (60, h-232), (60, h-90)])),
        '2': two,
        '3': join(ring(0, mid, w-12, h, (0, 84, ROUND-10, ROUND-10)), ring(0, 0, w, mid+t, (ROUND-10, ROUND-10, 84, 0))).difference(box(-1, t+54, s+2, h-t-54)).difference(box(-1, t+54, 128, h-t-54)),
        '4': join(box(w-s-62, 0, w-62, h), box(0, 128, w, 128+t), Polygon([(0, 140), (0, 250), (w-s-150, h), (w-62, h), (w-90, h-60), (150, 236)])),
        '5': join(box(6, h-t, w-24, h), box(6, 320, 6+s-4, h), ring(0, 0, w, 442, (ROUND-10, ROUND-10, ROUND-10, 0)).difference(box(-1, t+54, s+2, 443))),
        '6': six,
        '7': join(box(0, h-t, w, h), Polygon([(w-160, h-t+1), (w, h-t+1), (258, 0), (98, 0)])),
        '8': join(ring(11, mid, w-11, h, (84, 84, ROUND-10, ROUND-10)), ring(0, 0, w, mid+t, (ROUND-10, ROUND-10, 84, 84))),
        '9': affinity.rotate(six, 180, origin=(w/2, h/2)),
    }
    return {name: (shape, w) for name, shape in out.items()}


def small() -> dict[str, Glyph]:
    w, x, s, t = 462, LOW, STEM-10, FLAT-12
    r = ROUND-22
    o = ring(0, 0, w, x, (r,)*4, s, t)
    arch = join(ring(0, 0, w, x, (0, 0, r, r), s, t).intersection(box(0, x-210, w, x)), box(0, 0, s, x), box(w-s, 0, w, x-200))
    cup = affinity.rotate(arch, 180, origin=(w/2, x/2))
    dot = box(0, CAP-104, s, CAP+18)
    tail = ring(0, DEEP, w, x, (r,)*4, s, t).intersection(box(0, DEEP, w, DEEP+t)).union(ring(0, DEEP, w, x, (r,)*4, s, t).intersection(box(w-s, DEEP, w, x)))
    out: dict[str, Glyph] = {
        'a': (join(ring(0, 0, w-16, 316, (120, 0, 0, 120), s, t-6), ring(0, 0, w-16, x, (r,)*4, s, t).intersection(box(24, x-t, w, x)), ring(0, 0, w-16, x, (0, 0, r, r), s, t).intersection(box(w-16-s, 0, w, x))), w-16),
        'b': (join(o, box(0, 0, s, CAP+18)), w), 'c': (o.difference(box(w-s-2, 184, w+1, x-184)), w-14), 'd': (join(o, box(w-s, 0, w, CAP+18)), w),
        'e': (join(o.difference(box(w-s-2, 148, w+1, 214)), box(s-2, 212, w, 212+t-14)).difference(box(w-s-2, 150, w+1, 212)), w),
        'f': (join(box(60, 0, 60+s, x+20), ring(60, 0, 360, CAP+18, (0, 0, 0, r), s, t).intersection(box(60, x-20, 330, CAP+18)).difference(box(196, x-21, 361, CAP+18-t)), box(0, x-t, 318, x)), 322),
        'g': (join(o, box(w-s, 0, w, x), tail.difference(box(-1, DEEP, 40, 0))), w), 'h': (join(arch, box(0, 0, s, CAP+18)), w),
        'i': (join(box(0, 0, s, x), dot), s), 'j': (join(box(60, -40, 60+s, x), affinity.translate(dot, 60, 0), box(-24, DEEP, 60+s-130, DEEP+t), ring(-240, DEEP, 60+s, x, (0, 130, 0, 0), s, t).intersection(box(0, DEEP, 60+s, 0))), 60+s),
        'k': (join(box(0, 0, s, CAP+18), bar(s+6, 184, 380, x, SLIM-4), bar(398, 0, 208, 268, SLIM-6)), 470), 'l': (box(0, 0, s, CAP+18), s),
        'm': (join(arch, affinity.translate(arch, w-s, 0)), 2*w-s), 'n': (arch, w), 'o': (o, w), 'p': (join(o, box(0, DEEP, s, x)), w), 'q': (join(o, box(w-s, DEEP, w, x)), w),
        'r': (join(box(0, 0, s, x), ring(0, 0, w, x, (0, 0, r, r), s, t).intersection(box(0, x-t-36, 326, x)).difference(box(s, 0, 400, x-t))), 330),
        's': (snake(430, x, s, t-8), 430), 't': (join(box(64, 170, 64+s, CAP-40), box(0, x-t, 330, x), ring(64, 0, 420, x, (r, 0, 0, 0), s, t).intersection(box(64, 0, 330, 220)).difference(box(64+s, t, 400, 400))), 330),
        'u': (cup, w), 'v': (join(bar(200, 0, 76, x, SLIM-8), bar(264, 0, w-74, x, SLIM-8), box(156, 0, 308, 40)), w),
        'w': (join(*(bar(a, 0, b, x, SLIM-14) for a, b in ((190, 70), (190, 312), (490, 368), (490, 610)))), 680),
        'x': (join(bar(78, 0, 372, x, SLIM), bar(372, 0, 78, x, SLIM)), 450),
        'y': (join(cup, box(w-s, 0, w, x), tail.difference(box(-1, DEEP, 40, 0))), w),
        'z': (join(box(0, x-t, 410, x), box(0, 0, 410, t), Polygon([(0, t-1), (168, t-1), (410, x-t+1), (242, x-t+1)])), 410),
    }
    return out


def signs() -> dict[str, Glyph]:
    s, t, d = STEM, FLAT, 142
    q = ring(0, 250, 450, CAP, None, s, t)
    hook = join(box(0, -80, s-10, CAP+60), box(0, -80, 210, -80+t), box(0, CAP+60-t, 210, CAP+60))
    return {
        '.': (box(0, 0, d, d), d), ',': (Polygon([(0, d), (d, d), (d, 20), (62, -120), (0, -120), (28, 0), (0, 0)]), d),
        ':': (join(box(0, 60, d, 60+d), box(0, 400, d, 400+d)), d), '-': (box(0, 268, 290, 268+t), 290), '+': (join(box(0, 268, 420, 268+t), box(210-t/2, 119, 210+t/2, 539)), 420),
        ';': (join(Polygon([(0, d), (d, d), (d, 20), (62, -120), (0, -120), (28, 0), (0, 0)]), box(0, 400, d, 400+d)), d), '=': (join(box(0, 170, 420, 170+t), box(0, 366, 420, 366+t)), 420),
        '[': (hook, 210), ']': (affinity.scale(hook, -1, 1, origin=(105, 0)), 210), '\\': (bar(300, -40, 66, CAP+40, SLIM-20), 366), '`': (Polygon([(0, CAP), (130, CAP), (210, CAP-150), (110, CAP-150)]), 210),
        '/': (bar(66, -40, 300, CAP+40, SLIM-20), 366), "'": (box(0, CAP-230, 118, CAP), 118), '_': (box(0, -120, 500, -30), 500),
        '!': (join(box(0, 0, d, d), Polygon([(0, CAP), (d, CAP), (d-18, 214), (18, 214)])), d),
        '?': (join(box(150, 0, 150+d, d), q.difference(box(-1, 0, 296, CAP-t-56)).difference(box(0, 0, 451, 400)), Polygon([(450, 410), (450-s, 410), (290, 372), (150, 300), (150, 206), (150+s-4, 206), (150+s-4, 262), (400, 330), (440, 372)])), 450),
        '%': (join(ring(0, 380, 270, CAP, (110,)*4, 92, 82), ring(390, 0, 660, 320, (110,)*4, 92, 82), bar(176, 0, 484, CAP, 88)), 660),
        '(': (ring(0, -80, 420, CAP+60, (200,)*4, s-10, t).intersection(box(0, -80, 218, CAP+60)), 218), ')': (affinity.scale(ring(0, -80, 420, CAP+60, (200,)*4, s-10, t).intersection(box(0, -80, 218, CAP+60)), -1, 1, origin=(109, 0)), 218),
        '\u00d7': (join(bar(70, 90, 350, 500, SLIM-10), bar(350, 90, 70, 500, SLIM-10)), 420), '\u00b7': (box(0, 279, d, 279+d), d), '\u2013': (box(0, 268, 430, 268+t), 430),
    }


# Free space left and right of a letter, as a share of GAP. Round and open sides stand closer.
SIDES: dict[str, tuple[float, float]] = {
    **dict.fromkeys('AVWXYvwxy', (.15, .15)), **dict.fromkeys('T7', (.35, .35)), **dict.fromkeys('CGOQcoeq', (.75, .75)), **dict.fromkeys('DPbp', (1, .7)),
    **dict.fromkeys('JZSzs', (.55, .65)), **dict.fromkeys('EFLKkRr', (1, .35)), **dict.fromkeys('ftj', (.35, .3)), **dict.fromkeys('adgu', (.8, 1)), 'y': (1, 1), 'B': (1, .8),
}
# Pairs that would leave a hole.
PAIRS: dict[str, int] = {'AV': -62, 'VA': -62, 'AT': -58, 'TA': -58, 'AY': -66, 'YA': -66, 'AW': -40, 'WA': -40, 'LT': -72, 'LY': -78, 'LV': -66, 'PA': -56, 'FA': -48, 'RT': -20, 'RY': -24, 'TO': -14, 'OT': -14,
                         'KO': -22, 'TJ': -50, 'To': -56, 'Te': -56, 'Ta': -56, 'rt': 8, '1.': 0, '7.': -60, 'P.': -70, 'L-': -40, 'CK': -6, 'AC': -20, 'CA': -14, 'RO': -8, 'AG': -20, 'RA': -4, 'EA': -4,
                         **{a+b: 26 for a in 'AF' for b in '0235689'}}


def contours(shape: Shape, shift: float, slant: float) -> list[list[tuple[int, int]]]:
    out: list[list[tuple[int, int]]] = []
    for part in (shape.geoms if isinstance(shape, MultiPolygon) else [shape]):
        # Outer lines run clockwise in a TrueType glyph and holes against it.
        part = orient(part.simplify(.35), -1)
        for line in (part.exterior, *part.interiors):
            points = [(round(x+shift+y*slant), round(y)) for x, y in list(line.coords)[:-1]]
            points = [p for k, p in enumerate(points) if p != points[k-1]]
            if len(points) > 2 and abs(LinearRing(points).length) > 8:
                out.append(points)
    return out


def table(rows: list[list[tuple[int, int]]]) -> bytes:
    """One glyph of straight lines."""
    if not rows:
        return b''
    xs, ys = [p[0] for r in rows for p in r], [p[1] for r in rows for p in r]
    ends, count = [], 0
    for r in rows:
        count += len(r)
        ends.append(count-1)
    data = struct.pack('>hhhhh', len(rows), min(xs), min(ys), max(xs), max(ys))+struct.pack(f'>{len(ends)}H', *ends)+struct.pack('>H', 0)+b'\x01'*count
    for values in (xs, ys):
        data += struct.pack(f'>{count}h', *(v-(values[k-1] if k else 0) for k, v in enumerate(values)))
    return data+b'\0'*(-len(data) % 4)


def build(slant: float, name: str) -> bytes:
    letters: dict[str, Glyph] = {**capitals(), **figures(), **small(), **signs()}
    order = [' ', *sorted(letters)]
    glyphs: list[bytes] = [table([[(60, 0), (60, 700), (440, 700), (440, 0)]]), b'']
    sizes: list[tuple[int, int]] = [(500, 60), (232, 0)]
    middle = -CAP/2*slant
    for letter in order[1:]:
        shape, wide = letters[letter]
        if not shape.is_valid:
            shape = shape.buffer(0)
        left, right = (GAP*v for v in SIDES.get(letter, (.62, .62) if letter.isdigit() else (1, 1)))
        rows = contours(shape, left+middle, slant)
        glyphs.append(table(rows))
        sizes.append((round(left+wide+right), min(p[0] for r in rows for p in r)))
    index = {letter: k+1 for k, letter in enumerate(order)}
    offsets, glyf = [0], b''
    for g in glyphs:
        glyf += g
        offsets.append(len(glyf))
    codes = sorted((ord(c), k) for c, k in index.items())
    runs = [(c, c, (k-c) % 65536) for c, k in codes]+[(65535, 65535, 1)]
    n = len(runs)
    power = 2**int(math.log2(n))
    cmap = struct.pack('>HHHHHH', 4, 16+8*n, 0, 2*n, 2*power, int(math.log2(power)))+struct.pack('>H', 2*n-2*power)
    cmap += struct.pack(f'>{n}H', *(r[1] for r in runs))+b'\0\0'+struct.pack(f'>{n}H', *(r[0] for r in runs))+struct.pack(f'>{n}H', *(r[2] for r in runs))+b'\0\0'*n
    pairs = sorted((index[p[0]], index[p[1]], v) for p, v in PAIRS.items())
    power = 2**int(math.log2(len(pairs)))
    kern = struct.pack('>HHHHH', 0, 1, 0, 14+6*len(pairs), 1)+struct.pack('>HHHH', len(pairs), 6*power, int(math.log2(power)), 6*(len(pairs)-power))+b''.join(struct.pack('>HHh', *p) for p in pairs)
    boxes = [struct.unpack('>hhhh', g[2:10]) for g in glyphs if g]
    around = (min(b[0] for b in boxes), min(b[1] for b in boxes), max(b[2] for b in boxes), max(b[3] for b in boxes))
    widest = max(s[0] for s in sizes)
    points = max(struct.unpack('>H', g[10+2*(struct.unpack('>h', g[:2])[0]-1):12+2*(struct.unpack('>h', g[:2])[0]-1)])[0]+1 for g in glyphs if g)
    lines = max(struct.unpack('>h', g[:2])[0] for g in glyphs if g)
    texts = [(1, 'Serein'), (2, name), (3, f'Serein {name} 1.0'), (4, f'Serein {name}'), (5, 'Version 1.0'), (6, f'Serein-{name}')]
    raw, records = b'', b''
    for key, text in texts:
        data = text.encode('utf-16-be')
        records += struct.pack('>HHHHHH', 3, 1, 0x409, key, len(data), len(raw))
        raw += data
    # Ascent and descent as in the font the layout was made with.
    up, down = 905, -212
    tables: dict[bytes, bytes] = {
        b'OS/2': struct.pack('>HhHHHhhhhhhhhhhh', 3, 560, 800, 5, 0, 650, 700, 0, 140, 650, 700, 0, 480, 50, 260, 0)+bytes(10)+struct.pack('>IIII', 1, 0, 0, 0)+b'SRN '+struct.pack('>HHHhhhHHII', 0x20 if not slant else 0x21, 32, 0x2013, up, down, 33, up, -down, 1, 0)+struct.pack('>hhHHH', LOW, CAP, 0, 32, 1),
        b'cmap': struct.pack('>HHHHI', 0, 1, 3, 1, 12)+cmap,
        b'glyf': glyf,
        b'head': struct.pack('>IIIIHHQQhhhhHHhhh', 0x10000, 0x10000, 0, 0x5F0F3CF5, 0x0B, UNITS, 0, 0, *around, 1, 8, 2, 1, 0),
        b'hhea': struct.pack('>IhhhHhhhhhhhhhhhH', 0x10000, up, down, 33, widest, 0, 0, around[2], 1, 0, 0, 0, 0, 0, 0, 0, len(glyphs)),
        b'hmtx': b''.join(struct.pack('>Hh', *s) for s in sizes),
        b'kern': kern,
        b'loca': struct.pack(f'>{len(offsets)}I', *offsets),
        b'maxp': struct.pack('>IHHHHHHHHHHHHHH', 0x10000, len(glyphs), points, lines, 0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0),
        b'name': struct.pack('>HHH', 0, len(texts), 6+12*len(texts))+records+raw,
        b'post': struct.pack('>IIhhIIIII', 0x30000, 0, -100, 60, 0, 0, 0, 0, 0),
    }
    count = len(tables)
    power = 2**int(math.log2(count))
    head = struct.pack('>IHHHH', 0x10000, count, 16*power, int(math.log2(power)), 16*(count-power))
    place = 12+16*count
    body, entries = b'', b''
    spot = 0
    for tag, data in tables.items():
        padded = data+b'\0'*(-len(data) % 4)
        total = sum(struct.unpack(f'>{len(padded)//4}I', padded)) % 2**32
        entries += tag+struct.pack('>III', total, place+len(body), len(data))
        if tag == b'head':
            spot = place+len(body)+8
        body += padded
    font = bytearray(head+entries+body)
    whole = sum(struct.unpack(f'>{len(font)//4}I', font)) % 2**32
    font[spot:spot+4] = struct.pack('>I', (0xB1B0AFBA-whole) % 2**32)
    return bytes(font)


def main(folder: Path) -> None:
    for name, slant, file in (('Bold', 0., 'Serein.ttf'), ('BoldSlant', SLANT, 'SereinSlant.ttf')):
        data = build(slant, name)
        path = folder/file
        path.write_bytes(data)
        print(path.name, len(data)//1000, 'KB')


if __name__ == '__main__':
    main(Path(sys.argv[1]))
