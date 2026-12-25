"""Meshes that the rooms need and the art kit lacks, part 1: village, temple, road and story objects. See build_room_kit.py."""
import math

import numpy as np

from assets_environment import boards, box, mud_panel
from hata_mesh import (KEN, TILES, bamboo, blades, cards, fbm, frame, grain_uv, lashing, log, noise, quad_uv, rng, rock, rope, slab, smoothstep,
                       timber, tube, unit)


def turn(yaw):
    c, s = math.cos(yaw), math.sin(yaw)
    return np.array([[c, -s, 0], [s, c, 0], [0, 0, 1.0]])


def lathe(a, profile, mat, centre=(0, 0, 0), sides=(28, 14, 8), caps=(True, True), rough=0.0, **mask):
    """Turned shape around Z. profile: (radius, height) from bottom to top."""
    P = np.asarray(profile, float)
    m = a.pick(*sides)
    t = np.linspace(0, 2 * math.pi, m, endpoint=False)
    R = np.stack(np.broadcast_arrays(P[:, :1] * np.cos(t)[None], P[:, :1] * np.sin(t)[None], P[:, 1:]), -1) + np.asarray(centre, float)
    if rough:
        R[..., :2] += (rough * fbm(R, 4.0, 3, 5))[..., None] * np.stack([np.cos(t), np.sin(t)], -1)[None]
    run = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(P, axis=0), axis=1))])
    around = np.linspace(0, 2 * math.pi * max(P[:, 0].max(), 0.02), m + 1)
    a.loft(R, quad_uv(grain_uv(mat, run[:, None], around[None], (a.name, "lathe", len(a.V)))), mat, caps=caps, **mask)


def sheet(a, P, thick, mat, tile=None, **mask):
    """A cloth or paper grid with UVs from its own arc length."""
    du = np.concatenate([np.zeros((1, P.shape[1])), np.cumsum(np.linalg.norm(np.diff(P, axis=0), axis=-1), 0)])
    dv = np.concatenate([np.zeros((P.shape[0], 1)), np.cumsum(np.linalg.norm(np.diff(P, axis=1), axis=-1), 1)], 1)
    slab(a, P, thick, np.stack([du, dv], -1) / (tile or TILES.get(mat, 0.5)), mat, **mask)


# Stone ----------------------------------------------------------------------------------------------------------------
def stone_wall(a):
    """Dry stone wall, 2 m along +X, about 1.05 m high."""
    r = rng("stonewall")
    z = 0.0
    for c, h in enumerate((0.36, 0.30, 0.26, 0.20)):
        for face in (-1, 1):
            x = -0.05 + r.uniform(0, 0.15)
            k = 0
            while x < 2.0:
                w = r.uniform(0.28, 0.52)
                rock(a, (x + w / 2, face * (0.20 - 0.03 * c), z + h / 2 - 0.02), (w * 1.12, 0.46 - 0.05 * c, h * 1.22), "Stone", (c, face, k), (6, 4, 2), cuts=12, rough=0.05,
                     rot=r.uniform(-0.15, 0.15))
                x += w
                k += 1
        z += h * 0.88
    a.ground_dirt(0.35, 0.8)
    a.weather_moss(0.75, 1.8, 4)
    a.ucx_box((1.0, 0, 0.5), (2.1, 0.62, 1.04))


def cliff(size, key):
    def make(a):
        rock(a, (0, 0, size[2] * 0.36), size, "Stone", key, (30, 12, 6), cuts=20, rough=0.10)
        a.weather_moss(0.5, 0.5, 3)
        a.ground_dirt(0.8, 0.6)
        V = np.concatenate(a.V)
        a.ucx_hull(V[:: max(1, len(V) // 60)])
    return make


def stone_block(size, key):
    """Rough block fresh from the quarry, with a row of wedge holes along one edge."""
    def make(a):
        timber(a, (-size[0] / 2, 0, size[2] / 2), (size[0] / 2, 0, size[2] / 2), size[1], size[2], "Stone", key, bevel=0.035, wear=0.016, bow=0.0, seg=0.07, tone=0.75)
        for k in range(int(size[0] / 0.2)):
            x = -size[0] / 2 + 0.12 + 0.2 * k
            timber(a, (x, -size[1] / 2 + 0.01, size[2] * 0.995), (x + 0.07, -size[1] / 2 + 0.01, size[2] * 0.995), 0.035, 0.03, "WoodCharred", (key, "wedge", k), bevel=0.004, tone=0.1)
        a.ground_dirt(0.2, 0.7)
        a.ucx_box((0, 0, size[2] / 2), size)
    return make


def gravestone(a):
    """Village gravestone whose carved name has been chiselled away on the lower half."""
    n, m = a.pick((40, 90), (12, 26), (4, 6))
    u, v = np.linspace(-1, 1, n), np.linspace(0, 1, m)
    U, H = np.meshgrid(u, v, indexing="ij")
    X, Z = U * 0.17, H * 0.80
    Z = Z - 0.06 * H ** 6 * U ** 2
    flat = np.stack([X, 0 * X, Z], -1)
    strokes = np.zeros_like(X)
    g = rng("grave")
    for k in range(13):       # what is left of the inscription: grooves that name nothing
        cz, cx, tall = 0.74 - 0.028 * k, g.uniform(-0.05, 0.05), k % 3 == 0
        w, h = (0.006, 0.030) if tall else (g.uniform(0.02, 0.045), 0.005)
        strokes = np.maximum(strokes, smoothstep(1.4, 0.8, np.maximum(np.abs(X - cx) / w, np.abs(Z - cz) / h)))
    pits = smoothstep(0.48, 0.38, Z / 0.8 + 0.05 * noise(flat, 9.0, 2)) * (0.5 + 0.5 * noise(flat, 42.0, 3)) * smoothstep(1.0, 0.85, np.abs(U))
    Y = -0.10 + 0.006 * fbm(flat, 5.0, 3, 1) + 0.010 * strokes * (Z > 0.42) + 0.022 * pits
    front = np.stack([X, Y, Z], -1)
    back = np.stack([X, 0.10 + 0.01 * fbm(flat, 4.0, 3, 8), Z], -1)
    from hata_mesh import box_uv
    i, j = np.meshgrid(np.arange(n - 1), np.arange(m - 1), indexing="ij")
    q = np.stack([i * m + j, (i + 1) * m + j, (i + 1) * m + j + 1, i * m + j + 1], -1).reshape(-1, 4)
    fresh = 0.5 + 0.45 * (Z < 0.38)
    a.add(front, q, box_uv(front.reshape(-1, 3), q, "Stone"), "Stone", tone=fresh.reshape(-1))
    a.add(back, q[:, ::-1], box_uv(back.reshape(-1, 3), q[:, ::-1], "Stone"), "Stone", tone=0.4)
    ring = np.array([(i, 0) for i in range(n)] + [(n - 1, j) for j in range(1, m)] + [(i, m - 1) for i in range(n - 2, -1, -1)] + [(0, j) for j in range(m - 2, -1, -1)])
    A, B = front[ring[:, 0], ring[:, 1]], back[ring[:, 0], ring[:, 1]]
    P = np.stack([A[:-1], B[:-1], B[1:], A[1:]], 1).reshape(-1, 3)
    f = np.arange(len(P)).reshape(-1, 4)
    a.add(P, f, box_uv(P, f, "Stone"), "Stone", tone=0.45)
    timber(a, (-0.27, 0, -0.06), (0.27, 0, -0.06), 0.36, 0.14, "Stone", "foot", bevel=0.02, wear=0.010, seg=0.05, tone=0.4)
    a.weather_moss(0.6, 3.0, 4)
    a.ucx_box((0, 0, 0.4), (0.36, 0.22, 0.8))


def stone_lantern(a):
    rock(a, (0, 0, 0.05), (0.80, 0.78, 0.34), "Stone", "foot", (9, 5, 3), cuts=6)
    lathe(a, [(0.15, 0.18), (0.13, 0.28), (0.125, 0.62), (0.145, 0.66), (0.125, 0.70), (0.13, 1.0), (0.16, 1.06)], "Stone", rough=0.006, tone=0.45)
    lathe(a, [(0.17, 1.05), (0.27, 1.12), (0.27, 1.19), (0.20, 1.22)], "Stone", sides=(6, 6, 6), tone=0.5)
    for k in range(6):
        t = math.pi / 3 * k
        if k not in (1, 4):
            timber(a, (0.15 * math.cos(t), 0.15 * math.sin(t), 1.20), (0.15 * math.cos(t), 0.15 * math.sin(t), 1.46), 0.06, 0.06, "Stone", ("side", k), bevel=0.006, wear=0.002, tone=0.4)
    lathe(a, [(0.20, 1.45), (0.40, 1.47), (0.38, 1.53), (0.22, 1.63), (0.10, 1.72), (0.06, 1.75)], "Stone", sides=(12, 8, 6), rough=0.012, tone=0.5)
    lathe(a, [(0.05, 1.73), (0.085, 1.80), (0.07, 1.88), (0.01, 1.97)], "Stone", sides=(12, 8, 6), tone=0.5)
    a.ground_dirt(0.4, 0.7)
    a.weather_moss(0.95, 2.2, 4)
    a.ucx_beam((0, 0, 0), (0, 0, 1.9), 0.26)


def cairns(a):
    """Towers of river pebbles that a child has piled up. The tallest one is 0.62 m."""
    for k, (x, y, n, s) in enumerate(((0, 0, 11, 1.0), (0.46, 0.14, 7, 0.8), (-0.40, 0.22, 6, 0.75), (0.16, -0.38, 5, 0.7), (-0.32, -0.30, 3, 0.8), (0.62, -0.28, 2, 0.7))):
        g, z = rng("cairn", k), 0.0
        for j in range(n):
            w = s * 0.22 * (1 - 0.72 * j / 11) * g.uniform(0.88, 1.1)
            h = s * 0.075 * g.uniform(0.8, 1.2) * (1 - 0.35 * j / 11)
            rock(a, (x + g.uniform(-.012, .012), y + g.uniform(-.012, .012), z + h / 2), (w, w * g.uniform(0.75, 0.95), h * 1.12), "Stone", (k, j), (7, 4, 2), cuts=5, rough=0.02, rot=g.uniform(0, 3))
            z += h * 0.93
    for k in range(26):
        g = rng("cairn", "loose", k)
        rock(a, (g.uniform(-.9, .9), g.uniform(-.7, .7), 0.012), g.uniform(0.05, 0.13, 3) * [1.2, 1, 0.55], "Stone", ("loose", k), (4, 3, 2), cuts=5, rough=0.02)
    a.ucx_beam((0, 0, 0), (0, 0, 0.55), 0.14)


# Timber and rope ------------------------------------------------------------------------------------------------------
def _wheel(a, centre, axis, key, R=0.62):
    e1, e2 = frame(axis)
    centre = np.asarray(centre, float)
    n = a.pick(28, 14, 8)
    t = np.linspace(0, 2 * math.pi, n + 1)
    ring = centre + R * (np.cos(t)[:, None] * e1 + np.sin(t)[:, None] * e2)
    tube(a, ring, 0.052, "WoodGrey", (key, "rim"), a.pick(8, 6, 4), caps=(False, False), tone=0.4)
    tube(a, centre + 0.94 * (ring - centre), 0.040, "WoodDark", (key, "rim2"), a.pick(6, 5, 4), caps=(False, False), tone=0.4)
    log(a, centre - 0.13 * unit(axis), centre + 0.13 * unit(axis), 0.095, 0.09, "WoodDark", (key, "hub"), bow=0)
    for k in range(9):
        s = 2 * math.pi * k / 9
        d = math.cos(s) * e1 + math.sin(s) * e2
        timber(a, centre + 0.07 * d, centre + (R - 0.02) * d, 0.055, 0.035, "WoodGrey", (key, "spoke", k), up=axis, bevel=0.005, wear=0.003)


def _cart_bed(a):
    """Two-wheeled hand cart. Wheels touch the ground, the shafts point to +X."""
    for s in (-1, 1):
        _wheel(a, (-0.1, s * 0.78, 0.66), (0, 1, 0), ("wheel", s))
        timber(a, (-1.35, s * 0.46, 0.80), (2.55, s * 0.40, 0.74), 0.085, 0.11, "WoodGrey", ("shaft", s), bevel=0.012, wear=0.006)
    log(a, (-0.1, -0.90, 0.66), (-0.1, 0.90, 0.66), 0.045, None, "WoodDark", "axle")
    timber(a, (2.45, -0.52, 0.76), (2.45, 0.52, 0.76), 0.055, 0.055, "WoodGrey", "yoke", bevel=0.012, wear=0.004)
    g = rng("cartbed")
    for k in range(13):
        x = -1.28 + 0.215 * k
        timber(a, (x, -0.60, 0.875), (x, 0.60, 0.875), 0.20, 0.030, "WoodGrey", ("bed", k), bevel=0.004, wear=0.003, tone=g.uniform(0.2, 0.8))
    a.ucx_box((0.0, 0, 0.82), (2.75, 1.25, 0.16))
    for s in (-1, 1):
        a.ucx_box((-0.1, s * 0.78, 0.66), (0.95, 0.12, 1.30))


def cart(a):
    _cart_bed(a)
    for s in (-1, 1):
        for x in (-1.2, 0.0, 1.2):
            timber(a, (x, s * 0.57, 0.85), (x, s * 0.60, 1.22), 0.045, 0.045, "WoodGrey", ("stake", s, x), bevel=0.006)
        timber(a, (-1.3, s * 0.60, 1.18), (1.3, s * 0.60, 1.18), 0.04, 0.06, "WoodGrey", ("rail", s), bevel=0.006, bow=0.004)


def cage_cart(a):
    """The cart that carried the villagers: a timber cage with its door side broken open."""
    _cart_bed(a)
    z0, z1 = 0.89, 2.18
    for sx in (-1, 1):
        for sy in (-1, 1):
            timber(a, (sx * 1.24, sy * 0.55, z0), (sx * 1.24, sy * 0.55, z1), 0.085, 0.085, "WoodDark", ("corner", sx, sy), bevel=0.012, wear=0.005)
    for z in (z0 + 0.03, (z0 + z1) / 2, z1):
        for s in (-1, 1):
            timber(a, (-1.30, s * 0.55, z), (1.30, s * 0.55, z), 0.07, 0.075, "WoodDark", ("long", z, s), bevel=0.01, wear=0.004)
            if not (s < 0 and z0 + 0.1 < z < z1):
                timber(a, (s * 1.24, -0.6, z), (s * 1.24, 0.6, z), 0.07, 0.07, "WoodDark", ("short", z, s), bevel=0.01, wear=0.004)
    for k in range(10):
        x = -1.06 + 0.236 * k
        timber(a, (x, 0.55, z0), (x, 0.55, z1), 0.055, 0.05, "WoodGrey", ("bar", 1, k), bevel=0.008, wear=0.004)
        if k in (0, 1, 2, 8, 9):
            timber(a, (x, -0.55, z0), (x, -0.55, z1), 0.055, 0.05, "WoodGrey", ("bar", -1, k), bevel=0.008, wear=0.004)
        elif k in (3, 7):       # snapped off
            timber(a, (x, -0.55, z0), (x + 0.03, -0.62, z0 + 0.42), 0.055, 0.05, "WoodPale", ("stub", k), bevel=0.008, wear=0.008, taper=0.4)
        timber(a, (x, -0.58, z1 + 0.05), (x, 0.58, z1 + 0.05), 0.06, 0.03, "WoodGrey", ("top", k), bevel=0.006)
    for s in (-1, 1):
        for k in range(4):
            y = -0.33 + 0.22 * k
            timber(a, (s * 1.24, y, z0), (s * 1.24, y, z1), 0.05, 0.05, "WoodGrey", ("end", s, k), bevel=0.008, wear=0.004)
    g = rng("cage", "rope")
    rope(a, [(0.35, -0.60, 1.55), (0.38, -0.72, 1.2), (0.30, -0.76, 0.75), (0.45, -0.85, 0.3), (0.7, -1.0, 0.03), (1.1, -1.2, 0.02), (1.3, -0.95, 0.02)], 0.011, "cut")
    rope(a, [(-0.4, -0.56, 1.5), (-0.42, -0.66, 1.1), (-0.36, -0.68, 0.8)], 0.011, "cut2")
    blades(a, np.stack([g.uniform(-1.1, 1.1, 90), g.uniform(-.45, .45, 90), np.full(90, 0.90)], -1), g.normal(0, 1, (90, 3)) * [1, 1, 0.1], g.uniform(0.1, 0.35, 90), 0.006, "StrawGold", "straw", 0.05)
    a.ucx_box((0, 0.55, 1.5), (2.6, 0.1, 1.35))
    for s in (-1, 1):
        a.ucx_box((s * 1.24, 0, 1.5), (0.1, 1.15, 1.35))
    a.ucx_box((0, 0, z1 + 0.03), (2.6, 1.2, 0.1))


def _sandal(a, M, centre, key, size=0.235):
    n, m = a.pick((18, 8), (9, 5), (5, 3))
    u, v = np.meshgrid(np.linspace(-1, 1, n), np.linspace(-1, 1, m), indexing="ij")
    wide = 0.045 * np.sqrt(np.clip(1.04 - np.abs(u) ** 3.2, 0.02, 1)) * (1 + 0.12 * u)
    P = np.stack([u * size / 2, v * wide, 0.004 * np.abs(u) ** 2 + 0.002 * np.sin(u * 40)], -1) * (size / 0.235)
    P[..., 0] /= size / 0.235
    slab(a, P @ M.T + centre, 0.016, np.stack([P[..., 1] / 0.12, P[..., 0] / 0.12], -1), "Rope", tone=rng(a.name, key).uniform(0.4, 0.95))
    if a.detail == 0:
        for s in (-1, 1):
            t = np.linspace(0, 1, 5)[:, None]
            arc = np.array([size * 0.36, 0, 0.01]) * (1 - t) + np.array([-size * 0.12, s * 0.043, 0.01]) * t + np.array([0, 0, 0.03]) * np.sin(math.pi * t)
            tube(a, arc @ M.T + centre, 0.004, "Rope", (key, s), 5, uv_rope=True)


def sandal_bundle(a):
    """Twelve pairs of straw sandals tied in one bundle, lying on its side."""
    for k in range(12):
        g = rng("sandals", k)
        c = np.array([g.uniform(-.012, .012), -0.20 + 0.036 * k, 0.055 + g.uniform(-.006, .006)])
        for s in (0, 1):
            roll = np.array([[1, 0, 0], [0, 0, -1], [0, 1, 0]]) @ turn(g.uniform(-.06, .06))
            _sandal(a, roll, c + [0.012 * s, 0.017 * s, 0.0], (k, s))
    for x in (-0.05, 0.05):
        t = np.linspace(0, 2 * math.pi, a.pick(24, 12, 6))
        rope(a, np.stack([np.full_like(t, x), 0.238 * np.cos(t), 0.056 + 0.062 * np.sin(t)], -1), 0.006, ("tie", x), smooth=False)


def sandals_small(a):
    """One pair, smaller than Aling's feet, dropped apart from the rest."""
    _sandal(a, turn(0.3), np.array([-0.06, 0.05, 0.012]), 0, 0.165)
    _sandal(a, turn(-0.35), np.array([0.07, -0.06, 0.012]), 1, 0.165)


def sandal_lost(a):
    """One alone, as it came off the foot of a child who ran: the other one is still on."""
    _sandal(a, turn(0.0), np.array([0.0, 0.0, 0.012]), 1, 0.175)


def arrow(a):
    """Arrow, 0.9 m, tip at the pivot, flying towards +X."""
    bamboo(a, (-0.90, 0, 0), (-0.02, 0, 0), 0.0045, 0.0042, "shaft", node=0.3, bow=0.001, sides=(8, 5, 3))
    timber(a, (-0.03, 0, 0), (0.045, 0, 0), 0.010, 0.006, "IronForged", "head", bevel=0.001, wear=0, taper=0.2)
    for k in range(3):
        s = 2 * math.pi * k / 3
        d = np.array([0, math.cos(s), math.sin(s)])
        P = np.array([[(-0.87 + 0.13 * i) * np.ones(3) * [1, 0, 0] + d * (0.004 + 0.013 * j * (1 - 0.35 * i)) for j in (0, 1)] for i in (0, 1)])
        slab(a, P, 0.0008, np.zeros((2, 2, 2)) + [[[0, 0], [0, .1]], [[.3, 0], [.3, .1]]], "HempDyed", tone=0.5)


def kudzu_knot(a):
    """Kudzu vine tied in a knot around a post or trunk of 6 cm radius, with a few withered leaves."""
    t = np.linspace(0, 2 * math.pi * 2.6, a.pick(60, 30, 14))
    rope(a, np.stack([0.075 * np.cos(t), 0.075 * np.sin(t), 0.10 * t / t.max() - 0.05 + 0.012 * np.sin(2.1 * t)], -1), 0.011, "wind", "RoomVine", smooth=False)
    k = np.linspace(0, 2 * math.pi, a.pick(40, 20, 10))
    knot = np.stack([0.055 * (np.sin(k) + 2 * np.sin(2 * k)) / 2, -0.10 - 0.018 * np.sin(3 * k), 0.055 * (np.cos(k) - 2 * np.cos(2 * k)) / 2], -1)
    rope(a, knot, 0.012, "knot", "RoomVine", smooth=False)
    for s in (-1, 1):
        rope(a, [(s * 0.03, -0.10, -0.06), (s * 0.09, -0.13, -0.16), (s * 0.07, -0.12, -0.30), (s * 0.12, -0.14, -0.42)], 0.007, ("end", s), "RoomVine")
    g = rng("kudzu")
    base = np.stack([g.uniform(-.12, .12, 9), g.uniform(-.15, -.10, 9), g.uniform(-.42, .06, 9)], -1)
    cards(a, base, np.stack([g.uniform(-1, 1, 9), g.uniform(-.6, 0, 9), g.uniform(-.9, .1, 9)], -1), np.tile([0, -1, 0.3], (9, 1)), g.uniform(0.10, 0.16, 9), g.uniform(0.10, 0.15, 9),
          g.integers(2, 4, 9), "RoomBushLeaf", droop=0.2, seg=2, tone=g.uniform(0.3, 0.9, 9))


# Story objects ------------------------------------------------------------------------------------------------------
def _bowl(a, centre, key, over=False, mat="WoodDark", r=0.062):
    P = np.array([(0.032, 0.0), (0.034, 0.012), (0.046, 0.018), (0.060, 0.038), (0.064, 0.058), (0.058, 0.058), (0.052, 0.036), (0.030, 0.020), (0.004, 0.018)]) * (r / 0.062)
    if over:
        P = np.stack([P[:, 0], P[:, 1].max() - P[:, 1]], -1)[::-1]
    lathe(a, P, mat, centre, (24, 12, 7), caps=(True, True), tone=0.5)


def low_table(a, bowls=True):
    """Low table with two bowls turned upside down on it."""
    for k in range(3):
        timber(a, (-0.42, -0.18 + 0.18 * k, 0.24), (0.42, -0.18 + 0.18 * k, 0.24), 0.178, 0.024, "WoodDark", ("top", k), bevel=0.004, wear=0.002)
    for x in (-0.33, 0.33):
        timber(a, (x, -0.22, 0.115), (x, 0.22, 0.115), 0.03, 0.225, "WoodDark", ("leg", x), bevel=0.004)
    if bowls:
        _bowl(a, (-0.12, -0.02, 0.252), 0, True, "LacquerBlack")
        _bowl(a, (0.14, 0.03, 0.252), 1, True, "LacquerBlack", 0.055)
    a.ucx_box((0, 0, 0.125), (0.84, 0.54, 0.25))


def bare_table(a):
    """The same table with nothing on it, for a scene that puts the bowls there itself."""
    low_table(a, False)


def _strokes(a, origin, right, up, out, key, count, size, mat="WoodCharred", depth=0.0016):
    """Brush strokes that look like practised writing but spell nothing. The last one always kicks upwards."""
    g = rng(a.name, "ink", key)
    right, up, out, origin = (np.asarray(v, float) for v in (right, up, out, origin))
    for k in range(count):
        last = k == count - 1
        kind = g.integers(3)
        cx, cy = g.uniform(-.3, .3), 0.42 - 0.84 * (k + 0.5) / count
        d = np.array([1.0, 0.12]) if kind < 2 else np.array([g.uniform(-.25, .25), -1.0])
        l = g.uniform(0.35, 0.7) if kind < 2 else g.uniform(0.25, 0.45)
        if last:
            cx, d, l = -0.10, np.array([0.8, 0.75]), 0.62
        p, q = np.array([cx, cy]) - unit(d) * l / 2, np.array([cx, cy]) + unit(d) * l / 2
        to = lambda v: origin + (right * v[0] + up * v[1]) * size + out * depth
        timber(a, to(p), to(q), size * 0.085, 0.002, mat, (key, "stroke", k), up=out, bevel=0.0005, wear=0, bow=0.01, taper=0.45 if not last else 0.3, seg=1.0, tone=0.1)


def hearth(a):
    """Sunken hearth with its ash raked flat and rows of written marks scratched into it."""
    for k, (x, y, dx, dy) in enumerate(((0, -0.52, 0.58, 0), (0, 0.52, 0.58, 0), (-0.52, 0, 0, 0.46), (0.52, 0, 0, 0.46))):
        timber(a, (x - dx, y - dy, 0.03), (x + dx, y + dy, 0.03), 0.11, 0.10, "WoodDark", ("rim", k), bevel=0.012, wear=0.004)
    n = a.pick(48, 14, 5)
    X, Y = np.meshgrid(np.linspace(-0.47, 0.47, n), np.linspace(-0.47, 0.47, n), indexing="ij")
    flat = np.stack([X, Y, 0 * X], -1)
    H = 0.035 + 0.008 * fbm(flat, 4.0, 3, 2)
    P = np.stack([X, Y, H], -1)
    i, j = np.meshgrid(np.arange(n - 1), np.arange(n - 1), indexing="ij")
    q = np.stack([i * n + j, (i + 1) * n + j, (i + 1) * n + j + 1, i * n + j + 1], -1).reshape(-1, 4)
    a.add(P, q, (np.stack([X, Y], -1) / 0.8).reshape(-1, 2)[q.reshape(-1)], "RoomAsh", tone=0.6)
    if a.detail < 2:
        for r in range(3):
            for c in range(4):
                _strokes(a, (-0.32 + 0.21 * c, -0.27 + 0.27 * r, 0.046), (1, 0, 0), (0, 1, 0), (0, 0, 1), (r, c), 5, 0.19, "WoodCharred", 0.0)
    log(a, (0.30, -0.44, 0.06), (0.44, -0.12, 0.055), 0.010, 0.006, "WoodCharred", "stick", sides=(8, 5, 3))
    lathe(a, [(0.06, 0.045), (0.12, 0.06), (0.15, 0.14), (0.14, 0.22), (0.16, 0.24)], "IronForged", (0.0, 0.30, 0), (20, 10, 6), tone=0.4)


def altar_standing(a):
    """The same offering table put back on its feet, with a bowl and a candle stand that somebody uses again."""
    for k in range(4):
        timber(a, (-0.95, -0.2115 + 0.141 * k, 0.72), (0.95, -0.2115 + 0.141 * k, 0.72), 0.138, 0.05, "LacquerBlack", ("top", k), bevel=0.006, wear=0.004, tone=0.3 + 0.12 * (k % 3))
    for sx in (-1, 1):
        for sy in (-1, 1):
            timber(a, (sx * 0.84, sy * 0.21, 0.70), (sx * 0.86, sy * 0.21, 0.0), 0.06, 0.06, "LacquerBlack", ("leg", sx, sy), up=(0, 1, 0), bevel=0.008, wear=0.003)
    for sy in (-1, 1):
        timber(a, (-0.84, sy * 0.21, 0.63), (0.84, sy * 0.21, 0.63), 0.02, 0.12, "LacquerBlack", ("apron", sy), bevel=0.004)
    lathe(a, [(0.02, 0.0), (0.09, 0.012), (0.13, 0.05), (0.14, 0.09), (0.13, 0.09), (0.08, 0.03), (0.01, 0.02)], "Copper", (-0.12, 0.0, 0.745), tone=0.4)
    lathe(a, [(0.055, 0.0), (0.05, 0.015), (0.012, 0.03), (0.010, 0.20), (0.035, 0.215), (0.012, 0.225)], "Copper", (0.46, 0.02, 0.745), (12, 8, 5), tone=0.35)
    log(a, (0.46, 0.02, 0.95), (0.463, 0.02, 1.04), 0.014, 0.012, "Bone", "candle", sides=(10, 6, 4))
    a.ucx_box((0, 0, 0.37), (1.9, 0.56, 0.75))


def ledger_chest(a):
    """The headman's ledger box, tipped over and forced open: nothing but ash inside, under a fallen charred beam."""
    w, d, h = 0.72, 0.42, 0.40
    M = np.array([[1, 0, 0], [0, 0, -1], [0, 1, 0.0]])          # lying on its back edge
    lift = lambda p: np.asarray(p, float) @ M.T + [0, 0.05, d / 2]
    for k, (c, s) in enumerate((((0, 0, 0.012), (w, d, 0.024)), ((0, -d / 2, h / 2), (w, 0.022, h)), ((0, d / 2, h / 2), (w, 0.022, h)), ((-w / 2, 0, h / 2), (0.022, d, h)), ((w / 2, 0, h / 2), (0.022, d, h)))):
        box(a, lift(c), s, "WoodDark", ("side", k), M, tone=0.4)
    for x in (-0.28, 0.28):
        box(a, lift((x, -d / 2 - 0.013, h / 2)), (0.05, 0.004, h), "IronRust", ("strap", x), M)
    timber(a, (-0.50, -0.62, 0.03), (0.20, -0.72, 0.06), 0.42, 0.024, "WoodDark", "lid", bevel=0.004, wear=0.003)
    for k, (x, y, s) in enumerate(((0.05, -0.36, 0.75), (-0.28, -0.52, 0.45), (0.35, -0.55, 0.40))):
        rock(a, (x, y, 0.0), (s, s * 0.72, 0.16 * s / 0.6), "RoomAsh", ("ash", k), (14, 6, 3), cuts=2, rough=0.12, tone=0.5)
    g = rng("ledger")
    for k in range(a.pick(34, 14, 4)):
        c = np.array([g.uniform(-.5, .6), g.uniform(-.85, -.15), g.uniform(0.02, 0.09)])
        s = g.uniform(0.03, 0.09, 2)
        P = np.array([[c + (turn(g.uniform(0, 6)) @ [(i - .5) * s[0], (j - .5) * s[1], g.uniform(-.01, .02)]) for j in (0, 1)] for i in (0, 1)])
        slab(a, P, 0.0012, np.random.default_rng(k).random((2, 2, 2)) * 0.1, "HempPale" if k % 3 == 0 else "WoodCharred", tone=g.uniform(0, 0.5))
    timber(a, (-1.5, -0.95, 0.10), (1.25, 0.15, 0.62), 0.17, 0.18, "WoodCharred", "beam", bevel=0.02, wear=0.014, bow=0.008, taper=0.85, seg=0.1)
    a.ucx_box((0, 0.05, 0.2), (0.74, 0.44, 0.42))
    a.ucx_beam((-1.5, -0.95, 0.10), (1.25, 0.15, 0.62), 0.10)


def cash_chest(a):
    """Iron-bound money chest. It is still locked."""
    timber(a, (-0.36, 0, 0.21), (0.36, 0, 0.21), 0.40, 0.40, "WoodDark", "body", bevel=0.012, wear=0.002, bow=0, seg=0.4, tone=0.5)
    timber(a, (-0.375, 0, 0.44), (0.375, 0, 0.44), 0.42, 0.06, "WoodDark", "lid", bevel=0.01, wear=0.002, bow=0, seg=0.4, tone=0.6)
    for x in (-0.27, 0.0, 0.27):
        for z, h in ((0.22, 0.42), (0.44, 0.065)):
            box(a, (x, 0, z), (0.05, 0.425 if h > 0.1 else 0.435, h), "IronForged", ("band", x, z))
    box(a, (0, -0.222, 0.37), (0.11, 0.03, 0.13), "IronForged", "lock")
    t = np.linspace(0, math.pi, 9)
    tube(a, np.stack([0.032 * np.cos(t), np.full_like(t, -0.235), 0.43 + 0.035 * np.sin(t)], -1), 0.007, "IronForged", "shackle", a.pick(8, 5, 3))
    a.ground_dirt(0.08, 0.5)
    a.ucx_box((0, 0, 0.235), (0.76, 0.43, 0.47))


def register(a):
    """Temple register of the dead, lying open. A stack of pages has been torn out of the middle: only the stubs stand up."""
    g = rng("register")
    n, m = a.pick((14, 12), (8, 6), (4, 3))
    for s in (-1, 1):
        for layer in range(a.pick(9, 4, 2)):
            u, v = np.meshgrid(np.linspace(0.03, 1, n), np.linspace(-1, 1, m), indexing="ij")
            lift = 0.030 * np.exp(-u * 5) + 0.004 * layer * a.pick(1, 2.2, 5) + (0.03 * (u ** 3) * (v + 1) * 0.5 if layer == a.pick(8, 3, 1) else 0) + 0.002 * noise(np.stack([u * 3, v * 2, 0 * u + layer], -1), 1.0, 4)
            x = s * (0.012 + u * (0.225 - 0.002 * layer))
            P = np.stack([x + g.uniform(-.002, .002), v * 0.16 + g.uniform(-.003, .003), 0.006 + lift], -1)
            sheet(a, P if s > 0 else P[:, ::-1], 0.0022, "HempPale", 0.27, tone=g.uniform(0.5, 0.95))
    for s in (-1, 1):
        for c in range(4 if a.detail < 2 else 0):
            _strokes(a, (s * (0.06 + 0.045 * c), 0.01, 0.050 - 0.0035 * c), (1, 0, 0), (0, 1, 0), (0, 0, 1), (s, c), 6, 0.034 * 1.0, "WoodCharred", 0.0)
    for k in range(a.pick(26, 10, 0)):           # torn stubs along the spine
        x, y = g.uniform(-0.012, 0.012), g.uniform(-0.155, 0.155)
        h, w = g.uniform(0.018, 0.045), g.uniform(0.012, 0.03)
        P = np.array([[[x, y - w, 0.03], [x, y + w, 0.03]], [[x + g.uniform(-.01, .01), y - w * 0.8, 0.03 + h], [x + g.uniform(-.01, .01), y + w * 0.6, 0.03 + h * 0.6]]])
        slab(a, P, 0.0012, np.zeros((2, 2, 2)), "HempPale", tone=0.95)
    timber(a, (-0.245, 0, 0.004), (0.245, 0, 0.004), 0.345, 0.006, "LinenIndigo", "cover", bevel=0.001, wear=0, seg=1)
    for k in range(5):         # loose sheets around it
        c, y = np.array([g.uniform(-.7, .7), g.uniform(-.6, .6), 0.012]), g.uniform(0, 6)
        u, v = np.meshgrid(np.linspace(-1, 1, 5), np.linspace(-1, 1, 5), indexing="ij")
        P = np.stack([u * 0.105, v * 0.15, 0.006 * np.sin(u * 2 + k) + 0.012 * (v ** 2)], -1) @ turn(y).T + c
        sheet(a, P, 0.0015, "HempPale", 0.27, tone=0.8)


def altar_fallen(a):
    """Offering table lying on its side, with a dented brass bowl and a snapped candle stand beside it."""
    M = np.array([[1, 0, 0], [0, 0.17, -0.985], [0, 0.985, 0.17]])
    put = lambda p: np.asarray(p, float) @ M.T + [0, 0, 0.30]
    for k in range(4):
        timber(a, put((-0.95, -0.2115 + 0.141 * k, 0.72)), put((0.95, -0.2115 + 0.141 * k, 0.72)), 0.138, 0.05, "LacquerBlack", ("top", k), up=M @ [0, 0, 1.0], bevel=0.006, wear=0.004, tone=0.3 + 0.12 * (k % 3))
    for x in (-0.62, 0.62):         # what holds the boards together shows on the side that lies open
        timber(a, put((x, -0.27, 0.675)), put((x, 0.27, 0.675)), 0.07, 0.035, "LacquerBlack", ("cleat", x), up=M @ [0, 0, 1.0], bevel=0.005, wear=0.003)
    for sx in (-1, 1):
        for sy in (-1, 1):
            timber(a, put((sx * 0.84, sy * 0.21, 0.70)), put((sx * 0.86, sy * 0.21, 0.0)), 0.06, 0.06, "LacquerBlack", ("leg", sx, sy), up=M @ [0, 1.0, 0], bevel=0.008, wear=0.003)
    for sy in (-1, 1):
        timber(a, put((-0.84, sy * 0.21, 0.60)), put((0.84, sy * 0.21, 0.60)), 0.02, 0.12, "LacquerBlack", ("apron", sy), up=M @ [0, 0, 1.0], bevel=0.004)
    lathe(a, [(0.02, 0.0), (0.09, 0.012), (0.13, 0.05), (0.14, 0.09), (0.13, 0.09), (0.08, 0.03), (0.01, 0.02)], "Copper", (0.55, -0.95, 0.0), tone=0.4)
    log(a, (-0.7, -0.75, 0.02), (-0.25, -1.0, 0.02), 0.016, 0.012, "Copper", "stand")
    a.ucx_box((0, -0.35, 0.29), (1.95, 0.80, 0.58))


def tag_wall(a):
    """Wooden name tags hung in rows on strings from pegs: one for every child nobody wrote down. 2.2 x 1.5 m, on the plane y = 0."""
    g = rng("tags")
    for r in range(5):
        z = 1.62 - 0.31 * r
        rope(a, np.stack([np.linspace(-1.1, 1.1, 9), np.full(9, -0.03), z + 0.018 * np.cos(np.linspace(-math.pi, math.pi, 9) * 2) - 0.01], -1), 0.004, ("string", r), smooth=False)
        for c in range(10):
            if g.random() < (0.05 if r < 3 else 0.3):
                continue
            x, h, w = -0.99 + 0.22 * c + g.uniform(-.02, .02), g.uniform(0.17, 0.215), g.uniform(0.058, 0.075)
            t = g.uniform(-0.09, 0.09)
            up = np.array([math.sin(t), 0, math.cos(t)])
            top = np.array([x, -0.045 + g.uniform(-.006, .006), z - 0.02])
            timber(a, top - up * h, top, w, 0.011, "WoodPale", ("tag", r, c), up=(0, -1, 0), bevel=0.003, wear=0.001, bow=0, seg=0.1, tone=g.uniform(0.3, 0.9))
            if a.detail < 2:
                _strokes(a, top - up * h * 0.52 + [0, -0.0062, 0], (math.cos(t), 0, -math.sin(t)), up, (0, -1, 0), (r, c), 5, h * 0.62, "LacquerBlack", 0.0006)


def water_bowl(a):
    _bowl(a, (0, 0, 0), 0, False, "PlasterAged", 0.085)
    t = np.linspace(0, 2 * math.pi, 20, endpoint=False)
    disc = np.stack([0.074 * np.cos(t), 0.074 * np.sin(t), np.full(20, 0.064)], -1)
    a.add(disc, [tuple(range(20))], disc[:, :2], "RoomStillWater")
    rock(a, (0, 0, -0.03), (0.42, 0.34, 0.07), "Stone", "slab", (8, 5, 3), cuts=8)


def paper_lamp(a):
    """Standing oil lamp with a paper shade, 0.72 m. The light itself is placed by the level."""
    timber(a, (-0.14, 0, 0.02), (0.14, 0, 0.02), 0.28, 0.04, "WoodDark", "foot", bevel=0.006)
    for sx in (-1, 1):
        for sy in (-1, 1):
            timber(a, (sx * 0.11, sy * 0.11, 0.03), (sx * 0.11, sy * 0.11, 0.72), 0.014, 0.014, "LacquerBlack", ("post", sx, sy), bevel=0.002, wear=0.0005)
    for z in (0.22, 0.70):
        for k, (x, y, dx, dy) in enumerate(((0, -.11, .12, 0), (0, .11, .12, 0), (-.11, 0, 0, .12), (.11, 0, 0, .12))):
            timber(a, (x - dx, y - dy, z), (x + dx, y + dy, z), 0.012, 0.014, "LacquerBlack", ("ring", z, k), bevel=0.002, wear=0.0005)
    for k, yaw in enumerate((0, 0.5, 1.0, 1.5)):
        M = turn(yaw * math.pi)
        P = np.array([[M @ [x, -0.104, z] for z in (0.23, 0.69)] for x in (-0.102, 0.102)])
        slab(a, P, 0.001, np.array([[[0, 0], [0, .7]], [[.3, 0], [.3, .7]]]), "RoomLampPaper", tone=0.6)


def peddler_pack(a):
    """The peddler's back frame with its chest, cloth rolls and an account book on top. 1.1 m high."""
    for s in (-1, 1):
        timber(a, (s * 0.20, 0.10, 0.0), (s * 0.19, 0.06, 1.15), 0.035, 0.03, "WoodHandle", ("rail", s), bevel=0.006)
    for z in (0.10, 0.55, 1.05):
        timber(a, (-0.23, 0.09, z), (0.23, 0.09, z), 0.03, 0.03, "WoodHandle", ("rung", z), bevel=0.005)
    timber(a, (-0.23, -0.10, 0.32), (0.23, -0.10, 0.32), 0.32, 0.42, "WoodDark", "box", bevel=0.008, wear=0.002, bow=0, seg=0.3)
    for z in (0.18, 0.32, 0.46):
        box(a, (0, -0.263, z), (0.40, 0.008, 0.11), "WoodGrey", ("drawer", z))
        box(a, (0, -0.270, z), (0.05, 0.012, 0.02), "IronForged", ("pull", z))
    g = rng("pack")
    for k, mat in enumerate(("LinenIndigo", "Linen", "ClothRed", "HempDyed", "HempPale")):
        y, z = -0.20 + 0.115 * (k % 3) + (0.05 if k > 2 else 0), 0.585 + (0.10 if k > 2 else 0)
        log(a, (-0.27, y, z), (0.27, y + g.uniform(-.01, .01), z), 0.055, 0.055, mat, ("roll", k), rough=0.004, bow=0.004)
    for x in (-0.13, 0.13):
        t = np.linspace(0, 2 * math.pi, a.pick(26, 14, 8))
        rope(a, np.stack([np.full_like(t, x), -0.10 + 0.19 * np.cos(t), 0.42 + 0.34 * np.sin(t)], -1), 0.007, ("tie", x), smooth=False)
    timber(a, (-0.06, -0.12, 0.775), (0.12, -0.10, 0.775), 0.13, 0.03, "HempPale", "book", bevel=0.003, wear=0.001, seg=0.1)
    timber(a, (-0.065, -0.12, 0.793), (0.125, -0.10, 0.793), 0.135, 0.004, "LinenIndigo", "cover", bevel=0.001, wear=0)
    a.ucx_box((0, -0.05, 0.42), (0.5, 0.42, 0.84))


def cloth_heap(a):
    """Folded and rolled cloth laid out on a straw mat, 1.6 x 1.0 m."""
    n, m = a.pick((40, 24), (12, 8), (4, 3))
    X, Y = np.meshgrid(np.linspace(-0.85, 0.85, n), np.linspace(-0.55, 0.55, m), indexing="ij")
    sheet(a, np.stack([X, Y, 0.012 + 0.006 * fbm(np.stack([X, Y, 0 * X], -1), 2.0, 2, 3)], -1), 0.012, "ThatchCut", 0.9, tone=0.8)
    g = rng("cloth")
    for k, (mat, x, y, c) in enumerate((("LinenIndigo", -.55, .15, 5), ("Linen", -.1, .2, 7), ("HempDyed", .35, .15, 4), ("ClothRed", -.45, -.25, 3), ("HempPale", .05, -.25, 6), ("Hemp", .5, -.25, 4))):
        for j in range(c):
            timber(a, (x - 0.17, y + g.uniform(-.008, .008), 0.035 + 0.024 * j), (x + 0.17, y + g.uniform(-.008, .008), 0.035 + 0.024 * j), 0.25, 0.021, mat, (k, j), bevel=0.009, wear=0.002, seg=0.06)
    a.ucx_box((0, 0, 0.08), (1.5, 0.9, 0.16))


def bow_dropped(a):
    """A tall bow lying on the ground along +X, with a string that has come off its upper tip, and the last three arrows of the man beside it, stuck in the earth."""
    stave = np.array([(-0.74, 0.10, 0.02), (-0.62, 0.05, 0.022), (-0.40, 0.0, 0.026), (0.0, -0.02, 0.026), (0.36, 0.01, 0.026), (0.76, 0.0, 0.026), (1.12, 0.06, 0.030), (1.36, 0.15, 0.034), (1.47, 0.22, 0.036)])
    tube(a, stave, [0.009, 0.013, 0.015, 0.016, 0.0155, 0.0145, 0.012, 0.009, 0.007], "LacquerBlack", "stave", a.pick(10, 7, 5), tone=0.5, dirt=0.35)
    for k, f in enumerate((0.10, 0.22, 0.31, 0.46, 0.60, 0.74, 0.86)):
        i = f * (len(stave) - 1)
        p, q = stave[int(i)], stave[min(int(i) + 1, len(stave) - 1)]
        lashing(a, p + (q - p) * (i % 1), q - p, 0.0165, 6, 0.0022, ("bind", k))
    lashing(a, (0.02, -0.02, 0.026), (1, 0, 0), 0.0175, 20, 0.0024, "grip")
    rope(a, [(-0.74, 0.10, 0.02), (-0.66, 0.20, 0.008), (-0.42, 0.30, 0.006), (-0.10, 0.24, 0.006), (0.10, 0.34, 0.006), (0.34, 0.46, 0.007), (0.50, 0.36, 0.010), (0.40, 0.26, 0.012), (0.26, 0.36, 0.014), (0.44, 0.52, 0.008), (0.72, 0.50, 0.006)], 0.0034, "string", "Linen")
    for k, (x, y, lean, turn) in enumerate(((0.62, -0.55, 0.10, 0.6), (0.80, -0.50, 0.16, 2.2), (0.99, -0.58, 0.05, 4.0))):       # feathers up
        way = np.array([math.cos(turn) * lean, math.sin(turn) * lean, 1.0])
        way /= np.linalg.norm(way)
        foot = np.array([x, y, -0.06])
        tube(a, np.stack([foot + way * s for s in np.linspace(0, 0.90, 4)]), 0.0050, "BambooPale", ("shaft", k), a.pick(8, 6, 4), tone=0.35)
        for v in range(3):
            t = 2.1 * v + k
            out = np.array([math.cos(t), math.sin(t), 0.0])
            root = foot + way * 0.72
            G = np.stack([np.stack([root + way * u * 0.15, root + way * u * 0.15 + out * (0.006 + 0.016 * math.sin(math.pi * min(1.0, 0.25 + 0.72 * (1 - u))))]) for u in np.linspace(0, 1, a.pick(7, 4, 2))])
            sheet(a, G, 0.001, "Feather", 0.35, tone=0.8)


def awning(a):
    """Travel-stained cloth stretched between bamboo poles, 3.2 x 2.4 m, 2.3 m high at the front."""
    corners = {(-1, -1): 2.35, (1, -1): 2.30, (-1, 1): 1.75, (1, 1): 1.70}
    for (sx, sy), h in corners.items():
        bamboo(a, (sx * 1.55, sy * 1.15, -0.2), (sx * 1.50, sy * 1.12, h + 0.12), 0.026, 0.022, ("pole", sx, sy))
        a.ucx_beam((sx * 1.55, sy * 1.15, 0), (sx * 1.5, sy * 1.12, h), 0.045)
        rope(a, [(sx * 1.52, sy * 1.13, h), (sx * 2.05, sy * 1.6, 0.02)], 0.006, ("guy", sx, sy), smooth=False)
    n = a.pick(36, 14, 5)
    U, V = np.meshgrid(np.linspace(-1, 1, n), np.linspace(-1, 1, n), indexing="ij")
    H = ((1 - U) * (1 - V) * 2.35 + (1 + U) * (1 - V) * 2.30 + (1 - U) * (1 + V) * 1.75 + (1 + U) * (1 + V) * 1.70) / 4
    H = H - 0.22 * (1 - U ** 2) * (1 - V ** 2) + 0.02 * fbm(np.stack([U * 2, V * 2, 0 * U], -1), 1.5, 3, 2)
    pull = 0.05 * (U ** 2) * (V ** 2)
    sheet(a, np.stack([U * (1.45 + pull), V * (1.08 + pull), H], -1), 0.006, "Linen", tone=(0.4 + 0.3 * fbm(np.stack([U, V, 0 * U], -1), 1.0, 2, 6)).reshape(-1).repeat(2).reshape(-1, 2).T.reshape(-1))


# Shrine and temple ---------------------------------------------------------------------------------------------------
def hokora(a):
    """Small roadside shrine on a stone plinth, 1.75 m high, open to -Y, with a rice ball on its shelf."""
    for k, (z, s) in enumerate(((0.12, 1.25), (0.36, 0.98))):
        timber(a, (-s / 2, 0, z), (s / 2, 0, z), s * 0.86, 0.25, "Stone", ("plinth", k), bevel=0.03, wear=0.014, seg=0.08, tone=0.45)
    for sx in (-1, 1):
        for sy in (-1, 1):
            timber(a, (sx * 0.30, sy * 0.24, 0.48), (sx * 0.30, sy * 0.24, 1.22), 0.06, 0.06, "WoodGrey", ("post", sx, sy), bevel=0.006)
    timber(a, (-0.36, 0, 0.53), (0.36, 0, 0.53), 0.60, 0.05, "WoodGrey", "floor", bevel=0.006)
    boards(a, -0.30, 0.30, 0.55, 1.20, 0.245, "back", "WoodGrey", 0.016, 0.12)
    for s in (-1, 1):
        for k in range(4):
            timber(a, (s * 0.305, -0.20 + 0.135 * k, 0.55), (s * 0.305, -0.20 + 0.135 * k, 1.20), 0.13, 0.016, "WoodGrey", ("side", s, k), up=(s, 0, 0), bevel=0.003)
        d = np.array([-s * 0.35, -0.93, 0])       # doors stand open
        for k in range(2):
            p = np.array([s * 0.30, -0.27, 0.56]) + d * (0.07 + 0.13 * k)
            timber(a, p, p + [0, 0, 0.62], 0.125, 0.016, "WoodGrey", ("door", s, k), up=np.array([d[1], -d[0], 0]), bevel=0.003)
        for r in range(4):
            t = 0.10 + 0.17 * r
            timber(a, (-0.62, s * t * 0.92, 1.60 - t * 0.62 + 0.012 * r), (0.62, s * t * 0.92, 1.60 - t * 0.62 + 0.012 * r), 0.21, 0.020, "WoodGrey", ("roof", s, r), up=(0, s * 0.56, 0.83), bevel=0.004, wear=0.003)
    timber(a, (-0.66, 0, 1.635), (0.66, 0, 1.635), 0.13, 0.05, "WoodDark", "ridge", bevel=0.012)
    timber(a, (-0.34, -0.24, 1.21), (0.34, -0.24, 1.21), 0.05, 0.08, "WoodDark", "lintel", bevel=0.006)
    rock(a, (0, 0.05, 0.72), (0.16, 0.14, 0.34), "Stone", "deity", (9, 6, 3), cuts=6, rough=0.03)
    timber(a, (-0.20, -0.16, 0.575), (0.20, -0.16, 0.575), 0.14, 0.04, "WoodPale", "shelf", bevel=0.004)
    rock(a, (0.05, -0.16, 0.632), (0.085, 0.055, 0.075), "RayskinWhite", "riceball", (8, 5, 3), cuts=3, rough=0.02, tone=0.6)
    _bowl(a, (-0.11, -0.16, 0.595), 3, False, "WoodDark", 0.035)
    a.weather_moss(0.9, 2.0, 3)
    a.ground_dirt(0.3, 0.7)
    a.ucx_box((0, 0, 0.25), (1.25, 1.08, 0.5))
    a.ucx_box((0, 0.05, 1.05), (0.72, 0.62, 1.1))


def shimenawa(a):
    """Straw rope with paper strips for a trunk of about 0.85 m radius. The pivot is the trunk's centre at rope height."""
    t = np.linspace(0, 2 * math.pi, a.pick(72, 32, 14))
    sag = 0.05 * np.sin(t) + 0.02 * np.sin(3 * t)
    ring = np.stack([0.90 * np.cos(t), 0.90 * np.sin(t), sag], -1)
    for k in range(3):
        ph = t * 16 + 2 * math.pi * k / 3
        out = np.stack([np.cos(t), np.sin(t), 0 * t], -1)
        rope(a, ring + 0.035 * (np.cos(ph)[:, None] * out + np.sin(ph)[:, None] * np.array([0, 0, 1.0])), 0.042, ("strand", k), "StrawGold", smooth=False)
    for k in range(5):
        s = -math.pi / 2 + (k - 2) * 0.55
        c, r = np.array([0.965 * math.cos(s), 0.965 * math.sin(s), 0.05 * math.sin(s) - 0.05]), np.array([-math.sin(s), math.cos(s), 0])
        o = np.array([math.cos(s), math.sin(s), 0])
        for j in range(4):
            P = np.array([[c + r * (0.045 * (j % 2) - 0.045 + 0.075 * i) + o * 0.01 * j + [0, 0, -0.085 * j - 0.10 * q] for q in (0, 1)] for i in (0, 1)])
            slab(a, P, 0.0015, np.zeros((2, 2, 2)), "HempPale", tone=0.95)


def temple_hall(mat, key, burnt):
    """Ruined main hall, five bays by four on a low stone platform that can be walked on. The front faces -Y."""
    nx, ny, H = 5, 4, 3.3
    W, D = nx * KEN, ny * KEN

    def make(a):
        g = rng(key, "hall")
        P = 0.24         # platform height: one step
        for k in range(6):
            for s in (-1, 1):
                x0, x1 = -W / 2 - 0.9 + (W + 1.8) * k / 6, -W / 2 - 0.9 + (W + 1.8) * (k + 1) / 6
                timber(a, (x0, s * (D / 2 + 0.75), P / 2 - 0.02), (x1, s * (D / 2 + 0.75), P / 2 - 0.02), 0.34, P + 0.04, "Stone", ("kerb", s, k), bevel=0.025, wear=0.012, seg=0.1)
        for k in range(5):
            for s in (-1, 1):
                y0, y1 = -D / 2 - 0.7 + (D + 1.4) * k / 5, -D / 2 - 0.7 + (D + 1.4) * (k + 1) / 5
                timber(a, (s * (W / 2 + 0.80), y0, P / 2 - 0.02), (s * (W / 2 + 0.80), y1, P / 2 - 0.02), 0.34, P + 0.04, "Stone", ("kerbx", s, k), bevel=0.025, wear=0.012, seg=0.1)
        n, m = a.pick((70, 56), (24, 20), (8, 7))
        X, Y = np.meshgrid(np.linspace(-W / 2 - 0.72, W / 2 + 0.72, n), np.linspace(-D / 2 - 0.66, D / 2 + 0.66, m), indexing="ij")
        flat = np.stack([X, Y, 0 * X], -1)
        F = np.stack([X, Y, P - 0.01 + 0.018 * fbm(flat, 1.4, 3, 3)], -1)
        i, j = np.meshgrid(np.arange(n - 1), np.arange(m - 1), indexing="ij")
        q = np.stack([i * m + j, (i + 1) * m + j, (i + 1) * m + j + 1, i * m + j + 1], -1).reshape(-1, 4)
        floor = "GroundBurnt" if burnt else "PaddySoil"
        a.add(F, q, (np.stack([X, Y], -1) / TILES[floor]).reshape(-1, 2)[q.reshape(-1)], floor)
        a.ucx_box((0, 0, P / 2 - 0.05), (W + 1.94, D + 1.84, P + 0.08))
        tops = {}
        for ix in range(nx + 1):
            for iy in range(ny + 1):
                inner = 0 < ix < nx and 0 < iy < ny
                if inner and not (ix in (1, 4) and iy in (1, 3)):
                    continue
                if (ix, iy) in ((2, 0), (3, 0)) or (inner and burnt and ix == 4 and iy == 1):
                    continue
                x, y = -W / 2 + KEN * ix, -D / 2 + KEN * iy
                keep = 1.0 if (iy >= 2 or not burnt) and g.random() > 0.22 else g.uniform(0.25, 0.8)
                top = P + H * keep
                tops[ix, iy] = top
                r0 = 0.145 if inner else 0.125
                rock(a, (x, y, P), (0.5, 0.48, 0.20), "Stone", ("pad", ix, iy), (8, 4, 2))
                log(a, (x, y, P + 0.05), (x + g.uniform(-.04, .04) * keep, y + g.uniform(-.04, .04), top), r0, r0 * (0.6 if keep < 1 and burnt else 0.95), mat, ("post", ix, iy), rough=0.012 if burnt else 0.006, seg=0.16, sides=(16, 9, 6))
                a.ucx_beam((x, y, 0), (x, y, top), r0 * 1.05)
        whole = lambda c: tops.get(c, 0) > P + H * 0.98
        for (ix, iy), top in tops.items():
            for d in ((1, 0), (0, 1)):
                c = (ix + d[0], iy + d[1])
                if whole((ix, iy)) and whole(c):
                    p = np.array([-W / 2 + KEN * ix, -D / 2 + KEN * iy, P + H + 0.10])
                    timber(a, p, p + np.array([d[0], d[1], 0]) * KEN, 0.20, 0.24, mat, ("beam", ix, iy, d), bevel=0.016, wear=0.012, seg=0.16)
                    timber(a, p - [0, 0, 0.62], p - [0, 0, 0.62] + np.array([d[0], d[1], 0]) * KEN, 0.08, 0.15, mat, ("tie", ix, iy, d), bevel=0.01, wear=0.008, seg=0.2)
        # What is left of the roof: rafters over the back half, ridge posts and a broken ridge.
        ridge = P + H + 2.55
        for ix in range(nx + 1):
            x = -W / 2 + KEN * ix
            if ix in (1, 2, 4, 5) or not burnt:
                timber(a, (x, 0.0, P + H + 0.15), (x + g.uniform(-.08, .08), 0.05, ridge), 0.15, 0.15, mat, ("king", ix), bevel=0.014, wear=0.01, seg=0.2)
        for k, (x0, x1) in enumerate(((-W / 2 - 0.3, -W / 2 + 2.3 * KEN), (W / 2 - 1.15 * KEN, W / 2 + 0.4)) if burnt else ((-W / 2 - 0.5, W / 2 + 0.5),)):
            timber(a, (x0, 0.05, ridge + 0.05), (x1, 0.05, ridge + (0.05 if k else -0.03)), 0.18, 0.20, mat, ("ridge", k), bevel=0.016, wear=0.012, seg=0.2)
        slope = 2.5 / (D / 2)
        for s in (-1, 1):
            for k in range(23):
                x = -W / 2 - 0.35 + (W + 0.7) * k / 22
                gone = 0.72 if (burnt and s < 0) else (0.30 if burnt else 0.12)
                f = 1.0 if g.random() > gone else g.uniform(0.1, 0.55)
                if burnt and -W / 2 + 2.4 * KEN < x < W / 2 - 1.2 * KEN:
                    f = min(f, 0.0)
                if f < 0.12:
                    continue
                reach = (D / 2 + 1.05) * f
                timber(a, (x, 0.05, ridge + 0.12), (x + g.uniform(-.03, .03), 0.05 + s * reach, ridge + 0.12 - slope * reach), 0.075, 0.09, mat, ("rafter", s, k), bevel=0.008, wear=0.008, taper=0.8, seg=0.25)
            for r in range(9):          # boards and shingles that still hang on
                for k in range(22):
                    x = -W / 2 - 0.3 + (W + 0.6) * (k + 0.5) / 22
                    if burnt and (s < 0 or -W / 2 + 2.3 * KEN < x < W / 2 - 1.1 * KEN):
                        continue
                    hole = noise(np.array([x * 0.33, r * 0.45, s * 3.0 + (7 if burnt else 1)]), 1.0, 5)
                    if hole < (0.10 if burnt else -0.12):
                        continue
                    y = 0.25 + 0.50 * r
                    c = np.array([x, 0.05 + s * y, ridge + 0.21 - slope * y + 0.012 * r])
                    ang = math.atan(slope)
                    M = np.array([[0, 1, 0], [s * math.cos(ang), 0, s * math.sin(ang)], [-math.sin(ang), 0, math.cos(ang)]])
                    box(a, c, (0.60, (W + 0.6) / 22 - 0.01, 0.022), mat, ("board", s, r, k), M, tone=g.uniform(0, 0.8))
        for k in range(nx):              # back wall
            if burnt and k in (1, 2):
                continue
            x = -W / 2 + KEN * k
            top = P + (2.5 if k % 2 else 1.7)
            boards(a, x + 0.12, x + KEN - 0.12, P, top, D / 2 + 0.02, ("wall", k), mat, 0.03, 0.2)
            a.ucx_box((x + KEN / 2, D / 2, P + 1.0), (KEN, 0.12, 2.0))
        for k in range(a.pick(40, 14, 4)):       # fallen pieces, kept near the back so that the floor stays usable
            c, t, l = np.array([g.uniform(-W / 2, W / 2), D / 2 - abs(g.normal(0, 0.55)) - 0.15, P + g.uniform(0.02, 0.12)]), g.uniform(0, math.pi), g.uniform(0.3, 1.3)
            timber(a, c, c + l * np.array([math.cos(t), 0.4 * math.sin(t), g.uniform(-.03, .10)]), 0.07, 0.05, mat, ("bit", k), bevel=0.01, wear=0.01, taper=0.7, seg=0.3)
        a.ground_dirt(0.5, 0.6)
        if not burnt:
            a.weather_moss(0.95, 0.9, 6)
    return make


KIT = {
    "SM_RoomStoneWall_A": (stone_wall, "left end on the ground, runs along +X"),
    "SM_RoomCliff_A": (cliff((7.0, 4.2, 6.0), "a"), "centre on the ground"),
    "SM_RoomCliff_B": (cliff((5.0, 3.6, 3.6), "b"), "centre on the ground"),
    "SM_RoomCliff_C": (cliff((9.0, 4.6, 8.5), "c"), "centre on the ground"),
    "SM_RoomStoneBlock_A": (stone_block((1.25, 0.72, 0.62), "a"), "centre on the ground"),
    "SM_RoomStoneBlock_B": (stone_block((0.82, 0.62, 0.50), "b"), "centre on the ground"),
    "SM_RoomStoneBlock_C": (stone_block((2.1, 1.35, 1.30), "c"), "centre on the ground"),
    "SM_RoomGravestone_A": (gravestone, "centre on the ground, faces -Y"),
    "SM_RoomLantern_A": (stone_lantern, "centre on the ground"),
    "SM_RoomCairns_A": (cairns, "tallest tower on the ground"),
    "SM_RoomCart_A": (cart, "under the axle on the ground, shafts to +X"),
    "SM_RoomCageCart_A": (cage_cart, "under the axle on the ground, shafts to +X, broken side to -Y"),
    "SM_RoomSandalBundle_A": (sandal_bundle, "centre on the ground"),
    "SM_RoomSandalsSmall_A": (sandals_small, "centre on the ground"),
    "SM_RoomSandalLost_A": (sandal_lost, "centre on the ground"),
    "SM_RoomArrow_A": (arrow, "tip, flying to +X"),
    "SM_RoomKudzuKnot_A": (kudzu_knot, "axis of the post at knot height, knot to -Y"),
    "SM_RoomLowTable_A": (low_table, "centre on the floor"),
    "SM_RoomLowTable_B": (bare_table, "as A without the bowls; its top is at 0.252 m"),
    "SM_RoomHearth_A": (hearth, "centre on the floor"),
    "SM_RoomLedgerChest_A": (ledger_chest, "centre on the ground, open side to -Y"),
    "SM_RoomCashChest_A": (cash_chest, "centre on the ground, lock to -Y"),
    "SM_RoomRegister_A": (register, "centre on the floor"),
    "SM_RoomAltar_A": (altar_fallen, "centre on the floor"),
    "SM_RoomAltar_B": (altar_standing, "centre on the ground"),
    "SM_RoomTagWall_A": (tag_wall, "middle of the wall line on the floor, tags face -Y"),
    "SM_RoomWaterBowl_A": (water_bowl, "centre on the ground"),
    "SM_RoomLamp_A": (paper_lamp, "centre on the floor"),
    "SM_RoomPeddlerPack_A": (peddler_pack, "centre on the ground, drawers to -Y"),
    "SM_RoomClothHeap_A": (cloth_heap, "centre on the ground"),
    "SM_RoomBowDropped_A": (bow_dropped, "middle on the ground, upper end to +X, arrows to -Y"),
    "SM_RoomAwning_A": (awning, "centre on the ground, high side to -Y"),
    "SM_RoomShrine_A": (hokora, "centre on the ground, open to -Y"),
    "SM_RoomShimenawa_A": (shimenawa, "trunk axis at rope height"),
    "SM_RoomTempleBurnt_A": (temple_hall("WoodCharred", "burnt", True), "centre on the ground, front to -Y"),
    "SM_RoomTempleOld_A": (temple_hall("WoodGrey", "old", False), "centre on the ground, front to -Y"),
}
