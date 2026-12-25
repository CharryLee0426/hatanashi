"""What the people of chapter 2 wear and carry: powder tubes, match cases, carrying pads, a bag of fire pots, counting beads.

The same rules as in character_wear.py: the player's measures, and stiff parts inside `asset.rigid(...)`. Nobody here wears a crest.
"""
import math

import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree

import assets_guns
import character_wear as wear
from character_wear import SKULL, chips, plate
from hata_mesh import TILES, box_uv, catmull, cube_sphere, fbm, frame, layout, noise, quad_uv, rng, rope, smoothstep, tube, unit

CHEST = dict(spine_02=0.75, spine_03=0.25)          # moves with the breastplate


def ball(asset, at, size, mat, n=4, turn=None, **mask):
    V, F = cube_sphere(n)
    P = np.asarray(V) * size
    asset.add((P if turn is None else P @ np.asarray(turn).T) + at, F, box_uv(P, F, mat), mat, **mask)


def outside(tree, path, reach=0.085):
    """The points of `path`, moved onto the outermost thing that is worn there: under a breastplate the nearest surface is its inside."""
    out = []
    for p in np.array(path, float):
        way = unit(np.array([p[0] * 0.7, p[1] + 0.022, 0]) * (1 - smoothstep(1.33, 1.41, p[2])) + np.array([p[0] * 0.25, 0.0, 0.12]) * smoothstep(1.33, 1.41, p[2]))
        hit = tree.ray_cast(Vector(p + way * reach), Vector(-way), 2 * reach)[0]
        out.append(np.array(hit) + way * 0.002 if hit else p)
    return np.array(out)


def lying(tree, path, sub=6, smooth=4):
    """Points along `path` on what is worn already, and the way out there."""
    P = catmull(np.array(path, float), sub)
    hits = [tree.find_nearest(Vector(p)) for p in outside(tree, P)]
    Q, N = np.array([h[0] for h in hits]), np.array([h[1] for h in hits])
    for _ in range(smooth):
        Q[1:-1] = (Q[:-2] + 2 * Q[1:-1] + Q[2:]) / 4
        N[1:-1] = unit(N[:-2] + 2 * N[1:-1] + N[2:])
    return Q, N


# On the head -----------------------------------------------------------------------------------------------------------
def pointed_hat(asset, mat="LacquerHat", radius=0.194, height=0.262, tilt=0.05, low=0.024, worn=0.6):
    """A cone of lacquered hide over a padded ring: the hat of men who stand in rows. Narrower than the shoulders, so that rows close up, and
    half as tall again as the hats of chapter 1, so that a row of guns is known by its points."""
    n, m = asset.pick(54, 54, 30), 11
    t, f = np.arange(n) * 2 * math.pi / n, np.linspace(1.0, 0, m)[:, None]          # rings from the rim to the tip, closed all round: no seam in the light
    soft = 0.010                                    # the tip is as round as a thumb
    z = height * (1 - (np.sqrt(f * f + soft) - math.sqrt(soft)) / (math.sqrt(1 + soft) - math.sqrt(soft))) - 0.006 * f ** 6
    seam = 0.0024 * (np.abs(((t[None] * 6 / (2 * math.pi)) % 1) - 0.5) * 2) ** 10 * (f > 0.05)
    r = radius * np.maximum(f, 0.012)
    G = np.stack(np.broadcast_arrays(r * np.cos(t)[None], r * np.sin(t)[None], z + seam), -1)
    turn = np.array([[1, 0, 0], [0, math.cos(tilt), -math.sin(tilt)], [0, math.sin(tilt), math.cos(tilt)]])
    at = SKULL + [0, 0.004, low]
    around = np.linspace(0, 2 * math.pi, n + 1)[None]
    uv = quad_uv(np.stack(np.broadcast_arrays(around * 0.2, r), -1) / TILES[layout(mat)])
    dirt = chips(G, 16, 1.0 * (f > 0.93) + 0.7 * (f < 0.12), worn)
    asset.loft(G @ turn.T + at, uv, mat, caps=(False, True), tone=0.40, dirt=dirt.reshape(-1))
    inner = (G - [0, 0, 0.0034])[::-1]
    asset.loft(inner @ turn.T + at, uv, mat, caps=(True, False), tone=0.30, dirt=0.2)
    k = np.linspace(0, 2 * math.pi, 49)
    tube(asset, np.stack([radius * np.cos(k), radius * np.sin(k), 0 * k - 0.006], -1) @ turn.T + at, 0.0042, mat, "rim", 6, caps=(False, False), dirt=0.55)
    tube(asset, np.stack([0.092 * np.cos(k[::2]), 0.106 * np.sin(k[::2]), 0 * k[::2]], -1) + SKULL + [0, -0.004, -0.004], 0.0080, "Hemp", "pad", 6, caps=(False, False), dirt=0.4)


def neck_cloth(asset, mat="ClothAsh", drop=0.185, span=1.12, out=0.046, folds=5):
    """A cloth sewn into the back of the hat: it keeps sun and sparks from the neck."""
    n, m = 31, 8
    t, f = np.linspace(math.pi / 2 - span, math.pi / 2 + span, n)[:, None], np.linspace(0, 1, m)[None]
    wave = np.sin((t - math.pi / 2) / span * math.pi * folds) * 0.5 + 0.6 * noise(np.stack(np.broadcast_arrays(t * 1.4, 1.2 * f, 0 * t), -1), 1.0, 4)
    away = out * f ** 1.25 + 0.0075 * wave * f
    length = drop * (1 - 0.16 * np.abs((t - math.pi / 2) / span) ** 3)
    G = np.stack(np.broadcast_arrays((0.103 + away) * np.cos(t), (0.120 + away) * np.sin(t), 0.014 - length * f), -1) + SKULL
    ring = np.stack(np.broadcast_arrays(np.cos(t), np.sin(t), 0 * t + 0.15), -1) + 0 * G
    plate(asset, G, 0.0026, np.stack(np.broadcast_arrays(t * 0.12, length * f), -1) / TILES[layout(mat)], mat, ring, tone=np.clip(0.5 + 0.30 * wave, 0, 1) + 0 * G[..., 0], dirt=np.clip(0.15 + 0.4 * fbm(G, 11.0, 3, 6) + 0.30 * f ** 3, 0, 0.8))
    tube(asset, G[:, -1], 0.0024, mat, "hem", 5, tone=0.45, dirt=0.5)


def upper_teeth(asset, marks, size, missing=1, mat="Bone"):
    """The upper row, for a mouth that does not quite close. Tooth `missing` (0 and 1 are the ones in the middle, odd ones on his left) is gone."""
    slit, corner, top = marks("slit"), marks("corner"), marks("lip_top")
    wide = (0.0082, 0.0066, 0.0070, 0.0064)
    V, F = cube_sphere(4)
    V = np.asarray(V)
    V = V / np.abs(V).max(axis=1, keepdims=True) ** 0.72               # towards a block with round corners
    for side in (-1, 1):
        x = 0.0
        for k, w in enumerate(wide):
            mid = x + w / 2
            x += w + 0.0002
            if 2 * k + (side > 0) == missing:
                continue
            back = 0.0062 + 0.0145 * (mid / 0.0245) ** 2
            slope = side * math.atan(2 * 0.0145 * mid / 0.0245 ** 2)
            turn = np.array([[math.cos(slope), -math.sin(slope), 0], [math.sin(slope), math.cos(slope), 0], [0, 0, 1]])
            tall = (0.0098, 0.0088, 0.0094, 0.0080)[k]
            P = V * [w / 2 * 1.02, 0.0026, tall / 2]
            P[:, 1] *= 1.0 - 0.45 * np.clip(-P[:, 2] / (tall / 2), 0, 1)
            at = np.array([side * mid, slit[1] + back, top[2] - 0.0052 - tall / 2 + (0.0006 if k == 1 else 0.0)])
            asset.add(P @ turn.T + at, F, box_uv(P, F, mat), mat, tone=0.45 + 0.12 * k, dirt=np.clip(0.10 + 0.5 * smoothstep(0.1, 0.9, P[:, 2] / (tall / 2)), 0, 1))


# On the chest ------------------------------------------------------------------------------------------------------------
def smooth_cuirass(asset, shell, mat="LacquerBlack", cols=48, dent=((0.055, 1.235), 0.011), straps="Leather", chipped=0.6):
    """Breast and back in one plate each, without a seam or a rivet, and one dent: the maker's own shot, by which it was sold."""
    t = np.linspace(0, 2 * math.pi, cols + 1)[:, None]
    f = np.linspace(0, 1, 15)[None]
    top = shell.top(t)
    z = -0.004 + (top + 0.004) * f
    G = shell.at(z, t, 0.0050)
    G[-1] = G[0]
    ridge = np.exp(-((np.cos(t)) / 0.10) ** 2) * (np.sin(t) < 0) * np.sin(math.pi * np.clip(z / 0.36, 0, 1))          # a soft keel down the front turns shot aside
    G[..., 1] -= 0.0075 * ridge
    (x, h), r = dent
    G[..., 1] += 0.0060 * np.exp(-((G[..., 0] - x) ** 2 + (G[..., 2] - h) ** 2) / r ** 2) * (np.sin(t) < 0)
    outward = np.stack(np.broadcast_arrays(np.cos(t), np.sin(t), 0 * t), -1) + 0 * G
    with asset.rigid(**CHEST):
        plate(asset, G, 0.0034, np.stack(np.broadcast_arrays(t * 0.15, z), -1) / TILES[layout(mat)], mat, outward, tone=np.full(G.shape[:2], 0.40), dirt=chips(G, 41, 1.0 * (f < 0.08) + 0.6 * (f > 0.93), chipped))
        for height, r in ((-0.002, 0.0046), (0.034, 0.0032)):           # rolled edge at the waist, a hoop above it
            H = shell.at(np.full(cols + 1, height), t[:, 0], 0.0066)
            H[-1] = H[0]
            tube(asset, H, r, mat, ("hoop", height), 6, caps=(False, False), dirt=0.45)
        rim = shell.at(top[:, 0], t[:, 0], 0.005)
        rim[-1] = rim[0]
        tube(asset, rim, 0.0056, straps, "rim", 6, caps=(False, False), dirt=0.25)
        for s in (-1, 1):                                               # hinge on his left, a tie on his right
            for h in (0.05, 0.12, 0.19):
                at = shell.at(np.array([h]), np.array([0.0 if s > 0 else math.pi]), 0.006)[0]
                if s > 0:
                    tube(asset, [at + [0, 0, -0.016], at + [0, 0, 0.016]], 0.0048, "IronForged", ("hinge", h), 7, dirt=0.4)
                else:
                    ball(asset, at + [s * 0.004, 0, 0], [0.007, 0.010, 0.008], "Rope", 3, tone=0.4, dirt=0.3)
            P = np.array([(s * .108, .128, 1.332), (s * .114, .098, 1.374), (s * .118, .040, 1.402), (s * .118, -.012, 1.406), (s * .115, -.067, 1.389), (s * .109, -.120, 1.363), (s * .104, -.150, 1.354)])
            C = catmull(P, 2)
            w = np.linspace(-0.5, 0.5, 4) * 0.050
            S = np.stack([C[:, None, 0] + w[None], np.broadcast_to(C[:, None, 1], (len(C), len(w))), C[:, None, 2] - 6.0 * (w[None] ** 2)], -1)
            plate(asset, S, 0.007, np.stack(np.broadcast_arrays(w[None], np.linspace(0, .32, len(C))[:, None]), -1) / TILES[layout(straps)], straps, np.broadcast_to([0, 0, 1.0], S.shape), tone=0.4)


def powder_tubes(asset, tree, count=8, strap="Leather"):
    """A strap from the left shoulder to the right hip with one charge in each tube: a drilled man needs no flask at the muzzle."""
    front = [(0.112, -0.030, 1.400), (0.108, -0.105, 1.345), (0.070, -0.165, 1.265), (0.010, -0.180, 1.180), (-0.060, -0.175, 1.105), (-0.130, -0.140, 1.040), (-0.180, -0.060, 1.005)]
    back = [(-0.185, 0.010, 1.000), (-0.150, 0.095, 1.060), (-0.060, 0.135, 1.180), (0.040, 0.130, 1.300), (0.100, 0.075, 1.375), (0.112, 0.020, 1.402), (0.112, -0.030, 1.400)]
    with asset.rigid(**CHEST):
        wear.band(asset, tree, outside(tree, front + back), 0.046, strap, 0.009, 0.0045, 5, 5, key="bandolier", tone=0.35, smooth=6, ripple=0.0008)
        Q, N = lying(tree, front[:-1], 14)
        run = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(Q, axis=0), axis=1))])
        g = rng(asset.name, "tubes")
        for k in range(count):
            s = run[-1] * (0.26 + 0.70 * k / (count - 1))
            p, n = (np.array([np.interp(s, run, A[:, j]) for j in range(3)]) for A in (Q, N))
            n = unit(n * [1, 1, 0.4])
            up = unit(np.array([0.10 * g.normal(), 0, 1.0]) - n * n[2])
            at = p + n * 0.0245 - up * 0.022
            assets_guns.hayago(asset, at, up, cord=False, key=("tube", k), hull=False)
            tube(asset, [at + up * 0.012 - n * 0.013, at + up * 0.012 + n * 0.0125], 0.0036, "Rope", ("loop", k), 5, dirt=0.3)




def shoulder_yoke(asset, tree, mat="Hemp"):
    """A sausage of quilted hemp over neck and shoulders: whoever carries bundles all day wears it, or he wears no skin there."""
    path = np.array([(0.105, -0.150, 1.215), (0.125, -0.125, 1.300), (0.138, -0.060, 1.375), (0.130, 0.020, 1.418), (0.080, 0.085, 1.428), (0.0, 0.108, 1.425),
                     (-0.080, 0.085, 1.428), (-0.130, 0.020, 1.418), (-0.138, -0.060, 1.375), (-0.125, -0.125, 1.300), (-0.105, -0.150, 1.215)])
    Q, N = lying(tree, path, 5, 6)
    s = np.linspace(0, 1, len(Q))
    thick = 0.040 * np.interp(s, [0, 0.10, 0.3, 0.5, 0.7, 0.90, 1], [0.45, 0.80, 1.0, 0.86, 1.0, 0.80, 0.45])
    T = unit(np.gradient(Q, axis=0))
    B = unit(np.cross(T, N))
    n = 15
    a = np.linspace(0, 2 * math.pi, n)[None]
    quilt = 1 + 0.10 * np.abs(np.sin(s * math.pi * 17))[:, None] ** 0.6 - 0.05
    r = thick[:, None] * quilt * (1 + 0.05 * noise(np.stack(np.broadcast_arrays(s[:, None] * 9, np.cos(a), np.sin(a)), -1), 1.5, 3))
    G = (Q + N * (thick * 0.62)[:, None])[:, None] + B[:, None] * (np.cos(a) * r * 1.30)[..., None] + N[:, None] * (np.sin(a) * r * 0.80)[..., None]
    G[:, -1] = G[:, 0]
    out = B[:, None] * np.cos(a)[..., None] + N[:, None] * np.sin(a)[..., None]
    run = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(Q, axis=0), axis=1))])[:, None]
    first = len(asset.V)
    plate(asset, G, 0.003, np.stack(np.broadcast_arrays(a * 0.04, run), -1) / TILES[layout(mat)], mat, out, tone=np.clip(0.50 + 0.35 * np.abs(np.sin(s * math.pi * 17))[:, None] + 0 * a, 0, 1), dirt=np.clip(0.10 + 0.5 * fbm(G, 9.0, 3, 5), 0, 0.7))
    for k in (0, -1):
        ball(asset, G[k, :-1].mean(0), [0.020, 0.016, 0.018], mat, 4, tone=0.5, dirt=0.3)
    wear.press(asset, first)


def straw_back(asset, tree):
    """The mat of rice straw on a porter's back. A stiff board of it, wide at the shoulders, bound with rope."""
    rows, cols = 15, 21
    v, u = np.linspace(0, 1, rows)[:, None], np.linspace(-1, 1, cols)[None]
    half = 0.205 - 0.055 * v ** 1.3
    x, z = half * u, 1.395 - 0.385 * v - 0.030 * np.abs(u) ** 2.2 * (1 - v) + 0.018 * np.abs(u) ** 3 * v
    y = np.empty(np.broadcast_shapes(x.shape, z.shape))
    x, z = np.broadcast_to(x, y.shape), np.broadcast_to(z, y.shape)
    for i in range(rows):
        for j in range(cols):
            hit = tree.ray_cast(Vector((float(np.clip(x[i, j], -0.12, 0.12)), 0.6, z[i, j])), Vector((0, -1, 0)))[0]
            y[i, j] = hit[1] if hit else np.nan
    y = np.where(np.isfinite(y), y, np.nanmax(y))
    y = np.maximum(y.max(axis=1, keepdims=True) * 0.65 + 0.35 * y, y)
    for _ in range(6):
        y[1:-1] = (y[:-2] + 2 * y[1:-1] + y[2:]) / 4
    y = y - 0.055 * np.abs(u) ** 2.4
    g = rng(asset.name, "straw")
    fringe = 0.024 * g.random((1, cols)) * smoothstep(0.80, 1.0, v)
    ribs = 0.0040 * np.sin(u * 46) + 0.0030 * noise(np.stack([x * 60, y * 0, z * 9], -1), 1.0, 5)
    with asset.rigid(spine_03=0.70, spine_02=0.30):
        G = np.stack([x, y + 0.026 + ribs, z - fringe], -1)
        plate(asset, G, 0.020, np.stack(np.broadcast_arrays(x, z), -1) / TILES[layout("StrawGold")], "StrawGold", np.broadcast_to([0, 1.0, 0], G.shape), tone=np.clip(0.5 + 0.35 * np.sin(u * 46) + 0.3 * noise(G, 20.0, 3), 0, 1), dirt=np.clip(0.18 + 0.45 * fbm(G, 9.0, 3, 9), 0, 0.8))
        for k in (2, 5, 8, 11):
            P = G[k] + [0, 0.004, 0]
            rope(asset, P, 0.0052, ("bind", k), tone=0.45, dirt=0.4)
        # A roll along the upper edge, where the load lies.
        R = G[0] + [0, -0.006, 0.006]
        tube(asset, R, 0.024 * np.interp(np.linspace(0, 1, cols), [0, 0.12, 0.88, 1], [0.55, 1, 1, 0.55]), "StrawGold", "roll", 9, tone=0.55, dirt=0.25)
        for k in range(1, cols - 1, 3):
            a = np.linspace(0, 2 * math.pi, 9)
            T = unit(R[k + 1] - R[k - 1])
            p, q = frame(T)
            tube(asset, R[k] + 0.0265 * (np.cos(a)[:, None] * p + np.sin(a)[:, None] * q), 0.0032, "Rope", ("wind", k), 4, caps=(False, False), dirt=0.4)


def load_straps(asset, tree, mat="Rope"):
    """Two ropes over the shoulders and under the arms that hold the mat on his back."""
    for s in (-1, 1):
        path = [(s * 0.118, 0.150, 1.350), (s * 0.120, 0.060, 1.440), (s * 0.122, -0.040, 1.420), (s * 0.128, -0.130, 1.330), (s * 0.140, -0.145, 1.220), (s * 0.168, -0.090, 1.120), (s * 0.185, 0.000, 1.085), (s * 0.150, 0.120, 1.090)]
        Q, N = lying(tree, path, 5, 3)
        rope(asset, Q + N * 0.006, 0.0062, ("load", s), mat, smooth=False, dirt=0.35, tone=0.5)
    Q, N = lying(tree, [(0.134, -0.150, 1.215), (0.05, -0.180, 1.196), (-0.05, -0.180, 1.192), (-0.134, -0.150, 1.211)], 5, 2)
    rope(asset, Q + N * 0.008, 0.0052, "breast", mat, smooth=False, dirt=0.35)


def neck_loop(asset, tree, low, half=0.052, r=0.0028, mat="Rope", key="loop", lift=0.004):
    """A cord around the neck; its lowest point is `low`. Returns the points in front, from his right to his left."""
    path = [(0.0, 0.070, 1.452), (0.064, 0.030, 1.440), (0.082, -0.050, 1.402), (half * 1.10, -0.135, (1.330 + low[2]) / 2 + 0.030), (low[0] + 0.010, low[1], low[2] + 0.008), (low[0] - 0.010, low[1], low[2] + 0.008),
            (-half * 1.10, -0.135, (1.330 + low[2]) / 2 + 0.030), (-0.082, -0.050, 1.402), (-0.064, 0.030, 1.440), (0.0, 0.070, 1.452)]
    Q, N = lying(tree, path, asset.pick(7, 6, 3), 3)
    Q = Q + N * (r + lift)
    if r:
        rope(asset, Q, r, key, mat, smooth=False, tone=0.45, dirt=0.35)
    return Q, N


def wooden_plug(asset, tree):
    """A stopper of a powder keg, turned on a lathe and bitten: he found it and it has kept him alive so far."""
    with asset.rigid(**CHEST):
        Q, N = neck_loop(asset, tree, (0.006, -0.185, 1.185))
        k = int(Q[:, 2].argmin())
        at, n = Q[k], N[k]
        s = np.array([0.0, 0.002, 0.010, 0.012, 0.016, 0.050, 0.056, 0.058])
        r = np.array([0.0130, 0.0165, 0.0165, 0.0150, 0.0145, 0.0112, 0.0100, 0.0070])
        down = unit(np.array([0.10, 0, -1.0]))
        base = at + n * 0.0135 + [0, 0, 0.004]
        tube(asset, base + down * s[:, None], r, "WoodPale", "plug", 12, tone=0.55, dirt=0.2)
        for h in (-0.0035, 0.0035):
            a = np.linspace(0, 2 * math.pi, 13)
            tube(asset, base + down * (0.0135 + h * 0.4) + np.stack([np.cos(a) * 0.0155, np.sin(a) * 0.0155, 0 * a + h * 0.5], -1), 0.0017, "Rope", ("knot", h), 4, caps=(False, False), dirt=0.3)


def counting_beads(asset, tree, low=(0.006, -0.194, 1.128), mat="WoodHandle"):
    """Beads for counting, not for praying: ten small ones, a brass one, ten small ones. He moves them while others load. The string goes round
    his neck and over the edge of the breastplate. He was at it a moment ago, so they do not sit evenly: gaps, and one side lower."""
    path = [(0.0, 0.070, 1.452), (0.064, 0.030, 1.440), (0.084, -0.050, 1.402), (0.080, -0.110, 1.345), (0.064, -0.150, 1.262), (low[0] + 0.012, low[1], low[2] + 0.010), (low[0] - 0.010, low[1], low[2] + 0.008),
            (-0.050, -0.150, 1.255), (-0.074, -0.110, 1.345), (-0.082, -0.050, 1.402), (-0.064, 0.030, 1.440), (0.0, 0.070, 1.452)]
    with asset.rigid(**CHEST):
        Q, N = lying(tree, path, 6, 3)
        sag = np.exp(-((Q[:, 2] - low[2]) / 0.050) ** 2) * (Q[:, 1] < -0.05)           # the weight of the tassel holds the lowest part off the plate
        Q = Q + N * (0.0066 + 0.0030 * sag)[:, None]
        rope(asset, Q, 0.0026, "beads", "Rope", smooth=False, tone=0.60, dirt=0.25)
        run = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(Q, axis=0), axis=1))])
        lowest = run[int(np.where(Q[:, 1] < 0, Q[:, 2], 9).argmin())]
        V, F = cube_sphere(3)
        V, g = np.asarray(V), rng(asset.name, "beads")
        for way, first in ((1, 0.008), (-1, 0.006)):
            s = first
            for k in range(16):
                brass = k == (5 if way > 0 else 10)
                r = 0.0080 if brass else 0.0061 * g.uniform(0.93, 1.07)
                s += r
                c = np.array([np.interp(lowest + way * s, run, Q[:, j]) for j in range(3)]) + [0, -0.0008 * g.uniform(0, 1), -0.0010 * g.uniform(0, 1)]
                asset.add(c + V * r, F, box_uv(V * r, F, mat), "Brass" if brass else mat, tone=0.45 + 0.12 * g.uniform(-1, 1), dirt=0.15)
                s += r + (g.uniform(0.0002, 0.0016) if k not in ((4, 9, 13) if way > 0 else (3, 10)) else g.uniform(0.010, 0.021))
        k = int(np.where(Q[:, 1] < 0, Q[:, 2], 9).argmin())
        ball(asset, Q[k] + [0.001, -0.001, -0.004], [0.0046, 0.0046, 0.0050], "Rope", 3, tone=0.5, dirt=0.3)
        rope(asset, Q[k] + np.array([(0, 0, -0.004), (0.003, -0.003, -0.024), (0.007, 0.001, -0.058)]), 0.0030, "tassel", "Rope", tone=0.5)
        rope(asset, Q[k] + np.array([(0, 0, -0.004), (-0.002, -0.004, -0.022), (-0.003, 0.000, -0.046)]), 0.0026, "tassel2", "Rope", tone=0.45)


# At the belt ---------------------------------------------------------------------------------------------------------------
def ember_case(asset, at=(0.128, -0.158, 0.905), lean=0.10, mat="Brass"):
    """A flat brass can with holes: the lit end of a match rides in it through rain and wind."""
    at = np.asarray(at, float)
    turn = wear.turned(("y", math.degrees(lean)), ("z", 38))
    with asset.rigid(pelvis=0.80, thigh_l=0.20):
        s = np.array([-0.052, -0.050, -0.046, 0.030, 0.0305, 0.034, 0.050, 0.054, 0.0545])
        r = np.array([0.024, 0.0275, 0.0285, 0.0285, 0.0298, 0.0298, 0.0290, 0.0250, 0.0040])
        a = np.linspace(0, 2 * math.pi, 17)[:-1]
        R = np.stack([np.stack([np.cos(a) * w, np.sin(a) * w * 0.66, 0 * a + h], -1) @ turn.T + at for h, w in zip(s, r)])
        uv = np.stack(np.broadcast_arrays(np.linspace(0, 0.18, 17)[None], s[:, None]), -1) / TILES[layout(mat)]
        asset.loft(R, quad_uv(uv), mat, tone=0.25, dirt=0.55)
        for k, (q, h) in enumerate(((-1.95, 0.040), (-1.57, 0.040), (-1.19, 0.040), (-1.76, 0.022), (-1.38, 0.022), (-1.57, 0.004))):
            p = np.array([math.cos(q) * 0.0292, math.sin(q) * 0.0292 * 0.66, h])
            n = unit(np.array([math.cos(q), math.sin(q) / 0.66, 0]))
            tube(asset, np.array([p - n * 0.002, p + n * 0.0006]) @ turn.T + at, 0.0030, "LacquerBlack", ("hole", k), 6)
        rope(asset, np.array([(-0.016, 0, 0.052), (-0.012, 0.004, 0.082), (0.0, 0.008, 0.096), (0.012, 0.004, 0.082), (0.016, 0, 0.052)]) @ turn.T + at, 0.0026, "hang", "CordIndigo")
        # The rest of the match comes out at the lid and goes up into the coil.
        rope(asset, np.array([(0.010, 0.0, 0.050), (0.022, 0.002, 0.075), (0.046, 0.006, 0.066), (0.060, 0.010, 0.030)]) @ turn.T + at, 0.0040, "lead", "MatchCord", tone=0.5)


def match_coil(asset, at=(0.196, 0.030, 0.895), mat="MatchCord", radius=0.058, turns=5):
    """Four metres of cord soaked in saltpetre, rolled up and hung from the belt."""
    at = np.asarray(at, float)
    with asset.rigid(pelvis=0.80, thigh_l=0.20):
        a = np.linspace(0, 2 * math.pi * turns, 26 * turns + 1)
        g = 0.0045 * np.sin(a / turns * 3 + 1)
        r = radius + 0.0055 * np.sin(a * 0.37)
        P = np.stack([0.0105 * np.sin(a * 0.5 + 0.4) + g, np.cos(a) * r * 0.80, np.sin(a) * r * 1.15], -1)
        rope(asset, P + at, 0.0042, "coil", mat, smooth=False, tone=0.5, dirt=0.25)
        q = np.linspace(0, 2 * math.pi * 3, 31)
        tube(asset, at + np.stack([0.017 * np.cos(q), 0.018 * np.sin(q), radius * 1.10 + 0.008 * (q / q[-1] - 0.5)], -1), 0.0026, "Rope", "tie", 5, dirt=0.3)


def ball_pouch(asset, at=(-0.118, -0.172, 0.925), mat="Leather"):
    """Leather pouch with a horn spout for the shot, where the right hand finds it without looking."""
    at = np.asarray(at, float)
    with asset.rigid(pelvis=0.85, thigh_r=0.15):
        V, F = cube_sphere(6)
        V = np.asarray(V)
        P = V * np.stack([0.034 - 0.010 * np.maximum(V[:, 2], 0), 0.022 - 0.005 * np.maximum(V[:, 2], 0), np.full(len(V), 0.040)], -1)
        P = P + 0.002 * noise(P, 40.0, 3)[:, None] * V
        asset.add(P + at, F, box_uv(P, F, mat), mat, tone=0.45, dirt=0.25)
        tube(asset, at + np.array([(0, -0.002, 0.036), (0.002, -0.003, 0.050), (0.006, -0.006, 0.066)]), [0.0125, 0.0100, 0.0062], "Bone", "spout", 9, tone=0.4, dirt=0.3)
        tube(asset, at + np.array([(0, -0.002, 0.034), (0, -0.002, 0.041)]), 0.0142, "Rope", "neck", 8, dirt=0.3)


def worn_since(asset, first):
    """Only what was put on since piece `first`, to lay something on: a sleeve that hangs beside a breastplate must not catch the cord."""
    before = sum(len(V) for V in asset.V[:first])
    faces = [tuple(i - before for i in f) for f in asset.faces if f[0] >= before]
    return BVHTree.FromPolygons(np.concatenate(asset.V[first:]).tolist(), faces)


def drawn_tight(tree, path, lift, sub=6, rounds=3):
    """A closed way around the trunk, outside of everything in `tree` and straight over every hollow."""
    Q = outside(tree, catmull(np.array(path, float), sub), 0.06)
    for _ in range(rounds):
        Q[1:-1] = (Q[:-2] + 2 * Q[1:-1] + Q[2:]) / 4
    return outside(tree, Q, 0.06) + unit(Q - [0, -0.022, 1.25]) * lift


def crossed_cords(asset, tree, mat="HempPale", width=0.022):
    """The cord that binds the sleeves for work, tied over the breastplate. Each half goes over a shoulder, down beside the armhole and
    under the arm, everywhere on the plate itself (`tree` holds nothing else), so it has no end in any pose; both cross on the back."""
    for s in (-1, 1):
        path = [(0, 0.150, 1.235), (s * 0.075, 0.130, 1.312), (s * 0.128, 0.070, 1.392), (s * 0.139, 0.000, 1.404), (s * 0.136, -0.080, 1.376), (s * 0.140, -0.138, 1.300), (s * 0.166, -0.120, 1.222),
                (s * 0.200, -0.030, 1.178), (s * 0.165, 0.085, 1.176), (s * 0.080, 0.132, 1.202), (0, 0.150, 1.235)]
        with asset.rigid(**CHEST):
            wear.band(asset, tree, drawn_tight(tree, path, 0.004), width, mat, 0.009, 0.005, 3, 1, key=("cross", s), smooth=1, ripple=0.0006, tone=0.5)


def cannon_sling(asset, tree, mat="LeatherWork", width=0.034):
    """The strap in which the hand cannon hangs: from the left shoulder across the chest and under the right arm to the middle of the back,
    where the rings of the gun lie. While he has the gun in his hands it stays on him, a closed loop."""
    path = [(0.030, 0.145, 1.250), (0.082, 0.122, 1.330), (0.104, 0.050, 1.402), (0.103, -0.030, 1.408), (0.092, -0.125, 1.352), (0.045, -0.180, 1.250), (-0.040, -0.190, 1.150), (-0.130, -0.150, 1.083),
            (-0.196, -0.040, 1.062), (-0.170, 0.070, 1.082), (-0.080, 0.130, 1.160), (0.030, 0.145, 1.250)]
    with asset.rigid(**CHEST):
        Q = drawn_tight(tree, path, 0.003)
        wear.band(asset, tree, Q, width, mat, 0.0075, 0.0045, 5, 1, key="sling", smooth=1, ripple=0.0005, tone=0.55)
        k = int(np.abs(Q - [0.0, -0.190, 1.190]).sum(1).argmin()) + 5         # an iron buckle in front, below the beads
        at, way = Q[k], unit(Q[k + 1] - Q[k - 1])
        n = unit(np.array(at - [0, -0.022, at[2]]))
        side, c = unit(np.cross(n, way)), at + n * 0.0135
        frame_of = [c + way * a * 0.012 + side * b * 0.0215 for a, b in ((-1, -1), (1, -1), (1, 1), (-1, 1), (-1, -1))]
        tube(asset, np.array(frame_of), 0.0026, "IronForged", "buckle", 6, caps=(False, False), dirt=0.35, tone=0.5)
        tube(asset, np.array([c - side * 0.020, c + side * 0.020]), 0.0020, "IronForged", "pin", 5, dirt=0.35, tone=0.5)


def pistol_loops(asset, mat="Leather"):
    """Two leather loops at the sash that hold the short gun; it lies across the belly with the grip to his left. The places belong to the
    row SASH in anim_style_gensai.py. When he has drawn it they stay open."""
    way, front, up = unit(np.array([-0.957, -0.138, -0.255])), unit(np.array([0.05, -0.94, 0.33])), unit(np.array([-0.36, 0.25, 0.86]))
    with asset.rigid(pelvis=1.0):
        for k, (c, wide) in enumerate((((0.080, -0.1645, 0.9945), 0.024), ((-0.010, -0.1790, 0.9665), 0.026))):
            ring = [(0.050, -0.022), (0.0515, 0.002), (0.045, 0.019), (0.028, 0.0268), (0.004, 0.0275), (-0.016, 0.0225), (-0.0265, 0.006), (-0.027, -0.022)]
            C = catmull(np.array([np.asarray(c) + up * u + front * f for u, f in ring]), 3)
            f = np.linspace(-0.5, 0.5, 4)
            T = unit(np.gradient(C, axis=0))
            out = unit(np.cross(T, way))
            out *= np.sign((out * front).sum(1)[len(C) // 2])
            G = C[:, None] + way * (f[None] * wide)[..., None]
            run = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(C, axis=0), axis=1))])
            plate(asset, G, 0.0034, np.stack(np.broadcast_arrays(f[None] * wide, run[:, None]), -1) / TILES[layout(mat)], mat, out[:, None] + 0 * G, tone=0.45, dirt=np.clip(0.2 + 0.5 * fbm(G, 14.0, 3, 6), 0, 0.7))
            ball(asset, np.asarray(c) + up * 0.040 + front * 0.0245, [0.0042, 0.0030, 0.0042], "Brass", 3, tone=0.5, dirt=0.25)


def bag_of_pots(asset, tree, at=(-0.262, 0.045, 0.800), strap="Hemp"):
    """An open bag of doubled hemp at the right hip, four pots in it, and the strap from the other shoulder."""
    at = np.asarray(at, float)
    wear.band(asset, tree, outside(tree, [(0.095, 0.060, 1.385), (0.108, -0.010, 1.405), (0.105, -0.085, 1.350), (0.055, -0.150, 1.230), (-0.030, -0.160, 1.110), (-0.120, -0.130, 1.000), (-0.185, -0.070, 0.930)]), 0.050, strap, 0.012, 0.005, 5, 6, key="strapf", tone=0.45)
    wear.band(asset, tree, [(0.095, 0.060, 1.385), (0.060, 0.105, 1.300), (-0.020, 0.130, 1.180), (-0.110, 0.115, 1.050), (-0.175, 0.080, 0.940)], 0.050, strap, 0.012, 0.005, 5, 6, key="strapb", tone=0.45)
    n, m = 33, 13
    t, f = np.linspace(0, 2 * math.pi, n)[None], np.linspace(0, 1, m)[:, None]
    prof = np.interp(f, [0, 0.10, 0.30, 0.60, 0.85, 1.0], [0.03, 0.62, 0.95, 1.05, 0.98, 1.03])
    lump = 0.075 * np.sin(2 * t + 0.6) * smoothstep(0.1, 0.4, f) + 0.055 * noise(np.stack(np.broadcast_arrays(np.cos(t) * 2, np.sin(t) * 2, f * 2.6), -1), 1.0, 8)
    x, y = 0.098 * prof * (1 + lump) * np.cos(t), 0.142 * prof * (1 + lump) * np.sin(t)
    G = np.stack(np.broadcast_arrays(np.minimum(x, 0.078), y, -0.150 + 0.235 * f + 0.014 * np.cos(t) ** 2 * f - 0.008 * np.sin(3 * t) * f), -1) + at
    G[:, -1] = G[:, 0]
    out = np.stack(np.broadcast_arrays(np.cos(t), np.sin(t), -0.6 * (f < 0.12) + 0 * t), -1) + 0 * G
    with asset.rigid(pelvis=0.72, thigh_r=0.28):
        plate(asset, G, 0.0045, np.stack(np.broadcast_arrays(t * 0.12, f * 0.27), -1) / TILES[layout("Hemp")], "Hemp", out, tone=np.clip(0.40 + 1.6 * lump + 0 * f, 0, 1), dirt=np.clip(0.25 + 0.5 * fbm(G, 8.0, 3, 5) + 0.25 * (1 - f), 0, 0.85))
        tube(asset, G[-1], 0.0060, "Rope", "mouth", 6, caps=(False, False), dirt=0.35, uv_rope=True)
        for k, (dx, dy, dz, tilt, spin) in enumerate(((0.006, -0.066, 0.075, 16, 0), (0.010, 0.070, 0.070, -20, 60), (-0.040, 0.004, 0.092, 24, 110), (0.044, 0.004, 0.020, 0, 200))):
            wear.borrow(asset, assets_guns.cold_pot, at + [dx, dy, dz], wear.turned(("x", tilt), ("y", -tilt * 0.8), ("z", spin)), 0.97, 2 if k == 3 else 1)
        for s in (-1, 1):
            rope(asset, [G[-1, int((0.25 if s < 0 else 0.75) * (n - 1))] + [0.0, 0, -0.01], at + [0.050, -s * -0.105, 0.135], at + [0.083, s * 0.085, 0.165] if s > 0 else at + [0.083, -0.095, 0.160]], 0.0060, ("sling", s), tone=0.45, dirt=0.3)


def bib_apron(asset, tree, mat="LeatherWork", top=0.965, length=0.46, half=0.180):
    """A smith's leather, from the breast to the shins, black where the sparks have eaten into it."""
    wear.apron(asset, tree, top, length, half, mat, rows=20, cols=17, key="leather", close=0.85)
    rows, cols = 12, 13
    v, u = np.linspace(0, 1, rows)[:, None], np.linspace(-1, 1, cols)[None]
    width = 0.165 - 0.055 * v ** 1.6
    x, z = np.broadcast_to(width * u, (rows, cols)), np.broadcast_to(top - 0.030 + 0.325 * v, (rows, cols))
    y = np.empty((rows, cols))
    for i in range(rows):
        for j in range(cols):
            hit = tree.ray_cast(Vector((x[i, j], -0.6, z[i, j])), Vector((0, 1, 0)))[0]
            y[i, j] = hit[1] if hit else np.nan
    y = np.where(np.isfinite(y), y, np.nanmin(y, axis=1, keepdims=True))
    for _ in range(5):
        y[1:-1] = np.minimum(y[1:-1], (y[:-2] + 2 * y[1:-1] + y[2:]) / 4)
    G = np.stack([x, y - 0.0095 - 0.002 * noise(np.stack([x * 14, z * 14, 0 * x], -1), 1.0, 4), z], -1)
    first = len(asset.V)
    plate(asset, G, 0.0036, np.stack([x, z], -1) / TILES[layout(mat)], mat, np.broadcast_to([0, -1.0, 0], G.shape), tone=np.clip(0.45 + 0.3 * fbm(G, 9.0, 3, 5), 0, 1), dirt=np.clip(0.20 + 0.6 * fbm(G, 10.0, 4, 8), 0, 0.85))
    tube(asset, G[-1], 0.0040, mat, "bibhem", 5, dirt=0.4)
    wear.press(asset, first)
    for s in (-1, 1):
        e = G[-1, -1 if s > 0 else 0]
        wear.band(asset, tree, [e, e + [s * 0.004, 0.035, 0.050], (s * 0.108, -0.030, 1.402), (s * 0.090, 0.045, 1.412), (s * 0.050, 0.100, 1.330), (0.0, 0.125, 1.250)], 0.022, mat, 0.009, 0.0035, 3, 5, key=("bib", s), tone=0.4, smooth=4, ripple=0.0005)


def plumb_line(asset, at=(0.238, -0.062, 0.950)):
    """A knotted cord with a brass bob: he measures the yard with it, a knot for every step."""
    at = np.asarray(at, float)
    with asset.rigid(pelvis=0.70, thigh_l=0.30):
        for k, (dx, dy, l) in enumerate(((0.0, 0.0, 0.17), (0.010, 0.016, 0.21), (0.004, 0.032, 0.15))):
            s = np.linspace(0, 1, 9)[:, None]
            P = at + np.concatenate([dx + 0.012 * np.sin(math.pi * s), dy + 0.030 * s * (1 if k < 2 else -1), 0.02 - l * np.sin(math.pi * s * 0.98) ** 0.8], -1)
            rope(asset, P, 0.0030, ("line", k), "Rope", smooth=False, tone=0.5, dirt=0.2)
            for j in (2, 4, 6):
                ball(asset, P[j], [0.0052, 0.0052, 0.0060], "Rope", 3, tone=0.35, dirt=0.3)
        end = at + [0.014, 0.020, -0.185]
        rope(asset, [at + [0.006, 0.010, 0.020], at + [0.018, 0.018, -0.080], end], 0.0024, "bob", "Rope", tone=0.5)
        s = np.array([0.0, -0.004, -0.010, -0.020, -0.034, -0.050])
        tube(asset, end + np.stack([0 * s, 0 * s, s], -1), [0.0030, 0.0080, 0.0115, 0.0110, 0.0068, 0.0010], "Brass", "weight", 10, tone=0.45, dirt=0.25)


def letter_tube(asset, tree):
    """A lacquered tube for one letter, slung across the back; whoever carries it may run past a sentry."""
    wear.band(asset, tree, [(0.095, 0.070, 1.380), (0.108, -0.010, 1.405), (0.100, -0.090, 1.345), (0.040, -0.145, 1.220), (-0.050, -0.145, 1.100), (-0.140, -0.095, 1.010), (-0.175, 0.010, 0.990), (-0.130, 0.095, 1.040), (0.0, 0.125, 1.210), (0.095, 0.070, 1.380)],
              0.026, "ClothFadedRed", 0.009, 0.004, 5, 5, key="letter", tone=0.4)
    a, b = np.array([0.125, 0.160, 1.370]), np.array([-0.135, 0.175, 1.080])
    with asset.rigid(spine_02=0.5, spine_03=0.5):
        s = np.array([0.0, 0.004, 0.02, 0.17, 0.172, 0.20, 0.96, 0.98, 0.996, 1.0])[:, None]
        tube(asset, a + (b - a) * s, np.array([0.018, 0.0225, 0.0235, 0.0235, 0.0250, 0.0212, 0.0212, 0.0232, 0.0225, 0.018]), "LacquerBlack", "case", 14, tone=0.4, dirt=0.25)
        for f in (0.30, 0.82):
            q = np.linspace(0, 4 * math.pi, 21)
            p1, p2 = frame(unit(b - a))
            tube(asset, a + (b - a) * (f + 0.012 * (q / q[-1] - 0.5))[:, None] + 0.0235 * (np.cos(q)[:, None] * p1 + np.sin(q)[:, None] * p2), 0.0030, "Rope", ("wrap", f), 5, dirt=0.3)
            rope(asset, [a + (b - a) * f + [0, -0.012, 0], a + (b - a) * f + [0, -0.034, 0.006], a + (b - a) * f + [0.0, -0.052, 0.0]], 0.0040, ("fix", f))


def waist_rope(asset, drape, z=0.965, tail=0.30, mat="Rope", r=0.0085):
    """Somebody else tied it, and the end hangs where he can be pulled by it."""
    ring, out = wear.belt(asset, drape, z, mat, 0.012, turns=0, bow=False, bulk=0.010)
    for k in range(3):
        P = ring + out * (0.028 + 0.004 * (k % 2)) + np.array([0, 0, -0.016 + 0.016 * k]) + 0.004 * np.sin(np.linspace(0, 2 * math.pi, len(ring)) * 2 + 2 * k)[:, None] * [0, 0, 1]
        P[-1] = P[0]
        rope(asset, P, r, ("waist", k), mat, smooth=False, caps=(False, False), tone=0.5, dirt=0.35)
    with asset.rigid(pelvis=1.0):
        k = int(len(ring) * 0.30)
        at = ring[k] + out[k] * 0.045
        ball(asset, at, [0.026, 0.022, 0.024], mat, 4, tone=0.45, dirt=0.4)
        rope(asset, [at, at + [0.008, 0.020, -0.070], at + [0.004, 0.016, -tail * 0.6], at + [0.022, 0.022, -tail]], r, "lead", mat, tone=0.5, dirt=0.45)


def wrist_rope(asset, J, sides="lr", mat="Rope"):
    """Cut ends of a rope around the wrists."""
    for side in sides:
        e, h = J[f"{side}-elbow"], J[f"{side}-hand"]
        along = unit(h - e)
        p, q = frame(along)
        with asset.rigid(**{f"lowerarm_{side}": 1.0}):
            a = np.linspace(0, 2 * math.pi * 3, 49)
            tube(asset, h - along * (0.036 - 0.0085 * a / (2 * math.pi))[:, None] + 0.0335 * np.cos(a)[:, None] * p + 0.0290 * np.sin(a)[:, None] * q, 0.0046, mat, ("wrist", side), 6, uv_rope=True, dirt=0.45, tone=0.5)
