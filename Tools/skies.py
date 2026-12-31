"""Copy a Radiance sky with its sun disc dimmed. The scene has its own sun, so the photographed
one must not light everything a second time through reflections and ambient light."""
from pathlib import Path
import sys
import numpy as np
from numpy.typing import NDArray


def decode(data: bytes) -> NDArray[np.uint8]:
    """Read new-style run length encoded RGBE rows."""
    start = data.index(b'\n\n')+2
    end = data.index(b'\n', start)
    axis_y, height, axis_x, width = data[start:end].split()
    if not data.startswith(b'#?RADIANCE') or (axis_y, axis_x) != (b'-Y', b'+X'):
        raise ValueError('Unsupported Radiance layout')
    rows, cols = int(height), int(width)
    out = np.empty((rows, cols, 4), np.uint8)
    at = end+1
    for y in range(rows):
        if data[at:at+2] != b'\x02\x02':
            raise ValueError('Expected run length encoding')
        at += 4
        for channel in range(4):
            line = bytearray()
            while len(line) < cols:
                run = data[at]
                if run > 128:
                    line += data[at+1:at+2]*(run-128)
                    at += 2
                else:
                    line += data[at+1:at+1+run]
                    at += 1+run
            out[y, :, channel] = np.frombuffer(bytes(line), np.uint8)
    return out


def dim(source: Path, target: Path, limit: float) -> None:
    rgbe = decode(source.read_bytes())
    exponent = rgbe[..., 3].astype(int)
    peak = rgbe[..., :3].max(-1)*np.exp2(exponent-136.)
    # Everything above the limit gets the limit and keeps its hue, so the disc stays the brightest spot and has no rings.
    over = peak > limit
    level = int(np.ceil(np.log2(limit)))
    tone = rgbe[..., :3][over].astype(float)
    rgbe[..., :3][over] = np.rint(tone/tone.max(-1, keepdims=True)*limit/2.**level*255).astype(np.uint8)
    rgbe[..., 3][over] = 128+level
    target.parent.mkdir(exist_ok=True)
    with target.open('wb') as out:
        out.write(b'#?RADIANCE\nFORMAT=32-bit_rle_rgbe\n\n-Y %d +X %d\n' % rgbe.shape[:2])
        # Flat pixels are valid Radiance data. Avoid a first pixel that looks like a run header.
        if tuple(rgbe[0, 0, :2]) == (2, 2):
            rgbe[0, 0, 0] = 3
        out.write(rgbe.tobytes())
    print(target.name, 'dimmed %d pixels, peak was %.0f' % (over.sum(), peak.max()))


if __name__ == '__main__':
    dim(Path(sys.argv[1]), Path(sys.argv[2]), 28.)
