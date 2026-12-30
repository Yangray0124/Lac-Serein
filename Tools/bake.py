"""Bake Gaea build 005 into a little-endian elevation / linear RGBA grid."""
from pathlib import Path
from refine import refine
import struct
import sys
import numpy as np
from scipy.ndimage import map_coordinates
from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / "Assets/Terrain/AlpineLake"
SIZE = 1024
LAKE = 7686
SPAN = 5000.0

def backdrop(target: Path, source: np.ndarray) -> None:
    """A visual-only outer ridge. Keep the original playable square untouched."""
    side = 513
    z, x = np.mgrid[-6000:6000:513j, -6000:6000:513j]
    radius = np.maximum(abs(x), abs(z))
    rng = np.random.default_rng(2551)

    def field(cells: int) -> np.ndarray:
        samples = rng.uniform(-1, 1, (cells + 3, cells + 3))
        return map_coordinates(samples, [1+(z+6000)*cells/12000, 1+(x+6000)*cells/12000], order=3).clip(-1, 1)

    # Sample one continuous, warped footprint without repeating mirrored tiles.
    u = 511.5 + z*.074 + field(10)*43 + field(39)*10
    v = 511.5 + x*.074 + field(13)*43 + field(43)*10
    ridge = map_coordinates(source, [u, v], order=1).clip(0, 950)
    fade = np.clip((radius - 2530) / 1250, 0, 1)
    height = -40 + fade * (240 + ridge*.60 + 105*field(9) + 60*field(26) + 24*field(83) + 10*field(193))
    height += fade*(54*(.43-abs(field(92)))+26*(.45-abs(field(208)))+9*field(372))
    height = np.minimum(height, 988)
    color = np.empty((side, side, 4), dtype=np.uint8)
    # Vary the snow line with exposure and slope rather than a binary band.
    gy, gx = np.gradient(height, 12000 / (side - 1))
    slope = np.hypot(gx, gy)
    snow = np.clip((height - 590 + 48*field(31) - 95*slope) / 165, 0, 1)
    stone = np.clip((height - 225)/430 + slope*0.6, 0, 1)
    base = np.array([32, 48, 23]) + stone[..., None]*[29, 15, 40]
    color[..., :3] = np.round(base + snow[..., None]*[134, 139, 148])
    color[..., 3] = 255
    with target.open("wb") as out:
        out.write(struct.pack("<4sIf", b"ALP1", side, 12000))
        out.write(height.astype("<f4").tobytes())
        out.write(color.tobytes())

def bake() -> None:
    with Image.open(SOURCE / "HeightMap.png") as image:
        values = np.asarray(image, dtype=np.float32)
    with Image.open(SOURCE / "BaseColor.png") as image:
        rgb = np.asarray(image.convert("RGB"), dtype=np.float32) / 255
    if values.shape != (SIZE, SIZE) or rgb.shape != (SIZE, SIZE, 3) or values.max() != 24711:
        raise ValueError("Expected the original Gaea 20250724 build 005 grid")
    # The two lowest plateaus are water baked into the Gaea colour map.
    # Recess only submerged samples so waves cannot intersect the flat lake bed.
    wet = values <= LAKE
    h = (values - LAKE) * (1000.0 / (float(values.max()) - LAKE))
    # Ease the edge of the submerged shelf without changing land elevations.
    mask = np.pad(wet.astype(np.float32), 1, mode="edge")
    coverage = sum(mask[j:j+SIZE, i:i+SIZE] for j in range(3) for i in range(3)) / 9
    h[wet] = -0.4 - 4.0 * coverage[wet] ** 4
    h[values == values.max()] = 1000.0
    linear = np.where(rgb <= 0.04045, rgb / 12.92, ((rgb + 0.055) / 1.055) ** 2.4)
    linear[wet] = [0.035, 0.16, 0.17]
    rgba = np.full((SIZE, SIZE, 4), 255, dtype=np.uint8)
    rgba[:, :, :3] = np.round(linear * 255)
    target = Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / "Build/AlpineLake.bin"
    target.parent.mkdir(exist_ok=True)
    with target.open("wb") as output:
        output.write(struct.pack("<4sIf", b"ALP1", SIZE, SPAN))
        output.write(h.astype("<f4").tobytes())
        output.write(rgba.tobytes())
    refine(target.with_name("Land.tri"), h, rgba, SPAN)
    backdrop(target.with_name("Ridges.bin"), h)
    print(f"{target.name}: {SIZE} x {SIZE}, {SPAN} m, summit {h.max()} m, {wet.sum()} water samples")

if __name__ == "__main__":
    bake()



