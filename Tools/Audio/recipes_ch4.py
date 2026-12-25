"""The sounds of chapter 4: a long blade, a war drum, banners, men who change sides, a boat, and places full of cloth and mist.
Same rules as recipes.py, which registers them. The music is in music_ch4.py.

What carries information and must stay as it is:
- DrumBeat is a rule that can be heard: from this tick on his men are quicker, and a cut does not stop them. It is lower than WarnHeavy, both sticks
  strike it one behind the other, and it does not sink. DrumStrokes has the first two of the three strokes that name the men, on the ticks 20 and 40 of
  the wind-up; the third is the beat itself. DrumDead is the same stick on the same skin, and nothing answers.
- MonkWide lies level from beginning to end, MonkHigh climbs and then hangs there. Whoever looks elsewhere can still tell them apart.
- ManAnswers is a man who fights for the other side from now on. Low, Mid and High are three men: each keeps his voice.
- HigakiCall is an order, HigakiCallPole the one that points at the pole, HigakiNames are the names of his own men, and nobody answers the last of them.
  Voices without words, as in chapters 2 and 3.
- GunBehind is the first shot of the chapter. It cuts a sentence off, so nothing comes before it.
"""
import numpy as np

from recipes import near, place, recipe, scatter, snap, swell, thud, wide
from recipes_ch2 import answer, burst, far, mouth, sparrow
from recipes_ch3 import babble, duller
from synth import SR, add, bell, clock, curve, decay, drive, grains, highpass, lowpass, noise, ring, samples, sweep, tilt, tone


# ---- The monk: hemp and a long blade ----

@recipe("MonkWide")              # he draws the blade round behind him, a hand above the ground: broad hemp, all of it at one height, and it goes round
def monk_wide(rng):
    n, v = samples(0.72), near(rng, 0.06)
    turns = 1 + 0.42 * np.sin(2 * np.pi * np.cumsum(curve(n, (0, 5.5), (0.72, 8.5))) / SR)
    x = noise(rng, n, 330 * v, 1.3) * bell(n, 0.42, 0.2, 0.14) * turns + 0.35 * noise(rng, n, 880 * v, 1.1) * bell(n, 0.42, 0.16, 0.1)
    x += 0.22 * noise(rng, n, 2450 * v, 0.5) * bell(n, 0.43, 0.14, 0.09)                       # the edge, level like the rest
    add(x, 0, ring(samples(0.12), np.array([215, 402, 745]) * v, (1, 0.8, 0.4), (0.024, 0.017, 0.01), rng), 0.55)          # the shaft leaves his shoulder
    return x


@recipe("MonkBack")              # the shaft turns over in his hands, and the blade comes back
def monk_back(rng):
    n, v = samples(0.5), near(rng, 0.06)
    x = 0.8 * noise(rng, n, 760 * v, 1.2) * bell(n, 0.1, 0.05, 0.07) * (1 + 0.5 * noise(rng, n, 60, 0.8))
    x += 0.8 * noise(rng, n, 330 * v, 1.3) * bell(n, 0.3, 0.09, 0.09)
    for at, g in ((0.0, 0.7), (0.135, 1.0)):
        add(x, at, ring(samples(0.1), np.array([232, 431, 790]) * v, (1, 0.8, 0.4), (0.02, 0.015, 0.009), rng), 0.8 * g)
    return add(x, 0.135, ring(samples(0.2), np.array([1730, 2890, 4300]) * v, (1, 0.6, 0.3), (0.05, 0.036, 0.02), rng), 0.16)


@recipe("MonkHigh")              # both sleeves slide up, the blade climbs, and hangs above everybody for as long as it takes to breathe out
def monk_high(rng):
    n, v = samples(0.75), near(rng, 0.06)
    climb = v * curve(n, (0, 330), (0.46, 1650), (0.75, 1700))
    x = sweep(rng, n, climb, 1.0) * curve(n, (0, 0.12), (0.3, 0.7), (0.44, 1), (0.52, 0.12), (0.62, 0), (0.75, 0))
    x *= 1 + 0.35 * np.sin(2 * np.pi * np.cumsum(curve(n, (0, 9), (0.46, 19), (0.75, 19))) / SR)
    add(x, 0, ring(samples(0.1), np.array([215, 402, 745]) * v, (1, 0.8, 0.4), (0.02, 0.015, 0.009), rng), 0.5)
    return add(x, 0.45, ring(samples(0.29), np.array([2130, 3380, 4760]) * v, (1, 0.7, 0.35), (0.075, 0.05, 0.03), rng), 0.30)


@recipe("MonkStands")            # he sets the foot of the shaft on the ground before the drummer: iron on earth, and he does not move again
def monk_stands(rng):
    n, v = samples(0.42), near(rng, 0.08)
    x = 1.2 * thud(rng, n, 215, 112, 0.034)
    add(x, 0, ring(samples(0.3), np.array([410, 905, 1620]) * v, (1, 0.55, 0.3), (0.05, 0.032, 0.018), rng), 0.55)
    x += 0.35 * noise(rng, n, 620 * v, 1.6) * bell(n, 0.13, 0.05, 0.08)
    return add(x, 0.004, grains(rng, samples(0.2), scatter(rng, 26, 0.0, 0.04), 1900, 0.6, 0.002), 0.25)


# ---- The drum. It hangs at his belly and is as wide as his arm is long. A skin gives other tones than a string: their ratios are those of a drumhead ----

HEAD = np.array([1, 1.594, 2.136, 2.296, 2.653, 2.918, 3.6, 4.06])


def head(rng, n, pitch, long, slap=1.0):
    """One stick on a tight skin over a wooden shell. It keeps its pitch: that is how it differs from the drum of a warning, which sinks."""
    x = ring(n, HEAD * pitch, (0.8, 1, 0.95, 0.85, 0.7, 0.55, 0.4, 0.3), long * np.array([1, 0.72, 0.6, 0.55, 0.46, 0.4, 0.3, 0.24]), rng)
    x += 1.1 * ring(n, np.array([388, 602, 935, 1420]) * near(rng, 0.03), (1, 0.9, 0.7, 0.4), (0.11, 0.085, 0.06, 0.035), rng)           # the shell answers, a tub of zelkova
    add(x, 0, snap(rng, samples(0.12), 1250, 2.2, 0.016), 1.5 * slap)
    return add(x, 0, thud(rng, samples(0.2), 1.08 * pitch, pitch, 0.05), 0.7)


@recipe("DrumBeat")              # both sticks, one on the heels of the other, and the skin goes on for half a second
def drum_beat(rng):
    n, v = samples(1.05), near(rng, 0.02)
    x = np.zeros(n)
    add(x, 0, head(rng, samples(1.0), 116 * v, 0.32, 1.3), 1.0)
    add(x, 0.13, head(rng, samples(0.9), 116 * v, 0.28, 0.9), 0.72)
    x += 0.30 * noise(rng, n, 1900, 1.6) * decay(n, 0.09, 0.002)                               # the cords round it shiver
    return drive(x, 1.5) * curve(n, (0, 1), (0.75, 1), (1.05, 0))


@recipe("DrumStrokes")           # two of the three strokes that name the men: near the rim, dry, the second harder than the first
def drum_strokes(rng):
    n, v = samples(0.98), near(rng, 0.02)
    x = 0.05 * sweep(rng, n, curve(n, (0, 500), (0.3, 900), (0.98, 600)), 1.4) * bell(n, 0.22, 0.1, 0.08)                 # his sleeves go up
    for at, g in ((20 / 60, 0.72), (40 / 60, 1.0)):
        add(x, at, head(rng, samples(0.31), 132 * v, 0.13, 1.5), g)
    return drive(x, 1.4) * curve(n, (0, 1), (0.9, 1), (0.98, 0))


@recipe("DrumDead")              # the stick falls on the skin, and the skin does not answer: a knock as on a wet sack. He looks down at it
def drum_dead(rng):
    n = samples(0.26)
    x = 0.9 * thud(rng, n, 235, 172, 0.022)
    add(x, 0, snap(rng, samples(0.1), 520 * near(rng, 0.1), 1.5, 0.014), 0.7)
    return add(x, 0.1, snap(rng, samples(0.1), 430 * near(rng, 0.1), 1.5, 0.012), 0.22)


@recipe("GearShakes")            # what hangs on a man who hears it jumps with the beat: scabbard on plate, cords, a buckle
def gear_shakes(rng):
    n, v = samples(0.34), near(rng, 0.12)
    x = 0.5 * noise(rng, n, 900 * v, 1.5) * decay(n, 0.03, 0.002)
    for at, g in ((0.0, 1.0), (rng.uniform(0.05, 0.07), 0.6), (rng.uniform(0.11, 0.14), 0.3)):
        add(x, at, ring(samples(0.1), np.array([640, 1180, 2020, 2900]) * near(rng, 0.2), (1, 0.8, 0.5, 0.25), (0.018, 0.014, 0.01, 0.006), rng), g)
    return add(x, 0.01, grains(rng, samples(0.2), scatter(rng, 18, 0.0, 0.05), 2300, 0.5, 0.0018), 0.2)


# ---- Higaki: a whole armour that runs ----

PLATES = np.array([905, 1480, 2230, 3080, 4300])


def plates(rng, n, count, spread, gain=1.0):
    """The laces of an armour give and its rows knock together, more at first and then fewer."""
    x = np.zeros(n)
    for at in np.minimum(scatter(rng, count, 0.0, spread), n / SR - 0.08):
        add(x, at, ring(samples(0.08), PLATES * near(rng, 0.4), (0.7, 1, 0.7, 0.4, 0.2), (0.016, 0.014, 0.011, 0.008, 0.005), rng), gain * rng.uniform(0.3, 1.0))
    return x


@recipe("HigakiRun")             # two seconds, as long as he may run: heavy feet at one pace, the plates with them, and the air that he pushes before him
def higaki_run(rng):
    n, v = samples(2.1), near(rng, 0.05)
    x = 0.42 * sweep(rng, n, v * curve(n, (0, 260), (0.5, 520), (2.1, 560)), 1.6) * curve(n, (0, 0.2), (0.45, 1), (1.95, 1), (2.1, 0))
    at, step, foot = 0.0, 0.205, 0
    while at < 1.98:
        add(x, at, thud(rng, samples(0.17), 150 - 12 * (foot % 2), 58, 0.045), 1.5)
        add(x, at, snap(rng, samples(0.09), 560 * v * near(rng, 0.2), 1.8, 0.016), 0.6)
        add(x, at + 0.012, plates(rng, samples(0.16), 5, 0.03), 0.34)
        at, step, foot = at + step * near(rng, 0.03), max(0.162, step * 0.96), foot + 1
    return x * curve(n, (0, 1), (2.0, 1), (2.1, 0))


@recipe("HigakiTurns")           # he ploughs to a stand, the plates swing on, and the butt of the spear is set down on the other side
def higaki_turns(rng):
    n, v = samples(0.66), near(rng, 0.06)
    x = 0.9 * sweep(rng, n, v * curve(n, (0, 1150), (0.26, 520), (0.66, 420)), 1.4) * curve(n, (0, 0.8), (0.05, 1), (0.24, 0.35), (0.3, 0), (0.66, 0)) * (1 + 0.5 * noise(rng, n, 34, 1.0))
    add(x, 0, thud(rng, samples(0.2), 160, 66, 0.05), 1.0)
    add(x, 0.05, plates(rng, samples(0.4), 11, 0.1), 0.45)
    add(x, 0.41, ring(samples(0.2), np.array([240, 452, 830]) * v, (1, 0.8, 0.4), (0.03, 0.022, 0.012), rng), 0.8)
    return add(x, 0.41, thud(rng, samples(0.15), 180, 92, 0.03), 0.8)


@recipe("HigakiHalted")          # something has held him: everything he wears goes on without him, and the breath is driven out of him
def higaki_halted(rng):
    n, v = samples(1.15), near(rng, 0.05)
    x = np.zeros(n)
    add(x, 0, thud(rng, samples(0.4), 185, 60, 0.09), 1.7)
    add(x, 0, snap(rng, samples(0.12), 1500, 2.2, 0.012), 1.1)
    add(x, 0, ring(samples(0.35), PLATES * 0.8 * v, (0.8, 1, 0.7, 0.4, 0.2), (0.07, 0.06, 0.045, 0.03, 0.02), rng), 0.8)
    add(x, 0.03, plates(rng, samples(0.7), 16, 0.16), 0.5)
    m = samples(0.6)
    gasp = noise(rng, m, 1250, 1.8) + 0.8 * tone(np.linspace(150, 96, m) * v * (1 + 0.02 * noise(rng, m, 30, 1.0)), [1 / k ** 0.9 for k in range(1, 18)])
    add(x, 0.09, mouth(gasp, ((560, 160, 1.0), (1150, 220, 0.7), (2500, 300, 0.2))) * curve(m, (0, 0), (0.03, 1), (0.16, 0.6), (0.6, 0)), 0.55)
    return add(x, 0.12, grains(rng, samples(0.6), scatter(rng, 40, 0.0, 0.13), 1500, 0.7, 0.003), 0.25)


# ---- Voices. No words: a buzz through a mouth that opens and closes, as in chapter 2 ----

O, A, E = ((470, 100, 1.0), (840, 120, 0.7), (2450, 220, 0.14)), ((760, 130, 1.0), (1190, 150, 0.85), (2600, 240, 0.26)), ((430, 100, 0.8), (1880, 190, 0.95), (2700, 240, 0.42))


def shout(rng, pitch, syllables, rough=0.3, breath=0.3, soft=0.7):
    """`syllables`: (when, how long, semitones at its beginning, in its middle, at its end, vowel, weight). Every one of them starts with a breath, as after an h or a k."""
    x = np.zeros(samples(max(at + length for at, length, *_ in syllables) + 0.02))
    for at, length, low, top, last, vowel, weight in syllables:
        n = samples(length)
        steps = curve(n, (0, low), (0.28 * length, top), (0.7 * length, top - 0.3), (length, last))
        f = pitch * 2 ** (steps / 12) * (1 + 0.010 * noise(rng, n, 24, 1.6)) * (1 + 0.010 * np.sin(2 * np.pi * 5.8 * clock(n)) * np.clip((clock(n) - 0.18) / 0.15, 0, 1))
        half = np.sin(np.pi * np.cumsum(f) / SR)                                                     # every other beat of the cords is weaker: a throat under strain
        buzz = tone(f, [1 / k ** soft for k in range(1, 30)]) * (1 + rough * half)
        buzz += (breath + 0.9 * np.exp(-clock(n) / 0.014)) * noise(rng, n, 1900, 2.4) * np.sqrt(np.mean(buzz ** 2))
        sung = mouth(buzz, vowel)
        sung *= curve(n, (0, 0), (0.012, 0.8), (0.05, 1), (0.62 * length, 0.9), (length, 0)) / np.sqrt(np.mean(sung ** 2))
        add(x, at, sung, weight)
    return x


def across(rng, x, first=0.21, gain=0.10):
    """A shout over an open field: the far edge gives a little of it back."""
    out = np.zeros(len(x) + samples(0.4))
    out[:len(x)] = x
    return answer(rng, out, first, 0.13, 2, 1300, gain)


MEN = {"Low": (92, O, 0.45, 0.80), "Mid": (131, A, 0.30, 0.72), "High": (187, E, 0.18, 0.66)}


def man_answers(who):
    pitch, vowel, rough, soft = MEN[who]

    def make(rng):
        length = 0.30 * near(rng, 0.12)
        return shout(rng, pitch * near(rng, 0.02), ((0.0, length, -2.0, 2.2 + rng.uniform(-0.3, 0.3), -2.5, vowel, 1.0),), rough, 0.35, soft)
    return make


for _who in MEN:                 # one syllable from somebody who has just stood up: yes, here
    recipe("ManAnswers" + _who)(man_answers(_who))


HIGAKI = 118                     # Hz: a big chest, and an order that has to carry over a field


@recipe("HigakiCall")            # one more of his men has to stand up: a short note, and a long one that is thrown after it
def higaki_call(rng):
    v = near(rng, 0.015)
    return across(rng, shout(rng, HIGAKI * v, ((0.0, 0.16, 2, 4, 3, O, 0.75), (0.19, 0.50, 5, 9.2, 5.5, A, 1.0)), 0.42, 0.28, 0.62))


@recipe("HigakiCallPole")        # to the pole: three short ones on one height, and the last thrown up to where it points
def higaki_call_pole(rng):
    v = near(rng, 0.015)
    return across(rng, shout(rng, HIGAKI * v, ((0.0, 0.14, 4, 5, 4, O, 0.75), (0.17, 0.14, 4, 5, 4, A, 0.8), (0.34, 0.15, 4, 5, 5, O, 0.85), (0.53, 0.72, 8, 13.0, 9, A, 1.0)), 0.5, 0.28, 0.6))


@recipe("HigakiNames")           # the pole lies there. He calls four names, two syllables each, and waits behind the last one
def higaki_names(rng):
    v, spoken = near(rng, 0.015), []
    for at, (first, second), lift, g in ((0.0, (A, A), 0, 1.0), (0.56, (E, O), 1.0, 1.0), (1.12, (O, A), -0.5, 0.95), (1.78, (O, E), 0.5, 0.8)):
        spoken += [(at, 0.15, 2 + lift, 4 + lift, 3 + lift, first, 0.85 * g), (at + 0.165, 0.27, 3 + lift, 5.2 + lift, 0.5 + lift, second, g)]
    return across(rng, shout(rng, HIGAKI * v, spoken, 0.30, 0.40, 0.72), 0.23, 0.12)


# ---- Poles and cloth. The player's own banner is as high as a door and light; that of the field takes two men ----

def flaps(rng, n, times, pitch, sharp=1.0):
    """Cloth that is thrown over by the wind: each time it fills with a soft push, and its edge cracks."""
    x = np.zeros(n)
    for at in times:
        m = samples(rng.uniform(0.13, 0.22))
        f = pitch * near(rng, 0.2)
        add(x, at, sweep(rng, m, curve(m, (0, 0.6 * f), (0.05, 1.5 * f), (m / SR, 0.8 * f)), 1.4) * bell(m, 0.05, 0.03, 0.05) * curve(m, (0, 0), (0.02, 1), (m / SR - 0.02, 1), (m / SR, 0)), rng.uniform(0.6, 1.0))
        m = samples(0.06)                                            # the edge: not struck, so it takes some milliseconds as well
        add(x, at + 0.040, noise(rng, m, 3.0 * f, 1.4) * curve(m, (0, 0), (0.005, 1), (0.06, 0)) ** 2, 0.55 * sharp * rng.uniform(0.5, 1.0))
    return x


def driven(rng, n, wood, low, deep):
    """The foot of a pole goes into the earth: wood that is struck from above, the ground, and what it throws up."""
    x = ring(n, np.array([1, 2.05, 3.4, 5.3]) * wood, (1, 0.85, 0.5, 0.3), np.array([0.075, 0.05, 0.03, 0.018]) * (1 + deep), rng)
    add(x, 0, thud(rng, samples(0.45), 2.3 * low, low, 0.07 * (1 + deep)), 1.3 + 0.5 * deep)
    add(x, 0, snap(rng, samples(0.14), 620, 1.9, 0.02), 0.9)
    return add(x, 0.01, grains(rng, samples(0.45), scatter(rng, 46, 0.0, 0.08), 1350, 0.7, 0.003), 0.3)


@recipe("BannerPlant")           # one hard thrust, the pole stands and hums, and the cloth opens above him: twice
def banner_plant(rng):
    n, v = samples(0.95), near(rng, 0.05)
    x = driven(rng, n, 236 * v, 74, 0.0)
    x += 0.25 * tone(np.full(n, 118 * v), (1, 0.6, 0.35)) * (1 + 0.7 * np.sin(2 * np.pi * 15 * clock(n))) * decay(n, 0.16, 0.02)
    return add(x, 0, flaps(rng, n, (0.16, 0.41), 640 * v), 0.8)


@recipe("BannerPull")            # and out again: the earth lets go, the cloth wraps itself round the pole
def banner_pull(rng):
    n, v = samples(0.72), near(rng, 0.06)
    x = noise(rng, n, 430 * v, 1.6) * curve(n, (0, 0.5), (0.09, 1), (0.13, 0.15), (0.3, 0), (0.72, 0)) * (1 + 0.4 * noise(rng, n, 40, 1.0))
    add(x, 0.1, thud(rng, samples(0.12), 190, 260, 0.022), 0.9)
    add(x, 0.1, ring(samples(0.2), np.array([262, 540, 905]) * v, (1, 0.7, 0.35), (0.04, 0.028, 0.016), rng), 0.7)
    x += 0.7 * sweep(rng, n, v * curve(n, (0, 500), (0.3, 1150), (0.72, 520)), 1.4) * bell(n, 0.33, 0.1, 0.13)
    return add(x, 0.1, grains(rng, samples(0.4), scatter(rng, 30, 0.0, 0.08), 1500, 0.6, 0.0026), 0.25)


def struck_pole(rng, n, wood, cloth, v):
    x = ring(n, np.array([1, 1.98, 3.3, 5.4, 8.1]) * wood * v, (1, 0.95, 0.6, 0.35, 0.2), (0.075, 0.055, 0.034, 0.02, 0.012), rng)
    add(x, 0, snap(rng, samples(0.05), 1900, 2.1, 0.005), 0.9)
    add(x, 0, thud(rng, samples(0.2), 2.0 * 90, 90, 0.035), 0.6)
    return add(x, 0, flaps(rng, n, (0.05, 0.19), cloth * v, 0.6), 0.45)


@recipe("BannerHit")             # a blade in the pole of the player's banner: wood, and above it the cloth jumps
def banner_hit(rng):
    return struck_pole(rng, samples(0.48), 285, 700, near(rng, 0.06))


@recipe("PoleHit")               # the same with the big one: a trunk that takes three of them
def pole_hit(rng):
    return struck_pole(rng, samples(0.6), 158, 420, near(rng, 0.05)) + 0.0


def felled(rng, n, wood, cloth, lands, heavy):
    """A pole breaks, leans over, and the cloth comes down on everything."""
    x = np.zeros(n)
    for at, g in ((0.0, 1.3), (0.05, 0.8), (0.11, 0.7), (0.2, 0.45)):
        at += rng.uniform(0, 0.008)
        add(x, at, snap(rng, samples(0.1), 1500 * near(rng, 0.35), 1.9, 0.011), g)
        add(x, at, ring(samples(0.16), np.array([1, 2.1, 3.6]) * wood * near(rng, 0.2), (1, 0.8, 0.4), (0.04, 0.028, 0.016), rng), 0.9 * g)
    down = curve(n, (0, 0.2), (lands * 0.6, 0.7), (lands, 1), (lands + 0.10, 0.2), (n / SR, 0))
    x += 0.75 * sweep(rng, n, curve(n, (0, cloth * 0.6), (lands, cloth * 1.7), (n / SR, cloth * 0.7)), 1.5) * down * (1 + 0.4 * np.sin(2 * np.pi * 8.5 * clock(n)))
    add(x, lands, thud(rng, samples(0.35), 2.2 * 66, 66, 0.08), 1.0 + heavy)
    add(x, lands, ring(samples(0.2), np.array([1, 2.05, 3.3]) * wood * 1.2, (1, 0.7, 0.4), (0.045, 0.03, 0.018), rng), 0.8)
    return add(x, lands + 0.02, noise(rng, samples(0.35), cloth, 1.7) * decay(samples(0.35), 0.075, 0.01), 0.55)


@recipe("BannerFall")            # his own banner has been cut down
def banner_fall(rng):
    return felled(rng, samples(1.05), 250, 620, 0.47, 0.0)


@recipe("PoleFall")              # that of the field: it takes its time, and is heavy when it comes
def pole_fall(rng):
    return felled(rng, samples(1.75), 142, 390, 0.88, 0.9)


@recipe("BannerLeft")            # he lets it stand there and goes: a cord is torn loose, and the free cloth beats the pole
def banner_left(rng):
    n, v = samples(1.0), near(rng, 0.06)
    x = 0.8 * sweep(rng, n, v * curve(n, (0, 900), (0.07, 2600), (1.0, 1500)), 1.0) * curve(n, (0, 0.4), (0.06, 1), (0.09, 0), (1.0, 0))
    x += flaps(rng, n, 0.14 + np.array([0.0, 0.17, 0.31, 0.5, 0.66]) + rng.uniform(-0.02, 0.02, 5), 660 * v, 1.3)
    for at in (0.36, 0.71):
        add(x, at, ring(samples(0.09), np.array([310, 640, 1080]) * v, (1, 0.7, 0.35), (0.018, 0.013, 0.008), rng), 0.35)
    return x


@recipe("ClothFlap")             # a banner that stands in the wind: it fills, turns over, and is still again
def cloth_flap(rng):
    n = samples(0.75)
    x = flaps(rng, n, np.sort(rng.uniform(0.1, 0.5, 3)), 520 * near(rng, 0.2), 0.6)
    return x + 0.8 * sweep(rng, n, curve(n, (0, 380), (0.3, 640), (0.75, 420)), 1.4) * bell(n, 0.28, 0.13, 0.2) * near(rng, 0.2) + 0.5 * noise(rng, n, 420, 1.5) * decay(n, 0.12, 0.004)


@recipe("ClothFire")             # the fallen banner goes up in one breath: cloth burns quicker than wood, and quieter
def cloth_fire(rng):
    n = samples(1.15)
    x = sweep(rng, n, curve(n, (0, 240), (0.16, 1000), (0.5, 520), (1.15, 380)), 1.8) * curve(n, (0, 0.3), (0.13, 1), (0.42, 0.4), (1.15, 0)) * (1 + 0.4 * noise(rng, n, 17, 1.2))
    add(x, 0, flaps(rng, n, (0.02, 0.19, 0.33), 480), 0.55)
    for at in np.sort(rng.uniform(0.1, 0.95, 20)):
        add(x, at, snap(rng, samples(0.04), 2300 * near(rng, 0.6), 1.6, 0.0035), rng.uniform(0.2, 0.6))
    return x


@recipe("PoleLift")              # he tears it out of the ground and has it on his shoulder: roots, earth, and as much cloth as a sail
def pole_lift(rng):
    n, v = samples(1.25), near(rng, 0.05)
    x = 1.1 * noise(rng, n, 390 * v, 1.9) * curve(n, (0, 0.5), (0.05, 1), (0.2, 0.7), (0.27, 0.05), (0.5, 0), (1.25, 0)) * (1 + 0.5 * noise(rng, n, 26, 1.0))
    for at in np.concatenate([[0.0], np.sort(rng.uniform(0.03, 0.24, 6))]):
        add(x, at, snap(rng, samples(0.06), 1000 * near(rng, 0.4), 1.6, 0.007), rng.uniform(0.5, 1.1))
    add(x, 0.25, grains(rng, samples(0.7), scatter(rng, 60, 0.0, 0.12), 1200, 0.7, 0.004), 0.4)
    add(x, 0.55, ring(samples(0.25), np.array([152, 318, 520]) * v, (1, 0.8, 0.4), (0.05, 0.036, 0.02), rng), 1.0)          # it lands on his shoulder
    add(x, 0.55, plates(rng, samples(0.3), 6, 0.05), 0.35)
    return add(x, 0, flaps(rng, n, (0.3, 0.62, 0.86), 400 * v, 1.2), 1.0)


@recipe("PolePlant")             # driven in with everything he weighs. From now on the ground round it is his
def pole_plant(rng):
    n, v = samples(1.35), near(rng, 0.04)
    x = driven(rng, n, 138 * v, 54, 0.8)
    add(x, 0.02, plates(rng, samples(0.35), 9, 0.05), 0.4)
    return add(x, 0, flaps(rng, n, (0.2, 0.52, 0.83), 390 * v, 1.2), 0.95)


@recipe("FieldTaken")            # it has another master: somebody has turned the cloth round on its pole, and all of it swings over with one crack
def field_taken(rng):
    n, v = samples(1.3), near(rng, 0.04)
    x = 0.7 * noise(rng, n, 520 * v, 1.5) * bell(n, 0.07, 0.05, 0.09) * (1 + 0.5 * noise(rng, n, 45, 0.8))
    add(x, 0, ring(samples(0.2), np.array([176, 362, 610]) * v, (1, 0.8, 0.4), (0.05, 0.035, 0.02), rng), 0.8)
    x += 0.9 * sweep(rng, n, v * curve(n, (0, 260), (0.4, 900), (1.3, 420)), 1.5) * bell(n, 0.38, 0.16, 0.08)
    add(x, 0.42, snap(rng, samples(0.12), 1500 * v, 2.0, 0.014), 1.3)
    add(x, 0.42, thud(rng, samples(0.25), 170, 84, 0.05), 0.9)
    return add(x, 0, flaps(rng, n, (0.66, 0.92), 430 * v), 0.6)


# ---- Men who sit, stand up and turn round ----

@recipe("MenSit")                # both knees on grass, the plates settle, a shaft is laid down
def men_sit(rng):
    n, v = samples(0.85), near(rng, 0.08)
    x = np.zeros(n)
    for at, g in ((0.0, 0.8), (rng.uniform(0.15, 0.19), 1.0)):
        add(x, at, thud(rng, samples(0.22), 128, 70, 0.05), g)
        add(x, at, noise(rng, samples(0.2), 1500 * v, 1.6) * bell(samples(0.2), 0.03, 0.02, 0.06), 0.3 * g)
    add(x, 0.16, plates(rng, samples(0.35), 8, 0.08), 0.35)
    add(x, 0.47, ring(samples(0.2), np.array([262, 505, 860]) * v, (1, 0.8, 0.4), (0.035, 0.025, 0.014), rng), 0.55)
    return add(x, 0.53, ring(samples(0.15), np.array([270, 520, 880]) * v, (1, 0.8, 0.4), (0.03, 0.02, 0.012), rng), 0.3)


@recipe("MenRise")               # a hand on the knee, the plates hang straight again, one foot is set beside the other
def men_rise(rng):
    n, v = samples(0.7), near(rng, 0.08)
    x = 0.7 * sweep(rng, n, v * curve(n, (0, 520), (0.35, 1100), (0.7, 700)), 1.5) * bell(n, 0.2, 0.12, 0.13)
    add(x, 0, plates(rng, samples(0.45), 12, 0.13), 0.55)
    add(x, 0, snap(rng, samples(0.05), 1200 * v, 1.6, 0.008), 0.5)      # a hand on the knee
    for at, g in ((0.36, 0.8), (0.5, 0.65)):
        add(x, at, thud(rng, samples(0.16), 130, 76, 0.036), g)
        add(x, at, noise(rng, samples(0.15), 1500 * v, 1.5) * bell(samples(0.15), 0.02, 0.012, 0.045), 0.25 * g)
    return x


@recipe("HatOff")                # the red hat is torn off and rolls away, and a cord is pulled tight round his head
def hat_off(rng):
    n, v = samples(1.05), near(rng, 0.08)
    x = 0.8 * noise(rng, n, 2100 * v, 1.4) * curve(n, (0, 0.6), (0.03, 1), (0.08, 0), (1.05, 0))
    add(x, 0.64, ring(samples(0.12), np.array([330, 590, 1040]) * v, (1, 0.8, 0.5), (0.018, 0.013, 0.008), rng), 0.55)      # lacquer on the ground: it has fallen as far as from his head
    add(x, 0.64, grains(rng, samples(0.25), scatter(rng, 24, 0.0, 0.05), 2700, 0.5, 0.0014), 0.3)
    m = samples(0.13)
    return add(x, 0.34, sweep(rng, m, v * curve(m, (0, 1500), (0.13, 3300)), 0.8) * curve(m, (0, 0), (0.03, 0.35), (0.10, 1), (0.115, 0), (0.13, 0)), 0.6)


# ---- Things on the field ----

@recipe("CartBreak")             # a cart full of rice goes over: boards, one wheel that rolls away, and sacks
def cart_break(rng):
    n, v = samples(1.9), near(rng, 0.05)
    x = np.zeros(n)
    for at, g in ((0.0, 1.4), (0.04, 1.0), (0.1, 0.9), (0.19, 0.7), (0.32, 0.5)):
        at += rng.uniform(0, 0.012)
        add(x, at, ring(samples(0.25), np.array([148, 305, 560, 940]) * v * near(rng, 0.25), (1, 0.95, 0.55, 0.3), (0.07, 0.05, 0.028, 0.016), rng), g)
        add(x, at, snap(rng, samples(0.1), 1500 * near(rng, 0.35), 2.0, 0.012), 1.1 * g)
    for at, g in ((0.12, 1.0), (0.3, 0.8), (0.42, 0.6)):             # sacks
        add(x, at, thud(rng, samples(0.3), 140, 62, 0.07), 1.2 * g)
        add(x, at, noise(rng, samples(0.3), 780 * v, 1.7) * decay(samples(0.3), 0.06, 0.004), 0.5 * g)
    at, step = 0.62, 0.13
    while at < 1.7:                                                  # the wheel: its rim goes over every stone, slower and slower
        add(x, at, ring(samples(0.1), np.array([205, 420, 735]) * v * near(rng, 0.06), (1, 0.8, 0.4), (0.022, 0.016, 0.009), rng), 0.55 * (1.75 - at))
        at, step = at + step * near(rng, 0.12), step * 1.13
    return add(x, 0.1, grains(rng, samples(1.4), 1.3 * rng.beta(1.2, 2.6, 260), 3000, 0.4, 0.0016), 0.35)                   # rice runs out


@recipe("RopeTaut")              # the boat pulls at its rope: water drips from it while it straightens, and the post answers
def rope_taut(rng):
    n, v = samples(1.3), near(rng, 0.05)
    x, at = np.zeros(n), 0.0
    while at < 0.6:                      # strands that slip past each other, slower as it tightens
        add(x, at, ring(samples(0.05), np.array([232, 415, 730, 1240]) * v * (1 + 0.35 * at), (0.7, 1, 0.8, 0.4), (0.011, 0.009, 0.007, 0.004), rng), 0.5 + 0.6 * at)
        at += rng.uniform(0.8, 1.2) * (0.02 + 0.06 * at)
    add(x, 0.66, ring(samples(0.3), np.array([128, 262, 455, 790]) * v, (1, 0.9, 0.5, 0.25), (0.08, 0.06, 0.035, 0.02), rng), 1.4)
    add(x, 0.66, thud(rng, samples(0.25), 150, 82, 0.05), 0.9)
    drops = np.sort(rng.uniform(0.1, 1.15, 26))
    return add(x, 0, grains(rng, n, drops, 1350, 0.5, 0.007, rise=0.4), 0.4)


def water(rng, n, times, weight):
    """Water that is pushed aside: a soft slap, and the bubbles that close behind it."""
    x = np.zeros(n)
    for at in times:
        m = samples(0.4)
        add(x, at, sweep(rng, m, curve(m, (0, 520), (0.08, 900), (0.4, 420)), 1.7) * bell(m, 0.06, 0.035, 0.1) * curve(m, (0, 0), (0.012, 1), (0.38, 1), (0.4, 0)), weight * rng.uniform(0.7, 1.0))
        add(x, at + 0.05, grains(rng, samples(0.5), rng.uniform(0, 0.4, 34), 820, 0.6, 0.006, rise=0.4), 0.35 * weight)
    return x


@recipe("BoatSways")             # the boat waits: the river lifts it, its rope gives a low groan, and it is set down against the bank
def boat_sways(rng):
    n, v = samples(1.6), near(rng, 0.06)
    x, at = water(rng, n, (0.0, 0.62), 0.9), 0.45
    add(x, 0, snap(rng, samples(0.05), 640 * v, 1.7, 0.009), 0.55)   # a small wave against the planks
    for _ in range(rng.integers(4, 7)):                              # far below the cord of a bow, and too slow for one
        add(x, at, ring(samples(0.09), np.array([118, 236, 395]) * v, (1, 0.7, 0.35), (0.022, 0.015, 0.009), rng), 0.40)
        at += rng.uniform(0.045, 0.085)
    add(x, 1.0, ring(samples(0.25), np.array([98, 176, 282]) * v, (0.9, 1, 0.6), (0.05, 0.04, 0.026), rng), 0.7)
    return x


@recipe("BoatBoards")            # one more: a bare foot on the plank, the hull gives, and the water comes up along it
def boat_boards(rng):
    n, v = samples(1.35), near(rng, 0.07)
    x = np.zeros(n)
    for at, g in ((0.0, 1.0), (0.24, 0.85), (0.47, 0.9)):
        add(x, at, ring(samples(0.25), np.array([112, 188, 296, 452]) * v * near(rng, 0.05), (0.9, 1, 0.8, 0.45), (0.06, 0.05, 0.036, 0.022), rng), g)
        add(x, at, snap(rng, samples(0.06), 720, 1.8, 0.009), 0.4 * g)
    return add(x, 0, water(rng, n, (0.5, 0.86), 0.75))


@recipe("BoatLeaves")            # the rope falls into the water, a pole is set against the bank, and the hull slides off the mud
def boat_leaves(rng):
    n, v = samples(2.4), near(rng, 0.05)
    x = water(rng, n, (0.0, 0.07), 1.0)
    add(x, 0, snap(rng, samples(0.06), 900 * v, 1.8, 0.010), 0.8)      # wet hemp on water
    add(x, 0.55, ring(samples(0.25), np.array([172, 350, 600]) * v, (1, 0.8, 0.4), (0.05, 0.036, 0.02), rng), 0.9)
    m = samples(0.9)
    add(x, 0.6, noise(rng, m, 330 * v, 1.7) * np.hanning(m) * (1 + 0.6 * noise(rng, m, 18, 1.0)), 0.7)
    return add(x, 0, water(rng, n, (1.2, 1.55, 1.93), 0.6))


@recipe("GunBehind")             # one matchlock, close behind him, between broken walls at night. It cuts a sentence off
def gun_behind(rng):
    n = samples(2.2)
    x = np.zeros(n)
    add(x, 0, burst(rng, samples(0.8), 1.15 * near(rng, 0.1), 1.1))
    x = answer(rng, x, 0.062, 0.075, 3, 2300, 0.34)                  # the walls, at once
    return drive(answer(rng, x, 0.55, 0.38, 3, 700, 0.20), 1.8) * curve(n, (0, 1), (1.6, 1), (2.2, 0))                # and the hills after a while


# ---- Where chapter 4 takes place. As before: no shot, clap, drum, bell, whistle or creaking cord, for those mean something ----

def in_the_wind(rng, x, count, pitch, gain, gust):
    """Many banners on poles, near and far: each fills and turns over when a gust comes, none of them for the player."""
    seconds = x.shape[1] / SR
    for at in rng.uniform(0, seconds, count):
        near_by, m = rng.uniform(0.25, 1.0), samples(0.55)
        one = flaps(rng, m, np.sort(rng.uniform(0.0, 0.32, rng.integers(1, 4))), pitch * near(rng, 0.5), 0.35 * near_by)
        place(rng, x, at, tilt(one, lambda f, c=700 + 2600 * near_by: lowpass(f, c)), gain * near_by * gust[samples(at) % x.shape[1]])


def crow(rng, own):
    """Two or three hoarse calls, a long way off."""
    x = np.zeros(samples(1.7))
    at = 0.0
    for _ in range(rng.integers(2, 4)):
        m = samples(0.27)
        f = own * curve(m, (0, 0.92), (0.06, 1.06), (0.27, 0.86)) * (1 + 0.03 * noise(rng, m, 60, 1.0))
        caw = tone(f, [1 / k ** 0.5 for k in range(1, 16)]) + 0.8 * noise(rng, m, 1700, 1.6) * 0.6
        add(x, at, mouth(caw, ((1050, 260, 1.0), (1750, 300, 0.8))) * curve(m, (0, 0), (0.03, 1), (0.18, 0.8), (0.27, 0)))
        at += rng.uniform(0.38, 0.5)
    return tilt(x, lambda f: lowpass(f, 1500))


def snort(rng):
    """A horse on a line: air through soft nostrils."""
    m = samples(0.75)
    lips = np.abs(np.sin(np.pi * np.cumsum(curve(m, (0, 26), (0.75, 15))) / SR)) ** 2
    return noise(rng, m, 620, 1.8) * lips * curve(m, (0, 0), (0.05, 1), (0.3, 0.6), (0.75, 0))


@recipe("AmbCamp")               # a camp of one's own in the morning: canvas, a pot, two horses on a line, men who talk behind a curtain
def amb_camp(rng):
    n = samples(24)
    gust = swell(rng, n, 0.2, 1.0, 9)
    x = 0.5 * wide(rng, n, 240, 2.4, 0.4) * gust + 0.10 * wide(rng, n, 1500, 2.2, 0.2) * gust ** 2
    x += 1.1 * duller(babble(rng, n, 12, 95, 190), 900)
    in_the_wind(rng, x, 22, 330, 0.55, gust)
    for at in (3.4, 11.8, 18.9):
        place(rng, x, at, tilt(snort(rng), lambda f: lowpass(f, 1600)), 0.35)
    for at in rng.uniform(0, 24, 8):                                 # hooves that shift on earth
        place(rng, x, at, thud(rng, samples(0.2), 150, 84, 0.035), 0.22)
    for own, pan, starts in ((1.0, 0.3, (6.2, 15.1)), (0.92, 0.75, (1.6, 21.3))):
        for start in starts:
            at = start
            for _ in range(rng.integers(2, 5)):
                note = sparrow(rng, own)
                for row, side in zip(x, (np.sqrt(1 - pan), np.sqrt(pan))):
                    add(row, at, note, 0.16 * side, wrap=True)
                at += rng.uniform(0.2, 0.45)
    return x


@recipe("AmbRidge")              # an open ridge on which hundreds of small banners stand: wind over grass, and cloth, cloth, cloth
def amb_ridge(rng):
    n = samples(24)
    gust = swell(rng, n, 0.25, 1.0, 8)
    x = 0.8 * wide(rng, n, 250, 2.5, 0.4) * gust + 0.30 * wide(rng, n, 820, 2.4, 0.3) * gust ** 2 + 0.16 * wide(rng, n, 3300, 1.8, 0.1) * gust ** 2
    in_the_wind(rng, x, 150, 470, 0.62, gust)
    return x


@recipe("AmbFallen")             # a camp that has been overrun, in the evening: torn canvas, flies, crows that have time
def amb_fallen(rng):
    n = samples(24)
    gust = swell(rng, n, 0.2, 1.0, 7)
    x = 0.65 * wide(rng, n, 200, 2.2, 0.5) * gust + 0.12 * wide(rng, n, 950, 2.2, 0.2) * gust ** 2
    in_the_wind(rng, x, 26, 290, 0.6, gust)
    for at, own in ((2.7, 430), (9.3, 395), (10.9, 450), (17.8, 410), (22.4, 440)):
        place(rng, x, at, crow(rng, own), 0.45)
    t = clock(n)
    for pitch, pan in ((187, 0.3), (212, 0.7), (201, 0.55)):         # flies: they come, turn, settle
        near_by = np.clip(2.2 * swell(rng, n, -1.0, 1.0, 13), 0, 1) ** 2
        wing = np.sin(2 * np.pi * round(pitch * 24) / 24 * t + 2.2 * np.sin(2 * np.pi * 3 / 24 * t))
        buzz = np.fft.irfft(np.fft.rfft(wing * near_by + 0.6 * np.sign(wing) * near_by) * lowpass(np.fft.rfftfreq(n, 1 / SR), 1100), n)
        x[0] += 0.05 * np.sqrt(1 - pan) * buzz
        x[1] += 0.05 * np.sqrt(pan) * buzz
    return x


@recipe("AmbDyke")               # a dyke between two sheets of shallow water, in mist: small water on both sides, frogs that stop when somebody comes
def amb_dyke(rng):
    n = samples(24)
    x = 0.4 * wide(rng, n, 270, 2.2, 0.1) * swell(rng, n, 0.6, 1.0, 9) + 0.16 * wide(rng, n, 1500, 2.0, 0.05) * swell(rng, n, 0.4, 1.0, 13)
    for side in range(2):
        x[side] += 0.30 * grains(rng, n, rng.uniform(0, 24, 700), 760, 0.5, 0.008, wrap=True, rise=0.35)
        for at in rng.uniform(0, 24, 9):                             # it laps against the bank: left and right are two waters
            m = samples(0.8)
            add(x[side], at, noise(rng, m, 520, 1.6) * np.hanning(m) ** 1.5, 0.3, wrap=True)
    for own, pan, starts in ((640, 0.2, (1.5, 8.0, 19.5)), (560, 0.8, (4.3, 13.2)), (710, 0.6, (10.4, 16.7, 22.1))):
        for start in starts:
            at = start
            for _ in range(rng.integers(3, 8)):                      # a frog: a short run of pulses
                m = samples(0.17)
                croak = np.sin(2 * np.pi * own * near(rng, 0.02) * clock(m)) * np.abs(np.sin(np.pi * 46 * clock(m))) ** 3 * np.hanning(m)
                for row, side in zip(x, (np.sqrt(1 - pan), np.sqrt(pan))):
                    add(row, at, croak, 0.22 * side, wrap=True)
                at += rng.uniform(0.3, 0.55)
    return x


@recipe("AmbFerry")              # a broad river in mist: slow water, and a hull that is lifted and set down against the bank
def amb_ferry(rng):
    n = samples(24)
    x = wide(rng, n, 230, 2.0, 0.3) * swell(rng, n, 0.65, 1.0, 10) + 0.30 * wide(rng, n, 900, 2.2, 0.2) * swell(rng, n, 0.4, 1.0, 12)
    for side in range(2):
        x[side] += 0.35 * grains(rng, n, rng.uniform(0, 24, 1100), 720, 0.6, 0.007, wrap=True, rise=0.35)
    for at in np.arange(0.9, 23.5, 2.9) + rng.uniform(-0.4, 0.4, 8):
        m = samples(1.4)
        lap = noise(rng, m, 480, 1.7) * bell(m, 0.5, 0.2, 0.35) + 0.5 * grains(rng, m, rng.uniform(0.3, 1.2, 60), 900, 0.5, 0.006, rise=0.4)
        for row, side in zip(x, (0.86, 0.5)):                        # always from the same place: that is where the boat lies
            add(row, at, lap, 0.42 * side, wrap=True)
            add(row, at + 0.62, ring(samples(0.2), np.array([96, 176, 270]) * near(rng, 0.05), (1, 0.8, 0.4), (0.05, 0.036, 0.02), rng), 0.30 * side, wrap=True)
    return x


@recipe("AmbBamboo")             # a grove in which somebody has cut himself a wall: leaves without end, stalks that lean on each other and slide
def amb_bamboo(rng):
    n = samples(24)
    gust = swell(rng, n, 0.3, 1.0, 9)
    x = 0.35 * wide(rng, n, 330, 2.2, 0.4) * gust + 0.40 * wide(rng, n, 3600, 1.6, 0.15) * gust + 0.22 * wide(rng, n, 1900, 1.4, 0.2) * gust ** 1.5
    for at in rng.uniform(0, 24, 26):                                # not struck: rubbed, so that nobody hears a clapper in it
        m = samples(rng.uniform(0.3, 0.7))
        rub = np.zeros(m)
        stalk = np.array([1, 2.3, 3.8]) * rng.uniform(260, 430)
        for when in np.cumsum(rng.uniform(0.018, 0.05, 14)):
            if when < m / SR - 0.05:
                add(rub, when, ring(samples(0.06), stalk * near(rng, 0.02), (1, 0.5, 0.2), (0.011, 0.007, 0.004), rng), np.sin(np.pi * when * SR / m))
        place(rng, x, at, tilt(rub, lambda f: lowpass(f, 1100)), 0.34 * gust[samples(at) % n])
    for at in rng.uniform(0, 24, 90):                                # dry sheaths come down through the leaves
        place(rng, x, at, grains(rng, samples(0.12), rng.uniform(0, 0.06, 4), 2600, 0.4, 0.0016), 0.18)
    return x


@recipe("AmbVillage")            # a village without anybody, in mist: eaves that drip, a mat that moves in a doorway, and what is not there
def amb_village(rng):
    n = samples(24)
    x = 0.42 * wide(rng, n, 170, 1.8, 0.5) * swell(rng, n, 0.4, 1.0, 6) + 0.16 * wide(rng, n, 620, 0.4, 0.5) * swell(rng, n, 0.05, 1.0, 9) ** 2
    x += 0.05 * wide(rng, n, 2100, 2.2, 0.2) * swell(rng, n, 0.3, 1.0, 5)
    for pitch, every, pan in ((1180, 2.0, 0.25), (930, 3.0, 0.72), (1420, 4.8, 0.55)):          # three eaves, each with its own time
        for k in range(round(24 / every)):
            drop = grains(rng, samples(0.12), [0.0, 0.012], pitch * near(rng, 0.06), 0.05, 0.010, rise=0.5)
            for row, side in zip(x, (np.sqrt(1 - pan), np.sqrt(pan))):
                add(row, every * k + rng.uniform(-0.05, 0.05), drop, 0.42 * side, wrap=True)
    for at in (5.1, 12.7, 13.6, 20.2):
        m = samples(1.1)
        place(rng, x, at, noise(rng, m, 1050, 1.6) * np.hanning(m) ** 2 * (1 + 0.6 * noise(rng, m, 14, 1.0)), 0.20)
    return x


@recipe("AmbRedCamp")            # three thousand men at supper behind their curtains: a low crowd on all sides, many fires, canvas, horses
def amb_red_camp(rng):
    n = samples(24)
    gust = swell(rng, n, 0.3, 1.0, 7)
    x = 2.2 * duller(babble(rng, n, 44, 85, 180), 620) + 0.40 * wide(rng, n, 220, 2.2, 0.4) * gust
    lick = swell(rng, n, 0.4, 1.0, 50)
    x += 0.35 * wide(rng, n, 420, 2.4, 0.4) * lick ** 2
    for at in rng.uniform(0, 24, 85):
        size = min(rng.exponential(1.0), 2.5)
        place(rng, x, at, snap(rng, samples(0.03), 2300 * near(rng, 0.9) / (1 + 0.3 * size), 1.6, 0.0015 + 0.002 * size), 0.35 * size)
    in_the_wind(rng, x, 34, 300, 0.45, gust)
    for at in (6.6, 15.4):
        place(rng, x, at, tilt(snort(rng), lambda f: lowpass(f, 1200)), 0.4)
    return x
