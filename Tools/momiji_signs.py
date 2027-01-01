"""Signs, lanterns, curtains and paper windows of the maple pass on one picture, Build/Momiji/Signs.png.

python -B Tools/momiji_signs.py Build/Momiji

The picture has 8 by 8 cells. CELLS gives column, row, width and height of every motif in cells. Game/Momiji.h uses the same numbers.
Alpha says how much of the surface shines at night. The letters are Noto Serif JP (SIL Open Font License), drawn from the font of the computer."""
from pathlib import Path
import sys
import numpy as np
from numpy.typing import NDArray
from PIL import Image, ImageDraw, ImageFilter, ImageFont
from scipy.ndimage import gaussian_filter

Field = NDArray[np.float64]
Color = tuple[float, float, float]
CELL, SIZE = 256, 2048
CELLS = {
    'lantern_white': (0, 0, 2, 1), 'lantern_red': (2, 0, 2, 1), 'lantern_maple': (4, 0, 2, 1), 'paper': (6, 0, 1, 1), 'shoji': (7, 0, 1, 1),
    'board_onsen': (0, 1, 4, 1), 'board_ryokan': (4, 1, 4, 1), 'board_soba': (0, 2, 3, 1), 'board_tea': (3, 2, 3, 1), 'board_gift': (6, 2, 2, 1),
    'up_inn': (0, 3, 1, 2), 'up_spa': (1, 3, 1, 2), 'up_tea': (2, 3, 1, 2), 'up_sake': (3, 3, 1, 2), 'up_pass': (4, 3, 1, 2), 'up_bath': (5, 3, 1, 2),
    'vending_red': (6, 3, 1, 2), 'vending_white': (7, 3, 1, 2),
    'noren_bath': (0, 5, 2, 1), 'noren_shop': (2, 5, 2, 1), 'noren_red': (4, 5, 2, 1), 'mirror': (6, 5, 1, 1), 'umbrella': (7, 5, 1, 1),
    'sign_bend': (0, 6, 1, 1), 'sign_pass': (1, 6, 1, 1), 'sign_route': (2, 6, 1, 1), 'sign_deer': (3, 6, 1, 1), 'sign_foot': (4, 6, 2, 1), 'sign_bus': (6, 6, 1, 1),
    'sign_slow': (7, 6, 1, 1), 'crest': (0, 7, 1, 1), 'grey': (1, 7, 1, 1), 'straw': (2, 7, 1, 1), 'map': (3, 7, 2, 1)}
INK, CREAM = (28, 24, 22), (238, 229, 206)


def font(size: int, weight: int = 700) -> ImageFont.FreeTypeFont:
    path = Path('C:/Windows/Fonts/NotoSerifJP-VF.ttf')
    if not path.exists():
        raise FileNotFoundError('Noto Serif JP is not installed')
    out = ImageFont.truetype(str(path), size)
    out.set_variation_by_axes([weight])
    return out


def noise(shape: tuple[int, int], sigma: tuple[float, float], seed: int) -> Field:
    v = gaussian_filter(np.random.default_rng(seed).normal(size=shape), sigma, mode='wrap')
    return v/np.abs(v).max()


def sheet(w: int, h: int, color: Color) -> Image.Image:
    return Image.new('RGB', (w, h), tuple(int(c) for c in color))


def wood(w: int, h: int, color: Color, seed: int, upright: bool = False) -> Image.Image:
    """Planed board with long grain and worn edges."""
    grain = noise((h, w), (34, 1.1) if upright else (1.1, 34), seed)*.55+noise((h, w), (90, 5) if upright else (5, 90), seed+1)*.6
    a = np.array(color, float)*(1+.30*grain[..., None])
    y, x = np.mgrid[0:h, 0:w]
    edge = np.minimum(np.minimum(x, w-1-x), np.minimum(y, h-1-y))
    a *= (.60+.40*np.clip(edge/9, 0, 1))[..., None]
    return Image.fromarray(a.clip(0, 255).astype('u1'))


def text(im: Image.Image, words: str, box: tuple[int, int, int, int], color: Color, upright: bool = False, weight: int = 800) -> None:
    """Fits the words into the box, letters side by side or below each other."""
    draw = ImageDraw.Draw(im)
    w, h = box[2]-box[0], box[3]-box[1]
    size = int(min(w, h/len(words)) if upright else min(h, w/len(words)))
    face = font(size, weight)
    for k, letter in enumerate(words):
        step = (h if upright else w)/len(words)*(k+.5)
        at = (box[0]+w/2, box[1]+step) if upright else (box[0]+step, box[1]+h/2)
        draw.text(at, letter, font=face, fill=tuple(int(c) for c in color), anchor='mm')


def leaf(size: int, color: Color) -> Image.Image:
    """Maple leaf with seven pointed lobes on a clear ground."""
    im = Image.new('L', (size*4, size*4))
    draw = ImageDraw.Draw(im)
    c = size*2.
    points = []
    for a, r in ((-145, .34), (-128, .17), (-98, .70), (-76, .26), (-50, .90), (-26, .32), (0, 1.0), (26, .32), (50, .90), (76, .26), (98, .70), (128, .17), (145, .34), (180, .10)):
        q = np.radians(a)
        points.append((c+np.sin(q)*r*size*1.8, c+size*.25-np.cos(q)*r*size*1.8))
    draw.polygon(points, fill=255)
    draw.line([(c, c+size*.3), (c+size*.12, c+size*1.55)], fill=255, width=max(3, size//10))
    mask = im.resize((size, size), Image.LANCZOS)
    out = Image.new('RGBA', (size, size), tuple(int(v) for v in color)+(0,))
    out.putalpha(mask)
    return out


def steam(im: Image.Image, x: int, y: int, size: int, color: Color) -> None:
    """The mark of hot springs: a bowl with three plumes."""
    draw = ImageDraw.Draw(im)
    c, w = tuple(int(v) for v in color), max(3, size//11)
    draw.arc((x-size//2, y-size//5, x+size//2, y+size//2), 20, 160, fill=c, width=w)
    draw.arc((x-size//2, y-size//3, x+size//2, y+size//3), 160, 200, fill=c, width=w)
    draw.arc((x-size//2, y-size//3, x+size//2, y+size//3), -20, 20, fill=c, width=w)
    for k in (-1, 0, 1):
        points = [(x+k*size*.24+size*.06*np.sin(t*6.3), y+size*.12-t*size*(.62 if k else .74)) for t in np.linspace(0, 1, 16)]
        draw.line(points, fill=c, width=w, joint='curve')


def lantern(words: str, paper: Color, ink: Color, crest: bool = False) -> tuple[Image.Image, Field]:
    """Skin of a paper lantern, once around. Thin ribs every few centimetres, writing on two sides."""
    w, h = 512, 256
    im = sheet(w, h, paper)
    for k in range(2):
        box = (k*256+54, 34, k*256+202, 222)
        if crest:
            mark = leaf(140, ink)
            im.paste(mark, (k*256+58, 58), mark)
        else:
            text(im, words, box, ink, upright=len(words) > 1)
    a = np.asarray(im, float)
    ribs = np.abs((np.arange(h)/h*15) % 1-.5)*2
    a = a*(.80+.20*np.clip(ribs*2.2, 0, 1))[:, None, None]
    glow = np.full((h, w), .95)
    for band in (slice(0, 20), slice(h-20, h)):
        a[band] = (22, 18, 16)
        glow[band] = 0
    return Image.fromarray(a.clip(0, 255).astype('u1')), glow


def paper(seed: int, grid: bool) -> Image.Image:
    w = CELL
    fibre = noise((w, w), (1.2, 1.2), seed)*.05+noise((w, w), (14, 14), seed+3)*.06
    a = np.array([236, 226, 200], float)*(1+fibre[..., None])
    im = Image.fromarray(a.clip(0, 255).astype('u1'))
    if grid:
        draw = ImageDraw.Draw(im)
        for k in range(1, 4):
            draw.rectangle((k*64-3, 0, k*64+2, w), fill=(70, 44, 26))
        for k in range(1, 6):
            draw.rectangle((0, int(k*w/6)-3, w, int(k*w/6)+2), fill=(70, 44, 26))
        draw.rectangle((0, 0, w-1, w-1), outline=(58, 36, 22), width=9)
    return im


def noren(color: Color, ink: Color, words: str, seed: int) -> Image.Image:
    """Curtain of four strips with a mark across them."""
    w, h = 512, 256
    im = sheet(w, h, color)
    if words:
        text(im, words, (96, 30, 416, 226), ink, weight=900)
    else:
        mark = leaf(190, ink)
        im.paste(mark, (161, 34), mark)
    a = np.asarray(im, float)
    thread = noise((h, w), (.6, 2.2), seed)*.10+noise((h, w), (30, 6), seed+1)*.16
    a = a*(1+thread[..., None])
    for k in range(1, 4):
        a[40:, k*128-2:k*128+2] *= .25
    return Image.fromarray(a.clip(0, 255).astype('u1'))


def vending(color: Color, seed: int) -> tuple[Image.Image, Field]:
    """Front of a drinks machine: three lit shelves of bottles, price tags, slot and the opening below."""
    rng = np.random.default_rng(seed)
    w, h = 256, 512
    im = sheet(w, h, color)
    draw = ImageDraw.Draw(im)
    glow = np.zeros((h, w))
    draw.rounded_rectangle((16, 54, 240, 330), 8, fill=(232, 236, 238))
    glow[54:330, 16:240] = .8
    for row in range(3):
        y = 60+row*90
        draw.rectangle((20, y+70, 236, y+84), fill=(196, 200, 204))
        for k in range(8):
            x = 24+k*26.6
            tone = tuple(int(v) for v in rng.choice([(196, 40, 30), (30, 90, 170), (236, 180, 40), (60, 130, 70), (120, 70, 40), (240, 240, 236), (30, 34, 40)]))
            draw.rounded_rectangle((x, y+18, x+19, y+69), 5, fill=tone)
            draw.rectangle((x+5, y+8, x+14, y+20), fill=tone)
            draw.rectangle((x, y+36, x+19, y+50), fill=tuple(min(255, int(v*.5+120)) for v in tone))
            draw.rectangle((x+2, y+74, x+17, y+80), fill=(210, 60, 40) if (k+row) % 3 else (60, 110, 190))
    draw.rounded_rectangle((170, 346, 236, 410), 6, fill=(40, 42, 46))
    draw.rectangle((184, 360, 222, 366), fill=(150, 155, 160))
    draw.ellipse((196, 378, 212, 394), fill=(120, 190, 220))
    draw.rounded_rectangle((26, 424, 230, 484), 8, fill=(34, 36, 40))
    draw.rounded_rectangle((34, 434, 222, 474), 6, fill=(74, 78, 84))
    text(im, 'つめた~い', (22, 10, 234, 48), (250, 250, 250), weight=900)
    return im, glow


def signs(out: dict[str, Image.Image]) -> None:
    def clear() -> Image.Image:
        return sheet(CELL, CELL, (58, 62, 66))
    im = clear()
    draw = ImageDraw.Draw(im)
    draw.polygon([(128, 4), (252, 128), (128, 252), (4, 128)], fill=(20, 20, 22))
    draw.polygon([(128, 12), (244, 128), (128, 244), (12, 128)], fill=(238, 184, 20))
    draw.line([(112, 196), (112, 142), (146, 112), (146, 84)], fill=(20, 20, 22), width=22, joint='curve')
    draw.polygon([(146, 48), (118, 92), (174, 92)], fill=(20, 20, 22))
    out['sign_bend'] = im
    im = clear()
    draw = ImageDraw.Draw(im)
    draw.polygon([(128, 4), (252, 128), (128, 252), (4, 128)], fill=(20, 20, 22))
    draw.polygon([(128, 12), (244, 128), (128, 244), (12, 128)], fill=(238, 184, 20))
    # A deer that leaps.
    draw.polygon([(66, 140), (92, 110), (150, 106), (168, 80), (190, 74), (196, 84), (178, 96), (166, 128), (186, 160), (176, 166), (150, 136), (104, 140), (74, 176), (64, 170), (84, 142)], fill=(20, 20, 22))
    draw.line([(180, 76), (172, 48), (160, 44)], fill=(20, 20, 22), width=6)
    draw.line([(176, 60), (190, 46)], fill=(20, 20, 22), width=6)
    out['sign_deer'] = im
    im = sheet(CELL, CELL, (18, 84, 60))
    ImageDraw.Draw(im).rectangle((8, 8, 247, 247), outline=(240, 242, 240), width=6)
    text(im, '紅葉峠', (24, 26, 232, 122), (244, 246, 244))
    text(im, '標高二二五米', (22, 140, 234, 190), (244, 246, 244), weight=600)
    out['sign_pass'] = im
    im = clear()
    draw = ImageDraw.Draw(im)
    draw.rounded_rectangle((20, 24, 236, 236), 60, fill=(240, 242, 244))
    draw.polygon([(36, 46), (220, 46), (140, 226), (116, 226)], fill=(24, 66, 160))
    text(im, '国道', (86, 58, 170, 100), (244, 246, 248))
    text(im, '271', (72, 98, 184, 164), (244, 246, 248), weight=900)
    out['sign_route'] = im
    im = clear()
    draw = ImageDraw.Draw(im)
    draw.ellipse((6, 6, 250, 250), fill=(214, 216, 214))
    draw.ellipse((14, 14, 242, 242), fill=(20, 72, 156))
    text(im, 'バス停', (38, 92, 218, 164), (244, 246, 248))
    out['sign_bus'] = im
    im = clear()
    draw = ImageDraw.Draw(im)
    draw.polygon([(6, 20), (250, 20), (128, 244)], fill=(238, 240, 240))
    draw.polygon([(20, 28), (236, 28), (128, 228)], fill=(190, 22, 20))
    text(im, '徐行', (70, 48, 186, 108), (244, 246, 248))
    out['sign_slow'] = im
    im = wood(512, 256, (150, 104, 62), 31)
    steam(im, 90, 138, 120, (240, 232, 214))
    text(im, '足湯', (184, 52, 476, 204), (240, 232, 214))
    out['sign_foot'] = im
    im = wood(512, 256, (168, 124, 80), 37)
    draw = ImageDraw.Draw(im)
    # Map for walkers: paths, stream and hills.
    draw.rectangle((26, 26, 486, 230), fill=(228, 220, 190))
    for k, (x, y, r, tone) in enumerate([(120, 70, 46, (170, 190, 130)), (220, 60, 60, (186, 150, 96)), (340, 80, 52, (196, 120, 80)), (430, 70, 40, (170, 190, 130)), (70, 170, 40, (186, 200, 140))]):
        draw.polygon([(x-r, y+r//2), (x, y-r//2), (x+r, y+r//2)], fill=tone)
    draw.line([(40, 206), (130, 180), (210, 196), (300, 160), (380, 176), (474, 130)], fill=(80, 130, 176), width=9, joint='curve')
    draw.line([(60, 120), (150, 130), (190, 160), (290, 120), (360, 140), (450, 180)], fill=(190, 50, 36), width=5, joint='curve')
    text(im, '紅葉峠案内図', (150, 196, 360, 228), INK, weight=700)
    out['map'] = im


def atlas(folder: Path) -> None:
    color = np.zeros((SIZE, SIZE, 3), 'u1')
    glow = np.zeros((SIZE, SIZE))
    out: dict[str, Image.Image] = {}
    lit: dict[str, Field | float] = {'paper': .9, 'shoji': .55, 'board_onsen': .0}
    for name, words, tone, ink, crest in (('lantern_white', '湯', (240, 232, 212), (36, 26, 22), False), ('lantern_red', '手打そば', (196, 26, 16), (24, 14, 12), False),
                                          ('lantern_maple', '', (242, 234, 214), (196, 40, 20), True)):
        out[name], lit[name] = lantern(words, tone, ink, crest)
    out['paper'], out['shoji'] = paper(5, False), paper(7, True)
    for name, words, w, tone, ink, seed in (('board_onsen', '紅葉温泉郷', 1024, (64, 40, 24), (226, 190, 96), 11), ('board_ryokan', '旅館 もみじ屋', 1024, (176, 130, 84), INK, 12),
                                            ('board_soba', '手打そば', 768, (74, 46, 28), CREAM, 13), ('board_tea', '峠の茶屋', 768, (184, 140, 92), INK, 14), ('board_gift', '御土産', 512, (70, 42, 26), CREAM, 15)):
        im = wood(w, 256, tone, seed)
        text(im, words, (44, 42, w-44, 214), ink)
        out[name] = im
    for name, words, tone, ink, seed in (('up_inn', '御宿', (236, 228, 206), INK, 21), ('up_spa', '天然温泉', (28, 40, 74), CREAM, 22), ('up_tea', '抹茶', (52, 92, 50), CREAM, 23),
                                         ('up_sake', '地酒', (70, 42, 26), CREAM, 24), ('up_pass', '紅葉峠', (182, 138, 90), INK, 25), ('up_bath', '大浴場', (120, 26, 20), CREAM, 26)):
        im = wood(256, 512, tone, seed, upright=True)
        text(im, words, (50, 34, 206, 478), ink, upright=True)
        out[name] = im
    for name, tone, seed in (('vending_red', (182, 22, 20), 3), ('vending_white', (224, 228, 232), 4)):
        out[name], lit[name] = vending(tone, seed)
    out['noren_bath'] = noren((24, 42, 92), CREAM, 'ゆ', 41)
    out['noren_shop'] = noren((96, 54, 30), CREAM, '', 42)
    out['noren_red'] = noren((150, 26, 20), CREAM, '酒処', 43)
    a = noise((256, 256), (1, 1), 51)*.02+1
    y, x = np.mgrid[0:256, 0:256]/128-1
    r = np.hypot(x, y)
    out['mirror'] = Image.fromarray((np.array([150, 166, 178])*(a*np.clip(1.15-.3*r, 0, 1))[..., None]).clip(0, 255).astype('u1'))
    # Oiled paper of a parasol: ribs run from the top of the cell (the tip) to the rim at the bottom.
    ribs = np.abs((np.arange(256)/256*8) % 1-.5)*2
    tone = np.array([168, 20, 14], float)*(.72+.28*np.clip(ribs*4, 0, 1))[None, :, None]*(1+.10*noise((256, 256), (2, 2), 52)[..., None])
    tone[236:] = (26, 20, 18)
    tone[150:164] = (226, 214, 190)
    out['umbrella'] = Image.fromarray(tone.clip(0, 255).astype('u1'))
    signs(out)
    im = wood(256, 256, (210, 184, 140), 61)
    mark = leaf(180, (176, 34, 18))
    im.paste(mark, (38, 40), mark)
    out['crest'] = im
    out['grey'] = Image.fromarray((np.array([104, 108, 110])*(1+.10*noise((256, 256), (1, 12), 62)+.08*noise((256, 256), (20, 20), 63))[..., None]).clip(0, 255).astype('u1'))
    out['straw'] = Image.fromarray((np.array([188, 160, 104])*(1+.34*noise((256, 256), (16, .8), 64))[..., None]).clip(0, 255).astype('u1'))
    if set(out) != set(CELLS):
        raise ValueError(f'Not drawn: {set(CELLS)-set(out)}')
    for name, (x, y, w, h) in CELLS.items():
        im = out[name]
        if im.size != (w*CELL, h*CELL):
            raise ValueError(f'{name} has {im.size}')
        part = slice(y*CELL, (y+h)*CELL), slice(x*CELL, (x+w)*CELL)
        color[part] = np.asarray(im)
        glow[part] = lit.get(name, 0.)
    picture = np.dstack((color, (glow*255).clip(0, 255).astype('u1')))
    Image.fromarray(picture).save(folder/'Signs.png')
    print('Signs', len(CELLS), 'motifs')


if __name__ == '__main__':
    atlas(Path(sys.argv[1]))
