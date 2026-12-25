"""The sounds of chapter 2: matchlocks, fire pots, bamboo bundles, the three calls of the reload, the big gun, lime, the night.
Same rules as recipes.py, which registers them. The music is in music.py.

Two things carry information and must stay as they are:
- In a call of the reload the NUMBER OF STROKES says which of the three calls it is, and the VOICE (register and vowel) says which row
  of guns calls. One stroke: powder. Two: ball. Three: match, now they are ready. The lone musketeer has no voice and keeps the strokes.
- WarnGun always means the same: a line of fire is final and the shot falls 18 to 20 ticks later. One gun and a whole row use it alike.
"""
import numpy as np

from recipes import near, place, recipe, scatter, snap, swell, thud, wide
from synth import SR, add, band, bell, clock, curve, decay, drive, grains, highpass, lowpass, noise, ring, samples, sweep, tilt, tone


# ---- Warnings ----

@recipe("WarnGun")               # a match dips into the pan: a hiss that grows until it is cut off. The highest band of all, and the only one that swells
def warn_gun(rng):
    n, v = samples(0.275), near(rng, 0.02)
    grow = curve(n, (0, 0), (0.004, 0.42), (0.05, 0.5), (0.25, 1.0), (0.262, 1.0), (0.275, 0))
    x = noise(rng, n, 7300 * v, 0.75) + 0.34 * noise(rng, n, 4700 * v, 0.5)
    x *= 1 + 0.35 * noise(rng, n, 90, 1.0)                        # it spits
    return x * grow


@recipe("WarnLane")              # a run on wooden clappers, as before something terrible on a stage: seven strokes, each on the heels of the last
def warn_lane(rng):
    n, v = samples(0.56), near(rng, 0.02)
    x, at = np.zeros(n), 0.0
    for i in range(7):
        board = np.array([415, 640, 1015]) * v * (1 + 0.012 * i)
        blow = ring(samples(0.1), board, (1, 0.62, 0.3), (0.0125, 0.0095, 0.006), rng)
        add(blow, 0, snap(rng, samples(0.012), 900, 1.4, 0.002), 0.22)
        add(x, at, blow, 1.0 + 0.012 * i)
        at += 0.088 - 0.004 * i
    return x


@recipe("WarnCircle")            # something hollow comes down out of the air: one soft note that sinks without a stroke
def warn_circle(rng):
    n, v = samples(0.5), near(rng, 0.02)
    t = clock(n)
    pitch = v * (330 + 900 * np.exp(-t / 0.2)) * (1 + 0.012 * np.sin(2 * np.pi * 7 * t))
    x = tone(pitch, (1, 0.42, 0.2, 0.08)) + 0.22 * sweep(rng, n, pitch * 2, 0.7)
    return x * curve(n, (0, 0), (0.006, 0.34), (0.14, 1), (0.3, 0.9), (0.5, 0))


# ---- The three calls. Voices without words: a buzzing source through the resonances of a mouth ----

def mouth(x, formants):
    """Shapes a buzz with the resonances of a mouth: (Hz, width in Hz, strength)."""
    def gain(f):
        total = 0.05 * lowpass(f, 1500)
        for centre, width, strength in formants:
            total = total + strength / np.sqrt(1 + ((f - centre) / (width / 2)) ** 2)
        return total * highpass(f, 90)
    return tilt(x, gain)


VOICES = {                       # row of guns: pitch of the voice, resonances (o, a, e), pitch of the wood struck with it
    "Low": (104, ((420, 90, 1.0), (760, 110, 0.7), (2400, 200, 0.10)), 300),
    "Mid": (172, ((760, 110, 1.0), (1220, 130, 0.85), (2600, 220, 0.18)), 620),
    "High": (287, ((520, 100, 0.8), (1980, 170, 1.0), (2850, 230, 0.4)), 1250)}
STROKE = 0.135                   # seconds between two strokes of one call: three of them pass within half the gap between two calls


def call(row, strokes):
    pitch, formants, wood = VOICES[row]

    def make(rng):
        v, n = near(rng, 0.02), samples(0.17 + STROKE * (strokes - 1))
        x = np.zeros(n)
        for i in range(strokes):
            last = i == strokes - 1
            m = samples(0.155 if last else 0.098)
            t = clock(m)
            shout = v * pitch * (1 + 0.16 * np.exp(-t / 0.018) - (0.10 if last else 0.03) * (t / 0.15) ** 1.5) * (1 + 0.006 * noise(rng, m, 25, 1.5))
            buzz = tone(shout, [1 / k ** 0.75 for k in range(1, 28)])
            sung = mouth(buzz + 0.35 * noise(rng, m, 1800, 2.5) * np.sqrt(np.mean(buzz ** 2)), formants)
            sung *= curve(m, (0, 0), (0.007, 1), (m / SR - 0.045, 0.8), (m / SR - 0.004, 0.0), (m / SR, 0)) / np.abs(sung).max()
            add(x, i * STROKE, sung, 0.8)
            add(x, i * STROKE, ring(samples(0.05), np.array([1, 1.62, 2.55]) * wood * v, (1, 0.5, 0.25), (0.009, 0.006, 0.004), rng), 0.55)
        return x
    return make


for _row in VOICES:
    for _strokes in (1, 2, 3):
        recipe("Call%s%d" % (_row, _strokes))(call(_row, _strokes))


def knocks(rng, x, count, pitch, gain=1.0):
    """The strokes of a lone gunner: he raps his ramrod against the stock."""
    for i in range(count):
        add(x, i * STROKE, ring(samples(0.1), np.array([1, 1.71, 2.6, 4.1]) * pitch * near(rng, 0.02), (1, 0.7, 0.4, 0.2), (0.016, 0.011, 0.007, 0.004), rng), gain)
        add(x, i * STROKE, snap(rng, samples(0.02), pitch * 4, 1.4, 0.0025), 0.35 * gain)


@recipe("Load1")                 # powder: one rap, then grains run down the barrel
def load_1(rng):
    n = samples(0.72)
    x = 0.4 * grains(rng, n, 0.1 + 0.5 * rng.beta(1.6, 2.2, 460), 3600, 0.4, 0.0018)
    x += 0.12 * noise(rng, n, 1500, 0.6) * bell(n, 0.26, 0.09, 0.16)              # the barrel answers, a little higher as it fills
    knocks(rng, x, 1, 392)
    return x


@recipe("Load2")                 # ball: two raps, then the ramrod goes home
def load_2(rng):
    n, v = samples(0.86), near(rng, 0.05)
    x = 0.3 * sweep(rng, n, v * curve(n, (0, 900), (0.3, 900), (0.52, 2100), (0.86, 1200)), 0.6) * bell(n, 0.46, 0.09, 0.05)
    x *= 1 + 0.5 * noise(rng, n, 60, 1.0)
    add(x, 0.56, ring(samples(0.25), np.array([610, 1180, 1890]) * v, (1, 0.6, 0.3), (0.035, 0.022, 0.012), rng), 0.7)
    add(x, 0.56, thud(rng, samples(0.15), 170, 95, 0.03), 0.6)
    knocks(rng, x, 2, 494)
    return x


@recipe("Load3")                 # match: three raps, the lid of the pan, and he blows on the coal
def load_3(rng):
    n, v = samples(0.88), near(rng, 0.05)
    x = 0.2 * sweep(rng, n, v * curve(n, (0, 1500), (0.5, 1500), (0.7, 2700), (0.88, 2000)), 1.1) * bell(n, 0.66, 0.06, 0.1)
    add(x, 0.47, ring(samples(0.12), np.array([2300, 3650, 5200]) * v, (1, 0.7, 0.4), (0.012, 0.009, 0.006), rng), 0.35)
    knocks(rng, x, 3, 659)
    return x


# ---- Black powder ----

def burst(rng, n, size, crack):
    """One charge going off: the pressure wave, the fire behind it, the push in the chest. `size` 1 = a matchlock."""
    t = clock(n)
    wave = (1 - t / (0.0011 * size)) * np.exp(-t / (0.0011 * size)) * np.minimum(1, t / 0.00006)
    x = 2.6 * crack * tilt(wave, lambda f: lowpass(f, 7500))
    x += 1.5 * crack * snap(rng, n, 2300 / size ** 0.4, 2.6, 0.011 * size)
    x += 1.35 * noise(rng, n, 620 / size ** 0.5, 2.4) * decay(n, 0.045 * size ** 0.6, 0.0012)
    x += 0.8 * noise(rng, n, 230 / size ** 0.4, 1.8) * decay(n, 0.12 * size ** 0.6, 0.003)
    add(x, 0, thud(rng, n, 190 / size ** 0.4, 62 / size ** 0.3, 0.09 * size ** 0.6, 0.025), 1.25)
    return x


def answer(rng, x, first, gap, count, dull, gain):
    """The hills give it back: later, softer and duller each time, and smeared by their slopes."""
    dry, at = x.copy(), first
    for i in range(count):
        m = samples(0.05 + 0.03 * i)
        smear = rng.standard_normal(m) * np.hanning(m)
        echo = tilt(np.convolve(dry, smear / np.sqrt(np.sum(smear ** 2)))[:len(x)], lambda f, i=i: lowpass(f, dull / (1 + 0.5 * i)))
        add(x, at, echo, gain * 0.62 ** i)
        at += gap * rng.uniform(0.75, 1.3)
    return x


@recipe("GunNear")               # one matchlock, ten steps away
def gun_near(rng):
    n = samples(1.3)
    x = np.zeros(n)
    add(x, 0, burst(rng, samples(0.7), near(rng, 0.15), 1.0))
    return drive(answer(rng, x, 0.15, 0.17, 4, 1700, 0.24), 1.7) * curve(n, (0, 1), (0.9, 1), (1.3, 0))


@recipe("GunFar")                # the same behind the hill: no crack, a flat knock and a long answer
def gun_far(rng):
    n = samples(1.6)
    x = np.zeros(n)
    add(x, 0, burst(rng, samples(0.7), 1.25 * near(rng, 0.15), 0.35))
    x = tilt(x, lambda f: lowpass(f, 900))
    return answer(rng, x, 0.13, 0.21, 6, 800, 0.62) * curve(n, (0, 1), (1.0, 1), (1.6, 0))


def salvo(rng, n, guns, spread, crack):
    """A row fires as one man would like it to. They follow each other within `spread` seconds, the first at once."""
    x = np.zeros(n)
    for i, at in enumerate([0.0] + sorted(rng.uniform(0.012, spread, guns - 1) ** 1.0)):
        add(x, at, burst(rng, samples(0.6), near(rng, 0.25), crack * rng.uniform(0.55, 1.0)), 1.0 if i == 0 else rng.uniform(0.45, 0.85))
    return x


@recipe("VolleyNear")            # a row of guns on the platform: a tearing crash within a third of a second, and the yard rings
def volley_near(rng):
    n = samples(2.1)
    x = salvo(rng, n, 11, 0.29, 0.8)
    x += 0.5 * noise(rng, n, 170, 1.8) * bell(n, 0.2, 0.1, 0.4)
    return drive(answer(rng, x, 0.19, 0.2, 5, 1500, 0.2), 2.0) * curve(n, (0, 1), (1.3, 1), (2.1, 0))


@recipe("VolleyFar")
def volley_far(rng):
    n = samples(2.2)
    x = tilt(salvo(rng, n, 11, 0.33, 0.3), lambda f: lowpass(f, 800))
    return answer(rng, x, 0.16, 0.24, 6, 700, 0.5) * curve(n, (0, 1), (1.4, 1), (2.2, 0))


@recipe("StoneHit")              # a ball strikes stone or a wall: a smack, chips, and dust that trickles down
def stone_hit(rng):
    n, v = samples(0.6), near(rng, 0.15)
    x = ring(n, np.array([540, 1290, 2380, 3700]) * v, (0.8, 1, 0.6, 0.35), (0.016, 0.013, 0.009, 0.006), rng)
    add(x, 0, snap(rng, samples(0.08), 2100, 2.4, 0.006), 1.3)
    add(x, 0, thud(rng, samples(0.15), 230, 120, 0.025), 0.9)
    t = clock(n)
    if rng.uniform() < 0.55:             # some of them whine away
        x += 0.13 * tone(v * (2900 - 2300 * (t / 0.6) ** 0.7) * (1 + 0.03 * np.sin(2 * np.pi * 46 * t)), (1, 0.35)) * curve(n, (0, 0), (0.015, 1), (0.6, 0))
    return add(x, 0.02, grains(rng, samples(0.56), scatter(rng, 60, 0.0, 0.13), 2500, 0.6, 0.002), 0.2)


# ---- Bamboo bundles ----

def canes(rng, n, times, pitch, tau=0.02):
    """Hollow stalks that knock against each other."""
    x = np.zeros(n)
    for at in times:
        f = pitch * near(rng, 0.45)
        add(x, at, ring(samples(0.14), np.array([1, 2.32, 3.9]) * f, (1, 0.55, 0.25), (tau * rng.uniform(0.7, 1.4), tau * 0.6, tau * 0.35), rng), rng.uniform(0.3, 1.0))
    return x


@recipe("BundleHit")             # a ball or a blade into the bundle: a dull smack, one stalk cracks, the others chatter
def bundle_hit(rng):
    n = samples(0.46)
    x = canes(rng, n, 0.004 + scatter(rng, 6, 0.0, 0.05), 640)
    add(x, 0, canes(rng, samples(0.2), (0.0, 0.0), 420, 0.028), 1.5)
    add(x, 0, snap(rng, samples(0.08), 1700, 2.0, 0.007), 1.1)
    return add(x, 0, thud(rng, samples(0.2), 180, 95, 0.04), 1.0)


@recipe("BundleBreak")           # it bursts: the cords go, long splits run through the stalks, and all of them roll apart
def bundle_break(rng):
    n = samples(1.25)
    x = canes(rng, n, 0.02 + np.clip(scatter(rng, 26, 0.0, 0.26), 0, 0.95), 590, 0.024)
    for at, g in ((0.0, 1.5), (0.035, 1.0), (0.085, 0.8), (0.16, 0.6)):
        at += rng.uniform(0, 0.01)
        add(x, at, snap(rng, samples(0.09), 1900 * near(rng, 0.4), 1.9, 0.010), g)
        add(x, at, grains(rng, samples(0.16), rng.uniform(0, 0.1, 24), 2700, 0.5, 0.0018), 0.35 * g)
    add(x, 0, thud(rng, samples(0.3), 200, 78, 0.08), 1.5)
    return add(x, 0.33, thud(rng, samples(0.25), 140, 74, 0.05), 0.7)


@recipe("BundlePlant")           # set down and leaned on: the feet of the stalks bite into gravel, the cords creak
def bundle_plant(rng):
    n = samples(0.72)
    x = canes(rng, n, 0.01 + scatter(rng, 7, 0.0, 0.05), 480)
    add(x, 0, thud(rng, samples(0.3), 160, 70, 0.07), 1.4)
    add(x, 0, snap(rng, samples(0.2), 620, 1.8, 0.03), 0.7)
    for at in 0.26 + np.cumsum(rng.uniform(0.016, 0.034, 11)):
        add(x, at, ring(samples(0.04), np.array([390, 700, 1160]) * near(rng, 0.05), (1, 0.7, 0.4), (0.007, 0.005, 0.003), rng), 0.3)
    return add(x, 0.02, grains(rng, samples(0.4), scatter(rng, 40, 0.0, 0.08), 1700, 0.6, 0.003), 0.2)


# ---- Fire pots ----

def clay(rng, n, pitch, tau=0.03):
    return ring(n, np.array([1, 1.83, 2.71, 4.12]) * pitch, (1, 0.7, 0.42, 0.22), (tau, tau * 0.7, tau * 0.45, tau * 0.3), rng)


@recipe("GunRaise")              # the gun comes up and he blows the ash off his match: loaded, and waiting for you
def gun_raise(rng):
    n, v = samples(0.55), near(rng, 0.08)
    x = 0.35 * sweep(rng, n, v * curve(n, (0, 1700), (0.3, 2300), (0.55, 1500)), 1.3) * bell(n, 0.3, 0.08, 0.1)
    add(x, 0, snap(rng, samples(0.12), 700, 1.8, 0.02), 0.7)
    for at, f in ((0.0, 1500), (0.075, 2150)):
        add(x, at, ring(samples(0.1), np.array([1, 1.58, 2.4]) * f * v, (1, 0.6, 0.35), (0.012, 0.008, 0.005), rng), 0.6)
    return x


@recipe("PotToss")               # he weighs it in his hand: clay on a palm, powder shifting inside
def pot_toss(rng):
    n = samples(0.62)
    x = np.zeros(n)
    for at, g in ((0.0, 1.0), (rng.uniform(0.33, 0.37), 0.8)):
        add(x, at, clay(rng, samples(0.12), 510 * near(rng, 0.05), 0.016), 0.7 * g)
        add(x, at, thud(rng, samples(0.1), 180, 110, 0.02), 0.8 * g)
        add(x, at + 0.02, grains(rng, samples(0.18), scatter(rng, 40, 0.0, 0.04), 3000, 0.4, 0.0012), 0.25 * g)
    return x


@recipe("PotThrow")              # an arm, a sleeve, and the fuse spitting as it flies off
def pot_throw(rng):
    n, v = samples(0.42), near(rng, 0.1)
    x = sweep(rng, n, v * curve(n, (0, 420), (0.06, 1150), (0.42, 480)), 1.4) * bell(n, 0.045, 0.03, 0.08)
    return x + 0.4 * noise(rng, n, 5200 * v, 1.0) * (1 + 0.5 * noise(rng, n, 45, 1.0)) * curve(n, (0, 0.1), (0.07, 1), (0.42, 0))


@recipe("PotLand")               # it lands and rolls half a turn, whole: heavy clay on earth
def pot_land(rng):
    n, v = samples(0.5), near(rng, 0.08)
    x = clay(rng, n, 335 * v, 0.045)
    add(x, 0, thud(rng, samples(0.2), 170, 82, 0.045), 1.3)
    add(x, 0, snap(rng, samples(0.05), 1100, 1.8, 0.006), 0.6)
    for at, g in ((0.12, 0.42), (0.2, 0.24), (0.26, 0.14)):
        add(x, at + rng.uniform(0, 0.02), clay(rng, samples(0.1), 372 * v * near(rng, 0.05), 0.02), g)
    return x


FUSE = 1.1                       # seconds; the end of the file is the blast, so a short fuse begins later in it


@recipe("Fuse")                  # sputtering powder that runs faster and higher until it is cut off by the blast itself
def fuse(rng):
    n, v = samples(FUSE), near(rng, 0.03)
    t = clock(n) / FUSE
    x = sweep(rng, n, v * (3100 + 3100 * t ** 2), 1.2) * (0.42 + 0.58 * t ** 1.5)
    x *= 1 + 0.55 * np.sin(2 * np.pi * np.cumsum(9 + 26 * t ** 2) / SR)
    spits = np.sort(FUSE * (1 - rng.beta(1, 1.7, 90)))
    x += 0.5 * grains(rng, n, spits, 2600 * v, 0.5, 0.002)
    return x * curve(n, (0, 0), (0.005, 1), (FUSE - 0.004, 1), (FUSE, 0))


@recipe("PotKick")               # a shaft or a foot sends it off: a hollow knock and a rattle over the ground
def pot_kick(rng):
    n, v = samples(0.55), near(rng, 0.08)
    x = clay(rng, n, 455 * v, 0.03)
    add(x, 0, snap(rng, samples(0.06), 1500, 1.8, 0.005), 0.9)
    add(x, 0, thud(rng, samples(0.15), 210, 110, 0.03), 0.9)
    at, step = 0.07, 0.045
    while at < 0.45:
        add(x, at, clay(rng, samples(0.06), 505 * v * near(rng, 0.12), 0.011), 0.5 * (1 - at / 0.5))
        at, step = at + step * near(rng, 0.2), step * 1.12
    return x


@recipe("PotBreak")              # shards
def pot_break(rng):
    n = samples(0.62)
    x = np.zeros(n)
    for at in np.concatenate([[0.0, 0.0, 0.006], 0.015 + np.clip(scatter(rng, 17, 0.0, 0.11), 0, 0.42)]):
        add(x, at, clay(rng, samples(0.16), 1050 * near(rng, 0.75), 0.017), rng.uniform(0.25, 1.0))
    add(x, 0, snap(rng, samples(0.06), 2700, 2.0, 0.006), 1.5)
    return add(x, 0, grains(rng, samples(0.4), scatter(rng, 40, 0.0, 0.08), 3600, 0.5, 0.0016), 0.3)


def blast(rng, n, size, debris):
    x = np.zeros(n)
    add(x, 0, burst(rng, samples(0.9), 2.3 * size, 0.8))
    x += 0.95 * sweep(rng, n, curve(n, (0, 900), (0.25, 320), (n / SR, 140)), 1.9) * decay(n, 0.24 * size, 0.004)       # fire and air
    x = answer(rng, x, 0.2, 0.19, 3, 900, 0.18)
    add(x, 0.14, grains(rng, samples(0.8), np.clip(scatter(rng, debris, 0.0, 0.2), 0, 0.75), 1300, 0.7, 0.005), 0.24)     # what comes down again
    return drive(x, 1.9) * curve(n, (0, 1), (n / SR - 0.5, 1), (n / SR, 0))


@recipe("Blast")                 # a pot goes off
def blast_pot(rng):
    x = blast(rng, samples(1.4), 1.0, 40)
    return add(x, 0.012, pot_break(rng), 0.16)


@recipe("BlastBig")              # a keg: slower, lower, and planks come down
def blast_keg(rng):
    x = blast(rng, samples(1.9), 1.55, 70)
    for at in 0.35 + rng.uniform(0, 0.75, 6):
        add(x, at, ring(samples(0.15), np.array([230, 470, 810]) * near(rng, 0.3), (1, 0.8, 0.4), (0.035, 0.025, 0.014), rng), 0.12)
    return x


@recipe("FireCatch")             # straw and brushwood take the flame at once
def fire_catch(rng):
    n = samples(1.2)
    x = sweep(rng, n, curve(n, (0, 260), (0.22, 950), (1.2, 420)), 1.8) * curve(n, (0, 0), (0.01, 0.3), (0.2, 1), (0.5, 0.45), (1.2, 0))
    x *= 1 + 0.3 * noise(rng, n, 14, 1.2)
    for at in np.concatenate([[0.0], np.sort(rng.uniform(0.04, 1.0, 34))]):
        add(x, at, snap(rng, samples(0.05), 2100 * near(rng, 0.7), 1.7, 0.005), rng.uniform(0.3, 0.8) if at else 0.9)
    return x


# ---- Gensai ----

@recipe("RackBreak")             # an iron rack with lit matches: brackets snap, bars ring on stone, coals hiss out
def rack_break(rng):
    n, v = samples(1.1), near(rng, 0.06)
    bar = np.array([412, 1115, 2190, 3560]) * v
    x = np.zeros(n)
    for at, g in ((0.0, 1.0), (0.09, 0.55), (0.21, 0.6), (0.3, 0.35)):
        add(x, at + rng.uniform(0, 0.015), ring(samples(0.45), bar * near(rng, 0.12), (0.7, 1, 0.6, 0.3), (0.075, 0.06, 0.04, 0.025), rng), g)
    add(x, 0, snap(rng, samples(0.1), 1600, 2.3, 0.010), 1.4)
    add(x, 0, thud(rng, samples(0.25), 200, 85, 0.06), 1.3)
    x += 0.3 * noise(rng, n, 5200, 1.2) * curve(n, (0, 0), (0.2, 0), (0.26, 1), (0.6, 0.4), (1.1, 0))
    return x


@recipe("RunnerComes")           # two strokes on a small gong, and one heavy man starts to run
def runner_comes(rng):
    n, v = samples(1.15), near(rng, 0.03)
    x = np.zeros(n)
    for at, g in ((0.0, 1.0), (0.16, 0.85)):
        add(x, at, ring(samples(0.5), np.array([845, 1290, 2075, 2930]) * v, (1, 0.8, 0.45, 0.25), (0.13, 0.1, 0.06, 0.035), rng), g)
        add(x, at, snap(rng, samples(0.02), 2600, 1.6, 0.002), 0.5 * g)
    at, step = 0.4, 0.17
    while at < 1.02:
        add(x, at, thud(rng, samples(0.13), 160, 68, 0.036), 0.6 + 0.8 * at)
        add(x, at + 0.012, ring(samples(0.08), np.array([980, 1700, 2500]) * near(rng, 0.3), (0.7, 1, 0.5), (0.013,) * 3, rng), 0.16)
        at, step = at + step, step * 0.93
    return x


@recipe("CannonLoad")            # he feeds the big gun: a sack of powder, and two blows of a heavy ram
def cannon_load(rng):
    n, v = samples(1.15), near(rng, 0.05)
    x = 0.55 * grains(rng, n, 0.01 + 0.42 * rng.beta(1.2, 1.6, 420), 2400, 0.5, 0.0022)
    add(x, 0, snap(rng, samples(0.16), 480, 1.8, 0.03), 0.8)                                        # the sack is set down
    x += 0.35 * noise(rng, n, 640, 1.0) * bell(n, 0.1, 0.09, 0.2)
    for at in (0.56, 0.86):
        add(x, at, ring(samples(0.28), np.array([148, 317, 560, 905]) * v, (1, 0.9, 0.5, 0.3), (0.07, 0.055, 0.03, 0.018), rng), 1.3)
        add(x, at, snap(rng, samples(0.08), 900, 1.8, 0.012), 0.7)
    return x


@recipe("CannonWhite")           # the match burns white: a bright shiver that climbs as long as he can be struck
def cannon_white(rng):
    n, v = samples(0.74), near(rng, 0.02)
    t = clock(n)
    climb = v * 2 ** (0.42 * (t / 0.74))
    shiver = 0.68 + 0.32 * np.sin(2 * np.pi * np.cumsum(11 + 13 * t / 0.74) / SR)
    x = (tone(1568 * climb, (1, 0.3, 0.1)) + 0.75 * tone(2093 * climb, (1, 0.25))) * shiver
    x += 0.45 * noise(rng, n, 6100, 1.0) * (0.5 + 0.5 * t / 0.74)
    return x * curve(n, (0, 0), (0.005, 0.6), (0.6, 1), (0.74, 0))


def big_gun(rng, n, crack):
    x = np.zeros(n)
    add(x, 0, burst(rng, samples(1.0), 3.0, crack))
    x += 1.1 * sweep(rng, n, curve(n, (0, 1200), (0.3, 300), (n / SR, 120)), 1.8) * decay(n, 0.3, 0.004)
    return answer(rng, x, 0.22, 0.24, 5, 1000, 0.26)


@recipe("CannonFire")            # everything he put into it, straight at you
def cannon_fire(rng):
    n = samples(2.3)
    return drive(big_gun(rng, n, 0.9), 2.2) * curve(n, (0, 1), (1.4, 1), (2.3, 0))


@recipe("CannonMisfire")         # it goes off skyward: the barrel screams, iron falls, and so does he
def cannon_misfire(rng):
    n, v = samples(2.0), near(rng, 0.05)
    x = 0.8 * big_gun(rng, n, 0.6)
    x += 0.75 * ring(n, np.array([286, 455, 733, 1180, 1870]) * v, (1, 0.9, 0.7, 0.5, 0.3), (0.3, 0.26, 0.2, 0.13, 0.08), rng, 1 + 0.05 * np.exp(-clock(n) / 0.06))
    for at, g in ((0.62, 1.0), (0.84, 0.55), (0.98, 0.3)):
        add(x, at + rng.uniform(0, 0.02), ring(samples(0.4), np.array([312, 790, 1520, 2650]) * v * near(rng, 0.05), (1, 0.8, 0.5, 0.3), (0.09, 0.06, 0.04, 0.02), rng), g)
    add(x, 0.5, thud(rng, samples(0.3), 130, 54, 0.08), 1.6)
    return drive(x, 1.8) * curve(n, (0, 1), (1.3, 1), (2.0, 0))


# ---- Held, and free again. The first who does it is the catcher of chapter 3 ----

@recipe("Held")                  # iron closes around a sleeve, and rope draws tight
def held(rng):
    n, v = samples(0.6), near(rng, 0.06)
    x = ring(n, np.array([720, 1510, 2440]) * v, (0.8, 1, 0.5), (0.03, 0.024, 0.015), rng)
    add(x, 0, snap(rng, samples(0.15), 620, 1.7, 0.028), 1.1)
    at = 0.09
    while at < 0.5:                      # the opposite of the bow: it grinds slower and slower
        add(x, at, ring(samples(0.04), np.array([265, 480, 830]) * v, (1, 0.8, 0.5), (0.010, 0.007, 0.004), rng), 0.75)
        at += 0.013 + 0.055 * (at / 0.5) ** 2
    return x


@recipe("CutFree")               # one clean cut, the cord whips away
def cut_free(rng):
    n, v = samples(0.42), near(rng, 0.06)
    x = 0.8 * sweep(rng, n, v * curve(n, (0, 1500), (0.03, 4600), (0.2, 2200), (0.42, 1200)), 0.9) * bell(n, 0.02, 0.012, 0.07)
    add(x, 0.012, snap(rng, samples(0.06), 3300, 1.6, 0.005), 1.0)
    for at in (0.05, 0.085, 0.13):
        add(x, at, snap(rng, samples(0.05), 900 * near(rng, 0.2), 1.5, 0.009), 0.45)
    return add(x, 0.01, thud(rng, samples(0.12), 260, 150, 0.025), 0.5)


@recipe("DoorOpens")             # knuckles, a bar drawn back, a wooden door in its groove
def door_opens(rng):
    n, v = samples(1.2), near(rng, 0.05)
    x = np.zeros(n)
    for at in (0.0, 0.15):
        add(x, at, ring(samples(0.14), np.array([215, 430, 760, 1240]) * v, (1, 0.9, 0.5, 0.3), (0.035, 0.026, 0.016, 0.01), rng), 1.0)
    slide = curve(n, (0, 0), (0.42, 0), (0.5, 1), (0.92, 0.9), (0.98, 0), (1.2, 0))
    x += 0.4 * noise(rng, n, 520 * v, 1.8) * slide * (1 + 0.4 * noise(rng, n, 19, 1.0))
    return add(x, 0.97, thud(rng, samples(0.2), 190, 90, 0.04), 1.0)


# ---- Lime under the feet ----

@recipe("FootLime")              # a crust that gives, and dry powder that squeaks under the straw
def foot_lime(rng):
    n, v = samples(0.32), near(rng, 0.14)
    x = 0.6 * thud(rng, n, 125, 74, 0.03)
    x += 0.34 * noise(rng, n, 1900 * v, 1.3) * bell(n, 0.022, 0.012, 0.045)
    x += 0.26 * noise(rng, n, 2600 * v, 0.6) * bell(n, rng.uniform(0.12, 0.15), 0.025, 0.035) * (1 + 0.5 * noise(rng, n, 75, 0.8))
    return add(x, 0.004, grains(rng, samples(0.26), scatter(rng, 85, 0.0, 0.05), 3300 * v, 0.45, 0.0014), 0.3)


# ---- Where chapter 2 takes place. No shot, clap or drum may be in here: those mean something ----

def far(part, dull):
    return tilt(part, lambda f: lowpass(f, dull) * highpass(f, 120))


@recipe("AmbRange")              # a wide hard yard at the foot of a quarry: wind over stone, loose rope on poles, chisels far away
def amb_range(rng):
    n = samples(20)
    gust = swell(rng, n, 0.3, 1.0, 8)
    x = wide(rng, n, 310, 2.4, 0.4) * gust + 0.4 * wide(rng, n, 1150, 2.2, 0.25) * gust ** 2 + 0.12 * wide(rng, n, 4200, 1.8, 0.1) * gust ** 3
    for at in np.arange(0.4, 19.6, 0.83) + rng.uniform(-0.12, 0.12, 24):       # two masons who do not keep time together
        if rng.uniform() < 0.72:
            tick = ring(samples(0.2), np.array([1870, 2960, 4310]) * near(rng, 0.08), (1, 0.6, 0.3), (0.03, 0.02, 0.012), rng)
            place(rng, x, at, far(tick, 2400), rng.uniform(0.16, 0.4))
    for at in rng.uniform(0, 20, 9):
        rope = canes(rng, samples(0.4), np.cumsum(rng.uniform(0.04, 0.12, 3)), 310, 0.03)
        place(rng, x, at, far(rope, 1500), 0.35)
    return x


@recipe("AmbKiln")               # shaft kilns that never go out: a deep breath of fire, stones that crack and slip
def amb_kiln(rng):
    n = samples(20)
    draw = swell(rng, n, 0.6, 1.0, 26)
    x = 0.8 * wide(rng, n, 175, 1.5, 0.7) * draw + 0.5 * wide(rng, n, 430, 1.6, 0.4) * draw ** 2 + 0.17 * wide(rng, n, 2100, 2.6, 0.2) * swell(rng, n, 0.3, 1.0, 11)
    for at in rng.uniform(0, 20, 46):
        crack = snap(rng, samples(0.05), 1500 * near(rng, 0.8), 1.6, 0.003 + 0.003 * rng.exponential())
        place(rng, x, at, crack, 0.8 * rng.uniform(0.3, 1.0))
    for at in rng.uniform(0, 20, 6):                       # a handful of lime slides down a heap
        place(rng, x, at, far(grains(rng, samples(1.1), rng.beta(1.6, 2.5, 90), 1700, 0.5, 0.003), 3200), 0.5)
    return x


@recipe("AmbMarch")              # the column goes on through the night, a slope away: many feet nearly in step, gear, crickets that stop and start
def amb_march(rng):
    n = samples(20)
    x = 0.5 * wide(rng, n, 260, 2.3, 0.4) * swell(rng, n, 0.4, 1.0, 7)
    steps = 34                                             # twenty seconds hold them exactly, so the loop does not stumble
    near_us = swell(rng, n, 0.35, 1.0, 3)
    for i in range(steps):
        beat = 20.0 * i / steps
        for _ in range(9):
            at = beat + abs(rng.normal(0, 0.035))
            foot = thud(rng, samples(0.12), 130 * near(rng, 0.2), 72, 0.03) + 0.7 * snap(rng, samples(0.12), 760 * near(rng, 0.4), 1.7, 0.017)
            place(rng, x, at, far(foot, 1400), 0.33 * near_us[samples(beat) % n] * rng.uniform(0.4, 1.0))
        if rng.uniform() < 0.4:
            gear = ring(samples(0.1), np.array([1240, 2050, 3010]) * near(rng, 0.3), (1, 0.7, 0.4), (0.014, 0.01, 0.007), rng)
            place(rng, x, beat + rng.uniform(0, 0.3), far(gear, 2600), 0.14)
    t = clock(n)
    for pitch, rate, pan in ((4300, 31.0, 0.25), (3870, 26.0, 0.8)):
        sings = np.clip(3 * swell(rng, n, -0.6, 1.0, 7), 0, 1)
        chirp = np.sin(2 * np.pi * pitch * t) * np.clip(np.sin(2 * np.pi * rate * t), 0, 1) ** 2 * (np.sin(2 * np.pi * 1.6 * t) > -0.2)
        smooth = np.fft.irfft(np.fft.rfft(chirp * sings) * band(np.fft.rfftfreq(n, 1 / SR), pitch, 0.25), n)
        x[0] += 0.10 * np.sqrt(1 - pan) * smooth
        x[1] += 0.10 * np.sqrt(pan) * smooth
    return x


def whistle(points, seconds, rich=0.12):
    """One note of a bird: a pure voice that glides through (share of the time, Hz), softly begun and softly ended."""
    n = samples(seconds)
    pitch = np.exp(np.interp(np.linspace(0, 1, n), [at for at, _ in points], [np.log(hz) for _, hz in points]))
    return tone(pitch, (1, rich)) * np.sin(np.pi * np.linspace(0, 1, n)) ** 0.7


def sparrow(rng, own):
    """Chun: up and down again within a twentieth of a second, a little hoarse. `own` is the voice of this one bird."""
    top = own * 4700 * near(rng, 0.10)
    note = whistle(((0, top * 0.70), (0.3, top), (1, top * 0.58)), rng.uniform(0.05, 0.085), 0.3)
    return note * (1 + 0.5 * np.sin(2 * np.pi * 190 * clock(len(note))))


@recipe("AmbDawn")               # the first morning without a fire: hardly any wind, sparrows close by, two bulbuls and a crow a long way off
def amb_dawn(rng):
    n = samples(24)
    x = 0.36 * wide(rng, n, 240, 2.2, 0.4) * swell(rng, n, 0.4, 1.0, 6) + 0.05 * wide(rng, n, 2600, 2.2, 0.2) * swell(rng, n, 0.3, 1.0, 8)

    def sing(at, part, pan, gain, dull=None):
        part = far(part, dull) if dull else part
        for row, side in zip(x, (np.sqrt(1 - pan), np.sqrt(pan))):
            add(row, at % 24, part, gain * side, wrap=True)
    for own, pan, gain, starts in ((1.0, 0.32, 0.62, (0.9, 4.1, 9.6, 16.8, 20.7)), (1.13, 0.47, 0.42, (2.3, 10.4, 17.5)), (0.93, 0.78, 0.30, (6.2, 13.1, 22.4))):
        for start in starts:                               # each bird stays where it sits, calls a few times and listens
            at = start + rng.uniform(-0.3, 0.3)
            for _ in range(rng.integers(2, 6)):
                sing(at, sparrow(rng, own), pan, gain * rng.uniform(0.6, 1.0))
                at += rng.uniform(0.17, 0.42)
    for start, pan, gain in ((3.2, 0.9, 0.17), (12.0, 0.88, 0.2), (14.9, 0.1, 0.12)):          # hiiyo, hiiyo: a bulbul, thin with distance
        for i in range(rng.integers(2, 4)):
            v = near(rng, 0.05)
            sing(start + 0.62 * i, whistle(((0, 2500 * v), (0.35, 3300 * v), (0.7, 3050 * v), (1, 2100 * v)), 0.42), pan, gain, 3600)
    for start in (7.5, 8.35, 19.2):                        # one crow, beyond the fields. Never more: he is not a sign of anything
        caw = tone(np.full(samples(0.36), 480.0) * curve(samples(0.36), (0, 0.9), (0.08, 1.06), (0.36, 0.82)), 0.8 ** np.arange(9)) * curve(samples(0.36), (0, 0), (0.04, 1), (0.24, 0.8), (0.36, 0))
        sing(start, tilt(caw * (1 + 0.6 * np.sin(2 * np.pi * 62 * clock(len(caw)))), lambda f: band(f, 1250, 1.2)), 0.64, 0.12, 1900)
    return x
