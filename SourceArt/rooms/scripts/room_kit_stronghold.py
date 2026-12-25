"""Meshes that the rooms need and the art kit lacks, part 3: the fort as it is seen from the mountain opposite, half built. See build_room_kit.py.

They are only seen from 90 m and more, so nothing here has the details of a joint or a nail, and none has a hull. The forms are those of
hill forts of the time: earth cut into steps, log fences and mud walls that follow the edge, a gate with a storey on top, turrets of two
storeys, roofs of split boards held down by poles and stones."""
import math

import numpy as np

from assets_environment import boards, box
from hata_mesh import fbm, log, rng, rock, timber
from room_kit_village import sheet


def board_roof(a, L, D, eave, ridge, key, y=0.0, done=1.0, stones=True):
    """Gable roof along X, L long and D deep to each side with its overhang. "done" is the share that has its boards, from -X on; the rest shows the rafters."""
    rise = math.hypot(D, ridge - eave)
    c, s = D / rise, (ridge - eave) / rise
    rows = max(3, round(rise / 0.62))
    g = rng(a.name, key, "roof")
    for q in (-1, 1):
        at = lambda x, f, lift=0.0: np.array([x, y + q * (D * (1 - f) + s * lift), eave + (ridge - eave) * f + c * lift])
        n = max(3, round(L / 0.95))
        for k in range(n + 1):
            x = -L / 2 + 0.12 + (L - 0.24) * k / n
            log(a, at(x, -0.02), at(x, 1.03), 0.055, 0.045, "RoomLogFresh", (key, "rafter", q, k), rough=0.0, seg=2.0, sides=(6, 5, 4))
        M = np.array([[0, 1, 0], [q * c, 0, q * s], [-s, 0, c]])
        n = round(L / 0.46)
        for r in range(rows):
            f = (r + 0.5) / rows
            for k in range(n):
                x = -L / 2 + (k + 0.5) * L / n
                if (k + 0.5 + g.uniform(-0.6, 0.6)) / n > done - 0.10 * r / rows and done < 1:
                    continue
                box(a, at(x, f, 0.07 + 0.012 * (k % 2)), (rise / rows * 1.22, L / n * 1.02, 0.028), "WoodGrey", (key, "board", q, r, k), M)
        for r in range(1, rows):
            f, reach = (r + 0.15) / rows, -L / 2 + L * min(1.0, done - 0.06)
            log(a, at(-L / 2 - 0.1, f, 0.14), at(reach, f, 0.14), 0.045, 0.04, "WoodGrey", (key, "pole", q, r), rough=0.0, seg=2.0, sides=(6, 5, 4))
            for k in range(round((reach + L / 2) / 1.3) if stones else 0):
                w = g.uniform(0.22, 0.34)
                rock(a, at(-L / 2 + 0.6 + 1.3 * k + g.uniform(-.3, .3), f - 0.02, 0.20), (w * 1.2, w, w * 0.75), "Stone", (key, "stone", q, r, k), (3, 2, 2), cuts=5)
    log(a, (-L / 2 - 0.15, y, ridge + 0.10), (-L / 2 - 0.15 + (L + 0.3) * done, y, ridge + 0.12), 0.11, 0.10, "RoomLogFresh", (key, "ridge"), rough=0.0, seg=2.0, sides=(8, 6, 4))


def mud_wall(a, p, q, z0, z1, key, slits=0, top=None, thick=0.16):
    """A plastered panel from p to q (x, y), still wet: darker where it is fresh. "top" gives the height of its upper edge along the way, for walls that are only half done."""
    p, q = np.array([*p, 0.0]), np.array([*q, 0.0])
    l = np.linalg.norm(q - p)
    n, m = max(5, round(l / 0.22)), max(5, round((z1 - z0) / 0.22))
    U, V = np.meshgrid(np.linspace(0, 1, n), np.linspace(0, 1, m), indexing="ij")
    high = z1 if top is None else np.interp(U, np.linspace(0, 1, len(top)), top) + 0.10 * fbm(np.stack([U * l, 0 * U, 0 * U], -1), 1.5, 2, 5)
    P = p + U[..., None] * (q - p) + np.stack([0 * U, 0 * U, z0 + V * (high - z0)], -1)
    P = P + 0.02 * fbm(P, 1.2, 3, 2)[..., None] * np.array([(p - q)[1], (q - p)[0], 0]) / l
    tone = np.clip(0.45 + 0.35 * fbm(P, 0.6, 3, 9) - 0.25 * V, 0, 1).reshape(-1)
    sheet(a, P, thick, "RoomMudFresh", 1.6, tone=np.tile(tone, 2))
    way = (q - p) / l
    side = np.array([-way[1], way[0], 0])
    for k in range(slits):              # loopholes
        c = p + way * l * (k + 0.5) / slits + [0, 0, z0 + (z1 - z0) * 0.56]
        box(a, c, (0.24, thick + 0.05, 0.50), "WoodCharred", (key, "slit", k), np.stack([way, side, [0, 0, 1]], 1), tone=0.0)


def storey(a, W, D, z0, z1, key, bays, post=0.13, walls="mud", slits=3):
    """One floor of a building: posts at its edge, beams above, and walls between them. "walls" is mud, boards, or a list of the bays that are filled, counted from the left front corner on."""
    corners = [(-W / 2, -D / 2), (W / 2, -D / 2), (W / 2, D / 2), (-W / 2, D / 2)]
    number = 0
    for e in range(4):
        (x0, y0), (x1, y1) = corners[e], corners[(e + 1) % 4]
        count = bays if e % 2 == 0 else max(1, round(bays * D / W))
        for k in range(count):
            p, q = (np.array([x0 + (x1 - x0) * f, y0 + (y1 - y0) * f]) for f in (k / count, (k + 1) / count))
            timber(a, (*p, z0 - 0.1), (*p, z1), post * 2, post * 2, "RoomLogFresh", (key, "post", e, k), up=(0, 1, 0), bevel=0.02, wear=0.0, seg=2.0)
            filled = walls == "mud" or (isinstance(walls, (list, tuple)) and number in walls)
            if filled:
                mud_wall(a, p, q, z0 + 0.05, z1 - 0.1, (key, "wall", e, k), slits)
            elif walls == "boards" or not isinstance(walls, str):          # the lath that waits for its mud
                for r in range(5 if walls != "boards" else 0):
                    z = z0 + (z1 - z0) * (r + 0.6) / 5.4
                    log(a, (*p, z), (*q, z), 0.03, 0.03, "BambooPale", (key, "lath", e, k, r), rough=0.0, seg=3.0, sides=(5, 4, 3))
                if walls == "boards":
                    way, l = (q - p) / np.linalg.norm(q - p), np.linalg.norm(q - p)
                    M = np.stack([[0, 0, 1], [*way, 0], np.cross([0, 0, 1], [*way, 0])], 1)
                    n = max(2, round(l / 0.30))
                    for r in range(n):
                        box(a, (*(p + way * l * (r + 0.5) / n), (z0 + z1) / 2), (z1 - z0 - 0.05, l / n * 0.97, 0.05), "WoodGrey", (key, "board", e, k, r), M)
            number += 1
        timber(a, (x0, y0, z1), (x1, y1, z1), post * 1.8, post * 2.2, "RoomLogFresh", (key, "beam", e), bevel=0.02, wear=0.0, seg=2.0)


def scaffold(a, xs, ys, levels, key, planks=(), brace=True):
    """Poles tied together: uprights at every x and y, a ledger at every level, and planks to stand on at some of them."""
    g = rng(a.name, key, "scaffold")
    H = levels[-1]
    for i, x in enumerate(xs):
        for j, y in enumerate(ys):
            log(a, (x, y, -0.4), (x + g.uniform(-.12, .12), y + g.uniform(-.12, .12), H + g.uniform(0.5, 1.9)), 0.065, 0.045, "RoomLogFresh", (key, "up", i, j), rough=0.0, seg=2.0, sides=(6, 5, 4))
    for z in levels:
        for j, y in enumerate(ys):
            log(a, (xs[0] - g.uniform(0.2, 0.9), y, z), (xs[-1] + g.uniform(0.2, 0.9), y, z + g.uniform(-.08, .08)), 0.05, 0.045, "RoomLogFresh", (key, "x", z, j), rough=0.0, seg=2.0, sides=(6, 5, 4))
        for i, x in enumerate(xs):
            log(a, (x, ys[0] - g.uniform(0.1, 0.6), z + 0.08), (x, ys[-1] + g.uniform(0.1, 0.6), z + 0.08), 0.045, 0.04, "RoomLogFresh", (key, "y", z, i), rough=0.0, seg=2.0, sides=(6, 5, 4))
    if brace:
        for j, y in enumerate((ys[0], ys[-1])):
            for i in range(len(xs) - 1):
                lo, hi = (xs[i], xs[i + 1]) if (i + j) % 2 else (xs[i + 1], xs[i])
                log(a, (lo, y, 0.2), (hi, y, min(H, 0.2 + 2.2 * abs(hi - lo))), 0.045, 0.04, "RoomLogFresh", (key, "brace", j, i), rough=0.0, seg=2.0, sides=(6, 5, 4))
    for n, (level, j, x0, x1) in enumerate(planks):
        for r in range(3):
            y = ys[j] + 0.15 + 0.27 * r
            timber(a, (x0 + g.uniform(-.2, .2), y, levels[level] + 0.16), (x1 + g.uniform(-.2, .2), y, levels[level] + 0.16), 0.25, 0.05, "WoodPale", (key, "plank", n, r), bevel=0.0, wear=0.0, seg=3.0)


def gate_tower(a):
    """The main gate: three bays below, a storey for bowmen above, 11 m wide and 10.6 m high. The outside is -Y. Both leaves are shut."""
    for s in (-1, 1):
        for x, r in ((2.0, 0.40), (4.7, 0.30)):
            log(a, (s * x, 0, -0.5), (s * x, 0, 4.9), r, r * 0.93, "RoomLogFresh", ("front", s, x), rough=0.01, seg=0.5, sides=(16, 9, 6), tone=0.6)
            log(a, (s * x, 3.6, -0.5), (s * x, 3.6, 4.9), r * 0.8, r * 0.75, "RoomLogFresh", ("rear", s, x), rough=0.01, seg=0.8, sides=(12, 8, 5))
            rock(a, (s * x, 0, 0.06), (r * 3.4, r * 3.2, 0.5), "Stone", ("base", s, x), (6, 4, 2))
        mud_wall(a, (s * 2.35, 0.1), (s * 4.5, 0.1), 0.0, 4.2, ("side", s), slits=1, thick=0.24)
        for k in range(7):
            timber(a, (s * (0.14 + 0.275 * k), 0.34, 0.12), (s * (0.14 + 0.275 * k), 0.34, 3.7), 0.265, 0.10, "WoodDark", ("leaf", s, k), up=(0, -1, 0), bevel=0.012, wear=0.003, seg=1.0, tone=0.35)
        for z in (0.6, 1.9, 3.2):
            timber(a, (s * 0.05, 0.27, z), (s * 1.95, 0.27, z), 0.05, 0.16, "IronForged", ("strap", s, z), up=(0, 0, 1), bevel=0.004, wear=0.0, bow=0, seg=2.0)
    timber(a, (-5.6, 0, 4.30), (5.6, 0, 4.36), 0.58, 0.66, "RoomLogFresh", "lintel", bevel=0.06, wear=0.012, bow=0.003, seg=0.4, tone=0.7)
    timber(a, (-2.0, 0.1, 3.82), (2.0, 0.1, 3.82), 0.24, 0.26, "WoodPale", "over", bevel=0.02, wear=0.0, seg=1.0)
    timber(a, (-5.4, 3.6, 4.35), (5.4, 3.6, 4.35), 0.36, 0.42, "RoomLogFresh", "rear_beam", bevel=0.04, wear=0.0, seg=1.0)
    for k in range(12):
        timber(a, (-5.2 + 10.4 * k / 11, -1.15, 4.78), (-5.2 + 10.4 * k / 11, 4.35, 4.78), 0.22, 0.24, "WoodPale", ("joist", k), bevel=0.015, wear=0.0, seg=2.0)
    before = len(a.V)
    timber(a, (-5.4, 0, 4.95), (5.4, 0, 4.95), 5.3, 0.10, "WoodPale", "floor", bevel=0.0, wear=0.0, seg=3.0)
    storey(a, 10.4, 5.0, 5.0, 7.75, "upper", 5, post=0.12, slits=2)
    for i in range(before, len(a.V)):
        a.V[i] = a.V[i] + [0, 1.6, 0]
    for y in (-1.02, 4.22):          # a board screen along the lower edge of the storey
        for k in range(26):
            box(a, (-5.0 + 0.4 * k, y, 5.42), (0.9, 0.385, 0.05), "WoodGrey", ("skirt", y, k), np.array([[0, 1, 0], [0, 0, 1.0], [1, 0, 0]]))
    board_roof(a, 12.6, 3.9, 7.45, 10.2, "roof", y=1.6)


def turret(a):
    """Two storeys with a roof between them, 6.4 m wide and 9.4 m high; what stands on a corner of the fort when it is finished."""
    storey(a, 6.4, 5.2, 0.0, 3.5, "low", 3, post=0.15, slits=1)
    for e, (n, reach, turn) in enumerate(((13, 6.4, 0), (11, 5.2, 90), (13, 6.4, 180), (11, 5.2, 270))):       # the lower roof runs round it
        t = math.radians(turn)
        R = np.array([[math.cos(t), -math.sin(t), 0], [math.sin(t), math.cos(t), 0], [0, 0, 1.0]])
        depth = (5.2 if e % 2 == 0 else 6.4) / 2
        for r in range(2):
            for k in range(n):
                x = (k + 0.5) / n * 2 - 1
                wide = reach / 2 + 0.85 - 0.62 * r
                M = R @ np.array([[0, 1, 0], [-0.86, 0, -0.51], [-0.51, 0, 0.86]])
                box(a, R @ [x * wide, -(depth + 0.50 - 0.62 * r), 3.42 + 0.36 * r], (0.86, 2 * wide / n * 1.02, 0.03), "WoodGrey", ("skirt", e, r, k), M)
    storey(a, 4.6, 3.6, 3.7, 6.7, "high", 3, post=0.12, slits=1)
    board_roof(a, 6.6, 2.9, 6.45, 8.9, "roof")


def turret_raw(a):
    """The same turret while it is being built: mud on three walls, bare posts above, the first rafters, and scaffolding round it."""
    storey(a, 6.4, 5.2, 0.0, 3.5, "low", 3, post=0.15, walls=[0, 1, 5, 8], slits=1)
    storey(a, 4.6, 3.6, 3.7, 6.7, "high", 3, post=0.12, walls="none")
    timber(a, (-3.2, 0, 3.62), (3.2, 0, 3.62), 5.2, 0.08, "WoodPale", "floor", bevel=0.0, wear=0.0, seg=3.0)
    board_roof(a, 6.6, 2.9, 6.45, 8.9, "roof", done=0.42, stones=False)
    scaffold(a, [-4.3, -2.2, 0.0, 2.2, 4.3], [-4.0, -3.1], [1.9, 3.7, 5.5, 7.2], "front", planks=((1, 0, -4.3, 2.2), (2, 0, -2.2, 4.3), (3, 0, -4.3, 0.0)))
    scaffold(a, [3.7, 4.6], [-2.8, -0.4, 2.2], [1.9, 3.7, 5.5], "side", brace=False)
    for s in (-1, 1):
        log(a, (-3.3 + s * 0.22, -5.4, 0.0), (-3.3 + s * 0.2, -4.0, 4.6), 0.045, 0.04, "RoomLogFresh", ("ladder", s), rough=0.0, seg=2.0, sides=(6, 5, 4))
    for k in range(12):
        f = (k + 1) / 13
        log(a, (-3.58, -5.4 + 1.4 * f, 4.6 * f), (-3.02, -5.4 + 1.4 * f, 4.6 * f), 0.03, 0.03, "RoomLogFresh", ("rung", k), rough=0.0, seg=2.0, sides=(5, 4, 3))


def great_frame(a):
    """The hall on the summit, of which only the posts and the first beams stand, 13 by 8 m and 9 m high, with scaffolding and a hoist."""
    g = rng("frame")
    for i in range(6):
        for j in range(4):
            x, y = -6.5 + 2.6 * i, -4.0 + 2.667 * j
            tall = (6.6 if j in (1, 2) else 4.6) + (2.2 if i in (2, 3) and j in (1, 2) else 0.0)
            tall -= g.uniform(0.0, 2.2) if i > 3 else 0.0
            log(a, (x, y, -0.5), (x + g.uniform(-.06, .06), y, tall), 0.21, 0.18, "RoomLogFresh", ("post", i, j), rough=0.008, seg=0.8, sides=(10, 7, 5), tone=g.uniform(0.4, 0.9))
    for j in range(4):
        y, reach = -4.0 + 2.667 * j, (3.9, 3.9, 1.3, 1.3)[j]
        z = 6.5 if j in (1, 2) else 4.5
        timber(a, (-7.1, y, z), (reach, y, z), 0.26, 0.34, "WoodPale", ("beam", j), bevel=0.02, wear=0.0, seg=1.0)
    for i in range(4):
        x = -6.5 + 2.6 * i
        timber(a, (x, -4.6, 4.72), (x, 4.6, 4.72), 0.22, 0.28, "WoodPale", ("cross", i), bevel=0.02, wear=0.0, seg=1.0)
    for i in range(2, 4):
        log(a, (-6.5 + 2.6 * i, -1.33, 8.7), (-6.5 + 2.6 * i, 1.33, 8.7), 0.14, 0.13, "RoomLogFresh", ("top", i), rough=0.0, seg=1.0, sides=(8, 6, 4))
    scaffold(a, [-7.4, -5.0, -2.6, -0.2, 2.2], [-5.6, -4.7], [2.0, 4.0, 6.0], "front", planks=((1, 0, -7.4, -0.2), (2, 0, -5.0, 2.2)))
    scaffold(a, [-0.9, 1.5], [-0.8, 0.8], [2.4, 4.8, 7.2, 9.3], "mid", planks=((3, 0, -0.9, 1.5),))
    log(a, (5.2, -2.6, -0.4), (6.6, -2.2, 9.6), 0.12, 0.08, "RoomLogFresh", "hoist", rough=0.0, seg=1.0, sides=(8, 6, 4))        # one pole and two ropes raise the next post
    for x, y in ((1.0, -7.0), (9.6, 1.5), (4.6, -7.4)):
        log(a, (6.55, -2.2, 9.4), (x, y, 0.0), 0.02, 0.02, "Rope", ("stay", x), rough=0.0, bow=0.01, seg=1.0, sides=(5, 4, 3))
    log(a, (4.4, -1.6, 0.6), (8.2, -4.6, 5.4), 0.20, 0.17, "RoomLogFresh", "hanging", rough=0.008, seg=0.8, sides=(10, 7, 5), tone=0.9)
    log(a, (6.55, -2.2, 9.4), (6.6, -3.3, 3.4), 0.02, 0.02, "Rope", "fall", rough=0.0, bow=0.0, seg=2.0, sides=(5, 4, 3))


def barrack(a):
    """Long house of boards for the garrison, 10 m along X."""
    storey(a, 10.0, 4.6, 0.0, 2.3, "wall", 5, post=0.09, walls="boards")
    for x in (-3.0, 2.0):
        box(a, (x, -2.36, 0.95), (1.9, 1.3, 0.08), "WoodCharred", ("door", x), np.array([[0, 1, 0], [0, 0, 1.0], [1, 0, 0]]), tone=0.0)
    board_roof(a, 11.2, 3.1, 2.05, 4.1, "roof")


def wall_raw(a):
    """Four metres of the fort wall along +X before it is done: the mud climbs from nothing to its full height, and lath and posts stand where it is missing."""
    mud_wall(a, (0.0, 0), (4.0, 0), 0.0, 2.45, "mud", top=(2.45, 2.3, 1.5, 0.8, 0.3), thick=0.5)
    for k in range(5):
        log(a, (k * 1.0, 0, -0.3), (k * 1.0, 0, 2.75), 0.09, 0.08, "RoomLogFresh", ("post", k), rough=0.0, seg=1.0, sides=(8, 6, 4))
    for r in range(6):
        log(a, (1.2, 0.02, 0.35 + 0.40 * r), (4.05, 0.02, 0.35 + 0.40 * r), 0.03, 0.03, "BambooPale", ("lath", r), rough=0.0, seg=2.0, sides=(5, 4, 3))
    for k in range(16):
        log(a, (1.3 + 0.18 * k, 0.05, 0.0), (1.3 + 0.18 * k, 0.05, 2.45), 0.02, 0.02, "BambooPale", ("reed", k), rough=0.0, seg=3.0, sides=(4, 4, 3))


def scaffold_free(a):
    """Scaffolding on its own, 7 m along X and 8 m high."""
    scaffold(a, [-3.5, -1.2, 1.2, 3.5], [-0.8, 0.8], [2.0, 4.0, 6.0], "poles", planks=((0, 0, -3.5, 1.2), (1, 0, -1.2, 3.5), (2, 0, -3.5, 1.2)))


def tree_stump(a):
    """What is left of a cedar on the cut slopes, 0.5 m high."""
    log(a, (0, 0, -0.5), (0.03, 0.02, 0.5), 0.34, 0.27, "BarkCedar", "stump", rough=0.03, seg=0.2, sides=(12, 8, 5), caps=(False, False))
    box(a, (0.03, 0.02, 0.49), (0.40, 0.40, 0.03), "WoodPale", "cut", np.array([[0.7, -0.7, 0], [0.7, 0.7, 0], [0, 0, 1.0]]), tone=0.9)


KIT = {
    "SM_RoomGateTower_A": (gate_tower, "threshold centre on the ground, outside to -Y"),
    "SM_RoomTurret_A": (turret, "centre on the ground, front to -Y"),
    "SM_RoomTurret_B": (turret_raw, "as A, half built"),
    "SM_RoomGreatFrame_A": (great_frame, "centre on the ground, front to -Y"),
    "SM_RoomBarrack_A": (barrack, "centre on the ground, doors to -Y"),
    "SM_RoomEarthWall_B": (wall_raw, "left end on the ground, along +X"),
    "SM_RoomScaffold_A": (scaffold_free, "centre on the ground, along X"),
    "SM_RoomStump_A": (tree_stump, "centre on the ground"),
}
