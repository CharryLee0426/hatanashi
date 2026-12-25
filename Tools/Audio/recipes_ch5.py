"""The sounds of chapter 5: orders that are called out, the list of the monk, Genkei, and paper. The rules are those of the other files.

An order has one shape, whoever gives it, so that Sakichi's own teach what Genkei's mean: the volley is one long level note, the charge climbs in three
steps, the shield falls twice. check_audio.py holds all six to it. Nobody says a word anywhere.
"""
import numpy as np

from recipes import near, place, recipe, scatter, snap, swell, thud, wide
from recipes_ch2 import answer
from recipes_ch3 import paper_turn
from recipes_ch4 import A, E, O, plates, shout
from synth import SR, add, bell, clock, curve, decay, grains, lowpass, noise, ring, samples, sweep, tilt, tone


# ---- Orders ----

ORDERS = {"Volley": ((0.0, 0.13, 6, 7, 7, O, 0.75), (0.16, 0.62, 7, 7.3, 6.8, A, 1.0)),
          "Charge": ((0.0, 0.12, 0, 1, 1, O, 0.80), (0.15, 0.12, 3, 4, 4, O, 0.85), (0.30, 0.38, 8, 12.5, 11, A, 1.0)),
          "Shield": ((0.0, 0.28, 5, 4.5, 1, E, 1.0), (0.33, 0.44, 0, -1, -7, O, 0.95))}
SAKICHI, GENKEI = 172, 108       # Hz: he is young and has to be heard over a field; the other has never had to raise his voice in this house


def order(kind, pitch, rough, breath, soft, back):
    def make(rng):
        x = shout(rng, pitch * near(rng, 0.015), ORDERS[kind], rough, breath, soft)
        out = np.zeros(len(x) + samples(0.12))
        out[:len(x)] = x
        return answer(rng, out, back, 0.05, 2, 1500, 0.13)
    return make


for _kind in ORDERS:
    recipe("Sakichi" + _kind)(order(_kind, SAKICHI, 0.22, 0.34, 0.66, 0.085))
    recipe("Genkei" + _kind)(order(_kind, GENKEI, 0.36, 0.22, 0.74, 0.045))


@recipe("CallWasted")            # nobody is there who could do it: the slip with the order is folded and goes back into the sleeve
def call_wasted(rng):
    n, v = samples(0.55), near(rng, 0.06)
    x = 0.8 * sweep(rng, n, v * curve(n, (0, 2300), (0.2, 1500), (0.55, 900)), 1.4) * (bell(n, 0.03, 0.02, 0.05) + 0.6 * bell(n, 0.2, 0.05, 0.05))
    add(x, 0, snap(rng, samples(0.04), 1900 * v, 1.5, 0.006), 0.7)
    return add(x, 0.36, thud(rng, samples(0.18), 190, 118, 0.034), 0.75)


# ---- The monk with his list, and the men with bamboo ----

@recipe("MonkMuster")            # he throws the list open and reads: a low voice that never stops, and the two boards at his belt that mark each name. It is cut off with him
def monk_muster(rng):
    n, v = samples(1.46), near(rng, 0.03)
    x = 0.5 * noise(rng, n, 1900 * v, 1.6) * bell(n, 0.05, 0.03, 0.06)                          # the list falls open
    add(x, 0, snap(rng, samples(0.04), 1700, 1.5, 0.006), 0.6)
    names, at = [], 0.10
    for i in range(6):                                               # two syllables each, all on one height: it is a list
        names += [(at, 0.085, -1, 0, 0, (O, E, A)[i % 3], 0.8), (at + 0.095, 0.10, 0, 0, -1.5, (A, O, O)[i % 3], 0.9)]
        at += 0.222
    add(x, 0, shout(rng, 96 * v, names, 0.30, 0.25, 0.85), 0.8)
    for when, g in ((0.0, 0.5), (0.45, 0.8), (0.9, 1.0), (1.3, 0.9)):         # boards: lower and duller than the clap of a warning
        add(x, when, ring(samples(0.10), np.array([395, 690, 1130]) * v, (1, 0.8, 0.35), (0.024, 0.016, 0.009), rng), 0.75 * g)
    return x * curve(n, (0, 1), (1.40, 1), (1.46, 0))


@recipe("AttendantStamp")        # two feet on boards, one behind the other: what an attendant does who has been told to run
def attendant_stamp(rng):
    n, v = samples(0.56), near(rng, 0.05)
    x = np.zeros(n)
    planks = np.array([118, 205, 330, 505]) * v
    for at, g in ((0.0, 0.85), (0.20, 1.0)):
        add(x, at, ring(samples(0.3), planks, (0.9, 1, 0.8, 0.45), (0.075, 0.055, 0.035, 0.02), rng), g)
        add(x, at, thud(rng, samples(0.2), 165, 84, 0.04), 0.9 * g)
        add(x, at, snap(rng, samples(0.05), 950, 1.8, 0.007), 0.5 * g)
        add(x, at + 0.01, plates(rng, samples(0.15), 4, 0.03), 0.22 * g)
    return x


# ---- Genkei ----

@recipe("GenkeiButt")            # the foot of his spear on the floor of the hall: oak on oak, and the hollow under it. He does not move again
def genkei_butt(rng):
    n, v = samples(0.62), near(rng, 0.04)
    x = ring(n, np.array([146, 262, 431, 742, 1180]) * v, (1, 0.95, 0.7, 0.4, 0.2), (0.12, 0.085, 0.05, 0.03, 0.016), rng)
    add(x, 0, thud(rng, samples(0.3), 190, 88, 0.06), 1.2)
    add(x, 0, snap(rng, samples(0.05), 1350, 1.8, 0.006), 0.35)
    return add(x, 0.012, plates(rng, samples(0.2), 5, 0.04), 0.12)


@recipe("GenkeiDraw")            # the spear is laid down, and a blade leaves its sheath without haste: one long line that climbs, and then rings
def genkei_draw(rng):
    n, v = samples(1.05), near(rng, 0.03)
    x = np.zeros(n)
    add(x, 0, ring(samples(0.2), np.array([240, 455, 830]) * v, (1, 0.8, 0.4), (0.04, 0.028, 0.015), rng), 0.8)
    add(x, 0.17, sweep(rng, samples(0.5), v * curve(samples(0.5), (0, 1500), (0.5, 3400)), 0.6) * curve(samples(0.5), (0, 0), (0.05, 0.5), (0.42, 1), (0.5, 0)), 0.75)
    add(x, 0.60, ring(samples(0.45), np.array([1890, 2840, 4120]) * v, (1, 0.7, 0.35), (0.15, 0.1, 0.05), rng), 0.42)
    return x


@recipe("GenkeiReads")           # he has seen the same blow twice: the point turns over towards him. Steel in one hand, no louder than that
def genkei_reads(rng):
    n, v = samples(0.42), near(rng, 0.03)
    x = 0.55 * sweep(rng, n, v * curve(n, (0, 1300), (0.12, 2500), (0.42, 2100)), 0.7) * bell(n, 0.07, 0.035, 0.05)
    add(x, 0, ring(samples(0.1), np.array([420, 760]) * v, (1, 0.5), (0.018, 0.011), rng), 0.55)
    return add(x, 0.12, ring(samples(0.3), np.array([1560, 2350, 3530]) * v, (1, 0.55, 0.3), (0.085, 0.055, 0.03), rng), 0.5)


@recipe("GenkeiName")            # a name, said across the hall to somebody who lies there: two syllables, not loud
def genkei_name(rng):
    x = shout(rng, GENKEI * near(rng, 0.015), ((0.0, 0.17, 1, 2, 1.5, A, 0.85), (0.20, 0.36, 2, 3.2, -1, O, 1.0)), 0.18, 0.42, 0.9)
    out = np.zeros(len(x) + samples(0.1))
    out[:len(x)] = x
    return answer(rng, out, 0.05, 0.05, 2, 1200, 0.16)


@recipe("GenkeiBeaten")          # his order has come to nothing: the breath goes out of him, and the point of the blade drops to the boards
def genkei_beaten(rng):
    n, v = samples(0.78), near(rng, 0.04)
    m = samples(0.5)
    x = np.zeros(n)
    add(x, 0, thud(rng, samples(0.25), 200, 96, 0.05), 0.9)
    add(x, 0, noise(rng, m, 720 * v, 1.9) * curve(m, (0, 0), (0.02, 1), (0.14, 0.5), (0.5, 0)), 0.7)
    add(x, 0.0, plates(rng, samples(0.4), 10, 0.09), 0.35)
    add(x, 0.34, ring(samples(0.4), np.array([1240, 1905, 2870]) * v, (1, 0.6, 0.3), (0.11, 0.07, 0.035), rng), 0.38)
    return add(x, 0.34, ring(samples(0.15), np.array([225, 410]) * v, (1, 0.6), (0.03, 0.02), rng), 0.6)


# His four questions. The warning of each blow sounds with them; these are what he does with his body, for whoever stands in the paper and listens.

@recipe("GenkeiAskCut")          # level: the edge turns over, once
def genkei_ask_cut(rng):
    n, v = samples(0.34), near(rng, 0.04)
    x = 0.5 * sweep(rng, n, v * curve(n, (0, 900), (0.1, 1700), (0.34, 1400)), 0.9) * bell(n, 0.05, 0.03, 0.07)
    add(x, 0, ring(samples(0.08), np.array([430, 790]) * v, (1, 0.6), (0.016, 0.01), rng), 0.6)                             # the hilt turns in his hand
    return add(x, 0.05, ring(samples(0.25), np.array([1980, 3010]) * v, (1, 0.5), (0.06, 0.035), rng), 0.45)


@recipe("GenkeiAskFall")         # from above: both sleeves go up, and the breath with them
def genkei_ask_fall(rng):
    n, v = samples(0.62), near(rng, 0.04)
    x = sweep(rng, n, v * curve(n, (0, 300), (0.42, 1350), (0.62, 1500)), 1.3) * curve(n, (0, 0.2), (0.05, 0.45), (0.36, 1), (0.5, 0.1), (0.62, 0))
    return add(x, 0, snap(rng, samples(0.06), 600 * v, 1.8, 0.012), 0.5)


@recipe("GenkeiAskSweep")        # low, and all the way round: a foot slides over the paper on the floor
def genkei_ask_sweep(rng):
    n, v = samples(0.60), near(rng, 0.05)
    x = 0.9 * noise(rng, n, 560 * v, 1.7) * curve(n, (0, 0.6), (0.03, 1), (0.4, 0.7), (0.52, 0), (0.6, 0)) * (1 + 0.5 * noise(rng, n, 24, 1.0))
    return add(x, 0.02, grains(rng, samples(0.5), rng.uniform(0.0, 0.42, 70), 2600, 0.5, 0.0014), 0.35)


@recipe("GenkeiAskSeize")        # with the open hand: three soft steps towards him, each of them quicker
def genkei_ask_seize(rng):
    n, v = samples(0.55), near(rng, 0.05)
    x = np.zeros(n)
    for at, g in ((0.0, 0.8), (0.20, 0.9), (0.33, 1.0)):
        add(x, at, thud(rng, samples(0.16), 180 * v, 104, 0.03), g)
        add(x, at, noise(rng, samples(0.12), 1250 * v, 1.4) * bell(samples(0.12), 0.014, 0.009, 0.03) * curve(samples(0.12), (0, 0), (0.006, 1), (0.12, 0)), 0.5 * g)
    return x


@recipe("GenkeiAnswered")        # four right answers: the point goes down until it stands in the floor, and for a moment there is nothing but the leaves that it has gone through
def genkei_answered(rng):
    n, v = samples(1.0), near(rng, 0.03)
    x = np.zeros(n)
    add(x, 0, ring(samples(0.9), np.array([915, 1390, 2110, 3240]) * v, (1, 0.8, 0.45, 0.2), (0.24, 0.17, 0.1, 0.05), rng), 0.7)
    add(x, 0, thud(rng, samples(0.25), 210, 118, 0.045), 0.9)
    add(x, 0, snap(rng, samples(0.05), 1500, 1.8, 0.006), 0.6)
    return add(x, 0.06, grains(rng, samples(0.8), scatter(rng, 90, 0.0, 0.16), 2700, 0.5, 0.0015), 0.35)


@recipe("GenkeiAsks")            # he holds his blade still and asks: one syllable that climbs, and is left hanging there
def genkei_asks(rng):
    x = shout(rng, GENKEI * near(rng, 0.012), ((0.0, 0.22, 0, 0.5, 0.5, O, 0.8), (0.26, 0.30, 0, 1, 1, E, 0.8), (0.58, 0.52, 2, 4.5, 8.0, A, 1.0)), 0.12, 0.48, 0.95)
    out = np.zeros(len(x) + samples(0.15))
    out[:len(x)] = x
    return answer(rng, out, 0.05, 0.055, 3, 1200, 0.2)


# ---- Paper ----

@recipe("PaperGust")             # the shutters give way and the wind takes every leaf that has ever been written in this house
def paper_gust(rng):
    n, v = samples(2.0), near(rng, 0.04)
    swells = curve(n, (0, 0.25), (0.10, 1), (0.45, 0.75), (0.9, 0.95), (1.4, 0.35), (2.0, 0))
    x = 0.55 * sweep(rng, n, v * curve(n, (0, 420), (0.12, 1100), (0.9, 850), (2.0, 420)), 1.8) * swells
    add(x, 0, ring(samples(0.3), np.array([172, 318, 540]) * v, (1, 0.9, 0.5), (0.06, 0.045, 0.026), rng), 0.9)               # a shutter strikes the wall
    add(x, 0, snap(rng, samples(0.08), 900, 1.8, 0.012), 0.7)
    for at in np.sort(rng.uniform(0.05, 1.45, 34)):                  # leaves that turn over, near and far
        m = samples(rng.uniform(0.05, 0.12))
        leaf = noise(rng, m, rng.uniform(1500, 3400), 1.2) * np.hanning(m) ** 1.5 * (1 + 0.8 * noise(rng, m, 90, 0.8))
        add(x, at, leaf, rng.uniform(0.25, 0.8) * (1.0 if at < 1.0 else 0.6))
    return add(x, 0.05, grains(rng, samples(1.6), 1.5 * rng.beta(1.2, 1.7, 220), 2900, 0.5, 0.0014), 0.3)


@recipe("FootPaper")             # a sandal on loose leaves that lie on boards
def foot_paper(rng):
    n, v = samples(0.24), near(rng, 0.15)
    x = 0.8 * noise(rng, n, 2300 * v, 1.5) * (bell(n, 0.012, 0.008, 0.035) + 0.5 * bell(n, 0.09, 0.03, 0.03)) * (1 + 0.8 * noise(rng, n, 120, 0.9))
    add(x, 0, ring(samples(0.12), np.array([185, 320, 520]) * v, (1, 0.8, 0.4), (0.028, 0.02, 0.012), rng), 0.55)
    add(x, 0, snap(rng, samples(0.03), 1500 * v, 1.6, 0.004), 0.45)
    return add(x, 0.005, grains(rng, samples(0.2), scatter(rng, 26, 0.0, 0.045), 3000, 0.5, 0.0011), 0.3)


# ---- Inside the keep. As before: no shot, clap, drum, bell, whistle or creaking cord, for those mean something ----

@recipe("AmbKeep")               # six floors of timber over nothing: the wind goes round the tower, one beam settles, and somewhere a loose leaf cannot lie still
def amb_keep(rng):
    n = samples(20)
    gust = swell(rng, n, 0.25, 1.0, 7)
    x = 0.55 * wide(rng, n, 165, 1.6, 0.5) * gust + 0.16 * wide(rng, n, 430, 0.5, 0.5) * swell(rng, n, 0.0, 1.0, 6) ** 2
    for at in (3.1, 8.7, 15.9):                                      # a beam: low, slow, far from a drawn cord
        m = samples(0.6)
        groan = tone(np.full(m, 104.0) * curve(m, (0, 1.0), (0.6, 0.84)), 0.68 ** np.arange(8)) * np.hanning(m) * (1 + 0.5 * noise(rng, m, 20, 0.8))
        place(rng, x, at, groan, 0.24)
    for at in (5.4, 11.8, 12.5, 18.3):
        place(rng, x, at, tilt(paper_turn(rng), lambda f: lowpass(f, 1500)), 0.5)
    return x
