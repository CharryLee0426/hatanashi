"""Faces of a quarry in bedded limestone, and what falls from them. See build_room_kit.py; the tools and the stone are those of room_kit_lime.py.

The stone lies in beds, thick ones and thin ones, that dip a little and are never quite straight. Upright joints cut them, and men take the stone away along both.
So a face is no smooth cliff and no masonry either: tight joints, parts that stand proud and parts that were cut back, steps where a bed is gone,
a few wedge holes of the next cut, and on top the weathered bed, yellow and broken small."""
import math

import numpy as np

from hata_mesh import fbm, lashing, noise, rng, rope, smoothstep, tube, unit
from room_kit_lime import _girdle, _wedges, block, crisp, dust, log, rubble, shade, timber, turned


def _stains(seed, top):
    """Rain draws dark streaks down from the upper edge."""
    def factor(V):
        streak = smoothstep(0.05, 0.75, noise(np.stack([V[:, 0] * 2.3 + seed, 0 * V[:, 0], V[:, 2] * 0.22], -1), 1.0, 5))
        return 1 - 0.80 * streak * smoothstep(top * 0.25, top, V[:, 2])
    return factor


def _bent(a, seed, much=0.11):
    """Bends all pieces together, so that beds and joints wander but stay tight."""
    for i, V in enumerate(a.V):
        P = V + [seed * 7.3, 0, 0]
        shift = np.stack([fbm(P, 0.55, 2, 11) * 1.1, fbm(P, 0.70, 2, 23) * 0.9, fbm(P * [1, 1, 0.5], 0.45, 2, 37) * 0.9], -1)
        a.V[i] = V + much * shift * smoothstep(-0.2, 0.5, V[:, 2])[:, None]


def _face(a, beds, panels, gone=(), dip=0.012, batter=0.10, wedges=2, seed=0.0, narrow=(0.55, 2.3)):
    """beds: heights of the bed joints from below. panels: (x0, x1, how far this part of the face stands back), divided by joints that go through all beds.
    gone: (panel, bed) that were taken out with all above them, so that a step is left. Front to -Y, about y = 0 at the foot; the back stands in the slope."""
    crisp(a, 30)
    g = rng(a.name, "face")
    top, holes = beds[-1], 0
    for p, (x0, x1, back) in enumerate(panels):
        high = 0.0
        for b, (z0, z1) in enumerate(zip(beds, beds[1:])):
            if any((p, k) in gone for k in range(b + 1)):
                continue
            high, last, thin, cap = z1, b == len(beds) - 2 or (p, b + 1) in gone, z1 - z0 < 0.30, b >= len(beds) - 3 and z1 > top - 0.62
            wide = (0.30, 0.95) if cap else (0.45, 1.3) if thin else narrow
            cuts = [x0]
            while x1 - cuts[-1] > wide[0] * 1.8:
                cuts.append(min(x1, cuts[-1] + g.uniform(*wide)))
            cuts = cuts + [x1] if x1 - cuts[-1] > wide[0] * 0.7 else cuts[:-1] + [x1]
            for k, (u0, u1) in enumerate(zip(cuts, cuts[1:])):
                step = 0.05 * g.random() if g.random() < 0.70 else g.uniform(0.09, 0.26)
                out = back + batter * z0 + step + (0.05 if thin else 0.0) + (0.10 if cap else 0.0)
                deep = 1.25 - out * 0.5
                size = np.array([u1 - u0 - 0.004 - 0.024 * g.random() ** 2, deep, z1 - z0 - 0.003 - 0.016 * g.random() ** 2])
                slope = dip * ((u0 + u1) / 2 - (panels[0][0] + panels[-1][1]) / 2)
                centre = np.array([(u0 + u1) / 2, out + deep / 2, (z0 + z1) / 2 + slope])
                M = turned(g.uniform(-0.022, 0.022), dip + g.uniform(-0.003, 0.003), g.uniform(-0.012, 0.012))
                before = len(a.V)
                old = cap or (z1 > top - 1.1 and g.random() < 0.55)
                block(a, centre, size, "LimeRockWarm" if old else "LimeRock", (p, b, k), 7, bevel=0.012, chips=11 if cap else 4, rough=0.022 if cap else 0.016, matrix=M, tone=g.uniform(0.34, 0.62) if not cap else g.uniform(0.2, 0.5))
                shade(a, before, _stains(p * 3.1 + seed, top))
                if last and not cap and holes < wedges and size[0] > 0.9:
                    _wedges(a, before, centre, size, M, (p, b, k), -1, 4)
                    holes += 1
        # Behind the joints it is dark.
        y0, y1 = back + batter * high + 0.50, back + batter * high + 0.95
        box = np.array([(x, y, h) for h in (0.0, high - 0.20) for y in (y0, y1) for x in (x0 + 0.08, x1 - 0.08)])
        a.add(box, [(0, 1, 5, 4), (3, 2, 6, 7), (1, 3, 7, 5), (2, 0, 4, 6), (4, 5, 7, 6)], np.tile([(0, 0), (1, 0), (1, 1), (0, 1)], (5, 1)) * 0.1 + 0.3, "LimeRockBurnt", tone=0.0)
        a.ucx_box(((x0 + x1) / 2, back + 0.70 + batter * high / 2, high / 2), (x1 - x0, 1.24, high))
    _bent(a, seed)
    dust(a, 0.85, 0.55, 0.5, 0.12)


def face_a(a):
    """Six metres of the face, 3 m high: one part stands proud, one was cut back, and at the right the upper beds are gone."""
    _face(a, [-0.35, 0.50, 0.66, 1.28, 1.40, 2.06, 2.22, 2.58, 3.02], [(0.0, 1.9, 0.0), (1.9, 2.8, 0.22), (2.8, 4.6, 0.50), (4.6, 6.1, 0.14)], gone=((3, 5), (2, 7)), seed=1.0)


def face_b(a):
    """Four and a half metres, 2.4 m high, cut down in steps to the left: the end of a bench, or the next one above it."""
    _face(a, [-0.35, 0.36, 0.86, 0.98, 1.62, 1.94, 2.40], [(0.0, 1.4, 0.26), (1.4, 2.7, 0.0), (2.7, 4.6, 0.34)], gone=((0, 2), (1, 4)), dip=-0.014, seed=2.0)


def face_c(a):
    """A nose of the face that was left standing between two bays, 2.6 m wide and 3.4 m high; it is seen from three sides."""
    _face(a, [-0.35, 0.62, 0.78, 1.52, 1.70, 2.42, 2.92, 3.40], [(-1.3, 0.2, 0.16), (0.2, 1.3, 0.0)], gone=((0, 5),), batter=0.13, wedges=1, seed=3.0)


def face_d(a):
    """Twelve metres of the same beds as A in one piece, 3 m high, so that the courses run on across a whole wall: two bays cut back, a step down at the left, a nose near the right end."""
    _face(a, [-0.35, 0.50, 0.66, 1.28, 1.40, 2.06, 2.22, 2.58, 3.02], [(0.0, 1.6, 0.30), (1.6, 3.9, 0.02), (3.9, 5.0, 0.36), (5.0, 7.6, 0.16), (7.6, 8.5, 0.55), (8.5, 10.7, 0.0), (10.7, 12.1, 0.26)],
          gone=((0, 5), (4, 6), (2, 7)), dip=0.005, wedges=3, seed=4.0, narrow=(0.6, 2.7))


def talus(a):
    """What the hammers and the frost leave at the foot of a face: 3 m along X, 1.3 m deep, big pieces at the outer edge and chips between them. The high side is +Y."""
    crisp(a, 32)
    g = rng(a.name)
    at = lambda x, y: np.stack([np.asarray(x, float), np.asarray(y, float), 0 * np.asarray(x, float)], -1)
    bank = lambda x, y: 0.52 * smoothstep(-0.62, 0.75, y + 0.42 * fbm(at(x, y), 1.3, 2, 3)) * smoothstep(1.55, 0.7, np.abs(x) + 0.45 * fbm(at(x, y), 1.1, 2, 9))
    x, y = np.meshgrid(np.linspace(-1.75, 1.75, 29), np.linspace(-0.95, 0.85, 16), indexing="ij")
    high = bank(x, y)
    V = np.stack([x, y, high * (1 + 0.16 * fbm(at(x, y), 3.0, 2, 4)) - 0.05], -1).reshape(-1, 3)
    i, j = np.meshgrid(np.arange(28), np.arange(15), indexing="ij")
    Q = np.stack([i * 16 + j, (i + 1) * 16 + j, (i + 1) * 16 + j + 1, i * 16 + j + 1], -1).reshape(-1, 4)
    a.add(V, Q, V[Q.reshape(-1), :2] / 2.0, "LimeClay", tone=np.clip(0.55 + 0.3 * fbm(V, 2.0, 2, 8), 0.05, 1))
    for count, small, large, key in ((20, 0.30, 0.62, "big"), (80, 0.13, 0.28, "middle"), (110, 0.05, 0.12, "chips")):
        px, py = g.uniform(-1.55, 1.55, count), g.uniform(-0.80, 0.45, count) if key == "big" else g.uniform(-0.85, 0.75, count)
        keep = bank(px, py) > (0.02 if key != "chips" else -1)
        px, py = px[keep], py[keep]
        rubble(a, np.stack([px, py, bank(px, py) - 0.02], -1), g.uniform(small, large, count)[keep], "LimeRock", key, 3 if key == "big" else 2, 0.45, (0.25, 0.75))
    dust(a, 0.8, 0.4, 0.3, 0.25)
    a.ucx_hull([(sx * w, y, z) for sx in (-1, 1) for w, y, z in ((1.5, -0.62, 0.0), (1.5, 0.75, 0.0), (1.1, 0.40, 0.44), (1.1, 0.75, 0.50))])


def hoist(a):
    """Three fir poles over a road with a block of stone in the sling, 5.4 m high. One walks under it along X: 3.2 m are free between the legs, 2.2 m under the stone."""
    crisp(a, 34)
    top, reach = 5.0, 2.15
    feet = [np.array([reach * math.cos(math.radians(t)), reach * math.sin(math.radians(t)), 0.0]) for t in (90, 210, 330)]
    for k, foot in enumerate(feet):
        side = np.array([-foot[1], foot[0], 0.0]) / reach * 0.085            # they cross beside each other, not through each other
        head = side + [0, 0, top + 0.02 * k]
        way = unit(head - foot)
        log(a, foot - way * 0.40, head + way * (0.42 + 0.10 * k), 0.092, 0.058, "LimeWoodDark", ("leg", k), sides=(12, 7, 5), bow=0.008)
        for h in (0.30, 0.62, 0.94):                                         # pegs to climb by, on one leg only
            if k == 1:
                p = foot + way * h / way[2] * 1.5
                timber(a, p - side * 2.6, p + side * 2.6, 0.045, 0.045, "LimeWood", ("peg", k, h), bevel=0.006)
        a.ucx_beam(foot, foot + (head - foot) * 1.30 / top, 0.10)
    for k, z in enumerate((top - 0.10, top + 0.02, top + 0.12)):
        lashing(a, (0, 0, z), (0.12 * (k - 1), 0.10, 1.0), 0.165 - 0.012 * k, 5, 0.013, ("head", k), 0.16)
    # The block with its wheel, and four lines down to the ring.
    wheel = np.array([0.0, 0.0, top - 0.62])
    rope(a, [(0.0, 0.0, top - 0.05), (0.012, 0.0, top - 0.25), (0.0, 0.0, top - 0.44)], 0.017, "hang", "LimeCord")
    for s in (-1, 1):
        timber(a, wheel + [0, s * 0.050, -0.19], wheel + [0, s * 0.050, 0.19], 0.17, 0.028, "LimeWood", ("cheek", s), up=(0, 1, 0), bevel=0.012)
    t = np.linspace(0, 2 * math.pi, 17)
    tube(a, np.stack([0 * t[:2], [-0.030, 0.030], 0 * t[:2]], -1) + wheel, 0.085, "LimeWoodDark", "wheel", 14, tone=0.3)
    ring = np.array([0.02, 0.0, 3.34])
    for s in (-1, 1):
        rope(a, [wheel + [s * 0.088, 0, 0.0], (wheel + ring) / 2 + [s * 0.055, 0, 0], ring + [s * 0.014, 0, 0.03]], 0.013, ("line", s), "LimeCord")
    tube(a, np.stack([0.060 * np.cos(t), 0 * t, 0.060 * np.sin(t)], -1) + ring, 0.012, "IronForged", "ring", 6, caps=(False, False))
    # The stone hangs a little crooked. The slings are drawn tight round it and meet in the ring.
    M, c, size = turned(0.45, 0.05, -0.035), np.array([0.02, 0.0, 2.50]), (1.12, 0.74, 0.54)
    before = len(a.V)
    block(a, c, size, "LimeRock", "load", 9, bevel=0.020, chips=9, rough=0.016, matrix=M, tone=0.62)
    stone = (a.V[before] - c) @ M
    _wedges(a, before, c, size, M, "load", -1, 4)
    for s in (-0.29, 0.30):
        near = stone[np.abs(stone[:, 0] - s) < 0.10][:, 1:]
        path = _girdle(near, 0.012)
        path = np.concatenate([path, path[:2]])
        rope(a, np.stack([0 * path[:, 0] + s, *path.T], -1) @ M.T + c, 0.015, ("sling", s), mat="LimeCord", smooth=False, caps=(False, False))
        for y in (-0.26, 0.26):
            rope(a, [c + M @ np.array([s, y, near[:, 1].max() + 0.012]), ring - [0, 0, 0.055]], 0.015, ("strop", s, y), "LimeCord", smooth=False)
    # The end of the line is made fast to a leg, and what is left of it lies at its foot.
    leg = lambda h: feet[2] + (np.array([0, 0, top]) - feet[2]) * h / top
    rope(a, [wheel + [0.088, 0, 0.02], (wheel + leg(1.25)) / 2 + [0.05, 0.02, -0.10], leg(1.25) + [0.10, 0.02, 0.05]], 0.013, "fall", "LimeCord")
    lashing(a, leg(1.18), leg(2) - leg(1), 0.105, 6, 0.013, "cleat", 0.10)
    t = np.linspace(0, 2 * math.pi * 4.5, 60)
    coil = np.stack([(0.25 - 0.004 * t) * np.cos(t), (0.23 - 0.004 * t) * np.sin(t), 0.016 + 0.0052 * t], -1) + feet[2] * 1.20
    rope(a, np.concatenate([[leg(1.10) + [0.11, 0, 0], leg(0.5) + [0.16, 0.0, 0]], coil]), 0.013, "coil", "LimeCord", smooth=False)
    dust(a, 0.55, 0.6, 0.6, 0.15)


def block_a(a):
    """One block as it came from the face, 1.9 m along X, 1.2 m deep and 1.15 m high, on two billets so that a rope goes under it."""
    crisp(a, 32)
    M, c, size = turned(0.0, 0.012, 0.01), (0.0, 0.0, 0.66), (1.86, 1.16, 1.06)
    block(a, c, size, "LimeRock", "block", 13, bevel=0.018, chips=16, rough=0.026, matrix=M, tone=0.55)
    _wedges(a, 0, c, size, M, "row", -1, 6)
    for k, x in enumerate((-0.58, 0.52)):
        log(a, (x, -0.72, 0.075), (x + 0.05, 0.70, 0.075), 0.078, 0.066, "LimeWoodDark", ("billet", k), sides=(10, 6, 4))
    g = rng(a.name)
    t = g.uniform(0, 6.28, 34)
    rubble(a, np.stack([np.cos(t) * g.uniform(0.95, 1.35, 34), np.sin(t) * g.uniform(0.60, 1.0, 34), 0 * t], -1), g.uniform(0.04, 0.17, 34), "LimeRock", "chips", 2, tone=(0.4, 0.9))
    dust(a, 0.85, 0.5, 0.35, 0.18)
    a.ucx_box((0, 0, 0.60), (1.86, 1.16, 1.18))


def block_b(a):
    """A block that the wedges have just split, 1.5 m along X and 0.85 m high: the halves lean apart, the wedges and a hammer still lie there."""
    crisp(a, 32)
    for k, (x, tilt, wide) in enumerate(((-0.42, -0.05, 0.74), (0.44, 0.09, 0.80))):
        block(a, (x, 0.0, 0.345), (wide, 0.92, 0.90), "LimeRock", ("half", k), 9, bevel=0.014, chips=8, rough=0.024, matrix=turned(0.03 * (1 - 2 * k), tilt, 0.0), tone=0.5 + 0.12 * k)
    for k, y in enumerate((-0.30, -0.06, 0.20)):                        # iron wedges in the gap
        timber(a, (0.015, y, 0.62), (0.015, y, 0.90 + 0.02 * k), 0.050, 0.030, "IronForged", ("wedge", k), up=(1, 0, 0), bevel=0.004, taper=1.25)
    log(a, (0.62, -0.52, 0.03), (0.70, -1.18, 0.10), 0.017, 0.015, "WoodHandle", "handle", sides=(8, 5, 4), bow=0.002)
    timber(a, (0.55, -0.53, 0.05), (0.72, -0.51, 0.05), 0.080, 0.080, "IronForged", "hammer", bevel=0.010)
    g = rng(a.name)
    t = g.uniform(0, 6.28, 30)
    rubble(a, np.stack([np.cos(t) * g.uniform(0.85, 1.2, 30), np.sin(t) * g.uniform(0.52, 0.95, 30), 0 * t], -1), g.uniform(0.04, 0.16, 30), "LimeRock", "chips", 2, tone=(0.4, 0.9))
    dust(a, 0.85, 0.5, 0.35, 0.18)
    a.ucx_box((0, 0, 0.42), (1.60, 0.92, 0.84))


def sledge(a):
    """A sledge of two curved runners with a block roped on it, 2.7 m along X; the drag rope lies ahead of it on +X. The block is 1.35 m above the ground."""
    crisp(a, 32)
    for k, y in enumerate((-0.42, 0.42)):
        t = np.linspace(-1.32, 1.36, 14)
        way = np.stack([t, 0 * t + y, 0.10 + 0.30 * np.clip((t - 0.75) / 0.61, 0, 1) ** 1.8], -1)
        tube(a, way, np.linspace(0.105, 0.082, 14), "LimeWoodDark", ("runner", k), 10, rough=0.012)
    for k, x in enumerate((-1.0, -0.35, 0.30, 0.92)):
        timber(a, (x, -0.62, 0.245 + 0.012 * (k == 3)), (x + 0.02, 0.62, 0.245), 0.13, 0.085, "LimeWood", ("bar", k), bevel=0.010)
    M, c, size = turned(0.05, -0.012, 0.015), np.array([-0.16, 0.02, 0.80]), (1.62, 0.96, 0.98)
    before = len(a.V)
    block(a, c, size, "LimeRock", "load", 11, bevel=0.018, chips=12, rough=0.022, matrix=M, tone=0.60)
    stone = (a.V[before] - c) @ M
    _wedges(a, before, c, size, M, "row", -1, 5)
    for k, s in enumerate((-0.42, 0.44)):
        path = _girdle(stone[np.abs(stone[:, 0] - s) < 0.12][:, 1:], 0.012)
        path = np.concatenate([path, path[:2]])
        rope(a, np.stack([0 * path[:, 0] + s, *path.T], -1) @ M.T + c, 0.015, ("round", k), mat="LimeCord", smooth=False, caps=(False, False))
        for side in (-1, 1):
            rope(a, [c + M @ np.array([s, side * 0.505, -0.30]), (s - 0.16 + 0.10 * side, side * 0.56, 0.34), (s - 0.16, side * 0.60, 0.25)], 0.014, ("tie", k, side), "LimeCord")
            lashing(a, (s - 0.10, side * 0.58, 0.25), (1, 0, 0), 0.085, 3, 0.012, ("knot", k, side))
    for side in (-1, 1):
        rope(a, [(1.28, side * 0.42, 0.36), (1.52, side * 0.40, 0.10), (1.90, side * 0.22, 0.016), (2.30, side * 0.30 + 0.12, 0.014), (2.72, side * 0.10 - 0.06, 0.014)], 0.014, ("drag", side), "LimeCord")
    dust(a, 0.8, 0.5, 0.3, 0.18)
    a.ucx_box((-0.05, 0, 0.64), (2.3, 1.06, 1.28))


KIT = {
    "SM_RoomQuarryFace_A": (face_a, "left end on the ground, along +X, front to -Y; the back stands in the slope"),
    "SM_RoomQuarryFace_B": (face_b, "as A, stepped down to the left"),
    "SM_RoomQuarryFace_C": (face_c, "middle of the front on the ground, along X, front to -Y"),
    "SM_RoomQuarryFace_D": (face_d, "as A, twelve metres long"),
    "SM_RoomQuarryTalus_A": (talus, "centre on the ground, along X, high side to +Y"),
    "SM_RoomQuarryHoist_A": (hoist, "middle between the three feet on the ground; the way under it runs along X"),
    "SM_RoomQuarryBlock_A": (block_a, "centre on the ground, along X, wedge holes to -Y"),
    "SM_RoomQuarryBlock_B": (block_b, "centre on the ground, along X, split across; the hammer lies on -Y"),
    "SM_RoomQuarrySledge_A": (sledge, "centre between the runners on the ground, along X, the drag rope to +X"),
}
