"""Pictures for the display and the menu: keyboard, gamepad, dial, icons and soft shades.

Everything is drawn white at twice the size it has on a screen 1080 lines high. The game adds the colour.
Hud.txt lists the place of every picture: name, sheet, left, top, width, height in pixels of that sheet.
"""
from collections.abc import Callable
from math import cos, pi, sin
from pathlib import Path
import sys
import numpy as np
from numpy.typing import NDArray
from PIL import Image, ImageDraw, ImageFont
from scipy.ndimage import gaussian_filter

Field = NDArray[np.float64]
Draw = ImageDraw.ImageDraw
# Pixels per screen unit, extra resolution while drawing, and the free border around every picture.
SCALE, FINE, EDGE = 2, 4, 12
UNIT, GAP = 54*SCALE, 5*SCALE
INK = (10, 24, 32)


def face(size: float) -> ImageFont.FreeTypeFont:
    # The typeface of the game, written by typeface.py into the same folder.
    return ImageFont.truetype(str(Path(sys.argv[1])/'Serein.ttf'), round(size))


def white(alpha: Field) -> Image.Image:
    """White picture with the given opacity, so that edges never turn dark."""
    out = np.full((*alpha.shape, 4), 255, np.uint8)
    out[..., 3] = np.rint(np.clip(alpha, 0, 1)*255)
    return Image.fromarray(out)


def drawn(width: int, height: int, paint: Callable[[Draw, float], None]) -> Image.Image:
    """White shape painted in fourfold size. The painter gets the size of one screen unit."""
    mask = Image.new('L', (width*SCALE*FINE, height*SCALE*FINE))
    paint(ImageDraw.Draw(mask), SCALE*FINE)
    return white(np.asarray(mask.resize((width*SCALE, height*SCALE), Image.Resampling.LANCZOS), float)/255)


def box(x: Field, y: Field, cx: float, cy: float, w: float, h: float, r: float) -> Field:
    """Signed distance to a rounded box."""
    qx, qy = np.abs(x-cx)-w/2+r, np.abs(y-cy)-h/2+r
    return np.hypot(np.maximum(qx, 0), np.maximum(qy, 0))+np.minimum(np.maximum(qx, qy), 0)-r


def cover(d: Field) -> Field:
    return np.clip(.5-d, 0, 1)


def over(back: Field, front: Field) -> Field:
    """Straight-alpha layers, last axis RGBA between 0 and 1."""
    a = front[..., 3:]+back[..., 3:]*(1-front[..., 3:])
    rgb = (front[..., :3]*front[..., 3:]+back[..., :3]*back[..., 3:]*(1-front[..., 3:]))/np.maximum(a, 1e-6)
    return np.concatenate((np.where(a > 1e-6, rgb, 1), a), -1)


def layer(tone: float | Field, alpha: Field) -> Field:
    rgb = np.broadcast_to(np.asarray(tone, float), alpha.shape)
    return np.stack((rgb, rgb, rgb, alpha), -1)


def picture(field: Field) -> Image.Image:
    return Image.fromarray(np.rint(np.clip(field, 0, 1)*255).astype(np.uint8))


# Keyboard: label, name in the game, width in keys. None leaves a gap.
Row = list[tuple[str | None, str, float]]
ROWS: list[Row] = [
    [('Esc', 'ESC', 1), (None, '', 1), *((f'F{k}', f'F{k}', 1.) for k in range(1, 5)), (None, '', .5), *((f'F{k}', f'F{k}', 1.) for k in range(5, 9)), (None, '', .5),
     *((f'F{k}', f'F{k}', 1.) for k in range(9, 13)), (None, '', .25), ('Prt', 'PRT', 1), ('Scr', 'SCR', 1), ('Brk', 'BRK', 1)],
    [*((c, c, 1.) for c in '`1234567890-='), ('back', 'BACK', 2), (None, '', .25), ('Ins', 'INS', 1), ('Home', 'HOME', 1), ('PgUp', 'PGUP', 1)],
    [('Tab', 'TAB', 1.5), *((c, c, 1.) for c in 'QWERTYUIOP[]'), ('\\', 'SLASH', 1.5), (None, '', .25), ('Del', 'DEL', 1), ('End', 'END', 1), ('PgDn', 'PGDN', 1)],
    [('Caps', 'CAPS', 1.75), *((c, c, 1.) for c in "ASDFGHJKL;'"), ('Enter', 'ENTER', 2.25)],
    [('Shift', 'SHIFT', 2.25), *((c, c, 1.) for c in 'ZXCVBNM,./'), ('Shift', 'SHIFT2', 2.75), (None, '', 1.25), ('up', 'UP', 1)],
    [('Ctrl', 'CTRL', 1.25), ('Win', 'WIN', 1.25), ('Alt', 'ALT', 1.25), ('Space', 'SPACE', 6.25), ('Alt', 'ALT2', 1.25), ('Fn', 'FN', 1.25), ('Menu', 'MENU', 1.25), ('Ctrl', 'CTRL2', 1.25),
     (None, '', .25), ('left', 'LEFT', 1), ('down', 'DOWN', 1), ('right', 'RIGHT', 1)]]


def sign(size: tuple[int, int], text: str, high: float, share: float = .66) -> Field:
    """Opacity of a key label in the middle of a face of the given size."""
    w, h = size[0]*FINE, size[1]*FINE
    mask = Image.new('L', (w, h))
    draw = ImageDraw.Draw(mask)
    turn = {'left': pi, 'right': 0., 'up': -pi/2, 'down': pi/2, 'back': pi}.get(text)
    if turn is None:
        one = len(text) == 1
        draw.text((w/2, h/2), text, 255, font=face(high*FINE*(1 if one else share)), anchor='mm')
    else:
        # An arrow with a shaft.
        r = high*.40*FINE
        c, s = cos(turn), sin(turn)
        def spot(u: float, v: float) -> tuple[float, float]:
            return w/2+(u*c-v*s)*r, h/2+(u*s+v*c)*r
        wide = round(high*.105*FINE)
        draw.line([spot(-1, 0), spot(.95, 0)], 255, wide)
        draw.line([spot(.25, -.72), spot(1, 0), spot(.25, .72)], 255, wide, 'curve')
    return np.asarray(mask.resize(size, Image.Resampling.LANCZOS), float)/255


def grid(w: int, h: int) -> tuple[Field, Field]:
    y, x = np.mgrid[:h, :w]+.5
    return x, y


def lit(text: str, width: float, mini: bool = False) -> Image.Image:
    """One bright key with its side and shadow. A border of EDGE pixels surrounds it.

    A mini key goes into a line of text: its label is as large as it can be and the key only as wide as the label."""
    w, h = round(width*UNIT)-GAP, UNIT-GAP
    if mini:
        wide = 0 if len(text) == 1 or text in ('left', 'right', 'up', 'down', 'back') else face(56).getlength(text)
        w = max(h, round(wide)+44)
    x, y = grid(w+2*EDGE, h+2*EDGE)
    cx, lip = EDGE+w/2, 13
    side = box(x, y, cx, EDGE+h/2, w, h, 18)
    top = box(x, y, cx, EDGE+(h-lip)/2, w, h-lip, 17)
    shade = np.clip(1-(box(x, y, cx, EDGE+h/2+4, w-6, h-6, 18)+3)/13, 0, 1)**2
    out = layer(0, shade*.42)
    out = over(out, layer(.58, cover(side)))
    out = over(out, layer(1-.15*np.clip((y-EDGE)/h, 0, 1), cover(top)))
    label = np.zeros_like(x)
    label[EDGE:EDGE+h-lip, EDGE:EDGE+w] = sign((w, h-lip), text, *((62, 56/62) if mini else (46,)))
    ink = np.concatenate((np.broadcast_to(np.array(INK)/255, (*x.shape, 3)), label[..., None]), -1)
    return picture(over(out, ink))


def keyboard(folder: Path, notes: list[str]) -> dict[str, tuple[str, float]]:
    """All keys as glass, and their places."""
    cols = max(sum(k[2] for k in row) for row in ROWS)
    w, h = round(cols*UNIT)+2*EDGE, round((len(ROWS)+.3)*UNIT)+2*EDGE
    x, y = grid(w, h)
    alpha = np.zeros((h, w))
    keys: dict[str, tuple[str, float]] = {}
    for j, row in enumerate(ROWS):
        left = 0.
        for text, name, wide in row:
            if text is not None:
                kx, ky = EDGE+round(left*UNIT), EDGE+round((j+(.3 if j else 0))*UNIT)
                kw, kh = round(wide*UNIT)-GAP, UNIT-GAP
                part = np.s_[ky:ky+kh, kx:kx+kw]
                d = box(x[part], y[part], kx+kw/2, ky+kh/2, kw, kh, 18)
                fall = np.clip((y[part]-ky)/kh, 0, 1)
                glass = cover(d)*(.13-.05*fall)
                rim = np.clip(1-np.abs(d+1.6)/1.5, 0, 1)*(.44-.16*fall)
                alpha[part] = np.maximum(np.maximum(glass, rim), .62*sign((kw, kh), text, 40))
                notes.append(f'at.{name} keyboard {kx-EDGE} {ky-EDGE} {kw+2*EDGE} {kh+2*EDGE}')
                keys[name] = (text, wide)
            left += wide
    white(alpha).save(folder/'Keyboard.png')
    notes.append(f'keyboard keyboard 0 0 {w} {h}')
    return keys


def gamepad(folder: Path, notes: list[str]) -> None:
    """Front view of a gamepad as a line drawing, and the places of its controls."""
    w, h = 700*SCALE, 440*SCALE
    x, y = grid(w, h)
    x, y = (x-w/2)/SCALE, (y-h/2)/SCALE-6
    def soft(a: Field, b: Field, k: float) -> Field:
        t = np.clip(.5+.5*(b-a)/k, 0, 1)
        return b+(a-b)*t-k*t*(1-t)
    def capsule(ax: float, ay: float, bx: float, by: float, ra: float, rb: float) -> Field:
        t = np.clip(((x-ax)*(bx-ax)+(y-ay)*(by-ay))/((bx-ax)**2+(by-ay)**2), 0, 1)
        return np.hypot(x-ax-(bx-ax)*t, y-ay-(by-ay)*t)-ra-(rb-ra)*t
    body = box(x, y, 0, -34, 330, 176, 70)
    for way in (-1, 1):
        body = soft(body, capsule(way*150, -36, way*212, 128, 84, 38), 60)
    # The hollow between the grips.
    body = -soft(-body, box(x, y, 0, 190, 236, 220, 96), 34)
    body = gaussian_filter(body, 5*SCALE)
    line = np.zeros_like(x)
    def stroke(d: Field, wide: float, strength: float, inside: float = 0) -> None:
        nonlocal line
        line = np.maximum(line, strength*np.clip(.5+(wide/2-np.abs(d))*SCALE, 0, 1))
        line = np.maximum(line, inside*np.clip(.5-d*SCALE, 0, 1))
    for way in (-1, 1):
        # Trigger and bumper look out over the top edge.
        trigger = box(x+.10*way*(y+140), y, way*146, -142, 78, 46, 20)
        bumper = box(x, y-.20*(np.abs(x)-138)-.0009*(np.abs(x)-138)**2, way*138, -118, 128, 34, 15)
        stroke(np.maximum(trigger, -np.minimum(body, bumper)+3), 2.2, .55, .10)
        stroke(np.maximum(bumper, -body+3), 2.2, .60, .13)
    fall = np.clip((y+130)/300, 0, 1)
    line = np.maximum(line, (.15-.07*fall)*np.clip(.5-body*SCALE, 0, 1))
    stroke(body, 2.6, .80)
    spots = {'LS': (-140., -48.), 'PAD': (-72., 18.), 'RS': (72., 18.), 'Y': (140., -82.), 'X': (106., -48.), 'B': (174., -48.), 'A': (140., -14.),
             'VIEW': (-32., -52.), 'START': (32., -52.), 'LB': (-104., -119.), 'RB': (104., -119.), 'LT': (-152., -150.), 'RT': (152., -150.)}
    for name in ('LS', 'RS'):
        d = np.hypot(x-spots[name][0], y-spots[name][1])
        stroke(d-31, 2.2, .60); stroke(d-22, 2, .50, .10)
    cx, cy = spots['PAD']
    stroke(np.minimum(box(x, y, cx, cy, 20, 58, 5), box(x, y, cx, cy, 58, 20, 5)), 2.2, .60, .08)
    for name in 'YXBA':
        stroke(np.hypot(x-spots[name][0], y-spots[name][1])-16, 2.2, .60, .06)
    for name in ('VIEW', 'START'):
        stroke(np.hypot(x-spots[name][0], y-spots[name][1])-10, 2, .55, .06)
    stroke(np.hypot(x, y+92)-19, 2.2, .40, .05)
    white(line).save(folder/'Gamepad.png')
    notes.append(f'gamepad gamepad 0 0 {w} {h}')
    for name, (px, py) in spots.items():
        notes.append(f'pad.{name} gamepad {round(w/2+px*SCALE)} {round(h/2+(py+6)*SCALE)} 0 0')


def button(text: str, wide: int = 36) -> Image.Image:
    """Bright round or long gamepad button with its letter."""
    w, h = wide*SCALE, 36*SCALE
    x, y = grid(w+2*EDGE, h+2*EDGE)
    d = box(x, y, EDGE+w/2, EDGE+h/2, w, h, h/2 if wide == 36 else 22)
    out = layer(0, np.clip(1-(d+3)/13, 0, 1)**2*.40)
    out = over(out, layer(1-.16*np.clip((y-EDGE)/h, 0, 1), cover(d)))
    label = np.zeros_like(x)
    label[EDGE:EDGE+h, EDGE:EDGE+w] = sign((w, h), text, 42 if len(text) == 1 else 46)
    return picture(over(out, np.concatenate((np.broadcast_to(np.array(INK)/255, (*x.shape, 3)), label[..., None]), -1)))


def icons() -> dict[str, Image.Image]:
    """Line icons of one weight on a field of 48 units."""
    def make(paint: Callable[[Callable[..., None], Callable[..., None], Callable[..., None]], None]) -> Image.Image:
        def body(draw: Draw, s: float) -> None:
            wide = round(2.7*s)
            def line(*p: tuple[float, float], w: float = 1) -> None:
                q = [(a*s, b*s) for a, b in p]
                k = round(wide*w)
                draw.line(q, 255, k, 'curve')
                for a, b in (q[0], q[-1]):
                    draw.ellipse((a-k/2, b-k/2, a+k/2, b+k/2), 255)
            def arc(cx: float, cy: float, r: float, a: float = 0, b: float = 360, fill: bool = False, w: float = 1) -> None:
                if fill:
                    draw.ellipse(((cx-r)*s, (cy-r)*s, (cx+r)*s, (cy+r)*s), 255)
                    return
                n = max(8, int(abs(b-a)/4))
                line(*((cx+r*cos((a+(b-a)*k/n)*pi/180), cy+r*sin((a+(b-a)*k/n)*pi/180)) for k in range(n+1)), w=w)
            def fill(*p: tuple[float, float]) -> None:
                draw.polygon([(a*s, b*s) for a, b in p], 255)
            paint(line, arc, fill)
        return drawn(48, 48, body)
    out: dict[str, Image.Image] = {}
    out['resume'] = make(lambda line, arc, fill: (fill((16, 10), (39, 24), (16, 38)), line((16, 10), (39, 24), (16, 38), (16, 10))))
    out['restart'] = make(lambda line, arc, fill: (arc(24, 25, 14, -50, 232), fill((29, 5), (40, 15.5), (26, 19))))
    out['controls'] = make(lambda line, arc, fill: (line((6, 14), (42, 14), (42, 35), (6, 35), (6, 14)), line((15, 29), (33, 29)),
                                                    [arc(a, 21, 1.7, fill=True) for a in (12, 18, 24, 30, 36)]))
    out['settings'] = make(lambda line, arc, fill: [(line((7, y), (41, y)), arc(x, y, 5, fill=True)) for x, y in ((30, 12), (16, 24), (33, 36))])
    out['race'] = make(lambda line, arc, fill: (line((11, 6), (11, 43)), line((11, 8), (39, 8), (39, 28), (11, 28)),
                                                [fill((11+7*i, 8+6.7*j), (18+7*i, 8+6.7*j), (18+7*i, 14.7+6.7*j), (11+7*i, 14.7+6.7*j)) for i in range(4) for j in range(3) if (i+j) % 2 == 0]))
    out['film'] = make(lambda line, arc, fill: (arc(24, 24, 18), fill((19, 15), (34, 24), (19, 33)), line((19, 15), (34, 24), (19, 33), (19, 15))))
    out['tour'] = make(lambda line, arc, fill: (line((4, 38), (18, 13), (26, 27), (31, 19), (44, 38), (4, 38)), line((13.5, 21), (18, 25), (22, 20.5))))
    out['quit'] = make(lambda line, arc, fill: (arc(24, 26, 15, -55, 235), line((24, 7), (24, 24))))
    out['wheel'] = make(lambda line, arc, fill: (arc(24, 24, 17), arc(24, 24, 4.5, fill=True), line((8, 22), (24, 24), (40, 22)), line((24, 24), (24, 40))))
    out['line'] = make(lambda line, arc, fill: ([line((24-14, y+9), (24, y), (24+14, y+9)) for y in (6, 18, 30)]))
    out['camera'] = make(lambda line, arc, fill: (line((5, 15), (15, 15), (18, 9), (30, 9), (33, 15), (43, 15), (43, 38), (5, 38), (5, 15)), arc(24, 26, 7.5)))
    out['sound'] = make(lambda line, arc, fill: (fill((5, 18), (13, 18), (24, 8), (24, 40), (13, 30), (5, 30)), arc(24, 24, 9, -48, 48), arc(24, 24, 17, -48, 48)))
    out['display'] = make(lambda line, arc, fill: (arc(24, 31, 19, 180, 360), line((24, 31), (34, 19)), arc(24, 31, 3.5, fill=True)))
    out['weather'] = make(lambda line, arc, fill: (arc(24, 24, 8), [line((24+14*cos(k*pi/4), 24+14*sin(k*pi/4)), (24+19*cos(k*pi/4), 24+19*sin(k*pi/4))) for k in range(8)]))
    out['lamp'] = make(lambda line, arc, fill: (line((20, 10), (20, 38)), arc(20, 24, 14, 90, 270), [line((27, y), (42, y+3)) for y in (11, 19.7, 28.3, 37)]))
    out['blur'] = make(lambda line, arc, fill: (arc(32, 24, 10), [line((4+d, y), (19, y)) for y, d in ((15, 5), (24, 0), (33, 5))]))
    out['picture'] = make(lambda line, arc, fill: (line((5, 9), (43, 9), (43, 39), (5, 39), (5, 9)), line((5, 35), (17, 22), (26, 31), (32, 25), (43, 35)), arc(33, 17, 3.2, fill=True)))
    out['rate'] = make(lambda line, arc, fill: (line((5, 41), (43, 41)), line((5, 31), (14, 20), (22, 27), (32, 9), (43, 21))))
    out['window'] = make(lambda line, arc, fill: [line((24+a*18, 24+b*7), (24+a*18, 24+b*15), (24+a*9, 24+b*15)) for a in (-1, 1) for b in (-1, 1)])
    return out


def shades() -> dict[str, Image.Image]:
    """Soft shapes without any visible edge, and small marks."""
    out: dict[str, Image.Image] = {}
    x, y = grid(256, 256)
    u, v = (x-128)/128, (y-128)/128
    ease = lambda t: np.clip(t, 0, 1)**2*(3-2*np.clip(t, 0, 1))
    # A haze to put behind text: full in the middle and gone well before its border.
    out['haze'] = white(ease((1-(np.abs(u)**2.6+np.abs(v)**2.6)**(1/2.6))/.72))
    out['glow'] = white(np.exp(-(u*u+v*v)*5.2)*ease((1-np.hypot(u, v))/.3))
    # Full at the left, gone at the right.
    x, y = grid(512, 32)
    out['fade'] = white(1-ease((x-20)/480))
    x, y = grid(64, 64)
    out['dot'] = white(cover(np.hypot(x-32, y-32)-29))
    out['ring'] = white(np.clip(1.9-np.abs(np.hypot(x-32, y-32)-26)+.5, 0, 1))
    out['pill'] = white(cover(box(x, y, 32, 32, 60, 60, 20)))
    out['frame'] = white(np.clip(1.6-np.abs(box(x, y, 32, 32, 58, 58, 19))+.5, 0, 1))
    # One mark of the rev counter, narrower towards the middle of the dial.
    x, y = grid(24, 48)
    out['mark'] = white(cover(np.abs(x-12)-(8.6-.055*(y-4)))*cover(np.abs(y-24)-19))
    # Chequered ribbon that runs out to the right.
    x, y = grid(720, 48)
    out['ribbon'] = white(((np.floor(x/12)+np.floor(y/12)) % 2)*(1-ease((x-150)/560)))
    # Rim of the rev counter with a mark every thousand revolutions; the sweep is 252 degrees.
    n = 340*SCALE
    x, y = grid(n, n)
    x, y = (x-n/2)/SCALE, (y-n/2)/SCALE
    r, a = np.hypot(x, y), np.degrees(np.arctan2(x, -y))
    inside = ease((127.5-np.abs(a))/1.5)
    out['dial'] = white(np.maximum(.55*np.clip(1.2-np.abs(r-150)*SCALE+.5, 0, 1), .16*cover((np.abs(r-137)-9)*SCALE))*inside)
    return out


def mouse() -> Image.Image:
    w, h = 92*SCALE, 132*SCALE
    x, y = grid(w, h)
    d = box(x, y, w/2, h/2, 78*SCALE, 116*SCALE, 39*SCALE)/SCALE
    line = np.maximum(.12*np.clip(.5-d*SCALE, 0, 1), .8*np.clip(.5+(1.2-np.abs(d))*SCALE, 0, 1))
    for part in (np.maximum(np.abs(x-w/2), (y-h*.44)), np.maximum(np.abs(y-h*.44), 0)):
        line = np.maximum(line, .6*np.clip(.5+(1.8-np.abs(part)), 0, 1)*(d < 0))
    wheel = box(x, y, w/2, h*.25, 13*SCALE, 27*SCALE, 6.4*SCALE)
    return white(np.maximum(line*(wheel > 4), cover(wheel)))


def main(folder: Path) -> None:
    notes: list[str] = []
    keys = keyboard(folder, notes)
    gamepad(folder, notes)
    sprites: dict[str, Image.Image] = {f'key.{name}': lit(text, wide) for name, (text, wide) in keys.items()}
    sprites |= {f'mini.{name}': lit(text, wide, True) for name, (text, wide) in keys.items() if name not in ('SHIFT2', 'ALT2', 'CTRL2')}
    sprites |= {f'button.{name}': button(name) for name in 'ABXY'}
    sprites |= {f'button.{name}': button(name, 58) for name in ('LB', 'RB', 'LT', 'RT', 'LS')}
    sprites['button.START'] = button('Start', 70)
    sprites |= {f'icon.{name}': art for name, art in icons().items()}
    sprites |= shades()
    sprites['mouse'] = mouse()
    size, high = 2048, 3072
    sheet = Image.new('RGBA', (size, high), (255, 255, 255, 0))
    left, top, tall = 4, 4, 0
    for name, art in sorted(sprites.items(), key=lambda e: -e[1].height):
        if left+art.width+4 > size:
            left, top, tall = 4, top+tall+8, 0
        if top+art.height+4 > high:
            raise ValueError('The sheet is full')
        sheet.paste(art, (left, top))
        notes.append(f'{name} hud {left} {top} {art.width} {art.height}')
        left, tall = left+art.width+8, max(tall, art.height)
    sheet.save(folder/'Hud.png')
    (folder/'Hud.txt').write_text('\n'.join(notes)+'\n', encoding='ascii')
    print(f'{len(sprites)} pictures, {top+tall} of {high} lines used')


if __name__ == '__main__':
    main(Path(sys.argv[1]))
