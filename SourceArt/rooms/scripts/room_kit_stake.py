"""The stakes of the nameless dead, and the small things of chapter 3 that no other kit has. See build_room_kit.py; the tools are those of room_kit_lime.py,
room_kit_keep.py and room_kit_works.py.

A stake is a post like those that stand on graves until there is a stone: square, with a roof cut on top, the name on its front. Somebody has planed the names
away, so on every one a pale hollow is left where the writing was. Its front looks to -Y.

The six things that hang on the stakes of the mound are the same that the six men carry at their belts: SourceArt/scripts/assets_town.py.
The writing is real: the numbers on the tags, and on the seventh stake the character that the family of the lord of the castle has in its names. The second one
has suffered; what it was is for the author to say.
"""
import math

import numpy as np

import hata_mesh
from hata_mesh import bamboo, blades, catmull, fbm, frame, grain_uv, lashing, noise, quad_uv, rng, rock, rope, slab, smoothstep, tube, unit
from room_kit_keep import LINTEL, POST, adzed, broken_end, grease, grid, soot
from room_kit_keep import timber as beam
from room_kit_lime import crisp, end_grain, lump, moved, ribbon, turned
from room_kit_village import _bowl
from room_kit_village import lathe

hata_mesh.LAYOUT.update({"StakeOld": "WoodGrey", "StakePlane": "WoodGrey", "StakeWhite": "WoodGrey", "StakeThread": "Rope", "StakePaper": "PlasterAged", "StakeBare": "WoodGrey"})
FULL = 2 * math.pi


def coarse_normals(write):
    """As in room_kit_lime.py, for the meshes of this kit."""
    import bpy

    def packed(path, objects):
        for obj in objects:
            if obj.type == "MESH" and obj.modifiers and obj.name.startswith("SM_RoomStake") and "Tree" not in obj.name:
                mesh = obj.evaluated_get(bpy.context.evaluated_depsgraph_get()).data
                normals = np.empty(len(mesh.loops) * 3, np.float32)
                mesh.corner_normals.foreach_get("vector", normals)
                obj.modifiers.clear()
                obj.data.attributes.new("custom_normal", "FLOAT_VECTOR", "CORNER").data.foreach_set("vector", np.round(normals * 64) / 64)
        write(path, objects)
    return packed


hata_mesh.hata_fbx.write = coarse_normals(hata_mesh.hata_fbx.write)


# Writing ---------------------------------------------------------------------------------------------------------------------
# Every stroke: the way of the brush in a square from -0.5 to 0.5 (x to the right, y up), and its width at the points.
SIGNS = {
    "2": [([(-0.27, 0.24), (0.0, 0.26), (0.29, 0.31)], (0.10, 0.07, 0.11)), ([(-0.45, -0.28), (0.0, -0.27), (0.47, -0.20)], (0.12, 0.07, 0.12))],
    "1": [([(-0.44, -0.02), (0.0, 0.01), (0.46, 0.07)], (0.12, 0.08, 0.13))],
    "3": [([(-0.30, 0.34), (0.0, 0.36), (0.32, 0.41)], (0.10, 0.07, 0.10)), ([(-0.23, 0.02), (0.0, 0.03), (0.25, 0.07)], (0.09, 0.06, 0.10)), ([(-0.45, -0.34), (0.0, -0.33), (0.47, -0.27)], (0.11, 0.07, 0.12))],
    "4": [([(-0.37, 0.27), (-0.35, 0.0), (-0.32, -0.36)], (0.10, 0.07, 0.08)), ([(-0.37, 0.28), (0.0, 0.31), (0.37, 0.34), (0.35, 0.0), (0.31, -0.36)], (0.08, 0.07, 0.11, 0.08, 0.07)),
          ([(-0.10, 0.28), (-0.12, 0.08), (-0.25, -0.10)], (0.08, 0.07, 0.03)), ([(0.09, 0.30), (0.10, 0.04), (0.24, -0.02)], (0.08, 0.07, 0.05)), ([(-0.31, -0.29), (0.0, -0.28), (0.31, -0.26)], (0.08, 0.07, 0.08))],
    "5": [([(-0.35, 0.36), (0.0, 0.38), (0.37, 0.42)], (0.10, 0.07, 0.11)), ([(0.01, 0.38), (-0.05, 0.05), (-0.14, -0.32)], (0.09, 0.07, 0.08)),
          ([(-0.26, 0.05), (0.0, 0.07), (0.23, 0.10), (0.21, -0.12), (0.17, -0.32)], (0.09, 0.07, 0.10, 0.08, 0.07)), ([(-0.47, -0.36), (0.0, -0.35), (0.48, -0.29)], (0.11, 0.07, 0.12))],
    "8": [([(-0.12, 0.22), (-0.20, -0.08), (-0.44, -0.37)], (0.09, 0.08, 0.03)), ([(0.04, 0.30), (0.17, -0.05), (0.46, -0.36)], (0.05, 0.09, 0.14))],
    "9": [([(-0.10, 0.45), (-0.12, 0.05), (-0.42, -0.38)], (0.09, 0.08, 0.03)), ([(-0.40, 0.15), (0.0, 0.19), (0.19, 0.22), (0.13, -0.22), (0.27, -0.36), (0.43, -0.32), (0.44, -0.16)], (0.09, 0.07, 0.10, 0.08, 0.09, 0.09, 0.02))],
    "10": [([(-0.45, 0.04), (0.0, 0.06), (0.47, 0.11)], (0.11, 0.07, 0.13)), ([(0.0, 0.46), (0.01, 0.0), (0.0, -0.47)], (0.11, 0.08, 0.07))],
    "kage": [([(-0.21, 0.47), (-0.21, 0.30), (-0.20, 0.12)], (0.08, 0.06, 0.06)), ([(-0.21, 0.46), (0.0, 0.47), (0.21, 0.49), (0.20, 0.30), (0.19, 0.12)], (0.06, 0.05, 0.08, 0.06, 0.06)),
             ([(-0.19, 0.30), (0.0, 0.31), (0.19, 0.32)], (0.05, 0.05, 0.05)), ([(-0.19, 0.14), (0.0, 0.14), (0.19, 0.15)], (0.06, 0.05, 0.06)),
             ([(-0.01, 0.10), (0.02, 0.05), (0.05, 0.00)], (0.04, 0.07, 0.06)), ([(-0.45, -0.05), (0.0, -0.03), (0.47, 0.01)], (0.08, 0.06, 0.10)),
             ([(-0.21, -0.11), (-0.20, -0.18), (-0.19, -0.25)], (0.07, 0.05, 0.05)), ([(-0.21, -0.11), (0.0, -0.10), (0.21, -0.09), (0.18, -0.25)], (0.05, 0.05, 0.07, 0.05)), ([(-0.18, -0.24), (0.0, -0.23), (0.17, -0.22)], (0.05, 0.05, 0.05)),
             ([(0.0, -0.24), (0.01, -0.38), (0.0, -0.49), (-0.09, -0.44)], (0.07, 0.06, 0.08, 0.02)), ([(-0.18, -0.31), (-0.25, -0.38), (-0.35, -0.44)], (0.07, 0.06, 0.03)), ([(0.17, -0.30), (0.26, -0.36), (0.34, -0.44)], (0.04, 0.07, 0.09))],
    "worn": [([(-0.20, 0.44), (-0.28, 0.33), (-0.38, 0.24)], (0.08, 0.06, 0.02)), ([(-0.15, 0.20), (-0.26, 0.05), (-0.42, -0.07)], (0.08, 0.06, 0.02)), ([(-0.28, 0.04), (-0.28, -0.12)], (0.07, 0.03)),
             ([(0.05, 0.33), (0.20, 0.35), (0.38, 0.38)], (0.07, 0.05, 0.08)), ([(-0.05, 0.08), (0.20, 0.10), (0.33, 0.11)], (0.08, 0.05, 0.04)), ([(0.24, 0.09), (0.24, -0.06)], (0.07, 0.03))],
}


def ink(a, origin, right, up, strokes, size, key, tall=1.0, faint=None, mat="RoomWorksInk", lift=0.0012):
    """Brush strokes on a flat face: origin is the middle of the sign, right x up looks at the reader. faint(p) from 0 to 1 leaves out what the weather took."""
    origin, right, up = (np.asarray(v, float) for v in (origin, unit(right), unit(up)))
    out = np.cross(right, up)
    for number, (points, widths) in enumerate(strokes):
        g = rng(a.name, "brush", key, number)
        Q = np.asarray(points, float) + g.normal(0, 0.008, (len(points), 2))
        P = catmull(Q, 7) if len(Q) > 2 else np.linspace(Q[0], Q[1], 8)
        s = np.r_[0, np.cumsum(np.linalg.norm(np.diff(P, axis=0), axis=1))]
        given = np.r_[0, np.cumsum(np.linalg.norm(np.diff(Q, axis=0), axis=1))]
        w = np.maximum(np.interp(s / s[-1], given / given[-1], widths) / 2 * (1 + 0.025 * g.normal(0, 1, len(P)).cumsum()), 0.008)
        way = unit(np.gradient(P, axis=0))
        side = np.stack([-way[:, 1], way[:, 0]], -1)
        P, w, side = np.r_[[P[0] - way[0] * w[0] * 0.75], P, [P[-1] + way[-1] * w[-1] * 0.75]], np.r_[w[0] * 0.45, w, w[-1] * 0.4], np.r_[side[:1], side, side[-1:]]
        L = np.stack([P + side * (w * f)[:, None] for f in (1.0, 0.0, -1.0)], 1) * [1.0, tall] * size
        V = (origin + L[..., :1] * right + L[..., 1:] * up + out * (lift + 0.0002 * number)).reshape(-1, 3)
        q = np.array([(i * 3 + j, i * 3 + j + 1, (i + 1) * 3 + j + 1, (i + 1) * 3 + j) for i in range(len(P) - 1) for j in range(2)])
        n = np.cross(V[q[:, 1]] - V[q[:, 0]], V[q[:, 3]] - V[q[:, 0]]) @ out
        q = q if n.sum() > 0 else q[:, ::-1]
        if faint is not None:
            q = q[faint(V[q].mean(1)) < 0.5]
        if len(q):
            a.add(V, q, V[q.reshape(-1)] @ np.stack([right, up], -1) / 0.7, mat, tone=0.1)


def facing(a, P, out, mat, **kw):
    """ribbon() that finds out itself which side of the (n, m, 3) grid is the front: the one to which `out` points."""
    P = np.asarray(P, float)
    n = np.cross(P[1:, :-1] - P[:-1, :-1], P[:-1, 1:] - P[:-1, :-1]).reshape(-1, 3).sum(0)
    ribbon(a, P, mat, flip=bool(n @ np.asarray(out, float) < 0), **kw)


# Stakes ----------------------------------------------------------------------------------------------------------------------
def stake(a, key, H, w=0.115, scoop=None, lean=(0.0, 0.0), turn=0.0, mat="StakeOld", bare="StakePlane", top="roof", tone=0.5, deep=0.011, foot=-0.40, cracks=2, moss=0.5, damp=0.35, upright=None):
    """A square post on its front with a hollow from scoop[0] to scoop[1] metres above the ground, where it was planed. top: 'roof', 'worn' or 'split'.
    upright: the height at which a leaning one stands exactly over its pivot, for what the game hangs on it. Returns on(x, z): a point on its front."""
    g = rng(a.name, key, "stake")
    before = len(a.V)
    step, c, d = 0.024, 0.009, w * g.uniform(0.92, 1.04)
    n = int(round((H - foot) / step))
    z = np.linspace(foot, H, n + 1)
    shift = g.uniform(0, 50, 3)

    def rims(x):                                             # the blade was round: the hollow ends in a bow, and no two strokes stopped at the same place
        side = 2 * x / w
        return scoop[0] + 0.045 * side ** 2 + 0.018 * np.sin(4.1 * side + shift[0]), scoop[1] - 0.060 * side ** 2 + 0.014 * np.sin(5.3 * side + shift[1])

    def hollow(x, z):
        if scoop is None:
            return 0.0 * (x + z)
        z0, z1 = rims(x)
        run = smoothstep(z0 - 0.02, z0 + 0.10, z) * smoothstep(z1 + 0.015, z1 - 0.055, z)
        strokes = 0.0016 * np.abs(np.sin((z - z0) / 0.115 * math.pi + 1.3 * x / w)) + 0.0010 * np.abs(np.sin(x / w * 3.2 * math.pi + 2.0 * z))
        return run * (deep + strokes)

    ends = {}
    for f, (ax, out) in enumerate((((1, 0), (0, -1)), ((0, 1), (1, 0)), ((-1, 0), (0, 1)), ((0, -1), (-1, 0)))):          # front, right, back, left
        ax, out = np.array([*ax, 0.0]), np.array([*out, 0.0])
        wide, half = (w, d / 2) if f % 2 == 0 else (d, w / 2)
        k = 9 if f == 0 else 5
        t = np.linspace(-(wide / 2 - c), wide / 2 - c, k + 1)
        T, Z = np.meshgrid(t, z)
        if f == 0 and scoop is not None:                     # the rows of the grid follow the rims, so that these are clean lines
            for rim, at in zip(rims(T), scoop):
                Z = Z + (rim - at) * np.exp(-((Z - at) / 0.085) ** 2)
        P = T[..., None] * ax + half * out + Z[..., None] * [0, 0, 1.0]
        rough = 0.0024 * noise(P * [1, 1, 0.35] + shift, 24.0, 3) + 0.0030 * fbm(P * [1, 1, 0.5] + shift, 5.0, 2, 4)
        inward = hollow(T, Z) if f == 0 else 0 * T
        rough = rough * (1 - 0.85 * np.clip(inward / deep, 0, 1))
        P = P + (rough - inward)[..., None] * out
        uv = grain_uv(mat, Z, T, (a.name, key, f))
        shown = tone + 0.10 * fbm(P + shift, 4.0, 2, 5)
        cut = f == 0 and scoop is not None
        keep = (lambda C: hollow(C[:, 0], C[:, 2]) > 0.45 * deep) if cut else None
        if cut:
            facing(a, P, out, mat, tone=shown, uv=uv, keep=lambda C: ~keep(C))
            facing(a, P, out, bare, tone=np.clip(tone + 0.06 + 0.16 * noise(P * [1, 1, 0.25] + shift, 16.0, 6), 0, 1), uv=grain_uv(bare, Z, T, (a.name, key, "bare")), keep=keep)
        else:
            facing(a, P, out, mat, tone=shown, uv=uv)
        ends[f] = P
    for f in range(4):                                       # the worn edges between the faces
        A, B = ends[f][:, -1], ends[(f + 1) % 4][:, 0]
        mid = (A + B) / 2 + unit((A + B) * [1, 1, 0]) * 0.0024
        P = np.stack([A, mid, B], 1)
        facing(a, P, mid[0] * [1, 1, 0], mat, tone=tone + 0.12, uv=grain_uv(mat, np.repeat(z[:, None], 3, 1), np.array([[-0.006, 0, 0.006]]), (a.name, key, "edge", f)))
    ring = np.concatenate([ends[f][-1] for f in range(4)])
    if top == "roof":                                        # four slopes and a blunt tip
        rise = w * g.uniform(0.42, 0.55)
        tip = np.array([g.uniform(-.004, .004), g.uniform(-.004, .004), H + rise])
        R = np.stack([ring, ring * [0.55, 0.55, 1] + [0, 0, rise * 0.45], ring * [0.10, 0.10, 0] + tip])
        R[1:] += g.normal(0, 0.0012, R[1:].shape)
        m = len(ring)
        around = np.linspace(0, 4 * w, m + 1)[None] * 0.25
        a.loft(R, quad_uv(grain_uv(mat, np.array([[0.0], [0.05], [0.09]]), around - w / 2, (a.name, key, "roof"))), mat, caps=(False, True), tone=tone - 0.08)
    else:
        jag = 0.05 if top == "split" else 0.016
        cap = ring.copy()
        cap[:, 2] += jag * (0.4 + 0.6 * noise(ring * [1, 1, 0] * 1.0 + shift, 30.0, 9)) + (0.55 * w * cap[:, 0] / (w / 2) * 0.5 if top == "split" else 0)
        inner = cap * [0.62, 0.62, 1] + [0, 0, 0.008]
        inner[:, 2] += g.normal(0, jag * 0.22, len(inner))
        R = np.stack([ring, cap, inner])
        a.loft(R, quad_uv(grain_uv(mat, np.array([[0.0], [0.03], [0.06]]), np.linspace(-w / 2, w / 2, len(ring) + 1)[None], (a.name, key, "cap"))), mat, caps=(False, False), tone=tone - 0.05)
        end_grain(a, inner, (0, 0, 1), mat, (key, "cap"), tone=max(tone - 0.2, 0.05))
        if top == "split":
            broken_end(a, (0.01, 0.0, H + 0.01), (0, 0, 1), (1, 0, 0), w * 0.8, d * 0.75, (key, "torn"), cells=(5, 3), slant=0.06, jag=0.03, slivers=3, reach=(0.05, 0.10), mat=mat)
    for k in range(cracks):                                  # it dried and split along the grain
        x = g.uniform(-0.28, 0.28) * w
        z0 = g.uniform(0.35, 0.75) * H
        z1 = min(H - 0.01, z0 + g.uniform(0.3, 0.6) * H)
        q = np.linspace(z0, z1, 14)
        x = x + 0.004 * np.interp(q, np.linspace(z0, z1, 5), g.normal(0, 1, 5))
        width = g.uniform(0.0035, 0.007) * np.sin(math.pi * np.linspace(0.03, 1.0 if z1 > H - 0.02 else 0.97, 14)) ** 0.7
        face = -1 if k % 2 == 0 else 1
        y = face * d / 2 + (hollow(x, q) if face < 0 else 0 * q) + face * 0.0042
        P = np.stack([np.stack([x + s * width / 2, y, q], -1) for s in (-1, 1)], 1)
        facing(a, P, (0, face, 0), mat, tone=0.0)
    M = turned(turn) @ turned(0, lean[0], lean[1])
    aside = -(M @ [0, 0, upright]) * [1, 1, 0] if upright else np.zeros(3)
    moved(a, before, M, aside)
    for V, mask in zip(a.V[before:], a.mask[before:]):
        mask[:, 0] = np.maximum(mask[:, 0], damp * smoothstep(0.42 + 0.12 * noise(V, 5.0, 2), 0.02, V[:, 2]))
        mask[:, 1] = np.maximum(mask[:, 1], moss * smoothstep(0.05, 0.5, fbm(V + shift, 6.0, 3, 8)) * smoothstep(0.9, 0.1, V[:, 2]))
    a.ucx_hull([(M @ np.array([sx * w / 2, sy * d / 2, h]) + aside).tolist() for sx in (-1, 1) for sy in (-1, 1) for h in (0.0, H + 0.02)])
    return lambda x, h, off=0.0: M @ np.array([x, -d / 2 + float(hollow(np.float64(x), np.float64(h))) - off, h]) + aside, M


def old(H, w, scoop, lean, top, key):
    def make(a):
        crisp(a, 32)
        stake(a, key, H, w, scoop, lean, top=top, tone=0.5)
    make.__doc__ = "A stake that has stood in the rain for ten years, its name planed away."
    return make


def white(a):
    """The one that somebody has cut this week: new wood, planed on its front, and under its roof a notch like an arrowhead that points to the right (+X)."""
    crisp(a, 32)
    on, M = stake(a, "white", 1.42, 0.12, (0.42, 1.18), (0.02, -0.03), mat="StakeWhite", bare="StakeWhite", tone=0.62, cracks=0, moss=0.0, damp=0.30)
    for s in (-1, 1):                                        # the notch: two cuts of a hatchet that meet, dark in the corner
        P = np.array([[on(0.052, 1.285, 0.0018), on(-0.030, 1.285 + s * 0.050, 0.0018)], [on(0.030, 1.285, 0.0018), on(-0.046, 1.285 + s * 0.042, 0.0018)]])
        facing(a, P, (0, -1, 0), "WoodCharred", tone=0.12)
    for k, x in enumerate((-0.03, 0.012, 0.04)):             # a lip of wood that the plane has left hanging
        t = np.linspace(0, 1, 9)
        curl = np.stack([x + 0.012 * t, -0.010 - 0.026 * np.sin(t * 4.2) * t, 0.435 - 0.05 * t + 0.030 * (1 - np.cos(t * 4.2)) * t], -1) + [0, -0.052, 0]
        P = np.stack([curl + [-0.010, 0, 0], curl + [0.010, 0, 0.003]], 1)
        ribbon(a, P, "StakeWhite", tone=0.7)
        ribbon(a, P, "StakeWhite", tone=0.6, flip=True)


def shavings(a):
    """What the plane has thrown at the foot of the white stake: curls and flakes of new wood, over a metre and a half, thickest at -Y."""
    crisp(a, 60)
    g = rng(a.name)
    for k in range(150):
        r = abs(g.normal(0, 0.34)) + 0.05
        t = g.normal(-math.pi / 2, 0.95) if k % 4 else g.uniform(0, FULL)
        at = np.array([r * math.cos(t), r * math.sin(t), 0.006 + g.uniform(0, 0.02) * max(0.0, 1 - r / 0.4)])
        turn, wide, long, tight = g.uniform(0, FULL), g.uniform(0.012, 0.030), g.uniform(0.05, 0.16), g.uniform(2.0, 7.5)
        q = np.linspace(0, 1, 14 if k % 3 else 4)
        R = long / tight
        body = np.stack([R * np.sin(q * tight) * (1 - 0.3 * q), 0.25 * wide * q, R * (1 - np.cos(q * tight)) * (1 - 0.3 * q)], -1) if k % 3 else np.stack([long * 0.6 * q, 0 * q, 0.004 * np.sin(q * 3)], -1)
        P = np.stack([body + [0, -wide / 2, 0], body + [0, wide / 2, 0]], 1)
        P = P @ turned(turn, g.uniform(-.2, .2), g.uniform(-.5, .5)).T
        P[..., 2] -= P[..., 2].min()
        for flip in (False, True):
            ribbon(a, P + at, "StakeWhite", tone=g.uniform(0.35, 0.85), flip=flip)


THINGS = ("bowl", "sickle", "sandal", "comb", "coin", "flute")
# Height, width, lean to the side and forward, top, how much larger than at the man's belt the thing is, and the wood behind it: each stake has an outline of its own, so that one learns
# it while he fights. They are as tall as a man, because the thing has to be seen over whoever kneels before it. The game hangs the man's own thing 8 cm in front of the
# pivot, 0.80 to 1.45 m up (AHataArena::TickSitting), so between these heights a stake stays within 3 cm of the upright, and what hangs here already ends above that.
STAKES = {
    "bowl": (1.80, 0.165, (0.080, -0.02), "worn", 1.30, "StakeBare"), "sickle": (2.02, 0.145, (-0.040, 0.03), "roof", 1.30, "StakeBare"), "sandal": (1.90, 0.155, (0.085, 0.02), "roof", 1.25, "StakeBare"),
    "comb": (1.96, 0.140, (-0.015, -0.03), "roof", 1.70, "StakeBare"), "coin": (1.74, 0.160, (-0.075, 0.02), "split", 1.90, "StakeBare"), "flute": (2.16, 0.130, (0.035, 0.01), "worn", 1.25, "StakePlane"),
}


def with_thing(name):
    def make(a):
        crisp(a, 32)
        H, w, lean, top, large, bare = STAKES[name]
        z = H - 0.10
        on, M = stake(a, name, H, w, (0.62, H - 0.035), lean, bare=bare, top=top, tone=0.42, moss=0.75, damp=0.55, upright=1.12)
        import assets_town                                   # chapter 3's things to carry; the men have the same ones at their belts
        nail = on(0, z), on(0, z + 0.014, 0.078)
        tube(a, [nail[0], (nail[0] + nail[1]) / 2, nail[1]], [0.0075, 0.0065, 0.0055], "IronRust", "nail", 7)
        part = hata_mesh.Asset(a.name + "_thing", 0)
        getattr(assets_town, "mound_" + name)(part)
        base, at = a.count, on(0, z + 0.006, 0.060)
        for m in part.mats:
            if m not in a.mats:
                a.mats.append(m)
        for V, mask in zip(part.V, part.mask):
            a.V.append(V * large @ turned(rng(name, "hang").uniform(-0.25, 0.25)).T + at)
            a.mask.append(mask)
            a.piece.append(np.full(len(V), 0, np.int32))
        a.faces += [tuple(i + base for i in f) for f in part.faces]
        a.uv += part.uv
        a.mat += [a.mats.index(part.mats[m]) for m in part.mat]
        a.count += part.count
    make.__doc__ = "The stake of the man with the %s." % name
    return make


def named(a):
    """The seventh, the innermost: nobody has planed it. Two characters; the first is the one that the lord's family has in its names."""
    crisp(a, 32)
    on, M = stake(a, "named", 1.66, 0.150, None, (0.02, 0.01), tone=0.55, cracks=1, moss=0.35, damp=0.40)
    right, up = M @ [1, 0, 0], M @ [0, 0, 1]
    gone = lambda P: smoothstep(-0.25, 0.35, fbm(P + 3.1, 30.0, 3, 5)) * smoothstep(1.10, 0.90, P[:, 2]) + 0.55 * smoothstep(0.93, 0.86, P[:, 2])
    ink(a, on(0, 1.38, 0.0042), right, up, SIGNS["kage"], 0.128, "one", 1.22)
    ink(a, on(0, 1.14, 0.0042), right, up, SIGNS["worn"], 0.128, "two", 1.22, faint=gone)


# On the slope of the red thread ------------------------------------------------------------------------------------------------
def knot(a, at, right, up, size, key, mat="StakeThread", r=0.0045):
    """The knot that both have, the stone and the shoulder of the armour: two loops, two ends, and a third turn round the middle."""
    at, right, up = np.asarray(at, float), unit(right), unit(up)
    out = np.cross(right, up)
    to = lambda x, y, z: at + size * (np.multiply.outer(x, right) + np.multiply.outer(y, up) + np.multiply.outer(z, out))
    t = np.linspace(0, 1, 15)
    for s in (-1, 1):
        rope(a, to(s * 0.55 * np.sin(math.pi * t), 0.30 * np.sin(FULL * t) * 1.0 + 0.10 * np.sin(math.pi * t), 0.12 + 0.05 * np.sin(math.pi * t)), r, (key, "loop", s), mat)
        g = rng(a.name, key, s)
        rope(a, to(s * (0.04 + 0.30 * t + 0.10 * np.sin(4 * t)), -0.95 * t, 0.10 + 0.03 * np.sin(5 * t + s)), r * 0.95, (key, "end", s), mat)
        tail = to(np.array([s * 0.34 - s * 0.075]), np.array([-0.95]), np.array([0.10]))[0]
        blades(a, np.tile(tail, (9, 1)), -up + g.normal(0, 0.25, (9, 3)), g.uniform(0.02, 0.05, 9), r * 0.7, mat, (key, "fray", s), 0.2, tone=0.5)
    q = np.linspace(0, 2.6 * FULL, 40)
    rope(a, to(0.10 * np.cos(q), 0.03 * q / FULL - 0.04 + 0.02 * np.sin(q), 0.12 + 0.10 * np.sin(q)), r, (key, "middle"), mat, smooth=False)


def thread_stone(a):
    """A stone as tall as a child that was set upright at the foot of the slope, and round it seven turns of red thread, new, with the knot to the front (-Y)."""
    crisp(a, 34)
    from room_kit_lime import block
    block(a, (0, 0, 0.30), (0.46, 0.36, 0.98), "StoneMossy", "stone", 14, 0.10, 15, 0.030, matrix=turned(0.1, 0.05, -0.04), tone=0.42)
    a.weather_moss(0.55, 2.2)
    V = np.concatenate(a.V)
    for k in range(7):
        z = 0.44 + 0.020 * k + 0.006 * math.sin(3.1 * k)
        t = np.linspace(0, FULL, 49)[:-1]
        way = np.stack([np.cos(t), np.sin(t)], -1)
        near = V[np.abs(V[:, 2] - z) < 0.045]
        ring = np.array([((near[:, :2] @ w)).max() for w in way])                     # tight as a cord: over the hollows it runs straight
        P = np.stack([ring * way[:, 0], ring * way[:, 1], z + 0.010 * np.sin(t + k) + 0.02 * np.cos(t)], -1)
        hull = np.array([((P[:, :2] @ w)).max() for w in way])
        P[:, :2] = P[:, :2] * 0.5 + (way * hull[:, None]) * 0.5
        rope(a, np.r_[P, P[:1]], 0.0052, ("turn", k), "StakeThread", smooth=False)
    front = V[(np.abs(V[:, 0]) < 0.05) & (np.abs(V[:, 2] - 0.50) < 0.06)][:, 1].min()
    knot(a, (0.02, front - 0.010, 0.50), (1, 0, 0), (0, 0, 1), 0.17, "knot")
    t = np.linspace(0, 1, 12)                                # one long end lies in the grass and moves in every wind
    rope(a, np.stack([0.06 + 0.42 * t + 0.03 * np.sin(9 * t), front - 0.02 - 0.12 * t - 0.03 * np.sin(6 * t), 0.36 * (1 - t) ** 2 + 0.02], -1), 0.0048, "long", "StakeThread")
    a.ground_dirt(0.16, 0.6)
    a.ucx_hull(V[:: max(1, len(V) // 50)])


def shoulder_guard(a):
    """Half of an old shoulder guard: red lacquer, rows of small plates laced with red cord, torn across. The knot of its cord is the one on the stone. Lies on its back, top to +Y."""
    crisp(a, 40)
    g = rng(a.name)
    tear = lambda x, k: x < 0.105 - 0.048 * k + 0.016 * math.sin(2.7 * k)
    for k in range(5):
        y0 = 0.17 - 0.066 * k
        cells = [i for i in range(16) if tear(-0.15 + 0.0195 * i, k)]
        for i in cells:
            x = -0.15 + 0.0195 * i
            u, v = np.meshgrid(np.linspace(0, 1, 4), np.linspace(0, 1, 4), indexing="ij")
            bow = 0.055 * (1 - ((x + 0.0195 * u) / 0.17) ** 2)
            P = np.stack([x + 0.0180 * u, y0 - 0.060 * v + 0.004 * np.sin(math.pi * u), bow + 0.012 * v + 0.003 * np.sin(math.pi * u) + 0.0035 * (i % 2)], -1) + g.normal(0, 0.0006, 3)
            bad = g.random() < 0.22 or (i >= len(cells) - 1)
            slab(a, P, 0.0024, np.stack([P[..., 0], P[..., 1]], -1) / 0.7, "IronRust" if bad else "LacquerRed", tone=g.uniform(0.35, 0.8), dirt=g.uniform(0.15, 0.55))
        if k < 4:
            for i in cells[::2]:
                x = -0.141 + 0.0195 * i
                if g.random() < 0.15:
                    continue
                bow = 0.055 * (1 - (x / 0.17) ** 2)
                rope(a, [(x, y0 - 0.040, bow + 0.014), (x + 0.003, y0 - 0.058, bow + 0.021), (x, y0 - 0.082, bow + 0.012)], 0.0030, ("lace", k, i), "LaceMadder", smooth=False, tone=g.uniform(0.3, 0.8), dirt=0.25)
    bar = np.stack([np.linspace(-0.155, 0.115, 10), np.full(10, 0.182), 0.055 * (1 - (np.linspace(-0.155, 0.115, 10) / 0.17) ** 2) + 0.004], -1)
    tube(a, bar, 0.0075, "IronRust", "bar", 7)
    knot(a, (-0.02, 0.200, 0.064), (1, 0, 0), (0, 0.94, 0.35), 0.11, "knot", "LaceMadder", 0.0042)
    for k in range(6):                                       # plates that have come off
        r, t = g.uniform(0.10, 0.26), g.uniform(-1.4, 0.7)
        P = np.array([[(u * 0.018, v * 0.055, 0.004 + 0.002 * u) for v in (0, 1)] for u in (0, 1)]) @ turned(g.uniform(0, 6)).T + [0.10 + r * math.cos(t), -0.02 + r * math.sin(t), 0.0]
        slab(a, P, 0.0024, P[..., :2] / 0.7, "IronRust" if k % 2 else "LacquerRed", tone=0.5, dirt=0.5)


def rusted(a):
    """What is under the grass there: a spearhead rusted through, half in the ground, and a wooden clog that has rotted for ten years."""
    crisp(a, 40)
    way = np.array([0.97, 0.10, 0.17])
    s = np.linspace(0, 1, 13)
    g = rng(a.name)
    for side in (-1, 1):                                     # the blade, three-edged, eaten at its rims
        half = 0.017 * np.minimum(1.0, 2.2 * (1.02 - s)) * (1 + 0.28 * noise(np.stack([s * 9, 0 * s, 0 * s + side], -1), 2.0, 4))
        mid = np.array([0.0, 0, 0.015])[None] + s[:, None] * way * 0.25
        P = np.stack([mid + np.array([0, -1.0, 0]) * half[:, None], mid + np.array([0, 0, side * 0.0065]) * (1.05 - s)[:, None], mid + np.array([0, 1.0, 0]) * half[:, None]], 1)
        facing(a, P, (0, 0, side), "IronRust", tone=0.45)
    tube(a, [way * -0.09 + [0, 0, 0.012], [0, 0, 0.015]], [0.0085, 0.0075], "IronRust", "tang", 8)
    hata_mesh.log(a, (-0.42, -0.05, -0.02), (-0.075, -0.008, 0.008), 0.014, 0.012, "StakeOld", "shaft", bow=0.02)
    broken_end(a, (-0.42, -0.05, -0.02), (-1, -0.1, 0.02), (0, 1, 0), 0.022, 0.022, "torn", cells=(3, 3), slant=0.03, jag=0.02, slivers=2, reach=(0.02, 0.05), mat="StakeOld")
    before = len(a.V)                                        # the clog, tipped on its side
    u, v = np.meshgrid(np.linspace(-1, 1, 13), np.linspace(-1, 1, 6), indexing="ij")
    wide = 0.044 * np.clip(1 - np.abs(u) ** 6, 0.25, 1) ** 0.5
    P = np.stack([u * 0.115, v * wide, 0.052 + 0.003 * noise(np.stack([u * 3, v * 2, 0 * u], -1), 2.0, 7)], -1)
    keep = P[..., 0] < 0.092 + 0.02 * np.sin(v * 5)          # its toe has gone
    P[..., 0] = np.where(keep, P[..., 0], 0.092 + 0.014 * np.sin(v * 7))
    slab(a, P, 0.020, grain_uv("StakeOld", P[..., 0], P[..., 1], (a.name, "sole")), "StakeOld", tone=0.35, moss=0.6)
    for x in (-0.045, 0.045):
        beam(a, (x, -0.040, 0.022), (x + 0.004, 0.036, 0.024), 0.018, 0.046, "StakeOld", ("tooth", x), bevel=0.006, wear=0.005, bow=0.01, seg=0.03, tone=0.3)
    for x, y in ((0.066, 0.0), (-0.030, 0.026), (-0.030, -0.026)):
        t = np.linspace(0, FULL, 9)[:-1]
        a.add(np.stack([x + 0.0052 * np.cos(t), y + 0.0052 * np.sin(t), 0 * t + 0.0655], -1), [tuple(range(8))], np.zeros((8, 2)), "WoodCharred", tone=0.02)
    moved(a, before, turned(0.8, 0.12, 0.42), (0.10, -0.42, -0.012))
    for V, mask in zip(a.V[before:], a.mask[before:]):
        mask[:, 0] = np.maximum(mask[:, 0], 0.45)


# The place of execution ----------------------------------------------------------------------------------------------------------
def tag(a, x, y, number, key, fresh=False, tall=0.98):
    """A numbered tag: a board on a stake, brush writing. No name is on it."""
    g = rng(a.name, key)
    before = len(a.V)
    mat = "StakeWhite" if fresh else "WoodPale"
    h, w = 0.40, 0.125
    beam(a, (0, 0.012, -0.30), (0, 0.012, tall - 0.06), 0.045, 0.034, "StakeWhite" if fresh else "StakeOld", (key, "post"), up=(0, 1, 0), bevel=0.006, wear=0.004, bow=0.006, seg=0.12, tone=0.5)
    P0, P1 = np.array([0, -0.014, tall - h]), np.array([0, -0.014, tall])          # the board, its head cut like a roof
    beam(a, P0, P1, w, 0.018, mat, (key, "board"), up=(0, 1, 0), bevel=0.004, wear=0.0014, bow=0.0, seg=0.08, tone=g.uniform(0.45, 0.75) if not fresh else 0.7)
    for s in (-1, 1):
        beam(a, (s * w * 0.52, -0.016, tall - 0.006), (0, -0.016, tall + 0.036), 0.030, 0.016, mat, (key, "roof", s), up=(0, 0, 1), bevel=0.003, wear=0.001, bow=0.0, seg=0.05, tone=0.45)
    signs = {20: ["2", "10"], 18: ["10", "8"], 19: ["10", "9"], 21: ["2", "10", "1"], 22: ["2", "10", "2"], 23: ["2", "10", "3"], 24: ["2", "10", "4"], 25: ["2", "10", "5"]}[number]
    size = 0.098 if len(signs) == 3 else 0.108
    for k, sign in enumerate(signs):
        ink(a, (g.uniform(-.004, .004), -0.0236, tall - 0.035 - size * 0.60 - k * size * 1.16), (1, 0, 0), (0, 0, 1), SIGNS[sign], size, (key, k), 1.05)
    for z in (tall - 0.03, tall - h + 0.03):
        rock(a, (0, -0.024, z), (0.010, 0.006, 0.010), "IronForged", (key, "nail", z), (3, 2, 2), cuts=4, tone=0.4)
    M = turned(g.uniform(-0.09, 0.09), g.uniform(-0.05, 0.05) * (0.2 if fresh else 1), g.uniform(-0.05, 0.04) * (0.2 if fresh else 1))
    moved(a, before, M, (x, y, 0))
    a.ucx_box((x, y, tall / 2), (0.12, 0.08, tall))


def tag_row(numbers, spread):
    def make(a):
        crisp(a, 34)
        g = rng(a.name, "row")
        for k, number in enumerate(numbers):
            tag(a, spread * (k - (len(numbers) - 1) / 2), g.uniform(-0.05, 0.05), number, ("tag", number), fresh=number == 25, tall=g.uniform(0.94, 1.02))
        a.ground_dirt(0.18, 0.7)
    make.__doc__ = "The wooden tags %d to %d, one for each grave. There are numbers on them and no names." % (numbers[0], numbers[-1])
    return make


def yarai(a):
    """Four metres of the fence round a place that is not to be entered, along +X: bamboo laid crosswise, two rails, straw rope. One sees through it, nobody climbs it. 2.2 m."""
    g = rng(a.name)
    lean, first = 0.92, []
    for layer, s in ((0, 1), (1, -1)):
        for k in range(15):
            x = -0.30 + 0.30 * k + g.uniform(-.015, .015) + (0.05 if layer else 0)
            top = g.uniform(2.10, 2.34)
            p, q = np.array([x - s * lean / 2 * 1.06, 0.022 * (1 if layer else -1), -0.12]), np.array([x + s * lean / 2, 0.022 * (1 if layer else -1), top])
            t0, t1 = 0.0, 1.0                                # what would stand out over the ends of the module is cut there
            for edge, sign in ((-0.04, 1), (4.04, -1)):
                for end in (0, 1):
                    v = p[0] if end == 0 else q[0]
                    if (v - edge) * sign < 0:
                        c = (edge - p[0]) / (q[0] - p[0])
                        t0, t1 = (max(t0, c), t1) if end == 0 else (t0, min(t1, c))
            if t1 - t0 < 0.18:
                continue
            if layer == 0:
                first.append((p, q))
            bamboo(a, p + (q - p) * t0, p + (q - p) * t1, 0.0185, 0.0165, ("culm", layer, k), node=0.24, bow=0.004, mat="TownBamboo", sides=(8, 6, 4))
    for z in (0.62, 1.52):
        for y in (-0.052, 0.052):
            bamboo(a, (-0.06, y, z), (4.06, y, z), 0.0205, 0.0205, ("rail", z, y), node=0.27, bow=0.0, mat="TownBamboo", sides=(9, 6, 4))
        for k, (p, q) in enumerate(first):                   # where a pole crosses the rails: straw rope twice this way and twice the other, drawn tight over both rails
            x = p[0] + (q[0] - p[0]) * (z - p[2]) / (q[2] - p[2])
            if 0.06 < x < 3.94:
                r, h, y = 0.0050, 0.0205 + 0.0040, 0.052 + 0.0205 + 0.0040
                for way in (-1, 1):
                    for n in (-0.5, 0.5):
                        s, c = way * 0.024, x + n * 0.0105 + g.normal(0, 0.0012)
                        P = [(c - s, -0.052, z - h), (c - s * 0.7, -y + 0.006, z - h * 0.72), (c, -y, z), (c + s * 0.7, -y + 0.006, z + h * 0.72), (c + s, -0.052, z + h), (c + s, 0.052, z + h),
                             (c + s * 0.7, y - 0.006, z + h * 0.72), (c, y, z), (c - s * 0.7, y - 0.006, z - h * 0.72), (c - s, 0.052, z - h), (c - s, -0.052, z - h)]
                        tube(a, P, r, "Rope", ("tie", z, k, way, n), 5, caps=(False, False), uv_rope=True)
                if k % 3 == 0:                               # an end that was not cut
                    t = g.uniform(0.05, 0.11)
                    tube(a, [(x + 0.012, -y, z - 0.012), (x + 0.020, -y - 0.012, z - 0.030 - t * 0.4), (x + 0.016 + g.uniform(-.01, .01), -y - 0.006, z - 0.030 - t)], [r, r, r * 0.6], "Rope", ("end", z, k), 5, uv_rope=True)
    a.ground_dirt(0.35, 0.8)
    a.ucx_box((2.0, 0, 1.1), (4.0, 0.16, 2.2))


def notice_board(a):
    """A notice on two posts under a small roof: what was done and what happens to those who do it. The writing spells nothing. 2.3 m, front to -Y."""
    from room_kit_village import _strokes
    crisp(a, 34)
    for s in (-1, 1):
        beam(a, (s * 0.70, 0, -0.35), (s * 0.70, 0, 2.20), 0.095, 0.095, "StakeOld", ("post", s), up=(0, 1, 0), bevel=0.010, wear=0.004, seg=0.12, tone=0.45)
        a.ucx_box((s * 0.70, 0, 1.1), (0.10, 0.10, 2.2))
    for k in range(3):
        beam(a, (-0.64, -0.01, 1.09 + 0.235 * k), (0.64, -0.01, 1.09 + 0.235 * k), 0.022, 0.232, "WoodPale", ("board", k), bevel=0.003, wear=0.0014, bow=0.0, seg=0.2, tone=0.55 + 0.05 * k)
    beam(a, (-0.76, 0, 0.93), (0.76, 0, 0.93), 0.06, 0.06, "StakeOld", "rail", bevel=0.008, wear=0.003, seg=0.2, tone=0.45)
    for c in range(9):
        x = 0.54 - 0.135 * c
        for r in range(7 if c not in (0, 8) else 4):
            _strokes(a, (x, -0.0215, 1.59 - 0.082 * r - (0.10 if c == 8 else 0)), (1, 0, 0), (0, 0, 1), (0, -1, 0), (c, r), 5, 0.072, "RoomWorksInk", 0.0008)
    for s in (-1, 1):                                        # the roof
        for k in range(8):
            x = -0.84 + 0.24 * k
            beam(a, (x, -0.02 * s, 2.245), (x, s * 0.36, 2.075), 0.236, 0.016, "StakeOld", ("roof", s, k), up=(0, 0, 1), bevel=0.003, wear=0.003, bow=0.004, seg=0.12, tone=0.3 + 0.03 * (k % 4))
    beam(a, (-0.98, 0, 2.262), (0.98, 0, 2.262), 0.075, 0.045, "StakeOld", "ridge", bevel=0.008, wear=0.003, seg=0.2, tone=0.4)
    a.ground_dirt(0.25, 0.8)
    a.ucx_box((0, 0, 1.3), (1.5, 0.10, 0.95))


def earth_block(a):
    """The place itself: a low square bank of beaten sand between four boards, a straw mat, and two short posts with rope. Swept clean. 2.2 x 2.2 m, 0.22 m high; one kneels with the face to -Y."""
    crisp(a, 34)
    n = 25
    u, v = np.meshgrid(np.linspace(-1, 1, n), np.linspace(-1, 1, n), indexing="ij")
    edge = np.maximum(np.abs(u), np.abs(v))
    P = np.stack([u * 1.02, v * 1.02, 0.205 - 0.05 * smoothstep(0.80, 1.0, edge)], -1)
    P[..., 2] += 0.010 * fbm(P, 2.2, 3, 4)
    P[..., 2] += 0.0045 * np.sin(P[..., 0] * 62 + 1.5 * np.sin(P[..., 1] * 2)) * smoothstep(0.92, 0.7, edge)            # the marks of the broom
    facing(a, P, (0, 0, 1), "KeepSand", tone=0.5 + 0.2 * fbm(P, 1.5, 2, 8), uv=P[..., :2] / 1.1)
    for k, (p, q) in enumerate((((-1.10, -1.06), (1.10, -1.06)), ((1.06, -1.10), (1.06, 1.10)), ((1.10, 1.06), (-1.10, 1.06)), ((-1.06, 1.10), (-1.06, -1.10)))):
        beam(a, (*p, 0.085), (*q, 0.085), 0.045, 0.26, "StakeOld", ("kerb", k), bevel=0.008, wear=0.004, seg=0.15, tone=0.4)
    for s in (-1, 1):
        for y in (-0.98, 0.98):
            beam(a, (s * 1.12, y, -0.25), (s * 1.12, y, 0.30), 0.07, 0.07, "StakeOld", ("peg", s, y), up=(0, 1, 0), bevel=0.01, wear=0.004, seg=0.1, tone=0.35)
    g = rng(a.name, "mat")                                   # the mat, frayed at both ends
    x, y = np.linspace(-0.40, 0.40, 41), np.linspace(-0.62, 0.38, 27)
    X, Y = np.meshgrid(x, y, indexing="ij")
    M = np.stack([X, Y, 0.224 + 0.004 * np.abs(np.sin(X * 78)) + 0.006 * fbm(np.stack([X, Y, 0 * X], -1), 3.0, 2, 6)], -1)
    slab(a, M, 0.012, np.stack([X / 0.9, Y / 0.9], -1), "StrawWet", tone=0.55, dirt=0.25)
    for s, end in ((-1, -0.62), (1, 0.38)):
        c = 130
        blades(a, np.stack([g.uniform(-0.40, 0.40, c), np.full(c, end), np.full(c, 0.225)], -1), np.stack([g.normal(0, 0.25, c), np.full(c, float(s)), g.normal(0, 0.12, c)], -1), g.uniform(0.02, 0.09, c), 0.005, "StrawWet", ("fray", s), 0.15)
    for s in (-1, 1):                                        # what he is tied to
        beam(a, (s * 0.55, 0.62, 0.0), (s * 0.55, 0.62, 0.86), 0.085, 0.085, "StakeOld", ("post", s), up=(0, 1, 0), bevel=0.012, wear=0.004, seg=0.1, tone=0.35)
        lashing(a, (s * 0.55, 0.62, 0.66), (0, 0, 1), 0.060, 5, 0.008, ("rope", s))
        a.ucx_box((s * 0.55, 0.62, 0.43), (0.10, 0.10, 0.86))
    rope(a, [(0.55, 0.56, 0.66), (0.46, 0.48, 0.42), (0.30, 0.40, 0.26), (0.12, 0.46, 0.245), (-0.02, 0.40, 0.245)], 0.0085, "loose")
    a.ground_dirt(0.10, 0.6)
    a.ucx_box((0, 0, 0.10), (2.2, 2.2, 0.21))


def bare_shelf(a):
    """A board on two posts at the height of a face, two iron spikes through it. Nothing is on it today. Along X, front to -Y."""
    crisp(a, 34)
    for s in (-1, 1):
        beam(a, (s * 0.78, 0, -0.35), (s * 0.78, 0, 1.24), 0.11, 0.11, "StakeOld", ("post", s), up=(0, 1, 0), bevel=0.012, wear=0.005, seg=0.12, tone=0.4)
        a.ucx_box((s * 0.78, 0, 0.62), (0.12, 0.12, 1.24))
    beam(a, (-1.02, 0, 1.275), (1.02, 0, 1.275), 0.30, 0.060, "StakeOld", "board", bevel=0.010, wear=0.005, bow=0.004, seg=0.12, tone=0.55)
    beam(a, (-0.90, 0, 0.50), (0.90, 0, 0.50), 0.055, 0.085, "StakeOld", "tie", bevel=0.010, wear=0.004, seg=0.15, tone=0.4)
    for x in (-0.36, 0.38):
        tube(a, [(x, 0, 1.24), (x + 0.004, 0, 1.36), (x + 0.010, 0.004, 1.46)], [0.0075, 0.0065, 0.0010], "IronRust", ("spike", x), 7)
        t = np.linspace(0, FULL, 25)[:-1]                    # the wood round them is dark
        a.add(np.r_[[[x, 0, 1.3062]], np.stack([x + (0.10 + 0.03 * np.sin(3 * t + x)) * np.cos(t), (0.085 + 0.02 * np.sin(2 * t)) * np.sin(t), 0 * t + 1.3061], -1)], [(0, k + 1, (k + 1) % 24 + 1) for k in range(24)], np.zeros((72, 2)) + 0.3, "WoodCharred", tone=0.25)
    a.ground_dirt(0.25, 0.8)
    a.ucx_box((0, 0, 1.27), (2.04, 0.30, 0.07))


# The ledger house ----------------------------------------------------------------------------------------------------------------
def paper_window(hole):
    def make(a):
        """A window of oiled paper in a wall of boards, two metres: a module like those of the keep, sill at 0.86 m. The paper is pasted on the outside and the lattice looks into the
        room, as such windows are made, so from the yard one sees the bars only as shadows. The paper lets the light of a lamp through, and with it the shadow of whoever
        sits between; one has a hole at the lower corner on the right, a hand wide, in one square of the lattice: the bars behind it are whole."""
        crisp(a, 32)
        z0, z1, x0, x1 = 0.86, 2.02, 0.16, 1.84
        for k in range(3):
            h = (z0 - 0.05 - 0.09) / 3
            beam(a, (0.10, 0, 0.09 + h * (k + 0.5)), (1.90, 0, 0.09 + h * (k + 0.5)), 0.030, h - 0.003, "KeepBoard", ("low", k), bevel=0.004, wear=0.0022, bow=0.0, seg=0.5, tone=rng(a.name, k).uniform(0.34, 0.7))
        for k in range(2):
            h = (LINTEL + 0.02 - z1 - 0.05) / 2
            beam(a, (0.10, 0, z1 + 0.05 + h * (k + 0.5)), (1.90, 0, z1 + 0.05 + h * (k + 0.5)), 0.030, h - 0.003, "KeepBoard", ("high", k), bevel=0.004, wear=0.0022, bow=0.0, seg=0.5, tone=0.4)
        beam(a, (0.11, 0, 0.02), (1.89, 0, 0.02), 0.13, 0.16, "KeepWood", "sill", bevel=0.010, wear=0.003, bow=0.0, seg=0.4, tone=0.42)
        for z in (z0 - 0.005, z1 + 0.005):
            beam(a, (x0 - 0.05, 0, z), (x1 + 0.05, 0, z), 0.15, 0.075, "KeepWood", ("frame", z), bevel=0.007, wear=0.002, bow=0.0, seg=0.4, tone=0.45)
        for x in (x0 - 0.02, 1.0, x1 + 0.02):
            beam(a, (x, 0, z0 + 0.03), (x, 0, z1 - 0.03), 0.060 if x != 1.0 else 0.050, 0.11, "KeepWood", ("stile", x), up=(0, 1, 0), bevel=0.006, wear=0.002, bow=0.0, seg=0.4, tone=0.45)
        step = (z1 - z0 - 0.06) / 6
        torn = (1.025 + (x1 - 1.025) * 3.5 / 4 - 0.004, z0 + 0.03 + 1.5 * step) if hole else None          # the middle of the hole: the last square of the second row from below
        gap = lambda P: np.linalg.norm((P[..., [0, 2]] - torn) / [0.084, 0.074], axis=-1) * (1 + 0.16 * noise(P * [1, 0, 1], 23.0, 8)) if hole else np.full(P.shape[:-1], 9.0)
        xs = [x0 + (1.0 - 0.025 - x0) * k / 4 for k in range(1, 4)] + [1.025 + (x1 - 1.025) * k / 4 for k in range(1, 4)]
        zs = [z0 + 0.03 + step * k for k in range(1, 6)]
        for n, x in enumerate(xs):
            beam(a, (x, 0.0125, z0 + 0.03), (x, 0.0125, z1 - 0.03), 0.013, 0.020, "KeepBox", ("bar", n), up=(0, 1, 0), bevel=0.002, wear=0.0003, bow=0.0, seg=3.0, tone=0.42)
        for n, z in enumerate(zs):
            for s, (l, r) in enumerate(((x0 + 0.01, 0.975), (1.025, x1 - 0.01))):
                beam(a, (l, 0.0125, z), (r, 0.0125, z), 0.020, 0.013, "KeepBox", ("cross", n, s), bevel=0.002, wear=0.0003, bow=0.0, seg=3.0, tone=0.42)
        for s, (l, r) in enumerate(((x0 + 0.01, 0.975), (1.025, x1 - 0.01))):
            nx, nz = 60, 84
            u, v = np.meshgrid(np.linspace(l, r, nx + 1), np.linspace(z0 + 0.03, z1 - 0.03, nz + 1), indexing="ij")
            P = np.stack([u, 0 * u, v], -1)
            if hole and s == 1:                              # the rim follows the tear and not the squares of the net
                for _ in range(4):
                    near = gap(P)[..., None]
                    P[..., [0, 2]] = np.where((near < 1.0) & (near > 0.25), torn + (P[..., [0, 2]] - torn) / np.maximum(near, 0.25), P[..., [0, 2]])
            far = gap(P)
            P[..., 1] -= np.where(far < 1.35, 0.010 * np.clip(1.35 - far, 0, 1) * (1 + np.sin(u * 60)), 0.0)         # the paper has let go round the hole and curls outwards
            half = 0.02 + 0.49 * s
            uv = np.stack([half + 0.45 * (u - l) / (r - l), 0.02 + 0.96 * (v - z0) / (z1 - z0)], -1)
            q = (lambda C: gap(C) > 0.997) if s == 1 else None
            ribbon(a, P, "StakePaper", tone=0.55 + 0.08 * fbm(P, 3.0, 2, 3), uv=uv, keep=q)
        if hole:                                             # strips of paper that hang into it
            for k, t in enumerate((0.3, 1.2, 2.2, 3.6, 4.9)):
                c = np.array([torn[0] + 0.083 * math.cos(t), -0.006, torn[1] + 0.073 * math.sin(t)])
                w = np.array([math.sin(t), 0, -math.cos(t)]) * 0.017
                tip = c + np.array([-0.026 * math.cos(t), -0.018 - 0.006 * (k % 3), -0.022 * math.sin(t) - 0.010])
                ribbon(a, np.array([[c - w, c + w], [(c + tip) / 2 - w * 0.7, (c + tip) / 2 + w * 0.6], [tip - w * 0.1, tip + w * 0.1]]), "StakePaper", tone=0.5)
        soot(a, 0, 1.9, 3.2, 0.6)
        a.ground_dirt(0.18, 0.4)
        a.ucx_box((1.0, 0, LINTEL / 2), (1.80, 0.10, LINTEL))
    return make


def hit_post(a):
    """A post of the gallery that has stopped what was meant for him: three holes of balls with white wood in them, and two cuts of a sword. They are on its -Y and its -X side, from 0.9 to 1.6 m."""
    crisp(a, 2)
    adzed(a, (0, 0, -0.04), (0, 0, POST), 0.24, 0.24, "KeepWood", "post", up=(0, 1, 0), tone=0.60)
    soot(a, 0, 2.2, 3.8, 0.42)
    grease(a, 0, 1.20, 0.45, 0.62)
    g = rng(a.name, "hits")
    for k, (side, u, z, r) in enumerate((("y", 0.035, 1.34, 0.019), ("y", -0.055, 1.12, 0.021), ("x", 0.020, 1.47, 0.018))):
        right, out = (np.array([1.0, 0, 0]), np.array([0, -1.0, 0])) if side == "y" else (np.array([0, -1.0, 0]), np.array([-1.0, 0, 0]))
        c = out * 0.1235 + right * u + [0, 0, z]
        t = np.linspace(0, FULL, 21)[:-1]
        long = 1 + 1.5 * np.abs(np.sin(t)) ** 5 * g.uniform(0.6, 1.4, 20)                              # wood tears along the grain
        rings = [c + np.outer(np.cos(t) * r * f, right) + np.outer(np.sin(t) * r * f * (long if f > 1.5 else 1), [0, 0, 1.0]) + out * o for f, o in ((2.2, 0.0012), (1.35, 0.0050), (1.0, 0.0030))]
        P = np.stack(rings)
        P = np.concatenate([P, P[:, :1]], 1)
        ribbon(a, P, "StakeWhite", tone=0.62, flip=bool(np.cross(P[1, 0] - P[0, 0], P[0, 1] - P[0, 0]) @ out < 0))
        hole = rings[2] + out * 0.0004
        q = [tuple(range(20))]
        n = np.cross(hole[1] - hole[0], hole[5] - hole[0]) @ out
        a.add(hole, q if n > 0 else [q[0][::-1]], np.zeros((20, 2)) + 0.4, "WoodCharred", tone=0.02)
        c2 = 26                                              # splinters round it
        w = g.uniform(0, FULL, c2)
        root = c + np.outer(np.cos(w) * r * 1.5, right) + np.outer(np.sin(w) * r * 2.4, [0, 0, 1.0]) + out * 0.002
        blades(a, root, out * 0.7 + np.outer(np.cos(w) * 0.7, right) + np.outer(np.sin(w) * 1.6, [0, 0, 1.0]), g.uniform(0.010, 0.038, c2), 0.0045, "StakeWhite", ("splinter", k), 0.0, tone=0.6)
    for k, (z, slope, long) in enumerate(((1.02, 0.45, 0.17), (1.57, -0.30, 0.20))):                       # the cuts go round the corner of the post
        for side in (0, 1):
            right, out = ((np.array([1.0, 0, 0]), np.array([0, -1.0, 0])), (np.array([0, 1.0, 0]), np.array([-1.0, 0, 0])))[side]
            s = np.linspace(0, long * (1.0 if side == 0 else 0.55), 9)
            mid = out * 0.1250 + np.outer(-0.12 + s, right) if side == 0 else out * 0.1250 + np.outer(-0.12 + s, right)
            zed = z + slope * (s if side == 0 else -s)
            mid = mid + np.outer(zed, [0, 0, 1.0])
            wide = 0.0075 * (1 - (s / s[-1]) ** 2) ** 0.6 + 0.0004
            for f0, f1, mat, tone in ((-2.4, -0.45, "StakeWhite", 0.6), (-0.45, 0.45, "WoodCharred", 0.05), (0.45, 1.6, "StakeWhite", 0.45)):
                P = np.stack([mid + np.outer(wide * f0, [0, 0, 1.0]), mid + np.outer(wide * f1, [0, 0, 1.0])], 1)
                facing(a, P, out, mat, tone=tone)
    a.ucx_box((0, 0, POST / 2), (0.24, 0.24, POST))


def two_bowls(a):
    """Two rice bowls turned upside down side by side, as at home, and the corner of a sheet under them."""
    crisp(a, 40)
    _bowl(a, (-0.065, 0.0, 0.0015), 0, True, "LacquerBlack")
    _bowl(a, (0.070, 0.012, 0.0015), 1, True, "LacquerBlack", 0.055)


def raked_sand(a):
    """4 x 4 m of the white court as the rake left it, straight along X; tiles join on all sides, for the lines and the waves in them are the same at both ends."""
    crisp(a, 34)
    x, y = np.linspace(-2, 2, 41), np.linspace(-2, 2, 241)
    X, Y = np.meshgrid(x, y, indexing="ij")
    way = lambda v: v * math.pi / 2
    wave = 0.010 * np.sin(way(X) + 1.0) * np.cos(way(Y)) + 0.006 * np.sin(2 * way(X) + 2.2)
    ridge = 0.5 + 0.5 * np.cos((Y + wave) * FULL * 8.0)      # eight teeth to the metre
    worn = 0.62 + 0.38 * np.sin(way(X) + 0.6) * np.sin(way(Y) + 1.9)
    P = np.stack([X, Y, 0.004 + 0.017 * ridge ** 0.8 * worn], -1)
    facing(a, P, (0, 0, 1), "KeepSand", tone=0.42 + 0.22 * ridge, uv=P[..., :2] / 1.0)


def old_cedar(a):
    """The cedar at the shrine, as old as the village was: a trunk of a metre and a half with a crown that begins at three and a half. Its leaves are as large as those of every other cedar;
    a small tree made larger shows them as pieces of cut paper. The rope of the village kit fits it at 1.75 m with a scale of 0.92, 6 cm to +X."""
    from assets_environment import _cedar
    _cedar(21.0, 0.17, 5.0, 0.80, 0.80, lean=0.012, gaps=0.22, stubs=12, whorls=64, clump=0.62)(a)


KIT = {
    "SM_RoomStakeTree_A": (old_cedar, "trunk centre on the ground, 21 m"),
    "SM_RoomStakeOld_A": (old(1.28, 0.120, (0.30, 1.02), (0.03, 0.02), "roof", "a"), "centre on the ground, the planed side to -Y"),
    "SM_RoomStakeOld_B": (old(1.04, 0.135, (0.22, 0.82), (-0.08, 0.05), "worn", "b"), "as A, shorter"),
    "SM_RoomStakeOld_C": (old(1.52, 0.105, (0.40, 1.24), (0.06, -0.05), "roof", "c"), "as A, taller"),
    "SM_RoomStakeWhite_A": (white, "centre on the ground, the planed side to -Y, the notch points to +X"),
    "SM_RoomStakeShavings_A": (shavings, "foot of the stake, thickest to -Y"),
    **{"SM_RoomStake%s_A" % name.capitalize(): (with_thing(name), "centre on the ground, the thing hangs on its -Y side") for name in THINGS},
    "SM_RoomStakeNamed_A": (named, "centre on the ground, the writing to -Y"),
    "SM_RoomStakeThread_A": (thread_stone, "centre on the ground, the knot to -Y"),
    "SM_RoomStakeSode_A": (shoulder_guard, "centre on the ground, its upper edge to +Y"),
    "SM_RoomStakeRust_A": (rusted, "spearhead on the ground, the clog 0.4 m to -Y"),
    "SM_RoomStakeTags_A": (tag_row((18, 19, 20, 21, 22, 23, 24), 1.30), "middle of the row on the ground, along X in the order of their numbers, writing to -Y"),
    "SM_RoomStakeTags_B": (tag_row((25,), 1.30), "centre on the ground, writing to -Y"),
    "SM_RoomStakeYarai_A": (yarai, "left end on the ground, 4 m along +X"),
    "SM_RoomStakeBoard_A": (notice_board, "centre on the ground, writing to -Y"),
    "SM_RoomStakeBank_A": (earth_block, "centre on the ground, open to -Y"),
    "SM_RoomStakeShelf_A": (bare_shelf, "centre on the ground, along X"),
    "SM_RoomStakeWindow_A": (paper_window(False), "middle of the left post on the floor, 2 m along +X, the paper to -Y, the lattice to +Y, into the room"),
    "SM_RoomStakeWindow_B": (paper_window(True), "as A, with the hole at the lower corner on the right"),
    "SM_RoomStakePost_A": (hit_post, "centre on the floor, 3.6 m high, hit on its -Y and -X side"),
    "SM_RoomStakeSand_A": (raked_sand, "centre on the ground, 4 x 4 m, raked along X, no collision"),
    "SM_RoomStakeBowls_A": (two_bowls, "between the two on the board they stand on"),
}
