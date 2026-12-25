"""What the night road and the powder store need: a keg with a warning on it, a stove for a whole company, a leaf of a village gate, a torch, a bit of match, and the moon.
And what lies in Sugino in the week after the harvest: rice bales piled for the carriers, sheaves of straw, a straw mat for the floor of a house,
the paper lanterns of those who carry,
and the zelkova of its gate with leaves that one can stand beneath.
See build_room_kit.py."""
import math

import hata_mesh
import numpy as np

import assets_environment
from hata_mesh import blades, fbm, lashing, quad_uv, rng, rock, rope, slab, smoothstep, tube, unit
from room_kit_lime import _firepot, _patch, block, crisp, dust, log, moved, ribbon, rubble, timber, tub, turned
from room_kit_village import lathe

hata_mesh.LAYOUT.update({"RoomMoon": "Linen", "RoomMoonDark": "Linen", "RoomOil": "LacquerBlack", "RoomClay": "MudWall", "RoomIronPot": "IronForged", "RoomLanternPaper": "Linen"})


def _on_barrel(a, strokes, r0, r1, H, mat, lift, tone=0.6, turn=0.0):
    """Brush strokes on the staves of a keg. Every stroke is a list of (metres along the round side, height, half width)."""
    for stroke in strokes:
        P = np.array(stroke, float)
        t = np.linspace(0, 1, 5 * (len(P) - 1) + 1) * (len(P) - 1)
        P = np.stack([np.interp(t, np.arange(len(P)), P[:, k]) for k in range(3)], -1)
        way = np.gradient(P[:, :2], axis=0)
        way /= np.linalg.norm(way, axis=1, keepdims=True)
        side = np.stack([-way[:, 1], way[:, 0]], -1) * P[:, 2:]
        rows = []
        for edge in (P[:, :2] - side, P[:, :2] + side):
            r = r0 + (r1 - r0) * edge[:, 1] / H + lift
            q = edge[:, 0] / r - math.pi / 2 + turn                     # the middle of the picture looks to -Y
            rows.append(np.stack([r * np.cos(q), r * np.sin(q), edge[:, 1]], -1))
        ribbon(a, np.stack(rows, 1), mat, tone=tone)


def keg_crossed(a):
    """An empty powder keg on its side, the lid beside it. Somebody painted a fire on it, and somebody crossed the fire out: for those who cannot read."""
    crisp(a, 40)
    r0, r1, H = 0.225, 0.258, 0.68
    tub(a, (0, 0, 0), r0, r1, H, "staves", 18, "LimeStave", (0.10, 0.50, 0.90), 0.05, 0.022)
    # Three tongues of flame, drawn from below in one go each, and the two strokes through them.
    fire = [[(-0.120, 0.20, 0.016), (-0.150, 0.31, 0.026), (-0.095, 0.42, 0.018), (-0.110, 0.50, 0.003)], [(-0.045, 0.19, 0.018), (-0.055, 0.33, 0.030), (0.014, 0.47, 0.023), (-0.010, 0.605, 0.003)],
            [(0.045, 0.19, 0.018), (0.082, 0.31, 0.028), (0.062, 0.42, 0.020), (0.108, 0.53, 0.003)], [(0.110, 0.21, 0.014), (0.158, 0.30, 0.021), (0.142, 0.38, 0.013), (0.168, 0.44, 0.003)], [(-0.150, 0.195, 0.013), (0.0, 0.165, 0.022), (0.155, 0.20, 0.010)]]
    cross = [[(-0.190, 0.165, 0.013), (-0.02, 0.36, 0.016), (0.185, 0.585, 0.008)], [(0.190, 0.185, 0.015), (0.02, 0.38, 0.014), (-0.180, 0.600, 0.007)]]
    for turn in (0.0, -math.pi / 2):                             # twice, so that it is read from both sides
        _on_barrel(a, fire, r0, r1, H, "ClothRed", 0.0022, 0.8, turn)
        _on_barrel(a, cross, r0, r1, H, "LimeWhite", 0.0040, 0.75, turn)
    dust(a, 0.25, 0.4, 0.2, 0.08)
    lie = np.array([[0, 0, 1.0], [1, 0, 0], [0, 1.0, 0]])        # along X, the picture to -Z ...
    roll = math.radians(-142)                                     # ... and rolled up until it can be read from -Y
    c, s = math.cos(roll), math.sin(roll)
    moved(a, 0, np.array([[1, 0, 0], [0, c, -s], [0, s, c]]) @ lie, (-0.33, 0, 0.272))
    log(a, (0.56, -0.30, 0.012), (0.575, -0.295, 0.036), 0.236, 0.236, "LimeStave", "lid", sides=(18, 10, 6), bow=0, rough=0)
    g = rng(a.name, "powder")                                     # the last of what was in it
    n = 60
    far = np.abs(g.normal(0, 0.10, n))
    way = g.uniform(-1.2, 1.2, n)
    rubble(a, np.stack([0.40 + far * np.cos(way), 0.02 + 1.2 * far * np.sin(way), 0 * far + 0.004], -1), g.uniform(0.012, 0.045, n), "WoodCharred", "powder", 1, tone=(0.0, 0.15))
    a.ucx_box((0.01, 0, 0.27), (0.70, 0.50, 0.52))


def _pot(a, centre, r, h, key, lid=None):
    centre = np.asarray(centre, float)
    lathe(a, [(0.10 * r, -0.62 * h), (0.62 * r, -0.50 * h), (0.93 * r, -0.12 * h), (0.97 * r, 0.30 * h), (1.12 * r, 0.34 * h), (1.12 * r, 0.38 * h), (0.92 * r, 0.38 * h), (0.88 * r, 0.10 * h), (0.80 * r, 0.02 * h)], "RoomIronPot", centre, (32, 16, 9), caps=(True, False), rough=0.004, tone=0.4)
    t = np.linspace(0, 2 * math.pi, 24, endpoint=False)
    ring = np.stack([0.86 * r * np.cos(t), 0.86 * r * np.sin(t), np.full(24, 0.12 * h)], -1) + centre
    ring[:, 2] += 0.010 * np.sin(5 * t)
    a.add(ring, [tuple(range(24))], ring[:, :2] / 0.7, "StrawGold", tone=0.85)                       # millet porridge
    if lid:
        off, tilt = lid
        for k in range(4):
            w = 2 * r / 4
            x = -r + w * (k + 0.5)
            half = math.sqrt(max(0.05, (1.05 * r) ** 2 - x * x))
            p = lambda y: centre + [x + off[0], y * math.cos(tilt) + off[1], 0.40 * h + off[2] + y * math.sin(tilt)]
            timber(a, p(-half), p(half), w - 0.004, 0.022, "WoodPale", (key, "lid", k), bevel=0.004, wear=0.002, bow=0, tone=0.35 + 0.1 * (k % 2))
        for y in (-0.45 * r, 0.45 * r):
            timber(a, centre + [off[0] - 0.7 * r, y * math.cos(tilt) + off[1], 0.40 * h + off[2] + 0.024 + y * math.sin(tilt)], centre + [off[0] + 0.7 * r, y * math.cos(tilt) + off[1], 0.40 * h + off[2] + 0.024 + y * math.sin(tilt)], 0.045, 0.030, "WoodDark", (key, "grip", y), bevel=0.005, bow=0)


def stove(a):
    """A field stove for forty men, 3.3 m along X and 1.1 m deep: lumps of limestone set in clay, three mouths to -Y, two iron pots, the third hole empty.
    The fire of the left mouth is at (-1.05, -0.25, 0.20), that of the middle one at (0, -0.25, 0.20); the right one has gone out."""
    crisp(a, 34)
    g = rng(a.name)
    top = 0.66
    for i, x in enumerate((-1.60, -0.525, 0.525, 1.60)):          # piers of two or three lumps each
        for j, (z0, z1) in enumerate(((-0.10, 0.27), (0.27, 0.50))):
            for m, y in enumerate((-0.30, 0.22)):
                block(a, (x + g.uniform(-.02, .02), y + g.uniform(-.02, .02), (z0 + z1) / 2), (0.34 + g.uniform(-.03, .05), 0.52, z1 - z0 + 0.01), "LimeRockWarm", ("pier", i, j, m), 6, bevel=0.05, chips=8, rough=0.03, matrix=turned(g.uniform(-.08, .08)), tone=g.uniform(0.25, 0.5))
    for i, x in enumerate((-1.06, 0.0, 1.06)):                    # the back, black from smoke, and the lintels
        block(a, (x, 0.42, 0.24), (0.86, 0.16, 0.60), "LimeRockBurnt", ("back", i), 6, bevel=0.03, chips=4, tone=0.1)
        block(a, (x, -0.40, 0.555), (0.96, 0.26, 0.19), "LimeRockWarm", ("lintel", i), 7, bevel=0.035, chips=7, rough=0.02, matrix=turned(0, g.uniform(-.02, .02)), tone=0.3)
        n = 12                                                     # soot licks up from every mouth
        t = np.linspace(math.pi * 0.04, math.pi * 0.96, n)
        arch = np.stack([x + 0.33 * np.cos(t), 0 * t - 0.555, 0.40 + 0.20 * np.sin(t)], -1)
        inner = np.stack([x + 0.30 * np.cos(t), 0 * t - 0.548, 0.40 + 0.03 * np.sin(t)], -1)
        ribbon(a, np.stack([arch, inner], 1), "WoodCharred", tone=0.05)
    # Clay smeared over the top, open where the pots sit.
    x, y = np.meshgrid(np.linspace(-1.83, 1.83, 75), np.linspace(-0.57, 0.55, 25), indexing="ij")
    P = np.stack([x, y, 0 * x], -1)
    edge = np.maximum(smoothstep(1.60, 1.86, np.abs(x)), smoothstep(0.38, 0.58, np.abs(y + 0.01)))
    z = top + 0.028 * fbm(P + 3, 2.2, 3, 4) - 0.20 * edge ** 2
    hole = np.min([np.hypot(x - c, y) for c in (-1.06, 0.0, 1.06)], 0)
    z = z + 0.045 * np.exp(-((hole - 0.42) / 0.07) ** 2) - 0.45 * smoothstep(0.375, 0.31, hole)
    V = np.stack([x + 0.02 * fbm(P + 9, 2.0, 2, 5), y, z], -1).reshape(-1, 3)
    i, j = np.meshgrid(np.arange(74), np.arange(24), indexing="ij")
    Q = np.stack([i * 25 + j, (i + 1) * 25 + j, (i + 1) * 25 + j + 1, i * 25 + j + 1], -1).reshape(-1, 4)
    a.add(V, Q, V[Q.reshape(-1), :2] / 1.7, "RoomClay", tone=np.clip(0.55 - 0.5 * np.exp(-((hole.reshape(-1) - 0.36) / 0.12) ** 2) + 0.2 * fbm(V, 2.5, 2, 6), 0.02, 1))
    _pot(a, (-1.06, 0, top + 0.10), 0.375, 0.46, "big", lid=((0.13, 0.10, 0.03), 0.10))
    _pot(a, (0.0, 0, top + 0.08), 0.355, 0.40, "small")
    log(a, (0.10, -0.06, top + 0.12), (0.34, -0.34, top + 0.50), 0.013, 0.011, "WoodPale", "ladle", sides=(7, 5, 4), bow=0.01)
    # Embers, ash, and the ends of the wood that is being pushed in.
    for k, x in enumerate((-1.05, 0.0, 1.06)):
        n = 26 if k < 2 else 8
        rubble(a, np.stack([x + g.uniform(-0.24, 0.24, n), g.uniform(-0.40, 0.18, n), 0 * np.arange(n) + 0.03], -1), g.uniform(0.05, 0.11, n), "WoodCharred", ("coal", k), 2, 0.2, (0.0, 0.2))
        if k < 2:
            for m in range(16):
                rock(a, (x + g.uniform(-0.20, 0.20), g.uniform(-0.34, 0.10), 0.085), g.uniform(0.035, 0.075, 3), "LimeGlow", ("ember", k, m), (3, 2, 2), cuts=4)
            for m in range(4):
                p = np.array([x - 0.16 + 0.11 * m, -0.92 + 0.10 * (m % 2) - 0.12 * (k == 0), 0.06 + 0.03 * (m % 3)])
                log(a, p, p + [0.03 * (m - 1.5), 0.80, 0.07], 0.036 + 0.006 * (m % 2), 0.032, "BarkCedar", ("wood", k, m), sides=(8, 6, 4), end="WoodPale", bow=0.01)
    ash = np.stack([g.uniform(-1.5, 1.5, 40), g.uniform(-1.05, -0.60, 40), np.zeros(40)], -1)
    rubble(a, ash, g.uniform(0.015, 0.05, 40), "WoodCharred", "crumbs", 2, tone=(0.0, 0.5))
    dust(a, 0.35, 0.35, 0.25, 0.10)
    a.ucx_box((0, 0, 0.36), (3.6, 1.12, 0.74))


def gate_leaf(a):
    """One leaf of a village gate, 1.5 m along +X from its pivot and 2.45 m high, outside to -Y. It turns on a wooden pin in a stone with a hole, and the pin shines with fresh oil."""
    H, W = 2.45, 1.50
    log(a, (0.0, 0, 0.02), (0.0, 0, H + 0.16), 0.062, 0.058, "WoodDark", "pivot", sides=(14, 8, 5), bow=0.0, rough=0.004)
    x = 0.055
    widths = (0.235, 0.215, 0.25, 0.225, 0.24, 0.245)
    for k, w in enumerate(widths):
        low, high = 0.09 + 0.012 * (k % 3), H - 0.015 * ((k * 2) % 3)
        timber(a, (x + w / 2, 0, low), (x + w / 2, 0, high), w - 0.007, 0.036, "WoodGrey", ("board", k), up=(0, -1, 0), bevel=0.005, wear=0.004, bow=0.002, tone=0.3 + 0.1 * (k % 4))
        x += w
    for k, z in enumerate((0.36, 1.22, 2.12)):
        timber(a, (-0.03, 0.052, z), (W - 0.03, 0.052, z), 0.066, 0.115, "WoodDark", ("batten", k), bevel=0.008, wear=0.003, tone=0.35)
        for m in range(6):
            tube(a, [(0.17 + 0.235 * m, -0.028, z), (0.17 + 0.235 * m, -0.016, z)], 0.013, "IronRust", ("nail", k, m), 7)
    timber(a, (0.10, 0.056, 0.46), (W - 0.12, 0.056, 2.02), 0.040, 0.085, "WoodDark", "brace", bevel=0.007, tone=0.35)
    for z in (1.02, 1.42):                                        # what holds the bar at night
        timber(a, (W - 0.24, 0.13, z - 0.075), (W - 0.24, 0.13, z + 0.075), 0.09, 0.11, "WoodDark", ("bracket", z), bevel=0.006)
    rock(a, (0, 0, -0.03), (0.44, 0.40, 0.17), "Stone", "socket", (10, 6, 3), cuts=6, rough=0.02, tone=0.45)
    # The oil: a dark wet collar on the pin, a run down the stone, a drop on the ground.
    t = np.linspace(0, 2 * math.pi, 15)
    tube(a, [(0, 0, 0.048), (0, 0, 0.12), (0, 0, 0.17)], [0.069, 0.0655, 0.0635], "RoomOil", "collar", 16, caps=(False, False), tone=0.3)
    for k, (cx, cy, z, r) in enumerate(((0.02, -0.02, 0.0580, 0.105), (0.05, -0.27, 0.006, 0.055))):
        wave = r * (1 + 0.18 * np.sin(3 * t + k) + 0.10 * np.sin(5 * t))
        P = np.stack([cx + wave * np.cos(t), cy + wave * np.sin(t), 0 * t + z], -1)[:-1]
        a.add(P, [tuple(range(len(P)))], P[:, :2] / 0.5, "RoomOil", tone=0.3)
    a.ground_dirt(0.35, 0.8)
    a.ucx_box((W / 2 + 0.02, 0.02, H / 2), (W + 0.10, 0.12, H))


def torch(a):
    """A torch on a pole that was rammed into the ground, 1.75 m high. Its flame is at 1.72 m."""
    log(a, (0, 0, -0.35), (0.03, 0.01, 1.34), 0.030, 0.026, "WoodDark", "pole", sides=(10, 7, 5), bow=0.006, rough=0.004)
    g = rng(a.name)
    for k in range(13):                                           # split pine, full of resin
        t = 2 * math.pi * k / 13 * 2.4
        r = 0.022 + 0.030 * (k % 3) / 2
        p = np.array([0.03 + r * math.cos(t), 0.01 + r * math.sin(t), 1.16 + 0.03 * g.random()])
        timber(a, p, p + [0.35 * r * math.cos(t), 0.35 * r * math.sin(t), 0.50 + 0.07 * g.random()], 0.026, 0.020, "WoodCharred" if k % 3 else "WoodPale", ("split", k), bevel=0.003, wear=0.002, bow=0.0, tone=0.1)
    for z in (1.20, 1.34):
        lashing(a, (0.03, 0.01, z), (0, 0, 1), 0.062, 4, 0.008, ("tie", z))
    for k in range(9):
        t = g.uniform(0, 6.28)
        rock(a, (0.03 + 0.045 * math.cos(t), 0.01 + 0.045 * math.sin(t), 1.60 + 0.08 * g.random()), g.uniform(0.02, 0.045, 3), "LimeGlow", ("ember", k), (3, 2, 2), cuts=4)
    for k in range(3):
        t = 2.1 * k
        rock(a, (0.11 * math.cos(t), 0.11 * math.sin(t), 0.03), (0.17, 0.13, 0.12), "Stone", ("foot", k), (6, 4, 2), cuts=6)
    a.ucx_beam((0, 0, 0), (0.03, 0.01, 1.7), 0.05)


def match_stub(a):
    """A piece of match cord, a hand long, that somebody hung into a cleft of a tree. Its end still glows. The cleft is at the pivot, the cord hangs down before -Y."""
    path = [(0.015, 0.05, 0.02), (0.0, -0.005, 0.012), (-0.008, -0.030, -0.045), (-0.004, -0.034, -0.13), (0.010, -0.030, -0.205)]
    rope(a, path, 0.0085, "cord", mat="LimeCord")
    end = np.array(path[-1])
    tube(a, [end + [0, 0, 0.012], end + [0.0, 0, -0.012], end + [0.001, 0, -0.030]], [0.0090, 0.0100, 0.0050], "LimeGlow", "glow", 8, tone=0.9)
    tube(a, [end + [0, 0, 0.040], end + [0, 0, 0.012]], [0.0092, 0.0095], "WoodCharred", "burnt", 8, caps=(False, False), tone=0.0)


def moon(a):
    """The moon, one metre in radius, its face to -Y. It is hung far behind the trees, large enough for half a degree of the sky, and a little larger still."""
    t = np.linspace(0, 2 * math.pi, 64, endpoint=False)
    disc = np.stack([np.cos(t), 0 * t, np.sin(t)], -1)
    a.add(np.concatenate([[[0, 0, 0]], disc]), [(0, k + 1, (k + 1) % 64 + 1) for k in range(64)], np.tile([(0.1, 0.1), (0.2, 0.1), (0.2, 0.2)], (64, 1)), "RoomMoon", tone=0.6)
    seas = ((-0.38, 0.42, 0.30, 0.24), (-0.02, 0.50, 0.22, 0.17), (0.30, 0.34, 0.24, 0.20), (-0.55, 0.02, 0.26, 0.38), (0.46, 0.10, 0.17, 0.22), (-0.22, -0.18, 0.26, 0.18), (0.62, 0.38, 0.12, 0.10), (-0.36, -0.42, 0.18, 0.14))
    for k, (x, z, rx, rz) in enumerate(seas):
        wave = 1 + 0.12 * np.sin(3 * t[::3] + k) + 0.10 * np.sin(5 * t[::3] + 2 * k)
        _patch(a, (x, 0, z), (1, 0, 0), (0, 0, 1), np.stack([rx * wave * np.cos(t[::3]), rz * wave * np.sin(t[::3])], -1), "RoomMoonDark", 0.004 + 0.0015 * k, 0.5)


def _bale(a, key, flat=0.182):
    """One bale of rice, 0.74 m along X and 0.42 m thick, lying on z = 0. No two are pressed alike."""
    g = rng(a.name, "bale", key)
    n, m, r = 25, 26, g.uniform(0.196, 0.212)
    s, t = np.linspace(-1, 1, n), np.linspace(0, 2 * math.pi, m, endpoint=False)
    bands = (-0.64, -0.23, 0.21, 0.63)
    prof = r * (1 - 0.42 * np.abs(s) ** 11)
    for b in bands:
        prof = prof - 0.017 * np.exp(-((s - b) / 0.05) ** 2)
    x = 0.37 * s
    P = np.stack(np.broadcast_arrays(x[:, None], prof[:, None] * np.cos(t)[None], prof[:, None] * np.sin(t)[None]), -1)
    P[..., 2] = np.maximum(P[..., 2], -flat) + flat
    out = P * [0, 1, 1] - [0, 0, flat]
    out /= np.maximum(np.linalg.norm(out, axis=-1, keepdims=True), 1e-6)
    seat = g.uniform(0, 50)
    P = P + out * (0.010 * fbm(P * [1, 3, 3] + seat, 5.0, 3, 3) + 0.0022 * np.sin(60 * t[None] + 9 * fbm(P + seat, 3.0, 1, 4)))[..., None]
    uv = np.stack(np.broadcast_arrays(np.linspace(0, 1.38, m + 1)[None] + g.uniform(0, 1), x[:, None] / 0.91), -1)
    tone = g.uniform(0.12, 0.42)
    a.loft(P, quad_uv(uv), "StrawGold", tone=tone)
    for k, b in enumerate(bands):
        q = np.linspace(0, 2 * math.pi, 21)
        ring = np.stack([0 * q + 0.37 * b, (r - 0.007) * np.cos(q), np.maximum((r - 0.007) * np.sin(q), -flat) + flat], -1)
        for d in range(2):
            rope(a, ring + [0.014 * d, 0, 0], 0.0078, (key, "rope", k, d), smooth=False, caps=(False, False))
    for side in (-1, 1):                                          # the lid of plaited straw that closes each end, tied with one cord across
        q = np.linspace(0, 2 * math.pi, 18, endpoint=False)
        rings = [np.stack([0 * q + side * (0.372 + lift), rr * np.cos(q), np.maximum(rr * np.sin(q), -flat + 0.01) + flat], -1) for rr, lift in ((0.150, -0.006), (0.110, 0.010), (0.055, 0.016), (0.012, 0.018))]
        V = np.concatenate(rings)
        F = [(i * 18 + j, i * 18 + (j + 1) % 18, (i + 1) * 18 + (j + 1) % 18, (i + 1) * 18 + j)[::side] for i in range(3) for j in range(18)]
        a.add(V, F, np.array([(0.5 * np.hypot(V[c][1], V[c][2] - flat) / 0.15, math.atan2(V[c][2] - flat, V[c][1]) * 0.22) for f in F for c in f]), "ThatchCut", tone=0.25)
        rope(a, [(side * 0.372, -0.145, flat + 0.03), (side * 0.396, 0.0, flat + 0.005), (side * 0.372, 0.145, flat - 0.03)], 0.007, (key, "lid", side), smooth=False)
    c = 150
    ang, side = g.uniform(0, 2 * math.pi, c), g.choice([-1, 1], c)
    base = np.stack([side * 0.350, 0.17 * np.cos(ang), np.maximum(0.17 * np.sin(ang), -0.16) + flat], -1)
    blades(a, base, np.stack([side * 1.0, np.cos(ang) * 0.5 + g.normal(0, .3, c), np.sin(ang) * 0.5 + g.normal(0, .3, c)], -1), g.uniform(0.03, 0.08, c), 0.007, "StrawGold", (key, "ends"), 0.2, tone=tone + 0.1)
    base = np.stack([g.uniform(-.34, .34, c), (r + 0.002) * np.cos(ang), np.maximum((r + 0.002) * np.sin(ang), -0.16) + flat], -1)
    blades(a, base, np.stack([g.normal(0, 1, c), np.cos(ang) * .35, np.sin(ang) * .35], -1), g.uniform(0.03, 0.10, c), 0.006, "StrawGold", (key, "skin"), 0.1, tone=tone + 0.1)


def _mat(a, l, w, height, key, tone=0.45, fringe=130):
    """A straw mat, half sizes l along X and w along Y, woven across with twine. height(x, y) is what it lies on."""
    g = rng(a.name, "mat", key)
    U, W = np.meshgrid(np.linspace(-l, l, 27), np.linspace(-w, w, 15), indexing="ij")
    flat = np.stack([U, W, 0 * U + 7], -1)
    Z = height(U, W) + 0.012 + 0.007 * fbm(flat, 3.0, 2, 3) + 0.030 * smoothstep(0.82, 1.0, np.abs(U) / l) * np.maximum(fbm(flat + 5, 1.7, 2, 6), 0)
    slab(a, np.stack([U, W, Z], -1), 0.013, np.stack([W, U], -1) / 0.91, "ThatchCut", tone=tone)
    lie = lambda x, y: np.stack([x, y, height(x, y) + 0.024 + 0.007 * fbm(np.stack([x, y, 0 * x + 7], -1), 3.0, 2, 3)], -1)
    for v in np.linspace(-0.88, 0.88, 6):                        # the twine that holds the straw
        x = np.linspace(-0.985 * l, 0.985 * l, 14)
        tube(a, lie(x, 0 * x + v * w), 0.0042, "Rope", (key, "twine", v), 4, uv_rope=True, caps=(False, False))
    for side in (-1, 1):
        x = g.uniform(-l, l, fringe)
        base = lie(x, 0 * x + side * w * 0.99) - [0, 0, 0.008]
        blades(a, base, np.stack([g.normal(0, .25, fringe), 0 * x + side, g.normal(-.10, .12, fringe)], -1), g.uniform(0.02, 0.07, fringe), 0.006, "StrawGold", (key, "fringe", side), 0.25, tone=g.uniform(0.1, 0.5, fringe))


def bales(rows, cover):
    """Rice bales piled for the carriers on two poles, their ends to -Y and +Y: every row lies in the hollows of the one below. The rice is what stops a ball."""
    def make(a):
        crisp(a, 40)
        g = rng(a.name)
        wide, high, deep = 0.405, 0.335, 0.375
        for y in (-0.47, 0.47):
            log(a, (-0.5 * wide * rows[0] - 0.12, y, 0.035), (0.5 * wide * rows[0] + 0.10, y + 0.02, 0.035), 0.042, 0.036, "WoodGrey", ("skid", y), sides=(9, 6, 4), bow=0.01)
        for level, count in enumerate(rows):
            for k in range(count):
                for back in (-1, 1):
                    start, last = len(a.V), level == len(rows) - 1
                    _bale(a, (level, k, back))
                    q = math.pi / 2 + g.uniform(-0.05, 0.05) * (2.0 if last else 1.0)
                    moved(a, start, turned(q, 0.0, g.uniform(-0.03, 0.03)), ((k - (count - 1) / 2) * wide + g.uniform(-0.012, 0.012), back * deep + g.uniform(-0.03, 0.03), 0.062 + level * high))
        top = 0.062 + (len(rows) - 1) * high + 0.385
        half = 0.5 * wide * rows[-1]
        if cover:                                                 # a mat against the rain, hanging over both sides, and what weighs it down
            fall = 0.5 * wide
            def lie(x, y):
                over = np.maximum(np.abs(x) - half + 0.10, 0)
                ridge = 0.030 * np.abs(np.cos(math.pi * (x / wide + (0.5 if rows[-1] % 2 == 0 else 0.0))))
                return top - 0.030 + ridge - np.minimum(1.6 * over ** 1.35, 1.0 * over + 0.02)
            start = len(a.V)
            _mat(a, half + fall + 0.16, 0.70, lie, "cover", 0.35, 150)
            for k, (x, y) in enumerate(((-0.24, -0.34), (0.22, 0.30), (0.03, -0.02))):
                rock(a, (x, y, top + 0.055), (0.20, 0.16, 0.11), "Stone", ("weight", k), (6, 4, 2), cuts=7, rot=g.uniform(0, 6), tone=0.4)
        a.ground_dirt(0.10, 0.5)
        w0, w1 = 0.5 * wide * rows[0], 0.5 * wide * rows[-1]
        a.ucx_hull([(sx * w, sy * 0.74, z) for sx in (-1, 1) for sy in (-1, 1) for w, z in ((w0, 0.0), (w0, 0.34), (w1, top))])
    return make


def straw_mat(a):
    """A straw mat on beaten earth, 1.8 m along X and 0.9 m wide."""
    _mat(a, 0.90, 0.45, lambda x, y: 0 * x, "floor", 0.5, 170)
    a.ground_dirt(0.02, 0.35)


def sheaves(a):
    """Rice straw as it comes from the threshing: sheaves as tall as a table, tied above their middle and leant against whatever stands behind them (+Y).
    Dry straw is what a torch goes into first, so this is the thing that burns (AHataRoomBlaze). Nothing solid: the wood behind it stops everybody."""
    g = rng(a.name)
    spots = [(-0.60, 0.13, 0), (-0.34, 0.02, 0), (-0.07, 0.10, 0), (0.21, 0.00, 0), (0.49, 0.09, 0), (-0.21, -0.20, 1), (0.36, -0.22, 1)]
    for k, (x, y, front) in enumerate(spots):
        tall, spin = g.uniform(0.80, 0.94) * (0.90 if front else 1.0), g.uniform(-0.12, 0.12)
        up = unit(np.array([spin, 0.34 - 0.10 * front + g.uniform(-0.05, 0.05), 1.0]))
        side, back = unit(np.cross(up, [0, 1, 0])), unit(np.cross(up, unit(np.cross(up, [0, 1, 0]))))
        foot = np.array([x, y - 0.16, 0.0])
        tie, waist = foot + up * tall * 0.60, 0.052
        for way, length, spread, n in ((-1, tall * 0.60, 0.125, 520), (1, tall * 0.42, 0.115, 420)):          # the cut ends below, what is left of the ears above
            q, r = g.uniform(0, 2 * math.pi, n), np.sqrt(g.random(n))
            out = side * np.cos(q)[:, None] + back * np.sin(q)[:, None]
            base = tie + out * (waist * r)[:, None] - up * way * 0.02
            tip = tie + up * (way * length * g.uniform(0.90, 1.03, n))[:, None] + out * (spread * r * g.uniform(0.85, 1.12, n))[:, None]
            tip[:, 2] = np.maximum(tip[:, 2], 0.004)
            blades(a, base, tip - base, np.linalg.norm(tip - base, axis=1), g.uniform(0.005, 0.009, n), "StrawGold", (k, way), 0.0 if way < 0 else 0.10, seg=2, tone=np.clip(g.normal(0.40, 0.16, n), 0.05, 0.9))
            reach = 0.93 if way < 0 else 0.62                     # above, the ears stand free
            tube(a, [tie - up * way * 0.02, tie + up * way * length * 0.5 * reach, tie + up * way * length * reach], [waist * 0.80, (waist + spread) * 0.38, spread * (0.74 if way < 0 else 0.40)], "StrawGold", (k, "core", way), 9, tone=0.10)
        q = np.linspace(0, 2 * math.pi, 13)
        for d in (-0.007, 0.007):
            rope(a, tie + up * d + (side * np.cos(q)[:, None] + back * np.sin(q)[:, None]) * (waist + 0.006), 0.0062, (k, "tie", d), mat="StrawGold", smooth=False, caps=(False, False))
    n = 260                                                       # what fell out of them
    base = np.stack([np.clip(g.normal(0, 0.34, n), -0.62, 0.62), np.clip(g.normal(-0.30, 0.10, n), -0.46, 0), 0.006 + 0.012 * g.random(n)], -1)
    blades(a, base, np.stack([g.normal(0, 1, n), g.normal(0, 1, n), g.normal(0.02, 0.05, n)], -1), g.uniform(0.07, 0.20, n), g.uniform(0.006, 0.010, n), "StrawGold", "loose", 0.05, tone=g.uniform(0.15, 0.6, n))
    a.ground_dirt(0.05, 0.35)


def lantern(a):
    """A paper lantern on a cane, as one carries it at night. Whoever has both hands full of rice plants it beside the path, and the next one finds the bend.
    The light is at 1.02 m."""
    cane = [(0.0, 0.0, -0.18), (0.015, 0.0, 0.55), (0.05, 0.0, 1.15), (0.13, 0.0, 1.36), (0.235, 0.0, 1.375)]
    tube(a, cane, [0.012, 0.011, 0.009, 0.007, 0.006], "Bamboo", "cane", 8, tone=0.4)
    x = 0.225
    rope(a, [(x, 0, 1.375), (x, 0, 1.235)], 0.0035, "cord", smooth=False, caps=(False, False))
    z = np.linspace(-1, 1, 33)
    r = 0.112 * (1 - 0.40 * np.abs(z) ** 2.6) + 0.0032 * np.cos(z * 11.5 * math.pi)          # paper over hoops of split bamboo
    lathe(a, np.stack([r, 1.045 + 0.145 * z], -1), "RoomLanternPaper", (x, 0, 0), (28, 14, 8), (False, False), tone=0.5)
    q = np.linspace(0, 2 * math.pi, 25)
    for height, wide in ((1.196, 0.069), (0.894, 0.069)):         # the lids of turned wood that keep it open
        for d in (-0.009, 0.0, 0.009):
            tube(a, np.stack([x + wide * np.cos(q), wide * np.sin(q), 0 * q + height + d], -1), 0.0062, "WoodDark", ("lid", height, d), 6, caps=(False, False), tone=0.2)
    tube(a, [(x - 0.069, 0, 1.200), (x - 0.02, 0, 1.238), (x + 0.02, 0, 1.238), (x + 0.069, 0, 1.200)], 0.0030, "IronForged", "handle", 6)
    rock(a, (0.05, -0.05, 0.02), (0.15, 0.11, 0.09), "Stone", "foot", (6, 4, 2), cuts=6)
    rock(a, (-0.07, 0.05, 0.015), (0.12, 0.10, 0.08), "Stone", "foot2", (6, 4, 2), cuts=6)


def _leaves(a, base, direction, length, width, mat, key=0, droop=0.3, seg=1, tone=None, **mask):
    """Takes the place of hata_mesh.blades for a tree: a leaf that is pointed at both ends, broadest below its middle and folded a little along its rib."""
    base, direction = np.asarray(base, float), unit(direction)
    n = len(base)
    g = rng(a.name, key, "outline")
    side = unit(np.cross(direction, g.normal(size=(n, 3))))
    up = np.cross(side, direction)
    length, width = np.broadcast_to(length, n) * 0.92, np.broadcast_to(width, n) * g.uniform(0.80, 1.10, n)
    t, w = np.array([0.0, 0.28, 0.66, 1.0]), np.array([0.06, 0.95, 0.80, 0.03])
    curl = g.uniform(-0.05, 0.35, n)
    rib = base[:, None] + direction[:, None] * (length[:, None] * t)[..., None] - up[:, None] * (curl[:, None] * length[:, None] * t ** 2)[..., None]
    out = (side[:, None] * (width[:, None] * w / 2)[..., None]) + up[:, None] * (width[:, None] * w * 0.13)[..., None]
    back = (-side[:, None] * (width[:, None] * w / 2)[..., None]) + up[:, None] * (width[:, None] * w * 0.13)[..., None]
    V = np.stack([rib + back, rib, rib + out], 2).reshape(-1, 3)
    i, k, h = (m.reshape(-1) for m in np.meshgrid(np.arange(n), np.arange(len(t) - 1), np.arange(2), indexing="ij"))
    o = i * len(t) * 3 + k * 3 + h
    F = np.stack([o, o + 1, o + 4, o + 3], -1)
    u0, v0 = g.random((2, n))
    u = u0[:, None, None] + width[:, None, None] * w[None, :, None] * np.array([-0.5, 0, 0.5]) / 0.91
    uv = np.stack([u, np.broadcast_to((v0[:, None] + length[:, None] * t / 0.91)[..., None], u.shape)], -1).reshape(-1, 2)
    a.add(V, F, uv[F.reshape(-1)], mat, tone=np.repeat(np.broadcast_to(tone, n), len(t) * 3), **mask)


def zelkova(a):
    """The old zelkova of the art kit, branch for branch, for the one place where people fight right beneath it: there a leaf is a leaf and not two triangles."""
    name, strips = a.name, assets_environment.blades
    a.name, assets_environment.blades = "SM_TreeZelkova_A", _leaves          # the name is the seed of everything that grows
    try:
        assets_environment.tree_zelkova(a)
    finally:
        a.name, assets_environment.blades = name, strips


KIT = {
    "SM_RoomRoadKeg_A": (keg_crossed, "centre on the ground, along X, the open end to +X, the painting up on both sides"),
    "SM_RoomRoadStove_A": (stove, "centre on the ground, along X, the mouths to -Y"),
    "SM_RoomRoadGateLeaf_A": (gate_leaf, "pivot on the ground, along +X, outside to -Y"),
    "SM_RoomRoadTorch_A": (torch, "pole on the ground"),
    "SM_RoomRoadMatch_A": (match_stub, "cleft of the tree, the cord hangs before -Y"),
    "SM_RoomRoadMoon_A": (moon, "centre, face to -Y, one metre in radius"),
    "SM_RoomRoadBales_A": (bales((5, 4, 3), False), "centre on the ground, the row along X, the ends of the bales to -Y and +Y"),
    "SM_RoomRoadBales_B": (bales((4, 3, 2), True), "centre on the ground, the row along X, the ends of the bales to -Y and +Y"),
    "SM_RoomRoadMat_A": (straw_mat, "centre on the ground, along X; nothing solid"),
    "SM_RoomRoadSheaves_A": (sheaves, "centre on the ground, the row along X, leaning back to +Y"),
    "SM_RoomRoadLantern_A": (lantern, "foot of the cane, the lantern hangs to +X"),
    "SM_RoomRoadTree_A": (zelkova, "trunk centre on the ground"),
}
