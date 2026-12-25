"""The sounds of chapter 3: a foot behind you, a sword guard before the blade, a small bell, the ledger house, a town.
Same rules as recipes.py, which registers them. The music is in music_ch3.py.

What carries information and must stay as it is:
- WarnScrape is the only warning of an attack from behind. Nothing else in the game drags over the ground.
- WarnLead is one small sound with one meaning: a blade falls 64 ticks after its first creak. It has to be over before the blade is raised.
- WarnFixed ends as if a hand had closed around it. The silence behind it is the moment to step aside.
- WarnBell always comes twice, and from the twin who rushes in. The bell of the ledger house is a hundred times its size, and somebody strikes it three times.
- TwinCall stops on an open note and TwinAnswer begins on it: the two halves of one line.
- StepSlope is one of 37. All of them have the same length and weight, so that they can be counted with closed eyes.
"""
import numpy as np

from recipes import near, place, recipe, scatter, snap, swell, thud, wide
from recipes_ch2 import far, mouth, sparrow, whistle
from synth import SR, add, band, bell, clock, curve, decay, drive, grains, highpass, lowpass, noise, pluck, ring, samples, sweep, tilt, tone


# ---- Warnings. Friction and cloth are noise, and noise differs from file to file more than a warning may. So their grain is always the
# same and only its pitch moves by a hair. ----

def grain(name):
    return np.random.Generator(np.random.PCG64(name))


@recipe("WarnScrape")            # a sole dragged over earth, twice: a short rasp, then a long one that swells and sinks until it lets go
def warn_scrape(rng):
    n, v, same = samples(0.46), near(rng, 0.012), grain(301)
    x = np.zeros(n)
    for at, length, sinks in ((0.0, 0.105, 700), (0.155, 0.285, 2000)):
        m = samples(length)
        t = clock(m) / length
        rub = sweep(same, m, v * (3450 - sinks * t), 1.1) + 0.25 * noise(rng, m, 2600, 1.4) + 0.42 * noise(same, m, 700 * v, 1.0)
        slip = (np.cumsum(v * (46 - 14 * t)) / SR) % 1.0             # the sole sticks and slips, and every slip throws grit
        rub *= 0.2 + 1.6 * (1 - np.exp(-slip / 0.05)) * np.exp(-slip / 0.3)
        rub += 0.4 * grains(same, m, same.uniform(0, length * 0.9, int(420 * length)), 3000 * v, 0.45, 0.0016)
        add(x, at, rub * curve(m, (0, 0), (0.006, 0.6), (length * 0.72, 1.0), (length - 0.02, 0.85), (length, 0)))
    return x


@recipe("WarnLead")              # the cord of a sword guard is drawn tight: small creaks that hurry, then one knock of horn
def warn_lead(rng):
    n, v = samples(0.4), near(rng, 0.015)
    x, at, step = np.zeros(n), 0.0, 0.040
    while at < 0.285:
        tight = at / 0.285
        add(x, at, ring(samples(0.03), np.array([905, 1240, 2150]) * v, (0.6, 1, 0.5), (0.0065, 0.005, 0.0035), rng), 0.42 + 0.4 * tight)
        at, step = at + step, step * 0.90
    add(x, 0.318, ring(samples(0.08), np.array([890, 1270, 2210]) * v, (0.7, 1, 0.45), (0.016, 0.013, 0.007), rng), 1.25)
    return x


@recipe("WarnBell")              # a small bell on a cord, shaken once to and fro: two strokes, and it sings on
def warn_bell(rng):
    n, v = samples(0.55), near(rng, 0.012)
    x = np.zeros(n)
    for at, g in ((0.0, 1.0), (0.12, 0.8)):
        body = np.array([2740, 2752, 5480, 7650, 9900]) * v
        add(x, at, ring(samples(0.55 - at), body, (1, 0.2, 0.55, 0.45, 0.2), (0.16, 0.13, 0.07, 0.04, 0.02), rng), g)
        add(x, at, snap(rng, samples(0.012), 6500, 1.0, 0.0015), 0.3 * g)
    return x * curve(n, (0, 1), (0.45, 0.8), (0.55, 0))


@recipe("WarnFixed")             # the iron ring of the fork strikes its shaft, and a hand stops it dead
def warn_fixed(rng):
    n, v = samples(0.24), near(rng, 0.015)
    x = ring(n, np.array([610, 1790, 1880, 4750, 6100]) * v, (0.35, 1, 0.5, 0.5, 0.25), (0.10, 0.15, 0.13, 0.07, 0.04), rng)
    add(x, 0, snap(rng, samples(0.02), 2400, 1.8, 0.003), 0.5)
    add(x, 0, thud(rng, samples(0.08), 260, 150, 0.02), 0.35)
    return x * curve(n, (0, 1), (0.198, 0.9), (0.216, 0), (0.24, 0))


@recipe("WarnDrop")              # the cloth of his shoulder falls: a sleeve cracks like a small whip and folds twice more
def warn_drop(rng):
    n, v, same = samples(0.2), near(rng, 0.012), grain(302)
    x = noise(same, n, 6300 * v, 1.1) + 0.2 * noise(rng, n, 6300, 1.1) + 0.28 * noise(same, n, 1500 * v, 1.2)
    x *= 0.02 + sum(g * np.where(clock(n) < at, 0, np.minimum(1, (clock(n) - at) / 0.0012) * np.exp(-np.maximum(0, clock(n) - at) / 0.010))
                    for at, g in ((0.0, 1.0), (0.052, 0.8), (0.108, 0.62)))
    add(x, 0, thud(rng, samples(0.1), 330, 180, 0.03), 0.5)
    return x * curve(n, (0, 1), (0.13, 1), (0.17, 0), (0.2, 0))


# ---- What a body does while it threatens ----

@recipe("HeldBreath")            # the swordsman holds his blade up and draws a breath, and keeps it. The drum of WarnHeavy is over by then
def held_breath(rng):
    n, v = samples(0.66), near(rng, 0.05)
    x = sweep(rng, n, v * curve(n, (0, 700), (0.62, 1750), (0.66, 1750)), 0.9) + 0.5 * sweep(rng, n, v * curve(n, (0, 2100), (0.66, 3300)), 0.6)
    x *= curve(n, (0, 0.05), (0.26, 0.1), (0.52, 1), (0.6, 0.75), (0.625, 0), (0.66, 0)) * (1 + 0.15 * noise(rng, n, 30, 1.0))
    return add(x, 0.61, ring(samples(0.05), np.array([420, 760]) * v, (1, 0.5), (0.008, 0.005), rng), 0.35)      # the throat closes


@recipe("HookLevel")             # the fork comes down level: an ash shaft slides through two hands and its iron ticks once
def hook_level(rng):
    n, v = samples(0.4), near(rng, 0.06)
    x = 0.8 * noise(rng, n, 780 * v, 1.4) * curve(n, (0, 0), (0.008, 0.6), (0.12, 1), (0.26, 0.5), (0.3, 0), (0.4, 0)) * (1 + 0.5 * noise(rng, n, 55, 0.8))
    for at in (0.0, 0.285):
        add(x, at, ring(samples(0.1), np.array([205, 390, 720]) * v, (1, 0.8, 0.4), (0.022, 0.016, 0.01), rng), 0.9)
    return add(x, 0.285, ring(samples(0.1), np.array([1410, 2380]) * v, (1, 0.6), (0.014, 0.01), rng), 0.25)


@recipe("RopeThrow")             # rope swung overhead: four rounds that hurry, and the fifth lets go
def rope_throw(rng):
    n, v = samples(0.95), near(rng, 0.05)
    x = np.zeros(n)
    add(x, 0, snap(rng, samples(0.06), 700, 1.4, 0.012), 1.0)                                        # the coil leaves his shoulder
    for i, at in enumerate((0.05, 0.21, 0.345, 0.46, 0.57)):
        m = samples(0.24 if i < 4 else 0.38)
        speed = bell(m, 0.07, 0.035, 0.05 if i < 4 else 0.12)
        add(x, max(0.0, at - 0.05), sweep(rng, m, v * (260 + (520 + 90 * i) * speed), 0.9) * speed, 0.55 + 0.13 * i)
    x += 0.10 * noise(rng, n, 1900 * v, 1.4) * curve(n, (0, 0.6), (0.6, 1), (0.95, 0)) * (1 + 0.6 * noise(rng, n, 60, 0.8))
    return x


@recipe("SleeveReach")           # she lets the sword go and reaches out: a long sleeve, bare fingers, no iron in it
def sleeve_reach(rng):
    n, v = samples(0.55), near(rng, 0.06)
    x = sweep(rng, n, v * curve(n, (0, 420), (0.3, 1050), (0.55, 700)), 1.3) * bell(n, 0.27, 0.13, 0.12)
    x *= 1 + 0.6 * np.sin(2 * np.pi * np.cumsum(curve(n, (0, 9), (0.55, 21))) / SR)
    return add(x, 0, snap(rng, samples(0.05), 620, 1.4, 0.009), 0.55)


# ---- The twins speak. Two sisters with one tune: the same notes from two throats, Saku's wider and full of breath, Nozomi's narrow and
# clear. Whoever has the first half ends on a G that waits, whoever has the second begins on that G. No words ----

THROATS = {"Saku": (1.25, 0.55, ((370, 100, 1.0), (760, 130, 0.6), (2350, 260, 0.08)), ((600, 120, 1.0), (980, 150, 0.7), (2400, 260, 0.10))),
           "Nozomi": (0.75, 0.12, ((450, 80, 1.0), (1010, 100, 0.8), (2950, 220, 0.30)), ((830, 100, 1.0), (1420, 120, 0.95), (3050, 230, 0.36)))}


def half_line(who, opens):
    """`opens`: the first half, which ends on a note that waits. The other begins on that note and comes home."""
    soft, breath, closed, wide_open = THROATS[who]

    def make(rng):
        n = samples(0.62)
        v = near(rng, 0.012) * 293.7                                 # D4
        steps = (0, 0, 3, 5) if opens else (5, 3, 1, -5)             # semitones: D D F G  |  G F E-flat A
        t, pitch = clock(n), np.zeros(n)
        for i, (at, step) in enumerate(zip((0.0, 0.13, 0.26, 0.39), steps)):
            before = steps[i - 1] if i else step - 1.5
            here = t >= at
            pitch[here] = step + (before - step) * np.exp(-(t[here] - at) / 0.018)
        f = v * 2 ** (pitch / 12) * (1 + 0.006 * noise(rng, n, 22, 1.5)) * (1 + 0.007 * np.sin(2 * np.pi * 5.4 * t) * np.clip((t - 0.42) / 0.1, 0, 1))
        buzz = tone(f, [1 / k ** soft for k in range(1, 22)])
        buzz += breath * noise(rng, n, 2000, 2.3) * np.sqrt(np.mean(buzz ** 2))
        vowel = curve(n, (0, 0.1), (0.2, 0.2), (0.42, 1.0), (0.62, 1.0)) if opens else curve(n, (0, 1.0), (0.2, 0.8), (0.42, 0.1), (0.62, 0.0))
        sung = mouth(buzz, closed) * (1 - vowel) + mouth(buzz, wide_open) * vowel
        syllables = 0.35 + 0.65 * sum(bell(n, at + 0.055, 0.035, 0.075) for at in (0.0, 0.13, 0.26, 0.42))
        return sung * syllables * curve(n, (0, 0), (0.008, 0.8), (0.03, 1), (0.5, 0.9), (0.62, 0))
    return make


for _who in THROATS:
    recipe("TwinCall" + _who)(half_line(_who, True))
    recipe("TwinAnswer" + _who)(half_line(_who, False))


@recipe("NozomiFalls")           # she walks two steps, her knees give, the sword slides out of a hand onto sand
def nozomi_falls(rng):
    n, v = samples(2.1), near(rng, 0.03)
    x = np.zeros(n)
    for at, g in ((0.0, 0.5), (0.42, 0.42)):
        add(x, at, thud(rng, samples(0.14), 118, 70, 0.03), g)
        add(x, at, noise(rng, samples(0.2), 1700 * v, 1.4) * bell(samples(0.2), 0.03, 0.015, 0.05), 0.22 * g)
    for at, g, low in ((0.86, 0.8, 66), (1.16, 1.0, 50)):
        add(x, at, thud(rng, samples(0.35), 125, low, 0.08), g)
        add(x, at, snap(rng, samples(0.3), 520, 1.9, 0.06), 0.5 * g)
    add(x, 1.2, noise(rng, samples(0.5), 1800 * v, 1.5) * decay(samples(0.5), 0.11, 0.01), 0.22)
    for at, g in ((1.05, 0.55), (1.17, 0.25)):                       # steel on sand: it hardly rings
        add(x, at, ring(samples(0.5), np.array([1240, 2050, 3330, 4700]) * v, (1, 0.8, 0.5, 0.25), (0.09, 0.07, 0.045, 0.03), rng), g)
    breath = samples(0.75)
    return add(x, 1.32, sweep(rng, breath, curve(breath, (0, 1150), (0.75, 480)), 1.0) * bell(breath, 0.14, 0.09, 0.26), 0.30)


# ---- Parries of a chapter that is made of them. `Parry` stays what it was: any weapon, met in time ----

BLADE = np.array([1975, 2960, 4210, 5650, 7480, 9600])


@recipe("ParrySteel")            # blade on blade, in time: a bright edge, and both of them sing for a long time
def parry_steel(rng):
    n, v = samples(1.0), near(rng, 0.04)
    x = ring(n, BLADE * v, (0.9, 1, 0.8, 0.6, 0.4, 0.25), (0.34, 0.28, 0.2, 0.13, 0.08, 0.05), rng)
    x += 0.8 * ring(n, BLADE * 1.0065 * v, (0.9, 1, 0.8, 0.6, 0.4, 0.25), (0.32, 0.26, 0.18, 0.12, 0.08, 0.05), rng)
    add(x, 0, snap(rng, samples(0.04), 6200, 1.8, 0.0025), 1.5)
    return add(x, 0, thud(rng, samples(0.15), 330, 180, 0.028), 0.7)


@recipe("ParryStill")            # out of stillness: the edge as clean as ever, and under it one deep note as of a bowl that is struck once. All of the blow has gone back
def parry_still(rng):
    n, v = samples(1.25), near(rng, 0.03)
    x = add(np.zeros(n), 0, parry_steel(rng) * curve(samples(1.0), (0, 1), (0.6, 1), (1.0, 0)), 0.8)
    bowl = np.array([233, 234.6, 641, 1236]) * v                      # it beats slowly, and does not sink: nothing here gives way in steps
    x += 1.35 * ring(n, bowl, (1, 0.5, 0.55, 0.2), (0.42, 0.42, 0.26, 0.12), rng) * curve(n, (0, 0), (0.006, 1), (0.95, 0.8), (1.25, 0))
    return add(x, 0, thud(rng, samples(0.24), 190, 74, 0.06), 1.1)


@recipe("ParryLate")             # the guard was up too long before the blade came: it grinds along the edge and is choked, hardly a ring
def parry_late(rng):
    n, v = samples(0.42), near(rng, 0.05)
    x = 0.5 * ring(n, BLADE[:4] * 0.86 * v, (1, 0.8, 0.4, 0.2), (0.055, 0.045, 0.03, 0.02), rng)
    rasp = sweep(rng, n, v * curve(n, (0, 2100), (0.16, 3500), (0.42, 3500)), 0.7) * curve(n, (0, 0.6), (0.02, 1), (0.15, 0.7), (0.2, 0), (0.42, 0))
    x += 0.55 * rasp * (1 + 0.8 * np.sin(2 * np.pi * 88 * clock(n)))
    add(x, 0, snap(rng, samples(0.05), 2400, 2.0, 0.005), 1.0)
    return add(x, 0, thud(rng, samples(0.18), 260, 120, 0.04), 1.1)


@recipe("ParryEmpty")            # the blow in the empty beat, thrown back: steel, and under it the whole of her stance gives way in three steps
def parry_empty(rng):
    n, v = samples(1.35), near(rng, 0.03)
    x = add(np.zeros(n), 0, parry_steel(rng) * curve(samples(1.0), (0, 1), (0.6, 1), (1.0, 0)), 0.8)
    for i, at in enumerate((0.0, 0.085, 0.17)):
        add(x, at, ring(samples(0.8), np.array([392, 588, 886, 1330]) * v * 2 ** (-i * 5 / 12), (1, 0.7, 0.45, 0.2), (0.24, 0.18, 0.12, 0.07), rng), 0.75 + 0.15 * i)
        add(x, at, thud(rng, samples(0.2), 200 - 25 * i, 85 - 8 * i, 0.05), 0.8)
    return x


# ---- The bell of the ledger house ----

def bronze(rng, n, pitch, long):
    """A cast bell as tall as a child: it hums an octave below the note one hears, and beats slowly against itself."""
    parts = np.array([0.5, 1.0, 1.183, 1.506, 2.0, 2.514, 3.011, 4.166, 5.433])
    x = ring(n, parts * pitch, (0.55, 1, 0.5, 0.45, 0.7, 0.35, 0.3, 0.2, 0.12), long * np.array([1.3, 1, 0.8, 0.6, 0.5, 0.33, 0.26, 0.15, 0.09]), rng)
    return x + 0.6 * ring(n, parts[:5] * pitch * np.array([1.006, 1.0042, 1.005, 1.004, 1.003]), (0.5, 0.9, 0.4, 0.3, 0.5), long * np.array([1.2, 0.95, 0.75, 0.55, 0.45]), rng)


@recipe("BellStroke")            # somebody has reached it and strikes it, in this very room: three blows, as whoever tells the story remembers it
def bell_stroke(rng):
    n, v = samples(5.0), near(rng, 0.008)
    x, one = np.zeros(n), bronze(rng, samples(3.6), 262 * v, 1.1)
    for at, g in ((0.0, 1.0), (0.62, 0.8), (1.27, 0.9)):
        add(x, at, one, g)
        add(x, at, ring(samples(0.2), np.array([170, 330, 610, 980]) * v, (1, 0.8, 0.5, 0.3), (0.035, 0.025, 0.015, 0.01), rng), 1.3 * g)       # the beam that strikes
        add(x, at, snap(rng, samples(0.08), 1500, 2.2, 0.008), 0.8 * g)
    return x * curve(n, (0, 1), (3.2, 1), (5.0, 0))


@recipe("BellFar")               # the same bell from inside the house, through paper and over a court: no stroke is heard, only that it has begun
def bell_far(rng):
    n, v = samples(5.4), near(rng, 0.008)
    x, one = np.zeros(n), bronze(rng, samples(3.6), 262 * v, 1.15) * curve(samples(3.6), (0, 0.35), (0.05, 1), (3.6, 1))
    for at, g in ((0.0, 0.8), (0.62, 0.9), (1.27, 1.0)):
        add(x, at, one, g)
    x = tilt(x, lambda f: lowpass(f, 620) * highpass(f, 90))
    wet = np.zeros(n)
    for at, g in ((0.0, 1.0), (0.11, 0.35), (0.23, 0.25), (0.41, 0.14)):
        add(wet, at, x, g)
    return wet * curve(n, (0, 1), (3.4, 1), (5.4, 0))


# ---- The mound ----

@recipe("MoundRise")             # the earth lifts, roots tear, clods roll down, and somebody who has no breath stands up
def mound_rise(rng):
    n, v = samples(1.7), near(rng, 0.05)
    x = noise(rng, n, 210 * v, 1.8) * curve(n, (0, 0), (0.01, 0.4), (0.35, 1), (0.8, 0.5), (1.2, 0)) * (1 + 0.5 * noise(rng, n, 13, 1.0))
    x += 0.4 * sweep(rng, n, v * curve(n, (0, 420), (0.6, 900), (1.7, 500)), 1.6) * curve(n, (0, 0.2), (0.4, 1), (1.0, 0.2), (1.7, 0))
    for at in np.concatenate([[0.0], np.sort(rng.uniform(0.04, 0.6, 9))]):
        add(x, at, snap(rng, samples(0.06), 1100 * near(rng, 0.5), 1.6, 0.007), rng.uniform(0.6, 1.4))                      # roots
    for at in 0.45 + np.sort(rng.beta(1.2, 2.4, 14)):
        add(x, at, thud(rng, samples(0.1), 190 * near(rng, 0.4), 95, 0.02), rng.uniform(0.3, 0.9))                          # clods
    return add(x, 0.05, grains(rng, samples(1.6), 1.5 * rng.beta(1.4, 2.6, 240), 1500, 0.7, 0.003), 0.35)


@recipe("MoundSettle")           # he sits down again: knees on turf, cloth, and the earth closes softly
def mound_settle(rng):
    n, v = samples(1.35), near(rng, 0.05)
    x = np.zeros(n)
    for at, g in ((0.0, 0.7), (0.19, 0.9)):
        add(x, at, thud(rng, samples(0.25), 120, 64, 0.06), g)
        add(x, at, noise(rng, samples(0.25), 900 * v, 1.8) * bell(samples(0.25), 0.03, 0.02, 0.07), 0.35 * g)
    m = samples(1.0)
    add(x, 0.3, noise(rng, m, 330 * v, 1.7) * bell(m, 0.2, 0.1, 0.3) * curve(m, (0, 0), (0.05, 1), (1.0, 1)), 0.5)
    return add(x, 0.25, grains(rng, samples(1.0), 0.95 * rng.beta(1.3, 3.0, 110), 1300, 0.6, 0.003), 0.28)


@recipe("StakeHung")             # a sandal, a sash, a shoulder plate is tied to the stake with his name: cord, wood, and it swings against it twice
def stake_hung(rng):
    n, v = samples(1.0), near(rng, 0.06)
    x = 0.4 * noise(rng, n, 1500 * v, 1.3) * bell(n, 0.05, 0.03, 0.06)
    add(x, 0, snap(rng, samples(0.05), 900, 1.5, 0.009), 0.7)
    for at in 0.06 + np.cumsum(rng.uniform(0.018, 0.03, 7)):
        add(x, at, ring(samples(0.04), np.array([460, 820, 1300]) * near(rng, 0.05), (1, 0.7, 0.4), (0.007, 0.005, 0.003), rng), 0.35)
    for at, g in ((0.32, 1.0), (0.55, 0.5), (0.74, 0.22)):
        add(x, at, ring(samples(0.18), np.array([285, 560, 930]) * v, (1, 0.8, 0.4), (0.035, 0.026, 0.015), rng), g)
        add(x, at, snap(rng, samples(0.06), 700, 1.6, 0.01), 0.4 * g)
    return x


# ---- The slope: thirty-seven steps. They carry the count ----

def slope_step(rng, wood=0, pitch=523.0):
    """A straw sandal on a steep path, always the same. `wood`: so many beads are pushed along a string, softly, behind it."""
    n = samples(0.34 + 0.13 * max(0, wood - 1) + (0.16 if wood else 0))
    x = 0.9 * thud(rng, n, 128, 76, 0.036)
    x += 0.45 * noise(rng, n, 1050, 1.5) * bell(n, 0.02, 0.012, 0.045)
    add(x, 0.02, grains(rng, samples(0.24), scatter(rng, 40, 0.0, 0.05), 1900, 0.5, 0.002), 0.25)
    for i in range(wood):
        add(x, 0.13 + 0.13 * i, ring(samples(0.13), np.array([1, 2.74, 5.2]) * pitch * near(rng, 0.01), (1, 0.45, 0.15), (0.032, 0.016, 0.008), rng), 0.75)
    return x


recipe("StepSlope")(lambda rng: slope_step(rng))
for _tens in (1, 2, 3):          # the tenth, the twentieth, the thirtieth step: one bead, two, three
    recipe("StepTen%d" % _tens)(lambda rng, tens=_tens: slope_step(rng, tens))


@recipe("StepLast")              # the thirty-seventh: seven behind the third ten. Both feet stand, and the path is hollow underneath
def step_last(rng):
    n, v = samples(1.1), near(rng, 0.03)
    x = add(np.zeros(n), 0, slope_step(rng))
    add(x, 0.2, slope_step(rng), 0.8)
    x += 0.6 * ring(n, np.array([98, 147, 233, 311]) * v, (0.8, 1, 0.8, 0.5), (0.3, 0.26, 0.2, 0.14), rng) * curve(n, (0, 0), (0.2, 0), (0.205, 1), (1.1, 1))
    for i, up in enumerate((0, 5, 12)):
        add(x, 0.34 + 0.1 * i, ring(samples(0.3), np.array([1, 2.74]) * 523.0 * 2 ** (up / 12), (1, 0.3), (0.06, 0.02), rng), 0.55)
    return x


@recipe("StepStone")             # back at the stone: a palm laid on it, and the thread draws taut. Now it counts from the beginning
def step_stone(rng):
    n, v = samples(0.7), near(rng, 0.03)
    x = ring(n, np.array([410, 905, 1530]) * v, (1, 0.6, 0.3), (0.028, 0.018, 0.01), rng)
    add(x, 0, thud(rng, samples(0.15), 170, 98, 0.03), 0.9)
    x += 0.3 * noise(rng, n, 1300 * v, 1.5) * bell(n, 0.05, 0.03, 0.07)
    return add(x, 0.16, pluck(samples(0.5), 196.0 * v, 0.62, 0.15), 0.6)


@recipe("ThreadWhips")           # within five metres of the stone a red thread stands straight in the wind and beats it: a dry flutter
def thread_whips(rng):
    n, v = samples(0.75), near(rng, 0.08)
    turns = np.cumsum(curve(n, (0, 14), (0.3, 24), (0.75, 11))) / SR
    beat = np.abs(np.cos(np.pi * (turns - turns[samples(0.28)]))) ** 6                                # one of its blows falls on the mark
    return tilt(noise(rng, n, 1500 * v, 1.0), lambda f: lowpass(f, 3000)) * (beat * bell(n, 0.28, 0.13, 0.2) + 1.6 * bell(n, 0.28, 0.006, 0.02)) + 0.15 * noise(rng, n, 600, 1.5) * bell(n, 0.3, 0.2, 0.2)


@recipe("GroundGives")           # the turf over the old mound breaks under him, and he goes with it
def ground_gives(rng):
    n, v = samples(2.0), near(rng, 0.04)
    x = noise(rng, n, 170 * v, 1.8) * curve(n, (0, 0.2), (0.12, 1), (0.8, 0.8), (1.5, 0)) * (1 + 0.4 * noise(rng, n, 11, 1.0))
    for at, g in ((0.0, 1.0), (0.07, 0.8), (0.16, 0.9), (0.31, 0.5)):
        add(x, at, snap(rng, samples(0.12), 850 * near(rng, 0.4), 1.9, 0.014), 1.5 * g)
    add(x, 0.05, grains(rng, samples(1.7), 1.6 * rng.beta(1.3, 2.2, 260), 1300, 0.8, 0.004), 0.4)
    for at, g in ((1.05, 1.0), (1.2, 0.55)):
        add(x, at, thud(rng, samples(0.4), 120, 48, 0.1), 1.6 * g)
    return x


# ---- Paper and ink ----

@recipe("BrushWrite")            # one stroke of a brush: the tip is set down, drags, and is lifted off
def brush_write(rng):
    n, v = samples(0.72), near(rng, 0.12)
    drag = curve(n, (0, 0), (0.03, 1), (0.16, 0.55), (0.48, 0.8), (0.58, 0.35), (0.66, 0), (0.72, 0))
    x = noise(rng, n, 2300 * v, 1.3) * drag * (1 + 0.45 * noise(rng, n, 70, 1.0)) + 0.35 * noise(rng, n, 640 * v, 1.0) * drag ** 2
    return add(x, 0.004, thud(rng, samples(0.08), 260, 170, 0.016), 0.7)


@recipe("PaperTurn")             # a leaf of a sewn book is lifted, bends and falls on the others
def paper_turn(rng):
    n, v = samples(0.62), near(rng, 0.08)
    x = 0.8 * sweep(rng, n, v * curve(n, (0, 1700), (0.22, 3100), (0.4, 1900), (0.62, 1500)), 1.5) * (bell(n, 0.06, 0.035, 0.07) + 0.8 * bell(n, 0.27, 0.06, 0.05))
    add(x, 0, snap(rng, samples(0.03), 2600, 1.5, 0.004), 0.8)                                        # a fingertip lifts the corner
    add(x, 0.01, grains(rng, samples(0.4), 0.36 * rng.beta(1.2, 1.4, 60), 2800, 0.5, 0.0012), 0.5)
    return add(x, 0.37, noise(rng, samples(0.16), 900 * v, 1.6) * decay(samples(0.16), 0.024, 0.003), 0.8)


@recipe("ThumbPress")            # a thumb with ink on it is set on the page, rolled once, and comes off with a small smack
def thumb_press(rng):
    n, v = samples(0.52), near(rng, 0.06)
    x = thud(rng, n, 165 * v, 92, 0.03)
    x += 0.3 * noise(rng, n, 780 * v, 1.4) * (bell(n, 0.02, 0.012, 0.05) + 0.5 * bell(n, 0.2, 0.05, 0.05))
    return add(x, 0.36, snap(rng, samples(0.05), 1500 * v, 1.4, 0.005), 0.32)


@recipe("LampOut")               # she blows out the lamp: a short breath, the flame flaps and is gone, the wick ticks
def lamp_out(rng):
    n, v = samples(0.8), near(rng, 0.05)
    x = sweep(rng, n, v * curve(n, (0, 1400), (0.14, 900), (0.8, 600)), 1.3) * (0.25 * decay(n, 0.05, 0.002) + bell(n, 0.07, 0.04, 0.07))
    x += 0.8 * noise(rng, n, 230, 1.4) * bell(n, 0.17, 0.02, 0.05) * (1 + 0.7 * np.sin(2 * np.pi * 28 * clock(n)))
    return add(x, 0.36, grains(rng, samples(0.4), scatter(rng, 7, 0.0, 0.09), 2700, 0.3, 0.0015), 0.35)


@recipe("ShelfHit")              # a blade into a case of books: thin boards, and behind them paper that swallows the blow
def shelf_hit(rng):
    n, v = samples(0.42), near(rng, 0.08)
    x = ring(n, np.array([172, 344, 590, 1010]) * v, (1, 0.9, 0.55, 0.3), (0.05, 0.036, 0.022, 0.013), rng)
    add(x, 0, snap(rng, samples(0.07), 1300, 2.0, 0.007), 0.9)
    x += 0.4 * noise(rng, n, 560 * v, 1.7) * decay(n, 0.05, 0.002)
    return add(x, 0.05, grains(rng, samples(0.35), scatter(rng, 26, 0.0, 0.07), 2600, 0.5, 0.0012), 0.3)


@recipe("ShelfBreak")            # the case gives way: boards, then a slide of books, and at last single leaves that come down
def shelf_break(rng):
    n, v = samples(1.9), near(rng, 0.06)
    x = np.zeros(n)
    for at, g in ((0.0, 1.0), (0.06, 0.7), (0.17, 0.6), (0.3, 0.4)):
        add(x, at + rng.uniform(0, 0.01), ring(samples(0.2), np.array([188, 395, 690, 1180]) * v * near(rng, 0.25), (1, 0.9, 0.5, 0.3), (0.05, 0.035, 0.02, 0.012), rng), g)
        add(x, at, snap(rng, samples(0.08), 1700 * near(rng, 0.3), 2.0, 0.009), 1.2 * g)
    for at in 0.12 + 0.75 * np.sort(rng.beta(1.3, 2.2, 13)):          # books: each a soft flat slap
        add(x, at, thud(rng, samples(0.12), 175 * near(rng, 0.3), 92, 0.022), rng.uniform(0.5, 1.0))
        add(x, at, snap(rng, samples(0.12), 950 * near(rng, 0.4), 1.8, 0.016), rng.uniform(0.3, 0.6))
    for at in rng.uniform(0.35, 1.3, 9):                              # leaves flutter
        m = samples(0.42)
        flap = np.abs(np.sin(np.pi * rng.uniform(9, 15) * clock(m))) ** 3 * bell(m, 0.18, 0.1, 0.1)
        add(x, at, noise(rng, m, 2700 * near(rng, 0.3), 1.2) * flap, 0.28)
    return x


# ---- Under the feet, and a fire of straw ----

@recipe("FootStone")             # a straw sandal on a flagstone: dry, short, a little grit
def foot_stone(rng):
    n, v = samples(0.24), near(rng, 0.13)
    x = 0.7 * thud(rng, n, 165, 104, 0.02)
    x += 0.5 * noise(rng, n, 1450 * v, 1.4) * bell(n, 0.012, 0.007, 0.022)
    x += 0.2 * noise(rng, n, 2500 * v, 1.0) * bell(n, rng.uniform(0.07, 0.1), 0.02, 0.025)
    return add(x, 0.003, grains(rng, samples(0.18), scatter(rng, 24, 0.0, 0.035), 3400 * v, 0.4, 0.0012), 0.25)


@recipe("StrawCrackle")          # what a heap of burning straw says from where it lies: stalks burst in quick little runs over a low flutter
def straw_crackle(rng):
    n = samples(1.5)
    x = 0.32 * noise(rng, n, 210, 1.8) * swell(rng, n, 0.3, 1.0, 9) * curve(n, (0, 0), (0.1, 1), (1.2, 1), (1.5, 0))
    for start in np.concatenate([[0.0], rng.uniform(0.1, 1.2, 6)]):
        for at in start + np.cumsum(rng.exponential(0.022, rng.integers(3, 9))):
            if at < 1.42:
                add(x, at, snap(rng, samples(0.03), 1900 * near(rng, 0.7), 1.5, 0.0022 + 0.0016 * rng.exponential()), rng.uniform(0.3, 1.1))
    return add(x, 0, snap(rng, samples(0.03), 1500, 1.6, 0.003), 0.9)


# ---- Where chapter 3 takes place. As in chapter 2: no shot, clap, drum, bell or creaking cord, for those mean something ----

def babble(rng, n, heads, low, high):
    """A crowd out of earshot: many mouths, no words. Every voice says a few syllables and rests."""
    x, seconds = np.zeros((2, n)), n / SR
    for _ in range(heads):
        own, pan = rng.uniform(low, high), rng.uniform(0.1, 0.9)
        at = rng.uniform(0, seconds)
        for _ in range(rng.integers(2, 4)):                          # phrases
            for _ in range(rng.integers(3, 8)):                      # syllables
                m = samples(rng.uniform(0.09, 0.2))
                glide = own * near(rng, 0.22) * np.linspace(1.04, 0.95, m)
                buzz = tone(glide, [1 / k ** 1.1 for k in range(1, 14)])
                a = rng.uniform(380, 780)
                syllable = mouth(buzz, ((a, 110, 1.0), (rng.uniform(900, 1900), 160, 0.5))) * np.hanning(m)
                for row, side in zip(x, (np.sqrt(1 - pan), np.sqrt(pan))):
                    add(row, at % seconds, syllable, side * rng.uniform(0.5, 1.0) / np.sqrt(np.mean(buzz ** 2)), wrap=True)
                at += m / SR * rng.uniform(0.85, 1.15)
            at += rng.uniform(0.5, 2.6)
    return x


def crickets(rng, n, singers, gain):
    """(Hz, chirps per second, place between the ears) for every singer; all of them stop and start."""
    t, x = clock(n), np.zeros((2, n))
    for pitch, rate, pan in singers:
        turns = round(rate * n / SR) / (n / SR)                      # whole numbers of chirps, so that the loop has no seam
        sings = np.clip(3 * swell(rng, n, -0.7, 1.0, 7), 0, 1)
        chirp = np.sin(2 * np.pi * pitch * t) * np.clip(np.sin(2 * np.pi * turns * t), 0, 1) ** 2
        smooth = np.fft.irfft(np.fft.rfft(chirp * sings) * band(np.fft.rfftfreq(n, 1 / SR), pitch, 0.25), n)
        x[0] += gain * np.sqrt(1 - pan) * smooth
        x[1] += gain * np.sqrt(pan) * smooth
    return x


def duller(x, corner):
    """A loop through a wall or over a roof; its end still joins its start."""
    f = np.fft.rfftfreq(x.shape[-1], 1 / SR)
    return np.stack([np.fft.irfft(np.fft.rfft(row) * lowpass(f, corner) * highpass(f, 70), x.shape[-1]) for row in x])


@recipe("AmbTown")               # a castle town by day, kept at arm's length: a street of voices behind a wall, a cart, a plane on wood, sparrows
def amb_town(rng):
    n = samples(24)
    x = 0.35 * wide(rng, n, 260, 2.4, 0.4) * swell(rng, n, 0.4, 1.0, 7)
    x += 1.8 * duller(babble(rng, n, 26, 105, 260), 1100)
    for start in (2.0, 14.5):                                        # a cart on gravel comes by, two streets off
        m = samples(6.0)
        roll = noise(rng, m, 330, 1.6) * np.hanning(m) * (1 + 0.5 * np.sin(2 * np.pi * 3.1 * clock(m)))
        place(rng, x, start, far(roll, 900), 0.5)
    for at in np.concatenate([5.0 + 0.62 * np.arange(6), 17.0 + 0.6 * np.arange(7)]):          # a carpenter planes a board
        m = samples(0.34)
        add(x[1], at, far(sweep(rng, m, curve(m, (0, 1300), (0.34, 2100)), 0.9) * np.hanning(m), 2000), 0.16, wrap=True)
    for own, pan, starts in ((1.05, 0.25, (1.1, 8.3, 15.9)), (0.95, 0.8, (4.6, 12.2, 21.0))):
        for start in starts:
            at = start
            for _ in range(rng.integers(2, 5)):
                note = sparrow(rng, own)
                for row, side in zip(x, (np.sqrt(1 - pan), np.sqrt(pan))):
                    add(row, at, note, 0.24 * side, wrap=True)
                at += rng.uniform(0.18, 0.4)
    return x


@recipe("AmbDyers")              # the drying yard: wet cloth beats on its poles, drips into the gravel, a vat is stirred
def amb_dyers(rng):
    n = samples(20)
    gust = swell(rng, n, 0.25, 1.0, 9)
    x = 0.45 * wide(rng, n, 250, 2.4, 0.4) * gust + 0.12 * wide(rng, n, 1300, 2.2, 0.2) * gust ** 2
    for at in np.sort(rng.uniform(0, 20, 34)):                       # a length of cloth fills and falls: slow, broad flaps, never sharp
        m = samples(rng.uniform(0.35, 0.7))
        flap = sweep(rng, m, curve(m, (0, 260), (m / SR / 2, 720), (m / SR, 300)), 1.3) * np.hanning(m)
        flap *= 1 + 0.5 * np.sin(2 * np.pi * rng.uniform(6, 11) * clock(m))
        place(rng, x, at, flap, 0.75 * gust[samples(at) % n])
    for at in rng.uniform(0, 20, 95):
        drop = grains(rng, samples(0.08), [0.0], 1250 * near(rng, 0.5), 0.1, 0.008, rise=0.5)
        place(rng, x, at, drop, rng.uniform(0.1, 0.35))
    for start in (3.0, 3.9, 4.8, 13.2, 14.1):
        m = samples(0.9)
        place(rng, x, start, noise(rng, m, 420, 1.2) * np.hanning(m), 0.3)
    return x


@recipe("AmbMarket")             # the evening market: low voices close by, bowls, oil in a pan, paper lamps in the wind
def amb_market(rng):
    n = samples(24)
    x = 2.0 * duller(babble(rng, n, 20, 110, 240), 1900) + 1.8 * duller(babble(rng, n, 24, 100, 270), 800)
    x += 0.2 * wide(rng, n, 300, 2.4, 0.4) * swell(rng, n, 0.4, 1.0, 6)
    pan = wide(rng, n, 3300, 1.8, 0.5) * swell(rng, n, 0.0, 1.0, 8) ** 2                       # frying
    x += 0.055 * pan
    for at in rng.uniform(0, 24, 13):                                # earthenware set down on a board
        bowl = ring(samples(0.12), np.array([620, 1180, 1960]) * near(rng, 0.3), (1, 0.6, 0.3), (0.02, 0.014, 0.008), rng)
        place(rng, x, at, tilt(bowl, lambda f: lowpass(f, 1800)), rng.uniform(0.2, 0.45))
    return x


@recipe("AmbStore")              # lanes between store houses at night: a draught along plaster, a gutter, straw that shifts, mice
def amb_store(rng):
    n = samples(20)
    draught = swell(rng, n, 0.25, 1.0, 8)
    x = 0.6 * wide(rng, n, 190, 1.8, 0.5) * draught + 0.18 * wide(rng, n, 560, 0.35, 0.5) * draught ** 2 + 0.06 * wide(rng, n, 2300, 2.0, 0.1) * draught
    at = 0.3
    while at < 19.8:                                                 # one gutter, far down the lane: drops at their own pace
        place(rng, x, at, grains(rng, samples(0.1), [0.0], 980 * near(rng, 0.08), 0.05, 0.010, rise=0.4), 0.7)
        at += rng.uniform(0.7, 1.5)
    for at in rng.uniform(0, 20, 7):
        m = samples(0.6)
        place(rng, x, at, grains(rng, m, 0.5 * rng.beta(1.5, 1.5, 45), 2100, 0.5, 0.0014), 0.4)
    return x + crickets(rng, n, ((4120, 29.0, 0.2),), 0.05)


@recipe("AmbLedger")             # inside the ledger house: still air, a lamp, old boards, somewhere a page and a brush
def amb_ledger(rng):
    n = samples(24)
    x = 0.42 * wide(rng, n, 175, 1.4, 0.7) * swell(rng, n, 0.6, 1.0, 5) + 0.22 * wide(rng, n, 620, 2.2, 0.3) * swell(rng, n, 0.5, 1.0, 6)
    x += 0.10 * wide(rng, n, 340, 0.3, 0.6) * swell(rng, n, 0.0, 1.0, 7)                       # wind under the eaves
    for at in (2.6, 9.9, 15.2, 21.5):                                # one board gives, slowly and low: nothing like a drawn cord
        m = samples(0.5)
        groan = tone(np.full(m, 118.0) * curve(m, (0, 1.0), (0.5, 0.86)), 0.7 ** np.arange(8)) * np.hanning(m) * (1 + 0.5 * noise(rng, m, 22, 0.8))
        place(rng, x, at, groan, 0.22)
    for at in (5.2, 12.4, 18.7):
        place(rng, x, at, tilt(paper_turn(rng), lambda f: lowpass(f, 1700)), 0.6)
    for start in (6.8, 13.5, 19.9):
        for i in range(4):
            place(rng, x, start + 0.8 * i, tilt(brush_write(rng), lambda f: lowpass(f, 2200)), 0.3)
    return x


@recipe("AmbCourt")              # the court at night: raked sand, four stone lamps, pines on the terrace, crickets that have gone almost silent
def amb_court(rng):
    n = samples(24)
    gust = swell(rng, n, 0.2, 1.0, 6)
    x = 0.45 * wide(rng, n, 210, 2.0, 0.4) * gust + 0.30 * wide(rng, n, 1050, 1.6, 0.25) * gust ** 2                     # needles
    for _ in range(4):                                               # the lamps lick at their paper
        pan, lick = rng.uniform(0.1, 0.9), noise(rng, n, 160, 1.2) * swell(rng, n, 0.0, 1.0, 40) ** 3
        x += 0.16 * np.stack([np.sqrt(1 - pan) * lick, np.sqrt(pan) * lick])
    return x + crickets(rng, n, ((3950, 24.0, 0.78), (4480, 33.0, 0.15)), 0.035)


@recipe("AmbSlope")              # an old field in mist: long grass, water in it, one bird that calls and does not come nearer
def amb_slope(rng):
    n = samples(24)
    gust = swell(rng, n, 0.2, 1.0, 8)
    x = 0.35 * wide(rng, n, 230, 2.2, 0.4) * gust + 0.32 * wide(rng, n, 1900, 1.9, 0.2) * gust ** 2 + 0.10 * wide(rng, n, 3900, 1.2, 0.1) * gust ** 3
    for at in rng.uniform(0, 24, 26):
        place(rng, x, at, grains(rng, samples(0.08), [0.0], 1100 * near(rng, 0.4), 0.1, 0.007, rise=0.4), rng.uniform(0.05, 0.16))
    for start in (4.0, 16.2):                                        # a plover, thin: two notes that sink
        for i in range(2):
            place(rng, x, start + 0.9 * i, far(whistle(((0, 2300), (0.4, 2050), (1, 1500)), 0.55), 2100), 0.10)
    return x
