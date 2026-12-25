"""One recipe per cue. A recipe gets its own random generator and returns samples at 48 kHz: one row, or two for a loop.

Only the balance inside a sound matters here; SourceAudio/audio_events.json sets the final loudness. Every variation
calls the same recipe with another generator, so recipes draw their differences from `rng`.
"""
import numpy as np

from synth import SR, add, band, bell, clock, curve, decay, drive, grains, highpass, lowpass, noise, pluck, ring, samples, sweep, tilt, tone

RECIPES = {}


def recipe(name):
    def register(function):
        RECIPES[name] = function
        return function
    return register


def near(rng, amount=0.06):
    return 2 ** rng.uniform(-amount, amount)


def thud(rng, n, start, end, tau, drop=0.03):
    """A blunt low blow: the pitch falls as the struck mass gives way."""
    t = clock(n)
    pitch = end + (start - end) * np.exp(-t / drop)
    return tone(pitch * near(rng), (1, 0.35, 0.12)) * decay(n, tau, 0.0015)


def snap(rng, n, centre, octaves, tau):
    return noise(rng, n, centre, octaves) * decay(n, tau, 0.0003)


def scatter(rng, count, start, spread):
    """Random moments that are dense at first and thin out."""
    return start + rng.exponential(spread, count)


# ---- Warnings. Each kind has its own register, number of beats, pitch movement and texture, so that one difference
# survives when another is masked. Variations stay within 2 percent: a warning must be recognised, not admired. ----

@recipe("WarnNormal")            # one dry wooden clap, middle register, flat
def warn_normal(rng):
    n, v = samples(0.17), near(rng, 0.03)
    x = ring(n, np.array([1180, 1960, 3050, 4300]) * v, (1, 0.5, 0.28, 0.12), (0.034, 0.022, 0.013, 0.008), rng)
    add(x, 0, snap(rng, samples(0.02), 2400, 1.6, 0.0025), 0.35)
    return x


@recipe("WarnHeavy")             # one big drum, low register, falling and long
def warn_heavy(rng):
    n, v = samples(0.45), near(rng, 0.03)
    bend = v * (0.62 + 0.38 * np.exp(-clock(n) / 0.09))
    x = ring(n, (225, 358, 482, 597, 716), (1, 0.75, 0.5, 0.35, 0.2), (0.17, 0.13, 0.1, 0.08, 0.06), rng, bend)
    x = drive(x, 1.8) * curve(n, (0, 1), (0.33, 1), (0.45, 0))
    add(x, 0, snap(rng, samples(0.05), 520, 1.5, 0.01), 0.22)
    return x


@recipe("WarnUnparryable")       # two harsh stabs, upper register, two pitches grinding against each other
def warn_unparryable(rng):
    n, v = samples(0.32), near(rng, 0.03)
    x = np.zeros(n)
    for at, length in ((0.0, 0.085), (0.13, 0.17)):
        m = samples(length)
        flat = np.full(m, 1720.0 * v)
        stab = tone(flat, (1, 0, 0.75, 0, 0.4)) + tone(flat * 1.075, (1, 0, 0.75, 0, 0.4))
        add(x, at, drive(stab, 1.6) * curve(m, (0, 0), (0.002, 1), (length - 0.03, 0.8), (length, 0)))
    return x


@recipe("WarnUndodgeable")       # three quick hollow notes that climb, middle-low register
def warn_undodgeable(rng):
    n, v = samples(0.32), near(rng, 0.03)
    x = np.zeros(n)
    for at, pitch, length in ((0.0, 590, 0.07), (0.085, 745, 0.07), (0.17, 940, 0.14)):
        m = samples(length)
        note = tone(np.full(m, pitch * v), (1, 0.05, 0.22, 0, 0.06)) + 0.06 * noise(rng, m, pitch * 2, 1.0)
        add(x, at, note * curve(m, (0, 0), (0.004, 1), (length * 0.6, 0.8), (length, 0)))
    return x


@recipe("WarnCharge")            # one growl that climbs without a break and flutters faster and faster
def warn_charge(rng):
    n, v = samples(0.48), near(rng, 0.03)
    t = clock(n)
    pitch = v * 370 * 2 ** (1.9 * (t / 0.48) ** 1.2)
    flutter = 0.62 + 0.38 * np.cos(2 * np.pi * np.cumsum(curve(n, (0, 22), (0.48, 52))) / SR)
    x = tone(pitch, [1 / k ** 0.55 for k in range(1, 9)]) * flutter    # strong overtones: a falling body must not cover it
    x += 0.35 * sweep(rng, n, pitch * 3, 1.2) * flutter
    return drive(x, 1.6) * curve(n, (0, 0), (0.003, 0.75), (0.4, 1), (0.48, 0))


@recipe("WarnProjectile")        # one thin whistle that sinks, highest register, almost a pure tone
def warn_projectile(rng):
    n, v = samples(0.27), near(rng, 0.03)
    t = clock(n)
    pitch = v * (4350 - 900 * (t / 0.27) ** 0.8 + 45 * np.sin(2 * np.pi * 31 * t))
    x = tone(pitch, (1, 0.06)) + 0.12 * sweep(rng, n, pitch, 0.25)
    return x * curve(n, (0, 0), (0.003, 1), (0.2, 0.75), (0.27, 0))


# ---- Swings: air noise whose pitch follows the speed of the weapon. The loudest moment is `syncMs` in the event file. ----

@recipe("SwingLight")
def swing_light(rng):
    n, v = samples(0.23), near(rng, 0.2)
    speed = bell(n, 0.08, 0.05, 0.07)
    air = sweep(rng, n, v * (520 + 1500 * speed), 1.3) * bell(n, 0.08, 0.034, 0.05)
    edge = sweep(rng, n, v * (1500 + 3000 * speed), 0.35) * bell(n, 0.08, 0.02, 0.03)
    return air + 0.3 * edge


@recipe("SwingThrust")
def swing_thrust(rng):
    n, v = samples(0.24), near(rng, 0.15)
    speed = bell(n, 0.105, 0.07, 0.03)
    air = sweep(rng, n, v * (700 + 2300 * speed), 0.8) * bell(n, 0.105, 0.045, 0.022)
    cloth = noise(rng, n, 900, 1.8) * bell(n, 0.115, 0.03, 0.04)
    return air + 0.3 * cloth


@recipe("SwingHeavy")
def swing_heavy(rng):
    n, v = samples(0.6), near(rng, 0.15)
    speed = bell(n, 0.25, 0.14, 0.17)
    turn = np.cumsum(14 + 22 * speed) / SR
    flutter = 1 + 0.25 * np.cos(2 * np.pi * (turn - turn[samples(0.25)]) + rng.uniform(-0.5, 0.5))    # strongest at the mark
    air = sweep(rng, n, v * (170 + 620 * speed), 1.5) * bell(n, 0.25, 0.075, 0.1) * flutter
    edge = sweep(rng, n, v * (600 + 1500 * speed), 0.8) * bell(n, 0.25, 0.05, 0.07)
    return air + 0.5 * edge


@recipe("Dodge")                 # a push of the feet and a flap of cloth
def dodge(rng):
    n, v = samples(0.3), near(rng, 0.12)
    x = 0.8 * sweep(rng, n, v * curve(n, (0, 500), (0.07, 1300), (0.3, 450)), 1.6) * bell(n, 0.06, 0.04, 0.09)
    add(x, 0, thud(rng, samples(0.12), 120, 75, 0.035), 0.5)
    return add(x, 0, grains(rng, n, scatter(rng, 45, 0.02, 0.06), 2600 * v, 0.5, 0.0016), 0.35)


# ---- What a weapon meets. The first 30 ms carry the material. ----

@recipe("HitFlesh")
def hit_flesh(rng):
    n = samples(0.26)
    x = thud(rng, n, 210, 78, 0.05)
    add(x, 0, snap(rng, samples(0.12), 950 * near(rng, 0.2), 1.7, 0.017), 0.42)
    return add(x, 0.012, grains(rng, samples(0.2), scatter(rng, 26, 0.0, 0.035), 1500, 0.45, 0.004, rise=0.5), 0.12)


@recipe("HitCloth")
def hit_cloth(rng):
    n = samples(0.24)
    x = 0.8 * thud(rng, n, 150, 88, 0.035)
    add(x, 0, snap(rng, n, 480 * near(rng, 0.2), 1.6, 0.035), 0.5)
    return add(x, 0.004, grains(rng, samples(0.18), scatter(rng, 60, 0.0, 0.03), 3200, 0.6, 0.0009), 0.16)


@recipe("HitArmour")             # iron plates laced on a body: a clank, then the neighbours rattle
def hit_armour(rng):
    n, v = samples(0.42), near(rng, 0.1)
    plate = np.array([870, 1390, 2130, 2980, 4120, 5480]) * v
    x = ring(n, plate, (0.6, 1, 0.8, 0.6, 0.35, 0.2), (0.05, 0.065, 0.055, 0.045, 0.03, 0.02), rng)
    for at in rng.uniform(0.03, 0.15, 4):
        add(x, at, ring(samples(0.12), plate * near(rng, 0.5) * 1.3, (0.7, 1, 0.6, 0.3), (0.018,) * 4, rng), 0.16)
    add(x, 0, snap(rng, samples(0.05), 3200, 2.0, 0.004), 0.7)
    return add(x, 0, thud(rng, samples(0.2), 190, 95, 0.04), 1.1)


@recipe("HitWood")
def hit_wood(rng):
    n, v = samples(0.3), near(rng, 0.12)
    x = ring(n, np.array([205, 415, 690, 1120, 1740]) * v, (1, 0.9, 0.6, 0.35, 0.2), (0.05, 0.036, 0.026, 0.016, 0.01), rng)
    add(x, 0, snap(rng, samples(0.05), 1700, 2.2, 0.004), 0.6)
    return add(x, 0.006, grains(rng, samples(0.2), scatter(rng, 14, 0.0, 0.03), 2300, 0.5, 0.002), 0.22)


@recipe("Block")                 # shaft on shaft: dull and short, so it never sounds like the reward of a parry
def block(rng):
    n, v = samples(0.3), near(rng, 0.1)
    x = ring(n, np.array([330, 610, 980, 1480]) * v, (0.9, 1, 0.55, 0.3), (0.045, 0.04, 0.03, 0.018), rng)
    x += 0.25 * ring(n, np.array([1870, 2640]) * v, (1, 0.6), (0.05, 0.035), rng)
    add(x, 0, snap(rng, samples(0.05), 1300, 2.0, 0.005), 0.7)
    return add(x, 0, thud(rng, samples(0.2), 170, 90, 0.045), 0.8)


@recipe("Parry")                 # steel that keeps ringing
def parry(rng):
    n, v = samples(0.75), near(rng, 0.06)
    steel = np.array([2310, 3170, 4420, 5830, 7390, 9100]) * v
    x = ring(n, steel, (1, 0.9, 0.7, 0.5, 0.3, 0.2), (0.24, 0.2, 0.15, 0.1, 0.07, 0.04), rng)
    x += 0.7 * ring(n, steel * 1.004, (1, 0.9, 0.7, 0.5, 0.3, 0.2), (0.22, 0.18, 0.13, 0.1, 0.07, 0.04), rng)
    add(x, 0, snap(rng, samples(0.05), 5200, 2.0, 0.003), 1.4)
    return add(x, 0, thud(rng, samples(0.15), 300, 160, 0.03), 0.8)


@recipe("PerfectDodge")          # the air is sucked away, then two clear notes a fifth apart hang in the slowed moment
def perfect_dodge(rng):
    n, v = samples(0.85), near(rng, 0.03)
    x = 0.5 * sweep(rng, n, curve(n, (0, 2400), (0.1, 500), (0.85, 300)), 1.4) * bell(n, 0.02, 0.02, 0.09)
    for at, f, g in ((0.03, 880, 1.0), (0.075, 1320, 0.8)):
        add(x, at, ring(samples(0.75), np.array([1, 2.0, 3.01]) * f * v, (1, 0.3, 0.1), (0.24, 0.13, 0.07)) * curve(samples(0.75), (0, 0), (0.008, 1), (0.75, 1)), g)
    return add(x, 0, thud(rng, samples(0.3), 130, 60, 0.09), 0.9)


@recipe("GuardBreak")            # wood gives way and everything drops: bad news for whoever was guarding
def guard_break(rng):
    n, v = samples(0.65), near(rng, 0.08)
    x = tone(v * (75 + 250 * np.exp(-clock(n) / 0.12)), (1, 0.5, 0.35, 0.2)) * decay(n, 0.17, 0.002)
    for at, g in ((0, 1.3), (0.028, 0.8), (0.07, 0.6)):
        add(x, at + rng.uniform(0, 0.006), snap(rng, samples(0.09), 1500 * near(rng, 0.3), 1.8, 0.012), g)
    return add(x, 0.02, grains(rng, samples(0.4), scatter(rng, 30, 0.02, 0.08), 1100, 0.6, 0.005), 0.3)


@recipe("PostureBreak")          # a cracked gong: an opening for whoever caused it
def posture_break(rng):
    n, v = samples(1.15), near(rng, 0.06)
    gong = np.array([176, 289, 431, 562, 748, 1015, 1390]) * v
    x = ring(n, gong, (1, 0.9, 0.8, 0.65, 0.5, 0.35, 0.2), (0.36, 0.32, 0.27, 0.22, 0.17, 0.12, 0.08), rng)
    x += 0.6 * ring(n, gong * 1.011, (1, 0.9, 0.8, 0.65, 0.5, 0.35, 0.2), (0.33, 0.3, 0.25, 0.2, 0.15, 0.1, 0.07), rng)
    add(x, 0, snap(rng, samples(0.12), 2100, 2.4, 0.012), 1.8)
    return add(x, 0, thud(rng, samples(0.4), 160, 48, 0.12), 1.8)


@recipe("BodyFall")              # knees, then the trunk, then loose gear
def body_fall(rng):
    n = samples(0.8)
    x = np.zeros(n)
    second = rng.uniform(0.17, 0.24)
    for at, g, low in ((0, 0.6, 70), (second, 1.0, 52)):
        add(x, at, thud(rng, samples(0.3), 130, low, 0.07), g)
        add(x, at, snap(rng, samples(0.25), 520, 1.9, 0.05), 0.55 * g)
    return add(x, second, grains(rng, samples(0.5), scatter(rng, 40, 0.0, 0.09), 1800, 0.7, 0.003), 0.14)


# ---- Footsteps ----

@recipe("FootMud")               # weight goes in, the mud closes, the sole pulls free
def foot_mud(rng):
    n, v = samples(0.34), near(rng, 0.15)
    x = 0.8 * thud(rng, n, 120, 70, 0.04)
    x += 0.4 * noise(rng, n, 420 * v, 1.6) * bell(n, 0.02, 0.012, 0.05)
    free = rng.uniform(0.15, 0.19)
    x += 0.32 * sweep(rng, n, v * curve(n, (0, 380), (free - 0.04, 380), (free + 0.05, 1250), (0.34, 1300)), 0.7) * bell(n, free, 0.03, 0.03)
    return add(x, 0.01, grains(rng, samples(0.28), rng.uniform(0, 0.22, 22), 900 * v, 0.5, 0.004, rise=0.6), 0.12)


@recipe("FootGrass")             # dry stalks bend and slide; hardly any weight
def foot_grass(rng):
    n, v = samples(0.3), near(rng, 0.12)
    x = 0.45 * thud(rng, n, 100, 65, 0.035)
    x += 0.12 * noise(rng, n, 1100 * v, 1.8) * bell(n, 0.03, 0.018, 0.05)
    x += 0.22 * noise(rng, n, 3300 * v, 1.4) * (bell(n, 0.035, 0.02, 0.05) + 0.5 * bell(n, rng.uniform(0.13, 0.18), 0.03, 0.05))
    return add(x, 0, grains(rng, samples(0.26), rng.uniform(0.002, 0.22, 70), 4200 * v, 0.45, 0.0011), 0.2)


@recipe("FootWood")              # a straw sandal on planks with air below
def foot_wood(rng):
    n, v = samples(0.28), near(rng, 0.15)
    planks = np.array([124, 198, 312, 470, 740]) * v
    x = ring(n, planks, (0.75, 0.8, 0.9, 0.6, 0.35), (0.055, 0.045, 0.035, 0.022, 0.012), rng)
    add(x, 0, snap(rng, samples(0.05), 1100, 2.0, 0.006), 0.35)
    return add(x, rng.uniform(0.05, 0.08), ring(samples(0.15), planks * 1.1, (0.8, 1, 0.8, 0.5, 0.2), (0.03,) * 5, rng), 0.3)


# ---- Bow, spear and the charge ----

@recipe("BowDraw")               # wood and string creak while the archer still follows you; then silence means: move
def bow_draw(rng):
    n, v = samples(0.4), near(rng, 0.1)
    x = np.zeros(n)
    at = 0.004
    while at < 0.36:                     # the string sticks and slips, faster as the pull grows
        body = np.array([520, 910, 1480, 2350]) * v * (1 + 0.5 * at / 0.36)
        add(x, at, ring(samples(0.03), body, (0.7, 1, 0.7, 0.4), (0.005, 0.004, 0.003, 0.002), rng), 0.4 + at / 0.5)
        at += rng.uniform(0.75, 1.25) / (45 + 110 * at / 0.36)
    x += 0.09 * noise(rng, n, 2600, 1.2) * curve(n, (0, 0.2), (0.34, 1), (0.365, 0), (0.4, 0))
    return x * curve(n, (0, 0), (0.003, 1), (0.355, 1), (0.375, 0), (0.4, 0))


@recipe("BowRelease")            # the limbs slap, the string hums, the arrow is gone
def bow_release(rng):
    n, v = samples(0.42), near(rng, 0.08)
    hum = 148 * v * (1 + 0.12 * np.exp(-clock(n) / 0.03))
    x = tone(hum, (1, 0.8, 0.65, 0.5, 0.35, 0.25, 0.15)) * decay(n, 0.075)
    add(x, 0, ring(samples(0.15), np.array([390, 830, 1450]) * v, (1, 0.8, 0.5), (0.022, 0.016, 0.01), rng), 1.1)
    add(x, 0, snap(rng, samples(0.05), 2600, 2.0, 0.003), 1.0)
    return x + 0.45 * sweep(rng, n, v * curve(n, (0, 3400), (0.25, 1300), (0.42, 900)), 0.9) * bell(n, 0.035, 0.02, 0.09)


@recipe("ArrowImpact")           # the head bites into wood and the shaft shivers
def arrow_impact(rng):
    n, v = samples(0.45), near(rng, 0.1)
    x = ring(n, np.array([260, 540, 1010, 1790]) * v, (1, 0.9, 0.5, 0.3), (0.03, 0.025, 0.016, 0.01), rng)
    add(x, 0, snap(rng, samples(0.04), 2800, 1.8, 0.003), 0.9)
    shiver = 1 + 0.9 * np.sin(2 * np.pi * 34 * v * clock(n))
    return x + 0.35 * tone(np.full(n, 430 * v), (1, 0.5, 0.3)) * shiver * decay(n, 0.09, 0.006)


@recipe("ChargeWindup")          # feet dig in and gear tightens; the plant at 0.4 s is the moment the line is fixed
def charge_windup(rng):
    n, v = samples(0.6), near(rng, 0.1)
    x = 0.55 * sweep(rng, n, v * curve(n, (0, 260), (0.38, 620), (0.6, 300)), 1.4) * curve(n, (0, 0.35), (0.36, 1), (0.42, 0.25), (0.6, 0.1))
    x *= 1 + 0.4 * noise(rng, n, 24, 1.0)
    add(x, 0.01, grains(rng, samples(0.4), rng.uniform(0, 0.38, 60), 1300 * v, 0.7, 0.002), 0.2)
    add(x, 0.4, thud(rng, samples(0.2), 150, 58, 0.06), 1.5)
    return add(x, 0.4, snap(rng, samples(0.15), 520, 1.8, 0.02), 0.6)


@recipe("SpearStuck")            # a deep bite into a post, splitting fibres, and a long shaft that swings
def spear_stuck(rng):
    n, v = samples(1.25), near(rng, 0.08)
    x = ring(n, np.array([92, 163, 248, 421, 700, 1130]) * v, (1, 1, 0.85, 0.6, 0.4, 0.25), (0.13, 0.1, 0.08, 0.05, 0.03, 0.02), rng)
    add(x, 0, snap(rng, samples(0.12), 1500, 2.4, 0.009), 1.5)
    for at in (0.05, 0.11, 0.2):
        add(x, at + rng.uniform(0, 0.03), snap(rng, samples(0.06), 2300 * near(rng, 0.4), 1.4, 0.005), 0.55)
    wobble = 1 + 0.95 * np.sin(2 * np.pi * np.cumsum(curve(n, (0, 17), (1.25, 12))) / SR)
    x += 0.38 * tone(np.full(n, 205 * v), (1, 0.7, 0.45, 0.25)) * wobble * decay(n, 0.33, 0.02)
    return add(x, 0.1, grains(rng, samples(0.8), scatter(rng, 22, 0.05, 0.16), 2700, 0.5, 0.003), 0.16)


@recipe("ChargeRun")             # half a second of running: heavy feet that come faster, loose plates, and the air he pushes
def charge_run(rng):
    n, v = samples(0.56), near(rng, 0.08)
    x = 0.55 * sweep(rng, n, v * curve(n, (0, 240), (0.4, 620), (0.56, 420)), 1.7) * curve(n, (0, 0.3), (0.38, 1), (0.56, 0))
    at, step = 0.0, 0.135
    while at < 0.45:
        add(x, at, thud(rng, samples(0.13), 165, 66, 0.036), 1.5)
        add(x, at, snap(rng, samples(0.06), 640 * v, 1.8, 0.012), 0.6)
        add(x, at + 0.015, ring(samples(0.09), np.array([1010, 1720, 2540]) * near(rng, 0.3), (0.7, 1, 0.5), (0.014,) * 3, rng), 0.2)
        at, step = at + step * near(rng, 0.08), step * 0.9
    return x


@recipe("HornCall")              # a conch shell: the lips catch, the note swells and climbs a fifth. It stands in for a shout
def horn_call(rng):
    n, v = samples(0.82), near(rng, 0.04)
    t = clock(n)
    pitch = v * curve(n, (0, 205), (0.05, 232), (0.3, 234), (0.4, 349), (0.82, 344)) * (1 + 0.008 * np.sin(2 * np.pi * 5.6 * t) * np.minimum(1, t / 0.5))
    x = tone(pitch, (0.8, 1, 0.75, 0.55, 0.38, 0.26, 0.16, 0.1))
    x += 0.2 * sweep(rng, n, pitch * 3, 1.4) + 0.5 * tone(pitch * 1.006, (0.4, 0.6, 0.5, 0.3, 0.2))
    x = drive(x, 1.5) * curve(n, (0, 0), (0.006, 0.55), (0.12, 0.85), (0.5, 1), (0.7, 0.8), (0.82, 0))
    return add(x, 0, snap(rng, samples(0.05), 900, 1.8, 0.008), 0.35)


@recipe("HelpArrives")           # the answer to the horn: several pairs of feet running up, shafts knocking together
def help_arrives(rng):
    n = samples(1.05)
    x = np.zeros(n)
    for start in (0.0, rng.uniform(0.01, 0.05), rng.uniform(0.06, 0.1)):
        at, step, weight = start, rng.uniform(0.15, 0.19), near(rng, 0.25)
        while at < 0.85:
            add(x, at, thud(rng, samples(0.12), 150 * weight, 72 * weight, 0.034), 0.5 + 0.7 * at)
            add(x, at, snap(rng, samples(0.08), 760 * weight, 1.8, 0.014), 0.3 + 0.35 * at)
            at += step * near(rng, 0.06)
    for at in np.sort(rng.uniform(0.02, 0.85, 7)):
        shaft = np.array([420, 790, 1310]) * near(rng, 0.3)
        add(x, at, ring(samples(0.12), shaft, (1, 0.8, 0.4), (0.026, 0.02, 0.012), rng), 0.4 + 0.3 * at)
    return x * curve(n, (0, 1), (0.8, 1), (1.05, 0))


@recipe("WardBreak")             # the red bib tears and a small bell on it drops: the protection is spent
def ward_break(rng):
    n, v = samples(0.7), near(rng, 0.04)
    x = 0.8 * sweep(rng, n, v * curve(n, (0, 1300), (0.12, 3100), (0.7, 2600)), 1.2) * curve(n, (0, 0), (0.004, 1), (0.1, 0.8), (0.16, 0), (0.7, 0))
    add(x, 0.0, grains(rng, samples(0.2), rng.uniform(0, 0.13, 55), 3600, 0.5, 0.0012), 0.3)
    for at, g in ((0.09, 1.0), (0.2, 0.45), (0.27, 0.25)):
        add(x, at, ring(samples(0.42), np.array([1480, 2230, 3390, 4730]) * v, (1, 0.7, 0.4, 0.2), (0.11, 0.08, 0.05, 0.03), rng), g)
    return add(x, 0, thud(rng, samples(0.2), 140, 70, 0.05), 0.7)


@recipe("GrudgeMark")            # a breath drawn in and two dull beats: somebody has been singled out
def grudge_mark(rng):
    n, v = samples(0.62), near(rng, 0.05)
    x = 0.35 * sweep(rng, n, v * curve(n, (0, 420), (0.16, 1150), (0.62, 500)), 1.0) * curve(n, (0, 0.5), (0.15, 1), (0.2, 0.1), (0.62, 0))
    for at, g in ((0.0, 0.6), (0.18, 1.0), (0.36, 0.7)):
        add(x, at, thud(rng, samples(0.24), 118 * v, 62 * v, 0.06, 0.05), g)
        add(x, at, ring(samples(0.2), np.array([236, 251, 402]) * v, (1, 0.9, 0.4), (0.05, 0.05, 0.03), rng), 0.55 * g)
    return x


# ---- Interface: strings and paper, soft against the fight ----

@recipe("UiConfirm")
def ui_confirm(rng):
    n, v = samples(0.34), near(rng, 0.02)
    x = pluck(n, 587.3 * v, 0.4, 0.16)
    return add(x, 0.055, pluck(samples(0.28), 880.0 * v, 0.4, 0.15), 0.9)


@recipe("UiDeny")
def ui_deny(rng):
    n, v = samples(0.32), near(rng, 0.02)
    x = pluck(n, 233.1 * v, rng.uniform(0.42, 0.58), 0.07)
    return add(x, rng.uniform(0.08, 0.1), pluck(samples(0.21), 174.6 * v, rng.uniform(0.42, 0.58), 0.07), rng.uniform(0.8, 1.1))


@recipe("UiReward")
def ui_reward(rng):
    n, v = samples(1.5), near(rng, 0.01)
    x = np.zeros(n)
    for i, f in enumerate((440.0, 587.3, 659.3, 880.0)):
        at = 0.085 * i + rng.uniform(0, 0.012)
        add(x, at, pluck(n - samples(0.4), f * v, 0.45, 0.42), 0.75 + 0.1 * i)
    return add(x, 0.34, ring(n - samples(0.4), np.array([1, 2.02, 2.98]) * 1760 * v, (1, 0.35, 0.15), (0.4, 0.2, 0.1)), 0.18)


# ---- Ambience: two rows, and every part wraps around the end ----

def swell(rng, n, low, high, slowest):
    """Slow random movement between two values that ends where it began."""
    t = np.arange(n) / n
    wave = sum(np.sin(2 * np.pi * (k * t + rng.uniform())) / k ** 0.5 for k in range(1, slowest + 1))
    wave = (wave - wave.min()) / (wave.max() - wave.min())
    return low + (high - low) * wave


def wide(rng, n, centre, octaves, share):
    """Noise with `share` of its power common to both ears."""
    common = noise(rng, n, centre, octaves)
    return np.stack([np.sqrt(share) * common + np.sqrt(1 - share) * noise(rng, n, centre, octaves) for _ in range(2)])


def place(rng, beds, seconds, part, gain):
    """Adds one event at a random place between the ears."""
    pan = rng.uniform(0.15, 0.85)
    for bed, side in zip(beds, (np.sqrt(1 - pan), np.sqrt(pan))):
        add(bed, seconds, part, gain * side, wrap=True)


@recipe("AmbWind")
def amb_wind(rng):
    n = samples(24)
    gust = swell(rng, n, 0.25, 1.0, 9)
    x = wide(rng, n, 230, 2.6, 0.4) * gust + 0.35 * wide(rng, n, 700, 2.6, 0.3) * gust ** 2 + 0.16 * wide(rng, n, 3200, 2.4, 0.1) * gust ** 2
    for howl in (470, 640, 890):         # narrow notes that come and go, as wind makes at the edge of a roof
        x += 0.22 * wide(rng, n, howl, 0.12, 0.5) * swell(rng, n, 0.0, 1.0, 11) ** 3
    return x


@recipe("AmbRiver")
def amb_river(rng):
    n = samples(20)
    x = wide(rng, n, 380, 2.4, 0.3) * swell(rng, n, 0.75, 1.0, 14) + 0.45 * wide(rng, n, 1900, 2.2, 0.2)
    for side in range(2):                # bubbles: short pings whose pitch climbs as they close
        x[side] += 0.5 * grains(rng, n, rng.uniform(0, 20, 2600), 850, 0.6, 0.006, wrap=True, rise=0.35)
    return x


@recipe("AmbFire")
def amb_fire(rng):
    n = samples(16)
    lick = swell(rng, n, 0.4, 1.0, 60)
    x = 0.5 * wide(rng, n, 150, 2.0, 0.7) * lick + 0.3 * wide(rng, n, 520, 2.8, 0.4) * lick ** 2 + 0.14 * wide(rng, n, 3000, 3.0, 0.3) * swell(rng, n, 0.4, 1.0, 30)
    for at in rng.uniform(0, 16, 230):
        size = min(rng.exponential(1.0), 3.0)
        m = samples(0.03)
        crack = snap(rng, m, 2600 * near(rng, 1.0) / (1 + 0.3 * size), 1.6, 0.0015 + 0.002 * size)
        place(rng, x, at, crack, 0.6 * size)
    return x


@recipe("AmbWell")               # the well is dry, and its dryness is a clue: hollow air, rope and grit, never water
def amb_well(rng):
    n = samples(24)
    x = 0.4 * wide(rng, n, 96, 0.5, 0.8) * swell(rng, n, 0.5, 1.0, 7) + 0.4 * wide(rng, n, 285, 0.4, 0.6) * swell(rng, n, 0.3, 1.0, 9)
    x += 0.16 * wide(rng, n, 480, 0.3, 0.5) * swell(rng, n, 0.2, 1.0, 9) + 0.14 * wide(rng, n, 900, 2.6, 0.2) * swell(rng, n, 0.3, 1.0, 5)

    def echoing(at, part, gain):         # the shaft answers a few times, duller each time
        for i in range(5):
            place(rng, x, at + 0.043 * i * (1 + 0.1 * i), tilt(part, lambda f, i=i: lowpass(f, 4500 / (1 + i))), 1.6 * gain * 0.6 ** i)
    for at in rng.uniform(0, 24, 9):     # crumbs of earth fall down the shaft
        echoing(at, grains(rng, samples(0.5), scatter(rng, 6, 0.0, 0.07), 1500, 0.5, 0.004), 0.8)
    for at in (3.1, 9.4, 13.0, 20.6):    # the new rope takes a load
        m = samples(0.9)
        creak = np.zeros(m)
        when = 0.02
        while when < 0.75:
            add(creak, when, ring(samples(0.05), np.array([310, 540, 890]) * near(rng, 0.03), (1, 0.8, 0.4), (0.009, 0.006, 0.004), rng), np.sin(np.pi * when / 0.75))
            when += rng.uniform(0.8, 1.2) / (16 + 22 * when)
        echoing(at, creak, 0.9)
    return np.stack([np.fft.irfft(np.fft.rfft(row) * highpass(np.fft.rfftfreq(n, 1 / SR), 45), n) for row in x])


# The other files take their helpers from this one, so they come last; importing them registers their recipes.
import music          # noqa: E402,F401
import recipes_ch2    # noqa: E402,F401
import music_ch3      # noqa: E402,F401
import recipes_ch3    # noqa: E402,F401
import music_ch4      # noqa: E402,F401
import recipes_ch4    # noqa: E402,F401
import music_ch5      # noqa: E402,F401
import recipes_ch5    # noqa: E402,F401
