"""Chapter 3: the fork and the rope of the jail, a writing brush, the rolled white banner, and the six things that hang on the mound.

Measures, pivots and sockets: section 12.1 of Docs/ARCHITECTURE.md. Weapons lie along +X with the pivot at the main hand's grip, +Z up; the
things of the mound hang from their pivot along -Z, so that the same piece fits a belt and a stake.
"""
import math

import numpy as np

import assets_props
from assets_props import lathe, plain_uv
from character_wear import borrow, turned
from hata_mesh import (Asset, bamboo, blades, box_uv, catmull, cube_sphere, fbm, frame, grain_uv, lashing, log, noise, quad_uv, rng, rope, slab, smoothstep, timber, tube, unit)

SHAFT = 0.0175


# The jail ------------------------------------------------------------------------------------------------------------------
def bar(a, path, half, mat, key, **mask):
    """A forged bar with hammered flats and broken edges: (half width across the plane, half height) for every point of the path."""
    P = np.asarray(path, float)
    half = np.asarray(half, float)
    T = unit(np.gradient(P, axis=0))
    up = np.array([0.0, 0.0, 1.0])
    side = unit(np.cross(up, T))
    e = 0.62
    ring = [(1, e), (e, 1), (-e, 1), (-1, e), (-1, -e), (-e, -1), (e, -1), (1, -e)] if a.detail < 2 else [(1, 1), (-1, 1), (-1, -1), (1, -1)]
    beaten = 1 + 0.045 * noise(P * 38 + 3.0, 1.0, 5)[:, None] if a.detail == 0 else 1.0
    R = np.stack([P + side * (half[:, :1] * u * beaten) + up * (half[:, 1:] * v * beaten) for u, v in ring], 1)
    a.loft(R, plain_uv(R, mat), mat, **mask)


def sasumata(a):
    """The fork of the jailers, 2.40 m: a blunt iron U that takes a man by the neck or the arm, and barbs below it against his hands."""
    log(a, (-0.93, 0, 0), (1.02, 0, 0), SHAFT, SHAFT * 0.97, "WoodOak", "shaft", bow=0.0012, rough=0.0005, seg=0.11, sides=(18, 10, 6), dirt=0.16)
    # Where the hands go, the wood is dark from them; a turn of cord ends each grip.
    for x in (-0.86, -0.58, -0.15, 0.17):
        lashing(a, (x, 0, 0), (1, 0, 0), SHAFT * 1.03, 5, 0.0016, ("grip", x))
    lathe(a, [(-0.950, .0060), (-0.947, .0125), (-0.925, SHAFT * 1.10), (-0.872, SHAFT * 1.12), (-0.870, SHAFT * 1.0)], "IronRust", sides=(20, 11, 6), dirt=0.2)
    # Socket and two long straps, nailed through the shaft.
    lathe(a, [(0.905, SHAFT), (0.907, SHAFT * 1.16), (0.93, SHAFT * 1.18), (1.16, SHAFT * 1.02), (1.200, 0.0145), (1.212, 0.0120)], "IronForged", sides=(22, 12, 7), dirt=0.2)
    for x in (0.918, 1.03, 1.165):
        r = SHAFT * (1.19 if x < 1 else 1.12)
        lathe(a, [(x - .007, r * 0.97), (x - .006, r * 1.10), (x + .006, r * 1.10), (x + .007, r * 0.97)], "IronForged", sides=(22, 12, 7), caps=(False, False), dirt=0.28)
    for s in (-1, 1):
        timber(a, (0.70, 0, s * SHAFT * 1.03), (0.912, 0, s * SHAFT * 1.06), 0.0105, 0.0032, "IronForged", ("strap", s), bevel=0.0008, wear=0)
        for x in (0.725, 0.80, 0.875):
            tube(a, [(x, 0, s * SHAFT * 0.9), (x, 0, s * (SHAFT + 0.0046))], [0.0036, 0.0022], "IronForged", ("nail", s, x), a.pick(8, 5, 3), dirt=0.2)
    # Barbs: short thorns that point back to the holder, so that nobody pulls the fork out of his hands.
    for ring, x in enumerate((0.965, 1.000, 1.065, 1.100, 1.135)):
        for j in range(a.pick(6, 6, 3)):
            t = 2 * math.pi * (j + 0.5 * (ring % 2)) / a.pick(6, 6, 3)
            n = np.array([0, math.cos(t), math.sin(t)])
            base = np.array([x, 0, 0]) + n * SHAFT * 1.05
            tube(a, [base, base + n * 0.010 + [-0.004, 0, 0], base + n * 0.0185 + [-0.013, 0, 0]], [0.0042, 0.0030, 0.0005], "IronForged", ("barb", ring, j), a.pick(6, 4, 3), dirt=0.25)
    # The U lies flat when the fork is level: one arm to the left of the man and one to the right.
    half = np.array([(1.450, 0.2020), (1.432, 0.1935), (1.400, 0.1870), (1.350, 0.1868), (1.300, 0.1760), (1.258, 0.1450), (1.230, 0.1000), (1.2145, 0.0500), (1.2085, 0.0)])
    line = np.concatenate([half * [1, 1], (half * [1, -1])[:-1][::-1]])
    line = catmull(np.c_[line, 0 * line[:, 0]], a.pick(5, 2, 1))
    s = np.linspace(-1, 1, len(line))
    thick = 0.0074 * (1 - 0.70 * smoothstep(0.90, 1.0, np.abs(s))) * (1 + 0.45 * np.exp(-(s / 0.10) ** 2))
    bar(a, line, np.stack([thick, thick * 0.92], -1), "IronForged", "fork", tone=0.35, dirt=np.repeat(np.clip(0.30 + 0.30 * noise(line * 20, 1.0, 4), 0, 0.7), 8 if a.detail < 2 else 4))
    for y in (-1, 1):               # a rolled boss at each end: it has to hold him, not to open him
        V, F = cube_sphere(a.pick(5, 3, 2))
        P = np.asarray(V) * [0.0085, 0.0078, 0.0080]
        a.add(P + [1.4415, y * 0.1985, 0], F, box_uv(P, F, "IronForged"), "IronForged", tone=0.6, dirt=0.12)
    a.socket("Tip", (1.45, 0.0, 0.0))
    a.ucx_beam((-0.95, 0, 0), (1.21, 0, 0), 0.020)
    for y in (-1, 1):
        a.ucx_hull([(x, y * w, z) for x, w in ((1.205, 0.0), (1.225, 0.0), (1.27, 0.165), (1.255, 0.180)) for z in (-0.008, 0.008)])
        a.ucx_hull([(x, y * w, z) for x, w in ((1.26, 0.150), (1.26, 0.195), (1.45, 0.185), (1.45, 0.212)) for z in (-0.008, 0.008)])


def nawa(a):
    """Catching rope, coiled for the hip: four fathoms of hemp and a small hook. The coil stands in the plane of X and Z."""
    turns, r, R0 = 9, 0.0044, 0.0940
    n = turns * a.pick(40, 20, 9) + 1
    t = np.linspace(0, 2 * math.pi * turns, n)
    g = rng(a.name, "coil")
    # Every turn takes another place in the bundle, and none is quite round.
    place = np.interp(t / (2 * math.pi), np.arange(turns + 1), np.arange(turns + 1) * 2.4 + 0.3)
    d = np.interp(t / (2 * math.pi), np.arange(turns + 1), np.r_[0.002, 0.0068, 0.0072, 0.0066, 0.0074, 0.0040, 0.0070, 0.0065, 0.0072, 0.0060])
    rad = R0 + d * np.cos(place) + 0.0022 * np.sin(3 * t / turns + 1) + 0.0016 * np.sin(2 * t + 0.6)
    P = np.stack([rad * np.cos(t) * 1.02, d * 1.25 * np.sin(place), rad * np.sin(t) * 0.99], -1)
    tube(a, P, r, "Rope", "coil", a.pick(7, 5, 3), uv_rope=True, tone=0.5, dirt=0.25)
    # The last fathom is wound round the bundle at the top and makes the loop for the belt.
    k = a.pick(14, 8, 5)
    q = np.linspace(0, 2 * math.pi * 6, 6 * k + 1)
    c = np.stack([(q / q[-1] - 0.5) * 0.050, 0 * q, 0 * q + R0 * 1.0], -1)
    tube(a, c + np.stack([0 * q, 0.0162 * np.cos(q), 0.0150 * np.sin(q)], -1), r * 0.9, "Rope", "winding", a.pick(7, 5, 3), uv_rope=True, tone=0.6, dirt=0.3)
    rope(a, [(0.018, 0.012, 0.100), (0.014, 0.006, 0.109), (0.000, 0.000, 0.1095), (-0.014, -0.006, 0.109), (-0.018, -0.012, 0.100)], r * 0.85, "loop", tone=0.6, dirt=0.3)
    # The hook at the running end, hung into the coil.
    rope(a, [(0.060, 0.013, 0.070), (0.050, 0.019, 0.045), (0.043, 0.020, 0.020)], r * 0.85, "lead", tone=0.55, dirt=0.3)
    hook = catmull(np.array([(0.043, 0.020, 0.024), (0.043, 0.020, 0.004), (0.041, 0.020, -0.016), (0.030, 0.020, -0.027), (0.018, 0.020, -0.020), (0.017, 0.020, -0.006)]), a.pick(6, 3, 1))
    tube(a, hook, np.interp(np.linspace(0, 1, len(hook)), [0, 0.6, 1], [0.0030, 0.0027, 0.0006]), "IronForged", "hook", a.pick(8, 5, 4), dirt=0.25)
    ring = np.linspace(0, 2 * math.pi, a.pick(15, 9, 6))
    tube(a, np.stack([0.043 + 0.0055 * np.cos(ring), 0.020 + 0 * ring, 0.027 + 0.0055 * np.sin(ring)], -1), 0.0016, "IronForged", "eye", a.pick(6, 4, 3), caps=(False, False), dirt=0.25)
    a.ucx_hull([(0.108 * math.cos(v), y, 0.108 * math.sin(v)) for v in np.linspace(0, 2 * math.pi, 12, endpoint=False) for y in (-0.016, 0.020)])


def nawa_loop(a):
    """The flying end: a noose, open and level, that runs in a hard knot at the pivot. FX draws the line from the left hand to the knot."""
    n = a.pick(56, 26, 12)
    t = np.linspace(0, 2 * math.pi, n + 1)
    r = 0.150 * (1 + 0.030 * np.sin(2 * t + 0.8) + 0.018 * np.sin(3 * t))
    P = np.stack([0.150 - r * np.cos(t), r * np.sin(t) * 0.97, 0.010 * np.sin(t * 2 + 0.5) - 0.010 * math.sin(0.5)], -1)
    tube(a, P, 0.0080, "Rope", "noose", a.pick(10, 6, 4), caps=(False, False), uv_rope=True, tone=0.5, dirt=0.2)
    q = np.linspace(0, 2 * math.pi * 3, a.pick(46, 22, 10))         # the running knot
    tube(a, np.stack([(q / q[-1] - 0.5) * 0.034, 0.0135 * np.cos(q), 0.0135 * np.sin(q)], -1), 0.0072, "Rope", "knot", a.pick(9, 6, 4), uv_rope=True, tone=0.62, dirt=0.3)
    rope(a, [(0.0, 0, 0), (-0.028, 0.002, 0.001), (-0.056, 0.001, 0.0)], 0.0080, "line", tone=0.5, dirt=0.2)
    rope(a, [(0.014, 0.010, -0.006), (0.032, 0.022, -0.014), (0.044, 0.030, -0.028)], 0.0072, "end", tone=0.55, dirt=0.3)
    a.ucx_hull([(0.150 - 0.16 * math.cos(v), 0.16 * math.sin(v), z) for v in np.linspace(0, 2 * math.pi, 12, endpoint=False) for z in (-0.012, 0.012)])


# Paper -------------------------------------------------------------------------------------------------------------------------
def brush(a):
    """Writing brush: bamboo that thousands of names have made smooth, badger hair, ink up to the ferrule."""
    s = np.array([-0.126, -0.1245, -0.090, -0.020, 0.040, 0.0655, 0.0665, 0.0720])
    r = np.array([0.0034, 0.0044, 0.0047, 0.0050, 0.0050, 0.0051, 0.0056, 0.0055])
    n = a.pick(14, 8, 5)
    tube(a, np.stack([s, 0 * s, 0 * s], -1), r, "BambooPale", "handle", n, tone=0.35, dirt=np.repeat(np.interp(s, [-0.13, 0.0, 0.05, 0.072], [0.05, 0.22, 0.30, 0.75]), n))
    for x in (-0.066, 0.020):
        lathe(a, [(x - .0016, .0049), (x - .0006, .0054), (x + .0006, .0054), (x + .0016, .0049)], "BambooPale", sides=(14, 8, 5), caps=(False, False), tone=0.2, dirt=0.35)
    q = np.linspace(0, 1, a.pick(12, 7, 4))
    k = a.pick(16, 9, 6)
    body = 0.0052 * np.interp(q, [0, 0.12, 0.35, 0.65, 0.88, 1.0], [0.86, 1.06, 1.10, 0.80, 0.32, 0.03])
    P = np.stack([0.0710 + 0.0390 * q, 0 * q, -0.0022 * q ** 2], -1)
    tube(a, P, body, "HairBlack", "tip", k, tone=0.35)
    if a.detail == 0:
        g = rng(a.name, "hair")
        c = 60
        t, u = g.uniform(0, 2 * math.pi, c), g.uniform(0.02, 0.45, c)
        w = np.interp(u, q, body)
        base = np.stack([0.071 + 0.039 * u, w * np.cos(t), w * np.sin(t)], -1)
        blades(a, base, np.stack([0 * t + 1, 0.02 * np.cos(t), 0.02 * np.sin(t)], -1), 0.039 * (0.75 - u * 0.7), 0.0005, "HairBlack", "hairs", 0.0, 1, tone=0.4)
    loop = catmull(np.array([(-0.1255, 0, 0.0), (-0.1285, 0.003, 0.001), (-0.1300, 0.0, 0.0015), (-0.1285, -0.003, 0.001), (-0.1255, 0, 0)]), a.pick(5, 2, 1))
    tube(a, loop, 0.0007, "CordIndigo", "hang", a.pick(5, 4, 3), caps=(False, False))
    a.ucx_beam((-0.130, 0, 0), (0.110, 0, 0), 0.007)


def banner_rolled(a):
    """A new white flag without a mark, rolled round its own pole and tied twice. Nobody has written on it yet."""
    bamboo(a, (-0.45, 0, 0), (0.85, 0, 0), 0.0160, 0.0140, "pole", node=0.26, bow=0.0015, mat="BambooPale", sides=(16, 9, 6), dirt=0.10)
    lathe(a, [(-0.450, .0100), (-0.448, .0165), (-0.405, .0172), (-0.404, .0160)], "IronForged", sides=(18, 10, 6), dirt=0.2)
    lathe(a, [(0.832, .0145), (0.833, .0162), (0.846, .0155), (0.850, .0090)], "LacquerBlack", sides=(18, 10, 6), dirt=0.1)
    x0, x1 = 0.115, 0.800
    nx, nt = a.pick((60, 30), (26, 16), (8, 9))
    x = np.linspace(0, 1, nx)
    t = np.linspace(0, 2 * math.pi, nt, endpoint=False)
    X, T = np.meshgrid(x, t, indexing="ij")
    tied = np.exp(-((X - 0.16) / 0.030) ** 2) + np.exp(-((X - 0.83) / 0.030) ** 2)
    # The roll is not a pipe: it is drawn in at the cords, swells between them and shows the layers as slanting ridges.
    ring = np.stack([np.cos(T), np.sin(T), 3.0 * X], -1)
    r = 0.0315 + 0.0050 * np.sin(math.pi * X) - 0.0070 * tied + 0.0022 * noise(ring * 1.3, 1.0, 7) + 0.0016 * np.maximum(0, np.sin(3 * T + 13 * X)) + 0.0018 * noise(np.stack([4 * np.cos(T), 4 * np.sin(T), 1.2 * X], -1), 1.0, 8) * (1 + tied)
    r = np.maximum(r, 0.0200)
    R = np.stack([x0 + (x1 - x0) * X + 0.006 * np.sin(T + 1) * (np.abs(X - 0.5) > 0.49), r * np.cos(T), r * np.sin(T) * 0.95], -1)
    a.loft(R, plain_uv(R, "ClothPale"), "ClothPale", tone=np.clip(0.55 + 0.35 * noise(ring * 2.0, 1.0, 9), 0, 1).reshape(-1), dirt=np.clip(0.04 + 0.12 * fbm(R, 9.0, 3, 4), 0, 0.2).reshape(-1))
    for end, sign in ((0, -1), (-1, 1)):                   # the layers, seen from the end
        k = a.pick(70, 34, 0)
        if k:
            v = np.linspace(0, 1, k)
            q = v * 2 * math.pi * 3.2
            w = 0.0170 + 0.0130 * v
            c = np.stack([np.full(k, R[end, :, 0].mean() + sign * 0.0015), w * np.cos(q), w * np.sin(q) * 0.95], -1)
            slab(a, np.stack([c - [0.010, 0, 0], c + [0.0045, 0, 0]], 1), 0.0011, np.stack(np.broadcast_arrays(np.array([[0, 0.04]]), (q * 0.004)[:, None]), -1), "ClothPale", tone=0.4)
    # The free edge of the cloth lies along the roll.
    m = a.pick(40, 18, 7)
    e = np.linspace(0.015, 0.985, m)
    way = -0.9 + 0.35 * e + 0.05 * np.sin(e * 9)
    G = []
    for u in np.linspace(0, 1, a.pick(4, 3, 2)):
        ang = way + 0.34 * u
        rr = np.array([np.interp(v, x, r[:, int(round((q % (2 * math.pi)) / (2 * math.pi) * nt)) % nt]) for v, q in zip(e, ang)])
        rr = rr + 0.0012 + 0.0040 * (1 - u) * (1 + 0.6 * np.sin(e * 31))
        G.append(np.stack([x0 + (x1 - x0) * e, rr * np.cos(ang), rr * np.sin(ang) * 0.95], -1))
    G = np.array(G)
    slab(a, G if np.cross(G[1, 1] - G[0, 1], G[0, 2] - G[0, 1]) @ [0, math.cos(-0.7), math.sin(-0.7)] > 0 else G[::-1], 0.0014, np.stack(np.broadcast_arrays(np.linspace(0, .04, len(G))[:, None], e[None] * 0.7), -1) / 0.35, "ClothPale", tone=0.65, dirt=0.05)
    for f, key in ((0.16, "tie a"), (0.83, "tie b")):
        c = x0 + (x1 - x0) * f
        ri = float(np.interp(f, x, r.mean(1))) + 0.0022
        q = np.linspace(0, 2 * math.pi * 3, a.pick(60, 28, 12))
        tube(a, np.stack([c + (q / q[-1] - 0.5) * 0.013, ri * np.cos(q), ri * np.sin(q) * 0.95], -1), 0.0026, "Linen", key, a.pick(7, 5, 3), tone=0.4, dirt=0.15)
        for s, l in ((-1, 0.075), (1, 0.055)):
            rope(a, [(c, 0.0, -ri), (c + s * 0.012, 0.010, -ri - 0.010), (c + s * 0.020, 0.012, -ri - l * 0.6), (c + s * 0.018, 0.010, -ri - l)], 0.0024, (key, s), "Linen", tone=0.45, dirt=0.15)
    a.ucx_beam((-0.45, 0, 0), (0.85, 0, 0), 0.018)
    a.ucx_beam((x0, 0, 0), (x1, 0, 0), 0.036)


# The mound ---------------------------------------------------------------------------------------------------------------------
def cord(a, down, key="cord", r=0.0024, spread=0.010):
    """A loop at the pivot and two strands down to `down`, where the thing is tied."""
    down = np.asarray(down, float)
    t = np.linspace(0.15, 2 * math.pi - 0.15, a.pick(13, 8, 5)) + math.pi * 1.5
    loop = np.stack([0.0085 * np.cos(t), 0.0014 * np.sin(t * 2), 0.0085 * np.sin(t) - 0.0030], -1)
    for s, end in ((-1, loop[0]), (1, loop[-1])):
        rope(a, [end, end + [0, 0, -0.006], (end + down) / 2 + [s * spread * 0.5, 0.002 * s, 0], down + [s * spread * 0.3, 0, 0]], r, (key, s), tone=0.35, dirt=0.55)
    tube(a, loop, r, "Rope", key, a.pick(6, 4, 3), uv_rope=True, tone=0.35, dirt=0.55)
    q = np.linspace(0, 4 * math.pi, a.pick(26, 13, 7))
    tube(a, np.stack([0.0040 * np.cos(q), 0.0040 * np.sin(q), -0.0130 - 0.0032 * q / q[-1]], -1), r * 0.9, "Rope", (key, "knot"), a.pick(6, 4, 3), uv_rope=True, tone=0.4, dirt=0.55)


def mound_bowl(a):
    """0: a rice bowl with a third of its rim gone, hung by a cord through the crack."""
    n, m = a.pick((66, 15), (32, 8), (14, 5))
    t = np.linspace(0, 2 * math.pi, n + 1)
    miss = 0.62 * np.exp(-((t - 1.35) / 0.62) ** 4) + 0.10 * np.exp(-((t - 2.45) / 0.16) ** 2)
    jag = noise(np.stack([np.cos(t) * 9, np.sin(t) * 9, 0 * t], -1), 1.0, 6)
    top = np.clip(1 - miss - 0.09 * np.abs(jag) * (miss > 0.04) - 0.012 * np.abs(jag), 0.2, 1.0)
    top[-1] = top[0]
    v = np.r_[0.0, np.linspace(0.0, 1, m - 1)]
    F = v[None] * top[:, None]
    rad = 0.0215 + 0.0435 * np.sin(np.clip(F, 0, 1) * math.pi / 2) ** 0.82
    H = 0.060 * F ** 1.35
    G = np.stack([rad * np.cos(t)[:, None], rad * np.sin(t)[:, None], H], -1)
    G[:, 0] = [0, 0, 0.0012]                # the bottom is closed
    # It hangs askew: the opening looks forward and down.
    turn = turned(("x", 74), ("y", 14))
    at = np.array([0.004, 0.020, -0.128])
    fired = np.clip(0.45 + 0.5 * fbm(G, 26.0, 4, 3), 0, 1)
    soil = np.clip(0.30 + 0.55 * fbm(G, 17.0, 4, 9) + 0.25 * (F > top[:, None] - 0.04), 0, 0.85)
    mask = dict(tone=np.concatenate([fired.reshape(-1)] * 2), dirt=np.concatenate([soil.reshape(-1)] * 2))
    slab(a, (G @ turn.T + at)[::-1], 0.0042, np.where((np.arange(m) < 2)[None, :, None], G[..., :2] * 1.3, np.stack([t[:, None] * 0.055 + 0 * F, F * 0.09], -1))[::-1] / 0.6, "ClayPot", **{k: np.concatenate([x.reshape(2, n + 1, m)[0][::-1].reshape(-1)] * 2) for k, x in mask.items()})
    foot = np.array([(0.0235, 0.0045), (0.0242, -0.0085), (0.0205, -0.0085), (0.0195, -0.0052), (0.0010, -0.0050)])
    k = a.pick(32, 16, 8)
    q = np.linspace(0, 2 * math.pi, k, endpoint=False)
    R = np.stack([np.stack([r * np.cos(q), r * np.sin(q), 0 * q + z], -1) for r, z in foot])
    R = (R @ turn.T + at)[:, ::-1]
    a.loft(R, plain_uv(R, "ClayPot"), "ClayPot", caps=(False, False), tone=0.35, dirt=0.45)
    # Net of cord: three strands from the pivot round the belly.
    P = lambda ang, f: (np.array([(0.0215 + 0.0435 * math.sin(f * math.pi / 2) ** 0.82 + 0.0042) * math.cos(ang), (0.0215 + 0.0435 * math.sin(f * math.pi / 2) ** 0.82 + 0.0042) * math.sin(ang), 0.060 * f ** 1.35]) @ turn.T + at)
    waist = [P(ang, 0.42) for ang in np.linspace(0, 2 * math.pi, a.pick(37, 19, 9))]
    tube(a, waist, 0.0022, "Rope", "waist", a.pick(6, 4, 3), uv_rope=True, caps=(False, False), tone=0.35, dirt=0.55)
    tops = sorted((P(ang, 0.42) for ang in np.linspace(0, 2 * math.pi, 24, endpoint=False)), key=lambda p: -p[2])[:1][0]
    cord(a, tops)
    a.ucx_hull([P(ang, f) for ang in np.linspace(0, 2 * math.pi, 10, endpoint=False) for f in (0.0, 1.0)])


def aged(a, function, move, turn, scale, swap, extra=0.35):
    """A piece of the kit after ten years in the rain: `swap` exchanges its materials."""
    part = Asset(a.name + "_part", a.detail)
    function(part)
    part.mats = [swap.get(m, m) for m in part.mats]
    for mask in part.mask:
        mask[:, 0] = np.clip(mask[:, 0] + extra, 0, 0.9)
    borrow(a, lambda b: vars(b).update({k: v for k, v in vars(part).items() if k != "name"}), move, turn, scale, a.detail)


def mound_sickle(a):
    """1: a child-sized sickle, eaten thin; the edge is gone, the handle silver-grey."""
    turn = turned(("y", 90), ("z", 90))                     # it hangs by the butt of the handle, blade down
    aged(a, assets_props.sickle, np.array([0.0, 0.0, -0.098]), turn, 0.485, {"WoodHandle": "WoodGrey", "IronForged": "IronRust", "SteelBlade": "IronRust"})
    cord(a, (0, 0, -0.040), spread=0.012)
    q = np.linspace(0, 6 * math.pi, a.pick(37, 19, 9))
    tube(a, np.stack([0.0086 * np.cos(q), 0.0102 * np.sin(q), -0.040 - 0.008 * q / q[-1]], -1), 0.0021, "Rope", "bind", a.pick(6, 4, 3), uv_rope=True, tone=0.35, dirt=0.5)
    a.ucx_hull([(x, y, z) for z, w in ((-0.03, 0.010), (-0.18, 0.012), (-0.238, 0.06)) for x in (-0.010, 0.010) for y in (-w, w)])


def mound_sandal(a):
    """2: one straw sandal, worn through under the ball of the foot, hung by its own straps."""
    n, m = a.pick((54, 17), (26, 9), (13, 4))
    v, u = np.linspace(0, 1, n)[:, None], np.linspace(-1, 1, m)[None]
    half = 0.0375 * np.clip(1 - np.abs(2 * v - 1) ** 3.6, 0.10, 1) ** 0.42 * (1 + 0.14 * np.sin(math.pi * (1 - v) ** 1.2) - 0.10 * np.exp(-((v - 0.55) / 0.2) ** 2))
    z = -0.028 - 0.200 * v
    weave = 0.0026 * np.sin(np.arange(n) * math.pi)[:, None] * (1 if a.detail == 0 else 0)
    x = half * u + 0.0035 * np.sin(5 * v)
    y = 0.012 * np.sin(3.0 * v - 0.4) - 0.006 * u ** 2 + weave
    G = np.stack(np.broadcast_arrays(x, y, z + 0.004 * u ** 2 * np.sign(v - 0.5)), -1)
    worn = np.exp(-((v - 0.27) / 0.10) ** 2 - (u / 0.55) ** 2)
    hole = np.array([0.003, -0.084]), np.array([0.0125, 0.0185])
    if a.detail < 2:                    # points around the hole move to its edge, so that it is round and not a missing square
        q = (G[..., [0, 2]] - hole[0]) / hole[1]
        rho = np.linalg.norm(q, axis=-1)
        edge = 1 + 0.10 * np.sin(5 * np.arctan2(q[..., 1], q[..., 0]) + 0.5)
        near = (rho > 0.62) & (rho < 1.45)
        aim = np.where(rho < 1.0, 1.0, 1.0 + (rho - 1.0) * 0.55) * edge
        G[..., [0, 2]] = np.where(near[..., None], hole[0] + q / np.maximum(rho, 1e-6)[..., None] * aim[..., None] * hole[1], G[..., [0, 2]])
    first = len(a.faces)
    slab(a, G, 0.0105, np.stack(np.broadcast_arrays(v * 0.22, u * 0.04), -1) / 0.45, "StrawWet", tone=np.concatenate([np.clip(0.75 + 0.3 * np.broadcast_to(np.sin(np.arange(n) * 1.9)[:, None], (n, m)), 0, 1).reshape(-1)] * 2), dirt=np.concatenate([np.clip(0.25 + 0.5 * fbm(G, 24.0, 3, 5) + 0.3 * worn, 0, 0.85).reshape(-1)] * 2))
    if a.detail < 2:                    # the hole: the straw is gone there and its ends stand up round it
        gone = {i for i, f in enumerate(a.faces[first:]) if (np.abs(a.V[-1][[k - (a.count - len(a.V[-1])) for k in f]].mean(0) * [1, 0, 1] - [0.003, 0, -0.084]) < [0.0125, 1, 0.0185]).all() and np.linalg.norm((a.V[-1][[k - (a.count - len(a.V[-1])) for k in f]].mean(0)[[0, 2]] - hole[0]) / hole[1]) < 0.94}
        loops = np.cumsum([0] + [len(f) for f in a.faces[first:]])
        keep = np.concatenate([np.arange(loops[i], loops[i + 1]) for i in range(len(loops) - 1) if i not in gone])
        a.faces[first:] = [f for i, f in enumerate(a.faces[first:]) if i not in gone]
        a.mat[first:] = [k for i, k in enumerate(a.mat[first:]) if i not in gone]
        a.uv[-1] = a.uv[-1][keep]
        q = np.linspace(0, 2 * math.pi, a.pick(29, 15, 8))        # the broken ends of the straw, trodden to a rim
        rim = np.stack([hole[0][0] + hole[1][0] * 1.02 * np.cos(q), np.interp(hole[0][1] + hole[1][1] * np.sin(q), G[::-1, m // 2, 2], G[::-1, m // 2, 1]), hole[0][1] + hole[1][1] * 1.02 * np.sin(q)], -1)
        for lift in (-0.0036, 0.0000, 0.0036):
            tube(a, rim + [0, lift, 0], 0.0026, "StrawWet", ("rim", lift), a.pick(6, 4, 3), caps=(False, False), tone=0.4, dirt=0.7)
    g = rng(a.name, "straw")
    c = a.pick(190, 60, 40)
    i, j = g.integers(n, size=c), g.choice([0, m - 1], c)
    blades(a, G[i, j], np.stack([np.sign(j - 1) * g.uniform(0.2, 1.0, c), g.normal(0, 0.5, c), g.uniform(-1.4, 0.1, c)], -1), g.uniform(0.006, 0.026, c), 0.0014, "StrawWet", "loose", 0.1, 1, dirt=0.35)
    c = a.pick(46, 16, 0)
    if c:
        q = g.uniform(0, 2 * math.pi, c)
        root = np.stack([0.003 + 0.0135 * np.cos(q), 0.004 + 0 * q, -0.084 + 0.0195 * np.sin(q)], -1)
        blades(a, root, np.stack([-np.cos(q), g.normal(0, 0.6, c), -np.sin(q)], -1), g.uniform(0.005, 0.014, c), 0.0014, "StrawWet", "torn", 0.0, 1, dirt=0.4)
    for s in (-1, 1):                   # the straps run up from the loops at the sides to the pivot
        rope(a, [(s * 0.036, 0.006, -0.150), (s * 0.044, -0.014, -0.120), (s * 0.026, -0.018, -0.070), (s * 0.010, -0.006, -0.026), (s * 0.003, 0, -0.012)], 0.0034, ("strap", s), "Rope", tone=0.35, dirt=0.55)
        rope(a, [(s * 0.036, 0.006, -0.196), (s * 0.044, -0.010, -0.175), (s * 0.038, -0.012, -0.152)], 0.0032, ("side", s), "Rope", tone=0.35, dirt=0.55)
    cord(a, (0, 0, -0.026), r=0.0028)
    a.ucx_box((0, 0, -0.130), (0.085, 0.030, 0.206))


def mound_comb(a):
    """3: a half-moon comb of boxwood with teeth missing, tied by the hole in its back."""
    n = a.pick(40, 20, 10)
    t = np.linspace(0, math.pi, n)
    outer = np.stack([0.0500 * np.cos(t), 0.0400 * np.sin(t)], -1)
    inner = np.stack([0.0465 * np.cos(t), np.full(n, 0.0) + 0.0145 * np.sin(t) ** 0.7], -1)
    z0 = -0.078
    k = a.pick(5, 3, 2)
    f = np.linspace(0, 1, k)[None, :, None]
    flat = outer[:, None] * (1 - f) + inner[:, None] * f
    swell = 0.0052 - 0.0022 * np.broadcast_to(np.linspace(1, 0, k)[None], (n, k))
    for s in (-1, 1):
        G = np.stack([flat[..., 0], s * swell / 1.0, flat[..., 1] + z0], -1)
        uv = np.stack([flat[..., 0], flat[..., 1]], -1) / 0.5
        out = np.cross(G[1, 0] - G[0, 0], G[0, 1] - G[0, 0])[1] * s           # each side looks away from the other
        G, uv = (G, uv) if out < 0 else (G[::-1], uv[::-1])
        i, j = np.meshgrid(np.arange(n - 1), np.arange(k - 1), indexing="ij")
        F = np.stack([i * k + j, i * k + j + 1, (i + 1) * k + j + 1, (i + 1) * k + j], -1).reshape(-1, 4)
        V = G.reshape(-1, 3)
        a.add(V, F, uv.reshape(-1, 2)[F.reshape(-1)], "WoodHandle", tone=0.55, dirt=np.clip(0.25 + 0.6 * fbm(V, 40.0, 4, 2), 0, 0.8))
    for ring, col in {"back": 0, "root": -1}.items():
        P = np.stack([flat[:, col, 0], swell[:, col], flat[:, col, 1] + z0], -1)
        R = np.stack([P * [1, -1, 1], P], 1)
        i = np.arange(n - 1)
        F = np.stack([i * 2, i * 2 + 1, i * 2 + 3, i * 2 + 2], -1)
        V = R.reshape(-1, 3)
        up = np.cross(V[F[:, 1]] - V[F[:, 0]], V[F[:, 2]] - V[F[:, 0]])[:, 2].sum()
        F = F if (up > 0) == (ring == "back") else F[:, ::-1]
        a.add(R, F, box_uv(R.reshape(-1, 3), F, "WoodHandle"), "WoodHandle", tone=0.6, dirt=0.35)
    g = rng(a.name, "teeth")
    teeth = a.pick(27, 14, 7)
    for i, x in enumerate(np.linspace(-0.0445, 0.0445, teeth)):
        if a.detail < 2 and i in (4, 5, 12, 19, 20, 21):
            length = g.uniform(0.002, 0.008)
        else:
            length = 0.0270 * (0.80 + 0.20 * math.cos(x / 0.05 * 1.2)) * g.uniform(0.96, 1.0)
        root = 0.0145 * math.sin(math.acos(np.clip(x / 0.0465, -1, 1))) ** 0.7 + z0 + 0.002
        w = 0.00115 if a.detail == 0 else 0.0020 if a.detail == 1 else 0.0044
        tube(a, [(x, 0, root), (x, 0, root - length * 0.8), (x, 0, root - length)], np.array([1.0, 0.85, 0.35]) * w, "WoodHandle", ("tooth", i), a.pick(5, 4, 3), squash=2.0, tone=0.5, dirt=0.35)
    cord(a, (0, 0, z0 + 0.034), spread=0.013)
    a.ucx_hull([(x, y, z) for x, z in ((-0.05, z0), (0.05, z0), (-0.035, z0 + 0.03), (0.035, z0 + 0.03), (0, z0 + 0.04), (-0.045, z0 - 0.022), (0.045, z0 - 0.022)) for y in (-0.006, 0.006)])


def mound_coin(a):
    """4: six coins with square holes on a string: what is put into a grave to pay the ferry. Nobody has asked for them."""
    g = rng(a.name, "coins")
    z = -0.034
    for k in range(6):
        c = np.array([g.uniform(-0.0025, 0.0025), 0.0046 * (k - 2.5) * 0.9, z - 0.0085 * k])
        tilt = turned(("x", g.uniform(-16, 16) + 14), ("z", g.uniform(-22, 22)))
        n = a.pick(32, 16, 10)
        t = np.linspace(0, 2 * math.pi, n, endpoint=False)
        r = 0.0122 * g.uniform(0.97, 1.02)
        sq = 0.0032 / np.maximum(np.abs(np.cos(t)), np.abs(np.sin(t)))
        rows = [(1, r, 0.0), (1, r, 0.0008), (0, 0.86 * r, 0.0008), (0, 0.84 * r, 0.00045), (2, 1.40, 0.00045), (2, 1.38, 0.0008), (2, 1.0, 0.0008), (2, 1.0, 0.0)]
        if a.detail:
            rows = [(1, r, 0.0), (1, r, 0.0008), (2, 1.0, 0.0008), (2, 1.0, 0.0)]
        half = []
        for kind, w, y in rows:
            q = w * sq if kind == 2 else np.full(n, w)
            half.append(np.stack([q * np.cos(t), np.full(n, y), q * np.sin(t)], -1))
        R = np.array(half + [h * [1, -1, 1] for h in half[-2:0:-1]] + [half[0]])[:, ::-1] @ tilt.T + c
        a.loft(R, plain_uv(R, "Copper"), "Copper", caps=(False, False), tone=g.uniform(0.0, 0.3), dirt=np.clip(0.72 + 0.6 * fbm(R, 90.0, 3, k), 0.35, 1.0).reshape(-1))
    rope(a, [(0, -0.002, -0.014), (0.001, -0.008, z + 0.002), (0.0, 0.0, z - 0.021), (0.0, 0.012, z - 0.044), (0.001, 0.010, z - 0.060)], 0.0021, "string", tone=0.35, dirt=0.55)
    for s in (-1, 1):
        rope(a, [(0.001, 0.010, z - 0.058), (0.004 * s, 0.011, z - 0.070), (0.009 * s, 0.009, z - 0.088)], 0.0018, ("tail", s), tone=0.35, dirt=0.55)
    V, F = cube_sphere(a.pick(4, 3, 2))
    a.add(np.asarray(V) * 0.0052 + [0.001, 0.010, z - 0.059], F, box_uv(np.asarray(V) * 0.0052, F, "Rope"), "Rope", tone=0.4, dirt=0.5)
    cord(a, (0, -0.002, -0.020), spread=0.004)
    a.ucx_box((0, 0, -0.058), (0.028, 0.034, 0.064))


def mound_flute(a):
    """5: a bamboo flute, split along one side and bound twice, hung by the end."""
    x0, x1 = -0.026, -0.232
    n = a.pick(22, 11, 5)
    s = np.linspace(0, 1, n)
    P = np.stack([0.0016 * np.sin(s * 3), 0 * s, x0 + (x1 - x0) * s], -1)
    m = a.pick(18, 10, 6)
    r = 0.0108 * np.interp(s, [0, 0.02, 0.5, 0.98, 1], [0.95, 1.0, 0.97, 0.93, 0.90]) * (1 + 0.06 * np.exp(-((s - 0.47) / 0.012) ** 2))
    tube(a, P, r, "BambooPale", "pipe", m, caps=(True, False), tone=0.1, dirt=np.clip(0.55 + 0.35 * np.repeat(noise(P * 55, 1.0, 3), m), 0, 0.8))
    t = np.linspace(0, 2 * math.pi, m, endpoint=False)             # one looks into the lower end
    inner = np.stack([np.stack([w * np.cos(t), w * np.sin(t), 0 * t + z], -1) for w, z in ((0.0097, x1), (0.0070, x1 + 0.0005), (0.0066, x1 + 0.024))]) + [P[-1, 0], 0, 0]
    a.loft(inner, plain_uv(inner, "Powder"), "Powder", caps=(False, True), tone=0.3)
    for k, z in enumerate((-0.056, -0.106, -0.130, -0.154, -0.178, -0.201)):            # mouth hole and five for the fingers
        w = 0.0050 if k == 0 else 0.0037
        q = np.linspace(0, 2 * math.pi, a.pick(12, 8, 5), endpoint=False)
        hole = np.stack([w * np.cos(q), 0 * q, w * 1.15 * np.sin(q) + z], -1)
        hole[:, 1] = -np.sqrt(np.maximum(0.0110 ** 2 - hole[:, 0] ** 2, 0)) - 0.0002
        hole[:, 0] += 0.0008
        a.add(hole, [tuple(range(len(q)))], hole[:, [0, 2]] / 0.05, "Powder", tone=0.1)
    for z in (-0.040, -0.088, -0.216):                             # bindings of birch bark, one of them loose
        q = np.linspace(0, 2 * math.pi * 6, a.pick(80, 38, 16))
        tube(a, np.stack([0.0114 * np.cos(q), 0.0114 * np.sin(q), z - 0.010 * (q / q[-1] - 0.5)], -1), 0.0011, "CordIndigo", ("bind", z), a.pick(5, 4, 3), tone=0.5, dirt=0.4)
    rope(a, [(0.011, 0.002, -0.220), (0.020, 0.004, -0.224), (0.024, 0.003, -0.234)], 0.0010, "loose", "CordIndigo", dirt=0.4)
    cord(a, (0, 0, -0.038), spread=0.018)
    a.ucx_beam((0, 0, x0), (0, 0, x1), 0.012)


HANGS = "where the cord hangs from a belt or a stake; the thing itself along -Z"
KIT = {
    "SM_Sasumata_A": (sasumata, 16000, "main hand grip, fork to +X, its arms to both sides (Y); the left hand holds 0.72 m behind the pivot"),
    "SM_Nawa_A": (nawa, 16000, "middle of the coil, which stands in the plane of X and Z, the loop for the belt to +Z"),
    "SM_NawaLoop_A": (nawa_loop, 5000, "the knot; the noose lies level and opens to +X"),
    "SM_Brush_A": (brush, 3000, "between the fingers, the tip to +X"),
    "SM_BannerRolled_A": (banner_rolled, 14000, "hand below the cloth, the top to +X"),
    "SM_Mound_Bowl_A": (mound_bowl, 8000, HANGS),
    "SM_Mound_Sickle_A": (mound_sickle, 8000, HANGS),
    "SM_Mound_Sandal_A": (mound_sandal, 8000, HANGS),
    "SM_Mound_Comb_A": (mound_comb, 6000, HANGS),
    "SM_Mound_Coin_A": (mound_coin, 8000, HANGS),
    "SM_Mound_Flute_A": (mound_flute, 6000, HANGS),
}
