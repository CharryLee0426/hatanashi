"""What the people of the white castle work with, besides stone and lime: the pan in which saltpetre is boiled and the black earth it comes from, lime spilt over a road
with the prints of those who walked through it, paper that was to be burnt, bare flag poles, and what an army's quartermaster hangs up.

See build_room_kit.py; the tools are those of room_kit_lime.py and room_kit_village.py. The writing on the three waste pages is real: 太, 玉 and 代, drawn here stroke by
stroke, each three times one below the other, and the last one without its dot. All other writing only looks like it."""
import math

import numpy as np

import hata_mesh
from assets_camp import ledger_book
from hata_mesh import bamboo, blades, catmull, fbm, grain_uv, noise, quad_uv, rng, slab, smoothstep, tube, unit
from room_kit_lime import _hank, _throat, block, crisp, dust, heap, log, lump, moved, ribbon, rubble, shade, timber, turned
from room_kit_village import _sandal, _strokes, lathe

FULL = 2 * math.pi
hata_mesh.LAYOUT.update({"RoomWorksPaper": "Linen", "RoomWorksInk": "WoodCharred", "RoomWorksDaub": "MudWall", "RoomWorksMilk": "Lacquer"})          # kits/works.materials.json


# Saltpetre ---------------------------------------------------------------------------------------------------------------
def cauldron(a):
    """A wide iron pan on a hearth of clay and stones, 1.0 m high: the lye is boiled down in it. The mouth of the fire is towards -Y."""
    crisp(a, 40)
    R, H, W, M = 0.74, 0.66, 0.44, 0.40          # radius and height of the hearth, width and height of its mouth
    t, z = np.linspace(0, FULL, 57), np.linspace(-0.12, H, 11)
    T, Q = np.meshgrid(t, z, indexing="ij")
    out = R * (1.06 - 0.12 * np.clip(Q / H, 0, 1) ** 1.5)
    P = np.stack([out * np.cos(T), out * np.sin(T), Q], -1)
    P[..., :2] *= (1 + 0.05 * fbm(P, 2.4, 3, 4) + 0.015 * noise(P, 9.0, 7))[..., None]
    hole = lambda C: ~((C[:, 1] < 0) & (np.abs(C[:, 0]) < W / 2 + 0.03) & (C[:, 2] < M + 0.03))
    before = len(a.V)
    ribbon(a, P, "RoomWorksDaub", tone=np.clip(0.52 + 0.3 * fbm(P, 3.0, 2, 9), 0, 1), keep=hole)
    shade(a, before, lambda V: 1 - 0.85 * smoothstep(0.5, 0.05, np.hypot(V[:, 0] * 0.8, (V[:, 1] + R) * 0.8)) * smoothstep(0.15, 0.5, V[:, 2]) - 0.35 * smoothstep(H - 0.12, H, V[:, 2]))
    rim = np.stack([np.stack([r * np.cos(t), r * np.sin(t), np.full_like(t, h) + 0.01 * noise(np.stack([np.cos(t), np.sin(t), 0 * t], -1), 3.0, 2)], -1) for r, h in ((R * 0.955, H - 0.005), (R * 0.86, H + 0.035), (0.55, H + 0.03))], 1)
    ribbon(a, rim, "RoomWorksDaub", tone=0.2)
    y = -R * 1.02
    for s in (-1, 1):
        block(a, (s * (W / 2 + 0.06), y + 0.06, M / 2 - 0.03), (0.17, 0.30, M + 0.06), "LimeRockBurnt", ("jamb", s), 6, tone=0.35)
    block(a, (0.0, y + 0.05, M + 0.07), (W + 0.36, 0.30, 0.15), "LimeRockBurnt", "lintel", 7, tone=0.25, matrix=turned(0.02, 0.02))
    _throat(a, y + 0.02, y + 0.72, W, M, "fire")
    # The pan: a thick rim, crusted white where it boiled over, and the grey lye just below it.
    lathe(a, [(0.52, H - 0.03), (0.63, H + 0.10), (0.68, H + 0.24), (0.715, H + 0.255), (0.70, H + 0.275), (0.655, H + 0.27), (0.62, H + 0.17)], "IronForged", sides=(44, 14, 8), rough=0.004, caps=(True, False), tone=0.3)
    u = np.linspace(0, FULL, 41)
    pool = np.stack([np.stack([r * np.cos(u), r * np.sin(u), np.full_like(u, H + 0.185) + 0.006 * noise(np.stack([r * np.cos(u), r * np.sin(u), 0 * u], -1), 14.0, 3)], -1) for r in (0.645, 0.45, 0.25, 0.06)], 1)
    ribbon(a, pool, "RoomStillWater", tone=0.5, lid=False)
    g = rng(a.name, "scum")
    for k in range(150):                        # foam and crystals along the edge, drifting to one side
        q, r = g.normal(1.2, 1.5), 0.635 - abs(g.normal(0, 0.07 if k % 5 else 0.25))
        if r > 0.05:
            lump(a, (r * math.cos(q), r * math.sin(q), H + 0.180), g.uniform(0.018, 0.055), "LimeWhite", ("scum", k), 2, 0.6)
    a_, b_ = np.array([-0.62, 0.05, H + 0.31]), np.array([0.98, 0.30, H + 0.42])
    log(a, a_, b_, 0.021, 0.018, "LimeWood", "paddle", sides=(9, 6, 4))
    timber(a, a_ + [0.02, 0, -0.01], a_ + [0.30, 0.045, 0.02], 0.13, 0.022, "LimeWood", "blade", bevel=0.005)
    for k, (x, y0, r) in enumerate(((0.62, -0.78, 0.3), (0.86, -0.66, -0.2), (0.70, -0.95, 0.9))):
        log(a, (x - 0.28 * math.cos(r), y0 - 0.28 * math.sin(r), 0.05), (x + 0.28 * math.cos(r), y0 + 0.28 * math.sin(r), 0.055), 0.045, 0.040, "BarkCedar", ("wood", k), sides=(10, 6, 4), end="WoodPale")
    dust(a, 0.35, 0.4, 0.25, 0.25)
    a.ucx_hull([(r * math.cos(q), r * math.sin(q), h) for h, r in ((0, 0.80), (H + 0.27, 0.72)) for q in np.linspace(0, FULL, 12, endpoint=False)])


def soil(a):
    """Black earth from below kitchen floors, heaped up to be leached: straw, a broken bowl, a piece of a hearth stone and the scraper still in it."""
    crisp(a, 45)
    top = heap(a, (0, 0, 0), 0.95, 0.78, 0.66, "LimeEarth", "earth", 11, 34, 1.15, tone=0.24)
    g = rng(a.name)
    xy = g.uniform(-1, 1, (90, 2)) * [1.0, 0.85]
    xy = xy[np.hypot(xy[:, 0], xy[:, 1] / 0.85) < 1.05]
    P = np.stack([xy[:, 0], xy[:, 1], np.maximum(top(xy[:, 0], xy[:, 1]), 0.0) - 0.004], -1)
    rubble(a, P, g.uniform(0.03, 0.13, len(P)), "LimeEarth", "clods", 2, 0.3, (0.12, 0.4))
    n = 130
    q = g.uniform(-0.85, 0.85, (n, 2)) * [1.0, 0.8]
    blades(a, np.stack([q[:, 0], q[:, 1], np.maximum(top(q[:, 0], q[:, 1]), 0) + 0.012], -1), np.stack([g.normal(0, 1, n), g.normal(0, 1, n), g.uniform(-.12, .18, n)], -1), g.uniform(0.10, 0.28, n), 0.006, "StrawGold", "straw", droop=0.12)
    block(a, (0.60, -0.34, 0.14), (0.34, 0.22, 0.13), "LimeRockBurnt", "stone", 6, matrix=turned(0.5, 0.25, 0.1), tone=0.2)
    lathe(a, [(0.03, 0.0), (0.05, 0.012), (0.078, 0.05), (0.072, 0.052), (0.045, 0.018)], "ClayBaked", (-0.50, -0.44, 0.15), (18, 8, 6), tone=0.6)
    foot = np.array([0.10, 0.12, 0.50])
    log(a, foot, foot + [0.62, 0.50, 0.72], 0.018, 0.016, "LimeWood", "scraper", sides=(9, 6, 4))
    timber(a, foot + [-0.13, 0.10, -0.03], foot + [0.13, -0.10, -0.01], 0.02, 0.13, "LimeWood", "board", bevel=0.004)
    a.ucx_hull([(x * r, y * r, z) for r, z in ((0.95, 0.0), (0.35, 0.58)) for x, y in ((1, 0), (0.7, 0.6), (0, 0.8), (-0.7, 0.6), (-1, 0), (-0.7, -0.6), (0, -0.8), (0.7, -0.6))])


# Spilt lime ----------------------------------------------------------------------------------------------------------------
POOL = (0.30, 0.02, 0.50, 0.36)                 # the puddle that was there first: middle and half axes. The room paints the ground below it wet
# A bare left foot in parts of its length from the heel on, the left side positive: half width and middle of the sole, then the toes with their size.
SOLE = np.array([(0.0, 0.0, 0.0), (0.03, 0.075, 0.0), (0.10, 0.118, 0.0), (0.26, 0.110, 0.014), (0.44, 0.104, 0.034), (0.60, 0.158, 0.020), (0.70, 0.184, 0.004), (0.78, 0.160, -0.006), (0.83, 0.0, -0.015)])
TOES = ((0.925, -0.115, 0.068), (0.970, -0.018, 0.046), (0.940, 0.058, 0.042), (0.892, 0.120, 0.040), (0.830, 0.172, 0.038))
# The sole of a straw sandal, the same way.
SANDAL = np.array([(0.0, 0.0, 0.0), (0.03, 0.105, 0.0), (0.12, 0.150, 0.0), (0.42, 0.150, 0.008), (0.68, 0.190, 0.0), (0.86, 0.178, -0.012), (0.96, 0.110, -0.020), (1.0, 0.0, -0.020)])


def _sole(u, v, shape, toes=()):
    """How far inside the print a place is, in parts of its length; below 0 it lies outside."""
    end = shape[-1, 0]
    deep = np.minimum(np.interp(u, shape[:, 0], shape[:, 1]) - np.abs(v - np.interp(u, shape[:, 0], shape[:, 2])), 1.4 * np.minimum(u, end - u))
    for x, y, r in toes:
        deep = np.maximum(deep, r - np.hypot(u - x, v - y))
    return deep


def _steps(way, stride, width, key, first=0):
    """Feet (x, y, yaw, side) along a way; side is 1 for the left one."""
    way = catmull(np.asarray(way, float), 12)
    run = np.r_[0, np.cumsum(np.linalg.norm(np.diff(way, axis=0), axis=1))]
    g, out = rng("steps", key), []
    for k, s in enumerate(np.arange(0.1, run[-1], stride)):
        s += g.uniform(-0.04, 0.04) * stride
        p = np.array([np.interp(s, run, way[:, 0]), np.interp(s, run, way[:, 1])])
        q = np.array([np.interp(s + 0.05, run, way[:, 0]), np.interp(s + 0.05, run, way[:, 1])])
        d = unit(q - p)
        side = 1 if (k + first) % 2 else -1
        out.append((*(p + side * width / 2 * np.array([-d[1], d[0]])), math.atan2(d[1], d[0]) + side * g.uniform(0.05, 0.15), side))
    return out


def spill(a):
    """Quicklime that ran out of a cart, 5.6 m along X and 3.2 m across, over a road with a puddle in it. Men in straw sandals have gone round the puddle on both sides, long
    ago: wide shallow dents. One pair of small bare feet came last, straight along the middle: every toe is there, two steps stand in the water, and behind it they are full of mud."""
    crisp(a, 60)
    g = rng(a.name)
    x, y = np.arange(-2.85, 2.86, 0.029), np.arange(-1.65, 1.66, 0.029)
    X, Y = np.meshgrid(x, y, indexing="ij")
    P = np.stack([X, Y, 0 * X], -1)
    cloud = fbm(P, 0.75, 3, 5)
    edge = np.hypot(X / 2.75, Y / 1.50) + 0.30 * cloud * smoothstep(0.1, 0.8, np.abs(Y)) + 0.05 * noise(P, 6.0, 3)
    thick = 0.024 * smoothstep(1.0, 0.72, edge) + 0.030 * smoothstep(0.75, 0.1, np.hypot((X + 1.75) / 1.0, (Y - 0.75) / 0.6) + 0.2 * cloud)
    flecks = smoothstep(0.34, 0.60, noise(P, 11.0, 8)) * smoothstep(1.35, 0.95, edge) * 0.012
    H = np.maximum(thick * (0.80 + 0.35 * fbm(P, 4.5, 3, 11)), flecks)
    wet = np.hypot((X - POOL[0]) / POOL[2], (Y - POOL[1]) / POOL[3]) + 0.12 * noise(P, 1.6, 21) + 0.07 * noise(P, 5.0, 22) + 0.035 * noise(P, 14.0, 23)
    H *= smoothstep(0.92, 1.42, wet)
    F = np.stack([X, Y, np.full_like(X, 0.005)], -1)         # water with lime in it: flat, and its rim lies under the lime that rises from it
    I, J = np.meshgrid(np.arange(len(x) - 1), np.arange(len(y) - 1), indexing="ij")
    cells = np.stack([I * len(y) + J, (I + 1) * len(y) + J, (I + 1) * len(y) + J + 1, I * len(y) + J + 1], -1).reshape(-1, 4)
    f = cells[wet.reshape(-1)[cells].max(1) < 1.30]
    use, back = np.unique(f, return_inverse=True)
    f, F = back.reshape(f.shape), F.reshape(-1, 3)[use]
    a.add(F, f, F[f.reshape(-1), :2] / 2.0, "RoomWorksMilk", tone=0.5)

    lime = H.copy()

    def level(px, py):
        """The lime before anybody stepped on it."""
        i, j = np.clip((px - x[0]) / 0.029, 0, len(x) - 1.001), np.clip((py - y[0]) / 0.029, 0, len(y) - 1.001)
        n, m = i.astype(int), j.astype(int)
        i, j = i - n, j - m
        return (lime[n, m] * (1 - j) + lime[n, m + 1] * j) * (1 - i) + (lime[n + 1, m] * (1 - j) + lime[n + 1, m + 1] * j) * i

    mud = 0.45 * smoothstep(1.62, 1.25, wet)                  # how brown the lime is
    tint = lambda V: np.clip(0.62 + 0.25 * fbm(V * [1, 1, 0], 2.6, 2, 6), 0.05, 1)

    def foot(px, py, yaw, side, size, shape, toes, fine, rim, deep, slope, look, tone, brown, water=False):
        """One print as a piece of its own, much finer than the lime around it, which is cut away below it. Its border dives under the lime.
        The wall of the print is lime and only its flat floor has the other look: on a steep wall the border between the two would be a saw."""
        nonlocal H, mud
        c, s = math.cos(yaw), math.sin(yaw)
        u, v = ((X - px) * c + (Y - py) * s) / size + 0.5, (-(X - px) * s + (Y - py) * c) / size * side
        near = _sole(u, v, shape, toes) * size
        H = H * (1 - smoothstep(-0.036, -0.022, near))
        mud = np.maximum(mud, brown * smoothstep(-0.085, -0.02, near))
        U, W = np.meshgrid(np.arange(-0.5 * size - 0.068, 0.5 * size + 0.069, fine), np.arange(-0.20 * size - 0.068, 0.20 * size + 0.069, fine), indexing="ij")
        far = _sole(U / size + 0.5, W / size * side, shape, toes) * size
        QX, QY = px + U * c - W * s, py + U * s + W * c
        Q = np.stack([QX, QY, 0 * QX], -1)
        far = far + 0.0030 * noise(Q, 34.0, 4) + (0.0 if toes else 0.006 * noise(Q, 13.0, 9))
        top = np.full_like(QX, 0.005) if water else np.maximum(level(QX, QY), 0.004)
        ridge = rim * np.exp(-((far + 0.011) / 0.009) ** 2) * (0.75 + 0.6 * noise(Q, 17.0, 2)) * smoothstep(0.004, 0.012, top)
        inside = smoothstep(-slope, 0.0, far)
        floor = np.maximum(top - deep, 0.0028)
        Z = (top + ridge) * (1 - inside) + (floor + 0.0012 * noise(Q, 26.0, 6)) * inside - 0.016 * smoothstep(-0.052, -0.064, far) - 0.0015 * smoothstep(-0.020, -0.034, far)
        if water:                                             # the foot has stirred up the mud: a dark cloud in its shape, just above the milk
            Z = np.full_like(QX, 0.0062)
        V, m = np.stack([QX, QY, Z], -1).reshape(-1, 3), QX.shape[1]
        i, j = np.meshgrid(np.arange(QX.shape[0] - 1), np.arange(m - 1), indexing="ij")
        q = np.stack([i * m + j, (i + 1) * m + j, (i + 1) * m + j + 1, i * m + j + 1], -1).reshape(-1, 4)
        q = q[far.reshape(-1)[q].max(1) > -0.065]
        low = far.reshape(-1)[q].min(1) > (0.0 if water else -0.0015)
        dry = top.reshape(-1)[q].min(1) > 0.0045                # over the milk nothing but the sole shows
        for mat, chosen in ((look, low), ("LimeWhite", ~low & dry & (not water))):
            if chosen.any():
                use, back = np.unique(q[chosen], return_inverse=True)
                w, r = V[use], back.reshape(-1, 4)
                a.add(w, r, w[r.reshape(-1), :2] / 2.0, mat, tone=tint(w) if mat == "LimeWhite" else np.clip(tone + 0.25 * noise(w, 20.0, 3), 0.02, 1),
                      dirt=brown * smoothstep(-0.06, -0.004, far.reshape(-1)[use]) if mat == "LimeWhite" else 0.0)

    ways = (([(-2.7, 0.66), (-1.5, 0.64), (-0.6, 0.86), (0.3, 1.00), (1.2, 0.84), (2.0, 0.68), (2.7, 0.66)], 0.64, 0), ([(-2.7, 1.06), (-1.3, 0.98), (0.2, 1.32), (1.5, 1.16), (2.6, 0.98)], 0.68, 1),
            ([(-2.7, -0.70), (-1.4, -0.66), (-0.5, -0.86), (0.35, -0.98), (1.3, -0.82), (2.1, -0.68), (2.7, -0.66)], 0.66, 1))
    for number, (way, stride, first) in enumerate(ways):
        for k, (px, py, yaw, side) in enumerate(_steps(way, stride, 0.17, number, first)):
            if level(np.array([px]), np.array([py]))[0] > 0.006:
                foot(px, py, yaw, side, g.uniform(0.27, 0.295), SANDAL, (), 0.0075, 0.003, 0.009, 0.016, "LimeClay", g.uniform(0.35, 0.6), 0.10)
    for k in range(-8, 5):                                    # the seventh and the eighth stand in the water, the ninth climbs out
        px, side = 0.98 + 0.42 * k + g.uniform(-0.012, 0.012), 1 if k % 2 else -1
        after = max(0.0, 0.62 - 0.13 * k) if k >= 0 else 0.0
        foot(px, POOL[1] + side * 0.052 + g.uniform(-0.008, 0.008), side * g.uniform(0.04, 0.12), side, 0.188, SOLE, TOES, 0.0036, 0.0035, 0.0075, 0.0055, "LimeEarth", 0.10 if k >= 0 else 0.30, after or 0.12, water=k in (-1, -2))

    P = np.stack([X, Y, H - 0.004], -1)
    V = P.reshape(-1, 3)
    q = cells[V[cells][:, :, 2].max(1) > 0.0015]              # what lies under the ground is left out
    use, back = np.unique(q, return_inverse=True)
    V, q, brown = V[use], back.reshape(q.shape), mud.reshape(-1)[use]
    smooth_rim(V, q)
    a.add(V, q, V[q.reshape(-1), :2] / 2.0, "LimeWhite", tone=tint(V), dirt=brown)
    for k in range(48):                                       # and what splashed out of it when somebody stepped in without looking
        px, py = POOL[0] + 0.42 + abs(g.normal(0, 0.42)), POOL[1] + g.normal(0, 0.16) * (1 + 0.5 * k % 2)
        if wet[int((px - x[0]) / 0.029), int((py - y[0]) / 0.029)] < 1.3 or px > 2.4:
            continue
        size, t = g.uniform(0.004, 0.015), np.linspace(0, FULL, 9)[:-1]
        way = math.atan2(py - POOL[1], px - POOL[0] + 0.25)
        ring = np.stack([size * g.uniform(1.0, 2.2) * np.cos(t), size * np.sin(t), 0 * t], -1) @ turned(way).T + [px, py, 0]
        ring[:, 2] = level(ring[:, 0], ring[:, 1]) - 0.004 + 0.0022
        a.add(ring, [tuple(range(8))], ring[:, :2] / 2.0, "LimeEarth", tone=0.24)
    n = 70
    c = np.stack([g.uniform(-2.6, 0.2, n), g.normal(0.35, 0.60, n), np.full(n, 0.01)], -1)
    c = c[(np.hypot((c[:, 0] - POOL[0]) / POOL[2], (c[:, 1] - POOL[1]) / POOL[3]) > 1.15) & (np.abs(c[:, 1] - POOL[1]) > 0.24)]
    rubble(a, c, g.uniform(0.02, 0.11, len(c)), "LimeWhite", "lumps", 2, 0.3, (0.6, 0.95))


def cart_down(a):
    """A lime cart on its side, the open bed towards -Y, 1.7 m high and with one wheel in the air. What it carried has run out in front of it."""
    from room_kit_lime import rename
    from room_kit_village import _cart_bed
    crisp(a, 40)
    _cart_bed(a)
    a.ucx = []
    rename(a, {"WoodGrey": "LimeWood", "WoodDark": "LimeWoodDark"})
    for s in (-1, 1):
        for k, z in enumerate((0.985, 1.165)):
            if (s, k) != (1, 1):                                   # one board has sprung off and lies in the road
                timber(a, (-1.32, s * 0.585, z), (1.32, s * 0.585, z), 0.026, 0.168, "LimeWood", ("side", s, k), bevel=0.005, wear=0.004, bow=0.002)
            timber(a, (s * 1.29, -0.57, z), (s * 1.29, 0.57, z), 0.026, 0.165, "LimeWood", ("end", s, k), bevel=0.005, wear=0.004, bow=0.002)
        for x in (-1.15, 0.0, 1.15):
            timber(a, (x, s * 0.625, 0.80), (x, s * 0.635, 1.29), 0.055, 0.045, "LimeWoodDark", ("stake", s, x), bevel=0.006, wear=0.003)
    moved(a, 0, turned(0.0, 0.03, math.radians(83)))
    V = np.concatenate(a.V)
    moved(a, 0, None, (-0.30, 0.62, -0.05 - V[:, 2].min()))
    top = heap(a, (-0.35, -0.95, 0), 1.75, 0.98, 0.52, "LimeWhite", "out", 10, 34, 1.1, tone=0.55)
    g = rng(a.name)
    for k in range(30):
        x, y = np.clip(g.normal(-0.35, 0.75), -1.9, 1.4), np.clip(g.normal(-0.95, 0.42), -1.65, 0)
        size = g.uniform(0.12, 0.34)
        block(a, (x, y, max(0.0, float(top(x, y))) + size * 0.12), (size, size * g.uniform(0.65, 0.95), size * g.uniform(0.5, 0.75)), ("LimeRock", "LimeRockWarm")[k % 3 == 1], ("stone", k), 4, matrix=turned(g.uniform(0, FULL), g.uniform(-.3, .3), g.uniform(-.3, .3)), chips=4)
    q = np.stack([np.clip(g.normal(-0.3, 1.0, 60), -2.15, 1.8), np.clip(g.normal(-0.9, 0.6, 60), -1.75, 0.3)], -1)
    rubble(a, np.stack([q[:, 0], q[:, 1], np.maximum(top(q[:, 0], q[:, 1]), 0) - 0.005], -1), g.uniform(0.03, 0.10, 60), "LimeWhite", "lumps", 2, 0.3, (0.5, 0.95))
    timber(a, (0.75, -1.62, 0.03), (2.45, -1.05, 0.05), 0.168, 0.026, "LimeWood", "sprung", bevel=0.005, wear=0.004)
    dust(a, 0.6, 0.6, 0.5, 0.35)
    moved(a, 0, None, (0, 0.40, 0))
    a.ucx_box((-0.30, 0.40, 0.84), (2.75, 1.35, 1.68))
    a.ucx_box((1.75, 0.65, 0.80), (1.25, 0.60, 1.1))


def yard_line(a):
    """The line round a drill ground, 19.2 m along X and 10.8 m along Y, poured by hand from a bag of slaked lime along a cord: pour after pour, each beginning thick and running thin,
    a hand wide or half of one. Where men cross it, it is scuffed and trodden inwards; on the side at -X three metres have just been poured again."""
    crisp(a, 60)
    g = rng(a.name)
    corners = np.array([(-9.6, 5.4), (-9.6, -5.4), (9.6, -5.4), (9.6, 5.4)])
    trodden = {0: ((2.2, 0.20, 1), (6.15, 0.26, 1), (7.0, 0.13, -1)), 1: ((4.4, 0.16, 1), (11.7, 0.22, -1), (16.9, 0.15, 1)), 2: ((3.4, 0.18, -1), (5.6, 0.30, 1), (6.2, 0.16, -1)), 3: ((5.1, 0.18, 1), (13.6, 0.24, 1))}
    for k, start in enumerate(corners):
        way = corners[(k + 1) % 4] - start
        length = float(np.linalg.norm(way))
        way = way / length
        aside = np.array([-way[1], way[0]])                                # inwards
        s, t = np.arange(-0.15, length + 0.151, 0.036), np.linspace(-0.22, 0.22, 25)
        S, T = np.meshgrid(s, t, indexing="ij")
        P = np.stack([S + 31.0 * k, T, 0 * S], -1)
        pours, at = [], g.uniform(-0.12, 0.05)
        while at < length + 0.02:
            run = min(g.uniform(0.9, 2.1), length + g.uniform(0.0, 0.14) - at)
            pours.append((at, at + run, g.normal(0, 0.020), g.normal(0, 0.017), g.uniform(0.024, 0.062), g.uniform(0.45, 1.0), g.uniform(0.30, 0.62)))
            at += run - g.uniform(-0.16, 0.24)
        if k == 0:
            pours += [(4.0, 5.5, 0.028, -0.012, 0.062, 1.55, 0.95), (5.3, 7.1, 0.012, 0.016, 0.055, 1.45, 0.95)]
        H, tone = np.zeros_like(S), np.full_like(S, 0.5)
        wander = 0.020 * noise(P * [1, 0, 0], 0.55, 3)
        for s0, s1, off, slope, half, amount, white in pours:
            u = S - s0
            wide = half * (1 + 0.30 * noise(P * [1, 0, 0], 2.6, int(s0 * 7) % 50)) * (1 + 0.55 * np.exp(-((u - 0.05) / 0.07) ** 2)) * (0.35 + 0.65 * smoothstep(0.0, 0.45, s1 - S))
            rim = np.abs(T - wander - off - slope * u) - wide - 0.012 * fbm(P, 9.0, 2, 4)
            h = 0.0115 * amount * smoothstep(0.018, -0.014, rim) * smoothstep(-0.04, 0.01, u) * smoothstep(-0.02, 0.10, s1 - S)
            tone = np.where(h > H, white, tone)
            H = np.maximum(H, h)
        H *= smoothstep(-0.80, -0.45, noise(P, 3.4, 14)) + 0.25
        dirt = np.zeros_like(S)
        for place, wide, inward in trodden[k]:                           # heels tore it open and carried it along
            near = smoothstep(wide * 2.2, wide * 0.9, np.abs(S - place + 0.10 * T))
            rag = 0.5 + 0.5 * noise(P, 13.0, 8) + 0.35 * noise(P, 31.0, 9)
            H = H * (1 - near * smoothstep(0.25, 0.60, rag))
            smear = 0.0052 * near * smoothstep(0.50, 0.95, rag + 0.22 * noise(P * [1.0, 0.25, 1], 9.0, 5)) * smoothstep(0.22, 0.10, np.abs(T - inward * 0.07))
            H, dirt = np.maximum(H, smear), np.maximum(dirt, 0.42 * near)
        H = H + 0.0030 * noise(P, 30.0, 5) * (H > 0.001) - 0.0035
        XY = start + S[..., None] * way + T[..., None] * aside
        V = np.concatenate([XY, H[..., None]], -1).reshape(-1, 3)
        m = len(t)
        i, j = np.meshgrid(np.arange(len(s) - 1), np.arange(m - 1), indexing="ij")
        q = np.stack([i * m + j, (i + 1) * m + j, (i + 1) * m + j + 1, i * m + j + 1], -1).reshape(-1, 4)
        q = q[V[q][:, :, 2].max(1) > 0.0010]
        use, back = np.unique(q, return_inverse=True)
        V, q = V[use], back.reshape(q.shape)
        smooth_rim(V, q, 3)
        a.add(V, q, V[q.reshape(-1), :2] / 2.0, "LimeWhite", tone=np.clip(tone.reshape(-1)[use] + 0.18 * fbm(V, 2.6, 2, 6), 0.05, 1), dirt=dirt.reshape(-1)[use])


def _tombstone(a, M, centre, key, tall=0.86, wide=0.36, thick=0.17):
    """A dressed gravestone in one piece, its face with four signs in a column towards the third axis of M, its top towards the second. The signs look carved and spell nothing."""
    before = len(a.V)
    block(a, (0, 0, 0), (wide, tall, thick), "Stone", ("tomb", key), 8, bevel=0.022, chips=5, rough=0.006, flat=True, tone=rng(a.name, "age", key).uniform(0.45, 0.8))
    for k in range(4):
        _strokes(a, (0, tall * (0.31 - 0.205 * k), thick / 2 + 0.0005), (1, 0, 0), (0, 1, 0), (0, 0, 1), (key, k), 5, 0.165, "WoodCharred", 0.0012)
    moved(a, before, M, centre)


def gravestones(a):
    """Eight gravestones as they came up the road, stacked beside a kiln like firewood and with all their signs: a pile of six, and two that lean on the wall behind it at +Y."""
    crisp(a, 45)
    g = rng(a.name)
    up = np.eye(3)                                       # on its back, the top away from whoever stands at -Y
    for k in range(3):
        _tombstone(a, turned(g.uniform(-.03, .03)) @ up, (-0.42 + 0.42 * k, g.uniform(-.03, .03), 0.085), ("low", k), 0.84 + 0.03 * k)
    side = turned(math.pi / 2)
    for k in range(2):
        _tombstone(a, turned(g.uniform(-.05, .05)) @ side, (g.uniform(-.04, .04), -0.20 + 0.42 * k, 0.262), ("middle", k), 0.92)
    _tombstone(a, turned(-0.10, 0.0, 0.05) @ up, (0.10, -0.02, 0.442), "top", 0.82, 0.34)
    for k, (x, lean) in enumerate(((-0.62, 0.20), (0.34, 0.26))):
        c, s_ = math.cos(lean), math.sin(lean)
        face = np.array([[1.0, 0, 0], [0, s_, -c], [0, c, s_]])                       # upright, the face to -Y and a little up
        _tombstone(a, turned((-0.07, 0.10)[k]) @ face, (x, 0.80, 0.47 - 0.02 * k), ("wall", k), 0.94, 0.38)
    a.weather_moss(0.55, 3.0, 4)
    dust(a, 0.35, 0.5, 0.35, 0.3)
    a.ucx_box((0, 0, 0.25), (1.30, 0.95, 0.52))
    a.ucx_box((-0.15, 0.80, 0.45), (1.40, 0.36, 0.95))


def new_planks(a):
    """What a boat builder has ready: four fresh planks on two trestles, 3.4 m long, one of them half planed, and the shavings below."""
    crisp(a, 45)
    g = rng(a.name)
    for s in (-1, 1):
        x = s * 1.05
        log(a, (x, -0.52, 0.60), (x + 0.02, 0.52, 0.60), 0.045, 0.042, "WoodGrey", ("beam", s), sides=(10, 6, 4))
        for e in (-1, 1):
            for w in (-1, 1):
                log(a, (x + w * 0.24, e * 0.44, -0.02), (x + w * 0.02, e * 0.40, 0.60), 0.026, 0.024, "WoodGrey", ("leg", s, e, w), sides=(8, 5, 4))
    for k in range(4):
        y, z = (-0.36 + 0.25 * k, 0.66) if k < 3 else (-0.10, 0.70)
        timber(a, (-1.70 + g.uniform(-.1, .1), y, z), (1.70 + g.uniform(-.1, .1), y + g.uniform(-.02, .02), z + 0.002), 0.235, 0.034, "WoodPale", ("plank", k), bevel=0.003, wear=0.001, bow=0.004, tone=0.75 + 0.06 * k)
    for k in range(46):                                  # shavings: short curls of thin wood
        c = np.array([g.normal(0.0, 0.75), g.normal(0.0, 0.38), 0.022 if k % 5 else 0.735])
        if k % 5 == 0:
            c[1] = g.uniform(-0.16, -0.02)
        t = np.linspace(0, g.uniform(3.0, 7.5), 12)
        r, wide, q = g.uniform(0.012, 0.026), g.uniform(0.02, 0.045), g.uniform(0, FULL)
        ax, up = np.array([math.cos(q), math.sin(q), 0]), np.array([-math.sin(q), math.cos(q), 0])
        way = c + np.outer(np.cos(t) * r + 0.006 * t, up) + np.outer(np.sin(t) * r, [0, 0, 1.0])
        P = np.stack([way - ax * wide, way + ax * wide], 1)
        ribbon(a, P, "WoodPale", tone=0.9)
        ribbon(a, P[:, ::-1], "WoodPale", tone=0.7)
    a.ucx_box((0, 0, 0.36), (3.4, 1.0, 0.74))


def new_strakes(a):
    """What the boat of the ferry gets next, in the frame of SM_FerryBoat_A (assets_environment.ferry_boat, whose lines these are): fresh knees on her ribs, and
    one strake more on each side, on her left all the way to the bow, on her right only half of it, held by wooden clamps."""
    crisp(a, 40)
    n = a.pick(34, 16, 8)
    for s, last in ((-1, 0.80), (1, 0.12)):
        u = np.linspace(-0.985, last, n)
        bow, stern = np.clip(u, 0, 1), np.clip(-u, 0, 1)
        top = 0.66 * (1 - bow ** 3.2) * (1 - 0.30 * stern ** 3) + 0.045 * bow ** 3
        rail = 0.47 + 0.36 * bow ** 2.4 + 0.10 * stern ** 2.5
        x = 3.3 * u + 0.18 * bow ** 3
        for k, (low, high, lean) in enumerate(((0.012, 0.118, 0.018), (0.112, 0.214, 0.034))):
            if k and s > 0:
                continue                                     # the second plank of this side still lies on the trestles
            low_edge = np.stack([x, s * (top + 0.020 + 0.012 * k), rail + low], -1)
            high_edge = np.stack([x + 0.01, s * (top + 0.020 + 0.012 * k + lean), rail + high], -1)
            v = np.linspace(0, 1, a.pick(4, 2, 2))[None, :, None]
            G = low_edge[:, None] * (1 - v) + high_edge[:, None] * v if s > 0 else high_edge[:, None] * (1 - v) + low_edge[:, None] * v
            slab(a, G, 0.024, grain_uv("WoodPale", x[:, None], (v[..., 0] - 0.5) * 0.11, (a.name, s, k)), "WoodPale", tone=0.78 + 0.05 * k)
        for k in range(7):
            cx = -2.6 + 0.72 * k
            if cx > 3.3 * last + 0.3:
                continue
            w, z = float(np.interp(cx, 3.3 * u, top)), float(np.interp(cx, 3.3 * u, rail))
            timber(a, (cx + 0.05, s * (w * 0.80), 0.16), (cx + 0.05, s * (w - 0.012), z + (0.20 if s < 0 else 0.12)), 0.050, 0.042, "WoodPale", ("knee", s, k), up=(1, 0, 0), bevel=0.005, wear=0.002, tone=0.7)
            if k in (1, 3, 5):                               # two cheeks and a wedge hold the plank until it is nailed
                h = z + (0.24 if s < 0 else 0.15)
                for off in (-0.045, 0.062):
                    timber(a, (cx + 0.20, s * (w + 0.026 + off), z - 0.05), (cx + 0.20, s * (w + 0.030 + off), h), 0.045, 0.026, "WoodGrey", ("cheek", s, k, off), up=(1, 0, 0), bevel=0.004, wear=0.002)
                timber(a, (cx + 0.20, s * (w - 0.045), h - 0.012), (cx + 0.20, s * (w + 0.115), h - 0.012), 0.030, 0.030, "WoodGrey", ("pin", s, k), bevel=0.004, wear=0.002)


# Paper ---------------------------------------------------------------------------------------------------------------------
# Strokes in a box from -0.5 to 0.5, right and up: points, and the breadth of the brush at each of them. The dot comes last.
SIGNS = {
    "tai": [([(-0.43, 0.13), (0.02, 0.17), (0.44, 0.24)], (0.075, 0.055, 0.090)),
            ([(0.01, 0.49), (-0.01, 0.16), (-0.14, -0.16), (-0.46, -0.46)], (0.095, 0.075, 0.070, 0.012)),
            ([(0.00, 0.12), (0.12, -0.14), (0.30, -0.34), (0.50, -0.43)], (0.040, 0.065, 0.120, 0.015)),
            ([(-0.05, -0.27), (0.02, -0.34), (0.09, -0.45)], (0.030, 0.085, 0.110))],
    "gyoku": [([(-0.33, 0.35), (0.02, 0.38), (0.34, 0.43)], (0.075, 0.055, 0.085)),
              ([(0.00, 0.37), (0.00, 0.0), (0.00, -0.37)], (0.080, 0.070, 0.075)),
              ([(-0.27, 0.00), (0.02, 0.02), (0.28, 0.06)], (0.070, 0.055, 0.080)),
              ([(-0.46, -0.40), (0.02, -0.38), (0.47, -0.31)], (0.080, 0.060, 0.100)),
              ([(0.15, -0.10), (0.22, -0.16), (0.29, -0.27)], (0.030, 0.080, 0.105))],
    "dai": [([(-0.15, 0.48), (-0.28, 0.18), (-0.50, -0.06)], (0.090, 0.070, 0.012)),
            ([(-0.30, 0.16), (-0.31, -0.14), (-0.30, -0.47)], (0.070, 0.065, 0.080)),
            ([(-0.16, 0.08), (0.14, 0.13), (0.46, 0.22)], (0.070, 0.050, 0.085)),
            ([(0.06, 0.46), (0.11, 0.04), (0.26, -0.30), (0.44, -0.44), (0.47, -0.22)], (0.085, 0.070, 0.075, 0.095, 0.010)),
            ([(0.27, 0.47), (0.33, 0.42), (0.40, 0.31)], (0.030, 0.080, 0.100))],
}


def _brush(a, to, points, widths, key):
    """One stroke of a brush full of ink. to(x, y) puts points of the sheet into the room, a hair above the paper."""
    g = rng(a.name, "brush", key)
    P = catmull(np.asarray(points, float), 7)
    s = np.r_[0, np.cumsum(np.linalg.norm(np.diff(P, axis=0), axis=1))]
    given = np.r_[0, np.cumsum(np.linalg.norm(np.diff(np.asarray(points, float), axis=0), axis=1))]
    w = np.interp(s / s[-1], given / given[-1], widths) / 2 * (1 + 0.10 * g.normal(0, 1, len(P)).cumsum() / 4)
    w = np.maximum(w, 0.004)
    way = unit(np.gradient(P, axis=0))
    side = np.stack([-way[:, 1], way[:, 0]], -1)
    # Round where the brush was set down, and where it was lifted.
    head = [P[0] - way[0] * w[0] * c + side[0] * 0 for c in (0.75,)]
    P, w, side = np.r_[head, P, [P[-1] + way[-1] * w[-1] * 0.75]], np.r_[w[0] * 0.45, w, w[-1] * 0.4], np.r_[side[:1], side, side[-1:]]
    L = np.stack([P + side * (w * f)[:, None] for f in (1.0, 0.0, -1.0)], 1)
    V = to(L[..., 0], L[..., 1])
    n = len(P)
    q = np.array([(i * 3 + j, i * 3 + j + 1, (i + 1) * 3 + j + 1, (i + 1) * 3 + j) for i in range(n - 1) for j in range(2)])
    V = V.reshape(-1, 3)
    up = np.cross(V[q[:, 1]] - V[q[:, 0]], V[q[:, 3]] - V[q[:, 0]])[:, 2].sum()
    q = q if up > 0 else q[:, ::-1]
    a.add(V, q, V[q.reshape(-1), :2] / 0.7, "RoomWorksInk", tone=0.1)


def smooth_rim(V, q, times=4):
    """A patch cut out of a grid has steps along its edge. This slides the corners on the edge between their two neighbours on it until the line is smooth. V changes in place."""
    e = np.sort(np.concatenate([q[:, [k, (k + 1) % 4]] for k in range(4)]), 1)
    e, n = np.unique(e, axis=0, return_counts=True)
    e = e[n == 1]
    count = np.zeros(len(V))
    np.add.at(count, e.reshape(-1), 1)
    rim = np.flatnonzero(count == 2)
    for _ in range(times):
        total = np.zeros_like(V)
        np.add.at(total, e[:, 0], V[e[:, 1]])
        np.add.at(total, e[:, 1], V[e[:, 0]])
        V[rim] = 0.4 * V[rim] + 0.3 * total[rim]


def _page(a, key, wide, tall, fine, curl=0.012, burnt=None, dirty=0.10, tone=0.8):
    """One sheet on the ground, its writing the right way up for somebody at -Y. burnt(u, v): below 0 it is gone, up to about 0.12 it is charred; u and v run from -1 to 1. Returns to(x, y)."""
    g = rng(a.name, key, "page")
    shift = g.uniform(0, 30, 3)
    bow = g.uniform(-1, 1, 4)

    def z(x, y):
        u, v = x / wide * 2, y / tall * 2
        q = np.stack([x, y, 0 * np.asarray(x, float)], -1) + shift
        lift = curl * (0.55 * (np.abs(u) ** 3 * (1 + bow[0] * np.sign(u)) + np.abs(v) ** 3 * (1 + bow[1] * np.sign(v))) + 0.30 * noise(q, 7.0, 2) + 0.35 * (u * v * bow[2] + 0.5))
        return 0.004 + np.maximum(lift, 0)

    x, y = np.linspace(-wide / 2, wide / 2, max(4, round(wide / fine))), np.linspace(-tall / 2, tall / 2, max(4, round(tall / fine)))
    X, Y = np.meshgrid(x, y, indexing="ij")
    P = np.stack([X, Y, z(X, Y)], -1)
    left = np.ones_like(X) if burnt is None else burnt(X / wide * 2, Y / tall * 2) + 0.10 * noise(P + shift, 16.0, 6) + 0.10 * noise(P + shift, 5.0, 8)
    uv = np.stack([X, Y], -1) / 0.03 + g.random(2)              # so fine that no weave of the borrowed linen is left
    i, j = np.meshgrid(np.arange(len(x) - 1), np.arange(len(y) - 1), indexing="ij")
    m = len(y)
    q = np.stack([i * m + j, (i + 1) * m + j, (i + 1) * m + j + 1, i * m + j + 1], -1).reshape(-1, 4)
    at = left.reshape(-1)[q].min(1)
    V, U = P.reshape(-1, 3).copy(), uv.reshape(-1, 2)
    if burnt is not None and (at > 0.10).any():
        for level in (0.10, 0.0):
            smooth_rim(V, q[at > level])
    brown = np.clip(dirty + 0.10 * noise(V + shift, 5.0, 3) + (0 if burnt is None else 0.62 * smoothstep(0.42, 0.13, left.reshape(-1))), 0, 0.72)
    for mat, chosen, mask in (("RoomWorksPaper", at > 0.10, dict(tone=tone, dirt=brown)), ("WoodCharred", (at > 0) & (at <= 0.10), dict(tone=0.06))):
        if chosen.any():
            f = q[chosen]
            use, back = np.unique(f, return_inverse=True)
            mask = {k: (v[use] if np.ndim(v) else v) for k, v in mask.items()}
            f = back.reshape(f.shape)
            a.add(V[use], f, U[use][f.reshape(-1)], mat, **mask)
            a.add(V[use] - [0, 0, 0.0012], f[:, ::-1], U[use][f[:, ::-1].reshape(-1)], mat, **mask)       # paper is seen from below too, where it curls up
    return lambda px, py: np.stack([px, py, z(np.asarray(px, float), np.asarray(py, float)) + 0.0016], -1)


def waste_page(sign, corner):
    """A practice sheet, a little larger than life so that one can read it from two metres: the same sign three times, one below the other, the last one without its dot."""
    def make(a):
        crisp(a, 60)
        burnt = lambda u, v: 0.95 - 1.15 * smoothstep(0.55, 1.35, u * corner[0] + v * corner[1]) - 0.95 * smoothstep(0.86, 1.02, np.maximum(np.abs(u), np.abs(v)) + 0.10 * np.sin(4 * u + 7 * v + 9 * corner[0]))
        to = _page(a, sign, 0.40, 0.72, 0.012, 0.016, burnt)
        for row in range(3):
            strokes = SIGNS[sign][:-1] if row == 2 else SIGNS[sign]
            g = rng(sign, row)
            size, cx, cy = 0.185, g.uniform(-0.012, 0.012), 0.215 - 0.215 * row
            turn = g.uniform(-0.05, 0.03)
            for k, (points, widths) in enumerate(strokes):
                p = np.asarray(points) + g.normal(0, 0.012, (len(points), 2))
                p = np.stack([p[:, 0] * math.cos(turn) - p[:, 1] * math.sin(turn), p[:, 0] * math.sin(turn) + p[:, 1] * math.cos(turn)], -1) * size + [cx, cy]
                _brush(a, to, p, np.asarray(widths) * size, (row, k))
    return make


def _column(a, to, x, top, count, size, key):
    """A column of marks that look like quick writing and spell nothing."""
    g = rng(a.name, "column", key)
    for c in range(count):
        cy = top - size * 1.25 * c
        for k in range(int(g.integers(3, 6))):
            p = np.array([g.uniform(-0.3, 0.3), g.uniform(-0.4, 0.4)])
            t = g.choice([0.12, 0.12, -1.45, -0.8, -2.2]) + g.uniform(-0.15, 0.15)
            d = np.array([math.cos(t), math.sin(t)]) * g.uniform(0.16, 0.36)
            _brush(a, to, np.array([p - d, p, p + d]) * size + [x, cy], np.array([0.10, 0.07, g.uniform(0.03, 0.12)]) * size, (key, c, k))


def paper_litter(a):
    """Sheets that were swept out of a house in a hurry, over three and a half metres. Some are written on, some half burnt, some were crushed in a fist."""
    crisp(a, 60)
    g = rng(a.name)
    for k in range(34):
        before = len(a.V)
        r, t = 1.65 * math.sqrt(g.random()), g.uniform(0, FULL)
        half = k % 4 == 1
        way = g.uniform(0, FULL)
        burnt = (lambda u, v, c=math.cos(way), s=math.sin(way): 0.75 - 0.9 * smoothstep(-0.2, 1.3, u * c + v * s)) if half else None
        to = _page(a, k, 0.25, 0.34, 0.034, g.uniform(0.015, 0.055), burnt, g.uniform(0.02, 0.30), g.uniform(0.6, 1.0))
        if not half and k % 3:
            for c in range(3):
                _column(a, to, 0.075 - 0.075 * c, 0.12, 4, 0.052, (k, c))
        moved(a, before, turned(g.uniform(0, FULL), g.uniform(-.03, .03), g.uniform(-.03, .03)), (r * math.cos(t), r * math.sin(t), 0.006 + 0.0025 * (k % 9)))
    for k in range(9):
        r, t = 1.5 * math.sqrt(g.random()), g.uniform(0, FULL)
        lump(a, (r * math.cos(t), r * math.sin(t), 0.045), g.uniform(0.09, 0.13), "RoomWorksPaper", ("ball", k), 4, 0.8)


def burning_books(a):
    """Registers and loose sheets thrown on a heap to burn, 2 m across and 0.7 m high, black in the middle. The room puts the fire on it."""
    crisp(a, 50)
    g = rng(a.name)
    top = heap(a, (0, 0, 0), 1.0, 0.92, 0.50, "RoomAsh", "ash", 9, 28, 1.0, tone=0.25)
    for k in range(38):
        r, t = 0.92 * math.sqrt(g.random()), g.uniform(0, FULL)
        x, y = r * math.cos(t), r * math.sin(t)
        before, pieces = len(a.V), len(a.ucx)
        first = len(a.faces)
        ledger_book(a)
        del a.ucx[pieces:]
        lean = 0.75 * r
        size = g.uniform(1.15, 1.5)
        moved(a, before, turned(t + g.uniform(-.5, .5), g.uniform(-0.2, 0.1) + lean * 0.6, g.uniform(-.35, .35)) * size, (x, y, max(0.0, float(top(x, y))) + g.uniform(0.0, 0.10)))
        if r < 0.62 or k % 3 == 0:                           # what the fire has reached
            char = a.mats.index("WoodCharred") if "WoodCharred" in a.mats else len(a.mats)
            if char == len(a.mats):
                a.mats.append("WoodCharred")
            for f in range(first, len(a.faces)):
                a.mat[f] = char
            shade(a, before, lambda V: 0.35 + 0 * V[:, 0])
    for k in range(26):
        r, t = 1.12 * math.sqrt(g.random()), g.uniform(0, FULL)
        x, y, before = r * math.cos(t), r * math.sin(t), len(a.V)
        way = g.uniform(0, FULL)
        _page(a, ("loose", k), 0.25, 0.34, 0.034, 0.05, lambda u, v, c=math.cos(way), s=math.sin(way): 0.55 - 0.9 * smoothstep(-0.6, 1.0, u * c + v * s), 0.35, 0.6)
        moved(a, before, turned(g.uniform(0, FULL), g.uniform(-.5, .5), g.uniform(-.5, .5)), (x, y, max(0.0, float(top(x, y))) + g.uniform(0.03, 0.16)))
    for k in range(7):
        t = FULL * k / 7 + g.uniform(-.2, .2)
        d = np.array([math.cos(t), math.sin(t), 0])
        log(a, d * g.uniform(0.9, 1.15) + [0, 0, 0.05], d * 0.15 + [0, 0, 0.62], 0.030, 0.024, "WoodCharred", ("stick", k), sides=(8, 5, 4), tone=0.15)
    for k in range(22):
        r, t = 0.62 * math.sqrt(g.random()), g.uniform(0, FULL)
        x, y = r * math.cos(t), r * math.sin(t)
        lump(a, (x, y, float(top(x, y)) + 0.05), g.uniform(0.05, 0.11), "LimeGlow", ("coal", k), 2, 0.5)
    a.ucx_hull([(r * math.cos(t), r * math.sin(t), z) for r, z in ((0.95, 0.0), (0.35, 0.55)) for t in np.linspace(0, FULL, 10, endpoint=False)])


def writing_desk(a):
    """A copyist's low desk, left as it was: inkstone, two brushes, a stack of blank paper, one sheet begun."""
    crisp(a, 45)
    for k in range(3):
        timber(a, (-0.52, -0.19 + 0.19 * k, 0.30), (0.52, -0.19 + 0.19 * k, 0.30), 0.188, 0.026, "WoodDark", ("top", k), bevel=0.004, wear=0.002, tone=0.4 + 0.1 * k)
    for x in (-0.44, 0.44):
        timber(a, (x, -0.24, 0.145), (x, 0.24, 0.145), 0.032, 0.285, "WoodDark", ("leg", x), bevel=0.004)
    before = len(a.V)
    to = _page(a, "begun", 0.27, 0.36, 0.034, 0.006, None, 0.03, 0.9)
    _column(a, to, 0.08, 0.13, 5, 0.05, "one")
    _column(a, to, 0.01, 0.13, 2, 0.05, "two")
    moved(a, before, turned(0.06), (-0.04, -0.03, 0.312))
    for k in range(9):
        before = len(a.V)
        g = rng(a.name, "stack", k)
        _page(a, ("stack", k), 0.25, 0.33, 0.08, 0.002, None, 0.04, g.uniform(0.7, 1.0))
        moved(a, before, turned(g.uniform(-.05, .05)), (-0.36 + g.uniform(-.006, .006), 0.03 + g.uniform(-.006, .006), 0.311 + 0.004 * k))
    block(a, (0.30, 0.05, 0.327), (0.10, 0.17, 0.028), "LimeRockBurnt", "inkstone", 4, bevel=0.005, chips=0, rough=0.0, tone=0.0)
    for k, r in enumerate((0.15, -0.1)):
        c = np.array([0.42 + 0.02 * k, 0.02 - 0.05 * k, 0.324])
        d = np.array([math.sin(r), math.cos(r), 0]) * 0.11
        tube(a, [c - d, c + d], [0.0055, 0.0050], "BambooPale", ("brush", k), 7)
        tube(a, [c + d, c + d * 1.18, c + d * 1.34], [0.006, 0.007, 0.001], "LacquerBlack", ("hair", k), 7, tone=0.1)
    a.ucx_box((0, 0, 0.16), (1.06, 0.58, 0.32))


def bare_shelf(a):
    """A shelf for registers, 1.7 m wide and 1.6 m high, front to -Y, cleared out in a hurry: one board has come down at the right, a few sheets and two books are left."""
    crisp(a, 45)
    g = rng(a.name)
    for s in (-1, 1):
        for y in (-0.16, 0.16):
            timber(a, (s * 0.84, y, 0.0), (s * 0.84, y, 1.62), 0.045, 0.045, "WoodDark", ("post", s, y), bevel=0.005, wear=0.002)
        for z in (0.10, 0.53, 0.96, 1.40):
            timber(a, (s * 0.84, -0.16, z), (s * 0.84, 0.16, z), 0.030, 0.040, "WoodDark", ("bar", s, z), bevel=0.004)
    boards = {0: ((-0.88, 0.135), (0.88, 0.135)), 1: ((-0.88, 0.565), (0.88, 0.565)), 2: ((-0.86, 0.995), (0.78, 0.600)), 3: ((-0.88, 1.435), (0.88, 1.435))}
    for k, ((x0, z0), (x1, z1)) in boards.items():
        for half in (-1, 1):
            timber(a, (x0, half * 0.086, z0), (x1, half * 0.086 + (0.02 if k == 2 else 0.0), z1), 0.168, 0.022, "WoodDark", ("board", k, half), bevel=0.003, wear=0.002, tone=0.4 + 0.05 * k)
    timber(a, (-0.84, 0.185, 0.12), (0.84, 0.185, 1.50), 0.060, 0.012, "WoodDark", "brace", bevel=0.002)
    for k, (px, py, pz, lean) in enumerate(((-0.42, -0.02, 1.449, 0.0), (0.30, -0.06, 0.149, 0.0), (-0.60, -0.10, 0.579, 0.0), (0.05, -0.36, 0.008, 0.0), (0.52, -0.52, 0.008, 0.0))):
        before = len(a.V)
        to = _page(a, ("left", k), 0.25, 0.34, 0.034, 0.03, None, 0.08, g.uniform(0.7, 1.0))
        if k % 2 == 0:
            _column(a, to, 0.06, 0.12, 4, 0.05, k)
        moved(a, before, turned(g.uniform(-0.9, 0.9)), (px, py, pz))
    for k, (px, py, pz) in enumerate(((0.55, 0.02, 1.449), (-0.35, 0.03, 0.149))):
        before, pieces = len(a.V), len(a.ucx)
        ledger_book(a)
        del a.ucx[pieces:]
        moved(a, before, turned(0.4 - 0.9 * k), (px, py, pz))
    a.ucx = []
    a.ucx_box((0, 0, 0.81), (1.76, 0.40, 1.62))


# An army without a flag -----------------------------------------------------------------------------------------------------
def bare_pole(a):
    """A flag pole of 6 m with its cross arm and the cords that held the cloth. There is no cloth. It leans a little against a driven stake."""
    crisp(a, 50)
    foot, tip = np.array([0, 0, -0.35]), np.array([0.10, 0.03, 6.05])
    bamboo(a, foot, tip, 0.043, 0.020, "pole", node=0.36, bow=0.006, mat="Bamboo", tone=0.45)
    arm = foot + (tip - foot) * 0.965
    bamboo(a, arm - [0.06, 0, 0], arm + [0.80, 0.01, 0.03], 0.016, 0.011, "arm", node=0.22, mat="BambooPale")
    log(a, (-0.085, 0.01, -0.30), (-0.075, 0.01, 1.05), 0.038, 0.034, "LimeWoodDark", "stake", sides=(10, 6, 4))
    t = np.linspace(0, FULL * 4, 45)
    for z in (0.35, 0.85):
        tube(a, np.stack([-0.035 + 0.088 * np.cos(t), 0.01 + 0.052 * np.sin(t), z + 0.012 * t / FULL * 1.0], -1), 0.0065, "Rope", ("tie", z), 5, uv_rope=True)
    tube(a, np.stack([arm[0] + 0.030 * np.cos(t[:28]), arm[1] + 0.030 * np.sin(t[:28]), arm[2] - 0.02 + 0.008 * t[:28] / FULL], -1), 0.005, "Rope", "armtie", 5, uv_rope=True)
    g = rng(a.name)
    for k in range(9):                                       # loops down the pole and along the arm, cut or torn off
        out = k >= 6
        p = arm + [0.20 + 0.22 * (k - 6), 0.0, 0.012] if out else foot + (tip - foot) * (0.93 - 0.075 * k)
        l = g.uniform(0.10, 0.34)
        s = np.linspace(0, 1, 6)
        q = p + np.stack([0.035 * (0 if out else 1) + 0.05 * s * g.uniform(0.4, 1.6), 0.02 * np.sin(s * 5 + k), -l * s ** 1.3], -1)
        ring = p + np.stack([0.027 * np.cos(np.linspace(0, FULL, 9)), 0.027 * np.sin(np.linspace(0, FULL, 9)), 0 * np.linspace(0, 1, 9)], -1)
        if not out:
            tube(a, ring, 0.0045, "Rope", ("ring", k), 5, uv_rope=True)
        tube(a, q, [0.0042] * 5 + [0.0065], "Rope", ("end", k), 5, uv_rope=True)
    a.ucx_beam((0, 0, -0.1), (0.04, 0.01, 2.4), 0.07)


def sandal_rack(a):
    """What an army walks through: straw sandals by the pair on two poles, and slow match in hanks at the end. 2.3 m wide, 1.9 m high, front to -Y."""
    crisp(a, 45)
    for s in (-1, 1):
        log(a, (s * 1.08, 0.0, -0.3), (s * 1.06, 0.02, 1.92), 0.050, 0.042, "WoodGrey", ("post", s), sides=(12, 7, 5))
        timber(a, (s * 1.08, -0.38, 0.05), (s * 1.08, 0.38, 0.05), 0.08, 0.09, "WoodGrey", ("foot", s), bevel=0.008)
        log(a, (s * 1.08, 0.33, 0.08), (s * 1.07, 0.03, 0.72), 0.028, 0.025, "WoodGrey", ("brace", s), sides=(9, 6, 4))
    bars = (1.72, 1.08)
    for z in bars:
        bamboo(a, (-1.24, -0.05, z), (1.24, -0.05, z + 0.01), 0.026, 0.022, ("bar", z), node=0.33, mat="BambooPale")
        t = np.linspace(0, FULL * 3, 30)
        for s in (-1, 1):
            tube(a, np.stack([s * 1.065 + 0.012 * (t / FULL - 1.5), -0.02 + 0.062 * np.cos(t), z + 0.040 * np.sin(t)], -1), 0.0065, "Rope", ("tie", z, s), 5, uv_rope=True)
    g = rng(a.name)
    down = np.array([[0, 0, 1.0], [0, 1.0, 0], [-1.0, 0, 0]])              # toes down, soles towards each other
    for row, z in enumerate(bars):
        for k in range(17 if row == 0 else 11):
            x = -0.96 + 0.114 * k + g.uniform(-.012, .012)
            if g.random() < 0.08:
                continue
            drop = g.uniform(0.17, 0.23)
            tube(a, [(x, -0.05 - 0.030, z), (x, -0.05, z + 0.030), (x, -0.05 + 0.030, z), (x + 0.004, -0.05 + 0.012, z - drop * 0.6)], 0.0035, "Rope", ("cord", row, k), 4, uv_rope=True)
            for s in (-1, 1):
                M = turned(g.uniform(-0.25, 0.25) + (0.0 if s < 0 else math.pi), 0, 0) @ down
                _sandal(a, M, np.array([x + s * 0.012, -0.05 + s * 0.010, z - drop - 0.03]), (row, k, s), 0.245)
    for k in range(4):
        _hank(a, (0.44 + 0.155 * k, -0.075, bars[1] + 0.02), 0.52, ("match", k), 0.055, 5, tail=False)
    a.ucx_box((0, 0, 0.95), (2.3, 0.34, 1.9))


KIT = {
    "SM_RoomWorksCauldron_A": (cauldron, "centre on the ground, mouth of the fire to -Y"),
    "SM_RoomWorksSoil_A": (soil, "centre on the ground"),
    "SM_RoomWorksSpill_A": (spill, "centre on the ground, the way runs along X and the small feet go to +X; puddle at (0.30, 0.02), 0.6 by 0.4 m half across, the ground below it is painted wet by the room"),
    "SM_RoomWorksCartDown_A": (cart_down, "between the bed and what ran out of it, on the ground, shafts to +X, the bed open to -Y"),
    "SM_RoomWorksYardLine_A": (yard_line, "middle of the ground that it goes round, 19.2 m along X, 10.8 m along Y; poured afresh at -X"),
    "SM_RoomWorksGraves_A": (gravestones, "centre of the pile on the ground, front to -Y, two more lean on a wall 1 m behind it"),
    "SM_RoomWorksPlanks_A": (new_planks, "centre on the ground, along X"),
    "SM_RoomWorksStrakes_A": (new_strakes, "pivot and frame of SM_FerryBoat_A: put it where the boat is"),
    "SM_RoomWorksPage_A": (waste_page("tai", (0.8, 0.6)), "centre on the ground, top of the writing to +Y"),
    "SM_RoomWorksPage_B": (waste_page("gyoku", (-0.9, 0.45)), "as A"),
    "SM_RoomWorksPage_C": (waste_page("dai", (0.95, -0.3)), "as A"),
    "SM_RoomWorksPaperLitter_A": (paper_litter, "centre on the ground"),
    "SM_RoomWorksBooks_A": (burning_books, "centre on the ground"),
    "SM_RoomWorksDesk_A": (writing_desk, "centre on the floor, the writer sits at -Y"),
    "SM_RoomWorksShelf_A": (bare_shelf, "centre on the floor, front to -Y"),
    "SM_RoomWorksBarePole_A": (bare_pole, "pole on the ground, arm to +X"),
    "SM_RoomWorksSandalRack_A": (sandal_rack, "centre on the ground, along X, front to -Y"),
}
