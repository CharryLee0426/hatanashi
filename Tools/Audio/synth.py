"""Signal building blocks for the sound recipes, plus loudness and peak control. Needs numpy.

Everything works in the frequency domain or on whole arrays: there is no per-sample Python loop. Noise is made by an
inverse FFT, so a stretch of noise joins onto its own start without a step; the ambience loops depend on that.
"""
import math

import numpy as np

SR = 48000


def samples(seconds):
    return int(round(seconds * SR))


def clock(n):
    return np.arange(n) / SR


# ---- envelopes ----

def curve(n, *points):
    """Straight lines through (seconds, value) points."""
    times, values = zip(*points)
    return np.interp(clock(n), times, values)


def decay(n, tau, attack=0.0008):
    t = clock(n)
    return np.minimum(1.0, t / attack) * np.exp(-t / tau)


def bell(n, peak, rise, fall):
    """A smooth swell that is loudest at `peak` seconds, with its own width on each side."""
    t = clock(n) - peak
    return np.exp(-(t / np.where(t < 0, rise, fall)) ** 2)


# ---- noise ----

def band(f, centre, octaves):
    """Bell-shaped gain on a log-frequency axis; `octaves` is the full width at half height."""
    return np.exp(-0.5 * (np.log2(np.maximum(f, 1.0) / centre) * 2.355 / octaves) ** 2)


def noise(rng, n, centre, octaves):
    """Unit-RMS noise around one frequency. Its end joins its start."""
    spectrum = np.fft.rfft(rng.standard_normal(n)) * band(np.fft.rfftfreq(n, 1 / SR), centre, octaves)
    out = np.fft.irfft(spectrum, n)
    return out / np.sqrt(np.mean(out ** 2))


def sweep(rng, n, centre, octaves):
    """Noise whose centre frequency follows the array `centre`: the sound of air around something that speeds up."""
    size, hop = 1024, 256
    frames = n // hop + 5
    window = np.sin(np.pi * (np.arange(size) + 0.5) / size)
    starts = np.arange(frames) * hop
    f = np.fft.rfftfreq(size, 1 / SR)
    at = np.clip(starts - size // 2, 0, n - 1)
    gain = band(f[None, :], centre[at][:, None], octaves)
    gain /= np.sqrt(np.mean(gain ** 2, axis=1, keepdims=True))
    source = rng.standard_normal(frames * hop + size)
    pieces = np.fft.irfft(np.fft.rfft(source[starts[:, None] + np.arange(size)] * window) * gain, size) * window
    out = np.zeros(frames * hop + size)
    for start, piece in zip(starts, pieces):
        out[start:start + size] += piece
    out = out[size:size + n]
    return out / np.sqrt(np.mean(out ** 2))


def tilt(x, gain):
    """Applies gain(f) to a finished sound, with room at the end so nothing wraps around."""
    n = len(x) + 4096
    return np.fft.irfft(np.fft.rfft(x, n) * gain(np.fft.rfftfreq(n, 1 / SR)), n)[:len(x)]


def highpass(f, corner):
    r = (f / corner) ** 2
    return r / np.sqrt(1 + r * r)


def lowpass(f, corner):
    return 1 / np.sqrt(1 + (f / corner) ** 4)


# ---- pitched parts ----

def ring(n, freqs, amps, taus, rng=None, bend=None):
    """A struck body: a sum of decaying partials. `bend` multiplies all pitches over time."""
    t = clock(n) if bend is None else np.cumsum(bend) / SR
    out = np.zeros(n)
    for f, a, tau in zip(freqs, amps, taus):
        if f < SR * 0.45:
            out += a * decay(n, tau) * np.sin(2 * np.pi * f * t + (rng.uniform(0, 0.6) if rng is not None else 0.0))
    return out


def tone(pitch, harmonics):
    """A steady voice: `pitch` is an array in Hz, `harmonics` the strength of partials 1, 2, 3..."""
    phase = 2 * np.pi * np.cumsum(pitch) / SR
    out = np.zeros(len(pitch))
    for k, a in enumerate(harmonics, 1):
        if a:
            out += a * np.sin(k * phase) * (pitch * k < SR * 0.45)
    return out


def pluck(n, pitch, bright=0.55, tau=0.5):
    """A plucked string: high partials start weaker and die sooner."""
    k = np.arange(1, 16)
    return ring(n, pitch * k * np.sqrt(1 + 0.0004 * k * k), bright ** (k - 1), tau / k ** 0.9)


# ---- assembly ----

def add(target, seconds, part, gain=1.0, wrap=False):
    """Mixes `part` into `target`. With `wrap`, whatever runs past the end continues at the start.

    A part that is still sounding when it ends would stop with a click, so its last 4 ms fade out."""
    start = samples(seconds)
    if len(part) > 192 and np.abs(part[-24:]).max() > 1e-3 * np.abs(part).max():
        part = np.concatenate([part[:-192], part[-192:] * np.linspace(1, 0, 192)])
    if wrap:
        n = len(target)
        start %= n
        while len(part):
            room = n - start
            target[start:start + room][:len(part)] += gain * part[:room]
            part, start = part[room:], 0
    else:
        part = part[:max(0, len(target) - start)]
        target[start:start + len(part)] += gain * part
    return target


def grains(rng, n, times, pitch, spread, tau, wrap=False, rise=0.0):
    """Many tiny damped pings: grit, splinters, stalks, bubbles. `spread` is in octaves; `rise` bends the pitch up."""
    out = np.zeros(n)
    for at in times:
        length = tau * rng.uniform(0.5, 1.6)
        m = samples(length * 6)
        f = pitch * 2 ** rng.normal(0, spread)
        t = clock(m)
        ping = np.sin(2 * np.pi * f * t * (1 + rise * t / length)) * decay(m, length, 0.0003)
        add(out, at, ping, rng.exponential(1.0) * rng.choice([-1.0, 1.0]), wrap)
    return out


def drive(x, amount):
    """Soft saturation at four times the sample rate, so the new overtones do not fold back."""
    n = len(x)
    up = np.fft.irfft(np.fft.rfft(x), 4 * n) * 4
    up = np.tanh(up / max(np.max(np.abs(up)), 1e-9) * amount)
    return np.fft.irfft(np.fft.rfft(up)[:n // 2 + 1], n) / 4


# ---- level ----

def k_weight(x):
    """ITU-R BS.1770 weighting. ffmpeg measures the finished files independently."""
    n = x.shape[-1] + 9600
    z = np.exp(-2j * np.pi * np.fft.rfftfreq(n))
    shelf = (1.53512485958697 - 2.69169618940638 * z + 1.19839281085285 * z ** 2) / (1 - 1.69065929318241 * z + 0.73248077421585 * z ** 2)
    high = (1 - 2 * z + z ** 2) / (1 - 1.99004745483398 * z + 0.99007225036621 * z ** 2)
    return np.fft.irfft(np.fft.rfft(x, n) * shelf * high, n)[..., :x.shape[-1]]


def loudness(x, whole):
    """LUFS of the whole sound (loops) or of its loudest 400 ms (everything else)."""
    power = np.sum(np.atleast_2d(k_weight(x)) ** 2, axis=0)
    if whole:
        level = np.mean(power)
    else:
        window = samples(0.4)
        total = np.concatenate([np.zeros(window), np.cumsum(power), np.full(window, np.sum(power))])
        level = np.max(total[window:] - total[:-window]) / window
    return -0.691 + 10 * math.log10(max(level, 1e-12))


def true_peak(x):
    n = x.shape[-1] + 512
    up = np.fft.irfft(np.fft.rfft(x, n), 4 * n) * 4
    return 20 * math.log10(max(np.max(np.abs(up)), 1e-9))


def limit(x, ceiling_db):
    """Turns down only the few milliseconds around peaks above the ceiling. Circular, so loops stay seamless."""
    reach = 96
    loud = np.max(np.abs(np.atleast_2d(x)), axis=0)
    padded = np.concatenate([loud[-2 * reach:], loud, loud[:2 * reach]])
    peak = padded.copy()
    step = 1
    while step <= reach:                    # sliding maximum over at least `reach` samples each way
        peak[step:] = np.maximum(peak[step:], peak[:-step].copy())
        peak[:-step] = np.maximum(peak[:-step], peak[step:].copy())
        step *= 2
    gain = np.minimum(1.0, 10 ** (ceiling_db / 20) / np.maximum(peak, 1e-9))
    kernel = np.hanning(reach + 2)[1:-1]
    smooth = np.convolve(gain, kernel / kernel.sum(), "same")
    return x * smooth[2 * reach:-2 * reach]


def finish(x, lufs, loop, ceiling_db=-1.6):
    """Sets the loudness, keeps the true peak under the ceiling, and returns (sound, dB taken off by the limiter)."""
    if not loop:
        n = x.shape[-1]
        x = x * curve(n, (0, 0), (0.0004, 1), (n / SR - 0.006, 1), (n / SR, 0))
    reduced = 0.0
    for _ in range(8):
        x = x * 10 ** ((lufs - loudness(x, loop)) / 20)
        over = true_peak(x) - ceiling_db
        if over <= 0.05:
            break
        reduced = max(reduced, over)
        x = limit(x, ceiling_db - 0.1)
    return x, reduced
