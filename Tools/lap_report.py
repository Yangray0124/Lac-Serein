"""Check and report fixed-distance laps and real-time tours."""
import sys
from pathlib import Path
import numpy as np


def read_lap(path: Path) -> tuple[np.ndarray,np.ndarray]:
    data = np.loadtxt(path, delimiter=",", skiprows=1)
    road = np.fromfile(path.parent / "Serein/Circuit.bin", "<f4").reshape(-1, 3)
    delta = np.roll(road, -1, axis=0) - road
    length = np.hypot(delta[:, 0], delta[:, 2]).sum(dtype=float)
    continuous=path.name.startswith("tour")
    if not np.isfinite(data).all() or data.ndim!=2 or data.shape[1]!=2:
        raise ValueError(f"Incomplete lap {path}")
    d, ms = data.T
    if d[0]!=0 or d[-1]<length-.05 or d[-1]>length+3 or np.any(np.diff(d)<=0):
        raise ValueError(f"Incomplete distance {path}")
    if continuous and np.diff(d).max()>2.58:
        raise ValueError("Tour missed a sample")
    if (not continuous and not np.array_equal(d, 3*np.arange(len(data)))) or np.min(ms) <= 0:
        raise ValueError(f"Invalid timings {path}")
    return d,ms


def report(path: Path) -> None:
    d,ms=read_lap(path)
    print(path, len(ms), "frames", round(1000/ms.mean(), 2), "fps",
          "ms p50/p95/p99/max", np.percentile(ms,[50,95,99,100]).round(2),
          "within 16.67ms", round(100*np.mean(ms<=1000/60),1), "%")
    print("km segments FPS", [round(float(1000/ms[(d>=i)&(d<i+1000)].mean()),1) for i in range(0,9501,1000)])


if __name__ == "__main__":
    for arg in sys.argv[1:] or ["Build/lap.csv"]:
        report(Path(arg))
