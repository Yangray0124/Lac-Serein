"""Turns the recordings of Assets/Audio into Sound.bin: engine pieces of one steady pitch and plain loops.

SND1, uint32 number of clips. Each clip: 12 bytes of name, float32 base pitch in Hz (0 for plain sounds), uint32 whole cycles,
uint32 channels, uint32 frames, then int16 frames at 44.1 kHz. The base pitch is that of one bank of a V6, three beats in
two turns. Pieces are seconds long, so nothing the ear could recognise comes back.
"""
import struct
import sys
from pathlib import Path

import numpy as np
from numpy.typing import NDArray
from scipy.io import wavfile
from scipy.ndimage import gaussian_filter1d, map_coordinates
from scipy.signal import butter, sosfiltfilt

Array = NDArray[np.float64]
RATE = 44100
# Pitch to look for around. All pieces come from one drive through the gears.
ENGINE: dict[str, float] = {'v6-080': 78, 'v6-100': 97, 'v6-104': 103.5, 'v6-120': 120, 'v6-160': 161, 'v6-200': 207, 'v6-225': 222}
LOOPS: dict[str, float] = {'wind': 1.2, 'tyre': .5, 'dirt': 1.0, 'crowd': 1.2}
SHOTS: tuple[str, ...] = ('cheer', 'crash', 'hit', 'pop')
BANDS = np.geomspace(90, 16000, 49)


def read(folder: Path, name: str) -> Array:
    rate, data = wavfile.read(folder/f'{name}.wav')
    if rate != RATE or data.dtype != np.int16:
        raise ValueError(f'{name}.wav must hold 16 bit at 44.1 kHz')
    return (data.reshape(len(data), -1)/32768).astype(np.float64)


def pitch(x: Array, hint: float) -> Array:
    """Base pitch at every sample, followed within a quarter around the hint."""
    size = 4096 if hint > 200 else 8192
    hop, bins = 256, 8*size
    wave = np.pad(x, size//2, mode='reflect')
    starts = np.arange(0, len(x), hop)
    tones = np.arange(hint*.78, hint*1.24, hint*.0025)
    order = np.arange(1, 11)
    power = np.log(np.abs(np.fft.rfft(np.stack([wave[s:s+size] for s in starts])*np.hanning(size), bins))+1e-5)
    on = (tones[:, None]*order/RATE*bins).round().astype(int)
    off = (tones[:, None]*(order-.5)/RATE*bins).round().astype(int)
    score = ((power[:, on]-power[:, off])/np.sqrt(order)).sum(2)
    # The best path through all windows. Pitch does not jump within a piece.
    cost, back = score[0].copy(), np.zeros(score.shape, int)
    move = 4*np.abs(np.arange(-4, 5))**1.0*.12
    for k in range(1, len(score)):
        near = np.stack([np.pad(cost, 4, constant_values=-1e9)[4+d:len(cost)+4+d]-move[d+4] for d in range(-4, 5)])
        back[k] = near.argmax(0)-4
        cost = near.max(0)+score[k]
    path = [int(cost.argmax())]
    for k in range(len(score)-1, 0, -1):
        path.append(int(np.clip(path[-1]+back[k, path[-1]], 0, len(tones)-1)))
    found = gaussian_filter1d(tones[np.array(path[::-1])], 2)
    return np.interp(np.arange(len(x)), starts, found)


def steady(x: Array, hint: float) -> tuple[Array, float, int]:
    """The piece with its pitch pulled straight and its loudness levelled, starting on a beat."""
    f = pitch(x, hint)
    # The rough pitch turned into exact beats through the phase of the strongest note.
    t = np.arange(len(x))/RATE
    turns = np.cumsum(f)/RATE
    best, strong = 0., np.zeros(len(x), complex)
    order = 1
    for k in (1, 2, 3, 4):
        low = butter(2, min(18., hint*.2), fs=RATE, output='sos')
        shifted = x*np.exp(-2j*np.pi*k*turns)
        tone = sosfiltfilt(low, shifted.real)+1j*sosfiltfilt(low, shifted.imag)
        if np.abs(tone).mean() > best:
            best, strong, order = float(np.abs(tone).mean()), tone, k
    turns = (turns+np.unwrap(np.angle(strong))/(2*np.pi*order))
    turns = np.maximum.accumulate(turns+t*1e-9)
    base = float((turns[-1]-turns[0])/(len(x)/RATE))
    first = np.ceil(turns[0])
    cycles = int(np.floor(turns[-1]-first))
    period = RATE/base
    want = first+np.arange(int(cycles*period))/period
    y = map_coordinates(x, [np.interp(want, turns, np.arange(len(x)))], order=5, mode='nearest')
    # Only slow changes are levelled. The quick ones are the roughness of a real engine.
    level = np.sqrt(gaussian_filter1d(y*y, RATE*.16, mode='nearest'))
    return y/np.maximum(level, level.max()*.05), base, cycles


def aligned(x: Array, base: float) -> Array:
    """Every note of the engine at the same point of its wave wherever a layer starts, and about as loud.

    Mixer.h plays the piece from three places at once. Notes that had drifted apart would cancel each other there. Only drifts
    slower than a third of a second are taken out, the quick roughness stays."""
    # The filters ring at the ends, so both ends go on with a stretch of the piece that fits to the beat.
    rest = round(np.ceil(.5*base/3)*3/base*RATE)
    whole = round(np.floor((len(x)-1)/RATE*base/3)*3/base*RATE)
    x = np.concatenate((x[whole-rest:whole], x[:whole], x[:rest]))
    t = (np.arange(len(x))-rest)/RATE
    out = x.copy()
    narrow = butter(2, min(7., base/3*.22), fs=RATE, output='sos')
    step = RATE//200
    # Three beats are two turns, after which everything comes round again. So all notes are multiples of a third of the pitch.
    for k in range(1, int(5500/(base/3))+1):
        wave = np.exp(2j*np.pi*k*base/3*t)
        shifted = x*wave.conj()
        tone = sosfiltfilt(narrow, shifted.real)+1j*sosfiltfilt(narrow, shifted.imag)
        few = tone[::step]
        slow = gaussian_filter1d(few.real, 14, mode='nearest')+1j*gaussian_filter1d(few.imag, 14, mode='nearest')
        size = np.abs(slow)
        turn = slow.conj()/np.maximum(size, 1e-9)*np.clip((size.mean()+1e-9)/np.maximum(size, 1e-9), .4, 2.5)**.6
        turn = np.interp(t, t[::step], turn.real)+1j*np.interp(t, t[::step], turn.imag)
        # Any start will do as long as it is the same everywhere. That of the middle keeps the wave as it was recorded.
        first = np.exp(1j*np.angle(slow[len(slow)//2]))
        out += 2*((tone*turn*first-tone)*wave).real
    return out[rest:rest+whole]


def colour(x: Array) -> Array:
    """Level in dB in each band."""
    power = np.abs(np.fft.rfft(x*np.hanning(len(x))))**2/len(x)
    tone = np.fft.rfftfreq(len(x), 1/RATE)
    return np.array([10*np.log10(power[(tone >= a) & (tone < b)].mean()+1e-9) if ((tone >= a) & (tone < b)).any() else np.nan for a, b in zip(BANDS[:-1], BANDS[1:])])


def tuned(x: Array, change: Array) -> Array:
    spectrum = np.fft.rfft(x)
    tone = np.fft.rfftfreq(len(x), 1/RATE)
    middle = np.sqrt(BANDS[:-1]*BANDS[1:])
    gain = 10**(np.interp(np.log(np.maximum(tone, 1)), np.log(middle), change)/20)
    # Wind on the microphone lies below everything an engine says.
    return np.fft.irfft(spectrum*gain/(1+(70/np.maximum(tone, 1))**6), len(x))


def even(x: Array) -> Array:
    """The slow swells of a crowd taken out, band by band, so that no layer of it stands out from the others."""
    out = np.zeros_like(x)
    edges = [60, 250, 700, 1600, 3500, 9000]
    for low, high in zip(edges[:-1], edges[1:]):
        band = sosfiltfilt(butter(2, (low, high), 'band', fs=RATE, output='sos'), x, axis=0)
        # In steps of ten milliseconds, or the smoothing would take minutes.
        step = RATE//100
        steps = np.add.reduceat((band*band).mean(1), np.arange(0, len(x), step))/step
        smooth = np.sqrt(gaussian_filter1d(steps[:len(x)//step], 45, mode='nearest'))
        level = np.interp(np.arange(len(x)), (np.arange(len(smooth))+.5)*step, smooth)
        out += band*(level.mean()/np.maximum(level, level.mean()*.1))[:, None]
    return out


def looped(x: Array, blend: float) -> Array:
    n = int(blend*RATE)
    ramp = np.sqrt(np.linspace(0, 1, n))[:, None]
    out = x[:-n].copy()
    out[:n] = x[:n]*ramp+x[-n:]*ramp[::-1]
    return out


def main(source: Path, target: Path) -> None:
    clips: list[tuple[str, float, int, Array]] = []
    engine = {name: steady(read(source, name)[:, 0], hint) for name, hint in ENGINE.items()}
    engine = {name: (aligned(piece, base), base, cycles//3*3) for name, (piece, base, cycles) in engine.items()}
    tones = {name: colour(piece) for name, (piece, _, _) in engine.items()}
    # Pieces with a closed throttle are darker. Their colour moves part of the way to that of the full ones.
    common = np.nanmean([tones[k] for k in ('v6-160', 'v6-200', 'v6-225')], axis=0)
    for name, (piece, base, cycles) in engine.items():
        gap = common-tones[name]
        gap = np.where(np.isnan(gap), np.nanmean(gap), gap)
        gap -= gap.mean()
        change = np.clip(gaussian_filter1d(gap, 2.2)*.5, -10, 10)
        out = tuned(piece, change)
        out *= .17/np.sqrt((out*out).mean())
        clips.append((name, base, cycles, np.clip(out, -.99, .99)[:, None]))
        print(f'{name}: {base:.1f} Hz, {cycles} cycles, {len(out)/RATE:.2f} s, colour changed by {np.abs(change).mean():.1f} dB, peak {np.abs(out).max():.2f}')
    if any(a[1] >= b[1] for a, b in zip(clips, clips[1:])):
        raise ValueError('Engine pieces must rise in pitch')
    for name, blend in LOOPS.items():
        x = read(source, name)
        x = looped(even(x) if name == 'crowd' else x, blend)
        clips.append((name, 0., 0, x*min(.17/np.sqrt((x*x).mean()), .98/np.abs(x).max())))
    for name in SHOTS:
        x = read(source, name)
        x[-4000:] *= np.linspace(1, 0, 4000)[:, None]
        clips.append((name, 0., 0, x*.95/np.abs(x).max()))
    with (target/'Sound.bin').open('wb') as out:
        out.write(b'SND1'+struct.pack('<I', len(clips)))
        for name, base, cycles, x in clips:
            out.write(name.encode().ljust(12, b'\0')+struct.pack('<fIII', base, cycles, x.shape[1], len(x)))
            out.write((x*32767).round().astype('<i2').tobytes())
    print(f'{len(clips)} clips, {(target/"Sound.bin").stat().st_size/1e6:.1f} MB')


if __name__ == '__main__':
    main(Path(sys.argv[1]), Path(sys.argv[2]))
