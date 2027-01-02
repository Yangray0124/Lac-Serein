"""The picture of a circuit that fills the screen after START and while the game changes to that circuit.

python -B Tools/poster.py Build/Serein still.jpg "MOMIJI PASS" "6.77 KM    25 CORNERS" Assets/Posters/Momiji.jpg
Take the still again whenever something in it has changed. Place of the camera, as a line of Build/shots.txt:
Momiji  deck 566.683 114.841 42.968 579.166 116.670 51.083   (SereinViewer.exe dx12 alwaysactive shots momiji)
Serein  look-day-lake.jpg of "look"
The driver of the graphics card may show a notice in the first pictures, so repeat the line a few times and use the last one.
"""
from pathlib import Path
import sys
from PIL import Image, ImageDraw, ImageFilter, ImageFont


def poster(font: Path, still: Path, title: str, below: str) -> Image.Image:
    """The still with a dark foot, and the name of the circuit on it."""
    picture = Image.open(still).convert('RGB').resize((1920, 1080), Image.Resampling.LANCZOS)
    shade = Image.new('L', picture.size, 0)
    ImageDraw.Draw(shade).rectangle((0, 790, 1920, 1080), fill=170)
    picture = Image.composite(Image.new('RGB', picture.size, (6, 10, 12)), picture, shade.filter(ImageFilter.GaussianBlur(90)))
    pen = ImageDraw.Draw(picture)
    pen.text((92, 838), title, font=ImageFont.truetype(str(font), 112), fill=(255, 255, 255))
    pen.text((98, 974), below, font=ImageFont.truetype(str(font), 40), fill=(150, 235, 205))
    return picture


if __name__ == '__main__':
    if len(sys.argv) != 6:
        raise SystemExit(__doc__)
    folder, source, name, line, target = sys.argv[1:]
    poster(Path(folder)/'Serein.ttf', Path(source), name, line).save(target, quality=88)
