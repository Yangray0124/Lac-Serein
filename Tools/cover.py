"""The picture that the game starts with. It shows the same car on every circuit, side by side along slanted lines, and belongs to none of them.

python -B Tools/cover.py Build/Serein left.png right.png Assets/Posters/Cover.jpg
The stills come from "film cover", with the same numbers and the word "tied" in cover.txt, so that the camera leans with the car. Two moments
with nearly the same steering, pitch and roll in cover-cars.txt fit together at the line. The folder holds the typeface of the game.
"""
from pathlib import Path
import sys
from PIL import Image, ImageDraw, ImageFont

W, H = 1920, 1080
# Extra resolution while drawing, how far a line leans over the whole height, and its width.
FINE, LEAN, LINE = 3, 173, 5
TITLE, BELOW = 'LAC SEREIN', 'LOADING'


def edge(part: float) -> tuple[float, float]:
    """Where a line begins at the top and ends at the bottom of the picture, in fine pixels."""
    return (W*part+LEAN/2)*FINE, (W*part-LEAN/2)*FINE


def drawn(part: float, line: bool) -> Image.Image:
    """Everything to the right of a line, or the line itself."""
    mask = Image.new('L', (W*FINE, H*FINE))
    pen = ImageDraw.Draw(mask)
    top, low = edge(part)
    if line:
        pen.line([(top, -9), (low, H*FINE+9)], fill=235, width=LINE*FINE)
    else:
        pen.polygon([(top, 0), (W*FINE, 0), (W*FINE, H*FINE), (low, H*FINE)], fill=255)
    return mask.resize((W, H), Image.Resampling.LANCZOS)


def main(fonts: Path, stills: list[Path], out: Path) -> None:
    views = [Image.open(f).convert('RGB').resize((W, H), Image.Resampling.LANCZOS) for f in stills]
    page = views[0]
    for k, view in enumerate(views[1:], 1):
        page.paste(view, (0, 0), drawn(k/len(views), False))
        page.paste((240, 246, 244), (0, 0, W, H), drawn(k/len(views), True))
    # The foot is darker, for the words.
    foot = Image.new('L', (1, H))
    foot.putdata([round(205*max(0., (y/H-.66)/.34)**1.25) for y in range(H)])
    page.paste((6, 12, 14), (0, 0, W, H), foot.resize((W, H)))
    pen = ImageDraw.Draw(page)
    for words, face, size, y, tone in ((TITLE, 'SereinSlant.ttf', 128, 838, (255, 255, 255)), (BELOW, 'Serein.ttf', 26, 1002, (150, 236, 208))):
        pen.text((W/2, y), words, font=ImageFont.truetype(str(fonts/face), size), fill=tone, anchor='ma')
    page.save(out, quality=93, subsampling=0)


if __name__ == '__main__':
    main(Path(sys.argv[1]), [Path(f) for f in sys.argv[2:-1]], Path(sys.argv[-1]))
