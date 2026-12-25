"""Weapons and things of chapter 5 and of the ending: the spear and the black banner of Genkei, what the monk of the keep calls the roll with, what lies on
the low desk, the cloths that are laid over somebody's shoulders, and what the people at the river hold in their hands.

Weapons lie along X with the grip of the main hand at the origin and the tip to +X; banners stand on the origin. Lengths and grips are those of
ARCHITECTURE.md 14.1. Writing is made of strokes that are no characters: whoever comes near enough to read finds that he cannot. What has to be read
is told by the texts of the game. Nothing here carries a crest.

Cloths that lie on a body (over_shoulders, over_body) have fallen over the body itself in a pose of the game (WEARER): the origin is the ground between his
feet, -Y in front of him, as for the bodies themselves. SEATS says which pose.
"""
import functools
import math

import numpy as np

import assets_red as red
from assets_props import lathe
from hata_mesh import TILES, bamboo, blades, catmull, cube_sphere, fbm, lashing, layout, log, noise, rng, rope, slab, smoothstep, timber, tube, unit

INK = "HempBlack"


# Writing ---------------------------------------------------------------------------------------------------------------------------------
def on_grid(G, s, t):
    """Points of a grid of cloth or paper at the shares s, t of its two axes, and the normals there."""
    n, m = G.shape[:2]
    x, y = np.clip(s, 0, 1) * (n - 1), np.clip(t, 0, 1) * (m - 1)
    i, j = np.minimum(x.astype(int), n - 2), np.minimum(y.astype(int), m - 2)
    f, g = (x - i)[..., None], (y - j)[..., None]
    a, b, c, d = G[i, j], G[i + 1, j], G[i, j + 1], G[i + 1, j + 1]
    return (a * (1 - f) + b * f) * (1 - g) + (c * (1 - f) + d * f) * g, unit(np.cross(b - a + d - c, c - a + d - b))


def sign(g, strokes=(4, 8)):
    """The strokes of something that looks like one character, in a square of one by one: beams, posts, a hook, a drop."""
    out = []
    for _ in range(g.integers(*strokes)):
        kind, x, y = g.uniform(), g.uniform(-0.34, 0.34), g.uniform(-0.40, 0.40)
        if kind < 0.42:
            w = g.uniform(0.35, 0.90)
            out.append([(-w / 2, y - 0.02), (0.0, y + 0.02), (w / 2, y + 0.05)])
        elif kind < 0.72:
            h = g.uniform(0.35, 0.90)
            out.append([(x, h / 2), (x - 0.01, 0.0), (x + g.uniform(-0.04, 0.02), -h / 2)])
        elif kind < 0.90:
            s = g.choice([-1, 1])
            out.append([(0.0, y * 0.4 + 0.10), (s * 0.18, y * 0.4 - 0.12), (s * 0.42, y * 0.4 - 0.36)])
        else:
            out.append([(x, y), (x + 0.06, y - 0.06), (x + 0.09, y - 0.12)])
    return out


def written(a, G, size, columns, high, mat=INK, key="hand", lift=0.0010, bold=0.085, side=1, skip=0.0, over=0, first=0.05, right=True):
    """Columns of writing on a grid G that measures `size` metres. `columns`: how many; `high`: height of a character in metres. `side`: of the grid the ink
    is on. `skip`: that share is left out. `over`: so many further strokes across each one that is there, the way somebody blots out a name."""
    W, H = size
    V, F, tones = [], [], []
    rows = int(H * (1 - 2 * first) / (high * 1.16))
    for c in range(columns):
        g = rng("written", key, c)
        end = rows if g.uniform() < 0.6 else int(rows * g.uniform(0.45, 0.95))
        for r in range(end):
            strokes = sign(g)
            if g.uniform() < skip:
                continue
            strokes += [[(-0.52, y + g.uniform(-.05, .05)), (0.0, y + g.uniform(-.08, .08)), (0.52, y + g.uniform(-.05, .05))] for y in np.linspace(-0.36, 0.36, over)] if over else []
            u0 = (c + 0.5) / columns
            u0 = 1 - u0 if right else u0
            v0 = 1 - first - (r + 0.5) * high * 1.16 / H
            for k, line in enumerate(strokes[:a.pick(20, 4 + over, max(over, 2))]):
                L = np.array(line) * high
                broad = high * (bold if k < len(strokes) - over or not over else 0.19) * g.uniform(0.8, 1.25)
                q = np.linspace(0, 1, a.pick(4, 3, 2))
                P = np.stack([np.interp(q, [0, .5, 1], L[:, 0]), np.interp(q, [0, .5, 1], L[:, 1])], -1)
                way = unit(np.gradient(P, axis=0) + 1e-9)
                off = np.stack([-way[:, 1], way[:, 0]], -1) * (broad / 2 * np.interp(q, [0, 0.12, 0.7, 1], [0.75, 1.0, 0.85, 0.45]))[:, None]
                E = np.stack([P - off, P + off], 1)
                S, N = on_grid(G, u0 + E[..., 0] / W, v0 + E[..., 1] / H)
                base = len(V)
                V += list((S + N * side * lift).reshape(-1, 3))
                F += [(base + 2 * i, base + 2 * i + 2, base + 2 * i + 3, base + 2 * i + 1) for i in range(len(q) - 1)]
                tones += [g.uniform(0.25, 0.7)] * (2 * len(q))
    if not F:
        return
    V = np.array(V)
    F = F if side > 0 else [f[::-1] for f in F]
    uv = np.concatenate([V[list(f)][:, [0, 2]] for f in F]) / TILES[layout(mat)]
    a.add(V, F, uv, mat, tone=np.array(tones), dirt=0.02)


def sheet(a, G, size, mat="Paper", thin=0.0004, tone=0.5, dirt=0.06, key="sheet"):
    """A leaf of paper. Paper has no weave: drawn this small, the threads of the linen are only fibres."""
    u, v = np.meshgrid(np.linspace(0, size[0], G.shape[0]), np.linspace(0, size[1], G.shape[1]), indexing="ij")
    edge = np.minimum(np.minimum(u, size[0] - u), np.minimum(v, size[1] - v))
    old = np.clip(dirt + 0.20 * smoothstep(0.010, 0.0, edge) + 0.10 * fbm(G + rng(key).uniform(0, 9), 14.0, 3, 5), 0, 0.6)
    slab(a, G, thin, np.stack([u, v], -1) * 12.0, mat, tone=np.tile(np.clip(tone + 0.1 * noise(G, 9.0, 3), 0, 1).reshape(-1), 2), dirt=np.tile(old.reshape(-1), 2))


# What Genkei fights with -------------------------------------------------------------------------------------------------------------------
def genkei_spear(a):
    """A plain spear of 3.20 m: black lacquer on the shaft, worn grey where two hands have held it for twenty years, no tassel and no ornament. The butt is
    silver, because it is what he strikes the floor with, and everybody looks there."""
    r = 0.0175
    log(a, (-1.300, 0, 0), (1.32, 0, 0), r, r * 0.97, "LacquerBlack", "shaft", bow=0.0006, rough=0.0003, seg=0.10, sides=(16, 9, 6), dirt=0.10, tone=0.35)
    for k, (c, turns) in enumerate(((0.0, 40), (-0.70, 40))):
        lashing(a, (c, 0, 0), (1, 0, 0), r * 1.01, a.pick(turns, turns // 2, 5), 0.0022 * a.pick(1, 1.9, 4.5), ("wrap", k))
    for x0, w in ((1.02, 0.012), (1.13, 0.012), (1.24, 0.012)):
        lathe(a, [(x0, r * 1.00), (x0 + .001, r * 1.13), (x0 + w, r * 1.13), (x0 + w + .001, r * 1.00)], "IronForged", sides=(18, 10, 6), caps=(False, False))
    lathe(a, [(1.300, r * 1.02), (1.303, r * 1.22), (1.330, r * 1.18), (1.345, r * 0.90), (1.352, 0.0115)], "IronForged", sides=(20, 10, 6), dirt=0.15)
    # the butt: a silver cap as long as a hand, with a ring, blunt from the floors that it has met
    lathe(a, [(-1.400, .004), (-1.399, .0110), (-1.392, .0142), (-1.370, .0178), (-1.330, .0202), (-1.290, .0205), (-1.286, .0232), (-1.276, .0232), (-1.272, .0205), (-1.250, .0200), (-1.248, r)], "SteelBlade", sides=(22, 12, 7), tone=0.75, dirt=0.12)
    s = np.linspace(0, 1, a.pick(36, 14, 6))
    X = 1.350 + 0.450 * s
    w = np.where(s < 0.06, 0.62 + 0.38 * smoothstep(0, 0.06, s), (1 - np.clip((s - 0.06) / 0.94, 0, 1) ** 4.0) ** 0.85) * (0.0165 - 0.002 * s) + 0.0003
    h = 0.0080 * (1 - 0.40 * s) * (w / w.max()) ** 0.4
    ring = np.array([(0, -1), (0.45, -0.60), (1, 0), (0.45, 0.60), (0, 1), (-0.45, 0.60), (-1, 0), (-0.45, -0.60)])            # three hollow faces would not show at arm's length: a flat diamond does
    P = np.stack([np.repeat(X[:, None], 8, 1), np.outer(w, ring[:, 0]), np.outer(h, ring[:, 1])], -1)
    n = len(s)
    F = [(i * 8 + k, i * 8 + (k + 1) % 8, (i + 1) * 8 + (k + 1) % 8, (i + 1) * 8 + k) for i in range(n - 1) for k in range(8)] + [tuple(range(7, -1, -1)), tuple((n - 1) * 8 + k for k in range(8))]
    V = P.reshape(-1, 3)
    uv = np.concatenate([V[list(f)][:, [0, 1]] for f in F]) / TILES[layout("SteelBlade")]
    a.add(V, F, uv, "SteelBlade", tone=0.55, dirt=0.05)
    a.socket("Tip", (1.80, 0, 0))
    a.socket("Butt", (-1.40, 0, 0))
    a.ucx_beam((-1.40, 0, 0), (1.80, 0, 0), 0.02)


def black_cloth(a, G, ground):
    """His flag was white once and full of names. Each has been struck out, and in the end the whole cloth: from ten paces it is black, from two the ink of the
    names still shines on it."""
    i, j = (np.unique(np.r_[np.arange(0, k, a.pick(1, 2, 6)), k - 1]) for k in G.shape[:2])
    u, v = np.meshgrid(np.linspace(0, red.WIDE, G.shape[0])[i], np.linspace(0, red.HIGH, G.shape[1])[j], indexing="ij")
    H = G[np.ix_(i, j)]
    mat = "ClothBannerBlack" + ("Down" if ground else "")
    hem = np.maximum(smoothstep(0.022, 0.012, np.minimum(u, red.WIDE - u)), smoothstep(0.022, 0.012, np.minimum(v, red.HIGH - v)))
    tone = np.clip(0.45 + 0.20 * hem + 0.30 * noise(np.stack([u * 5, v * 5, 0 * u], -1), 1.0, 9), 0, 1)
    slab(a, H, 0.0022, np.stack([u, v], -1) / TILES[layout(mat)], mat, tone=np.tile(tone.reshape(-1), 2), dirt=0.02)
    if a.detail < 2:
        for side in ((1, -1) if not ground else (1,)):
            written(a, G, (red.WIDE, red.HIGH), 5, 0.088, "InkBanner" + ("Down" if ground else ""), ("black", side), lift=0.0034, bold=0.11, side=side, over=a.pick(3, 1))


def genkei_banner(a):
    """The black banner that he plants. As large as Sakichi's and on a pole as long, but the pole is lacquered, and the cloth is stretched on it as a square board:
    a shadow with corners."""
    log(a, (0, 0, -0.250), (0, 0, red.TOP), 0.0160, 0.0140, "LacquerBlack", "pole", bow=0.0006, rough=0.0002, seg=0.12, sides=(16, 9, 6), dirt=0.08, tone=0.35)
    lathe(a, [(-0.250, .0040), (-0.235, .0120), (-0.140, .0178), (-0.060, .0184), (-0.058, .0166)], "IronForged", axis="z", sides=(18, 10, 6), dirt=0.25)
    lathe(a, [(red.TOP - 0.030, .0142), (red.TOP - 0.028, .0190), (red.TOP - 0.010, .0186), (red.TOP - 0.004, .0120), (red.TOP, .0040)], "SteelBlade", axis="z", sides=(18, 10, 6), dirt=0.15, tone=0.6)
    G = red.hanging().copy()
    f = np.linspace(0, 1, G.shape[0])[:, None]
    low = red.TOP - 0.055 - red.HIGH
    flat = np.stack(np.broadcast_arrays(0.026 + f * red.WIDE * 0.985, 0.016 * np.sin(np.linspace(0, 5, G.shape[1]))[None] * f, low + np.linspace(0, red.HIGH, G.shape[1])[None]), -1)
    G = flat + (G - flat) * 0.42                        # a second arm at the foot of the cloth keeps it square
    black_cloth(a, G, False)
    for z in (red.TOP - 0.042, low - 0.006):
        log(a, (-0.045, 0, z), (red.WIDE + 0.055, 0, z + 0.002), 0.0074, 0.0066, "LacquerBlack", ("arm", z), bow=0.001, rough=0.0002, seg=0.12, sides=(10, 7, 4), dirt=0.08, tone=0.35)
        lashing(a, (0, 0, z), (0, 0, 1), 0.0150, a.pick(5, 4, 2), 0.0028, ("cross", z), cross=(1, 0, 0))
    for v in np.linspace(0, red.HIGH, 9):
        red.loop_round(a, np.array([0, 0, low + v]), np.array([0, 0, 1.0]), 0.0150, np.array([1.0, 0, 0]), "ClothBannerBlackDown")
    a.ucx_beam((0, 0, 0), (0, 0, red.TOP), 0.022, 6)


def genkei_banner_down(a):
    """The same, struck down: it has broken a forearm above the floor, the head lies at +X, 2.95 m from where it stood to the end of the arm."""
    log(a, (0, 0, -0.250), (0.006, 0, red.BREAK - 0.020), 0.0160, 0.0158, "LacquerBlack", "stump", bow=0.0, rough=0.0002, seg=0.12, sides=(16, 9, 6), dirt=0.10, tone=0.35)
    lathe(a, [(-0.250, .0040), (-0.235, .0120), (-0.140, .0178), (-0.060, .0184), (-0.058, .0166)], "IronForged", axis="z", sides=(18, 10, 6), dirt=0.25)
    d = np.linspace(red.BREAK + 0.03, red.TOP, a.pick(28, 14, 7))
    x, z = red.pole_down(d)
    tube(a, np.stack([x, 0 * x, z], -1), np.interp(d, [0, red.TOP], [0.0160, 0.0140]), "LacquerBlack", "fallen", a.pick(16, 9, 6), 0.0, dirt=0.10, tone=0.35)
    for k in range(a.pick(16, 7, 3)):                   # the wood inside is pale
        g = rng("splinter", k)
        q, r = g.uniform(0, 2 * math.pi), g.uniform(0.002, 0.012)
        foot = np.array([0.006 + r * math.cos(q), r * math.sin(q), red.BREAK - 0.030])
        tube(a, [foot, foot + [0.006, 0, 0.035], foot + [0.018, 0, g.uniform(0.05, 0.10)]], [0.0034, 0.0026, 0.0006], "WoodPale", ("splinter", k), 4, tone=0.7, dirt=0.05)
    black_cloth(a, red.fallen(), True)
    at = np.array([float(red.pole_down(red.TOP - 0.042)[0]), 0, float(red.pole_down(red.TOP - 0.042)[1])])
    log(a, at + [-0.010, -0.045, 0.012], at + [0.10, red.WIDE + 0.050, -0.004], 0.0074, 0.0066, "LacquerBlack", "arm", bow=0.001, rough=0.0002, seg=0.12, sides=(10, 7, 4), dirt=0.1, tone=0.35)
    lashing(a, at, unit(np.array([1.0, 0, -0.1])), 0.0150, a.pick(5, 4, 2), 0.0028, "cross", cross=(0, 1, 0))
    a.ucx_beam((0, 0, 0), (0.006, 0, red.BREAK - 0.03), 0.020, 6)


# The roll call -----------------------------------------------------------------------------------------------------------------------------
def name_roll(a):
    """The roll of the keep, half unrolled: 0.60 m of paper hang from the hand over a rod, the rest is wound on the other. The left hand holds it at the origin;
    the paper hangs to -Z and shows its writing to +Y, and that is towards the one who reads."""
    W, L = 0.260, 0.600
    log(a, (-W / 2 - 0.022, 0, 0), (W / 2 + 0.022, 0, 0), 0.0065, 0.0065, "WoodDark", "rod", bow=0.0, rough=0.0, seg=0.06, sides=(12, 8, 5), tone=0.4)
    q = np.linspace(0, 1, a.pick(40, 18, 8))
    x = np.linspace(-W / 2, W / 2, a.pick(9, 5, 3))
    path = np.stack([0 * q, 0.0122 + 0.020 * np.sin(q * 5.2) * q - 0.018 * q, -L * q], -1)
    G = path[None] + x[:, None, None] * np.array([1.0, 0, 0]) + np.array([0, 1.0, 0]) * (0.004 * np.cos(x * 24)[:, None] * q[None])[..., None]
    sheet(a, G[:, ::-1], (W, L), tone=0.40, dirt=0.14, key="roll")
    written(a, G[:, ::-1], (W, L), 7, 0.030, INK, "roll", lift=0.0009, bold=0.12, side=1 if np.cross(G[1, 0] - G[0, 0], G[0, 0] - G[0, 1])[1] > 0 else -1, skip=0.0)
    foot = path[-1] + [0, 0.004, -0.014]
    for k, r in enumerate(np.linspace(0.0190, 0.0085, a.pick(5, 3, 1))):
        tube(a, [foot + [-W / 2 + 0.001 * k, 0, 0], foot + [W / 2 - 0.001 * k, 0, 0]], r, "Paper", ("wound", k), a.pick(20, 10, 6), tone=0.40 + 0.04 * (k % 2), dirt=0.15)
    log(a, foot + [-W / 2 - 0.022, 0, 0], foot + [W / 2 + 0.022, 0, 0], 0.0065, 0.0065, "WoodDark", "core", bow=0.0, rough=0.0, seg=0.06, sides=(12, 8, 5), tone=0.4)
    tube(a, np.stack([0 * (t := np.linspace(0, 2 * math.pi, a.pick(17, 9, 6))), 0.0120 * np.cos(t), 0.0120 * np.sin(t)], -1) + [0.0, 0, 0], 0.0010, "CordIndigo", "tie", 4, caps=(False, False))
    a.ucx_beam((-W / 2, 0, 0), (W / 2, 0, 0), 0.012)


def clapper(a):
    """Two sticks of oak, 0.24 m, joined by a cord: they are struck together before each name. The right hand holds both at the origin."""
    for s in (-1, 1):
        y = s * 0.0150
        timber(a, (-0.120, y, 0), (0.120, y, 0), 0.0275, 0.0275, "WoodOak", ("stick", s), bevel=0.0035, wear=0.0008, bow=0.0004)
    loop = catmull(np.array([(-0.108, -0.015, 0.012), (-0.128, -0.012, 0.030), (-0.165, 0.004, 0.012), (-0.190, 0.010, -0.040), (-0.172, 0.012, -0.070), (-0.150, 0.014, -0.028), (-0.126, 0.014, 0.012), (-0.108, 0.015, 0.012)]), a.pick(6, 3, 2))
    rope(a, loop, 0.0026, "loop", "LaceMadder", smooth=False, dirt=0.2, tone=0.4)
    a.ucx_beam((-0.12, 0, 0), (0.12, 0, 0), 0.028)


# On the desk -------------------------------------------------------------------------------------------------------------------------------
def ink_stone(a):
    """A stone with a well, in a wooden tray, the ink stick across its edge, wet. Pivot: the middle of its underside, the well at -Y."""
    timber(a, (0, -0.094, 0.006), (0, 0.094, 0.006), 0.128, 0.012, "WoodDark", "tray", bevel=0.002, wear=0.001, bow=0)
    n, m = a.pick(17, 9, 5), a.pick(25, 13, 7)
    u, v = np.meshgrid(np.linspace(-1, 1, n), np.linspace(-1, 1, m), indexing="ij")
    rim = np.maximum(np.abs(u), np.abs(v))
    top = 0.034 - 0.0045 * smoothstep(0.86, 0.78, rim) - 0.0095 * smoothstep(-0.35, -0.70, v) * smoothstep(0.86, 0.76, np.abs(u)) * smoothstep(0.90, 0.80, -v)
    top -= 0.004 * smoothstep(0.92, 1.0, rim)
    G = np.stack([u * 0.052, v * 0.080, top], -1)
    B = np.stack([u * 0.052, v * 0.080, 0 * u + 0.012], -1)
    V = np.concatenate([G.reshape(-1, 3), B.reshape(-1, 3)])
    at = lambda i, j, k: k * n * m + i * m + j
    F = [(at(i, j, 0), at(i + 1, j, 0), at(i + 1, j + 1, 0), at(i, j + 1, 0)) for i in range(n - 1) for j in range(m - 1)]
    F += [(at(i, 0, 1), at(i + 1, 0, 1), at(i + 1, 0, 0), at(i, 0, 0)) for i in range(n - 1)] + [(at(i + 1, m - 1, 1), at(i, m - 1, 1), at(i, m - 1, 0), at(i + 1, m - 1, 0)) for i in range(n - 1)]
    F += [(at(0, j + 1, 1), at(0, j, 1), at(0, j, 0), at(0, j + 1, 0)) for j in range(m - 1)] + [(at(n - 1, j, 1), at(n - 1, j + 1, 1), at(n - 1, j + 1, 0), at(n - 1, j, 0)) for j in range(m - 1)]
    uv = np.concatenate([V[list(f)] @ np.array([[1, 0], [0, 1], [0.3, 1.0]]) for f in F]) / TILES[layout("Stone")]
    a.add(V, F, uv, "Stone", tone=0.0, dirt=0.75)
    k = a.pick(13, 7, 5)                                # the ink that stands in the well shines
    s, t = np.meshgrid(np.linspace(-0.84, 0.84, k), np.linspace(-0.88, -0.30, k), indexing="ij")
    slab(a, np.stack([s * 0.052, t * 0.080, 0 * s + 0.0268], -1), 0.0006, np.stack([s, t], -1) * 0.1, "LacquerBlack", tone=0.2, dirt=0.0)
    timber(a, (0.030, 0.012, 0.0405), (0.052, 0.078, 0.0400), 0.020, 0.0095, "LacquerBlack", "stick", bevel=0.001, wear=0.0004, bow=0)
    a.ucx_box((0, 0, 0.018), (0.128, 0.188, 0.036))


def ledger_open(a):
    """The register laid open in the middle: two hills of leaves that fall to the spine, written full on the right side and half on the left, where the last hand
    has stopped. The pivot is the middle of the back cover, the reader sits at -Y. As thick and as wide as SM_LedgerBook_A."""
    W, D = 0.185, 0.265
    n, m = a.pick(17, 9, 5), a.pick(9, 5, 3)
    s, y = np.linspace(0, 1, n), np.linspace(-D / 2, D / 2, m)
    for side, thick in ((1, 0.020), (-1, 0.014)):
        for k in range(a.pick(9, 5, 2)):
            f = (k + 1) / a.pick(9, 5, 2)
            g = rng("open", side, k)
            wide = W * (1 - 0.012 * g.uniform(0, 1))
            z = 0.0022 + thick * f * (1 - (1 - np.minimum(s * 3.2, 1)) ** 2.2) + 0.0035 * f * np.sin(np.pi * s) + 0.0010 * g.uniform(0, 1) * s ** 6
            x = side * (0.0010 + s * wide)
            G = np.stack(np.broadcast_arrays(x[:, None], y[None] + 0.0012 * g.uniform(-1, 1), z[:, None]), -1)
            G = G if side > 0 else G[::-1]
            sheet(a, G, (W, D), tone=g.uniform(0.38, 0.62), dirt=0.05 + 0.03 * g.uniform(), key=("leaf", side, k), thin=0.0007)
        written(a, G, (W, D), 6, 0.0215, INK, ("open", side), lift=0.0011, bold=0.12, skip=0.03 if side > 0 else 0.62, first=0.07)
        c = np.stack(np.broadcast_arrays(side * np.linspace(0, W + 0.004, 5)[:, None], np.linspace(-D / 2 - 0.003, D / 2 + 0.003, 5)[None], np.full((5, 5), 0.0008)), -1)
        slab(a, c if side > 0 else c[::-1], 0.0016, c[..., :2] / 0.27, "HempDyed", tone=0.5, dirt=0.25)
    a.ucx_box((0, 0, 0.012), (2 * W, D, 0.024))


def page(a, key="page", size=(0.170, 0.245), columns=1, high=0.040, bend=0.020, torn=False):
    """One leaf in somebody's hand. It is held at the lower edge, the origin; the writing looks to -Y and the leaf bends back at the top."""
    W, H = size
    n, m = a.pick(13, 7, 3), a.pick(21, 9, 4)
    u, v = np.meshgrid(np.linspace(0, 1, n), np.linspace(0, 1, m), indexing="ij")
    y = bend * v ** 2 + 0.006 * np.cos((u - 0.5) * 3.0) * (1 - v) - 0.010 * (u - 0.5) ** 2 * (1 + v)
    x = (u - 0.5) * W
    if torn:
        x = np.where(u == 0, x + 0.012 * np.abs(noise(np.stack([v * 9, 0 * v, 0 * v], -1), 1.0, 5)), x)
    G = np.stack([x, y, v * H - 0.012], -1)
    sheet(a, G, size, tone=0.5, dirt=0.08, key=key)
    written(a, G, size, columns, high, INK, key, lift=0.0009, bold=0.11, side=-1 if np.cross(G[1, 0] - G[0, 0], G[0, 1] - G[0, 0])[1] > 0 else 1, first=0.10, skip=0.05)
    a.ucx_box((0, 0, H / 2), (W, 0.02, H))


def oil_paper(a):
    """The pages that were saved: a flat packet in oiled paper, tied crosswise with straw cord. Pivot: the middle of its underside."""
    W, D, T = 0.215, 0.290, 0.046
    n, m = a.pick(21, 11, 5), a.pick(27, 13, 5)
    u, v = np.meshgrid(np.linspace(-1, 1, n), np.linspace(-1, 1, m), indexing="ij")
    P = np.stack([u * W / 2, v * D / 2, 0 * u], -1)
    puff = (1 - np.abs(u) ** 7) * (1 - np.abs(v) ** 7)
    crumple = 0.0022 * noise(P, 34.0, 4) + 0.0014 * noise(P, 80.0, 5)
    tie = np.exp(-(u * W / 2 / 0.010) ** 2) + np.exp(-(v * D / 2 / 0.010) ** 2)
    top = T * (0.32 + 0.68 * puff ** 0.35) + crumple - 0.0035 * np.minimum(tie, 1)
    V = np.concatenate([(P + [0, 0, 1] * top[..., None]).reshape(-1, 3), (P * [0.985, 0.985, 0] + [0, 0, 0.001]).reshape(-1, 3)])
    at = lambda i, j, k: k * n * m + i * m + j
    F = [(at(i, j, 0), at(i + 1, j, 0), at(i + 1, j + 1, 0), at(i, j + 1, 0)) for i in range(n - 1) for j in range(m - 1)]
    F += [(at(i, 0, 1), at(i + 1, 0, 1), at(i + 1, 0, 0), at(i, 0, 0)) for i in range(n - 1)] + [(at(i + 1, m - 1, 1), at(i, m - 1, 1), at(i, m - 1, 0), at(i + 1, m - 1, 0)) for i in range(n - 1)]
    F += [(at(0, j + 1, 1), at(0, j, 1), at(0, j, 0), at(0, j + 1, 0)) for j in range(m - 1)] + [(at(n - 1, j, 1), at(n - 1, j + 1, 1), at(n - 1, j + 1, 0), at(n - 1, j, 0)) for j in range(m - 1)]
    uv = np.concatenate([V[list(f)] @ np.array([[1, 0], [0, 1], [0.3, 1.0]]) for f in F]) / TILES[layout("PaperGlued")]
    a.add(V, F, uv, "PaperGlued", tone=0.35, dirt=0.25)
    for k, axis in enumerate((0, 1)):
        q = np.linspace(-1, 1, a.pick(15, 9, 5))
        half = (W, D)[axis] / 2
        h = np.interp(np.abs(q), [0, 0.8, 0.96, 1.0], [T - 0.001, T - 0.003, T * 0.72, T * 0.34]) + 0.0015
        pts = np.zeros((len(q) + 2, 3))
        pts[1:-1, axis], pts[1:-1, 2] = q * (half + 0.0015), h
        pts[0], pts[-1] = pts[1] * [1, 1, 0] + [0, 0, 0.003], pts[-2] * [1, 1, 0] + [0, 0, 0.003]
        rope(a, pts, 0.0026, ("tie", k), "Rope", smooth=False, dirt=0.1, tone=0.6)
    for s in (-1, 1):
        rope(a, catmull(np.array([(0, 0, T + 0.004), (s * 0.026, 0.010, T + 0.012), (s * 0.044, -0.004, T + 0.004), (s * 0.022, -0.012, T + 0.006), (0, 0, T + 0.006)]), a.pick(4, 2, 1)), 0.0023, ("bow", s), "Rope", smooth=False, tone=0.6)
    a.ucx_box((0, 0, T / 2), (W, D, T))


def bowl(a, at, r, key, h=0.055):
    x, y = at
    prof = [(0.000, r * 0.02), (0.0002, r * 0.44), (0.006, r * 0.46), (0.007, r * 0.40), (0.012, r * 0.60), (h * 0.55, r * 0.93), (h, r), (h - 0.0005, r - 0.004), (h * 0.55, r * 0.88), (0.016, r * 0.52), (0.0125, r * 0.02)]
    first = len(a.V)
    lathe(a, prof, "LacquerBrown", axis="z", sides=(30, 14, 8), tone=0.4, dirt=0.22)
    for k in range(first, len(a.V)):
        a.V[k][:] = a.V[k] + [x, y, 0]


def two_bowls(a):
    """Two bowls of wood on a folded sheet, side by side, as for two people. On the sheet that lies under them somebody has written a name; the bowls cover the half
    of it. Pivot: the middle of the sheet, the reader sits at -Y."""
    W, D = 0.300, 0.210
    n, m = a.pick(17, 9, 4), a.pick(13, 7, 3)
    u, v = np.meshgrid(np.linspace(0, W, n), np.linspace(0, D, m), indexing="ij")
    G = np.stack([u - W / 2, v - D / 2, 0.0008 + 0.0016 * np.abs(noise(np.stack([u * 14, v * 14, 0 * u], -1), 1.0, 7)) + 0.004 * smoothstep(0.35, 0.5, np.abs(u / W - 0.5)) ** 2], -1)
    sheet(a, G, (W, D), tone=0.55, dirt=0.08, key="under the bowls")
    written(a, G, (W, D), 3, 0.052, INK, "under the bowls", lift=0.0010, bold=0.12, first=0.06)
    bowl(a, (-0.072, 0.018), 0.061, "large", 0.057)
    bowl(a, (0.070, 0.012), 0.053, "small", 0.050)
    a.ucx_box((0, 0, 0.03), (0.27, 0.13, 0.06))


def rice_balls(a):
    """Two balls of millet and rice on a leaf of bamboo, one of them no longer round."""
    s, t = np.meshgrid(np.linspace(-1, 1, a.pick(15, 9, 5)), np.linspace(-1, 1, a.pick(5, 3, 3)), indexing="ij")
    L = np.stack([s * 0.125, t * 0.034 * (1 - np.abs(s) ** 2.4) + 0.0004 * s, 0.0016 + 0.006 * t ** 2 + 0.010 * np.abs(s) ** 3], -1)
    slab(a, L, 0.0006, np.stack([s * 0.125, t * 0.034], -1) / TILES[layout("ClothLeaf")], "ClothLeaf", tone=0.6, dirt=0.05)
    P, F = cube_sphere(a.pick(13, 7, 4))[:2]
    for k, x in enumerate((-0.036, 0.038)):
        U = unit(P)
        lump = 1 + 0.045 * noise(U * 9 + k, 1.0, 3) + 0.028 * np.abs(noise(U * 26 + k, 1.0, 4))
        shape = np.array([0.036, 0.033, 0.021]) if k == 0 else np.array([0.034, 0.036, 0.018])
        q = np.arctan2(U[:, 1], U[:, 0]) + 0.5 * k                      # pressed between two palms: flat, with three soft corners
        V = U * shape * (lump * (1 + 0.13 * np.cos(3 * q) * (1 - U[:, 2] ** 2)))[:, None] + [x, 0.002 * k, 0.0225 if k == 0 else 0.0195]
        uv = np.concatenate([V[list(f)] @ np.array([[1, 0], [0, 1], [0.4, 0.6]]) for f in F]) / TILES[layout("PlasterAged")]
        a.add(V, F, uv, "RiceBoiled", tone=0.55, dirt=0.04)
    a.ucx_box((0, 0, 0.026), (0.15, 0.07, 0.052))


def dice(a):
    """Two dice of bone, a one and a six. Pivot: the ground between them."""
    faces = {1: [(0, 0)], 6: [(-.26, -.28), (-.26, 0), (-.26, .28), (.26, -.28), (.26, 0), (.26, .28)], 2: [(-.24, -.24), (.24, .24)], 3: [(-.26, -.26), (0, 0), (.26, .26)], 4: [(-.24, -.24), (.24, .24), (-.24, .24), (.24, -.24)], 5: [(0, 0), (-.26, -.26), (.26, .26), (-.26, .26), (.26, -.26)]}
    S = 0.0135
    for k, (at, turn, up) in enumerate((((-0.011, 0.003), 0.45, 1), ((0.012, -0.004), -0.30, 6))):
        c, s = math.cos(turn), math.sin(turn)
        R = np.array([[c, -s, 0], [s, c, 0], [0, 0, 1.0]])
        P, F = cube_sphere(a.pick(7, 4, 2))[:2]
        U = P / np.abs(P).max(1, keepdims=True)
        V = (0.80 * U + 0.20 * unit(P) * 1.18) * S / 2
        V = V @ R.T + [at[0], at[1], S / 2]
        uv = np.concatenate([V[list(f)] @ np.array([[1, 0], [0, 1], [0.4, 0.6]]) for f in F]) / TILES[layout("Bone")]
        a.add(V, F, uv, "Bone", tone=0.7, dirt=0.15)
        if a.detail == 2:
            continue
        around = [(np.array([0, 0, 1.0]), up), (np.array([1.0, 0, 0]), 2 if up == 1 else 3), (np.array([-1.0, 0, 0]), 5 if up == 1 else 4), (np.array([0, 1.0, 0]), 3 if up == 1 else 5), (np.array([0, -1.0, 0]), 4 if up == 1 else 2)]
        for normal, dots in around:
            e1 = unit(np.cross(normal, [0.0, 0.0, 1.0]) if abs(normal[2]) < 0.5 else np.array([1.0, 0, 0]))
            e2 = np.cross(normal, e1)
            for x, y in faces[dots]:
                q = np.linspace(0, 2 * math.pi, a.pick(9, 6), endpoint=False)
                r = S * (0.15 if dots == 1 else 0.075)
                ring = normal * (S / 2 * 0.985 + 0.0002) + (x * e1 + y * e2) * S * 0.92 + r * (np.cos(q)[:, None] * e1 + np.sin(q)[:, None] * e2)
                D = ring @ R.T + [at[0], at[1], S / 2]
                f = tuple(range(len(q)))
                a.add(D, [f], np.stack([np.cos(q), np.sin(q)], -1) * 0.01, "ThreadRed" if dots == 1 else INK, tone=0.4)
    a.ucx_box((0, 0, S / 2), (0.04, 0.02, S))


# In somebody's hands -----------------------------------------------------------------------------------------------------------------------
def plug(a):
    """The stopper of a jar on a string: what Magoshichi, who was called Toothless, has worn round his neck since the hut. Pivot: the middle of the stopper."""
    lathe(a, [(-0.021, .003), (-0.0205, .0118), (-0.018, .0128), (0.006, .0152), (0.0085, .0178), (0.0175, .0182), (0.0200, .0165), (0.0206, .004)], "WoodPale", axis="z", sides=(20, 11, 6), tone=0.35, dirt=0.40)
    loop = catmull(np.array([(0.0, 0.0, 0.0205), (0.010, 0.006, 0.0260), (0.040, 0.020, 0.004), (0.075, 0.002, -0.0185), (0.062, -0.038, -0.0190), (0.018, -0.046, -0.0190), (-0.020, -0.032, -0.0188), (-0.026, -0.010, 0.002), (-0.006, -0.002, 0.0235), (0, 0, 0.0205)]), a.pick(6, 3, 2))
    rope(a, loop, 0.0017, "string", "Rope", smooth=False, dirt=0.35, tone=0.4)
    a.ucx_box((0, 0, 0), (0.036, 0.036, 0.042))


def crutch(a):
    """A forked branch of oak with a rag round the fork. Pivot: its foot; it leans on nothing by itself."""
    H = 1.12
    path = catmull(np.array([(0, 0, 0), (0.010, 0.004, 0.32), (-0.006, 0.010, 0.66), (0.0, 0.0, 0.96)]), a.pick(8, 4, 2))
    tube(a, path, np.linspace(0.0150, 0.0185, len(path)), "WoodOakDark", "stem", a.pick(14, 9, 5), 0.0012, tone=0.45, dirt=0.25)
    for s in (-1, 1):
        arm = catmull(np.array([(0, 0, 0.930), (s * 0.022, 0.0, 0.985), (s * 0.064, 0.002, H - 0.030), (s * 0.092, 0.004, H)]), a.pick(6, 3, 2))
        tube(a, arm, np.linspace(0.0165, 0.0115, len(arm)), "WoodOakDark", ("arm", s), a.pick(12, 8, 5), 0.0010, tone=0.45, dirt=0.25)
    pad = catmull(np.array([(-0.094, 0.004, H - 0.002), (-0.045, 0.002, H - 0.022), (0.0, 0.0, H - 0.030), (0.045, 0.002, H - 0.022), (0.094, 0.004, H - 0.002)]), a.pick(7, 4, 2))
    tube(a, pad, 0.0185 + 0.0025 * np.sin(np.linspace(0, 19, len(pad))), "Hemp", "pad", a.pick(14, 8, 5), 0.0016, tone=0.4, dirt=0.3)
    for k, x in enumerate((-0.060, -0.02, 0.022, 0.062)):
        z = float(np.interp(abs(x), [0, 0.045, 0.094], [H - 0.030, H - 0.022, H - 0.002]))
        t = np.linspace(0, 2 * math.pi, a.pick(15, 9, 6))
        tube(a, np.stack([0 * t + x + 0.003 * np.sin(t), 0.0205 * np.cos(t), z + 0.0205 * np.sin(t)], -1), 0.0022, "Rope", ("tie", k), 4, caps=(False, False), tone=0.4)
    a.ucx_beam((0, 0, 0), (0, 0, H), 0.022)


def boat_pole(a):
    """Choshichi's pole: 4.2 m of bamboo with an iron shoe. The upper hand holds it at the origin, 1.45 m above the deck; the foot is at -Z."""
    bamboo(a, (0, 0, -2.70), (0, 0, 1.50), 0.0205, 0.0140, "pole", node=0.31, bow=0.010, mat="Bamboo", sides=(16, 9, 6), dirt=0.12)
    lathe(a, [(-2.760, .003), (-2.752, .010), (-2.640, .0220), (-2.560, .0226), (-2.558, .0205)], "IronForged", axis="z", sides=(16, 9, 6), dirt=0.35)
    a.ucx_beam((0, 0, -2.75), (0, 0, 1.50), 0.021)


def ellipsoid(a, at, half, mat, key, turn=0.0, lift=0.0, n=(16, 9, 4), rough=0.012, tone=0.5, dirt=0.05):
    P, F = cube_sphere(a.pick(*n))[:2]
    U = unit(P)
    V = U * np.asarray(half) * (1 + rough * noise(U * 5 + rng(key).uniform(0, 9), 1.0, 3))[:, None]
    c, s = math.cos(lift), math.sin(lift)
    V = V @ np.array([[c, 0, s], [0, 1, 0], [-s, 0, c]])
    c, s = math.cos(turn), math.sin(turn)
    V = V @ np.array([[c, s, 0], [-s, c, 0], [0, 0, 1]]) + np.asarray(at)
    uv = np.concatenate([V[list(f)] @ np.array([[1, 0], [0.35, 0.6], [0, 1]]) for f in F]) * 9.0
    a.add(V, F, uv, mat, tone=tone, dirt=dirt)
    return U, V


def rabbit(a):
    """A grey rabbit that lets itself be held: legs drawn in, ears laid along its back. The head looks to +X. Pivot: under its belly, where the arm is."""
    fur = "ClothAsh"
    parts = [((-0.050, 0, 0.066), (0.092, 0.062, 0.066), 0.10), ((0.030, 0, 0.060), (0.070, 0.050, 0.054), -0.20), ((0.108, 0, 0.098), (0.046, 0.032, 0.035), 0.30), ((0.078, 0, 0.080), (0.046, 0.040, 0.043), 0.55), ((0.120, 0.017, 0.088), (0.024, 0.017, 0.021), 0.0), ((0.120, -0.017, 0.088), (0.024, 0.017, 0.021), 0.0), ((0.142, 0, 0.086), (0.020, 0.020, 0.018), 0.30),
             ((-0.070, 0.044, 0.044), (0.052, 0.026, 0.044), 0.0), ((-0.070, -0.044, 0.044), (0.052, 0.026, 0.044), 0.0), ((-0.146, 0, 0.066), (0.020, 0.017, 0.018), 0.0),
             ((0.062, 0.026, 0.018), (0.036, 0.013, 0.013), 0.0), ((0.062, -0.026, 0.018), (0.036, 0.013, 0.013), 0.0), ((-0.030, 0.052, 0.014), (0.052, 0.015, 0.012), 0.0), ((-0.030, -0.052, 0.014), (0.052, 0.015, 0.012), 0.0)]
    for k, (at, half, lift) in enumerate(parts):
        n = (11, 7, 4) if k < 9 else (7, 4, 2)
        ellipsoid(a, at, half, fur, ("rabbit", k), lift=lift, n=n, tone=0.62 if k == 9 else 0.42, dirt=0.05)
    for s in (-1, 1):                                   # ears: long spoons
        q, w = np.meshgrid(np.linspace(0, 1, a.pick(14, 7, 4)), np.linspace(-1, 1, a.pick(9, 5, 3)), indexing="ij")
        axis = np.stack([0.104 - 0.108 * q, s * (0.012 + 0.013 * q), 0.126 + 0.021 * np.sin(q * 2.6) - 0.012 * q], -1)
        half = 0.0165 * np.sin(np.pi * np.clip(0.16 + 0.80 * q, 0, 1)) ** 0.8
        G = axis + np.stack([0 * w, w * half * 0.82, half * (0.60 - 0.75 * w ** 2) + s * w * half * 0.35], -1)          # rolled in like a leaf
        slab(a, G, 0.0032, np.stack([q * 0.10, w * half], -1) * 4 / TILES[layout(fur)], fur, tone=0.30, dirt=0.10)
        ellipsoid(a, (0.128, s * 0.0265, 0.107), (0.0062, 0.0040, 0.0062), "LacquerBlack", ("eye", s), n=(6, 4, 2), rough=0.0, tone=0.2, dirt=0.0)
    ellipsoid(a, (0.1590, 0, 0.086), (0.0040, 0.0050, 0.0036), "ClothPlum", "nose", n=(5, 3, 2), tone=0.5)
    a.ucx_box((0, 0, 0.065), (0.30, 0.11, 0.13))


# Cloths ------------------------------------------------------------------------------------------------------------------------------------
# Joints of the poses that the cloths have fallen over, in metres from the ground between the feet, taken from the clips (frame 0).
SEATS = {
    "hub_stand": dict(pelvis=(-.012, .003, .844), chest=(-.013, .027, 1.043), neck=(-.013, -.040, 1.365), head=(-.012, -.089, 1.452), upperarm_l=(.161, -.084, 1.259), lowerarm_l=(.184, -.072, 1.024), hand_l=(.043, -.273, 1.017),
                      upperarm_r=(-.195, -.059, 1.265), lowerarm_r=(-.217, -.065, 1.029), hand_r=(-.072, -.262, 1.007), thigh_l=(.090, .006, .842), calf_l=(.123, -.120, .463), foot_l=(.100, -.030, .078), thigh_r=(-.112, .020, .836), calf_r=(-.148, -.089, .453), foot_r=(-.100, .030, .078)),
    "hub_kneel": dict(pelvis=(0, .103, .250), chest=(0, .119, .453), neck=(0, .047, .775), head=(.001, -.003, .858), upperarm_l=(.177, .023, .673), lowerarm_l=(.215, .024, .437), hand_l=(.125, -.191, .357), upperarm_r=(-.177, .023, .673), lowerarm_r=(-.215, .024, .437), hand_r=(-.125, -.191, .357),
                      thigh_l=(.102, .114, .245), calf_l=(.143, -.284, .203), foot_l=(.058, .070, .045), thigh_r=(-.102, .114, .245), calf_r=(-.143, -.284, .203), foot_r=(-.058, .070, .045)),
    "hub_slouch": dict(pelvis=(0, .135, .109), chest=(-.011, .192, .306), neck=(-.021, .066, .626), head=(-.023, .004, .714), upperarm_l=(.169, .045, .518), lowerarm_l=(.189, -.060, .289), hand_l=(.080, -.269, .353), upperarm_r=(-.202, .052, .507), lowerarm_r=(-.294, .193, .319), hand_r=(-.310, -.027, .215),
                       thigh_l=(.110, .155, .086), calf_l=(.424, -.071, .263), foot_l=(.133, -.327, .066), thigh_r=(-.111, .124, .086), calf_r=(-.517, .043, .186), foot_r=(-.196, -.236, .096)),
    # his head on his arm on a desk, the feet under him
    "sakichi_sleep": dict(pelvis=(0, .133, .246), chest=(.003, .022, .406), neck=(.020, -.298, .481), head=(.079, -.377, .467), upperarm_l=(.194, -.268, .416), lowerarm_l=(.195, -.495, .349), hand_l=(-.047, -.530, .358), upperarm_r=(-.161, -.282, .442), lowerarm_r=(-.315, -.428, .337), hand_r=(-.142, -.601, .360),
                          thigh_l=(.102, .144, .247), calf_l=(.118, -.179, .012), foot_l=(.058, .210, .045), thigh_r=(-.102, .144, .247), calf_r=(-.118, -.179, .012), foot_r=(-.058, .210, .045)),
    # on his back, the head at +Y, knees a little drawn up
    "lies": dict(pelvis=(0, 0, .120), chest=(0, .220, .130), neck=(0, .500, .140), head=(0, .600, .150), upperarm_l=(.190, .420, .110), lowerarm_l=(.260, .180, .090), hand_l=(.100, .060, .220), upperarm_r=(-.190, .420, .110), lowerarm_r=(-.260, .180, .090), hand_r=(-.230, -.080, .080),
                 thigh_l=(.100, -.020, .120), calf_l=(.140, -.420, .240), foot_l=(.110, -.800, .080), thigh_r=(-.100, -.020, .120), calf_r=(-.150, -.430, .180), foot_r=(-.140, -.820, .080)),
}


# How wide the dressed body is in that pose: height, then the least and the greatest x and y, measured every ten centimetres on SK_Sakichi_D (hub_stand) and
# SK_genkei_keep (hub_kneel), sleeves and trousers included. It says where the front edges are pinned; what the cloth lies on is around().
WIDTHS = {
    "hub_stand": [(.10, -.156, .154, -.092, .079), (.30, -.196, .180, -.130, .054), (.40, -.222, .194, -.187, .033), (.50, -.229, .198, -.191, .160), (.60, -.222, .199, -.171, .183), (.70, -.275, .244, -.200, .170), (.80, -.269, .242, -.230, .168),
                  (.90, -.240, .247, -.300, .187), (1.00, -.248, .235, -.290, .180), (1.10, -.256, .222, -.215, .150), (1.20, -.255, .223, -.213, .143), (1.30, -.248, .214, -.200, .130), (1.38, -.190, .160, -.170, .050), (1.42, -.120, .095, -.140, .020)],
    "hub_kneel": [(.00, -.260, .260, -.300, .190), (.10, -.273, .279, -.325, .205), (.20, -.294, .296, -.347, .232), (.30, -.274, .269, -.348, .258), (.40, -.248, .248, -.220, .255), (.50, -.258, .258, -.079, .221), (.60, -.252, .251, -.076, .196),
                  (.70, -.244, .246, -.067, .186), (.77, -.215, .205, -.070, .160), (.82, -.120, .115, -.070, .125)],
}


def sliced(seat, gap):
    """A solid for drape(): points inside the measured slices go out sideways, `gap` further than the clothes."""
    T = np.array(WIDTHS[seat], float)

    def out(P):
        z = P[..., 2]
        x0, x1, y0, y1 = (np.interp(z, T[:, 0], T[:, k]) for k in range(1, 5))
        cx, cy, rx, ry = (x0 + x1) / 2, (y0 + y1) / 2, (x1 - x0) / 2 + gap, (y1 - y0) / 2 + gap
        a, b = (P[..., 0] - cx) / rx, (P[..., 1] - cy) / ry
        r = (np.abs(a) ** 2.5 + np.abs(b) ** 2.5) ** (1 / 2.5)
        inside = (r < 1) & (z < T[-1, 0] + 0.5 * gap)
        k = np.where(inside, 1 / np.maximum(r, 0.05), 1.0)
        Q = np.stack([cx + a * k * rx, cy + b * k * ry, z], -1)
        lid = inside & (z > T[-1, 0] - 0.05) & (r < 0.8)          # from above it is stopped by the shoulders, and not thrown to the side
        return np.where(lid[..., None], np.stack([P[..., 0], P[..., 1], np.full(z.shape, T[-1, 0] + 0.5 * gap)], -1), np.where(inside[..., None], Q, P))
    return out


WEARER = {"hub_stand": "SK_Sakichi_D", "hub_kneel": "SK_genkei_keep", "hub_slouch": "SK_genkei_last", "sakichi_sleep": "SK_Sakichi_D"}
TENTED = {"hub_stand": 1.209, "sakichi_sleep": 0.520}       # who has a sickle on his back under the cloth, and how high up
BRIDGED = 0.035                                         # cloth lies across every gap that is less than twice as wide as this


@functools.lru_cache(maxsize=None)
def around(seat, step=0.02, room=0.16):
    """How far every point near the dressed body is from him, in the pose itself: read from his own mesh, with the sickle on his back, the sandals and the hands. Loose hair does
    not count, it falls over the cloth. Returns the lowest corner, the step and the grid of distances; inside they are negative. Whoever changes the body builds the cloth again."""
    import bpy
    from mathutils import Vector
    from mathutils.bvhtree import BVHTree
    from mathutils.geometry import convex_hull_2d
    from mathutils.kdtree import KDTree
    import anim_bake
    import anim_body
    from anim_rig import Rig
    before = set(bpy.data.objects)
    rig = Rig(anim_bake.load_rig())
    body = anim_body.Body(WEARER[seat], rig)
    body.pose(anim_bake.bake(rig, next(c for c in anim_bake.all_clips() if c.name == seat)), 0)
    graph, V, F = bpy.context.evaluated_depsgraph_get(), [], []
    for o in body.meshes:
        now = o.evaluated_get(graph)
        mesh, base = now.to_mesh(), len(V)
        V += [now.matrix_world @ v.co for v in mesh.vertices]
        hair = {k for k, m in enumerate(mesh.materials) if m and "Hair" in m.name}
        F += [tuple(i + base for i in f.vertices) for f in mesh.polygons if f.material_index not in hair]
        now.to_mesh_clear()
    for o in set(bpy.data.objects) - before:
        bpy.data.objects.remove(o)
    tree = BVHTree.FromPolygons(V, F)
    used = np.array([V[i] for i in sorted({i for f in F for i in f})])
    low = np.floor((used.min(0) - room) / step) * step
    size = tuple(np.ceil((used.max(0) + room - low) / step).astype(int) + 1)
    D = np.array([(tree.find_nearest(Vector(low + step * np.array(i)), room) or (None,) * 4)[3] or room for i in np.ndindex(size)]).reshape(size)
    if seat in TENTED:                                  # over a thin thing that stands out behind him a cloth makes a tent, and a solver lets it slip through
        at = [low[k] + step * np.arange(size[k]) for k in range(3)]
        X, Y = np.meshgrid(at[0], at[1], indexing="ij")
        cells = []
        for z in at[2][at[2] < TENTED[seat]]:
            Q = used[(np.abs(used[:, 2] - z) < 0.05) & (used[:, 1] > -0.02)][:, :2]
            if len(Q) > 2:
                R = Q[convex_hull_2d([tuple(q) for q in Q])]
                e = np.roll(R, -1, axis=0) - R
                side = np.stack([e[k, 0] * (Y - R[k, 1]) - e[k, 1] * (X - R[k, 0]) for k in range(len(R))])
                within = (side >= 0).all(0) | (side <= 0).all(0)
                cells.append(np.stack([X[within], Y[within], np.full(within.sum(), z)], -1))
        cells = np.concatenate(cells)
        kd = KDTree(len(cells))
        for i, q in enumerate(cells):
            kd.insert(q, i)
        kd.balance()
        D = np.minimum(D, np.array([kd.find(low + step * np.array(i))[2] for i in np.ndindex(size)]).reshape(size))
    free = D > BRIDGED
    open_ = np.zeros(size, bool)
    for k in range(3):
        open_[tuple(slice(None) if j != k else [0, -1] for j in range(3))] = True
    open_[:, :, 0] = False                              # the ground is no way in
    open_ &= free
    while True:                                         # whatever the air does not reach is he
        more = open_.copy()
        for k in range(3):
            a, b = (tuple(slice(None) if j != k else c for j in range(3)) for c in (slice(1, None), slice(None, -1)))
            more[a] |= open_[b]
            more[b] |= open_[a]
        more &= free
        if (more == open_).all():
            break
        open_ = more
    near = np.argwhere(open_ & (D < BRIDGED + 2 * step))
    kd = KDTree(len(near))
    for i, q in enumerate(near):
        kd.insert(q * step, i)
    kd.balance()
    for q in np.argwhere(~open_):
        D[tuple(q)] = BRIDGED - (kd.find(q * step)[2] - 0.5 * step)
    return low, step, D


def off_him(seat, gap):
    """A solid for drape(): nothing comes nearer to him than `gap`."""
    low, step, D = around(seat)
    G = np.stack(np.gradient(D, step), -1)

    def out(P):
        q = (P - low) / step
        inside = ((q >= 0) & (q < np.array(D.shape) - 1.001)).all(-1)
        q = np.where(inside[..., None], q, 0)
        i = q.astype(int)
        t = q - i
        d, g = 0.0, 0.0
        for c in np.ndindex(2, 2, 2):
            w = np.prod(np.where(np.array(c), t, 1 - t), -1)
            k = tuple(i[..., a] + c[a] for a in range(3))
            d, g = d + w * D[k], g + w[..., None] * G[k]
        push = np.where(inside, np.clip(gap - d, 0, 0.05), 0)
        return P + push[..., None] * g / np.maximum(np.linalg.norm(g, axis=-1, keepdims=True), 1e-6)
    return out


def clear_of(seat, gap, P, rounds=8):
    solid = off_him(seat, gap)
    for _ in range(rounds):
        P = solid(P)
    return P


def beyond(seat, gap, P, way):
    """Moves points along `way` until nothing of him lies further out: a cloth that begins inside the bow of his sickle would come to rest there."""
    low, step, D = around(seat)
    t = np.arange(0, 0.60, 0.5 * step)
    Q = P[..., None, :] + t[:, None] * way[..., None, :]
    i = np.rint((Q - low) / step).astype(int)
    inside = ((i >= 0) & (i < D.shape)).all(-1)
    i = np.where(inside[..., None], i, 0)
    hit = inside & (D[i[..., 0], i[..., 1], i[..., 2]] < gap)
    far = np.where(hit.any(-1), (hit * t).max(-1) + 0.5 * step, 0)
    for _ in range(12):                                 # a tent and no spike
        H = np.pad(far, 1, mode="edge")
        far = np.maximum(far, (H[:-2, 1:-1] + H[2:, 1:-1] + H[1:-1, :-2] + H[1:-1, 2:]) / 4)
    return P + far[..., None] * way


def settled(seat, gap, G, rounds):
    """Smoothed, and out of him again where that pulled it in."""
    for _ in range(rounds):
        G = clear_of(seat, gap, calmed(G, 1), 3)
        G[..., 2] = np.maximum(G[..., 2], 0.008)
    return G


def body_of(seat, thick=0.0):
    """Joints of the pose, and what cloth does not go through: the slices of the clothed body with the neck and the head; for whoever lies, round bars."""
    J = {k: np.array(v, float) for k, v in SEATS[seat].items()}
    rod = red.solver().rod_solid
    head = [rod(J["neck"], J["head"], 0.074), rod(J["head"], J["head"] + unit(J["head"] - J["chest"]) * 0.09, 0.105)]
    if seat in WEARER:
        round_him = [sliced(seat, 0.010 + thick)] if seat == "hub_kneel" else []         # between his arms and his heels it would be drawn in and lie in pleats that go through each other
        return J, [*round_him, off_him(seat, 0.010 + thick)]
    bars = [rod(J["pelvis"], J["chest"], 0.155 + thick), rod(J["chest"], J["neck"], 0.150 + thick), *head]
    for s in "lr":
        bars += [rod(J["upperarm_" + s], J["lowerarm_" + s], 0.074 + thick), rod(J["lowerarm_" + s], J["hand_" + s], 0.062 + thick), rod(J["thigh_" + s], J["calf_" + s], 0.105 + thick), rod(J["calf_" + s], J["foot_" + s], 0.080 + thick)]
    return J, bars


def calmed(G, rounds=6, edge=0.6):
    """The solver folds a cloth as finely as its grid, and that looks like pinking shears."""
    for _ in range(rounds):
        H = np.pad(G, ((0, 0), (1, 1), (0, 0)), mode="reflect", reflect_type="odd")
        G = G + edge * ((H[:, :-2] + 2 * G + H[:, 2:]) / 4 - G)
        H = np.pad(G, ((1, 1), (0, 0), (0, 0)), mode="reflect", reflect_type="odd")
        G = G + edge * ((H[:-2] + 2 * G + H[2:]) / 4 - G)
    return G


@functools.lru_cache(maxsize=None)
def over_shoulders(seat, wide, high, firm, thick, open_front=0.13):
    """A cloth laid round somebody's shoulders from behind. Its upper edge runs from the left breast over the shoulder, round the neck and down on the right; the rest falls."""
    kit = red.solver()
    J, bars = body_of(seat, thick)
    n, m = 57, 49
    neck, chest = J["neck"], J["chest"]
    left, right = J["upperarm_l"], J["upperarm_r"]
    ahead = np.array([0, -1.0, 0])
    T = np.array(WIDTHS[seat], float)
    breast = lambda share, side: np.array([neck[0] + side * open_front * (0.92 + 0.08 * (1 - share)), np.interp(chest[2] + (neck[2] - chest[2]) * share, T[:, 0], T[:, 3]) - 0.022 - thick, chest[2] + (neck[2] - chest[2]) * share])
    edge = np.array([breast(0.25, 1), breast(0.65, 1), (neck + left) / 2 + ahead * 0.050 + [0, 0, 0.055],
                     neck + [0.085, 0.040, 0.020], neck + [0, 0.105, 0.012], neck + [-0.085, 0.040, 0.020], (neck + right) / 2 + ahead * 0.050 + [0, 0, 0.055], breast(0.65, -1), breast(0.25, -1)])
    path = catmull(edge, 24)
    run = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(path, axis=0), axis=1))])
    u = np.linspace(0, 1, n)
    slack = run[-1] / wide                              # what the edge is too long for hangs in front, below the first pin
    E = np.stack([np.interp(u, np.linspace(0, 1, len(path)) if slack >= 1 else np.interp(run / run[-1], [0, 1], [0.5 - slack / 2, 0.5 + slack / 2]), path[:, k]) for k in range(3)], -1)
    hang = np.maximum(0, np.abs(u - 0.5) - min(slack, 1) / 2) * wide
    E[:, 2] -= hang
    out = unit((E - (neck + chest) / 2) * [1, 1, 0])
    V = np.linspace(0, 1, m)[None, :, None]
    far = np.interp((1 - V) * high, [0, 0.12, 0.40, 1.2], [0, 0.10, 0.22, 0.34])         # it begins as it will hang, only wider: from a sheet held out flat it swings through him
    P = E[:, None] + far * out[:, None] - (1 - V) * high * np.array([0, 0, 0.93])
    if seat != "hub_stand":
        long = np.maximum(0, 0.012 - P[..., 2:])        # what is too long for somebody who kneels lies on the ground behind him
        P = P + long * out[:, None] + long * np.array([0, 0, 1.0])
    behind = out[:, 1] > 0.3                            # not in front: stretched round his knees it would snap back through him
    P[behind] = beyond(seat, 0.010 + thick, P[behind], np.broadcast_to(out[behind, None], P[behind].shape))
    E = clear_of(seat, 0.010 + thick, E)
    for _ in range(12):                                 # its own collar would leave a notch in the nape
        E[1:-1] = clear_of(seat, 0.010 + thick, (E[:-2] + 2 * E[1:-1] + E[2:]) / 4, 2)
    P[:, -1] = E
    pins = [(u[i] * wide, high, tuple(E[i])) for i in range(0, n, 4) if hang[i] < 0.02]
    G = kit.drape(P, (wide, high), pins, kit.Fall(0.008, tuple(bars), 0.55), (260, 150, 80), firm, 0.25, None, None, 3, air=0.975)
    return settled(seat, 0.010 + thick, G, 5)


@functools.lru_cache(maxsize=None)
def over_body(seat, wide, high, firm, thick, at, up):
    """A cloth spread over somebody from in front or from above. `at`: where its middle begins, `up`: the way from its lower to its upper edge."""
    kit = red.solver()
    J, bars = body_of(seat, thick)
    n, m = 57, 57
    up = unit(np.array(up, float))
    U, V = np.meshgrid(np.linspace(-0.5, 0.5, n), np.linspace(-0.5, 0.5, m), indexing="ij")
    P = np.array(at, float) + U[..., None] * wide * np.array([1.0, 0, 0]) + V[..., None] * high * up
    P[..., 2] += 0.010 * np.sin(U * 17) * np.sin(V * 11)
    if seat != "lies":                                  # a hem that somebody pushed together when he tucked it in, and not a board on the floor
        fold = smoothstep(0.05, -0.45, V) * noise(np.stack([U * 7, V * 1.2, 0 * U], -1), 1.0, 77)
        P += fold[..., None] * np.array([0, 0.10, 0.09])
    pins = []
    if seat != "lies":                                  # tucked in at both shoulders
        for s, side in (("l", 1), ("r", -1)):
            x = side * 0.36
            pins.append(((0.5 + x * 0.55) * wide, high, tuple((J["neck"] * 0.45 + J["upperarm_" + s] * 0.55) + np.array([0, -0.030, 0.098 + thick]))))
        pins.append((0.5 * wide, high, tuple(J["neck"] * 0.80 + J["chest"] * 0.20 + [0, -0.150 - thick, 0.0])))
    if seat in WEARER:
        pins = [(u, v, tuple(clear_of(seat, 0.010 + thick, np.array(at)))) for u, v, at in pins]
    G = kit.drape(P, (wide, high), pins, kit.Fall(0.010, tuple(bars), 0.75), (300, 170, 90), firm, 0.25, None, None, 3, air=0.97)
    return settled(seat, 0.010 + thick, G, 7) if seat in WEARER else calmed(G, 7)


SLEEPERS_DESK = ((-0.575, 0.575), (-0.71, -0.29), 0.29)   # the desk of the last hall under the one who sleeps over it: x, y, height


@functools.lru_cache(maxsize=None)
def over_back(seat, wide, high, firm, thick):
    """A cloth laid over somebody from behind who sleeps with his head on a desk: its upper edge lies over his shoulders, the rest over his back, down at his sides and on the floor behind him."""
    kit = red.solver()
    J, bars = body_of(seat, thick)
    n, m = 57, 57
    U, V = np.meshgrid(np.linspace(-0.5, 0.5, n), np.linspace(0, 1, m), indexing="ij")
    nape, left, right = J["neck"], J["upperarm_l"], J["upperarm_r"]
    top = max(nape[2], left[2], right[2]) + 0.17
    P = np.stack([nape[0] + U * wide, nape[1] - 0.04 + (1 - V) * high, np.full(U.shape, top) + 0.006 * np.sin(U * 17) * np.sin(V * 11)], -1)
    (x0, x1), (y0, y1), z1 = SLEEPERS_DESK

    def desk(Q):
        inside = (Q[..., 0] > x0) & (Q[..., 0] < x1) & (Q[..., 1] > y0) & (Q[..., 1] < y1 + thick) & (Q[..., 2] < z1 + thick)
        up, back = z1 + thick - Q[..., 2], y1 + thick - Q[..., 1]
        out = Q.copy()
        out[..., 2] = np.where(inside & (up <= back), z1 + thick, Q[..., 2])
        out[..., 1] = np.where(inside & (up > back), y1 + thick, Q[..., 1])
        return out
    pins = []
    for share, at in ((0.0, nape + [0, 0.045, 0.085]), (0.45, left + [-0.045, -0.010, 0.100]), (-0.45, right + [0.045, -0.010, 0.100])):
        pins.append((wide / 2 + share * 2 * abs(left[0] - nape[0]) * 1.12, high, tuple(clear_of(seat, 0.012 + thick, np.array(at)))))
    G = kit.drape(P, (wide, high), pins, kit.Fall(0.010, (*bars, desk), 0.75), (320, 180, 100), firm, 0.25, None, None, 3, air=0.97)
    return settled(seat, 0.010 + thick, G, 6)


def cloth(a, G, size, mat, thickness, key, lining="", quilt=0.0, tone=0.5, dirt=0.08, hem=0.02, collar=0.0):
    """The fallen cloth with its two skins; `lining`: the inner one is of another stuff; `quilt`: distance of the quilting seams, whose bulges it gets;
    `collar`: so much of its upper edge has no lining."""
    i, j = (np.unique(np.r_[np.arange(0, k, a.pick(1, 2, 5)), k - 1]) for k in G.shape[:2])
    if a.detail == 0:                                   # one step finer than it was solved
        fine = lambda H: np.concatenate([np.stack([H[:-1], (H[:-1] + H[1:]) / 2], 1).reshape(-1, *H.shape[1:]), H[-1:]])
        H = fine(np.swapaxes(fine(np.swapaxes(calmed(G, 1), 0, 1)), 0, 1))
    else:
        H = G[np.ix_(i, j)]
    u, v = np.meshgrid(np.linspace(0, size[0], H.shape[0]), np.linspace(0, size[1], H.shape[1]), indexing="ij")
    N = unit(np.cross(np.gradient(H, axis=0), np.gradient(H, axis=1)))
    N = N if N[..., 2].mean() + 0.2 * (N * (H - H.mean((0, 1)))).sum(-1).mean() > 0 else -N
    puff = quilt and np.abs(np.sin(np.pi * u / quilt)) ** 0.5
    H = H + N * np.asarray(0.007 * puff if quilt else 0 * u)[..., None]
    edge = np.minimum(np.minimum(u, size[0] - u), np.minimum(v, size[1] - v))
    shade = np.clip(tone - 0.22 * smoothstep(hem, hem * 0.5, edge) + 0.18 * noise(np.stack([u * 4, v * 4, 0 * u], -1), 1.0, 9) - (0.25 * (1 - puff) if quilt else 0), 0, 1)
    soil = np.clip(dirt + 0.12 * fbm(H, 5.0, 3, 4) + 0.22 * smoothstep(0.05, 0.012, H[..., 2]), 0, 0.5)
    uv = np.stack([u, v], -1)
    flip = np.cross(H[1, 1] - H[0, 1], H[0, 2] - H[0, 1]) @ N[0, 1] < 0
    turn = (lambda X: X[::-1]) if flip else (lambda X: X)
    slab(a, turn(H), thickness if not lining else thickness * 0.55, turn(uv) / TILES[layout(mat)], mat, tone=np.tile(turn(shade).reshape(-1), 2), dirt=np.tile(turn(soil).reshape(-1), 2))
    if lining:
        k = int((v[0] < size[1] - collar - 1e-6).sum()) if collar else H.shape[1]          # round a neck it would come out through the outer skin
        some = 2 if a.detail == 0 else 1
        slab(a, turn((H - N * thickness * 0.75)[::some, :k:some]), thickness * 0.55, turn(uv[::some, :k:some]) / TILES[layout(lining)], lining, tone=0.45, dirt=0.08)
    return H, N


NIGHT_COAT = dict(mat="ClothBlack", thickness=0.016, lining="ClothMist", quilt=0.115, tone=0.55, dirt=0.03)


def coat_shoulders(a):
    """The thick garment of chapter 4, that somebody laid over Sakichi while he slept. Now Genkei has it over his shoulders at the desk. For the pose hub_kneel."""
    cloth(a, over_shoulders("hub_kneel", 1.10, 0.92, 0.12, 0.020), (1.10, 0.92), key="coat", collar=0.11, **NIGHT_COAT)


def coat_cover(a):
    """The same, spread over him by Sakichi when he sits against the post. For the pose hub_slouch and whatever sits like it."""
    cloth(a, over_body("hub_slouch", 1.50, 1.02, 0.05, 0.022, (0, -0.26, 0.92), (0, 0.80, 0.30)), (1.50, 1.02), key="cover", collar=0.06, **NIGHT_COAT)


def coat_folded(a):
    """The same, folded in four beside the desk, very neatly: one quilted cloth that turns back over a round edge three times. Pivot: the middle of its underside."""
    W, D, lift = 0.46, 0.33, 0.027
    way = []                                            # seen from the side, y and z of the middle of the cloth
    for k in range(4):
        back = 1 if k % 2 else -1
        z, depth = 0.013 + lift * k, D / 2 - 0.004 * k - (0.006 if k == 1 else 0)
        way += [(-back * q * depth * 0.90, z + 0.0035 * (1 - (q * 0.9) ** 2) - 0.0015 * k) for q in np.linspace(-1, 1, a.pick(9, 6, 3))]
        if k < 3:
            way += [(-back * (0.90 * depth + lift * 0.62 * math.sin(t)), z + lift / 2 * (1 - math.cos(t))) for t in np.linspace(0, math.pi, a.pick(7, 5, 3))[1:-1]]
    way = np.array(way)
    run = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(way, axis=0), axis=1))])
    t = np.gradient(way, axis=0)
    out = unit(np.stack([t[:, 1], -t[:, 0]], -1))
    u = np.linspace(-1, 1, a.pick(31, 17, 6))
    level = np.interp(way[:, 1], [0, 0.11], [0, 1])
    quilt = np.abs(np.sin((u * W / 2 + 0.03) * np.pi / 0.115)) ** 0.5
    end = smoothstep(1.0, 0.90, np.abs(u))
    wave = noise(np.stack(np.broadcast_arrays(u[:, None] * 2.2, run[None] * 5.0, 0 * run[None]), -1), 1.0, 31)
    G = np.empty((len(u), len(way), 3))
    G[..., 0] = u[:, None] * W / 2 * (1 + 0.012 * noise(np.stack([run * 6, 0 * run, 0 * run], -1), 1.0, 32))[None] + 0.004 * wave
    puff = (0.0022 * quilt - 0.0030 * (1 - end))[:, None]
    for c in (0, 1):
        G[..., 1 + c] = way[None, :, c] - puff * out[None, :, c]
    G[..., 2] += 0.0030 * wave * level[None] - 0.0060 * level[None] * np.abs(u[:, None]) ** 3
    uv = np.stack(np.broadcast_arrays(u[:, None] * W / 2, run[None]), -1) / TILES[layout("ClothBlack")]
    tone = np.clip(0.58 - 0.28 * (1 - quilt)[:, None] - 0.15 * (1 - end)[:, None] + 0.10 * wave, 0, 1)
    slab(a, G, 0.0205, uv, "ClothBlack", tone=np.tile(tone.reshape(-1), 2), dirt=0.05)
    # The lining shows as a narrow band where the collar was laid in on top.
    x = np.linspace(-0.92, 0.92, a.pick(25, 13, 5)) * W / 2
    v = np.linspace(-1, 1, a.pick(5, 3, 2))
    B = np.stack(np.broadcast_arrays(x[:, None], 0.060 + 0.030 * v[None] + 0.004 * np.sin(x * 9)[:, None], 0.1085 + 0.0055 * (1 - v[None] ** 2) - 0.0060 * np.abs(x[:, None] / (W / 2)) ** 3), -1)
    slab(a, B, 0.0060, np.stack(np.broadcast_arrays(x[:, None], v[None] * 0.030), -1) / TILES[layout("ClothMist")], "ClothMist", tone=0.45, dirt=0.05)
    a.ucx_box((0, 0, 0.056), (W, D, 0.112))


def names_on(a, H, N, size, key, columns, high, thread="HempWhite", skip=0.12):
    """The names that the women sewed on the red banner: seen, and not read."""
    if a.detail < 2:
        G = H
        side = 1 if np.cross(G[1, 1] - G[0, 1], G[0, 2] - G[0, 1]) @ N[0, 1] > 0 else -1
        written(a, G, size, columns, high, thread, key, lift=0.0042, bold=0.12, side=side, skip=skip, first=0.04)


def red_cloak(a):
    """The red banner as a blanket round Sakichi's shoulders, at the river. The names are outside. For the pose hub_stand; it hangs from the upper back."""
    size = (1.62, 1.12)
    H, N = cloth(a, over_shoulders("hub_stand", *size, 0.07, 0.012, 0.12), size, "ClothRed", 0.0045, "red cloak", tone=0.42, dirt=0.12)
    names_on(a, H, N, size, "red cloak", 13, 0.072)


def red_cover(a):
    """The same banner, laid over him by Alin when he has fallen asleep over the ledger. For the pose sakichi_sleep; the names lie outside, and nobody reads them."""
    size = (1.62, 1.12)
    H, N = cloth(a, over_back("sakichi_sleep", *size, 0.07, 0.012), size, "ClothRed", 0.0045, "red cover", tone=0.42, dirt=0.12)
    names_on(a, H, N, size, "red cloak", 13, 0.072)


def red_blanket(a):
    """The war coat of a red soldier over somebody with a fever. For whoever lies on his back with the head at +Y, 0.60 m from the origin."""
    size = (1.12, 1.24)
    cloth(a, over_body("lies", *size, 0.12, 0.015, (0, -0.12, 0.52), (0, 1.0, 0.02)), size, "ClothRed", 0.006, "red blanket", lining="ClothOchre", tone=0.40, dirt=0.16)


# Behind the paper --------------------------------------------------------------------------------------------------------------------------
def shadow(a, who):
    """Whoever stands behind a paper window: a flat dark shape a hand's breadth behind it. The people of the shut town open to nobody; one sees that they are there.
    The origin is the floor below them, the paper is at -Y."""
    q = np.linspace(0, 2 * math.pi, a.pick(40, 22, 12), endpoint=False)

    def blob(x, z, w, h, power=2.0):
        c, s = np.cos(q), np.sin(q)
        return np.stack([x + w * np.sign(c) * np.abs(c) ** (2 / power), 0 * q, z + h * np.sign(s) * np.abs(s) ** (2 / power)], -1)
    shapes = {
        "woman": [blob(0.0, 1.38, 0.085, 0.112), blob(0.010, 1.520, 0.052, 0.040), blob(0.0, 1.225, 0.045, 0.09), blob(0.0, 0.62, 0.225, 0.62, 2.8), blob(0.17, 0.98, 0.075, 0.23)],
        "mother": [blob(-0.10, 1.35, 0.084, 0.112), blob(-0.085, 1.485, 0.054, 0.040), blob(-0.10, 1.20, 0.045, 0.09), blob(-0.10, 0.60, 0.220, 0.60, 2.8), blob(0.225, 0.80, 0.078, 0.094), blob(0.225, 0.34, 0.125, 0.36, 2.8), blob(0.085, 0.93, 0.13, 0.055)],
        "old": [blob(0.09, 1.10, 0.082, 0.106), blob(0.03, 1.03, 0.075, 0.07), blob(-0.04, 0.56, 0.215, 0.55, 2.6), blob(0.225, 0.62, 0.012, 0.62, 4.0), blob(0.13, 0.86, 0.12, 0.05)],
    }[who]
    for k, P in enumerate(shapes):
        V = np.concatenate([P + [0, 0.002 * k, 0], P + [0, 0.002 * k + 0.0015, 0]])
        m = len(P)
        F = [tuple(range(m)), tuple(range(2 * m - 1, m - 1, -1))]
        uv = np.concatenate([V[list(f)][:, [0, 2]] for f in F]) / TILES[layout("HempBlack")]
        a.add(V, F, uv, "HempBlack", tone=0.3, dirt=0.0)


DESK = "middle of its underside; the reader sits at -Y"
OVER = "the ground between his feet, -Y in front of him; it has fallen over the pose "
KIT = {
    "SM_GenkeiSpear_A": (genkei_spear, 14000, "main hand grip, tip to +X, the butt to -X; the left hand holds 0.70 m behind the pivot"),
    "SM_GenkeiBanner_A": (genkei_banner, 24000, red.GROUND + "+Z, the cloth to +X"),
    "SM_GenkeiBannerDown_A": (genkei_banner_down, 24000, red.GROUND + "+X, the cloth to +Y"),
    "SM_NameRoll_A": (name_roll, 9000, "left hand grip on the upper rod, the paper hangs to -Z, its writing to +Y"),
    "SM_Clapper_A": (clapper, 3000, "right hand grip, both sticks along X"),
    "SM_InkStone_A": (ink_stone, 3000, DESK),
    "SM_LedgerOpen_A": (ledger_open, 16000, DESK),
    "SM_NamePage_A": (page, 2500, "the hand that holds its lower edge; the writing to -Y, the top to +Z"),
    "SM_NamePage_B": (functools.partial(page, key="page b", columns=3, high=0.030, bend=-0.014, torn=True), 3500, "the hand that holds its lower edge; the writing to -Y, the top to +Z"),
    "SM_OilPaper_A": (oil_paper, 6000, DESK),
    "SM_BowlPair_A": (two_bowls, 5000, DESK),
    "SM_RiceBalls_A": (rice_balls, 5000, DESK),
    "SM_Dice_A": (dice, 1600, "the ground between both"),
    "SM_Plug_A": (plug, 2000, "the middle of the stopper, its thick end to +Z"),
    "SM_Crutch_A": (crutch, 4000, "its foot, the fork to +Z"),
    "SM_BoatPole_A": (boat_pole, 2500, "the upper hand, 1.45 m above the deck; the foot to -Z"),
    "SM_Rabbit_A": (rabbit, 20000, "under its belly, the head to +X"),
    "SM_ThickCoatShoulders_A": (coat_shoulders, 66000, OVER + "hub_kneel"),
    "SM_ThickCoatCover_A": (coat_cover, 66000, OVER + "hub_slouch"),
    "SM_ThickCoatFolded_A": (coat_folded, 7000, "middle of its underside"),
    "SM_RedCloak_A": (red_cloak, 60000, OVER + "hub_stand"),
    "SM_RedCover_A": (red_cover, 60000, OVER + "sakichi_sleep"),
    "SM_RedBlanket_A": (red_blanket, 66000, "the ground under his hips, the head to +Y"),
    "SM_PaperShadow_A": (functools.partial(shadow, who="woman"), 800, "the floor below; the paper is at -Y"),
    "SM_PaperShadow_B": (functools.partial(shadow, who="mother"), 800, "the floor below; the paper is at -Y"),
    "SM_PaperShadow_C": (functools.partial(shadow, who="old"), 800, "the floor below; the paper is at -Y"),
}
