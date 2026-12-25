"""Who appears in chapter 4, in the same form as character_cast.py.

The same red soldier fights against you and, a minute later, beside you. So the side is not a colour: Higaki's men wear a flat hat, yours are
bare-headed with a white cord round the brow, knotted behind, and its two ends stand off the neck. Hat and cord are loose meshes that hang on
the head (SM_RedHat_A, SM_WhiteCord_A); without either of them the body is a man with his hair tied up.
The three new ones own an outline each: the monk a cowl on a short bell of black cloth with hanging sleeves, the drummer bare arms and a
twisted cloth round his head behind the drum, Higaki plates as wide as a door, thigh guards, and loose hair, because he came without a helmet.
"""
import dataclasses
import functools
import math

import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree

import character_cast as earlier
import character_cast_ch2 as before
import character_cast_ch3 as town_cast
import character_gear as gear
import character_kosode
import character_town as town
import character_wear as wear
from character_cast import MIDDLE_MAN, MIDDLE_WOMAN, OLD_MAN, YOUNG_MAN, YOUNG_WOMAN, Person, both, oddly
from character_head import Looks
from hata_mesh import TILES, Asset, catmull, cube_sphere, fbm, layout, noise, rng, rope, smoothstep, strip_centre, tube, unit
from character_wear import plate, slab

Cut = functools.partial(character_kosode.Cut, bag=(0.05, 0.08))
HAT, CORD = "SM_RedHat_A", "SM_WhiteCord_A"         # build_character.py writes them from d.loose, with the head bone as their origin


# What the armour of this chapter has in common -----------------------------------------------------------------------------------------
def bleached(a, first, mat, others, key, share=0.35, spread=0.16):
    """Ten summers have not treated every plate alike. Of what was added since piece `first` and is made of `mat`, some plates are of one of
    `others` instead, and each has its own tone."""
    r = rng("bleached", key)
    ends = np.cumsum([len(v) for v in a.V])
    was, seen = a.mats.index(mat), {}
    for f, face in enumerate(a.faces):
        piece = int(np.searchsorted(ends, face[0], side="right"))
        if piece < first or a.mat[f] != was:
            continue
        if piece not in seen:
            new = others[int(r.integers(len(others)))] if r.random() < share else mat
            if new not in a.mats:
                a.mats.append(new)
            seen[piece] = a.mats.index(new)
            a.mask[piece][:, 2] = np.clip(a.mask[piece][:, 2] + r.uniform(-spread, spread), 0, 1)
            if new == "LacquerHat":                     # black that is still there; bare spots of it would be the colour of skin
                a.mask[piece][:, 0] = np.minimum(a.mask[piece][:, 0], 0.62)
        a.mat[f] = seen[piece]


def under_shin_guards(d, mat, rows, m, lining=False):
    """Leg wraps that go with the shin as the guard over them does. With the weights of the skin they come one centimetre out through it when the foot turns."""
    for side in "lr":
        with d.outfit.rigid(**{f"calf_{side}": 1.0}):
            wear.shin_wraps(d.outfit, d.surface, d.J, mat, rows, m, sides=side)
        if not lining:
            continue
        # The knee under the hem of wide trousers: cloth that bends with it. Without it one looks into the empty leg when he crouches.
        hip, knee, ankle = (d.J[f"{side}-{name}"] for name in ("upper-leg", "knee", "ankle"))
        q = np.linspace(0, 2 * math.pi, m + 1)
        rings = []
        for f in np.linspace(-0.30, 0.22, 8):
            c = knee + (hip - knee) * -f if f < 0 else knee + (ankle - knee) * f
            way = np.stack([np.cos(q), np.sin(q), 0 * q], -1)
            hit = [d.surface.tree.ray_cast(Vector(c + 0.13 * w), Vector(-w), 0.13)[0] for w in way]
            rings.append([(np.array(h) if h else c + 0.055 * w) + 0.0085 * w for h, w in zip(hit, way)])
        G = np.array(rings)[::-1]
        G[:, -1] = G[:, 0]
        uv = np.stack(np.broadcast_arrays(q[None] * 0.055, np.linspace(0, 0.22, len(G))[:, None]), -1) / TILES[layout(mat)]
        slab(d.outfit, G[:, ::-1], 0.0025, uv[:, ::-1], mat, tone=0.6, dirt=0.5)


def twisted(a, P, r, key, mat, **mask):
    """A cord of two strands, for a piece that is seen from one metre; rope() has three and costs three times as much."""
    run = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(P, axis=0), axis=1))])
    s = np.linspace(0, run[-1], max(4, int(run[-1] / (r * 1.15))))
    P = np.stack([np.interp(s, run, P[:, k]) for k in range(3)], -1)
    T = unit(np.gradient(P, axis=0))
    e1 = unit(np.cross(T, unit(np.array([0.31, 0.22, 0.93]))))
    e2 = np.cross(T, e1)
    for k in (0, 1):
        w = (s / (r * 7.0) * 2 * math.pi + k * math.pi)[:, None]
        tube(a, P + (e1 * np.cos(w) + e2 * np.sin(w)) * r * 0.46, r * 0.66, mat, (key, k), 6, caps=(True, True), **mask)


def white_cord(a, face, mat="HempWhite"):
    """The sign of those who have changed sides: a white cord twice round the brow, knotted behind. The ends are long enough to be seen from
    behind at twelve metres, and stiff enough to stand off a back plate."""
    c = wear.SKULL + [0, 0.0, 0.0]
    n = a.pick(61, 31, 17)
    t = np.linspace(0, 2 * math.pi, n)
    for k, lift in enumerate((0.036, 0.021)):
        D = unit(np.stack([np.cos(t), np.sin(t), (lift + 0.012 * np.cos(t - math.pi * 1.5)) / 0.1 + 0 * t], -1))
        P = face.cast(c, D) + D * (0.0110 + 0.0070 * smoothstep(-0.6, 0.4, D[:, 1]))[:, None]          # over the hair behind
        for _ in range(4):                          # pulled tight: it spans the temples
            P[1:-1] = np.maximum(np.linalg.norm(P[1:-1] - c, axis=1), np.linalg.norm((P[:-2] + P[2:]) / 2 - c, axis=1))[:, None] * unit(P[1:-1] - c) + c
        P[-1] = P[0]
        twisted(a, P, 0.0072, ("cord", k), mat, tone=0.55, dirt=0.12)
    back = face.cast(c, unit(np.array([[0.0, 1.0, 0.26]])))[0] + [0, 0.020, 0.0]
    for s in (-1, 1):
        q = np.linspace(0, 1, 13)
        tube(a, np.stack([s * (-0.022 + 0.044 * q), 0.004 + s * 0.006 * np.cos(math.pi * q) + 0.010 * np.sin(math.pi * q), s * 0.010 * np.cos(math.pi * q)], -1) + back, 0.0094, mat, ("knot", s), 8, tone=0.5 + 0.1 * s, dirt=0.2)
        w = np.linspace(0, 1, 11)                   # a loop to each side, as of a bow
        twisted(a, catmull(np.array([(0, 0.006, 0), (s * 0.030, 0.016, 0.018), (s * 0.056, 0.018, 0.010), (s * 0.052, 0.017, -0.012), (s * 0.022, 0.014, -0.010), (0, 0.008, 0)]), 3) + back, 0.0064, ("bow", s), mat, tone=0.55, dirt=0.15)
        end = catmull(np.array([(s * 0.004, 0.010, -0.006), (s * 0.020, 0.040, -0.050), (s * 0.034, 0.058, -0.115), (s * 0.044, 0.062, -0.190 - 0.022 * (s > 0))]), 4) + back
        twisted(a, end, 0.0068, ("end", s), mat, tone=0.5, dirt=0.2)
        r = rng("tassel", s)
        for k in range(a.pick(20, 14, 4)):          # where it has come apart
            lean = r.normal(0, 0.0055, 3) * [1, 1, 0]
            tube(a, [end[-1], end[-1] + lean * 0.5 + [0, 0.002, -0.018], end[-1] + lean + [0, 0.004, -0.036 - 0.012 * r.random()]], [0.0024, 0.0020, 0.0009], mat, ("fray", s, k), 4, tone=0.55, dirt=0.3)


def red_hat(a, face):
    """The hat of Higaki's foot soldiers: iron under red lacquer, and the sun has had it for ten years."""
    first = len(a.V)
    earlier.wide_hat(a, worn=1.25, mat="LacquerRedOld")
    for V, mask in zip(a.V[first:], a.mask[first:]):        # palest where the sun stands on it, darkest under the rim
        mask[:, 2] = np.clip(mask[:, 2] + 0.30 * fbm(V, 9.0, 3, 41) + 0.20 * smoothstep(1.62, 1.70, V[:, 2]) - 0.25, 0, 1)
    wear.chin_cord(a, face, "ClothUmber", room=0.012)              # the spearman and the cook have broader jaws


def thread_knots(a, tree, places, key, mat="ThreadRed"):
    """One knot for each man who stays dead: short red ends that somebody has pulled through the lacing."""
    r = rng("knots", key)
    V, F = cube_sphere(1)
    V = np.asarray(V)
    for x, z in places:
        hit, way = tree.ray_cast((x, -0.60, z), (0, 1, 0))[:2]
        if hit is None:
            continue
        at, out = np.array(hit), np.array(way)
        out = out if out[1] < 0 else -out
        a.add(V * 0.0036 + at + out * 0.003, F, np.tile([[0, 0], [.02, 0], [.02, .02], [0, .02]], (len(F), 1)), mat, tone=0.55)
        for s in (-1, 1):
            d = r.normal(0, 0.0035, 2)
            tube(a, [at + out * 0.004, at + out * 0.007 + [s * 0.005 + d[0], 0, -0.008], at + out * 0.004 + [s * 0.006 + d[1], 0, -0.021 - 0.007 * r.random()]], [0.0013, 0.0012, 0.0007], mat, ("knot end", x, z, s), 4, tone=0.5)


def wound(a, trees, centre, tilt, width, mat, key, turns=2, lift=0.006, span=0.0, tone=0.45, start=0.0):
    """A strip of cloth wound round head or neck: each turn lies on the last one, a little askew, with pleats that run along it. `centre` is
    the middle of the turn, `tilt` how much higher it is behind than in front, `span` how far it bridges hollows."""
    n, m = a.pick((97, 11), (57, 8), (25, 4))
    r_ = rng("wound", key)
    for turn in range(turns):
        t, f = np.linspace(0, 2 * math.pi, n), np.linspace(-0.5, 0.5, m)
        off, lean = r_.uniform(-0.16, 0.16) * width, r_.uniform(-0.010, 0.010)
        height = centre[2] + tilt * np.sin(t) + lean * np.cos(t + turn) + off
        wide = width * (1 + 0.16 * noise(np.stack([np.cos(t), np.sin(t), 0 * t + turn], -1), 1.6, int(r_.integers(99))))
        wide[-1] = wide[0]
        P = np.zeros((n, m, 3))
        for i in range(n):
            way = Vector((math.cos(t[i]), math.sin(t[i]), 0.0))
            for j in range(m):
                z = height[i] + f[j] * wide[i]
                hits = [tree.ray_cast(Vector((centre[0], centre[1], z)) + way * 0.45, -way, 0.45)[0] for tree in trees]
                P[i, j] = max((0.0 if hit is None else Vector((hit.x - centre[0], hit.y - centre[1], 0)).length for hit in hits)), 0, z
        R = P[..., 0]
        R[-1] = R[0]
        floor = np.max([np.roll(R[:-1], k, 0) for k in range(-4, 5)], 0)            # a seam or a fold in what lies below is no reason to sink in
        floor = np.concatenate([floor, floor[:1]])
        for _ in range(int(6 + 40 * span)):
            R[1:-1] = np.maximum(R[1:-1], (R[:-2] + R[2:]) / 2)
            R[0] = R[-1] = np.maximum(R[0], (R[1] + R[-2]) / 2)
            if span > 0.25:
                R[:, 1:-1] = np.maximum(R[:, 1:-1], (R[:, :-2] + R[:, 2:]) / 2)
        R = np.minimum(R, floor + 0.004 + span * 0.03)
        ring = np.stack([np.cos(t), np.sin(t)], -1)
        phase = f[None] * 2.6 + 0.8 * noise(np.stack(np.broadcast_arrays(ring[:, :1], ring[:, 1:], f[None] * 0 + turn), -1), 1.5, 8) + 0.2 * turn
        fold = phase - np.floor(phase)
        R = R + (lift + 0.0040 * turn + 0.0052 * fold ** 0.6) * (1 - 0.85 * np.abs(2 * f)[None] ** 4) + 0.0010       # both edges are turned in
        R[-1] = R[0]
        G = np.stack([centre[0] + ring[:, :1] * R, centre[1] + ring[:, 1:] * R, P[..., 2]], -1)
        G[-1] = G[0]
        out = np.broadcast_to(np.concatenate([ring, 0 * ring[:, :1]], -1)[:, None], G.shape)
        crease = np.clip(tone + 0.25 - 0.70 * np.exp(-(fold / 0.12) ** 2) - 0.2 * np.exp(-((1 - fold) / 0.06) ** 2), 0, 1)
        plate(a, G, 0.0030, np.stack(np.broadcast_arrays((t * 0.10)[:, None], f[None] * width), -1) / TILES[layout(mat)], mat, out, tone=crease, dirt=np.clip(0.12 + 0.45 * fbm(G, 9.0, 3, 5 + turn), 0, 0.7))


# Enemies ---------------------------------------------------------------------------------------------------------------------------------
def monk(d):
    """Buries whom Higaki leaves behind. His temple burnt down, and the hem of the robe was there. Everything on him was white or black once."""
    a = d.outfit
    d.trousers(mat="ClothAsh", loose=0.026, low=0.41, tone=0.40)
    wear.shin_wraps(a, d.surface, d.J, "ClothSoot", 24, 17)
    wear.sandals(a, d.surface, d.V, d.J)
    d.kosode(Cut(step=0.0145, half=0.334, length=0.860, cuff=0.600, sleeve=0.340, wrist=0.190, bag=(0.03, 0.08), v_depth=0.215, mat="ClothBlack", band="ClothSoot", shirt="HempWhite", fine=False, worn=2.0, fray=260, gather=0.08,
                 patches=(([(-.22, .30), (-.10, .295), (-.105, .43), (-.215, .435)], "ClothSoot", 0.6), ([(.43, .06), (.53, .055), (.525, -.05), (.435, -.045)], "ClothAsh", 0.35))))         # wider sleeves go through his back as soon as he holds the spear
    town.closed_sides(a, "ClothBlack")
    wear.belt(a, d.cloth, 0.955, "HempWhite", 0.034, turns=2, bow=False, tone=0.35, bulk=0.010, squats=True)
    wear.stole(a, d.tree(), [(0.095, 0.050, 1.390), (0.100, -0.020, 1.402), (0.095, -0.085, 1.360), (0.050, -0.130, 1.240), (-0.010, -0.140, 1.120), (-0.075, -0.125, 1.000), (-0.145, -0.070, 0.920), (-0.170, 0.010, 0.920), (-0.130, 0.085, 1.000), (-0.040, 0.110, 1.120),
                             (0.030, 0.105, 1.240), (0.075, 0.090, 1.340), (0.095, 0.050, 1.390)], 0.105, "ClothUmber")
    wear.hood(a, d.surface, d.J, "HempWhite", 1.315, hem="HempWhite", chin=(0.22, 0.50))
    wound(a, [d.tree(), d.surface.tree], (0.0, 0.004, 1.398), 0.020, 0.056, "HempWhite", "neck", turns=2, span=0.35)       # its ends go round the neck
    earlier.beads(a, d.J)


def drummer(d):
    """He drummed at festivals. Now it is the beat of a roll call, and he has not chosen it. No armour: the drum hangs where it would be.
    Nothing on him is white: white is the sign of those who have come over to the player."""
    a = d.outfit
    d.trousers(mat="ClothSoot", loose=0.026, low=0.44, tone=0.45)
    wear.shin_wraps(a, d.surface, d.J, "HempDyed", 26, 17)
    wear.sandals(a, d.surface, d.V, d.J)
    d.kosode(Cut(step=0.0138, half=0.300, length=0.655, cuff=0.335, sleeve=0.240, wrist=0.200, neck=0.090, v_depth=0.30, belt=0.950, mat="ClothRust", band="ClothBlack", shirt="", fine=False, worn=1.5, fray=130, gather=0.06,
                 patches=(([(-.19, -.12), (-.08, -.125), (-.085, -.24), (-.185, -.235)], "ClothFadedRed", 0.5),)))
    wear.belt(a, d.cloth, 0.955, "LinenIndigo", 0.080, turns=2, bow=False, tone=0.45, bulk=0.004, squats=True, snug=True)
    town.knot(a, town.on_back(d.tree(), -0.055, 0.965), "LinenIndigo", 0.95, tone=0.5)
    with d.gear.rigid(head=1.0):
        twisted_cloth(d.gear, d.head, "ClothFadedRed")


def twisted_cloth(a, face, mat):
    """A towel wrung into a rope and tied round the head, as at a festival; the knot sits over the left temple and its ends stand up."""
    c = wear.SKULL + [0, 0.0, 0.0]
    t = np.linspace(0, 2 * math.pi, a.pick(61, 41, 21))
    D = unit(np.stack([np.cos(t), np.sin(t), 0.30 - 0.12 * np.sin(t)], -1))
    P = face.cast(c, D) + D * (0.0130 + 0.0060 * smoothstep(-0.4, 0.5, D[:, 1]))[:, None]
    P[-1] = P[0]
    for k in range(3):                              # three strands that run round each other
        w = 9 * t + 2 * math.pi * k / 3
        up = unit(np.array([0, 0, 1.0]) - D * D[:, 2:3])
        tube(a, P + D * (0.0056 * np.cos(w))[:, None] + up * (0.0062 * np.sin(w))[:, None], 0.0088, mat, ("wrung", k), a.pick(9, 7, 5), 0.0010, caps=(False, False), tone=0.42 + 0.06 * k, dirt=0.32)
    at = face.cast(c, unit(np.array([[0.80, -0.60, 0.36]])))[0]
    out = unit(at - c)
    e1 = unit(np.cross(out, [0, 0, 1.0]))
    up = np.cross(e1, out)
    at = at + out * 0.020
    for s in (-1, 1):
        q = np.linspace(0, 1, 11)[:, None]
        tube(a, at + e1 * s * (-0.024 + 0.048 * q) + out * (0.004 + s * 0.006 * np.cos(math.pi * q) + 0.008 * np.sin(math.pi * q)) + up * s * 0.010 * np.cos(math.pi * q), 0.0100, mat, ("tie", s), a.pick(9, 7, 5), squash=0.8, tone=0.5 + 0.08 * s, dirt=0.3)
        e = np.linspace(0, 1, 8)[:, None]           # the ends: broad, creased, one up and one to the side
        w = np.linspace(-0.5, 0.5, 5)[None] * (0.016 + 0.012 * e)
        way = unit(up * (0.95 if s > 0 else 0.30) + e1 * s * 0.55 + out * 0.25)
        side = unit(np.cross(way, out))
        T = at + (0.066 + 0.010 * s) * e[..., None] * way + w[..., None] * side + ((0.006 + 0.0045 * np.sin(w * 300 + 3 * e)) * smoothstep(0, 0.3, e) + 0.022 * e ** 2)[..., None] * out - (0.026 * e ** 3)[..., None] * up
        plate(a, T, 0.0026, np.stack(np.broadcast_arrays(w, 0.07 * e), -1) / TILES[layout(mat)], mat, np.broadcast_to(out, T.shape), tone=0.5, dirt=0.3)


def higaki(d):
    """Commander of the red banners. What he has goes to his men, so the armour is ten years old and the lacquer has gone; only the lacing is
    new, he does it himself in the evening, with the thread of the names. His surcoat lies on a dead horse, and he has come without a helmet."""
    a, plain = d.outfit, "IronBare"
    d.firm = True
    d.trousers(mat="ClothUmber", loose=0.030, low=0.42, voxel=0.0195, tone=0.35)
    under_shin_guards(d, "HempBlack", 12, 13, lining=True)
    first = len(a.V)
    wear.shin_guards(a, d.surface, d.J, plain, "Leather", chipped=1.2)                    # they end below the knee: a plate over it stands off as soon as he bends
    wear.sandals(a, d.surface, d.V, d.J)
    shell = wear.Shell(1.085, 1.09, 0.09)
    robe = len(a.V)
    d.kosode(Cut(step=0.0150, length=0.70, cuff=0.530, sleeve=0.25, wrist=0.17, mat="ClothSoot", band="ClothUmber", shirt="", fine=False, worn=1.3, fray=120), shell, guards=dict(l=-0.03, r=-0.03), bound=True)
    wear.under_belt(a, robe, shell)
    wear.cuirass(a, shell, plain, rows=6, cols=48, straps="LeatherWork", trim=True, bulge=0.0010, rivets=16, bare=True)
    tied = d.tree()
    wear.skirt_plates(a, shell, plain, "LaceMadder", panels=7, rows=5, length=0.290, flare=0.095, dense=False, edge=0.34, follow=0.90)
    wear.thigh_guards(a, d.J, plain, "LaceMadder", rows=5, dense=False, over=tied, edge=0.34)
    wear.shoulder_plates(a, d.J, plain, "LaceMadder", width=0.265, height=0.275, rows=7, curve=0.95, dense=True, out=0.014, tied=tied, splay=0.022, swing=0.50, trunk=0.40, edge=0.34, cord=0.0025)
    wear.arm_guards(a, d.surface, d.J, "HempBlack", plain, splints=5, upper=0.07, chipped=1.2, blunt=True)
    bleached(a, first, plain, ("LacquerHat", "LacquerRedPale"), "higaki", share=0.30, spread=0.10)
    wear.belt(a, d.cloth, 0.985, "ClothUmber", 0.056, turns=2, bulk=0.040, tone=0.4, kept=True)
    r = rng("names of the dead")
    with a.rigid(spine_02=0.75, spine_03=0.25):
        thread_knots(a, d.tree(), [(x + r.uniform(-.006, .006), 1.335 - 0.030 * k + r.uniform(-.004, .004)) for k in range(5) for x in np.arange(0.020, 0.122, 0.022)], "breast")
    with a.rigid(pelvis=1.0):                       # the hank he sews with, on the belt at the left hip
        hank(a, town.on_back(d.tree(), -0.055, 0.965, way=(1.0, 0, 0)) + [0.012, 0, 0])


def hank(a, at, mat="ThreadRed"):
    """Red thread, wound and hung on the belt."""
    for k in range(6):
        x = 0.0048 * (k - 2.5)
        q = np.linspace(0, 2 * math.pi, 14)
        tube(a, np.stack([0.010 * np.sin(q) * 0.55 + 0.003 * math.cos(k), x + 0.015 * np.sin(q), -0.052 + 0.052 * np.cos(q)], -1) + at, 0.0036, mat, ("hank", k), 4, 0.0006, caps=(False, False), tone=0.35 + 0.05 * k, dirt=0.1)
    tube(a, [at + [0, -0.018, -0.042], at + [0.012, 0, -0.044], at + [0, 0.018, -0.042]], 0.0040, mat, "wound", 6, tone=0.3)


def red_wall(d):
    """Higaki's spearman: the red has gone out of every plate at its own pace."""
    a = d.outfit
    d.firm = True
    d.trousers(mat="ClothUmber", loose=0.014, low=0.40, tone=0.45)
    wear.sandals(a, d.surface, d.V, d.J)
    under_shin_guards(d, "HempBlack", 14, 13)
    first = len(a.V)
    wear.shin_guards(a, d.surface, d.J, "LacquerRedOld", "ClothUmber", chipped=1.3)
    shell = wear.Shell(1.035, 1.03)
    robe = len(a.V)
    d.kosode(Cut(step=0.0145, length=0.70, cuff=0.525, sleeve=0.24, wrist=0.15, mat="ClothAsh", band="ClothUmber", shirt="", fine=False, worn=1.4, fray=110), shell, guards=dict(l=-0.02, r=-0.02), bound=True)
    wear.under_belt(a, robe, shell)
    wear.cuirass(a, shell, "LacquerRedOld", rows=6, cols=48, chipped=1.25, trim=True, bulge=0.0010, rivets=18)
    wear.skirt_plates(a, shell, "LacquerRedOld", "ClothUmber", panels=7, rows=5, length=0.33, flare=0.085, dense=False, chipped=1.3, follow=0.90)
    wear.shoulder_plates(a, d.J, "LacquerRedOld", "ClothUmber", width=0.25, height=0.25, rows=6, curve=0.75, chipped=1.3, tied=d.tree(), splay=0.018, swing=0.50, trunk=0.40, cord=0.0025)
    wear.arm_guards(a, d.surface, d.J, "HempBlack", "LacquerRedOld", hand=False, splints=3, upper=0.06, chipped=1.3)
    bleached(a, first, "LacquerRedOld", ("LacquerRedPale", "LacquerRedPale", "LacquerRed"), "wall", share=0.46)
    wear.belt(a, d.cloth, 0.985, "ClothUmber", 0.045, turns=0, bulk=0.026, kept=True)


def red_swarmer(d, ladle=False):
    """Higaki's foot soldier: a breast plate, a short skirt, and a coat that was somebody else's."""
    a = d.outfit
    d.firm = True
    d.trousers(mat="HempDyed", loose=0.012, low=0.41, tone=0.42)            # undyed grey is the colour of bare legs by a fire
    wear.shin_wraps(a, d.surface, d.J, "ClothUmber", 28, 17)
    wear.sandals(a, d.surface, d.V, d.J)
    shell = wear.Shell(0.995, 0.98)
    robe = len(a.V)
    d.kosode(Cut(step=0.0145, length=0.74, cuff=0.545, mat="ClothUmber" if ladle else "ClothSlate", band="HempBlack", shirt="", fine=False, worn=1.5, fray=110,
                 patches=(([(.42, .06), (.49, .055), (.485, -.03), (.425, -.025)], "ClothBrown", 0.5),)), shell, bound=True)
    wear.under_belt(a, robe, shell)
    first = len(a.V)
    wear.cuirass(a, shell, "LacquerRedOld", rows=5, cols=48, chipped=1.35, trim=True, bulge=0.0010, rivets=16)
    wear.skirt_plates(a, shell, "LacquerRedOld", "ClothUmber", panels=6, rows=3, length=0.185, flare=0.050, chipped=1.35, follow=0.90)
    bleached(a, first, "LacquerRedOld", ("LacquerRedPale", "LacquerRedPale", "LacquerRed"), "ladle" if ladle else "swarmer", share=0.50)
    wear.belt(a, d.cloth, 0.985, "HempBlack", 0.040, turns=1, bulk=0.022, kept=True)
    if ladle:
        long_ladle(a, d.tree())
    else:                                           # he and the spearman have about the same head, so one hat and one cord fit both
        d.loose[HAT], d.loose[CORD] = Asset(HAT, 0), Asset(CORD, 0)
        red_hat(d.loose[HAT], d.head)
        white_cord(d.loose[CORD], d.head)


def long_ladle(a, tree):
    """Mohachi cooks for sixty: a wooden ladle as long as an arm, aslant through the belt at his back. The bowl stands out beyond his left
    side, so that one sees it from in front too, and when he lies on it."""
    way = unit(np.array([0.74, 0.08, 0.67]))              # behind the elbow, wherever the arm goes
    at = town.on_back(tree, 0.040, 0.985) + [0, 0.024, 0]
    low, high = at - way * 0.300, at + way * 0.250
    side = unit(np.cross(way, [0, 1.0, 0]))
    out = np.cross(side, way)
    out = out if out[1] > 0 else -out
    with a.rigid(pelvis=0.80, spine_01=0.20):
        tube(a, catmull(np.array([low, low * 0.6 + high * 0.4 + out * 0.004, high]), 6), 0.0098, "WoodPale", "ladle", a.pick(9, 7, 5), 0.0005, squash=0.86, tone=0.42, dirt=0.35)
        # The bowl is cut out of one piece with the handle and turned away from his back.
        n, m = a.pick(25, 17, 9), a.pick(8, 6, 4)
        t, f = np.linspace(0, 2 * math.pi, n)[:, None], np.linspace(0.0, 1.0, m)[None]
        mid = high + way * 0.048
        r = 0.058 * np.sin(f * math.pi / 2) ** 0.8 + 0.0005
        G = mid + (r * np.cos(t))[..., None] * side + (r * np.sin(t) * 1.08)[..., None] * way + (-0.036 * np.cos(f * math.pi / 2) + 0.012 + 0 * t)[..., None] * out
        G[-1] = G[0]
        plate(a, G[:, ::-1], 0.0050, np.stack(np.broadcast_arrays(strip_centre("WoodPale", 1) + 0.012 * np.cos(t), 0.4 + 0.06 * f[:, ::-1] * np.sin(t)), -1), "WoodPale", np.broadcast_to(-out, G.shape), tone=0.38 + 0 * G[..., 0], dirt=0.45 + 0 * G[..., 0])
        for s in (-1, 1):                           # the cord that keeps it in the belt
            tube(a, [at + [-0.026 + s * 0.012, -0.030, 0.0], at + [-0.006 + s * 0.010, 0.020, 0.006], at + [0.020 + s * 0.006, -0.036, 0.0]], 0.0034, "Rope", ("ladle cord", s), 5, tone=0.4)


# Those who stay behind ---------------------------------------------------------------------------------------------------------------------------
def ally_toothless(d):
    """The man who walks at Sakichi's side, in everything he always wears, and with somebody's short sword through the belt."""
    before.toothless(d)
    wear.short_sword(d.gear, tails=False)


def ally_yahei(d):
    """Yahei blames his sandals each time he falls. This evening he has tied them: twice round the ankle and a knot in front."""
    a = d.outfit
    before.lean_soldier(d)
    tree = d.tree()
    for s in (-1, 1):
        J = d.J["r-ankle" if s < 0 else "l-ankle"]
        for k, (z, lean) in enumerate(((0.106, 0.012), (0.122, -0.010))):
            t = np.linspace(0, 2 * math.pi, a.pick(25, 15, 8))
            P = []
            for w in t:
                way = Vector((math.cos(w), math.sin(w), 0.0))
                at = Vector((J[0], J[1], z + lean * math.sin(w)))
                hit = tree.ray_cast(at + way * 0.12, -way, 0.12)[0] or d.surface.tree.ray_cast(at + way * 0.12, -way, 0.12)[0] or at + way * 0.036
                P.append(np.array(hit) + np.array(way) * 0.0030)
            P = np.array(P)
            P[-1] = P[0]
            tube(a, P, 0.0036, "Rope", ("tied", s, k), 6, caps=(False, False), tone=0.55, dirt=0.35)
        front = P[int(len(P) * 0.75)]
        for w in (-1, 1):
            tube(a, catmull(front + np.array([(0, 0, 0), (w * 0.014, -0.010, 0.007), (w * 0.026, -0.004, -0.004), (w * 0.012, -0.006, -0.006), (0, -0.002, 0)]), a.pick(4, 2, 1)), 0.0028, "Rope", ("bow", s, w), 5, tone=0.6, dirt=0.3)


def rolled_mat(a, tree, key="mat"):
    """The straw mat he sleeps on, rolled and slung over one shoulder; it is the first thing one sees of Saburota from behind."""
    long, turns = 0.66, 2.6
    t = np.linspace(0, 2 * math.pi * turns, a.pick(58, 32, 15))
    r = 0.026 + 0.0060 * t / (2 * math.pi) * 2.4
    x = np.linspace(-long / 2, long / 2, a.pick(15, 7, 3))
    centre = town.on_back(tree, 0.0, 1.160) + [0.0, r.max() + 0.004, 0.0]
    lean = math.radians(24)
    along, up = np.array([math.cos(lean), 0.0, math.sin(lean)]), np.array([-math.sin(lean), 0.0, math.cos(lean)])
    back = np.array([0, 1.0, 0])
    ragged = 0.010 * noise(np.stack([np.cos(t) * 2, np.sin(t) * 2, t * 0.4], -1), 1.0, 12)
    X = x[None] + ragged[:, None] * np.sign(x)[None] * (np.abs(x)[None] > long * 0.45)
    squeeze = 1 - 0.09 * (np.exp(-((np.abs(x) - 0.17) / 0.022) ** 2))[None]                  # where the ropes are tied
    way = np.cos(t)[:, None] * back + np.sin(t)[:, None] * up
    G = centre + X[..., None] * along + (r[:, None] * squeeze)[..., None] * way[:, None]
    uv = np.stack(np.broadcast_arrays(X, (r * t)[:, None]), -1) / TILES[layout("Sedge")]
    weave = 0.45 + 0.20 * np.cos(X * 2 * math.pi / 0.055)
    with a.rigid(spine_02=0.8, spine_01=0.2):
        plate(a, G, 0.0045, uv, "Sedge", way[:, None] + 0 * G, tone=weave, dirt=np.clip(0.30 + 0.4 * fbm(G, 6.0, 3, 5), 0, 0.8))
        for s in (-1, 1):
            q = np.linspace(0, 2 * math.pi, a.pick(19, 11, 6))
            for k in (0, 1):
                tube(a, centre + along * (s * 0.17 + 0.008 * k) + (r.max() * 0.93 + 0.0035) * (np.cos(q)[:, None] * back + np.sin(q)[:, None] * up), 0.0038, "Rope", (key, s, k), 6, caps=(False, False), tone=0.5, dirt=0.3)
    return centre, along


def saburota(d, mat=True):
    """He sleeps standing up. Everything on him has been slept in: one sleeve pushed up, the collar askew, straw on it."""
    a = d.outfit
    d.trousers(mat="LinenIndigo", loose=0.018, low=0.43, tone=0.50)
    wear.shin_wraps(a, d.surface, d.J, "HempDyed", 24, 15)
    wear.sandals(a, d.surface, d.V, d.J)
    d.kosode(Cut(step=0.0142, half=0.332, length=0.76, cuff=0.555, sleeve=0.31, wrist=0.23, neck=0.090, v_depth=0.285, mat="ClothMoss" if mat else "ClothSlate", band="HempDyed", shirt="Hemp", fine=False, worn=1.5, fray=110,
                 patches=(([(-.21, .30), (-.10, .295), (-.105, .41), (-.205, .415)], "HempDyed", 0.5), ([(.09, .18), (.19, .175), (.185, .28), (.095, .285)], "ClothBrown", 0.5))))
    wear.belt(a, d.cloth, 0.950, "Hemp" if mat else "ClothSoot", 0.048, turns=2, squats=True, snug=True)
    if mat:
        tree = d.tree()
        rolled_mat(a, tree)
        wear.band(a, tree, [(-0.150, 0.110, 1.085), (-0.060, 0.120, 1.240), (0.050, 0.090, 1.360), (0.105, 0.010, 1.405), (0.095, -0.080, 1.345), (0.035, -0.140, 1.230), (-0.060, -0.150, 1.110), (-0.140, -0.100, 1.030), (-0.185, -0.010, 1.020), (-0.170, 0.070, 1.055), (-0.150, 0.110, 1.085)],
                  0.016, "Rope", 0.006, 0.006, 3, 6, key="mat sling", tone=0.45, smooth=4, ripple=0.0)
    else:
        wear.towel(a, d.tree(), "ClothOchre")


# The tent of the names -------------------------------------------------------------------------------------------------------------------------
# Those who sew kneel, from the first moment to the last. So they are dressed for that: a robe that closes over the knees, nothing below it that
# could come through, and an apron that lies on the lap.
def skeins(a, tree, strands, key):
    """Red thread for one letter, hung round the neck so that both hands stay free. It lies on the shoulders outside the collar."""
    count = a.pick(strands, max(3, strands // 2), 2)
    for k in range(count):
        w = k / max(1, count - 1)
        half, low, out = 0.050 + 0.020 * w, 1.150 + 0.022 * math.sin(k * 1.7) - 0.014 * w, 0.010 * w
        path = [(0.0, 0.100, 1.395 - out), (0.066, 0.070, 1.398 - out), (0.104 + out, -0.010, 1.385), (0.094 + out, -0.085, 1.330), (half + 0.012, -0.140, 1.250), (0.016 + 0.4 * out, -0.170, low + 0.012), (0.0, -0.172, low)]
        path += [(-x, y, z) for x, y, z in path[-2::-1]]
        Q, N = gear.lying(tree, path, a.pick(7, 5, 2), 3)
        rope(a, Q + N * (0.0062 + 0.0022 * (k % 3)), 0.0026 * a.pick(1, 1.4, 2.0), (key, k), "ThreadRed", smooth=False, tone=0.45, dirt=0.15)


def bound_hair(d, mat, front=30.0, back=-16.0, fit=0.78):
    """A towel round the hair as women at work tie it: over the crown, once round the brow and knotted at the nape."""
    with d.gear.rigid(head=1.0):
        first = d.gear.count
        wear.head_cloth(d.gear, d.head, mat, front=front, back=back, tied=True, fit=fit)
        crown = BVHTree.FromPolygons(np.concatenate(d.gear.V).tolist(), [tuple(f) for f in d.gear.faces if min(f) >= first])
        wound(d.gear, [d.head.tree, crown], np.array([0.0, -0.016, 1.580]), -0.024, 0.034, mat, "bound hair", turns=2, lift=0.001, span=0.2, tone=0.55)


def embroiderer(d):
    """Forty, broad hands. She sews for the red banner because her village lies behind it."""
    a = d.outfit
    d.bare_legs()
    wear.sandals(a, d.surface, d.V, d.J)
    d.kosode(Cut(step=0.0145, half=0.322, length=1.20, cuff=0.500, sleeve=0.30, wrist=0.23, v_depth=0.215, mat="ClothOchre", band="ClothUmber", shirt="Hemp", fine=False, worn=1.2, fray=60,
                 patches=(([(-.22, .38), (-.11, .375), (-.115, .49), (-.215, .485)], "ClothBrown", 0.5),)))
    town.closed_sides(a, "ClothOchre")
    wear.belt(a, d.cloth, 0.965, "ClothUmber", 0.070, turns=0, tone=0.4, bulk=0.002, squats=True, snug=True)
    wear.apron(a, d.tree(), 0.950, 0.52, 0.142, "LinenIndigo", key="embroiderer", close=0.45, even=14, lies=True)
    tree = d.tree()
    town.tasuki(a, "ClothRust", 0.022, low=1.085)
    skeins(a, tree, 6, "skein")


def embroiderer_b(d):
    """Twenty-two; the cloth over her hair is there against the smoke of the lamp."""
    a = d.outfit
    d.bare_legs()
    wear.sandals(a, d.surface, d.V, d.J)
    d.kosode(Cut(step=0.0145, half=0.318, length=1.22, cuff=0.510, sleeve=0.30, wrist=0.23, v_depth=0.200, mat="ClothPlum", band="ClothSlate", shirt="Hemp", fine=False, worn=0.9, fray=50,
                 patches=(([(.08, -.12), (.18, -.12), (.175, -.22), (.085, -.22)], "ClothSlate", 0.5),)))
    town.closed_sides(a, "ClothPlum")
    wear.belt(a, d.cloth, 0.970, "ClothMustard", 0.075, turns=0, tone=0.4, bulk=0.002, squats=True, snug=True)
    town.tasuki(a, "HempDyed", 0.022, low=1.085)
    tree = d.tree()
    hank(a, town.on_back(tree, -0.045, 0.985, (0.92, -0.39, 0)))
    bound_hair(d, "ClothOchre")


def embroiderer_old(d):
    """Mohachi's mother: dressed for cold ground, a padded vest over two robes, and the thread always about her neck. She does not look up."""
    a = d.outfit
    d.bare_legs()
    wear.sandals(a, d.surface, d.V, d.J)
    d.kosode(Cut(step=0.0145, half=0.330, length=1.22, cuff=0.535, sleeve=0.31, wrist=0.23, v_depth=0.200, mat="ClothAsh", band="ClothSoot", shirt="Hemp", fine=False, worn=1.5, fray=90,
                 patches=(([(-.21, -.12), (-.10, -.12), (-.105, -.24), (-.205, -.24)], "ClothUmber", 0.5), ([(.40, .06), (.48, .055), (.475, -.04), (.405, -.035)], "ClothSlate", 0.5))))
    town.closed_sides(a, "ClothAsh")
    wear.belt(a, d.cloth, 0.960, "ClothSoot", 0.060, turns=0, tone=0.4, bulk=0.002, squats=True, snug=True)
    wear.apron(a, d.tree(), 0.945, 0.52, 0.142, "ClothBrown", key="embroiderer old", close=0.45, even=14, lies=True)
    tree = d.tree()
    skeins(a, tree, 9, "skein")
    hand, elbow = np.array(d.J["l-hand"]), np.array(d.J["l-elbow"])
    way = unit(elbow - hand)
    e1 = unit(np.cross(way, [0, 1.0, 0.2]))
    e2 = np.cross(way, e1)
    for k in range(a.pick(9, 5, 2)):                    # and round her wrist what is left of the last one
        q = np.linspace(0, 2 * math.pi, a.pick(17, 11, 7))
        c = hand + way * (0.030 + 0.0032 * k)
        P = []
        for w in q:
            out = Vector(e1 * math.cos(w) + e2 * math.sin(w))
            hit = d.surface.tree.ray_cast(Vector(c) + out * 0.07, -out, 0.07)[0]
            P.append((np.array(hit) if hit else c + np.array(out) * 0.024) + np.array(out) * 0.0020)
        P[-1] = P[0]
        tube(a, np.array(P), 0.0020 * a.pick(1, 1.5, 2.6), "ThreadRed", ("wrist", k), 5, caps=(False, False), tone=0.35 + 0.03 * k)
    bound_hair(d, "ClothGrey")


def embroiderer_c(d):
    """An old man among them who used to sew sails and cuts the cloth now."""
    a = d.outfit
    d.bare_legs()
    wear.shin_wraps(a, d.surface, d.J, "HempDyed", 22, 17)
    wear.sandals(a, d.surface, d.V, d.J)
    d.kosode(Cut(step=0.0145, half=0.330, length=1.18, cuff=0.560, sleeve=0.32, wrist=0.25, v_depth=0.230, mat="ClothRust", band="ClothSoot", shirt="Hemp", fine=False, worn=1.4, fray=90,
                 patches=(([(.09, .36), (.20, .355), (.195, .47), (.095, .465)], "ClothBrown", 0.4),)))
    town.closed_sides(a, "ClothRust")
    wear.belt(a, d.cloth, 0.945, "ClothSoot", 0.050, turns=1, bulk=0.002, squats=True, snug=True)
    hank(a, town.on_back(d.tree(), -0.040, 0.965, (0.92, -0.39, 0)))


# Red soldiers who sit down for a while ----------------------------------------------------------------------------------------------------------------
def red_sitter(d):
    """He has taken off shoulders and sleeves and pushed the hat back; it hangs on its cord."""
    a = d.outfit
    d.firm = True
    d.trousers(mat="ClothUmber", loose=0.014, low=0.40, tone=0.45)
    wear.shin_wraps(a, d.surface, d.J, "HempBlack", 24, 15)
    wear.sandals(a, d.surface, d.V, d.J)
    shell = wear.Shell(1.0, 0.985)
    robe = len(a.V)
    d.kosode(Cut(step=0.0145, length=0.72, cuff=0.500, sleeve=0.27, wrist=0.20, mat="ClothSlate", band="ClothUmber", shirt="", fine=False, worn=1.4, fray=110), shell, bound=True)
    wear.under_belt(a, robe, shell)
    first = len(a.V)
    wear.cuirass(a, shell, "LacquerRedOld", rows=5, cols=48, chipped=1.35, trim=True, bulge=0.0010, rivets=16)
    wear.skirt_plates(a, shell, "LacquerRedOld", "ClothUmber", panels=6, rows=3, length=0.185, flare=0.050, chipped=1.35, follow=0.90)
    bleached(a, first, "LacquerRedOld", ("LacquerRedPale", "LacquerRedPale", "LacquerRed"), "sitter", share=0.55)
    wear.belt(a, d.cloth, 0.985, "ClothUmber", 0.040, turns=1, bulk=0.022, kept=True)
    tree = d.tree()
    at = town.on_back(tree, 0.0, 1.235)
    lean = math.radians(78)                             # its crown looks backwards and a little up
    turn = np.array([[1, 0, 0], [0, math.cos(lean), math.sin(lean)], [0, -math.sin(lean), math.cos(lean)]])
    with d.gear.rigid(spine_03=1.0):
        wear.borrow(d.gear, lambda part: hat_only(part), at + [0.012, 0.020, -0.010], turn, detail=0)
    gear.neck_loop(a, tree, (0.010, -0.165, 1.270), 0.050, 0.0030, "ClothUmber", "hat cord", 0.004)


def hat_only(a):
    """The cone of the red hat about its own middle, crown upwards."""
    n, m = a.pick((73, 13), (27, 6), (13, 4))
    t, f = np.linspace(0, 2 * math.pi, n), np.linspace(0.02, 1, m)
    R = 0.215 * f
    Z = 0.115 * (1 - f) ** 0.85
    G = np.stack(np.broadcast_arrays(R[:, None] * np.cos(t), R[:, None] * np.sin(t) * 0.98, Z[:, None] + 0.003 * np.cos(3 * t + 1) * f[:, None]), -1)
    uv = np.stack([np.broadcast_to(t[None] * 0.12, G.shape[:2]), np.broadcast_to(R[:, None], G.shape[:2])], -1) / TILES[layout("LacquerRedOld")]
    plate(a, G, 0.0050, uv, "LacquerRedOld", np.stack(np.broadcast_arrays(np.cos(t)[None] * 0.5, np.sin(t)[None] * 0.5, 0 * f[:, None] + 1.0), -1), tone=np.clip(0.42 + 0.30 * fbm(G, 9.0, 3, 41) + 0.20 * (1 - f)[:, None] - 0.10, 0, 1), dirt=wear.chips(G, 6, 1.0 * (f > 0.93)[:, None] + 0.6 * (f < 0.15)[:, None], 1.25))


def red_sitter_b(d):
    """His head has been bound in a hurry. The breast plate is open at one side, and he keeps an arm over it."""
    a = d.outfit
    d.firm = True
    d.trousers(mat="HempDyed", loose=0.012, low=0.41, tone=0.30)
    wear.shin_wraps(a, d.surface, d.J, "ClothUmber", 26, 15, sides="l")
    wear.sandals(a, d.surface, d.V, d.J)
    shell = wear.Shell(0.995, 0.98)
    robe = len(a.V)
    d.kosode(Cut(step=0.0145, length=0.74, cuff=0.545, mat="ClothAsh", band="HempBlack", shirt="", fine=False, worn=1.6, fray=130,
                 patches=(([(-.49, .06), (-.42, .055), (-.425, -.03), (-.485, -.025)], "ClothBrown", 0.5),)), shell, bound=True)
    wear.under_belt(a, robe, shell)
    first = len(a.V)
    wear.cuirass(a, shell, "LacquerRedOld", rows=5, cols=48, chipped=1.4, trim=True, bulge=0.0010, rivets=16)
    wear.skirt_plates(a, shell, "LacquerRedOld", "ClothUmber", panels=6, rows=3, length=0.185, flare=0.050, chipped=1.4, follow=0.90)
    bleached(a, first, "LacquerRedOld", ("LacquerRedPale", "LacquerRedPale", "LacquerRed"), "sitter b", share=0.55)
    wear.belt(a, d.cloth, 0.985, "HempBlack", 0.040, turns=1, bulk=0.022, kept=True)
    with d.gear.rigid(head=1.0):
        wound(d.gear, [d.head.tree], np.array([0.0, -0.020, 1.585]), -0.020, 0.040, "ClothAsh", "head", turns=2, lift=0.004, span=0.4)


# Those who go first ----------------------------------------------------------------------------------------------------------------------------
def ferry_boy(d):
    """Fourteen. The jacket was cut for a man; he has rolled the sleeves and bound it twice round with a rope."""
    a = d.outfit
    d.trousers(mat="HempDyed", loose=0.020, low=0.45, tone=0.45)
    wear.sandals(a, d.surface, d.V, d.J)
    d.kosode(Cut(step=0.0142, half=0.338, length=0.86, cuff=0.500, sleeve=0.32, wrist=0.26, neck=0.092, v_depth=0.265, mat="LinenIndigo", band="HempBlack", shirt="Hemp", fine=False, worn=1.4, fray=110,
                 patches=(([(.10, .30), (.21, .295), (.205, .41), (.105, .405)], "ClothOchre", 0.5), ([(-.22, -.10), (-.11, -.10), (-.115, -.22), (-.215, -.22)], "HempDyed", 0.5))))
    wear.belt(a, d.cloth, 0.950, "Rope", 0.030, turns=2, squats=True, snug=True)


def ferry_old(d):
    """The oldest of them, once a farmer: earth on his knees, and a little bag of it at his belt."""
    a = d.outfit
    d.trousers(mat="ClothGrey", loose=0.020, low=0.42, tone=0.4)
    wear.shin_wraps(a, d.surface, d.J, "Hemp", 28, 17)
    wear.sandals(a, d.surface, d.V, d.J)
    d.kosode(Cut(step=0.0142, half=0.330, length=0.80, cuff=0.555, sleeve=0.31, wrist=0.23, v_depth=0.245, mat="ClothUmber", band="ClothSoot", shirt="Hemp", fine=False, worn=1.6, fray=130,
                 patches=(([(-.22, -.10), (-.12, -.10), (-.125, -.21), (-.215, -.21)], "ClothOchre", 0.5), ([(.08, .30), (.19, .295), (.185, .41), (.085, .405)], "HempDyed", 0.5))))
    wear.belt(a, d.cloth, 0.945, "HempDyed", 0.050, turns=1, bulk=0.002, squats=True, snug=True)
    tree = d.tree()
    at = town.on_back(tree, -0.085, 0.940, (0.80, -0.60, 0)) + [0.012, -0.010, -0.050]
    with a.rigid(pelvis=0.8, thigh_l=0.2):              # a bag of soil from home
        gear.ball(a, at, 0.030, "ClothOchre", 3, dirt=0.6)
        tube(a, [at + [0, 0, 0.026], at + [-0.004, 0.004, 0.040], at + [-0.010, 0.010, 0.058]], [0.012, 0.007, 0.010], "ClothOchre", "neck of the bag", 9, tone=0.5, dirt=0.4)
        q = np.linspace(0, 2 * math.pi, 13)
        tube(a, np.stack([0.0095 * np.cos(q) - 0.004, 0.0095 * np.sin(q) + 0.004, 0 * q + 0.040], -1) + at, 0.0024, "Rope", "bag string", 5, caps=(False, False))
    with d.gear.rigid(head=1.0):
        town.cheek_cloth(d.gear, d.head, "HempDyed")


# The player ------------------------------------------------------------------------------------------------------------------------------------
def hatamoto(d):
    """Sakichi, direct retainer. The rank gives him armour, new, black, laced in white like the flag. It ends where the plates end: the jacket under it is
    the one from the village with every patch that Alin has sewn on, so are the trousers, the leg wraps and the straw sandals, and the
    sickle is in the belt at his back. He has left the armoured sleeves in the box; one cannot swing a sickle in them.
    The sheath of the long sword is not part of him: he wears SM_KatanaSaya_A (player.json) as in chapter 3, for the clips of the talks take it off him."""
    a = d.outfit
    d.trousers(mat="ClothGrey", loose=0.014, low=0.41, tone=0.35)            # of the colour of his skin, they would be no trousers at all
    wear.shin_wraps(a, d.surface, d.J)
    wear.sandals(a, d.surface, d.V, d.J)
    tree = d.tree()
    town.patched(a, tree, [(-0.150, 0.622), (-0.072, 0.615), (-0.078, 0.530), (-0.144, 0.536)], "LinenIndigo", "knee", bones=dict(thigh_r=1.0), tone=0.55)
    town.mended(a, tree, [(0.080, 0.632), (0.104, 0.594), (0.098, 0.548), (0.120, 0.516)], "leg", "ClothGrey", bones=dict(thigh_l=1.0))
    shell = wear.Shell(1.0, 0.985)
    robe = len(a.V)
    d.kosode(Cut(fray=420, length=0.62, patches=(
        ([(.440, .078), (.538, .070), (.532, -.018), (.446, -.012)], "HempDyed", 0.60),
        ([(-.178, .072), (-.092, .058), (-.086, .152), (-.170, .160)], "HempDyed", 0.72),
        ([(.095, -.17), (.185, -.165), (.18, -.255), (.10, -.25)], "HempDyed", 0.40),
        ([(-.545, .060), (-.470, .066), (-.474, -.022), (-.541, -.030)], "Hemp", 0.35))), shell, bound=True)
    wear.under_belt(a, robe, shell)
    wear.cuirass(a, shell, "LacquerBlack", rows=6, cols=48, chipped=0.30, lace="HempWhite", straps="LeatherWork", trim=True, bulge=0.0060, pairs=18)
    wear.skirt_plates(a, shell, "LacquerBlack", "HempWhite", panels=7, rows=4, length=0.235, flare=0.055, dense=False, chipped=0.30)
    wear.shoulder_plates(a, d.J, "LacquerBlack", "HempWhite", width=0.215, height=0.175, rows=4, curve=1.05, dense=False, out=-0.004, chipped=0.30, tied=d.tree(), splay=0.010, swing=0.45, trunk=0.45, cord=0.0023)
    wear.belt(a, d.cloth, 0.985, "HempWhite", 0.048, turns=1, bow=False, tone=0.45, bulk=0.024, folds=0.0018)
    town.sickle_behind(a, d.tree())


def known(name):
    """Somebody from the earlier chapters or from above, to dress anew."""
    return next(p for p in earlier.PEOPLE + before.PEOPLE + town_cast.PEOPLE + PEOPLE if p.name == name)


SABUROTA = dict(gender=1.0, age=0.600, muscle=0.66, weight=0.60, proportions=0.46, height=0.530)
SABUROTA_FACE = {
    **both(cheek__cheek_volume_incr=0.45, cheek__cheek_trans_down=0.60, cheek__cheek_bones_incr=0.15, eyes__eye_eyefold_down=1.0, eyes__eye_height2_decr=0.45, eyes__eye_bag_incr=0.85, eyes__eye_corner2_down=0.45, ears__ear_lobe_incr=0.5), **oddly("saburota", 0.55),
    "head/head-rectangular": 0.45, "head/head-round": 0.35, "head/head-fat-incr": 0.25, "chin/chin-width-incr": 0.30, "chin/chin-prominent-decr": 0.30, "chin/chin-jaw-drop-incr": 0.35, "nose/nose-scale-vert-incr": 0.25, "nose/nose-volume-incr": 0.35, "nose/nose-width3-incr": 0.45, "nose/nose-point-down": 0.25,
    "mouth/mouth-scale-horiz-incr": 0.15, "mouth/mouth-lowerlip-volume-incr": 0.55, "expression/units/asian/mouth-open": 0.05, "neck/neck-double-incr": 0.25, "neck/neck-scale-horiz-incr": 0.35}
SABUROTA_LOOKS = Looks("Saburota", back=(0.22, 0.86, 0.35), tail=(0.05, 0.11), droop=1.5, mess=2.6, count=0.62, brow=1.15, brow_form=(0.0026, 0.0010, 0.0010), beard=(0.8, 0.7, 0.6, 0.6), beard_length=1.2, band="", tan=(0.55, 0.47, 0.41), lines=0.85, folds=dict(brow=1.5, bags=1.6), shape=dict(jowls=0.7, bags=0.8, cheeks=0.2, crooked=0.5), sun=0.55, spots=0.3, pores=1.1, lids=0.30, dirt=1.4)


PEOPLE = []
PEOPLE += [
    # Fifty-five. He has slept badly for ten years; the face is broad and patient, and the eyes have stopped looking for anybody.
    Person("SK_monk", dict(gender=1.0, age=0.735, muscle=0.74, weight=0.50, proportions=0.46, height=0.580), {
        **both(cheek__cheek_bones_incr=0.55, cheek__cheek_volume_decr=0.25, cheek__cheek_trans_down=0.45, eyes__eye_bag_incr=1.0, eyes__eye_corner2_down=0.50, eyes__eye_eyefold_down=0.60, eyes__eye_height2_decr=0.30, hands__hand_scale_incr=0.40, hands__hand_fingers_diameter_incr=0.4), **oddly("monk", 0.45),
        "head/head-square": 0.55, "head/head-rectangular": 0.30, "head/head-scale-horiz-incr": 0.20, "chin/chin-width-incr": 0.50, "chin/chin-jaw-drop-incr": 0.25, "nose/nose-width2-incr": 0.50, "nose/nose-width3-incr": 0.55, "nose/nose-volume-incr": 0.40, "nose/nose-hump-incr": 0.35, "neck/neck-scale-horiz-incr": 0.5,
        "mouth/mouth-scale-horiz-incr": 0.20, "mouth/mouth-lowerlip-volume-incr": 0.15, "mouth/mouth-angles-down": 0.45, "mouth/mouth-laugh-lines-in": 0.65,
        "expression/units/asian/eyebrows-left-inner-up": 0.30, "expression/units/asian/eyebrows-right-inner-up": 0.15,
    }, MIDDLE_MAN, Looks("Monk", hair="none", brow=1.35, brow_mat="BrowGrey", brow_form=(-0.0006, 0.0012, -0.0012), beard=(0.85, 0.75, 0.80, 0.45), beard_length=1.0, band="", tan=(0.58, 0.51, 0.46), lines=1.35, folds=dict(bags=1.8, frown=0.7, nose=1.1, crow=0.8), shape=dict(bags=0.9, jowls=0.7, lines=0.8, temples=0.4), sun=0.55, spots=0.5, pores=1.2, lids=0.20, grey=0.65, burns=0.35, soot=0.35, dirt=0.8),
           monk, margin=7, note="warrior monk who buries Higaki's dead"),
    # Thirty-four, arms like a carter's, a wide mouth that used to shout the beat.
    Person("SK_drummer", dict(gender=1.0, age=0.545, muscle=0.95, weight=0.46, proportions=0.56, height=0.520), {
        **both(cheek__cheek_volume_incr=0.20, cheek__cheek_bones_incr=0.60, eyes__eye_scale_incr=0.15, eyes__eye_corner2_up=0.20, eyes__eye_trans_out=0.30, eyes__eye_bag_incr=0.35, ears__ear_scale_incr=0.35, hands__hand_scale_incr=0.35, hands__hand_fingers_diameter_incr=0.5), **oddly("drummer", 0.4),
        "head/head-round": 0.45, "head/head-square": 0.30, "chin/chin-width-incr": 0.35, "chin/chin-height-decr": 0.10, "nose/nose-width3-incr": 0.70, "nose/nose-width2-incr": 0.40, "nose/nose-scale-vert-decr": 0.30, "nose/nose-point-width-incr": 0.40, "neck/neck-scale-horiz-incr": 0.75,
        "mouth/mouth-scale-horiz-incr": 0.65, "mouth/mouth-lowerlip-volume-incr": 0.35, "mouth/mouth-upperlip-volume-incr": 0.15, "mouth/mouth-angles-down": 0.15,
    }, YOUNG_MAN, Looks("Drummer", back=(0.0, 0.44, 0.90), tail=(0.050, 0.085), droop=0.5, mess=1.5, count=0.64, brow=1.45, brow_form=(0.0004, 0.0004, 0.0002), beard=(0.65, 0.55, 0.45, 0.5), beard_length=0.9, band="", tan=(0.47, 0.375, 0.315), lines=0.65, folds=dict(frown=0.8, nose=1.1), shape=dict(brow=0.5, jaw=0.4), sun=0.85, spots=0.25, pores=1.2, dirt=1.0),
           drummer, margin=9, note="festival drummer with a war drum"),
    # Fifty-two and a head taller than most: a big open face that weather and shouting have opened further, hair gone iron-grey.
    Person("SK_higaki", dict(gender=1.0, age=0.720, muscle=0.90, weight=0.54, proportions=0.56, height=0.680), {
        **both(cheek__cheek_bones_incr=0.80, cheek__cheek_volume_decr=0.20, cheek__cheek_inner_decr=0.25, eyes__eye_height2_decr=0.20, eyes__eye_corner2_down=0.20, eyes__eye_bag_incr=0.60, eyes__eye_push1_in=0.45, eyes__eye_trans_out=0.15, ears__ear_scale_incr=0.40, ears__ear_lobe_incr=0.5, hands__hand_scale_incr=0.45, hands__hand_fingers_diameter_incr=0.4), **oddly("higaki", 0.45),
        "head/head-square": 0.60, "head/head-rectangular": 0.35, "head/head-scale-vert-incr": 0.20, "forehead/forehead-scale-vert-incr": 0.25, "chin/chin-width-incr": 0.55, "chin/chin-prominent-incr": 0.40, "chin/chin-bones-incr": 0.45, "neck/neck-scale-horiz-incr": 0.8,
        "nose/nose-scale-vert-incr": 0.25, "nose/nose-volume-incr": 0.25, "nose/nose-hump-incr": 0.75, "nose/nose-width2-incr": 0.30, "nose/nose-width3-incr": 0.30, "nose/nose-point-down": 0.10,
        "mouth/mouth-scale-horiz-incr": 0.50, "mouth/mouth-lowerlip-volume-decr": 0.20, "mouth/mouth-upperlip-volume-decr": 0.35, "mouth/mouth-laugh-lines-in": 0.75, "mouth/mouth-angles-up": 0.05,
    }, OLD_MAN, Looks("Higaki", nape=1.500, back=(0.05, 0.86, 0.40), tail=(0.16, 0.27), droop=1.9, mess=2.4, count=0.42, hair_mat="HairPepper", brow=1.50, brow_form=(-0.0010, 0.0006, 0.0004), beard=(1.35, 1.25, 1.05, 1.0), beard_length=3.0, band="", tan=(0.46, 0.50, 0.53), lines=1.35, folds=dict(crow=1.5, nose=1.1, frown=1.0), shape=dict(brow=0.8, bones=0.5, hollow=0.45, temples=0.6, lines=0.6, crooked=0.35), sun=0.55, spots=0.55, pores=1.4, lids=0.10, grey=0.03, dirt=0.7,
                      scar=((0.030, 0.050), (0.040, 0.030), (0.047, 0.006), (0.050, -0.022))), higaki, margin=6, note="boss of chapter 4"),
    # Kanta's kind: thirty-eight, slow to laugh.
    Person("SK_red_wall", dict(gender=1.0, age=0.590, muscle=0.78, weight=0.46, proportions=0.50, height=0.520), {
        **both(cheek__cheek_bones_incr=0.75, cheek__cheek_volume_decr=0.40, eyes__eye_height2_decr=0.40, eyes__eye_bag_incr=0.45, eyes__eye_trans_in=0.20, ears__ear_scale_incr=0.20), **oddly("red wall", 0.45),
        "head/head-rectangular": 0.60, "head/head-square": 0.40, "chin/chin-width-incr": 0.45, "chin/chin-height-incr": 0.20, "chin/chin-prominent-incr": 0.25, "nose/nose-scale-vert-incr": 0.20, "nose/nose-width2-incr": 0.55, "nose/nose-hump-incr": 0.45, "neck/neck-scale-horiz-incr": 0.5,
        "mouth/mouth-scale-horiz-incr": 0.15, "mouth/mouth-upperlip-volume-decr": 0.35, "mouth/mouth-angles-down": 0.25,
    }, MIDDLE_MAN, Looks("RedWall", back=(0.0, 0.66, 0.75), tail=(0.055, 0.100), droop=1.7, mess=1.2, count=0.48, brow=1.30, brow_form=(-0.0004, -0.0010, -0.0004), beard=(1.0, 1.0, 0.65, 0.6), beard_length=1.5, band="", tan=(0.50, 0.415, 0.360), lines=0.95, folds=dict(frown=1.2, bags=1.0), shape=dict(jaw=0.5, brow=0.4, hollow=0.4), sun=0.85, spots=0.3, pores=1.2, dirt=1.1), red_wall, margin=6, note="Higaki's spearman; fights for whoever holds the flag"),
    # Twenty-six, snub nose, a face that would rather be talking.
    Person("SK_red_swarmer", dict(gender=1.0, age=0.480, muscle=0.62, weight=0.30, proportions=0.50, height=0.475), {
        **both(cheek__cheek_volume_decr=0.30, cheek__cheek_bones_incr=0.45, eyes__eye_scale_incr=0.10, eyes__eye_trans_out=0.25, eyes__eye_bag_incr=0.35, ears__ear_wing_incr=0.55, ears__ear_scale_incr=0.25), **oddly("red swarmer", 0.5),
        "head/head-diamond": 0.45, "head/head-round": 0.20, "chin/chin-width-decr": 0.20, "chin/chin-height-decr": 0.20, "nose/nose-point-up": 0.45, "nose/nose-width3-incr": 0.45, "nose/nose-greek-decr": 0.35, "mouth/mouth-scale-horiz-incr": 0.30, "mouth/mouth-lowerlip-volume-incr": 0.20, "mouth/mouth-angles-down": 0.10,
    }, YOUNG_MAN, Looks("RedSwarmer", back=(0.0, 0.68, 0.73), tail=(0.050, 0.090), droop=1.6, mess=1.6, count=0.48, brow=1.0, brow_form=(0.0008, 0.0004, 0.0006), beard=(0.55, 0.45, 0.20, 0.5), beard_length=0.9, band="", tan=(0.53, 0.44, 0.38), lines=0.55, shape=dict(bones=0.4, hollow=0.5, crooked=0.3), sun=0.85, spots=0.4, pores=1.0, dirt=1.5), red_swarmer, margin=6, note="Higaki's foot soldier; fights for whoever holds the flag"),
    # Mohachi, twenty-nine, who cooks: round, and his mother's chin (SK_embroiderer_old).
    Person("SK_red_ladle", dict(gender=1.0, age=0.510, muscle=0.62, weight=0.66, proportions=0.46, height=0.480), {
        **both(cheek__cheek_volume_incr=0.65, cheek__cheek_bones_incr=0.25, eyes__eye_scale_decr=0.20, eyes__eye_corner2_down=0.30, eyes__eye_trans_out=0.15, ears__ear_lobe_incr=0.4), **oddly("red ladle", 0.4),
        "head/head-round": 0.75, "head/head-fat-incr": 0.35, "chin/chin-width-incr": 0.35, "chin/chin-prognathism-incr": 0.25, "nose/nose-width3-incr": 0.55, "nose/nose-point-width-incr": 0.50, "nose/nose-scale-vert-decr": 0.25, "mouth/mouth-scale-horiz-incr": 0.35, "mouth/mouth-lowerlip-volume-incr": 0.35, "neck/neck-scale-horiz-incr": 0.35,
    }, YOUNG_MAN, Looks("RedLadle", back=(0.0, 0.68, 0.73), tail=(0.050, 0.080), droop=1.5, mess=1.1, count=0.48, brow=1.15, brow_form=(0.0010, 0.0010, 0.0004), beard=(0.45, 0.35, 0.35, 0.3), beard_length=0.8, band="", tan=(0.55, 0.455, 0.395), lines=0.55, shape=dict(cheeks=0.5, bags=0.2), sun=0.6, spots=0.3, pores=1.0, dirt=1.2), functools.partial(red_swarmer, ladle=True), margin=6, note="Mohachi, at the door of the tent of the names"),
]
PEOPLE += [
    # Those who stay behind. The first two are the men of chapter 2 with the skin they have there.
    dataclasses.replace(known("SK_toothless"), name="SK_ally_toothless", dress=ally_toothless, note="the toothless one, armed", borrowed=True),
    dataclasses.replace(known("SK_lean_soldier"), name="SK_ally_yahei", dress=ally_yahei, note="Yahei, sandals tied", borrowed=True),
    # Forty; a heavy sleepy face, creased on the side he lies on.
    Person("SK_ally_saburota", SABUROTA, SABUROTA_FACE, MIDDLE_MAN, SABUROTA_LOOKS, saburota, margin=8, note="Saburota, who sleeps standing up"),
    # Forty-two, square, with the patience of somebody who has raised five children.
    Person("SK_embroiderer", dict(gender=0.0, age=0.600, muscle=0.58, weight=0.62, proportions=0.46, height=0.560), {
        **both(cheek__cheek_volume_incr=0.45, cheek__cheek_bones_incr=0.45, eyes__eye_scale_decr=0.15, eyes__eye_bag_incr=0.45, eyes__eye_corner2_down=0.20, eyes__eye_trans_out=0.10, hands__hand_scale_incr=0.2, hands__hand_fingers_diameter_incr=0.3), **oddly("embroiderer", 0.32),
        "head/head-round": 0.45, "head/head-square": 0.30, "chin/chin-width-incr": 0.40, "chin/chin-height-decr": 0.20, "nose/nose-width3-incr": 0.35, "nose/nose-point-width-incr": 0.35, "nose/nose-scale-vert-decr": 0.15, "mouth/mouth-scale-horiz-incr": 0.15, "mouth/mouth-lowerlip-volume-incr": 0.20, "mouth/mouth-angles-down": 0.20, "neck/neck-scale-horiz-incr": 0.3,
    }, MIDDLE_WOMAN, Looks("Embroiderer", back=(0.0, 0.94, -0.18), tail=(0.055, 0.110), droop=1.4, mess=1.3, count=0.62, brow=0.95, brow_form=(0.0, 0.0010, -0.0010), beard=(0, 0, 0, 0), band="", tan=(0.63, 0.53, 0.46), lines=0.75, folds=dict(brow=0.9, frown=0.6), shape=dict(jowls=0.3, bags=0.4), sun=0.5, spots=0.35, pores=0.7, dirt=0.6), embroiderer, margin=7),
    # Twenty-two: long face, heavy lids over the work.
    Person("SK_embroiderer_b", dict(gender=0.0, age=0.455, muscle=0.46, weight=0.36, proportions=0.52, height=0.590), {
        **both(cheek__cheek_volume_incr=0.10, cheek__cheek_bones_incr=0.20, eyes__eye_eyefold_down=0.35, eyes__eye_corner2_up=0.15, eyes__eye_trans_in=0.10, ears__ear_scale_decr=0.2), **oddly("embroiderer b", 0.25),
        "head/head-oval": 0.65, "head/head-scale-vert-incr": 0.30, "chin/chin-height-incr": 0.15, "chin/chin-width-decr": 0.25, "nose/nose-scale-vert-incr": 0.15, "nose/nose-width3-incr": 0.15, "nose/nose-point-down": 0.10, "mouth/mouth-scale-horiz-decr": 0.15, "mouth/mouth-lowerlip-volume-incr": 0.30, "mouth/mouth-angles-down": 0.10,
    }, YOUNG_WOMAN, Looks("EmbroidererB", hair="under", below=1.560, cut=1.440, strand=0.060, count=0.30, mess=1.1, brow=0.75, brow_form=(0.0006, 0.0, 0.0006), beard=(0, 0, 0, 0), band="", tan=(0.72, 0.62, 0.545), lines=0.25, shape=dict(thin=0.3), sun=0.35, spots=0.2, pores=0.5, dirt=0.5, lids=0.10), embroiderer_b, margin=7),
    # Seventy; Mohachi's round chin under what forty winters by a lamp have left of the rest.
    Person("SK_embroiderer_old", dict(gender=0.0, age=0.860, muscle=0.44, weight=0.52, proportions=0.40, height=0.505), {
        **both(cheek__cheek_volume_incr=0.10, cheek__cheek_trans_down=0.55, cheek__cheek_bones_incr=0.45, eyes__eye_bag_incr=0.90, eyes__eye_eyefold_down=0.90, eyes__eye_corner2_down=0.55, eyes__eye_scale_decr=0.25, ears__ear_lobe_incr=0.7, ears__ear_scale_incr=0.3, hands__hand_fingers_diameter_incr=0.25), **oddly("embroiderer old", 0.35),
        "head/head-round": 0.60, "head/head-age-incr": 0.75, "chin/chin-width-incr": 0.35, "chin/chin-prognathism-incr": 0.45, "chin/chin-height-decr": 0.25, "nose/nose-width3-incr": 0.45, "nose/nose-point-width-incr": 0.45, "nose/nose-point-down": 0.30, "nose/nose-scale-vert-decr": 0.10, "mouth/mouth-upperlip-volume-decr": 0.8, "mouth/mouth-lowerlip-volume-decr": 0.5, "mouth/mouth-laugh-lines-in": 0.8, "mouth/mouth-angles-down": 0.35, "neck/neck-double-incr": 0.35,
    }, MIDDLE_WOMAN, Looks("EmbroidererOld", hair="under", hair_mat="HairOld", brow_mat="BrowOld", below=1.592, cut=1.450, strand=0.060, count=0.30, mess=1.4, brow=0.55, brow_form=(0.0008, 0.0010, -0.0010), beard=(0, 0, 0, 0), band="", tan=(0.70, 0.62, 0.555), lines=1.55, folds=dict(brow=1.2, cheek=1.2, corner=1.3, nose=1.1), shape=dict(sunk=0.7, jowls=0.8, bags=0.8, lines=0.7, thin=0.8), sun=0.35, spots=0.9, pores=0.8, lips=0.35, lids=0.24, grey=0.7, dirt=0.4), embroiderer_old, margin=7, note="Mohachi's mother, the voice of the tent"),
    # Seventy-five, the skin of the wounded old man of chapter 1 on other bones.
    dataclasses.replace(known("SK_sakube"), name="SK_embroiderer_c", dress=embroiderer_c, note="an old man who cuts the cloth", borrowed=True, margin=7, macro=dict(gender=1.0, age=0.880, muscle=0.42, weight=0.34, proportions=0.42, height=0.470), targets={
        **both(cheek__cheek_volume_decr=0.2, cheek__cheek_bones_incr=0.3, eyes__eye_bag_incr=0.7, eyes__eye_eyefold_down=0.6, eyes__eye_corner2_down=0.3, ears__ear_scale_incr=0.7, ears__ear_lobe_incr=1.0), **oddly("embroiderer c", 0.35),
        "head/head-round": 0.55, "head/head-age-incr": 0.6, "forehead/forehead-scale-vert-incr": 0.5, "chin/chin-width-incr": 0.2, "chin/chin-height-decr": 0.3, "nose/nose-volume-incr": 0.5, "nose/nose-width3-incr": 0.5, "nose/nose-point-width-incr": 0.6, "mouth/mouth-laugh-lines-in": 0.5, "mouth/mouth-upperlip-volume-decr": 0.6},
        looks=dataclasses.replace(known("SK_sakube").looks, back=(0.0, 0.62, 0.70), tail=(0.03, 0.06), beard=(0.5, 0.6, 0.4, 0.5), beard_length=1.4, brow=1.2, thin=0.45, mess=1.0)),
    # Two red soldiers with the skins of the spearman and of the foot soldier, on other bones, so that they are not twins of those who fight.
    dataclasses.replace(known("SK_red_wall"), name="SK_red_sitter", dress=red_sitter, note="sits behind the red flag", borrowed=True, macro=dict(gender=1.0, age=0.620, muscle=0.70, weight=0.66, proportions=0.42, height=0.490), targets={
        **both(cheek__cheek_volume_incr=0.55, cheek__cheek_trans_down=0.35, eyes__eye_scale_decr=0.25, eyes__eye_bag_incr=0.6, eyes__eye_trans_out=0.2, ears__ear_scale_incr=0.4), **oddly("sitter", 0.45),
        "head/head-round": 0.65, "head/head-fat-incr": 0.35, "chin/chin-width-incr": 0.5, "chin/chin-height-decr": 0.3, "nose/nose-volume-incr": 0.6, "nose/nose-width3-incr": 0.6, "nose/nose-scale-vert-decr": 0.3, "mouth/mouth-scale-horiz-incr": 0.35, "mouth/mouth-lowerlip-volume-incr": 0.5, "neck/neck-scale-horiz-incr": 0.6},
        looks=dataclasses.replace(known("SK_red_wall").looks, back=(0.08, 0.80, 0.55), tail=(0.05, 0.09), droop=1.4, mess=1.8, beard=(1.2, 0.7, 0.9, 0.7), beard_length=1.4, brow=1.4, brow_form=(0.0010, 0.0008, 0.0))),
    dataclasses.replace(known("SK_red_swarmer"), name="SK_red_sitter_b", dress=red_sitter_b, note="sits behind the red flag with his head bound", borrowed=True, macro=dict(gender=1.0, age=0.510, muscle=0.58, weight=0.22, proportions=0.54, height=0.520), targets={
        **both(cheek__cheek_volume_decr=0.7, cheek__cheek_inner_decr=0.4, cheek__cheek_bones_incr=0.2, eyes__eye_eyefold_down=0.4, eyes__eye_corner2_down=0.4, eyes__eye_bag_incr=0.6, ears__ear_scale_incr=0.1), **oddly("sitter b", 0.5),
        "head/head-rectangular": 0.6, "head/head-scale-vert-incr": 0.35, "chin/chin-height-incr": 0.35, "chin/chin-width-incr": 0.15, "nose/nose-scale-vert-incr": 0.4, "nose/nose-hump-incr": 0.5, "nose/nose-point-down": 0.25, "mouth/mouth-scale-horiz-decr": 0.1, "mouth/mouth-upperlip-volume-decr": 0.3, "mouth/mouth-angles-down": 0.4},
        looks=dataclasses.replace(known("SK_red_swarmer").looks, back=(0.0, 0.88, 0.25), tail=(0.05, 0.10), beard=(0.9, 0.5, 0.35, 0.8), beard_length=1.2, brow=0.9, brow_form=(0.0004, 0.0014, -0.0006), mess=2.0)),
    # Six men wait for the boat, and three of these share a place with another. The first is Saburota as he waits, without his mat.
    Person("SK_ferry_folk", SABUROTA, SABUROTA_FACE, MIDDLE_MAN, SABUROTA_LOOKS, functools.partial(saburota, mat=False), margin=8, borrowed=True, note="Saburota and Sahei at the landing"),
    # Fourteen: the head too large for the neck, ears, a chin that has not decided yet.
    Person("SK_ferry_folk_b", dict(gender=1.0, age=0.300, muscle=0.44, weight=0.26, proportions=0.56, height=0.500), {
        **both(cheek__cheek_volume_incr=0.20, cheek__cheek_bones_incr=0.35, eyes__eye_scale_incr=0.10, eyes__eye_trans_out=0.10, ears__ear_wing_incr=0.75, ears__ear_scale_incr=0.35), **oddly("ferry b", 0.35),
        "head/head-diamond": 0.35, "head/head-round": 0.20, "chin/chin-width-decr": 0.30, "chin/chin-height-decr": 0.10, "nose/nose-point-up": 0.35, "nose/nose-width3-incr": 0.30, "mouth/mouth-scale-horiz-incr": 0.45, "mouth/mouth-lowerlip-volume-incr": 0.25,
    }, YOUNG_MAN, Looks("FerryFolkB", back=(0.0, 0.72, 0.68), tail=(0.05, 0.10), droop=0.8, mess=2.2, count=0.62, brow=0.85, brow_form=(0.0012, 0.0006, 0.0010), beard=(0, 0, 0, 0), band="", tan=(0.50, 0.415, 0.355), lines=0.12, folds=dict(brow=0.4, crow=0.3), shape=dict(thin=0.4), sun=0.9, spots=0.3, pores=0.5, dirt=1.4), ferry_boy, margin=8, note="Kogo, fourteen, and Matsukichi"),
    # Sixty-two, brown and split like a post.
    Person("SK_ferry_folk_c", dict(gender=1.0, age=0.800, muscle=0.64, weight=0.24, proportions=0.46, height=0.480), {
        **both(cheek__cheek_volume_decr=0.65, cheek__cheek_bones_incr=0.70, cheek__cheek_inner_decr=0.45, eyes__eye_bag_incr=0.70, eyes__eye_eyefold_down=0.55, eyes__eye_push1_in=0.40, eyes__eye_corner2_down=0.35, ears__ear_scale_incr=0.65, ears__ear_lobe_incr=0.6, hands__hand_scale_incr=0.35, hands__hand_fingers_diameter_incr=0.6), **oddly("ferry c", 0.45),
        "head/head-diamond": 0.45, "head/head-square": 0.35, "head/head-fat-decr": 0.5, "chin/chin-width-incr": 0.20, "chin/chin-prominent-incr": 0.45, "chin/chin-prognathism-incr": 0.30, "nose/nose-width2-incr": 0.45, "nose/nose-width3-incr": 0.50, "nose/nose-scale-depth-incr": 0.20, "mouth/mouth-scale-horiz-incr": 0.30, "mouth/mouth-upperlip-volume-decr": 0.7, "mouth/mouth-laugh-lines-in": 0.9,
    }, OLD_MAN, Looks("FerryFolkC", hair="under", below=1.560, cut=1.480, strand=0.030, mess=1.2, hair_mat="HairGrey", brow_mat="BrowGrey", count=0.24, brow=1.3, brow_form=(0.0004, 0.0010, 0.0), beard=(1.1, 0.8, 0.7, 0.8), beard_length=1.6, band="", tan=(0.48, 0.51, 0.53), lines=1.55, folds=dict(crow=1.7, nose=1.2), shape=dict(hollow=0.7, temples=0.7, lines=0.7, bones=0.4), sun=0.95, spots=1.0, pores=1.3, lips=0.45, lids=0.14, grey=0.6, dirt=1.3), ferry_old, margin=8, note="Genkichi, the oldest"),
    # The player: the first entry of character_cast.py bakes his skin, as it does for SK_Sakichi_B.
    dataclasses.replace(known("SK_Sakichi_A"), name="SK_Sakichi_C", dress=hatamoto, note="player as a direct retainer", borrowed=True, cuff=2, collar=0.120),
]
PEOPLE = [p if p.fine else dataclasses.replace(p, cuff=2 if p.cuff is None else p.cuff, collar=0.150, deep=True) for p in PEOPLE]        # they crouch, roll and bow
