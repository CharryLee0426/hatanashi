"""The music of chapter 2, computed like every other sound. recipes.py registers it.

There is no drum, no clapper, no whistle and nothing that hisses or cracks in here: in this game those mean that a blow, a lane or a
shot is coming. What is left is a plucked lute, a zither, a bamboo flute and a low string.

MusGensai lies on the round of his guns, tick for tick: 78 ticks the lanes are lit, 20 the row fires, 22 smoke, three counts of 70.
Those are 24 pulses of nearly the same length (6 of 13 ticks, 3 of 14, 15 of 14), so the round can be felt as a bar. During the
volley the music holds its breath: the guns are the loudest beat of it. The engine starts it together with a round and
brings it back when the two drift apart, see UHataFxSound::Music.
"""
import numpy as np

from recipes import near, recipe, snap
from synth import SR, add, clock, curve, highpass, lowpass, noise, ring, samples, tilt, tone

TICK = 1 / 60
ROUND = dict(ignite=78, volley=20, smoke=22, count=70)        # DESIGN.md 4.1; check_audio.py compares it with the data of the boss
ROUND_TICKS = ROUND["ignite"] + ROUND["volley"] + ROUND["smoke"] + 3 * ROUND["count"]
ROUNDS = 12
A4 = 440.0


def hertz(note):
    """Semitones above or below A4."""
    return A4 * 2 ** (note / 12)


# Semitones from A4. The scale of all three pieces is D E-flat G A B-flat: the half steps give it its weight.
D2, EB2, G2, A2, BB2, D3, EB3, G3, A3, BB3, D4, EB4, G4, A4_, BB4, D5, EB5, G5 = (
    -31, -30, -26, -24, -23, -19, -18, -14, -12, -11, -7, -6, -2, 0, 1, 5, 6, 10)


# ---- Instruments ----

def lute(rng, note, seconds, force=1.0):
    """A biwa: a big plectrum strikes string and wood, and the string buzzes against its broad fret."""
    f, n = hertz(note) * near(rng, 0.004), samples(seconds)
    t, k = clock(n), np.arange(1, 23)
    slack = 1 + 0.010 * force * np.exp(-t / 0.05)                              # a hard stroke pulls the pitch up for a moment
    x = ring(n, f * k * np.sqrt(1 + 0.00025 * k * k), 0.80 ** (k - 1) * np.abs(np.sin(np.pi * k * 0.13)), 0.95 / k ** 0.75, rng, slack)
    buzz = ring(n, f * k * 1.0007, (k / 9.0) ** 1.5 * 0.86 ** k, 0.42 / k ** 0.35, rng, slack) * curve(n, (0, 0), (0.05, 1), (seconds, 0.7))
    x = x + 0.75 * force * buzz
    add(x, 0, ring(samples(0.09), np.array([330, 610, 1020]) * near(rng, 0.05), (1, 0.6, 0.3), (0.012, 0.009, 0.005), rng), 0.16 * force)
    return tilt(x, lambda g: lowpass(g, 2400 + 1600 * force)) * force


def zither(rng, note, seconds, force=1.0, bend=0.0):
    """A koto: clear, and the left hand may press the string after the stroke (`bend` in semitones)."""
    f, n = hertz(note) * near(rng, 0.003), samples(seconds)
    k = np.arange(1, 14)
    press = 2 ** (bend / 12 * curve(n, (0, 0), (0.16, 0), (0.30, 1), (0.62, 1), (0.85, 0.25), (seconds, 0)))
    x = ring(n, f * k * np.sqrt(1 + 0.0002 * k * k), 0.56 ** (k - 1), 1.25 / k ** 0.85, rng, press)
    return tilt(x, lambda g: lowpass(g, 4200)) * force


def flute(rng, notes, force=1.0):
    """A shakuhachi. `notes`: (semitones, seconds, ornament) sung on one breath. '^' slides up into the note, 'v' lets it sink, '~' shakes it."""
    total = sum(length for _, length, _ in notes)
    n = samples(total + 0.35)
    t, pitch, shake, breath = clock(n), np.zeros(n), np.zeros(n), np.zeros(n)
    at, before = 0.0, None
    for note, length, ornament in notes:
        inside = (t >= at) & (t < at + length)
        s = t[inside] - at
        way = np.full(s.shape, float(note))
        if before is not None:
            way += (before - note) * np.exp(-s / 0.035)
        elif "^" in ornament:
            way -= 1.4 * np.exp(-s / 0.09)
        if "v" in ornament:
            way -= 1.1 * np.clip((s - 0.62 * length) / (0.38 * length), 0, 1) ** 1.6
        pitch[inside] = way
        shake[inside] = np.clip((s - 0.45) / 0.9, 0, 1) * (1.0 if "~" in ornament else 0.35)
        breath[inside] = 0.72 + 0.28 * np.sin(np.pi * np.clip(s / length, 0, 1)) ** 0.7
        at, before = at + length, note
    pitch[t >= at] = pitch[t < at][-1]
    breath[t >= at] = breath[t < at][-1]
    breath *= curve(n, (0, 0), (0.09, 0.75), (0.22, 1), (total - 0.15, 0.85), (total + 0.3, 0), (total + 0.35, 0))
    wave = np.sin(2 * np.pi * np.cumsum(4.4 + 0.5 * np.sin(2 * np.pi * 0.21 * t)) / SR)
    f = A4 * 2 ** ((pitch + 0.30 * shake * wave + 0.05 * noise(rng, n, 3, 2)) / 12)
    x = tone(f, (1, 0.33, 0.20, 0.06, 0.04)) * (1 + 0.22 * shake * wave)
    air = noise(rng, n, 1500, 1.7)                                             # breath beside the tone, strongest where it begins
    x += air * (0.10 + 0.30 * curve(n, (0, 1), (0.16, 0.25), (total, 0.12)))
    return tilt(x * breath, lambda g: lowpass(g, 3300)) * force


def low_string(rng, notes, force=1.0):
    """A bowed string far down. `notes`: (semitones, seconds). It breathes, it has no attack."""
    total = sum(length for _, length in notes)
    n = samples(total)
    pitch, at = np.zeros(n), 0.0
    for note, length in notes:
        a, b = samples(at), min(n, samples(at + length))
        pitch[a:b] = note
        at += length
    glide = np.hanning(samples(0.12))
    pitch = np.convolve(np.pad(pitch, len(glide), "edge"), glide / glide.sum(), "same")[len(glide):-len(glide)]
    f = A4 * 2 ** ((pitch + 0.04 * noise(rng, n, 5, 1.5)) / 12)
    x = sum(tone(f * detune, [1 / k ** 1.15 for k in range(1, 15)]) for detune in (1.0, 1.0035))
    x += 0.35 * noise(rng, n, 700, 1.6)
    return tilt(x, lambda g: lowpass(g, 900)) * force


# ---- The page ----

class Page:
    """Two ears and a room. Whatever rings past the end goes on at the beginning, so the piece repeats without a seam."""

    def __init__(self, rng, seconds, room):
        self.rng, self.n, self.room = rng, samples(seconds), room
        self.dry, self.wet = np.zeros((2, self.n)), np.zeros((2, self.n))

    def put(self, seconds, part, gain, pan=0.5, wet=0.3):
        for side, share in enumerate((np.sqrt(1 - pan), np.sqrt(pan))):
            add(self.dry[side], seconds, part, gain * share, wrap=True)
            add(self.wet[side], seconds, part, gain * share * wet, wrap=True)

    def mixed(self):
        m = samples(2.6)
        out = self.dry.copy()
        for side in range(2):
            tail = self.rng.standard_normal(m) * np.exp(-clock(m) / (self.room / 6.9)) * np.minimum(1, clock(m) / 0.012)
            tail = tilt(tail, lambda f: lowpass(f, 2200) * highpass(f, 160))
            tail /= np.sqrt(np.sum(tail ** 2))
            out[side] += np.fft.irfft(np.fft.rfft(self.wet[side]) * np.fft.rfft(tail, self.n), self.n)
        return out


# ---- The pieces ----

@recipe("MusStone")              # the way through the lime works, by day: a lute walks and stops, a flute answers over the quarry
def mus_stone(rng):
    beat, bars = 60 / 66, 22                                 # 22 bars of four slow beats: 80 seconds
    page = Page(rng, beat * 4 * bars, 1.9)
    at = lambda bar, b: (4 * bar + b) * beat + rng.uniform(0, 0.012)

    walk = {"a": ((0, D3, 1.0), (1.5, A3, 0.55), (2, BB3, 0.7), (3, A3, 0.5)),
            "b": ((0, G2, 0.95), (1, D3, 0.5), (2.5, EB3, 0.75), (3, D3, 0.5)),
            "c": ((0, D3, 1.0), (0.5, D3, 0.35), (2, G3, 0.7), (3.5, EB3, 0.5)),
            "d": ((0, A2, 1.0), (2, BB2, 0.8), (3, A2, 0.45)),
            "e": ((0, D2, 1.0), (0.06, A2, 0.7), (0.12, D3, 0.6)),            # one broad stroke over the strings, then nothing
            "-": ()}
    for bar, name in enumerate("abceabd-cabdeabcde-bd-"):
        for b, note, force in walk[name]:
            page.put(at(bar, b), lute(rng, note, 2.6, force), 0.62, 0.42)
    for bar, b, notes in ((3, 1.5, ((A4_, 1.8, "^"), (BB4, 0.9, ""), (A4_, 2.6, "~v"))),
                          (7, 0, ((D5, 2.2, "^~"), (BB4, 0.6, ""), (A4_, 1.0, ""), (G4, 2.4, "~v"))),
                          (12, 2, ((G4, 1.0, "^"), (A4_, 2.6, "~"), (EB4, 0.8, ""), (D4, 2.6, "~v"))),
                          (18, 0, ((A4_, 1.4, "^"), (D5, 2.8, "~"), (EB5, 0.5, ""), (D5, 1.6, "v"))),
                          (20, 1, ((BB4, 0.9, "^"), (A4_, 1.0, ""), (G4, 0.8, ""), (D4, 2.8, "~v")))):
        page.put(at(bar, b), flute(rng, notes, 0.8), 0.30, 0.62, 0.8)
    for bar, notes in ((0, ((D2, 7.2), (EB2, 3.6), (D2, 7.2))), (8, ((G2, 7.2), (A2, 7.2), (D2, 5.0))), (15, ((D2, 9.0), (BB2, 3.6), (A2, 7.2)))):
        part = low_string(rng, notes, 0.6)
        page.put(at(bar, 0), part * curve(len(part), (0, 0), (2.2, 1), (len(part) / SR - 3.0, 1), (len(part) / SR, 0)), 0.16, 0.5, 0.35)
    return page.mixed()


@recipe("MusNight")              # the march to Sugino: hardly any music left. A zither drops single notes, the string stays underneath
def mus_night(rng):
    seconds = 88.0
    page = Page(rng, seconds, 2.4)
    low = low_string(rng, ((D2, 15), (EB2, 7), (D2, 14), (G2, 10), (EB2, 8), (D2, 16), (A2, 8), (D2, 10)), 0.7)      # it lasts the whole piece
    low *= 0.55 + 0.45 * np.sin(np.pi * np.arange(len(low)) / len(low) * 8) ** 2                                     # and breathes eight times
    low[-samples(1.5):] *= np.linspace(1, 0, samples(1.5))
    low[:samples(1.5)] *= np.linspace(0, 1, samples(1.5))
    page.put(0, low, 0.20, 0.5, 0.3)
    drops = ((1.2, D4, 0.9, 0), (2.5, EB4, 0.6, 0), (4.3, D4, 0.5, 1), (9.0, A3, 0.9, 0), (10.1, BB3, 0.6, 0), (13.4, G3, 0.8, 1),
             (18.2, D4, 0.8, 0), (18.9, G4, 0.7, 0), (20.6, EB4, 0.7, 1), (22.8, D4, 0.5, 0), (28.5, A3, 0.9, 0), (29.0, D4, 0.6, 0), (32.6, BB3, 0.7, 1),
             (39.0, G3, 0.9, 0), (40.4, A3, 0.6, 0), (41.0, BB3, 0.6, 0), (44.4, D4, 0.8, 1), (50.6, EB4, 0.8, 0), (51.7, D4, 0.6, 0), (55.2, A3, 0.8, 0),
             (60.4, D4, 0.9, 0), (61.0, EB4, 0.5, 0), (61.6, D4, 0.5, 0), (65.8, G3, 0.8, 1), (71.3, A3, 0.9, 0), (72.9, BB3, 0.7, 1), (76.5, A3, 0.5, 0), (81.0, D3, 1.0, 0), (81.1, A3, 0.6, 0))
    for when, note, force, bend in drops:
        page.put(when + rng.uniform(0, 0.03), zither(rng, note, 4.2, force, bend), 0.52, 0.36 + 0.3 * rng.uniform(), 0.75)
    for when, notes in ((24.5, ((D4, 1.6, "^"), (EB4, 0.7, ""), (D4, 3.2, "~v"))), (46.0, ((G4, 1.2, "^"), (EB4, 0.8, ""), (D4, 3.4, "~v"))),
                        (67.4, ((A3, 1.8, "^"), (BB3, 0.8, ""), (A3, 1.0, ""), (G3, 3.0, "~v")))):
        page.put(when, flute(rng, notes, 0.7), 0.24, 0.66, 1.1)
    return page.mixed()


def pulses():
    """The ticks of the 24 pulses of one round."""
    fire = ROUND["ignite"]
    first = fire + ROUND["volley"] + ROUND["smoke"]
    return [13 * i for i in range(6)] + [fire + 14 * i for i in range(3)] + [first + ROUND["count"] * c + 14 * i for c in range(3) for i in range(5)]


@recipe("MusGensai")             # twelve rounds of 330 ticks
def mus_gensai(rng):
    seconds = ROUNDS * ROUND_TICKS * TICK
    page = Page(rng, seconds, 1.3)
    grid = pulses()
    fire, counts = ROUND["ignite"], [ROUND["ignite"] + ROUND["volley"] + ROUND["smoke"] + ROUND["count"] * i for i in range(3)]
    #        bass at each count, the figure of the six pulses while the lanes are lit, the voice above
    plan = ["A", "A", "B", "A", "A", "C", "B", "C", "A", "B", "C", "D"]
    bass = {"A": (D2, D2, EB2), "B": (G2, G2, A2), "C": (BB2, A2, G2), "D": (D2, EB2, D2)}
    lit = {"A": (D3, D3, EB3, D3, EB3, G3), "B": (G3, G3, A3, G3, A3, BB3), "C": (BB3, A3, BB3, A3, G3, EB3), "D": (D3, EB3, D3, EB3, D3, EB3)}
    offbeat = {"A": (D3, None, A2, D3), "B": (G2, None, D3, EB3), "C": (A2, D3, None, A2), "D": (None, D3, None, EB3)}
    for turn, part in enumerate(plan):
        start = turn * ROUND_TICKS
        when = lambda tick: (start + tick) * TICK
        # The lanes are lit: the lute climbs, each stroke a little harder, and stops dead before the row fires.
        for i, note in enumerate(lit[part]):
            page.put(when(grid[i]), lute(rng, note, 0.45 if i < 5 else 0.3, 0.45 + 0.09 * i), 0.62, 0.40, 0.18)
        rise = low_string(rng, ((lit[part][0] - 12, fire * TICK - 0.05),), 0.8)
        page.put(when(0), rise * curve(len(rise), (0, 0), (0.2, 0.15), (len(rise) / SR - 0.02, 1), (len(rise) / SR, 0)) ** 1.5, 0.24, 0.55, 0.15)
        # Three counts: a deep stroke on each, one string more every time. Between them four light ones keep the pulse.
        for c, tick in enumerate(counts):
            page.put(when(tick), lute(rng, bass[part][c], 1.15, 1.0), 0.95, 0.5, 0.25)
            for extra in range(c):
                page.put(when(tick) + 0.018 * (extra + 1), lute(rng, bass[part][c] + (7, 12)[extra], 0.9, 0.75), 0.6, 0.45, 0.25)
            for i, note in enumerate(offbeat[part]):
                if note is not None:
                    page.put(when(tick + 14 * (i + 1)), lute(rng, note, 0.4, 0.34 + 0.05 * c), 0.55, 0.36 + 0.08 * i, 0.15)
        # Above it, every other round, a flute that never finishes its phrase in time.
        if turn % 4 == 2:
            page.put(when(counts[0]), flute(rng, ((D5, 0.9, "^"), (EB5, 0.5, ""), (D5, 1.7, "~v")), 0.8), 0.26, 0.68, 0.5)
        elif turn % 4 == 3:
            page.put(when(counts[0] + 14), flute(rng, ((BB4, 0.8, "^"), (A4_, 0.45, ""), (G4, 0.45, ""), (A4_, 1.3, "v")), 0.8), 0.26, 0.68, 0.5)
    return page.mixed()
