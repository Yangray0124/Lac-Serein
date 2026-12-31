"""Puts the shots of Build/film-patch.mp4 into Build/film.mp4.

SereinViewer.exe dx12 alwaysactive film patch takes only the shots numbered in Build/film-shots.txt and writes where they belong to
film-cuts.txt. Everything else comes from film.mp4, so its shots have to begin at the same times. The sound is new for the whole film.
The film before the repair stays as film-before.mp4.
"""
from __future__ import annotations

import argparse
import subprocess
from pathlib import Path
from typing import NamedTuple

FPS: int = 60
FADE: float = .72


class Piece(NamedTuple):
    """Pictures from first up to, not including, last of one of the two files."""
    fresh: bool
    first: int
    last: int


def pieces(cuts: Path) -> list[Piece]:
    rows = [line.split() for line in cuts.read_text().splitlines() if line.strip()]
    if len(rows) < 2 or rows[-1][0] != 'end':
        raise ValueError(f'{cuts} is not complete')
    marks = [(int(begin), int(taken)) for _, begin, taken in rows[:-1]]
    end = int(rows[-1][1])+1
    out: list[Piece] = []
    for (begin, taken), until in zip(marks, [m[0] for m in marks[1:]]+[end]):
        piece = Piece(taken >= 0, taken if taken >= 0 else begin, (taken if taken >= 0 else begin)+until-begin)
        if out and out[-1].fresh == piece.fresh and out[-1].last == piece.first:
            piece = Piece(piece.fresh, out.pop().first, piece.last)
        out.append(piece)
    if not any(p.fresh for p in out):
        raise ValueError('The patch holds no shots')
    return out


def pictures(film: Path) -> int:
    ask = ['ffprobe', '-v', 'error', '-select_streams', 'v', '-show_entries', 'stream=nb_frames', '-of', 'csv=p=0', str(film)]
    return int(subprocess.run(ask, capture_output=True, text=True, check=True).stdout.strip().strip(','))


def join(film: Path, patch: Path, sound: Path, parts: list[Piece], out: Path) -> None:
    command = ['ffmpeg', '-y', '-hide_banner', '-loglevel', 'error']
    graph = ''
    for i, p in enumerate(parts):
        # Half a picture early, so that rounding never loses the first one.
        command += ['-ss', f'{max(p.first-.5, 0)/FPS:.5f}', '-threads', '2', '-i', str(patch if p.fresh else film)]
        graph += f'[{i}:v]trim=end_frame={p.last-p.first},setpts=N/{FPS}/TB[v{i}];'
    graph += ''.join(f'[v{i}]' for i in range(len(parts)))+f'concat=n={len(parts)}:v=1,fps={FPS}[v]'
    length = sum(p.last-p.first for p in parts)/FPS
    command += ['-i', str(sound), '-filter_complex', graph, '-map', '[v]', '-map', f'{len(parts)}:a',
                '-af', f'afade=t=out:st={length-FADE:.3f}:d={FADE}',
                '-c:v', 'h264_nvenc', '-preset', 'p6', '-tune', 'hq', '-multipass', 'fullres', '-rc', 'vbr', '-b:v', '16M', '-maxrate', '50M', '-bufsize', '80M',
                '-pix_fmt', 'yuv420p', '-color_primaries', 'bt709', '-color_trc', 'bt709', '-colorspace', 'bt709',
                '-c:a', 'aac', '-b:a', '256k', '-shortest', '-movflags', '+faststart', str(out)]
    subprocess.run(command, check=True)


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('--folder', type=Path, default=Path('Build'))
    folder: Path = parser.parse_args().folder
    film, before, fresh = folder/'film.mp4', folder/'film-before.mp4', folder/'film-joined.mp4'
    parts = pieces(folder/'film-cuts.txt')
    # The last pictures are black, so a few may be missing.
    need = max(p.last for p in parts if not p.fresh) if any(not p.fresh for p in parts) else 0
    if pictures(film) < need-5:
        raise ValueError(f'{film} has fewer pictures than the {need} the patch expects')
    join(film, folder/'film-patch.mp4', folder/'film-sound.wav', parts, fresh)
    film.replace(before)
    fresh.replace(film)
    print(f'{film}: {sum(p.last-p.first for p in parts)/FPS:.1f} s, {sum(p.fresh for p in parts)} new pieces')


if __name__ == '__main__':
    main()
