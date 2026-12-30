"""Pack PBR data into two RGBA resources for each terrain layer."""
from pathlib import Path
import sys
from PIL import Image

def pack(source: Path, output: Path) -> None:
    output.mkdir(parents=True, exist_ok=True)
    for base in sorted(source.glob("*-Diffuse.jpg")):
        key = base.name.removesuffix("-Diffuse.jpg")
        with Image.open(base) as color, Image.open(source / f"{key}-nor_gl.jpg") as normal, Image.open(
            source / f"{key}-arm.jpg"
        ) as arm, Image.open(source / f"{key}-Displacement.jpg") as height:
            if len({im.size for im in (color, normal, arm, height)}) != 1:
                raise ValueError(f"Mismatched layer dimensions: {key}")
            d = height.convert("L")
            albedo = Image.merge("RGBA", (*color.convert("RGB").split(), d))
            data = Image.merge("RGBA", (normal.getchannel(0), normal.getchannel(1),
                                        arm.getchannel(1), arm.getchannel(0)))
            albedo.save(output / f"{key}-ColorHeight.png", compress_level=1)
            data.save(output / f"{key}-NormalRA.png", compress_level=1)
            print(key, color.size, d.getextrema())

if __name__ == "__main__":
    pack(Path(sys.argv[1]), Path(sys.argv[2]))
