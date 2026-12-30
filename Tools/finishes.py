"""Neutral maps for painted sheet, painted wood and cloth. The colour comes from the vertices, so the scans only add grain."""
from pathlib import Path
import sys
import numpy as np
from numpy.typing import NDArray
from PIL import Image

Field = NDArray[np.float64]


def read(path: Path) -> Field:
    return np.asarray(Image.open(path).convert('RGB'))/255.


def grain(path: Path, contrast: float) -> Image.Image:
    """Brightness of a scan around a linear mean of one half."""
    rgb = read(path)
    light = np.where(rgb > .04045, ((rgb+.055)/1.055)**2.4, rgb/12.92)@np.array([.2126, .7152, .0722])
    ratio = np.clip(1+(light/light.mean()-1)*contrast, .2, 1.9)
    ratio *= .5/ratio.mean()
    coded = np.where(ratio > .0031308, 1.055*ratio**(1/2.4)-.055, ratio*12.92)
    return Image.fromarray(np.repeat(np.rint(coded*255).clip(0, 255).astype('u1')[..., None], 3, 2))


def packed(rough: Path, contrast: float, mean: float, shade: Path | None = None) -> Image.Image:
    """Occlusion, roughness around the given mean and no metal."""
    r = read(rough)[..., 0]
    r = np.clip(mean+(r-r.mean())*contrast, 0, 1)
    o = read(shade)[..., 0] if shade else np.ones_like(r)
    return Image.fromarray(np.rint(np.stack((o, r, np.zeros_like(r)), 2)*255).astype('u1'))


def main(source: Path, target: Path) -> None:
    grain(source/'Metal038_Color.jpg', .8).save(target/'Sheet_Diffuse.jpg', quality=93)
    packed(source/'Metal038_Roughness.jpg', 4, .8).save(target/'Sheet_arm.jpg', quality=93)
    Image.open(source/'Metal038_NormalGL.jpg').save(target/'Sheet_nor_gl.jpg', quality=95)
    grain(source/'Fabric030_Color.jpg', .8).save(target/'Canvas_Diffuse.jpg', quality=93)
    packed(source/'Fabric030_Roughness.jpg', 1, .9, source/'Fabric030_AmbientOcclusion.jpg').save(target/'Canvas_arm.jpg', quality=93)
    Image.open(source/'Fabric030_NormalGL.jpg').save(target/'Canvas_nor_gl.jpg', quality=95)
    grain(source/'weathered_planks_Diffuse.jpg', .25).save(target/'Paint_Diffuse.jpg', quality=93)


if __name__ == '__main__':
    main(Path(sys.argv[1]), Path(sys.argv[2]))
