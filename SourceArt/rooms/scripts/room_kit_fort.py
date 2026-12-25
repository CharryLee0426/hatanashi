"""Meshes that the rooms need and the art kit lacks, part 2: bamboo, trees, the fort and the camp. See build_room_kit.py."""
import math

import numpy as np

from assets_environment import KIT as TREES, boards, box
from hata_mesh import (TILES, bamboo, blades, box_uv, cards, fbm, frame, lashing, log, noise, quad_uv, rng, rock, rope, slab, smoothstep, timber, tube, unit)
import hata_mesh
from room_kit_village import lathe, sheet

hata_mesh.LAYOUT.update({"RoomHide": "PlasterAged", "RoomHideBeaten": "PlasterAged"})          # kits/fort.materials.json


# Growing things -----------------------------------------------------------------------------------------------------
def distant(name, level, build=None):
    """A tree of the art kit, or one built here, as one of its own coarser levels for the forest far away: the same plant with fewer faces."""
    def make(a):
        own = a.name, a.detail
        a.name, a.detail = name, level                 # the name seeds the shape
        (build or TREES[name][0])(a)
        a.name, a.detail = own
        a.ucx = []
    return make


def grove_bamboo(H, r0, lean, bare):
    """Living timber bamboo: a green culm that bends under its crown, thin branches in pairs and drooping leaf sprays."""
    def make(a):
        g = rng(a.name, "form")
        az = g.uniform(0, 2 * math.pi)
        way = np.array([math.cos(az), math.sin(az), 0])
        at = lambda t: np.outer(np.atleast_1d(lean * np.maximum(t, 0) ** 2.6 * H), way) + np.outer(np.atleast_1d((np.asarray(t) - 0.10 * lean * np.maximum(t, 0) ** 5) * H), [0, 0, 1])
        nodes, z = [0.0], 0.0
        while z < 0.985:
            z += (0.16 + 0.20 * min(1, z * 4)) / H * (1 - 0.35 * z)
            nodes.append(min(z, 0.99))
        rings = [(-0.03, 1.05)]
        for q in nodes:
            h = 0.012 / H
            rings += [(q - h, 0.99), (q, 1.10), (q + 0.5 * h, 0.95), (q + 1.6 * h, 1.0)] if a.detail == 0 else [(q, 1.0)]
        rings = np.array(rings)
        t = rings[:, 0]
        tube(a, at(t), r0 * (1 - 0.86 * np.clip(t, 0, 1) ** 1.5) * rings[:, 1], "RoomBambooGreen", "culm", a.pick(12, 7, 5), tone=0.5)
        a.ucx_beam((0, 0, -0.1), at(0.35)[0], r0 * 1.15)
        base, aim, face, size, tone = [], [], [], [], []
        for k, q in enumerate(nodes):
            if q < bare or (a.detail == 2 and k % 2):
                continue
            for s in range(2):
                b = az + 2.4 * k + s * 2.0 + g.uniform(-.4, .4)
                out = np.array([math.cos(b), math.sin(b), g.uniform(0.35, 0.9)])
                l = (0.55 + 1.15 * math.sin(math.pi * min(1, (q - bare) / (1 - bare) * 0.85 + 0.12))) * g.uniform(0.7, 1.15)
                p = at(q)[0]
                u = np.linspace(0, 1, 5)[:, None]
                P = p + unit(out) * l * u - np.array([0, 0, 0.42 * l]) * u ** 2.2
                if a.detail < 2:
                    tube(a, P, np.linspace(0.008, 0.003, 5), "RoomBambooGreen", ("br", k, s), a.pick(5, 3), caps=(False, False), tone=0.7)
                for c in range(5):
                    f = 0.28 + 0.18 * c
                    v = p + unit(out) * l * f - np.array([0, 0, 0.42 * l]) * f ** 2.2
                    d = unit(out) * [1, 1, 0.2] + g.normal(0, 0.55, 3) - [0, 0, 0.55]
                    base.append(v), aim.append(d), face.append(np.cross(d, g.normal(0, 1, 3)) + [0, 0, 0.8]), size.append(g.uniform(0.42, 0.68)), tone.append(g.uniform(0.15, 0.95))
        n = len(base)
        cards(a, base, aim, np.array(face), size, np.array(size) * 0.85, g.integers(0, 2, n), "RoomBambooLeaf", droop=0.25, seg=2, tone=np.array(tone))
    return make


def bamboo_stump(a):
    """Three cut culms at different heights: fences the edge of a grove and shows that somebody took wood here."""
    for k, (x, y, h, r) in enumerate(((0, 0, 0.55, 0.055), (0.30, 0.12, 0.32, 0.05), (-0.18, 0.26, 0.8, 0.046))):
        bamboo(a, (x, y, -0.1), (x + 0.02, y, h), r, r * 0.97, k, node=0.17, mat="RoomBambooGreen", bow=0.0)
    a.ucx_beam((0, 0, 0), (0, 0, 0.5), 0.08)


def bush(H, W, n, cell, mat, droop):
    """Undergrowth from leaf cards on short stems."""
    def make(a):
        g = rng(a.name)
        ang, rad = g.uniform(0, 2 * math.pi, n), np.sqrt(g.random(n))
        z = H * (0.12 + 0.80 * g.random(n) * (1 - 0.55 * rad ** 2))
        base = np.stack([rad * W * 0.36 * np.cos(ang), rad * W * 0.36 * np.sin(ang), z * 0.55], -1)
        out = np.stack([np.cos(ang), np.sin(ang), 0.5 + 1.0 * z / H], -1)
        aim = unit(out) + g.normal(0, 0.32, (n, 3))
        s = slice(None, None, a.pick(1, 2, 5))
        l = g.uniform(0.7, 1.15, n) * H * 0.55
        face = np.cross(aim, g.normal(0, 1, (n, 3))) + [0, 0, 1.3]
        cards(a, base[s], aim[s], face[s], (l * a.pick(1, 1.25, 1.9))[s], (l * 0.95 * a.pick(1, 1.25, 1.9))[s], g.integers(cell[0], cell[1], n)[s], mat, droop=droop, seg=a.pick(3, 2, 1), tone=g.uniform(0.1, 0.95, n)[s])
        for k in range(a.pick(9, 4, 0)):
            q = g.integers(n)
            tube(a, np.array([[0.05 * math.cos(k), 0.05 * math.sin(k), -0.05], base[q] * [0.6, 0.6, 0.6], base[q]]), [0.010, 0.007, 0.004], "BarkCedar", ("stem", k), 4)
    return make


def leaf_litter(a):
    """Fallen leaves over about 1.6 m of forest floor."""
    g = rng(a.name)
    n = 190
    rad, ang = 0.85 * g.random(n) ** 0.6, g.uniform(0, 2 * math.pi, n)
    base = np.stack([rad * np.cos(ang), rad * np.sin(ang), g.uniform(0.004, 0.020, n)], -1)
    yaw = g.uniform(0, 2 * math.pi, n)
    s = slice(None, None, a.pick(1, 2, 5))
    aim = np.stack([np.cos(yaw), np.sin(yaw), g.normal(0.05, 0.12, n)], -1)
    grow = a.pick(1, 1.5, 2.4)
    half = n // 2
    blades(a, base[:half][s], aim[:half][s], (g.uniform(0.05, 0.10, half) * grow)[s], 0.032 * grow, "LeafAutumn", "leaf", 0.1, 2, tone=g.uniform(0, 0.8, half)[s], dirt=0.2)
    blades(a, base[half:][s], aim[half:][s], (g.uniform(0.07, 0.16, n - half) * grow)[s], 0.013 * grow, "StrawGold", "blade", 0.05, 2, tone=g.uniform(0, 0.5, n - half)[s], dirt=0.5)


def persimmon(a):
    """Persimmon tree, about 5 m, almost bare in late autumn, with its fruit still on."""
    tips = []

    def grow(p, d, r0, length, level, key):
        g = rng(a.name, key)
        n = 7 if level < 2 else 5
        P, D = [np.array(p, float)], unit(d)
        for _ in range(n - 1):
            D = unit(D + g.normal(0, (0.16, 0.30, 0.36, 0.42)[level], 3) + [0, 0, 0.05])
            P.append(P[-1] + D * length / (n - 1))
        P = np.array(P)
        radii = np.linspace(r0, r0 * (0.6 if level == 0 else 0.35), n) + (r0 * 0.7 * np.exp(-np.linspace(0, length, n) / 0.25) if level == 0 else 0)
        tube(a, P, radii, "BarkZelkova", key, a.pick((16, 9, 6, 4), (9, 6, 4, 3), (6, 4, 3, 3))[level], 0.02 if level < 2 else 0.0, caps=(False, level < 2), tone=0.35)
        if level == 0:
            a.ucx_beam(P[0], P[-1], r0 * 1.15)
        if level >= 2:
            tips.append(P[1:])
        if level == 3:
            return
        count = (5, 5, 4)[level]
        for k in range(count):
            t = g.uniform(0.6, 1.0) if level == 0 else g.uniform(0.3, 1.0)
            f = t * (n - 1)
            i = min(int(f), n - 2)
            axis = unit(P[i + 1] - P[i])
            e1, e2 = frame(axis)
            az, open_ = 2 * math.pi * k / count + g.uniform(-.4, .4), g.uniform(0.6, 1.05)
            grow(P[i] + (P[i + 1] - P[i]) * (f - i), axis * math.cos(open_) + (e1 * math.cos(az) + e2 * math.sin(az)) * math.sin(open_), r0 * g.uniform(0.45, 0.62), length * g.uniform(0.62, 0.88), level + 1, (key, k))

    grow((0, 0, -0.1), (0.10, 0.05, 1), 0.15, 1.9, 0, "t")
    P = np.concatenate(tips)
    g = rng(a.name, "fruit")
    for k, i in enumerate(g.choice(len(P), a.pick(62, 40, 20), replace=False)):
        c = P[i] - [0, 0, 0.055]
        lathe(a, [(0.006, -0.030), (0.030, -0.022), (0.040, 0.0), (0.034, 0.020), (0.012, 0.028)], "RoomPersimmon", c, (10, 6, 4), tone=g.uniform(0.2, 0.9))
        if a.detail == 0:
            lathe(a, [(0.022, 0.026), (0.010, 0.033), (0.003, 0.055)], "BarkZelkova", c, (6, 4, 3), tone=0.3)
    n = 900
    pick = g.integers(len(P), size=n)
    s = slice(None, None, a.pick(1, 3, 9))
    blades(a, (P[pick] + g.normal(0, 0.05, (n, 3)))[s], (g.normal(0, 1, (n, 3)) - [0, 0, 0.8])[s], g.uniform(0.06, 0.11, n)[s] * a.pick(1, 1.5, 2.5), 0.05 * a.pick(1, 1.5, 2.5), "LeafAutumn", "leaf", 0.15, 2, tone=g.uniform(0.1, 1, n)[s])


# The fort ----------------------------------------------------------------------------------------------------------
def palisade(broken):
    """Two metres of sharpened logs along +X, 2.9 m high, new wood. The inside with the rails faces +Y."""
    def make(a):
        n = 9
        for k in range(n):
            g = rng("palisade", broken, k)
            x, r = 0.11 + 0.2225 * k, g.uniform(0.098, 0.118)
            top = g.uniform(2.55, 2.85) if not (broken and k in (4, 5)) else g.uniform(1.0, 1.5)
            lean = g.uniform(-.02, .02, 2) * 2
            p, q = np.array([x, g.uniform(-.015, .015), -0.45]), np.array([x + lean[0], lean[1], top])
            log(a, p, q, r * 1.04, r * 0.95, "RoomLogFresh", ("log", k), rough=0.006, bow=0.004, caps=(True, broken and k in (4, 5)))
            if not (broken and k in (4, 5)):
                tip = q + unit(q - p) * g.uniform(0.24, 0.34) + [g.uniform(-.02, .02), 0, 0]
                m = a.pick(9, 7, 4)
                t = np.linspace(0, 2 * math.pi, m, endpoint=False)
                R = np.stack([q + (r * 0.95) * s * np.stack([np.cos(t), np.sin(t), 0 * t], -1) + (tip - q) * f for s, f in ((1, 0), (0.62, 0.42), (0.06, 1))])
                uv = np.stack(np.broadcast_arrays(np.linspace(0, 0.10, m + 1)[None], np.array([0, .15, .3])[:, None]), -1)
                a.loft(R, quad_uv(uv), "WoodPale", caps=(False, True), tone=0.9)
        for z in (0.75, 1.95):
            log(a, (-0.02, 0.165, z), (2.04, 0.165, z + 0.02), 0.062, 0.055, "RoomLogFresh", ("rail", z), rough=0.005)
            for k in (1, 4, 7):
                lashing(a, (0.11 + 0.2225 * k, 0.09, z), (1, 0, 0), 0.165, 4, 0.009, ("tie", z, k), 0.15)
        a.ground_dirt(0.45, 0.95)
        a.ucx_box((1.0, 0.02, 1.3), (2.02, 0.26, 2.75))
    return make


def spiked_barrier(a):
    """Portable barrier: crossed sharpened stakes on a beam, 2.4 m along X and 1.15 m high."""
    log(a, (-1.2, 0, 0.60), (1.2, 0, 0.60), 0.075, 0.07, "RoomLogFresh", "beam")
    for k in range(9):
        g = rng("spikes", k)
        x, s = -1.05 + 0.26 * k, 1 if k % 2 else -1
        p, q = np.array([x, -s * 0.52, 0.0]), np.array([x + g.uniform(-.04, .04), s * 0.55, 1.18 + g.uniform(-.06, .06)])
        log(a, p, p + (q - p) * 0.86, 0.045, 0.038, "RoomLogFresh", ("stake", k), rough=0.004)
        log(a, p + (q - p) * 0.86, q, 0.038, 0.004, "WoodPale", ("tip", k), rough=0.0, bow=0)
        lashing(a, (x, 0, 0.60), (1, 0, 0), 0.095, 3, 0.007, ("tie", k), 0.3)
    a.ground_dirt(0.25, 0.9)
    a.ucx_hull([(x, y, z) for x in (-1.2, 1.2) for y, z in ((-0.55, 0), (0.55, 0), (-0.5, 1.15), (0.5, 1.15))])


def great_post(H, r, footed):
    """One of the posts that the captives carried up: a whole trunk, adzed, with the rope marks still on it."""
    def make(a):
        log(a, (0, 0, -0.5), (0.01, 0.01, H), r * 1.05, r * 0.94, "RoomLogFresh", "trunk", rough=0.012, bow=0.002, seg=0.14, sides=(26, 14, 8), tone=0.55)
        for k, z in enumerate((0.95, 1.75, H - 0.7)):
            lashing(a, (0, 0, z), (0, 0, 1), r * 1.06, (5, 3, 6)[k], 0.013, ("rope", k), 0.06)
        g = rng(a.name, "scars")
        for k in range(16):           # gouges at the height of a spear thrust
            t, z = g.uniform(0, 2 * math.pi), g.uniform(0.9, 1.7)
            c = np.array([math.cos(t), math.sin(t), 0]) * (r * 1.0) + [0, 0, z]
            timber(a, c - [0, 0, 0.06], c + [0.0, 0, 0.07], 0.022, 0.014, "WoodPale", ("scar", k), up=(math.cos(t), math.sin(t), 0), bevel=0.003, wear=0.002, taper=0.3, tone=1.0)
        if footed:
            for k in range(4):
                t = math.pi / 2 * k + 0.4
                d = np.array([math.cos(t), math.sin(t), 0])
                rock(a, d * (r + 0.13) + [0, 0, 0.06], (0.36, 0.30, 0.26), "Stone", ("wedge", k), (8, 4, 2), cuts=9, rot=t)
        a.ground_dirt(0.5, 0.95)
        a.ucx_beam((0, 0, -0.3), (0, 0, H), r * 1.04, 12)
    return make


def log_pile(a):
    """Trunks waiting to be raised, 4 m along X and 1.15 m high, held by stakes. Hides a crouching man."""
    y0, z0, r = 0.40, 0.21, 0.20
    for k, (y, z) in enumerate(((-2 * y0, z0), (-y0, z0), (0, z0), (y0, z0), (2 * y0, z0), (-1.5 * y0, 0.56), (-0.5 * y0, 0.56), (0.5 * y0, 0.56), (1.5 * y0, 0.56), (-0.5 * y0, 0.91), (0.5 * y0, 0.91))):
        g = rng("pile", k)
        s = g.uniform(-.25, .25)
        log(a, (-2.0 + s, y, z), (2.0 + s, y + g.uniform(-.02, .02), z), r * g.uniform(0.95, 1.05), r * g.uniform(0.86, 0.95), "RoomLogFresh" if k % 3 else "WoodPale", ("log", k), rough=0.010, sides=(18, 10, 6), bow=0.003)
    for x in (-1.3, 1.3):
        for s in (-1, 1):
            log(a, (x, s * 1.08, -0.3), (x, s * 1.12, 0.85), 0.045, 0.04, "WoodGrey", ("stake", x, s))
    a.ground_dirt(0.3, 0.9)
    a.ucx_hull([(x, y, z) for x in (-2.1, 2.1) for y, z in ((-1.0, 0), (1.0, 0), (-0.85, 0.62), (0.85, 0.62), (-0.35, 1.1), (0.35, 1.1))])


def fallen_trunk(a):
    """Cedar that came down in a storm: 13 m along X with the stubs of its branches, torn at the thick end. The pivot is its axis."""
    g = rng("trunk")
    log(a, (-6.5, 0, 0), (6.5, 0.22, 0.10), 0.36, 0.20, "BarkCedar", ("trunk",), rough=0.022, seg=0.16, sides=(26, 14, 8), bow=0.012)
    for k in range(13):
        x = -2.6 + 8.6 * k / 12 + g.uniform(-.25, .25)
        t, turn = (x + 6.5) / 13, g.uniform(-0.6, 3.7)
        r = 0.36 - 0.16 * t
        c = np.array([x, 0.22 * t, 0.10 * t])
        way = np.array([0.45, math.cos(turn), math.sin(turn)])
        l = g.uniform(0.25, 1.25)
        log(a, c + way * r * 0.6, c + way * (r + l), g.uniform(0.030, 0.055), 0.016, "BarkCedar", ("stub", k), rough=0.006, seg=0.12, sides=(7, 5, 3), bow=0.03)
    for k in range(9):
        turn = 6.2832 * k / 9 + g.uniform(-.2, .2)
        c = np.array([-6.45, math.cos(turn) * 0.22, math.sin(turn) * 0.22])
        log(a, c, c + [-g.uniform(0.25, 0.75), math.cos(turn) * 0.05, math.sin(turn) * 0.05], 0.085, 0.012, "WoodPale", ("splinter", k), rough=0.012, seg=0.08, sides=(6, 4, 3))
    a.ucx_beam((-6.5, 0, 0), (0, 0.11, 0.05), 0.35)
    a.ucx_beam((0, 0.11, 0.05), (6.5, 0.22, 0.10), 0.28)


def watch_tower(a):
    """Lookout on four leaning legs. Platform at 4.4 m, roof at 7 m. The ladder is on -Y."""
    foot, head, P = 1.55, 1.05, 4.4
    for sx in (-1, 1):
        for sy in (-1, 1):
            log(a, (sx * foot, sy * foot, -0.4), (sx * head * 0.97, sy * head * 0.97, 6.55), 0.125, 0.10, "RoomLogFresh", ("leg", sx, sy), rough=0.008, bow=0.002)
            a.ucx_beam((sx * foot, sy * foot, 0), (sx * head, sy * head, 4.4), 0.13)
            rock(a, (sx * foot, sy * foot, 0.02), (0.5, 0.46, 0.22), "Stone", ("pad", sx, sy), (8, 4, 2))
    at = lambda z: foot + (head * 0.97 - foot) * (z + 0.4) / 6.95
    for z0, z1 in ((0.5, 2.2), (2.3, 4.1)):
        for k in range(4):
            t = math.pi / 2 * k
            c, s = round(math.cos(t)), round(math.sin(t))
            put = lambda u, z: np.array([c * at(z) - s * u * at(z), s * at(z) + c * u * at(z), z])
            if not (k == 3 and z0 < 1):
                log(a, put(-1, z0), put(1, z1), 0.05, 0.045, "RoomLogFresh", ("brace", z0, k, 0), rough=0.004)
            log(a, put(-1, z1), put(1, z1), 0.06, 0.055, "RoomLogFresh", ("girt", z1, k), rough=0.004)
    for k in range(13):
        y = -1.42 + 0.237 * k
        timber(a, (-1.5, y, P), (1.5, y, P), 0.225, 0.045, "WoodPale", ("deck", k), bevel=0.006, wear=0.003)
    for k in range(4):
        t = math.pi / 2 * k
        R = np.array([[math.cos(t), -math.sin(t), 0], [math.sin(t), math.cos(t), 0], [0, 0, 1.0]])
        for z in (P + 0.95, P + 0.5):
            if k != 0:
                log(a, R @ [-1.45, -1.42, z], R @ [1.45, -1.42, z], 0.035, 0.035, "RoomLogFresh", ("rail", k, z))
        if k in (1, 2, 3):
            for j in range(9):
                timber(a, R @ [-1.3 + 0.325 * j, -1.46, P - 0.05], R @ [-1.3 + 0.325 * j, -1.46, P + 0.98], 0.30, 0.028, "WoodGrey", ("shield", k, j), up=R @ [0, -1.0, 0], bevel=0.005)
    for s in (-1, 1):
        for k in range(8):
            for r in range(3):
                y0 = 0.05 + 0.58 * r
                x = -1.62 + 0.463 * k
                c = np.array([x, s * (y0 + 0.3), 7.25 - (y0 + 0.3) * 0.5 + 0.02 * r])
                M = np.array([[0, 1, 0], [s * 0.894, 0, s * 0.447], [-0.447, 0, 0.894]])
                box(a, c, (0.72, 0.455, 0.024), "WoodGrey", ("roof", s, r, k), M)
    log(a, (-1.75, 0, 7.2), (1.75, 0, 7.2), 0.07, 0.065, "RoomLogFresh", "ridge")
    for s in (-1, 1):
        log(a, (s * 1.0, 0, 6.3), (s * 1.0, 0, 7.2), 0.06, 0.05, "RoomLogFresh", ("king", s))
        for q in (-1, 1):
            log(a, (-1.6, q * 1.05, 6.50), (1.6, q * 1.05, 6.52), 0.06, 0.055, "RoomLogFresh", ("plate", s, q))
        log(a, (s * 1.02, -1.15, 6.42), (s * 1.02, 1.15, 6.42), 0.06, 0.055, "RoomLogFresh", ("cross", s))
    for s in (-1, 1):
        log(a, (s * 0.24, -2.35, 0.0), (s * 0.22, -1.50, P + 0.75), 0.04, 0.035, "RoomLogFresh", ("ladder", s))
    for k in range(13):
        f = (k + 1) / 14
        c = np.array([0, -2.35 + 0.85 * f, (P + 0.75) * f])
        log(a, c - [0.30, 0, 0], c + [0.30, 0, 0], 0.024, 0.022, "RoomLogFresh", ("rung", k))
    a.ground_dirt(0.5, 0.9)
    a.ucx_box((0, 0, P), (3.0, 3.0, 0.1))
    a.ucx_hull([(x, y, z) for x in (-0.3, 0.3) for y, z in ((-2.38, 0), (-2.2, 0), (-1.5, P), (-1.4, P))])


def fort_gate(a):
    """Kahei's gate: two great posts, a log lintel with a fighting deck above, both leaves standing open. The way through is 3.4 m along Y."""
    X = 2.05
    for s in (-1, 1):
        log(a, (s * X, 0, -0.5), (s * X, 0, 5.0), 0.34, 0.31, "RoomLogFresh", ("post", s), rough=0.012, bow=0.001, seg=0.16, sides=(28, 14, 8), tone=0.6)
        log(a, (s * X, 1.9, -0.4), (s * X, 1.75, 4.1), 0.20, 0.18, "RoomLogFresh", ("rear", s), rough=0.010)
        rock(a, (s * X, 0, 0.05), (1.15, 1.10, 0.42), "Stone", ("base", s), (12, 6, 3))
        for z in (1.1, 3.5):
            timber(a, (s * X, -0.42, z), (s * X, 2.12, z), 0.11, 0.24, "WoodPale", ("tie", s, z), bevel=0.012, wear=0.005)
        a.ucx_beam((s * X, 0, 0), (s * X, 0, 5.0), 0.35, 12)
        a.ucx_beam((s * X, 1.85, 0), (s * X, 1.8, 4.1), 0.20)
    timber(a, (-3.5, 0, 4.05), (3.5, 0, 4.10), 0.42, 0.50, "RoomLogFresh", "lintel", bevel=0.05, wear=0.014, bow=0.004, seg=0.16, tone=0.7)
    timber(a, (-3.1, 1.75, 4.0), (3.1, 1.75, 4.0), 0.24, 0.26, "WoodPale", "rear_beam", bevel=0.02, wear=0.008)
    for k in range(9):
        timber(a, (-2.9 + 0.725 * k, -0.95, 4.42), (-2.9 + 0.725 * k, 2.25, 4.38), 0.13, 0.14, "WoodPale", ("joist", k), bevel=0.012, wear=0.005)
    for k in range(13):
        y = -0.95 + 0.262 * k
        timber(a, (-3.3, y, 4.52), (3.3, y, 4.52), 0.25, 0.05, "WoodPale", ("deck", k), bevel=0.008, wear=0.003, tone=rng("fg", k).uniform(0.2, 0.9))
    for s in (-1, 1):
        y = -0.98 if s < 0 else 2.24
        for k in range(17):
            if s > 0 and k % 3:
                continue
            x = -3.2 + 0.40 * k
            timber(a, (x, y, 4.42), (x + rng("fgs", k).uniform(-.01, .01), y - s * 0.02, 5.72 if s < 0 else 5.4), 0.385 if s < 0 else 0.09, 0.04 if s < 0 else 0.09, "WoodGrey" if s < 0 else "WoodPale", ("shield", s, k), up=(0, s, 0), bevel=0.008, wear=0.004)
        timber(a, (-3.35, y - s * 0.07, 5.35), (3.35, y - s * 0.07, 5.35), 0.07, 0.10, "WoodPale", ("rail", s), bevel=0.01, wear=0.004)
    for s in (-1, 1):       # leaves, folded back along the way through
        hinge = np.array([s * (X - 0.36), 0.25, 0.12])
        d, n = unit(np.array([-s * 0.10, 1.0, 0])), np.array([-s, 0, 0])
        for k in range(6):
            p = hinge + d * (0.13 + 0.27 * k)
            timber(a, p, p + [0, 0, 3.35], 0.262, 0.075, "WoodGrey", ("leaf", s, k), up=n, bevel=0.01, wear=0.004, tone=0.35)
        for z in (0.45, 1.7, 2.95):
            timber(a, hinge + d * 0.02 + n * 0.055 + [0, 0, z], hinge + d * 1.62 + n * 0.055 + [0, 0, z], 0.035, 0.17, "WoodDark", ("ledge", s, z), up=(0, 0, 1), bevel=0.008)
            timber(a, hinge + d * 0.0 + n * 0.080 + [0, 0, z], hinge + d * 1.25 + n * 0.080 + [0, 0, z], 0.010, 0.075, "IronForged", ("strap", s, z), up=(0, 0, 1), bevel=0.002, wear=0.001, bow=0)
        a.ucx_box(hinge + d * 0.82 + [0, 0, 1.68], (0.14, 1.66, 3.4))
    # The bar belongs on the outside: hooks for it on both posts and both leaves, and the bar itself leaning on the left post.
    for s in (-1, 1):
        for lean in (0, 1):
            timber(a, (s * X - 0.10 + 0.20 * lean, -0.30, 1.27), (s * X - 0.10 + 0.20 * lean, -0.60, 1.27), 0.075, 0.11, "WoodPale", ("hook", s, lean), bevel=0.008, wear=0.003)
            timber(a, (s * X - 0.10 + 0.20 * lean, -0.575, 1.24), (s * X - 0.10 + 0.20 * lean, -0.575, 1.56), 0.075, 0.07, "WoodPale", ("hook_up", s, lean), up=(0, 1, 0), bevel=0.008, wear=0.003)
        timber(a, (s * X - 0.20, -0.345, 1.40), (s * X + 0.20, -0.345, 1.40), 0.014, 0.07, "IronForged", ("hook_band", s), up=(0, 0, 1), bevel=0.002, wear=0.001, bow=0)
        hinge = np.array([s * (X - 0.36), 0.25, 0.12])
        d, n = unit(np.array([-s * 0.10, 1.0, 0])), np.array([-s, 0, 0])
        for z in (1.18, 1.52):
            p = hinge + d * 1.18 + [0, 0, z]
            timber(a, p + n * 0.02, p + n * 0.25, 0.09, 0.07, "WoodPale", ("clasp", s, z), bevel=0.006, wear=0.003)
        timber(a, hinge + d * 1.18 + n * 0.235 + [0, 0, 1.15], hinge + d * 1.18 + n * 0.235 + [0, 0, 1.34], 0.09, 0.05, "WoodPale", ("clasp_up", s), up=n, bevel=0.006, wear=0.003)
    timber(a, (-X - 0.72, -0.95, 0.02), (-X - 0.34, -0.38, 3.95), 0.19, 0.19, "WoodPale", "bar", up=(0, 1, 0.15), bevel=0.016, wear=0.007, bow=0.003, tone=0.75)
    for f in (0.36, 0.62):
        c = np.array([-X - 0.72, -0.95, 0.02]) * (1 - f) + np.array([-X - 0.34, -0.38, 3.95]) * f
        lashing(a, c, (0.096, 0.143, 0.985), 0.125, 5, 0.010, ("bar_rope", f))
    # Somebody who stood behind the left post for a long time had a knife.
    carved_sparrow(a, (-X, 0.0), 0.332, math.radians(62), 1.42, 0.15)
    a.ucx_box((0, 0.6, 4.3), (7.0, 3.4, 0.6))
    a.ground_dirt(0.6, 0.9)


def earth_wall(a):
    """Four metres of the new fort wall along +X: rammed earth and mud plaster, still wet, on a stone foot, with a plank coping. 2.7 m high, 0.6 m deep."""
    n, m = a.pick((64, 40), (22, 14), (6, 5))
    L, H = 4.0, 2.45
    for s in (-1, 1):
        X, Z = np.meshgrid(np.linspace(0, L, n), np.linspace(0.12, H, m), indexing="ij")
        flat = np.stack([X, 0 * X + s, Z], -1)
        lift = np.floor(Z / 0.42 + 0.12 * noise(flat, 0.7, 6))        # courses as they were tamped
        Y = 0.30 - 0.035 * Z / H + 0.014 * fbm(flat, 1.3, 3, 2) + 0.008 * fbm(flat, 7.0, 2, 3) + 0.010 * np.sin(lift * 2.4) - 0.018 * smoothstep(0.80, 1.0, np.abs((Z / 0.42) % 1 * 2 - 1))
        P = np.stack([X, s * Y, Z], -1)
        i, j = np.meshgrid(np.arange(n - 1), np.arange(m - 1), indexing="ij")
        q = np.stack([i * m + j, (i + 1) * m + j, (i + 1) * m + j + 1, i * m + j + 1], -1).reshape(-1, 4)
        q = q[:, ::-1] if s > 0 else q
        a.add(P, q, (np.stack([X, Z], -1) / 1.6).reshape(-1, 2)[q.reshape(-1)], "RoomMudFresh", tone=np.clip(0.5 + 0.35 * fbm(flat, 0.9, 3, 9), 0, 1).reshape(-1))
        x = 0.0
        for k in range(9):
            g = rng("ew", s, k)
            w = g.uniform(0.38, 0.56)
            rock(a, (min(x + w / 2, L - 0.15), s * 0.30, 0.10), (w * 1.1, 0.34, 0.40), "Stone", ("foot", s, k), (6, 4, 2), cuts=12)
            x += w * 0.93
    for x in (0.0, 2.0, 4.0):
        timber(a, (x, 0, -0.2), (x, 0, H + 0.10), 0.20, 0.66, "RoomLogFresh", ("post", x), bevel=0.02, wear=0.008)
    for s in (-1, 1):
        for r in range(2):
            timber(a, (-0.06, s * (0.13 + 0.24 * r), H + 0.27 - 0.11 * r), (L + 0.06, s * (0.13 + 0.24 * r), H + 0.27 - 0.11 * r), 0.29, 0.030, "WoodPale", ("cope", s, r), up=(0, s * 0.40, 0.91), bevel=0.006, wear=0.004)
    a.ground_dirt(0.4, 0.6)
    a.ucx_box((L / 2, 0, H / 2 + 0.1), (L, 0.62, H + 0.3))


def standing_shield(a):
    """Plank shield with a prop behind it, 0.95 m wide and 1.45 m high, plain wood. The front faces -Y."""
    g = rng("shield")
    for k in range(6):
        x, top = -0.39 + 0.156 * k, 1.43 + g.uniform(-0.03, 0.03)
        timber(a, (x, 0, 0.0), (x + g.uniform(-.004, .004), 0.16 * top / 1.45, top), 0.150, 0.032, "WoodGrey", ("plank", k), up=(0, -1, 0.1), bevel=0.006, wear=0.005, tone=g.uniform(0.25, 0.75))
    for z in (0.35, 1.05):
        timber(a, (-0.46, 0.035 + 0.11 * z, z), (0.46, 0.035 + 0.11 * z, z), 0.035, 0.07, "WoodDark", ("batten", z), bevel=0.006)
    log(a, (0, 0.16, 1.15), (0.02, 0.78, 0.0), 0.026, 0.026, "WoodGrey", "prop")
    a.ground_dirt(0.2, 0.9)
    a.ucx_hull([(x, y, z) for x in (-0.48, 0.48) for y, z in ((-0.04, 0), (0.10, 0), (0.12, 1.45), (0.24, 1.45))])


def carved_sparrow(a, centre, radius, angle, z, size):
    """A sparrow cut into the bark of an upright log, a hand wide: the pale wood below shows, and the knife went deeper for the wing, the eye and the feet."""
    def on(points, lift):
        u, v = np.asarray(points, float).T * size
        return np.stack([centre[0] + (radius + lift) * np.cos(angle + u / radius), centre[1] + (radius + lift) * np.sin(angle + u / radius), z + v], -1)

    def patch(points, mat, lift):
        P = np.asarray(points, float)
        P = np.vstack([P.mean(0), P])
        a.add(on(P, lift), [(0, k, k % (len(P) - 1) + 1) for k in range(1, len(P))], np.vstack([P[[0, k, k % (len(P) - 1) + 1]] for k in range(1, len(P))]) * size, mat, tone=0.8)

    def cut(points, width):
        for p, q in zip(points, points[1:]):
            p, q = np.asarray(p, float), np.asarray(q, float)
            side = unit(np.array([p[1] - q[1], q[0] - p[0]])) * width / 2
            patch([p - side, q - side, q + side, p + side], "WoodCharred", 0.0185)

    ring = np.linspace(0, 2 * math.pi, 20, endpoint=False)
    patch([(0.30 * math.cos(t) + 0.02 * math.cos(3 * t), 0.20 * math.sin(t) - 0.06 * math.cos(t)) for t in ring], "WoodPale", 0.016)
    patch([(-0.27 + 0.135 * math.cos(t), 0.17 + 0.125 * math.sin(t)) for t in ring], "WoodPale", 0.0165)
    patch([(-0.39, 0.21), (-0.52, 0.155), (-0.385, 0.12)], "WoodPale", 0.0165)
    patch([(0.20, -0.02), (0.22, -0.16), (0.56, -0.20), (0.60, -0.10)], "WoodPale", 0.0165)
    cut([(-0.12, 0.08), (0.02, -0.04), (0.18, -0.09), (0.36, -0.10)], 0.030)
    cut([(-0.12, 0.08), (0.06, 0.07), (0.22, 0.00), (0.36, -0.10)], 0.026)
    cut([(0.00, 0.03), (0.16, -0.04)], 0.018)
    cut([(0.34, -0.10), (0.57, -0.15)], 0.018)
    cut([(-0.33, 0.205), (-0.29, 0.205)], 0.040)
    cut([(-0.40, 0.165), (-0.49, 0.158)], 0.014)
    for x in (-0.05, 0.07):
        cut([(x, -0.19), (x - 0.03, -0.33)], 0.020)
        cut([(x - 0.12, -0.34), (x + 0.03, -0.33)], 0.016)


def straw_man(a):
    """Practice target: a post with a straw body and a cross-bar, full of holes. 1.75 m."""
    log(a, (0, 0, -0.4), (0.01, 0, 1.78), 0.065, 0.055, "WoodGrey", "post")
    log(a, (-0.52, 0.02, 1.36), (0.52, 0.02, 1.38), 0.035, 0.03, "WoodGrey", "arm")
    P = [(0.10, 0.62), (0.17, 0.70), (0.185, 0.95), (0.17, 1.08), (0.20, 1.30), (0.15, 1.46), (0.08, 1.50)]
    lathe(a, P, "StrawGold", (0, 0, 0), (26, 14, 8), rough=0.03, tone=0.3)
    g = rng("belly")            # the belly is torn open on the side of the spears: dark holes with straw hanging out of them
    for k in range(6):
        t, z, w = -math.pi / 2 + g.uniform(-0.75, 0.75), g.uniform(0.82, 1.12), g.uniform(0.03, 0.055)
        out = np.array([math.cos(t), math.sin(t), 0.0])
        rock(a, out * 0.172 + [0, 0, z], (w * 1.3, w * 1.3, w * 2.4), "WoodCharred", ("hole", k), (5, 3, 2), cuts=6)
        c = a.pick(46, 20, 5)
        blades(a, np.tile(out * 0.175 + [0, 0, z], (c, 1)) + g.normal(0, w * 0.45, (c, 3)), out * 0.8 + g.normal(0, 0.45, (c, 3)) - [0, 0, 0.7], g.uniform(0.08, 0.24, c), 0.007 * a.pick(1, 1.6, 3), "StrawGold", ("guts", k), 0.3, tone=g.uniform(0.2, 1.0, c))
    lathe(a, [(0.04, 1.52), (0.105, 1.57), (0.115, 1.68), (0.07, 1.78), (0.02, 1.80)], "StrawGold", (0, 0, 0), (20, 10, 6), rough=0.02, tone=0.4)
    for k, z in enumerate((0.78, 1.02, 1.36, 1.52)):
        lashing(a, (0, 0, z), (0, 0, 1), (0.185, 0.18, 0.20, 0.09)[k], 3, 0.008, ("tie", z), 0.05)
    g = rng("target")
    n = a.pick(420, 160, 40)
    t, z = g.uniform(0, 2 * math.pi, n), g.uniform(0.62, 1.78, n)
    out = np.stack([np.cos(t), np.sin(t), 0 * t], -1)
    r = np.interp(z, [0.62, 0.70, 0.95, 1.08, 1.30, 1.46, 1.52, 1.68, 1.78], [0.10, 0.17, 0.185, 0.17, 0.2, 0.15, 0.08, 0.115, 0.07])
    blades(a, out * r[:, None] + np.stack([0 * z, 0 * z, z], -1), out * 0.7 + g.normal(0, 0.6, (n, 3)) - [0, 0, 0.4], g.uniform(0.05, 0.16, n), 0.006 * a.pick(1, 1.6, 3), "StrawGold", "straw", 0.3, tone=g.uniform(0, 0.8, n))
    a.ground_dirt(0.3, 0.8)
    a.ucx_beam((0, 0, 0), (0, 0, 1.78), 0.19)


def spear_rack(a):
    """Rack with seven long spears leaning in it, 2.4 m wide and 3.4 m high at the points."""
    for s in (-1, 1):
        for y in (-0.35, 0.35):
            log(a, (s * 1.1, y, 0.0), (s * 1.1, 0, 1.30), 0.045, 0.04, "WoodGrey", ("leg", s, y))
    log(a, (-1.25, 0, 1.26), (1.25, 0, 1.28), 0.05, 0.045, "WoodGrey", "bar")
    for k in range(7):
        g = rng("rack", k)
        x = -0.9 + 0.3 * k
        p, q = np.array([x, -0.42, 0.0]), np.array([x + g.uniform(-.06, .06), 0.30, 3.1 + g.uniform(-.1, .1)])
        log(a, p, q, 0.018, 0.015, "LacquerBlack" if k % 3 else "WoodHandle", ("shaft", k), rough=0.0, bow=0.002)
        timber(a, q, q + unit(q - p) * 0.24, 0.030, 0.010, "SteelBlade", ("blade", k), up=(0, 1, 0), bevel=0.002, wear=0, taper=0.12, bow=0, seg=1)
    a.ucx_hull([(x, y, z) for x in (-1.25, 1.25) for y, z in ((-0.45, 0), (0.38, 0), (-0.1, 1.4), (0.12, 1.4))])


def drum_hide(a, s):
    """One hide of the war drum on the side s, before the drum is laid on its side: ox hide with the darker line of the back across it, beaten dark and smooth a little off the
    middle, bent over the rim, and pulled down between the tacks that hold it."""
    m = a.pick(120, 60, 24)
    t = np.linspace(0, 2 * math.pi, m, endpoint=False)
    pull = 0.5 + 0.5 * np.cos(30 * t + math.pi)                                # 1 in the middle between two tacks
    rows = [(r, 0.430 + 0.002 * (1 - r / 0.485)) for r in np.linspace(0.024, 0.485, a.pick(19, 10, 5))] + [(0.502, 0.426), (0.510, 0.414)]
    rows += [(0.507 + 0.35 * (0.42 - h) + 0.0045 + 0.0012 * k * pull * (1 + 0.6 * np.sin(7 * t + 1)), h) for k in range(5) for h in [0.400 - 0.0165 * k + 0.0035 * k * pull]]
    P = np.stack([np.stack(np.broadcast_arrays(r * np.cos(t), r * np.sin(t), s * h), -1) for r, h in rows])
    r, at = np.hypot(P[..., 0], P[..., 1]), P * [1, 1, 0.5] + 7.0 * s
    back = np.exp(-((P[..., 0] * 0.94 + P[..., 1] * 0.34 + 0.05 + 0.03 * noise(at, 3.0, 2)) / 0.055) ** 2)
    beaten = smoothstep(0.31, 0.09, np.hypot(P[..., 0] - 0.03, P[..., 1] + 0.05) + 0.045 * noise(at, 6.0, 5) + 0.02 * noise(at, 17.0, 6))
    tone = 0.56 + 0.26 * fbm(at, 4.0, 3, 3) + 0.10 * noise(at, 21.0, 4) - 0.07 * back - 0.21 * beaten - 0.10 * smoothstep(0.36, 0.49, r) - 0.10 * smoothstep(0.49, 0.53, r)
    tone = np.clip(tone, 0.04, 1).reshape(-1)
    i, j = np.meshgrid(np.arange(len(P) - 1), np.arange(m), indexing="ij")
    k = (j + 1) % m
    q = np.stack([i * m + j, (i + 1) * m + j, (i + 1) * m + k, i * m + k], -1).reshape(-1, 4)[:, ::s]
    V, smooth = P.reshape(-1, 3), beaten.reshape(-1)[q].mean(1) > 0.45
    flat = V[:, :2] * (1 + np.maximum(0, 0.43 - np.abs(V[:, 2:])) / 0.5) / 2.2
    for mat, chosen in (("RoomHide", ~smooth), ("RoomHideBeaten", smooth)):
        use, new = np.unique(q[chosen], return_inverse=True)
        a.add(V[use], new.reshape(-1, 4), flat[q[chosen].reshape(-1)], mat, tone=tone[use])
    a.add(P[0], [tuple(range(m))[::s]], flat[:m][::s], "RoomHideBeaten", tone=tone[:m])


def war_drum(a):
    """Signal drum on a stand, 2 m high. The skins face -Y and +Y."""
    R = np.array([[1, 0, 0], [0, 0, 1], [0, -1, 0.0]])
    before = len(a.V)
    lathe(a, [(0.50, -0.42), (0.56, -0.25), (0.585, 0.0), (0.56, 0.25), (0.50, 0.42)], "WoodDark", sides=(36, 18, 10), caps=(False, False), tone=0.55)
    for s in (-1, 1):
        drum_hide(a, s)
        for k in range(a.pick(30, 15, 0)):
            t = 2 * math.pi * k / a.pick(30, 15, 1)
            rock(a, (0.529 * math.cos(t), 0.529 * math.sin(t), s * 0.375), (0.035, 0.035, 0.035), "IronForged", ("nail", s, k), (2, 2, 2), cuts=0, rough=0)
    for i in range(before, len(a.V)):
        a.V[i] = a.V[i] @ R.T + [0, 0, 1.25]
    for s in (-1, 1):
        for y in (-0.36, 0.36):
            timber(a, (s * 0.78, y * 1.25, 0.0), (s * 0.66, y, 2.02), 0.10, 0.10, "WoodDark", ("leg", s, y), bevel=0.012)
        for z in (0.58, 1.95):
            timber(a, (s * 0.72, -0.44, z), (s * 0.72, 0.44, z), 0.08, 0.09, "WoodDark", ("side", s, z), bevel=0.01)
    for y in (-0.36, 0.36):
        for z in (0.62, 2.0):
            timber(a, (-0.9, y, z), (0.9, y, z), 0.085, 0.10, "WoodDark", ("bar", y, z), bevel=0.012)
    a.ucx_box((0, 0, 1.0), (1.55, 0.95, 2.0))


def camp_curtain(a):
    """War camp curtain without any crest, 4 m along +X and 1.9 m high, on three poles."""
    n, m = a.pick((130, 26), (44, 10), (12, 4))
    U, V = np.meshgrid(np.linspace(0, 1, n), np.linspace(0, 1, m), indexing="ij")
    flat = np.stack([U * 4, V * 1.8, 0 * U], -1)
    pole = np.minimum(np.abs(U - 0.5), np.minimum(U, 1 - U)) * 4
    sag = 0.10 * np.sin(np.clip(pole / 1.0, 0, 1) * math.pi / 2)
    fold = 0.045 * np.sin(U * 44 + 2.0 * noise(flat, 0.8, 2)) * (0.35 + 0.65 * (1 - V)) + 0.05 * fbm(flat, 0.7, 2, 3) * (1 - V * 0.8)
    P = np.stack([U * 4.0, fold, 0.06 + V * (1.86 - sag * V) + 0.02 * np.sin(U * 21) * (1 - V)], -1)
    sheet(a, P, 0.006, "Linen", 0.6, tone=0.45, dirt=np.tile((0.75 * smoothstep(0.35, 0.0, V + 0.12 * noise(flat, 2.0, 5))).reshape(-1), 2))
    for x in (0.0, 2.0, 4.0):
        log(a, (x, 0.05, -0.35), (x, 0.05, 2.08), 0.032, 0.028, "WoodDark", ("pole", x))
        lashing(a, (x, 0.04, 1.88), (0, 0, 1), 0.042, 4, 0.006, ("tie", x))
    rope(a, [(0, 0.03, 1.93), (1.0, 0.0, 1.85), (2.0, 0.03, 1.93), (3.0, 0.0, 1.85), (4.0, 0.03, 1.93)], 0.009, "line")
    a.ucx_box((2.0, 0, 0.98), (4.0, 0.14, 1.95))


def charcoal_kiln(a):
    """Clay dome kiln with a stone mouth on -Y, still warm. 3.4 m across, 1.7 m high."""
    n, m = a.pick((96, 40), (22, 10), (12, 5))
    t, f = np.linspace(0, 2 * math.pi, n, endpoint=False), np.linspace(0, 1, m)

    def dome(t, f, lift=0.0):
        wide = 1.7 * np.cos(np.clip(f, 0, 1) * math.pi / 2) ** 0.72 + 0.02
        R = np.stack(np.broadcast_arrays(wide * np.cos(t), wide * np.sin(t), -0.1 + 1.75 * np.sin(f * math.pi / 2)), -1)
        return R + unit(R + [0, 0, 0.2]) * (0.07 * fbm(R, 1.2, 3, 2) + 0.028 * fbm(R, 5.0, 3, 3) + lift)[..., None]

    R = dome(t[None], f[:, None])
    uv = np.stack(np.broadcast_arrays(np.linspace(0, 8, n + 1)[None], (f * 2.0)[:, None]), -1)
    soot = np.clip(1.3 - np.abs(np.arctan2(R[..., 1], R[..., 0]) + math.pi / 2) * 1.6, 0, 1) * 0.9
    a.loft(R, quad_uv(uv), "MudWall", caps=(False, True), tone=np.clip(0.55 + 0.35 * fbm(R, 2.2, 3, 8) - 0.5 * soot, 0, 1).reshape(-1))
    g = rng("clay")             # it dried, cracked with every fire, and was daubed over again
    for k in range(a.pick(16, 5, 0)):
        at, way = np.array([g.uniform(0, 2 * math.pi), g.uniform(0.12, 0.72)]), g.uniform(0, 2 * math.pi)
        line = [at]
        for _ in range(int(g.integers(6, 13))):
            way += g.normal(0, 0.55)
            line.append(line[-1] + np.array([math.cos(way) * 0.065, math.sin(way) * 0.045]))
        line = np.clip(np.array(line), [-9, 0.04], [99, 0.9])
        wide = 0.010 * np.sin(np.linspace(0.25, math.pi, len(line)))[:, None] * np.array([math.sin(way), math.cos(way)])[None] * g.uniform(0.6, 1.4)
        P = np.stack([dome(*(line - wide).T, 0.010 + 0 * line[:, 0]), dome(*(line + wide).T, 0.010 + 0 * line[:, 0])], 1)
        sheet(a, P, 0.004, "WoodCharred", 0.6, tone=0.2)
    for k, (c, high, w, h) in enumerate(((-2.55, 0.42, 0.34, 0.20), (-0.55, 0.30, 0.26, 0.16), (0.35, 0.55, 0.30, 0.14), (2.2, 0.35, 0.40, 0.22))):
        u, v = np.meshgrid(np.linspace(-1, 1, a.pick(16, 7, 4)), np.linspace(-1, 1, a.pick(16, 7, 4)), indexing="ij")
        flat = np.stack([u, v, 0 * u + k], -1)
        edge = np.sqrt(u ** 2 + v ** 2) + 0.28 * fbm(flat, 1.6, 2, 7)
        P = dome(c + u * w, high + v * h, 0.045 * smoothstep(1.0, 0.55, edge) - 0.022)
        sheet(a, P, 0.004, "RoomMudFresh" if k % 2 else "MudWall", 0.8, tone=0.3 + 0.12 * k)
    for s in (-1, 1):
        for k in range(3):
            rock(a, (s * 0.50, -1.62 - 0.02 * k, 0.16 + 0.29 * k), (0.36, 0.52, 0.33), "Stone", ("jamb", s, k), (7, 4, 2), tone=0.2)
    rock(a, (0, -1.60, 1.04), (1.45, 0.50, 0.34), "Stone", "lintel", (10, 5, 3), cuts=12, tone=0.25)
    timber(a, (-0.34, -1.60, 0.42), (0.34, -1.60, 0.42), 0.12, 0.85, "WoodCharred", "mouth", bevel=0.01, tone=0.0)
    g = rng("kiln")
    for k in range(a.pick(22, 12, 5)):
        c = np.array([g.uniform(-.32, .32), -1.72 + g.uniform(-.14, .06), g.uniform(0.02, 0.12)])
        rock(a, c, g.uniform(0.07, 0.16, 3), "Embers" if k % 3 == 0 else "WoodCharred", ("coal", k), (4, 3, 2), cuts=7)
    log(a, (0.55, 0.65, 1.2), (0.60, 0.70, 2.05), 0.12, 0.10, "MudWall", "flue", tone=0.1)
    a.ground_dirt(0.4, 0.5)
    a.ucx_hull([(rr * math.cos(q), rr * math.sin(q), z) for rr, z in ((1.75, 0), (1.55, 0.8), (0.9, 1.5)) for q in np.linspace(0, 2 * math.pi, 10, endpoint=False)])
    a.ucx_box((0, -1.65, 0.6), (1.5, 0.5, 1.2))


def lean_to(a):
    """Charcoal burner's shed: open towards -Y, 4.2 x 2.8 m, bark and thatch roof, a bench inside."""
    for x in (-2.0, 0.0, 2.0):
        log(a, (x, -1.3, -0.3), (x, -1.3, 2.35), 0.075, 0.065, "WoodDark", ("front", x))
        log(a, (x, 1.3, -0.3), (x, 1.3, 1.65), 0.07, 0.06, "WoodDark", ("rear", x))
        log(a, (x, -1.65, 2.48), (x, 1.65, 1.62), 0.055, 0.05, "WoodDark", ("rafter", x))
        a.ucx_beam((x, -1.3, 0), (x, -1.3, 2.35), 0.09)
        lashing(a, (x, -1.3, 2.34), (1, 0, 0), 0.085, 4, 0.008, ("tie", x), 0.2)
    for y, z in ((-1.3, 2.32), (0.0, 1.98), (1.3, 1.64)):
        log(a, (-2.3, y, z), (2.3, y, z), 0.055, 0.05, "WoodDark", ("purlin", y))
    n, m = a.pick((60, 26), (22, 10), (6, 4))
    X, V = np.meshgrid(np.linspace(-2.5, 2.5, n), np.linspace(0, 1, m), indexing="ij")
    flat = np.stack([X, V * 3.6, 0 * X], -1)
    Y = -1.95 + 3.8 * V
    Z = 2.70 - 0.985 * V + 0.05 * fbm(flat, 1.2, 3, 3) + 0.03 * fbm(flat, 6.0, 2, 4)
    slab(a, np.stack([X, Y, Z], -1), 0.20, np.stack([X, V * 3.6], -1) / TILES["ThatchWeathered"], "ThatchWeathered", tone=0.45)
    g = rng("leanto")
    for edge, aim in (((-1.95, 2.62), (0, -1, -0.5)), ((1.85, 1.66), (0, 1, -0.7))):
        c = a.pick(700, 250, 60)
        blades(a, np.stack([g.uniform(-2.5, 2.5, c), np.full(c, edge[0]) + g.uniform(-.03, .06, c), edge[1] + g.uniform(-.08, .09, c)], -1), np.asarray(aim) + g.normal(0, 0.35, (c, 3)), g.uniform(0.08, 0.24, c), 0.007 * a.pick(1, 1.6, 3), "ThatchWeathered", ("eave", edge[0]), 0.3)
    boards(a, -2.0, 2.0, 0.0, 1.62, 1.36, "back", "WoodGrey", 0.022, 0.22)
    for s in (-1, 1):
        for k in range(9):
            y = -0.2 + 0.18 * k
            timber(a, (s * 2.05, y, 0.0), (s * 2.05, y, 1.95 - 0.20 * (y + 0.2)), 0.172, 0.022, "WoodGrey", ("side", s, k), up=(s, 0, 0), bevel=0.004)
    timber(a, (-1.8, 0.85, 0.42), (0.6, 0.85, 0.42), 0.42, 0.05, "WoodGrey", "bench", bevel=0.01)
    for x in (-1.6, 0.4):
        log(a, (x, 0.85, 0), (x, 0.85, 0.40), 0.09, None, "WoodDark", ("bleg", x))
    a.ground_dirt(0.4, 0.9)
    a.ucx_box((0, 1.36, 0.82), (4.1, 0.12, 1.65))
    for s in (-1, 1):
        a.ucx_box((s * 2.05, 0.55, 0.9), (0.10, 1.75, 1.8))
    a.ucx_box((-0.6, 0.85, 0.22), (2.4, 0.44, 0.45))
    a.ucx_hull([(x, y, z) for x in (-2.5, 2.5) for y, z in ((-1.95, 2.55), (-1.95, 2.8), (1.85, 1.55), (1.85, 1.85))])


def plank_bridge(a):
    """Log bridge with a plank deck, 6 m along X and 2.3 m wide. The pivot is the middle of the deck surface."""
    for y in (-0.8, 0.0, 0.8):
        log(a, (-3.2, y, -0.20), (3.2, y, -0.20), 0.15, 0.14, "RoomLogFresh", ("bearer", y), rough=0.01, sides=(14, 8, 6))
    x, k = -3.0, 0
    while x < 2.95:
        g = rng("bridge", k)
        w = g.uniform(0.20, 0.30)
        timber(a, (x + w / 2, -1.15 + g.uniform(-.05, .05), -0.025), (x + w / 2, 1.15 + g.uniform(-.05, .05), -0.025), w - 0.012, 0.05, "WoodPale" if g.random() < 0.6 else "WoodGrey", ("plank", k), bevel=0.008, wear=0.004)
        x += w
        k += 1
    for s in (-1, 1):
        log(a, (-3.0, s * 1.02, 0.045), (3.0, s * 1.02, 0.045), 0.05, 0.045, "RoomLogFresh", ("edge", s))
    a.ucx_box((0, 0, -0.10), (6.1, 2.3, 0.20))


def pit_frame(boarded):
    """Timber frame that holds up an earth roof: two posts and a cap across X, 2.6 m wide and 2.25 m high. The boards on top hang where the camera
    follows a fighter, so frames across a fighting line go without them."""
    return lambda a: _pit_frame(a, boarded)


def _pit_frame(a, boarded):
    for s in (-1, 1):
        log(a, (s * 1.22, 0, -0.25), (s * 1.14, 0, 2.08), 0.10, 0.09, "WoodDark", ("post", s), rough=0.012)
        a.ucx_beam((s * 1.22, 0, 0), (s * 1.14, 0, 2.1), 0.11)
    log(a, (-1.45, 0, 2.17), (1.45, 0, 2.17), 0.11, 0.10, "WoodDark", "cap", rough=0.012)
    for s in (-1, 1):
        log(a, (s * 1.17, 0, 1.60), (s * 0.72, 0, 2.10), 0.045, 0.045, "WoodDark", ("knee", s))
    g = rng("pit")
    for k in range(7 if boarded else 0):
        x = -1.05 + 0.35 * k
        timber(a, (x, -0.62, 2.29 + g.uniform(-.01, .02)), (x, 0.62, 2.29 + g.uniform(-.01, .02)), 0.26, 0.03, "WoodGrey", ("lag", k), bevel=0.005, wear=0.006)
    a.ground_dirt(0.4, 0.8)


def ladder(a):
    """Bamboo ladder, 3.2 m, leaning towards +Y."""
    for s in (-1, 1):
        bamboo(a, (s * 0.23, 0, 0), (s * 0.20, 0.55, 3.2), 0.028, 0.024, ("rail", s))
    for k in range(9):
        f = (k + 0.8) / 9.6
        c = np.array([0, 0.55 * f, 3.2 * f])
        bamboo(a, c - [0.27, 0, 0], c + [0.27, 0, 0], 0.017, 0.016, ("rung", k))
        for s in (-1, 1):
            lashing(a, c + [s * 0.215, 0, 0], (1, 0, 0.2), 0.030, 3, 0.004, ("tie", k, s), cross=None)
    a.ucx_hull([(x, y, z) for x in (-0.27, 0.27) for y, z in ((-0.05, 0), (0.05, 0), (0.5, 3.2), (0.6, 3.2))])


KIT = {
    "SM_RoomCedarMid_A": (distant("SM_TreeCedar_A", 1), "trunk centre on the ground"),
    "SM_RoomCedarMid_B": (distant("SM_TreeCedar_B", 1), "trunk centre on the ground"),
    "SM_RoomCedarMid_C": (distant("SM_TreeCedar_C", 1), "trunk centre on the ground"),
    "SM_RoomCedarFar_A": (distant("SM_TreeCedar_A", 2), "trunk centre on the ground"),
    "SM_RoomCedarFar_B": (distant("SM_TreeCedar_B", 2), "trunk centre on the ground"),
    "SM_RoomCedarFar_C": (distant("SM_TreeCedar_C", 2), "trunk centre on the ground"),
    "SM_RoomBamboo_A": (grove_bamboo(11.5, 0.052, 0.16, 0.42), "culm on the ground"),
    "SM_RoomBamboo_B": (grove_bamboo(9.0, 0.042, 0.26, 0.34), "culm on the ground"),
    "SM_RoomBamboo_C": (grove_bamboo(13.0, 0.085, 0.10, 0.50), "culm on the ground"),
    "SM_RoomBambooMid_A": (distant("SM_RoomBamboo_A", 1, grove_bamboo(11.5, 0.052, 0.16, 0.42)), "culm on the ground"),
    "SM_RoomBambooMid_B": (distant("SM_RoomBamboo_B", 1, grove_bamboo(9.0, 0.042, 0.26, 0.34)), "culm on the ground"),
    "SM_RoomBambooMid_C": (distant("SM_RoomBamboo_C", 1, grove_bamboo(13.0, 0.085, 0.10, 0.50)), "culm on the ground"),
    "SM_RoomBambooStump_A": (bamboo_stump, "first culm on the ground"),
    "SM_RoomSasa_A": (bush(0.55, 1.1, 46, (0, 2), "RoomBambooLeaf", 0.45), "centre on the ground"),
    "SM_RoomBush_A": (bush(1.05, 1.5, 95, (0, 2), "RoomBushLeaf", 0.25), "centre on the ground"),
    "SM_RoomFern_A": (bush(0.45, 0.9, 26, (2, 4), "RoomBushLeaf", 0.55), "centre on the ground"),
    "SM_RoomLeafLitter_A": (leaf_litter, "centre on the ground"),
    "SM_RoomPersimmon_A": (persimmon, "trunk on the ground"),
    "SM_RoomPalisade_A": (palisade(False), "left end on the ground, along +X, rails to +Y"),
    "SM_RoomPalisade_B": (palisade(True), "as A, two logs broken off"),
    "SM_RoomSpikes_A": (spiked_barrier, "centre on the ground, along X"),
    "SM_RoomPost_A": (great_post(5.2, 0.25, True), "centre on the ground"),
    "SM_RoomPost_B": (great_post(6.6, 0.32, True), "centre on the ground"),
    "SM_RoomPost_C": (great_post(2.1, 0.20, False), "centre on the ground"),
    "SM_RoomLogPile_A": (log_pile, "centre on the ground, along X"),
    "SM_RoomTrunk_A": (fallen_trunk, "middle of its axis, along X"),
    "SM_RoomTower_A": (watch_tower, "centre on the ground, ladder to -Y"),
    "SM_RoomFortGate_A": (fort_gate, "threshold centre on the ground, outside to -Y"),
    "SM_RoomEarthWall_A": (earth_wall, "left end on the ground, along +X"),
    "SM_RoomShield_A": (standing_shield, "centre on the ground, front to -Y"),
    "SM_RoomStrawMan_A": (straw_man, "post on the ground"),
    "SM_RoomSpearRack_A": (spear_rack, "centre on the ground"),
    "SM_RoomDrum_A": (war_drum, "centre on the ground"),
    "SM_RoomCurtain_A": (camp_curtain, "left pole on the ground, along +X"),
    "SM_RoomKiln_A": (charcoal_kiln, "centre on the ground, mouth to -Y"),
    "SM_RoomLeanTo_A": (lean_to, "centre on the ground, open to -Y"),
    "SM_RoomBridge_A": (plank_bridge, "middle of the deck surface, along X"),
    "SM_RoomPitFrame_A": (pit_frame(True), "centre of the floor, spans X"),
    "SM_RoomPitFrame_B": (pit_frame(False), "as A, without the boards"),
    "SM_RoomLadder_A": (ladder, "foot, leaning to +Y"),
}
