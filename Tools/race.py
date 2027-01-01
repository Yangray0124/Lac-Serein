"""Racing data of the circuit: ideal line, target speed, corners, start line, small map and printed boards. Run after serein.py."""
from pathlib import Path
import sys
import numpy as np
from numpy.typing import NDArray
from PIL import Image, ImageDraw, ImageFilter, ImageFont
from scipy.interpolate import CubicSpline
from scipy.ndimage import gaussian_filter1d
from scipy.optimize import lsq_linear
from scipy.sparse import coo_matrix, vstack, eye

Field = NDArray[np.float64]
# The start straight begins behind the bridge. Metres along the centreline.
START = 332.0
SECTORS = (3560.0, 6560.0)
# How far the middle of a car may leave the centreline: 12 m of asphalt, a car two metres wide, a little kerb.
HALF = 4.35
# Same car as in Game/Drive.h. Small wings and hard tyres for a mountain road, so that the bends ask for the brakes.
MASS, GRAVITY, GRIP = 800.0, 9.81, 1.27
LIFT, DRAG = .5*1.12*2.5, .5*1.12*1.22
POWER, TOP, BRAKE = 540e3, 92.0, 40.0


# What the boards say about this circuit.
NAME, CLUB, LINE = 'LAC SEREIN', 'ALPINE GP', 'ALPINE GRAND PRIX   9.57 KM'


def frame(p: Field) -> tuple[Field, Field]:
    """Unit direction and right-hand normal of a closed line in plan."""
    d = np.roll(p, -1, 0)-np.roll(p, 1, 0)
    d /= np.linalg.norm(d, axis=1)[:, None]
    return d, np.column_stack((d[:, 1], -d[:, 0]))


def curvature(p: Field) -> Field:
    """Signed curvature of a closed line. Right turns are positive."""
    a, b = p-np.roll(p, 1, 0), np.roll(p, -1, 0)-p
    turn = np.arctan2(a[:, 1]*b[:, 0]-a[:, 0]*b[:, 1], (a*b).sum(1))
    return 2*turn/(np.linalg.norm(a, axis=1)+np.linalg.norm(b, axis=1))


def ideal(p: Field, nodes: int = 1024) -> Field:
    """Offsets from the centreline that bend the path as little as possible."""
    n = len(p)
    at = np.arange(nodes)*n//nodes
    q, side = p[at], frame(p)[1][at]
    i = np.arange(nodes)
    rows, cols, vals, goal = [], [], [], []
    for axis in (0, 1):
        for step, weight in ((-1, 1.), (0, -2.), (1, 1.)):
            k = (i+step) % nodes
            rows.append(i+axis*nodes); cols.append(k); vals.append(weight*side[k, axis])
        goal.append(-(np.roll(q[:, axis], 1)-2*q[:, axis]+np.roll(q[:, axis], -1)))
    bend = coo_matrix((np.concatenate(vals), (np.concatenate(rows), np.concatenate(cols))), shape=(2*nodes, nodes))
    # A faint pull to the middle settles the straights.
    keep = eye(nodes)*.002
    fit = lsq_linear(vstack((bend, keep)).tocsr(), np.r_[np.concatenate(goal), np.zeros(nodes)], (-HALF, HALF), tol=1e-9, max_iter=400)
    curve = CubicSpline(np.r_[at, n], np.r_[fit.x, fit.x[0]], bc_type='periodic')
    return np.clip(curve(np.arange(n)), -HALF, HALF)


def pace(p: Field, height: Field) -> tuple[Field, float]:
    """Highest speed at every point of a closed path and the lap time."""
    step = np.linalg.norm(np.roll(p, -1, 0)-p, axis=1)
    bend = np.abs(gaussian_filter1d(curvature(p), 3, mode='wrap'))
    slope = (np.roll(height, -1)-height)/step
    limit = np.minimum(TOP, np.sqrt(GRIP*GRAVITY/np.maximum(bend-GRIP*LIFT/MASS, 1e-6)))
    v = limit.copy()
    for _ in range(2):
        for i in range(-1, len(v)-1):
            grip = GRIP*(GRAVITY+LIFT*v[i]**2/MASS)
            left = np.sqrt(max(0., 1-min(1., v[i]**2*bend[i]/grip)**2))
            push = min(POWER/(MASS*max(v[i], 12)), grip*.56*left)-DRAG*v[i]**2/MASS-GRAVITY*slope[i]
            v[i+1] = min(limit[i+1], np.sqrt(max(v[i]**2+2*push*step[i], 25)))
        for i in range(len(v)-2, -2, -1):
            grip = GRIP*(GRAVITY+LIFT*v[i+1]**2/MASS)
            left = np.sqrt(max(0., 1-min(1., v[i+1]**2*bend[i+1]/grip)**2))
            stop = min(BRAKE, grip*.92*left)+DRAG*v[i+1]**2/MASS+GRAVITY*slope[i]
            v[i] = min(v[i], np.sqrt(v[i+1]**2+2*stop*step[i]))
    return v, float((step/v).sum())


def corners(p: Field, run: Field) -> Field:
    """Start, apex and end in metres, side (+1 right), radius, turned angle in degrees."""
    bend = gaussian_filter1d(curvature(p), 8, mode='wrap')
    on = np.abs(bend) > 1/420
    edge = np.flatnonzero(np.diff(np.r_[0, on.astype(int), 0]))
    rows = []
    for a, b in zip(edge[::2], edge[1::2]):
        if run[b-1]-run[a] < 50:
            continue
        m = a+int(np.abs(bend[a:b]).argmax())
        angle = np.degrees(np.abs(bend[a:b]).sum()*run[-1]/len(p))
        rows.append((run[a], run[m], run[b-1], np.sign(bend[m]), 1/abs(bend[m]), angle))
    return np.array(rows)


def plan(folder: Path, p: Field, run: Field, size: int = 640) -> tuple[float, float, float]:
    """Small map with the lake. Returns its western and southern edge and its width in metres."""
    low, high = p.min(0), p.max(0)
    span = float((high-low).max()*1.12)
    west, south = (low+high)/2-span/2
    h = np.fromfile(folder/'AlpineLake.bin', '<f4', 1024**2, offset=12).reshape(1024, 1024)
    big = size*3
    # The height field covers 5 km. Row 0 is the northern edge.
    crop = [(west+2500)/5000*1023, (2500-south-span)/5000*1023, (west+span+2500)/5000*1023, (2500-south)/5000*1023]
    water = Image.fromarray(np.where(h < -.2, 255, 0).astype(np.uint8)).transform((big, big), Image.Transform.EXTENT, crop, Image.Resampling.BILINEAR)
    water = water.filter(ImageFilter.GaussianBlur(5)).point(lambda v: 255 if v > 127 else 0)
    art = Image.new('RGBA', (big, big))
    art.paste((58, 128, 146, 120), (0, 0), water)
    draw = ImageDraw.Draw(art)
    def spot(q: Field) -> list[tuple[float, float]]:
        return [((x-west)/span*big, (1-(z-south)/span)*big) for x, z in q]
    for wide, tone in ((21, (4, 14, 20, 200)), (11.5, (244, 248, 248, 255))):
        for x, y in spot(p[::2]):
            draw.ellipse((x-wide, y-wide, x+wide, y+wide), fill=tone)
    d, right = frame(p)
    for metres, tone, wide in ((START, (154, 255, 225, 255), 18), *((s, (255, 206, 92, 255), 11) for s in SECTORS)):
        i = int(np.searchsorted(run, metres))
        reach = span*.016 if metres == START else span*.012
        draw.line(spot(np.array([p[i]-right[i]*reach, p[i]+right[i]*reach])), fill=tone, width=wide)
    art.resize((size, size), Image.Resampling.LANCZOS).save(folder/'Minimap.png')
    return float(west), float(south), span


def font(size: int, wide: bool = True) -> ImageFont.FreeTypeFont:
    for name in (('ariblk.ttf', 'arialbd.ttf') if wide else ('bahnschrift.ttf', 'arialbd.ttf')):
        path = Path('C:/Windows/Fonts')/name
        if path.exists():
            return ImageFont.truetype(str(path), size)
    raise FileNotFoundError('No bold font in C:/Windows/Fonts')


def boards(folder: Path) -> None:
    """Printed boards in one picture. Game/Raceway.h knows the same places. The sponsors are the invented ones on the car."""
    art = Image.new('RGB', (2048, 2048), (30, 34, 38))
    draw = ImageDraw.Draw(art)

    def word(box: tuple[int, int, int, int], text: str, tone: tuple[int, int, int], share: float = .56, slant: float = 0, wide: bool = True) -> None:
        """Text fitted into a box, optionally leaning forward."""
        x0, y0, x1, y1 = box
        size = int((y1-y0)*share)
        while True:
            face = font(size, wide)
            a, b, c, d = face.getbbox(text)
            if c-a < (x1-x0)*.86:
                break
            size = int(size*.94)
        mask = Image.new('L', (c-a+int((d-b)*abs(slant))+8, d-b+8))
        ImageDraw.Draw(mask).text((4-a+(int((d-b)*slant) if slant > 0 else 0), 4-b), text, 255, font=face)
        if slant:
            mask = mask.transform(mask.size, Image.Transform.AFFINE, (1, slant, 0, 0, 1, 0), Image.Resampling.BICUBIC)
        art.paste(tone, ((x0+x1-mask.width)//2, (y0+y1-mask.height)//2), mask)

    def checks(x0: int, y0: int, x1: int, y1: int, size: int) -> None:
        for j, y in enumerate(range(y0, y1, size)):
            for i, x in enumerate(range(x0, x1, size)):
                draw.rectangle((x, y, min(x+size, x1)-1, min(y+size, y1)-1), fill=(236, 236, 230) if (i+j) % 2 else (18, 20, 22))

    white, ink = (240, 240, 234), (16, 20, 26)
    looks = [('VECTOR', (16, 44, 118), white, (240, 180, 30)), ('ORBIT', (238, 238, 232), (200, 28, 30), (20, 24, 30)), ('VELOCE', (186, 22, 24), white, (250, 210, 60)),
             ('APEX', (18, 20, 24), (246, 186, 24), (246, 186, 24)), ('KINETIC', (232, 118, 16), ink, white), ('DYNAMICS', (12, 96, 82), white, (150, 236, 208)),
             (NAME, (22, 92, 140), white, (150, 214, 232)), (CLUB, (236, 236, 230), (24, 60, 104), (196, 30, 34))]
    for k, (name, back, tone, mark) in enumerate(looks):
        x, y = k % 2*1024, k//2*256
        draw.rectangle((x, y, x+1023, y+255), fill=back)
        if k in (0, 4):
            for j in range(3):
                draw.polygon([(x+40+j*52, y+216), (x+84+j*52, y+216), (x+150+j*52, y+40), (x+106+j*52, y+40)], fill=mark)
            word((x+250, y, x+1010, y+256), name, tone, .52, .22)
        elif k in (1, 5):
            draw.ellipse((x+44, y+48, x+204, y+208), outline=mark, width=22)
            draw.ellipse((x+150, y+52, x+206, y+108), fill=tone)
            word((x+220, y, x+1010, y+256), name, tone, .50)
        elif k in (3, 6, 7):
            draw.polygon([(x+36, y+206), (x+118, y+52), (x+160, y+128), (x+184, y+92), (x+244, y+206)], fill=mark)
            draw.polygon([(x+118, y+52), (x+146, y+103), (x+120, y+118), (x+92, y+101)], fill=white if k != 7 else (150, 190, 220))
            word((x+250, y, x+1014, y+256), name, tone, .50)
        else:
            draw.rectangle((x, y+206, x+1023, y+228), fill=mark)
            word((x, y-10, x+1024, y+216), name, tone, .62, .25)
    for row, text in ((1024, NAME+'   GRAND PRIX'), (1184, LINE)):
        draw.rectangle((0, row, 2047, row+159), fill=(20, 24, 30))
        checks(0, row, 240, row+160, 40)
        checks(1808, row, 2048, row+160, 40)
        word((240, row, 1808, row+160), text, white, .60)
    for x, y, text, back in ((0, 1344, 'SECTOR 1', (20, 84, 150)), (1024, 1344, 'SECTOR 2', (20, 84, 150)), (0, 1472, 'RACE CONTROL', (24, 28, 34)), (1024, 1472, 'SERVICE PARK', (24, 28, 34))):
        draw.rectangle((x, y, x+1023, y+127), fill=back)
        word((x, y, x+1024, y+128), text, white, .66)
    for k, text in enumerate(('150', '100', '50')):
        x = k*256
        draw.rectangle((x, 1600, x+255, 1941), fill=white)
        draw.rectangle((x+9, 1609, x+246, 1932), outline=(190, 24, 26), width=13)
        word((x+10, 1600, x+246, 1860), text, ink, .55, 0, False)
        for j in range(3-k):
            draw.polygon([(x+52+j*54, 1912), (x+80+j*54, 1912), (x+104+j*54, 1866), (x+76+j*54, 1866)], fill=(190, 24, 26))
    draw.rectangle((768, 1600, 1087, 1919), fill=(196, 18, 24))
    draw.rectangle((768+130, 1600+62, 768+190, 1919-62), fill=white)
    draw.rectangle((768+62, 1600+130, 1087-62, 1600+190), fill=white)
    checks(1088, 1600, 1568, 1920, 40)
    # Flag of the lake: a white summit and two waves on blue.
    draw.rectangle((1600, 1600, 2047, 1899), fill=(18, 74, 140))
    draw.polygon([(1690, 1790), (1796, 1636), (1842, 1704), (1872, 1668), (1958, 1790)], fill=white)
    draw.polygon([(1796, 1636), (1826, 1680), (1800, 1700), (1770, 1674)], fill=(150, 198, 226))
    for y in (1812, 1848):
        draw.line([(x, y+7*np.sin((x-1600)/36)) for x in range(1600, 2048, 4)], fill=white, width=13)
    # Sun, rain and dust: large pale clouds, faint runs of water and specks.
    rng = np.random.default_rng(5)
    cloud = np.asarray(Image.fromarray((rng.random((24, 24))*255).astype(np.uint8)).resize((2048, 2048), Image.Resampling.BICUBIC), float)/255-.5
    runs = np.asarray(Image.fromarray((rng.random((12, 700))*255).astype(np.uint8)).resize((2048, 2048), Image.Resampling.BICUBIC), float)/255-.5
    speck = np.asarray(Image.fromarray(((rng.random((2048, 2048)) > .9992)*255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(1.6)), float)/255
    tone = np.asarray(art, float)
    tone = tone*(.90+.10*cloud+.07*runs)[..., None]+(np.array([120, 112, 96])-tone)*(.07+.08*cloud+np.minimum(speck*3, .5))[..., None]
    Image.fromarray(np.clip(tone, 0, 255).astype(np.uint8)).save(folder/'Boards.png')


def main(folder: Path) -> None:
    road = np.fromfile(folder/'Circuit.bin', '<f4').reshape(-1, 3).astype(float)
    p = road[:, ::2]
    run = np.r_[0, np.cumsum(np.linalg.norm(np.roll(p, -1, 0)-p, axis=1))]
    offset = ideal(p)
    path = p+frame(p)[1]*offset[:, None]
    speed, lap = pace(path, road[:, 1])
    table = corners(p, run)
    if not 60 < lap < 240 or not 8 < len(table) < 40:
        raise ValueError(f'Unexpected racing data: {lap:.1f} s, {len(table)} corners')
    view = plan(folder, p, run)
    boards(folder)
    with (folder/'Race.bin').open('wb') as out:
        np.array([len(p), len(table)], '<u4').tofile(out)
        np.array([START, *SECTORS, *view], '<f4').tofile(out)
        np.column_stack((offset, speed, curvature(path))).astype('<f4').tofile(out)
        table.astype('<f4').tofile(out)
    print('Racing line %.0f m, lap %.1f s, %.0f to %.0f km/h, %d corners' % (np.linalg.norm(np.roll(path, -1, 0)-path, axis=1).sum(), lap, speed.min()*3.6, speed.max()*3.6, len(table)))
    for row in table:
        print('  %5.0f %5.0f %5.0f %s R %.0f, %.0f deg, %.0f km/h' % (*row[:3], 'R' if row[3] > 0 else 'L', row[4], row[5], speed[np.searchsorted(run, row[1])]*3.6))


if __name__ == '__main__':
    main(Path(sys.argv[1]))
