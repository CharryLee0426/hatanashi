"""Weapons and things of chapter 4: what the monk, the drummer and Higaki carry, and the flag of the player.

Weapons lie along X with the grip of the main hand at the origin, the tip to +X and the back of a blade to +Z; flags stand on the origin.
Lengths and grips are those of ARCHITECTURE.md 13.1. Nothing here carries a crest.
"""
import functools
import math
import sys
from pathlib import Path

import numpy as np

from assets_props import lathe, plain_uv
from hata_mesh import TILES, bamboo, blades, catmull, cube_sphere, fbm, lashing, layout, log, noise, rng, rope, slab, smoothstep, timber, tube, unit


# Weapons ---------------------------------------------------------------------------------------------------------------------------------
def naginata(a):
    """A glaive of 2.35 m from the store of the temple: black lacquer, rubbed grey where the hands go, and a blade that has been ground often."""
    r = 0.0165
    oval = lambda t: np.stack([0.88 + 0 * t, 1 + 0 * t])
    x = np.linspace(-0.885, 0.845, a.pick(60, 24, 10))
    hands = np.exp(-((x - 0.0) / 0.13) ** 2) + np.exp(-((x + 0.65) / 0.15) ** 2)
    n = a.pick(18, 10, 6)
    lathe(a, np.stack([x, r * (1 + 0.02 * np.sin(x * 9))], -1), "LacquerBlack", sides=(18, 10, 6), shape=oval, tone=0.45, dirt=np.repeat(np.clip(0.30 + 0.45 * hands + 0.35 * noise(np.stack([x * 6, 0 * x, 0 * x], -1), 1.0, 3), 0, 0.95), n))
    # Rattan laid round the shaft where it would split, and iron at both ends.
    for k, (c, w) in enumerate(((0.80, 26), (0.56, 9), (0.36, 9), (-0.30, 9), (-0.86, 12))):
        lashing(a, (c, 0, 0), (1, 0, 0), r * 1.02, a.pick(w, w // 2, 3), 0.0021 * a.pick(1, 2, 3), ("rattan", k))
    lathe(a, [(0.838, r * .98), (0.840, r * 1.14), (0.862, r * 1.12), (0.868, r * 0.80)], "IronForged", sides=(20, 10, 6), shape=oval, dirt=0.25)
    lathe(a, [(0.8560, .0150), (0.8565, .0262), (0.8600, .0275), (0.8635, .0262), (0.8640, .0150)], "IronForged", sides=(26, 12, 7), shape=lambda t: np.stack([0.74 + 0 * t, 1 + 0 * t]), dirt=0.3)
    lathe(a, [(-1.000, .0035), (-0.990, .0090), (-0.940, r * 1.10), (-0.875, r * 1.12), (-0.873, r)], "IronRust", sides=(18, 10, 6))
    s = np.concatenate([np.linspace(0, 0.93, a.pick(30, 13, 6)), np.linspace(0.945, 1.0, a.pick(9, 4, 2))])
    X = 0.870 + 0.480 * s
    middle = 0.052 * s ** 2.4                                  # hardly bent at the root, much at the tip
    h = 0.0290 + 0.0085 * smoothstep(0.35, 0.86, s) - 0.0030 * np.exp(-((s - 0.22) / 0.16) ** 2)       # it narrows and swells again
    point = np.clip((s - 0.90) / 0.10, 0, 1)
    top = middle + h / 2
    low = middle - h / 2 + h * (1 - np.sqrt(np.clip(1 - point ** 1.6, 0, 1))) * 0.985
    nick = 0.0011 * np.maximum(0, noise(np.stack([s * 24, 0 * s, 0 * s], -1), 1.0, 5)) * (a.detail == 0)
    size, th = top - low, 0.0078 - 0.0024 * s
    row = lambda y, f: np.stack([X, y * th / 2 * np.minimum(1, size / h * 1.4 + 0.02), low + size * f + nick * (f == 0)], -1)
    R = np.stack([row(0, 0), row(0.40, 0.16), row(0.72, 0.36), row(1.0, 0.66), row(0.55, 0.94), row(0, 1.0), row(-0.55, 0.94), row(-1.0, 0.66), row(-0.72, 0.36), row(-0.40, 0.16)], 1)
    wave = 0.5 + 0.35 * np.sin(X * 90) * np.sin(X * 37 + 1)
    tone = np.stack([0.95 + 0 * s, 0.7 + 0.2 * wave, 0.25 + 0.2 * wave, 0.35 + 0 * s, 0.1 + 0 * s, 0.1 + 0 * s, 0.1 + 0 * s, 0.35 + 0 * s, 0.25 + 0.2 * wave, 0.7 + 0.2 * wave], 1).reshape(-1)
    a.loft(R, plain_uv(R, "SteelBlade"), "SteelBlade", tone=tone, dirt=0.22)
    a.socket("Tip", (1.350, 0, 0.052))
    a.socket("Butt", (-1.000, 0, 0), (-1, 0, 0))
    a.ucx_beam((-1.0, 0, 0), (0.87, 0, 0), 0.020)
    a.ucx_hull([(x_, y_, z_ + dz) for x_, dz, w_ in ((0.86, 0, .017), (1.20, .017, .020), (1.35, .052, .002)) for y_ in (-.005, .005) for z_ in (-w_, w_)])


def drum_stick(a):
    """Straight, of plain wood, thicker at the end that strikes; black from the hand."""
    r = 0.012
    p = [(-0.100, .0045), (-0.098, .0085), (-0.092, .0108), (0.02, r), (0.14, r * 0.98), (0.235, r * 1.12), (0.250, r * 1.05), (0.258, r * 0.72), (0.260, r * 0.30)]
    n = a.pick(16, 9, 6)
    dirt = np.repeat([0.8, 0.8, 0.75, 0.6, 0.25, 0.30, 0.45, 0.5, 0.5], n)
    lathe(a, p, "WoodPale", sides=(16, 9, 6), tone=0.45, dirt=dirt)
    a.socket("Tip", (0.255, 0, 0))
    a.ucx_beam((-0.10, 0, 0), (0.26, 0, 0), 0.013)


def higaki_spear(a):
    """Gonzo's great spear in the hands of another: 3.40 m, no tassel. It was red once; what is left of the lacquer has gone brown."""
    r = 0.0185
    log(a, (-1.40, 0, 0), (1.02, 0, 0), r, r, "LacquerBare", "shaft", bow=0.0008, rough=0.0005, seg=0.10, sides=(16, 9, 6), dirt=0.40, tone=0.40)
    x = np.linspace(1.00, 1.30, a.pick(9, 5, 3))
    lathe(a, np.stack([x, 0 * x + r * 1.05], -1), "LacquerRedOld", sides=(18, 9, 6), dirt=0.66, tone=0.25)
    for k, (c, turns) in enumerate(((0.0, 34), (-0.75, 34), (0.62, 14))):                # his own cord where the hands lie, the red of the lacing
        lashing(a, (c, 0, 0), (1, 0, 0), r * 1.02, a.pick(turns, turns // 2, 5), 0.0026 * a.pick(1, 1.9, 4), ("wrap", k))
    for k, x0 in enumerate((0.99, 1.08, 1.17, 1.255)):
        lathe(a, [(x0, r * 1.02), (x0 + .001, r * 1.20), (x0 + .018, r * 1.20), (x0 + .019, r * 1.02)], "IronForged", sides=(18, 10, 6), caps=(False, False), dirt=0.3)
    for side in (-1, 1):
        timber(a, (1.03, side * r * 1.04, 0), (1.27, side * r * 1.04, 0), 0.0035, 0.015, "IronForged", ("strap", side), bevel=0.001, wear=0.0004, bow=0)
    lathe(a, [(1.272, r * 1.05), (1.274, r * 1.35), (1.300, r * 1.28), (1.312, r * 0.95), (1.322, 0.0125)], "IronForged", sides=(20, 10, 6), dirt=0.3)
    lathe(a, [(-1.500, .005), (-1.490, .011), (-1.440, r * 1.18), (-1.350, r * 1.16), (-1.348, r)], "IronRust", sides=(18, 10, 6))
    if a.detail < 2:                                    # red thread, twice round below the blade and tied: the first name was his standard bearer's
        q = np.linspace(0, 2 * math.pi * 5, a.pick(80, 34))
        tube(a, np.stack([1.232 + 0.0021 * q / 6.28, r * 1.13 * np.cos(q), r * 1.13 * np.sin(q)], -1), 0.0016, "ThreadRed", "thread", 5, caps=(True, True), tone=0.4)
        for s in (-1, 1):
            tube(a, [(1.236, 0.004 * s, -r * 1.16), (1.230, 0.010 * s, -0.036), (1.226, 0.013 * s, -0.060 - 0.008 * s)], [0.0017, 0.0015, 0.0009], "ThreadRed", ("end", s), 4, tone=0.5)
    s = np.linspace(0, 1, a.pick(34, 14, 6))
    X = 1.320 + 0.580 * s
    w = np.where(s < 0.05, 0.55 + 0.45 * smoothstep(0, 0.05, s), (1 - np.clip((s - 0.05) / 0.95, 0, 1) ** 4.5) ** 0.85) * (0.0185 - 0.003 * s) + 0.0003
    nick = 1 - (0.10 * np.maximum(0, noise(np.stack([s * 21, 0 * s, 0 * s], -1), 1.0, 8)) if a.detail == 0 else 0)
    h = 0.0072 * (1 - 0.45 * s) * (w / w.max()) ** 0.4
    ring = ((0, -1), (0.40, -0.66), (1, -0.12), (0.55, 0), (1, 0.12), (0.40, 0.66), (0, 1), (-0.40, 0.66), (-1, 0.12), (-0.55, 0), (-1, -0.12), (-0.40, -0.66))
    R = np.stack([np.stack([X, y * h, z * w * (nick if abs(z) == 1 else 1)], -1) for y, z in ring], 1)
    a.loft(R, plain_uv(R, "SteelBlade"), "SteelBlade", tone=np.tile([0.95, 0.5, 0.3, 0.05, 0.3, 0.5, 0.95, 0.5, 0.3, 0.05, 0.3, 0.5], len(s)), dirt=0.24)
    a.socket("Tip", (1.900, 0, 0))
    a.socket("Butt", (-1.500, 0, 0), (-1, 0, 0))
    a.ucx_beam((-1.50, 0, 0), (1.32, 0, 0), 0.022)
    a.ucx_hull([(x_, y_, z_) for x_, w_ in ((1.31, .018), (1.76, .017), (1.90, .001)) for y_ in (-.007, .007) for z_ in (-w_, w_)])


def saihai(a):
    """The commander's whisk: a lacquered stick with a loop for the wrist and a bundle of paper strips, yellow along their edges by now."""
    r = 0.011
    n = a.pick(18, 10, 6)
    x = np.array([-0.120, -0.118, -0.108, -0.098, -0.094, 0.0, 0.12, 0.262, 0.272, 0.286, 0.297, 0.300])
    p = np.array([.0060, .0112, .0132, .0118, r, r, r * 0.96, r * 0.92, r * 1.18, r * 1.22, r * 0.9, r * 0.35])
    lathe(a, np.stack([x, p], -1), "LacquerBare", sides=(18, 10, 6), tone=0.35, dirt=np.repeat([0.6, 0.6, 0.6, 0.45, 0.38, 0.48, 0.3, 0.3, 0.45, 0.45, 0.55, 0.55], n))
    m = a.pick(9, 5, 3)
    e = np.linspace(0, 1, m)
    for k in range(0, 64, a.pick(1, 2, 3)):              # each strip leaves the head of the stick outwards and hangs back along it
        g = rng("saihai", k)
        t = 2 * math.pi * (k * 0.618034 % 1)
        out, side = np.array([0, math.cos(t), math.sin(t)]), np.array([0, -math.sin(t), math.cos(t)])
        layer = (k % 4) / 3
        long, wide = g.uniform(0.150, 0.205), 0.0105 * a.pick(1, 1.4, 1.9)
        rise = 0.018 + 0.030 * layer + g.uniform(-0.004, 0.006)
        P = (np.array([0.276, 0, 0]) + out * r * 1.1 + np.outer(np.minimum(e * 4, 1) * 0.012 - long * np.maximum(e - 0.08, 0) ** 1.1, [1, 0, 0]) + np.outer(rise * np.sin(np.minimum(e * 1.9, 1.5)) - 0.010 * e ** 2, out)
             + np.outer(g.uniform(-0.012, 0.012) * e + 0.0025 * np.sin(e * 7 + k), side))
        w = np.linspace(-0.5, 0.5, 3)[None] * wide
        G = P[:, None] + w[..., None] * side + (0.0011 * np.cos(np.linspace(-0.5, 0.5, 3) * math.pi) * np.sin(e * 9 + k)[:, None])[..., None] * out
        uv = np.stack(np.broadcast_arrays(w + 0.013 * k, (long * e)[:, None]), -1) * 12.0          # paper has no weave: drawn this small, the threads are only fibres
        
        old = np.tile([0.46, 0.02, 0.46], (m, 1)) + 0.24 * e[:, None] ** 3
        slab(a, G if np.cross(G[1, 1] - G[0, 1], G[0, 2] - G[0, 0]) @ out > 0 else G[:, ::-1], 0.0005, uv, "PaperStrips", tone=np.tile(np.clip(0.75 - 0.5 * old, 0, 1).reshape(-1), 2), dirt=np.tile(np.clip(old, 0, 0.7).reshape(-1), 2))
    q = np.linspace(0, 1, 13)[:, None]                  # wrist loop
    loop = catmull(np.array([(-0.106, 0, -0.012), (-0.125, 0.004, -0.050), (-0.150, 0.010, -0.100), (-0.165, 0.004, -0.128), (-0.150, -0.008, -0.104), (-0.122, -0.004, -0.052), (-0.106, 0, -0.012)]), a.pick(5, 3, 1))
    rope(a, loop, 0.0036, "loop", "LaceMadder", smooth=False, dirt=0.3, tone=0.45)
    a.socket("Tip", (0.300, 0, 0))
    a.ucx_beam((-0.12, 0, 0), (0.30, 0, 0), 0.016)


# The drum ----------------------------------------------------------------------------------------------------------------------------------
DRUM_TILT = math.radians(30)            # its upper head leans towards the drummer


def strap(a, path, away, width, mat, key, sub=5, thickness=0.006):
    """A flat band along `path`; `away` are the directions in which its flat side looks."""
    P, N = catmull(np.asarray(path, float), a.pick(sub, max(2, sub // 2), 1)), unit(catmull(np.asarray(away, float), a.pick(sub, max(2, sub // 2), 1)))
    T = unit(np.gradient(P, axis=0))
    S = unit(np.cross(T, N))
    f = np.linspace(-0.5, 0.5, a.pick(5, 3, 2))
    G = P[:, None] + S[:, None] * (f[None] * width)[..., None] + N[:, None] * (0.0030 * np.cos(f * math.pi))[None, :, None]
    run = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(P, axis=0), axis=1))])
    uv = np.stack(np.broadcast_arrays(f[None] * width, run[:, None]), -1) / TILES[layout(mat)]
    flip = np.einsum("ik,ik->i", np.cross(G[1:, 0] - G[:-1, 0], G[:-1, -1] - G[:-1, 0]), N[:-1]).sum() < 0
    wear = np.clip(0.30 + 0.45 * fbm(G, 9.0, 3, 4), 0, 0.8)
    slab(a, G[:, ::-1] if flip else G, thickness, uv[:, ::-1] if flip else uv, mat, tone=0.45, dirt=np.tile((wear[:, ::-1] if flip else wear).reshape(-1), 2))


def jin_daiko(a):
    """A war drum that one man carries before him: it hangs in a wooden frame by four ropes, the frame rests against his belly and hangs
    from two straps that cross on his back. The drum has no crest. Origin: the middle of the drum; +X is away from the drummer, +Y his left.
    Standing, that place is 0.53 m before the middle of his trunk and 1.00 m above the ground (SK_drummer)."""
    first = len(a.V)
    z = np.linspace(-0.150, 0.150, a.pick(13, 7, 3))
    belly = 0.226 + 0.036 * (1 - (z / 0.150) ** 2)
    n = a.pick(48, 26, 14)
    t = np.linspace(0, 2 * math.pi, n, endpoint=False)
    stave = lambda t: np.tile(1 - 0.012 * np.exp(-(((t * 12 / (2 * math.pi)) % 1 - 0.5) / 0.10) ** 2), (2, 1))          # twelve staves, with a groove between them
    lathe(a, np.stack([z, belly], -1), "WoodOakDark", axis="z", sides=(48, 26, 14), shape=stave, caps=(False, False), tone=0.45, dirt=np.clip(0.30 + 0.35 * noise(np.stack(np.broadcast_arrays(z[:, None] * 9, np.cos(t)[None] * 2, np.sin(t)[None] * 2), -1), 1.0, 3), 0, 0.95).reshape(-1))
    for s in (-1, 1):                                   # each skin is drawn over the rim and nailed there; the upper one is dark where it is struck
        p = np.array([(0.108, .2375), (0.112, .2400), (0.146, .2395), (0.1525, .2330), (0.1540, .2050), (0.1548, .1400), (0.1552, .0700), (0.1552, .0000)])
        turned = np.stack([p[:, 1:] * np.cos(t), p[:, 1:] * np.sin(t), s * np.repeat(p[:, :1], n, 1)], -1)
        way = np.clip(p[:, 1:] + (0.1525 - p[:, :1]) * (p[:, 1:] > 0.23), 0, 1)          # flat, as a hide is: the picture runs on over the rim
        uv = np.stack([way * np.cos(t), way * np.sin(t)], -1)
        beaten = np.array([0.45, 0.45, 0.40, 0.35, 0.18, 0.25, 0.45, 0.52] if s > 0 else [0.45, 0.45, 0.40, 0.35, 0.2, 0.2, 0.2, 0.2])[:, None]
        stain = np.clip(beaten + 0.22 * noise(turned, 9.0, 4), 0, 0.8)
        shade = np.clip(np.array([0.35, 0.4, 0.45, 0.5, 0.60, 0.50, 0.30, 0.25] if s > 0 else [0.4] * 8)[:, None] + 0.25 * noise(turned, 5.0, 6), 0, 1)
        grid = [np.concatenate([g_, g_[:, :1]], 1)[:, ::-s] for g_ in (turned, uv / TILES[layout("DrumHide")], stain, shade)]
        slab(a, grid[0], 0.0024, grid[1], "DrumHide", tone=np.tile(grid[3].reshape(-1), 2), dirt=np.tile(grid[2].reshape(-1), 2))
        V, F = cube_sphere(a.pick(3, 2, 1))
        for k in range(a.pick(34, 34, 12)):             # iron nails, close beside each other
            w = 2 * math.pi * k / a.pick(34, 34, 12)
            c = np.array([0.2395 * math.cos(w), 0.2395 * math.sin(w), s * 0.127])
            a.add(np.asarray(V) * a.pick(0.0068, 0.0074, 0.016) + c, F, np.tile([[0.3, 0.3], [.32, 0.3], [.32, .32], [0.3, .32]], (len(F), 1)), "IronForged", tone=0.3, dirt=0.3)
    c, s_ = math.cos(DRUM_TILT), math.sin(DRUM_TILT)
    lean = np.array([[c, 0, -s_], [0, 1, 0], [s_, 0, c]])       # its axis leans to -X, where he stands
    for k in range(first, len(a.V)):
        a.V[k] = a.V[k] @ lean.T
    # The frame
    side, back, front, high = 0.305, -0.352, 0.345, 0.020
    for s in (-1, 1):
        timber(a, (back - 0.020, s * side, high), (front + 0.045, s * side, high), 0.032, 0.048, "WoodDark", ("board", s), bevel=0.004, wear=0.0015, bow=0.002, dirt=0.4)
    for x_, key in ((back, "back"), (front, "front")):
        timber(a, (x_, -side - 0.035, high + 0.036), (x_, side + 0.035, high + 0.036), 0.034, 0.030, "WoodDark", key, bevel=0.004, wear=0.0015, bow=0.002, dirt=0.4)
        for s in (-1, 1):
            lashing(a, (x_, s * side, high + 0.018), (0, 0, 1), 0.030, a.pick(4, 3, 2), 0.0042, ("corner", key, s), cross=(1, 0, 0))
    pad = np.linspace(-0.17, 0.17, a.pick(24, 10, 5))   # rags wound round the bar that lies against him
    tube(a, np.stack([0 * pad + back, pad, 0 * pad + high + 0.036], -1), 0.030 + 0.0022 * np.sin(pad * 210) * (a.detail == 0), "Hemp", "pad", a.pick(12, 8, 5), 0.0015, tone=0.35, dirt=0.5)
    # Four ropes from iron rings on the drum to the corners of the frame.
    for s in (-1, 1):
        for x_, u in ((back, -1), (front, 1)):
            way = unit(np.array([u * 0.62, s * 0.78, 0.0]))
            at = lean @ (way * 0.268 + [0, 0, 0.030 * -u])
            q = np.linspace(0, 2 * math.pi, a.pick(13, 9, 5))
            e1 = lean @ way
            e2 = lean @ np.array([0, 0, 1.0])
            tube(a, at + np.outer(0.012 * np.cos(q), e1) + np.outer(0.015 * np.sin(q), e2), 0.0030, "IronForged", ("ring", s, u), a.pick(7, 5, 4), caps=(False, False), dirt=0.4)
            corner = np.array([x_ - u * 0.050, s * (side - 0.004), high + 0.006])
            for k in (-1, 1):
                mid = (at + corner) / 2 + [0, 0, -0.006]
                rope(a, np.array([at + e1 * 0.012 + e2 * 0.004 * k, mid + e2 * 0.006 * k, corner + [0.008 * k, 0, 0.030], corner + [0.008 * k, s * 0.024, 0.010]]), 0.0046, ("sling", s, u, k), dirt=0.35)
    # The straps, on his shoulders: from the back bar over the shoulder, across the back, round the other side and to the board again.
    body = lambda x, y, z: (-y - 0.530, x, z - 1.000)       # places on SK_drummer as he stands
    look = lambda x, y, z: (-y, x, z)
    for s in (-1, 1):
        lift = 0.004 if s > 0 else 0.0
        strap(a, [(back + 0.004, s * 0.150, high + 0.060), body(s * 0.140, -0.160, 1.14), body(s * 0.128, -0.138, 1.24), body(s * 0.118, -0.108, 1.325), body(s * 0.112, -0.050, 1.402), body(s * 0.112, 0.010, 1.410), body(s * 0.108, 0.068, 1.375), body(s * 0.085, 0.110 + lift, 1.290),
                  body(s * 0.030, 0.118 + lift, 1.200), body(-s * 0.040, 0.116 - lift, 1.120), body(-s * 0.120, 0.106, 1.045), body(-s * 0.186, 0.040, 0.995), body(-s * 0.205, -0.050, 0.990), body(-s * 0.232, -0.140, 1.000), (back + 0.030, -s * (side - 0.022), high + 0.010)],
              [look(0, -1, 0.3), look(0, -1, 0.1), look(0, -1, 0.1), look(0, -0.8, 0.5), look(0, -0.3, 1), look(0, 0.2, 1), look(0, 0.7, 0.7), look(0, 1, 0.2), look(0, 1, 0), look(-s * 0.2, 1, 0), look(-s * 0.7, 0.8, 0), look(-s, 0.3, 0), look(-s, 0, 0), look(-s, 0, 0), look(-s, 0, 0)],
              0.046, "LinenIndigo", ("strap", s))
        for k in (-1, 1):                               # and a stay from the shoulder to the far end of the board, or the drum would tip forward
            rope(a, np.array([body(s * 0.120, -0.122, 1.318), body(s * 0.170, -0.36, 1.185), (front - 0.060, s * side, high + 0.052)]) + np.array([0, 0.004 * k, 0.002 * k]), 0.0042, ("stay", s, k), dirt=0.3)
        lashing(a, (front - 0.060, s * side, high + 0.012), (1, 0, 0), 0.034, a.pick(4, 3, 2), 0.0042, ("stay end", s))
        lashing(a, (back, s * 0.150, high + 0.036), (0, 1, 0), 0.031, a.pick(5, 3, 2), 0.0050, ("strap end", s))
    a.socket("Skin", lean @ np.array([0, 0, 0.156]), lean @ np.array([0, 0, 1.0]))
    a.ucx_hull(np.concatenate([[(lean @ np.array([r_ * math.cos(w), r_ * math.sin(w), z_])) for w in np.linspace(0, 2 * math.pi, 12, endpoint=False)] for z_, r_ in ((-0.155, 0.235), (0, 0.262), (0.155, 0.235))]))


# The flag of the player ---------------------------------------------------------------------------------------------------------------------
WIDE, HIGH, TOP = 0.55, 1.60, 2.70
CLOTH = "ClothBanner"                   # the wind moves this one; what lies on the ground is of CLOTH + "Down"


def solver():
    """The cloth of the red banners (SourceArt/rooms/scripts/room_kit_red.py) falls by the same rules."""
    rooms = str(Path(__file__).resolve().parents[1] / "rooms" / "scripts")
    if rooms not in sys.path:
        sys.path.append(rooms)
    import room_kit_red
    return room_kit_red


@functools.lru_cache(maxsize=None)
def hanging():
    """The white cloth on its pole in a light wind: points of a grid, along the width and up the height."""
    red = solver()
    n, m = 25, 73
    U, V = np.meshgrid(np.linspace(0, WIDE, n), np.linspace(0, HIGH, m), indexing="ij")
    low = TOP - 0.055 - HIGH
    P = np.stack([0.026 + U * 0.985, 0.02 * np.sin(V * 3) * U / WIDE, low + V], -1)
    pins = [(0.0, v, (0.026, 0, low + v)) for v in np.linspace(0, HIGH, 9)]
    pins += [(u, HIGH, (0.026 + u * 0.975, 0.010 * (-1) ** k, low + HIGH - 0.008 * (k % 2))) for k, u in enumerate(np.linspace(0, WIDE, 7))]

    def push(P, t):
        q = P * [1.1, 0.0, 0.8] + [17.3, 0, 0]
        return np.stack([0.8 + 0 * q[..., 0], 2.2 * (0.25 + 1.9 * noise(q, 1.2, 3)), 0 * q[..., 0]], -1) * smoothstep(0.0, 0.4, t)
    G = red.drape(P, (WIDE, HIGH), pins, None, (160, 90, 60), 0.05, 0.25, red.sewn_widths((), size=(WIDE, HIGH), key="white banner", hem=0.98, uneven=0.02), push, 3)
    # Held along two edges it comes out of the solver as a board. What hangs from an arm falls in long folds, which are nothing at the arm and
    # deepest at the free corner; the cloth that a fold takes is missing in the width, and so the free edges are not straight.
    f, d = U / WIDE, 1 - V / HIGH
    free = smoothstep(0.02, 0.42, f)
    deep = 0.034 * smoothstep(0.02, 0.75, d) * free * (0.80 + 0.35 * noise(np.stack([0 * f, d * 2.0, 0 * f], -1), 1.0, 11))
    phase = 2 * math.pi * (2.15 * f ** 0.92 + 0.42 * d - 0.10 * np.sin(2.6 * d)) + 0.5
    G[..., 1] += deep * (np.sin(phase) + 0.22 * np.sin(2.0 * phase + 1.1 + 2.0 * d)) + 0.040 * f ** 1.6 * smoothstep(0.35, 1.0, d)
    G[..., 0] -= (G[..., 0] - 0.026) * 0.125 * smoothstep(0.02, 0.85, d) * free
    G[..., 2] += (0.052 * f ** 1.7 - 0.020 * np.sin(math.pi * f)) * smoothstep(0.55, 1.0, d)
    return G


@functools.lru_cache(maxsize=None)
def fallen():
    """The same cloth when the pole has been cut: it has come down beside the pole and lies on the ground in folds."""
    red = solver()
    n, m = 25, 73
    U, V = np.meshgrid(np.linspace(0, WIDE, n), np.linspace(0, HIGH, m), indexing="ij")
    along = 0.665 + V
    x, z = pole_down(along)
    P = np.stack([x, 0.024 + U * 0.90, z + 0.03 + 0.10 * U / WIDE + 0.05 * np.sin(V * 5 + 3 * U)], -1)
    pins = [(0.0, v, (float(pole_down(0.665 + v)[0]), 0.022, float(pole_down(0.665 + v)[1]))) for v in np.linspace(0, HIGH, 9)]
    pins += [(WIDE, HIGH, (float(pole_down(0.665 + HIGH)[0]) + 0.085, 0.022 + WIDE * 0.955, 0.018))]          # only the corner: an edge that is held in many places ends in teeth

    def push(P, t):                                     # the last of the wind, before it lies still
        q = P * [2.6, 2.6, 0.0] + [3.1, 0, 0]
        return np.stack([1.5 * noise(q, 1.0, 5), -2.4 * (0.4 + noise(q, 1.0, 6)), 2.0 * noise(q, 1.4, 7)], -1) * smoothstep(0.55, 0.0, t)
    G = red.drape(P, (WIDE, HIGH), pins, red.Fall(0.010, (), 0.75), (150, 90, 60), 0.05, 0.25, red.sewn_widths((), size=(WIDE, HIGH), key="white banner", hem=0.98, uneven=0.03), push, 3)
    free = smoothstep(0.0, 0.10, U)[..., None]          # the solver also folds it as finely as its grid, and that looks like pinking shears
    for _ in range(10):
        H = np.pad(G, ((0, 0), (1, 1), (0, 0)), mode="reflect", reflect_type="odd")
        G = G + free * ((H[:, :-2] + 2 * G + H[:, 2:]) / 4 - G)
        H = np.pad(G, ((1, 1), (0, 0), (0, 0)), mode="reflect", reflect_type="odd")
        G = G + 0.5 * free * ((H[:-2] + 2 * G + H[2:]) / 4 - G)
    G[..., 2] = np.maximum(G[..., 2], 0.010)
    return G


BREAK, REST = 0.40, 0.020


def pole_down(d):
    """Place of the broken part, `d` metres above the ground when it still stood: it hangs on the stump by its fibres and its head lies on the ground."""
    long = TOP - BREAK
    drop = BREAK - REST
    f = (np.asarray(d, float) - BREAK) / long
    return 0.030 + math.sqrt(long ** 2 - drop ** 2) * f, REST + drop * (1 - f) ** 1.06


def sheet_of(a, G, ground=False):
    """Lays the solved cloth into the mesh, one skin for each side; coarser on the lower levels."""
    i, j = (np.unique(np.r_[np.arange(0, k, a.pick(1, 2, 6)), k - 1]) for k in G.shape[:2])
    u, v = np.meshgrid(np.linspace(0, WIDE, G.shape[0])[i], np.linspace(0, HIGH, G.shape[1])[j], indexing="ij")
    G = G[np.ix_(i, j)]
    hem = np.maximum(smoothstep(0.022, 0.012, np.minimum(u, WIDE - u)), smoothstep(0.022, 0.012, np.minimum(v, HIGH - v)))
    mud = np.clip(0.02 + 0.10 * fbm(G, 4.0, 3, 4) + (0.26 * smoothstep(0.30, 0.0, v) if not ground else 0.26 * smoothstep(0.05, 0.012, G[..., 2])), 0, 0.5)
    tone = np.clip(0.62 - 0.22 * hem + 0.16 * noise(np.stack([u * 3, v * 3, 0 * u], -1), 1.0, 9), 0, 1)
    uv = np.stack([u, v], -1) / TILES[layout(CLOTH)]
    slab(a, G, 0.0022, uv, CLOTH + ("Down" if ground else ""), tone=np.tile(tone.reshape(-1), 2), dirt=np.tile(mud.reshape(-1), 2))
    return G


def loop_round(a, at, along, r, out, mat=CLOTH):
    """A tab of the cloth's own stuff that goes round the pole and is sewn to the edge."""
    e2 = unit(np.cross(along, out))
    q = np.linspace(-0.62 * math.pi, 0.62 * math.pi, a.pick(9, 6, 3))
    ring = at - np.outer(np.cos(q) * (r + 0.0022), out) + np.outer(np.sin(q) * (r + 0.0022), e2)
    ends = at + out * (r + 0.022)
    P = np.concatenate([[ends - e2 * 0.0026], ring, [ends + e2 * 0.0026]])
    f = np.linspace(-0.5, 0.5, a.pick(4, 3, 2))
    G = P[:, None] + (f[None] * 0.030)[..., None] * along
    uv = np.stack(np.broadcast_arrays(f[None] * 0.030, (np.linspace(0, 0.12, len(P)))[:, None]), -1) / TILES[layout(CLOTH)]
    slab(a, G, 0.0020, uv, mat, tone=0.45, dirt=0.10)


def sakichi_banner(a):
    """The flag that he plants: the white one of SM_BannerRolled_A, unrolled. Nobody has written on it."""
    bamboo(a, (0, 0, -0.250), (0, 0, TOP), 0.0160, 0.0125, "pole", node=0.26, bow=0.0012, mat="BambooPale", sides=(16, 9, 6), dirt=0.10)
    lathe(a, [(-0.250, .0040), (-0.235, .0120), (-0.140, .0178), (-0.060, .0184), (-0.058, .0166)], "IronForged", axis="z", sides=(18, 10, 6), dirt=0.35)
    lathe(a, [(TOP - 0.018, .0128), (TOP - 0.017, .0146), (TOP - 0.004, .0140), (TOP, .0080)], "LacquerBlack", axis="z", sides=(18, 10, 6), dirt=0.1)
    sheet_of(a, hanging())
    low = TOP - 0.055 - HIGH
    for v in np.linspace(0, HIGH, 9):
        loop_round(a, np.array([0, 0, low + v]), np.array([0, 0, 1.0]), float(np.interp(low + v, [0, TOP], [0.0158, 0.0127])), np.array([1.0, 0, 0]))
    arm = TOP - 0.042
    bamboo(a, (-0.045, 0, arm), (WIDE + 0.055, 0, arm + 0.004), 0.0078, 0.0062, "arm", node=0.17, bow=0.002, mat="BambooPale", sides=(10, 7, 4), dirt=0.10)
    for u in np.linspace(0.03, WIDE - 0.02, 5):
        loop_round(a, np.array([0.026 + u, 0, arm + 0.001]), np.array([1.0, 0, 0]), 0.0078, np.array([0, 0, -1.0]))
    lashing(a, (0, 0, arm), (0, 0, 1), 0.0150, a.pick(5, 4, 2), 0.0028, "cross", cross=(1, 0, 0))
    a.ucx_beam((0, 0, 0), (0, 0, TOP), 0.022, 6)


def sakichi_banner_down(a):
    """The same flag, cut down: the bamboo has split a forearm above the ground, the head lies at +X and the cloth beside it on the ground."""
    bamboo(a, (0, 0, -0.250), (0.006, 0, BREAK - 0.030), 0.0160, 0.0156, "stump", node=0.26, bow=0.0, mat="BambooPale", sides=(16, 9, 6), dirt=0.12)
    lathe(a, [(-0.250, .0040), (-0.235, .0120), (-0.140, .0178), (-0.060, .0184), (-0.058, .0166)], "IronForged", axis="z", sides=(18, 10, 6), dirt=0.35)
    d = np.linspace(BREAK + 0.05, TOP, a.pick(28, 14, 7))
    x, z = pole_down(d)
    nodes = np.array([0.0] + [0.35 + 0.26 * k for k in range(10)])
    swell = 1 + 0.10 * np.exp(-(np.abs(d[:, None] - nodes[None]).min(1) / 0.020) ** 2)
    path = np.stack([x, 0 * x, z], -1)
    tube(a, path, np.interp(d, [0, TOP], [0.0158, 0.0125]) * swell, "BambooPale", "fallen", a.pick(16, 9, 6), 0.0, dirt=0.15)
    tip, way = path[-1], unit(path[-1] - path[-3])
    q = np.array([-0.018, -0.017, -0.004, 0.0])
    tube(a, tip + np.outer(q, way), [0.0128, 0.0146, 0.0140, 0.0080], "LacquerBlack", "cap", a.pick(16, 9, 6), dirt=0.1)
    # Bamboo does not snap, it comes apart along its fibres: long splinters on both halves, a few of them still whole across the break.
    g = rng("splinters")
    for k in range(a.pick(15, 9, 4)):
        t = 2 * math.pi * k / a.pick(15, 9, 4) + g.uniform(-0.12, 0.12)
        out = np.array([math.cos(t), math.sin(t), 0])
        foot = out * 0.0140 + [0.006, 0, BREAK - 0.050]
        far = pole_down(BREAK + 0.075)
        low_side = -math.cos(t)
        if out[0] > 0.30:                               # bent over, still whole
            P = np.array([foot, foot + [0.006, 0, 0.040], (0.030, out[1] * 0.012, BREAK + 0.004 + 0.010 * out[0]), (float(far[0]), out[1] * 0.0135, float(far[1]) + 0.012 * out[0])])
            tube(a, catmull(P, a.pick(4, 2, 1)), 0.0030, "BambooPale", ("fibre", k), 5, squash=0.55, tone=0.75, dirt=0.05)
            continue
        up = g.uniform(0.05, 0.17)
        tube(a, [foot, foot + [0.002, 0, up * 0.5], foot + out * 0.010 * g.uniform(0, 1.6) + [0.008 * low_side, 0, up]], [0.0036, 0.0028, 0.0006], "BambooPale", ("splinter", k), 5, squash=0.5, tone=0.85, dirt=0.02)
        c = np.array([float(far[0]), 0, float(far[1])]) + out[1] * np.array([0, 0.0135, 0]) + [0, 0, 0.0135 * -out[0]]
        back = unit(np.array([-0.95, out[1] * 0.12, 0.30 + 0.25 * -out[0]]))
        tube(a, [c, c + back * up * 0.55, c + back * up + [0, out[1] * 0.012, 0.004]], [0.0036, 0.0028, 0.0006], "BambooPale", ("splinter up", k), 5, squash=0.5, tone=0.85, dirt=0.02)
    sheet_of(a, fallen(), ground=True)
    for v in np.linspace(0, HIGH, 9):
        x_, z_ = pole_down(0.665 + v)
        x2, z2 = pole_down(0.665 + v + 0.02)
        loop_round(a, np.array([float(x_), 0, float(z_)]), unit(np.array([float(x2 - x_), 0, float(z2 - z_)])), 0.0150, np.array([0, 1.0, 0]), CLOTH + "Down")
    at = np.array([float(pole_down(TOP - 0.042)[0]), 0, float(pole_down(TOP - 0.042)[1])])
    bamboo(a, at + [-0.010, -0.045, 0.012], at + [0.10, WIDE + 0.050, -0.004], 0.0078, 0.0062, "arm", node=0.17, bow=0.002, mat="BambooPale", sides=(10, 7, 4), dirt=0.12)
    lashing(a, at, unit(np.array([1.0, 0, -0.1])), 0.0150, a.pick(5, 4, 2), 0.0028, "cross", cross=(0, 1, 0))
    a.ucx_beam((0, 0, 0), (0.006, 0, BREAK - 0.03), 0.020, 6)


GROUND = "on the ground where it is planted, the top to "
KIT = {
    "SM_Naginata_A": (naginata, 14000, "main hand grip, tip to +X, back of the blade to +Z; the left hand holds 0.65 m behind the pivot"),
    "SM_DrumStick_A": (drum_stick, 1200, "hand grip, tip to +X"),
    "SM_JinDaiko_A": (jin_daiko, 27000, "middle of the drum, +X away from the drummer; 0.53 m before the middle of his trunk, 1.00 m above the ground"),
    "SM_HigakiSpear_A": (higaki_spear, 16000, "main hand grip, tip to +X; the left hand holds 0.75 m behind the pivot"),
    "SM_Saihai_A": (saihai, 9000, "hand grip, tip to +X"),
    "SM_SakichiBanner_A": (sakichi_banner, 16000, GROUND + "+Z, the cloth to +X"),
    "SM_SakichiBannerDown_A": (sakichi_banner_down, 16000, GROUND + "+X, the cloth to +Y"),
}
