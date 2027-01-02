"""Packs the built game into one zip that runs on another computer without Python, a compiler or the sources.

Usage: python -B Tools/package.py [target.zip]. Run build.cmd and start the game once before, so that the compiled shaders go along.
"""
from pathlib import Path
import os
import sys
import zipfile

ROOT = Path(__file__).resolve().parents[1]
BUILD = ROOT/'Build'
FOLDER = 'LacSerein'
# What the program reads. Settings, lap records, pictures and films of this computer stay here.
PARTS = ['SereinViewer.exe', 'dxcompiler.dll', 'Serein', 'Momiji', 'Sky', 'Surfaces', 'Vegetation', 'shaders', 'shadercache']
# Left over from earlier versions, or sources of packed pictures.
UNUSED = {'Serein/Grass.bin', 'Serein/Sky.hdr', 'Momiji/Boughs.npz', 'Momiji/Ready.txt', 'Momiji/Relief.bin', 'Vegetation/Boughs.npz'}
PROGRAMS = ['SereinViewer.exe', 'dxcompiler.dll']
PLAY = '@echo off\r\ncd /d "%~dp0"\r\nstart "" SereinViewer.exe dx12 fullscreen{}\r\n'
NOTES = """LAC SEREIN - ALPINE GRAND PRIX

Start
  Play.cmd                  chooses the quality that suits the graphics card
  Play in low quality.cmd   the lightest quality, if the first one is slow or does not start
  Unpack the whole folder first. The first start takes a minute or two.
  Windows may warn about an unknown publisher. Choose "More info", then "Run anyway".

Needs
  Windows 10 or 11, 64 bit, and a graphics card with DirectX 12 and shader model 6.
  A processor with AVX and F16C, as in most desktop and laptop processors since 2012.
  Esc, SETTINGS, QUALITY changes between LOW, MEDIUM and HIGH. Made on an RTX 4060 Laptop.

Keys
  Enter race   W S throttle and brake   A D or arrows steer   Space drift   C camera
  V look back   R back to the road   T weather   Esc all keys, settings and the way out

Replays
  Every race, time trial and free drive is recorded by itself. REPLAYS in the menu shows the last 30 from any side and
  saves videos to your Videos folder.

Credits
  Wicked Engine by Turanszki Janos, MIT licence, see licence-WickedEngine.txt
  Engine sound: "Sports Car Accelerating/Speeding Up Fast - Exhaust" by EvanBoyerman,
  freesound.org/s/754775, CC BY 4.0 (creativecommons.org/licenses/by/4.0), cut and evened out
  All other sounds, pictures, models and people are CC0: Freesound, Poly Haven, ambientCG, MakeHuman
"""


def redistributable() -> Path:
    """The folder of the newest C++ runtime that Microsoft allows to pass on."""
    base = Path(os.environ.get('ProgramFiles(x86)', 'C:/Program Files (x86)'))/'Microsoft Visual Studio/2022'
    found = sorted(base.glob('*/VC/Redist/MSVC/*/x64/Microsoft.VC143.CRT'))
    if not found:
        raise FileNotFoundError('The C++ runtime is not installed with Visual Studio')
    return found[-1]


def files() -> dict[str, Path]:
    out: dict[str, Path] = {}
    for part in PARTS:
        path = BUILD/part
        if not path.exists():
            raise FileNotFoundError(f'Build/{part} is missing, run build.cmd and start the game once')
        for file in [path] if path.is_file() else sorted(path.rglob('*')):
            name = file.relative_to(BUILD).as_posix()
            packed_source = name.startswith('Surfaces/') and file.suffix == '.jpg'
            if file.is_file() and name not in UNUSED and not packed_source:
                out[name] = file
    # Every part of the C++ runtime that the programs ask for. One that is missing keeps the game from starting on a computer without it.
    code = b''.join((BUILD/name).read_bytes().lower() for name in PROGRAMS)
    parts = {file.name.lower(): file for file in redistributable().glob('*.dll')}
    wanted = {name for name in parts if name.encode() in code}
    for name in sorted(wanted):
        code = parts[name].read_bytes().lower()
        wanted |= {other for other in parts if other.encode() in code}
    for name in sorted(wanted):
        out[name] = parts[name]
    engine = ROOT.parent/'Engine/ThirdParty/WickedEngine'
    out['licence-WickedEngine.txt'] = engine/'LICENSE.txt'
    out['licences-of-its-parts.txt'] = engine/'third_party_software.txt'
    return out


def main(target: Path) -> None:
    content = files()
    with zipfile.ZipFile(target, 'w', zipfile.ZIP_DEFLATED, compresslevel=6) as pack:
        for name, file in content.items():
            pack.write(file, f'{FOLDER}/{name}')
        pack.writestr(f'{FOLDER}/Play.cmd', PLAY.format(''))
        pack.writestr(f'{FOLDER}/Play in low quality.cmd', PLAY.format(' low'))
        pack.writestr(f'{FOLDER}/README.txt', NOTES.replace('\n', '\r\n'))
    whole = sum(file.stat().st_size for file in content.values())
    print(f'{target}: {len(content)+3} files, {whole/1e6:.0f} MB unpacked, {target.stat().st_size/1e6:.0f} MB to download')


if __name__ == '__main__':
    main(Path(sys.argv[1]) if len(sys.argv) > 1 else BUILD/'LacSerein.zip')
