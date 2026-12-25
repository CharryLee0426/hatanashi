"""Faces: shapes that MakeHuman has no key for, what age and weather leave on the skin, and how lids and mouth move.

The vertices of MakeHuman's base mesh keep their numbers whoever they belong to, so the corners of eyes and mouth are named by
number here (LEFT, MIDDLE), and every wrinkle starts where this person's eye or nose really ends. All measures are metres at the
place of the player's head (HeadFit in build_character.py).

weather() paints wrinkles, sunburn, spots and pores into the baked maps of the head. It works on pixels, not on the shader nodes of
bake_skin(): a wrinkle is a line on the face with a depth, a width and a swelling on one side of it.

moves() finds how far every point of the face travels when the lids close and when the mouth opens. The skeleton has no bones in the
face, and Nanite knows no shape keys, so these ways travel with the mesh as coordinates (pack_masks() in build_character.py) and the
skin material moves the points (FACE in Tools/Editor/people_assets.py).
"""
import functools
import gzip
import math
from pathlib import Path

import numpy as np
from mathutils import Vector

from hata_mesh import noise, rng, smoothstep, unit

MPFB = Path(__file__).resolve().parents[2] / "SourceArt" / "_cache" / "blender_user" / "extensions" / "user_default" / "mpfb" / "data"
LEFT = dict(inner=6848, outer=6806, upper=6785, lower=6828, wing=7057, wing_top=7052, corner=7129)
MIDDLE = dict(lip_top=455, slit=523, lip_low=495, lip_end=492)
# Edge of the upper lid and the points of the lower one that it meets, from the nose outwards.
LIDS = ((6844, 6837), (6841, 6834), (6838, 6831), (6785, 6828), (6784, 6825), (6790, 6820), (6793, 6817), (6796, 6814))
TALKING = 0.16          # share of MakeHuman's wide open mouth that a talking mouth reaches


@functools.cache
def mirror():
    """The number of the same point on the other side of the face."""
    out = np.arange(13380)
    for line in (MPFB / "mesh_metadata" / "hm08.mirror").read_text().splitlines():
        a, b, *_ = line.split()
        if int(a) < 13380 and int(b) < 13380:
            out[int(a)], out[int(b)] = int(b), int(a)
    return out


def target(name):
    """Ways of a MakeHuman shape key as (numbers, metres), in Blender's axes."""
    ids, ways = [], []
    with gzip.open(MPFB / "targets" / f"{name}.target.gz", "rt") as file:
        for line in file:
            part = line.split()
            if len(part) == 4 and part[0].isdigit() and int(part[0]) < 13380:
                ids.append(int(part[0]))
                ways.append((float(part[1]) * 0.1, -float(part[3]) * 0.1, float(part[2]) * 0.1))
    return np.array(ids), np.array(ways)


class Marks:
    """Where this person's eyes, nose and mouth are."""

    def __init__(self, V):
        self.V = V
        self.z = float((V[LEFT["inner"], 2] + V[mirror()[LEFT["inner"]], 2] + V[LEFT["outer"], 2] + V[mirror()[LEFT["outer"]], 2]) / 4)
        middle = np.nonzero((np.abs(V[:, 0]) < 0.004) & (V[:, 2] > self.z - 0.065) & (V[:, 2] < self.z - 0.012))[0]
        self.tip = V[middle[V[middle, 1].argmin()]]
        low = np.nonzero((np.abs(V[:, 0]) < 0.004) & (V[:, 2] < V[MIDDLE["lip_end"], 2] - 0.010) & (V[:, 2] > V[MIDDLE["lip_end"], 2] - 0.045))[0]
        self.chin = V[low[V[low, 1].argmin()]]

    def __call__(self, name, side=1):
        if name in MIDDLE:
            return self.V[MIDDLE[name]]
        return self.V[LEFT[name] if side > 0 else mirror()[LEFT[name]]]


# Shape ---------------------------------------------------------------------------------------------------------------------
def fields(marks, shape):
    """The person's own forms as soft pushes: (centre, radii, way)."""
    z = marks.z
    both = []
    corner, wing = marks("corner"), marks("wing")
    for name, s in shape.items():
        if name == "jowls":             # the cheek has sunk over the edge of the jaw
            both += [((corner[0] + 0.020, corner[1] + 0.024, corner[2] - 0.028), (0.015, 0.020, 0.014), (0.0050 * s, -0.0015 * s, -0.0060 * s))]
        elif name == "temples":
            both += [((0.064, -0.070, z + 0.034), (0.020, 0.028, 0.022), (-0.0055 * s, 0.0020 * s, 0))]
        elif name == "hollow":          # below the cheekbone
            both += [((0.052, -0.080, corner[2] + 0.012), (0.017, 0.028, 0.019), (-0.0065 * s, 0.0050 * s, 0))]
        elif name == "bones":           # the cheekbone itself
            both += [((0.054, -0.100, z - 0.024), (0.016, 0.022, 0.011), (0.0040 * s, -0.0035 * s, 0.0010 * s))]
        elif name == "brow":            # the ridge above the eyes
            both += [((0.026, -0.128, z + 0.0225), (0.024, 0.022, 0.0085), (0, -0.0052 * s, -0.0012 * s)), ((0.0, -0.132, z + 0.019), (0.012, 0.020, 0.0080), (0, -0.0020 * s, 0))]
        elif name == "bags":
            both += [((0.0305, -0.130, z - 0.0195), (0.0125, 0.014, 0.0058), (0, -0.0030 * s, -0.0010 * s))]
        elif name == "cheeks":          # full and round
            both += [((0.045, -0.100, z - 0.046), (0.020, 0.026, 0.020), (0.0060 * s, -0.0055 * s, -0.0010 * s))]
        elif name == "lines":           # the cheek hangs over the line from the nose to the mouth
            both += [((wing[0] + 0.0125, wing[1] + 0.004, wing[2] - 0.004), (0.0095, 0.016, 0.0115), (0.0010 * s, -0.0036 * s, -0.0012 * s)),
                     ((corner[0] + 0.0115, corner[1] + 0.003, corner[2] + 0.009), (0.0085, 0.016, 0.0100), (0.0014 * s, -0.0030 * s, -0.0010 * s))]
        elif name == "jaw":             # its corner below the ear
            both += [((0.062, -0.025, corner[2] - 0.010), (0.020, 0.030, 0.020), (0.0070 * s, 0, -0.0020 * s))]
        elif name == "teeth":           # stand forward under the lips
            both += [((0.0, corner[1] - 0.014, corner[2]), (0.026, 0.024, 0.014), (0, -0.0060 * s, 0))]
        elif name == "sunk":            # the mouth of somebody who has lost them
            both += [((0.0, corner[1] - 0.012, corner[2] + 0.002), (0.024, 0.022, 0.014), (0, 0.0065 * s, 0))]
        elif name == "crooked":         # a nose that was broken once: not mirrored
            yield (0.0, marks.tip[1] + 0.010, z - 0.012), (0.014, 0.024, 0.014), (0.0038 * s, 0, 0)
            yield (0.0, marks.tip[1], marks.tip[2]), (0.016, 0.020, 0.012), (-0.0016 * s, 0, 0)
        else:
            raise KeyError(name)
    for (x, y, h), r, (dx, dy, dz) in both:
        for side in (1, -1) if x else (1,):
            yield (side * x, y, h), r, (side * dx, dy, dz)


def sculpt(P, marks, shape):
    """The points P, pushed into this person's own forms. The same push takes lashes along."""
    out = np.array(P, float)
    if "thin" in shape:             # lips: both narrower, and drawn back over the teeth
        slit, corner = marks("slit"), marks("corner")
        x = np.abs(out[:, 0]) / abs(corner[0])
        off = out[:, 2] - (slit[2] + (corner[2] - slit[2]) * np.minimum(x, 1.2) ** 2)
        near = shape["thin"] * np.exp(-(off / 0.0105) ** 4 - (x / 1.05) ** 6) * (np.abs(out[:, 1] - slit[1]) < 0.030)
        out[:, 2] -= 0.42 * near * off
        out[:, 1] += 0.0022 * near
    for centre, radii, way in fields(marks, {k: v for k, v in shape.items() if k != "thin"}):
        far = (((P - centre) / radii) ** 2).sum(-1)
        out += np.exp(-far)[..., None] * way
    return out


# Movement ------------------------------------------------------------------------------------------------------------------
def moves(V, size, eyes):
    """Ways to closed lids and to a mouth that speaks, both (n, 3), at the size of the player's head. `eyes`: centre and radius of both balls."""
    lids, mouth = np.zeros_like(V), np.zeros_like(V)
    other = mirror()
    for side, name, (centre, radius) in ((1, "left", eyes[0]), (-1, "right", eyes[1])):
        ids, ways = target(f"expression/units/asian/eye-{name}-closure")
        ways = ways / size
        pairs = np.array([(a, b) if side > 0 else (other[a], other[b]) for a, b in LIDS])
        way_of = dict(zip(ids.tolist(), ways))
        # MakeHuman's key knows nothing of narrow or drooping eyes: every part of the edge stops where it meets the lower lid.
        share = np.array([(V[a, 2] - V[b, 2] + 0.0003) / max(1e-4, -way_of[a][2]) for a, b in pairs]).clip(0.0, 1.6)
        order = np.argsort(V[pairs[:, 0], 0])
        lids[ids] = ways * np.interp(V[ids, 0], V[pairs[order, 0], 0], share[order])[:, None]
        # The ball must not come through the closed lid.
        moved = np.nonzero(np.abs(lids[:, 2]) > 0.0002)[0]
        moved = moved[V[moved, 0] * side > 0]
        off = V[moved] + lids[moved] - centre
        far = np.linalg.norm(off, axis=1)
        need = np.maximum(radius * (1 + 0.11 * np.exp(-(np.hypot(off[:, 0], off[:, 2]) / (0.45 * radius)) ** 2)) + 0.0004 - far, 0)
        front = V[moved, 1] < V[LEFT["outer"] if side > 0 else other[LEFT["outer"]], 1] + 0.004
        lids[moved] += (off / far[:, None]) * np.where(front, np.minimum(need, 0.004), 0)[:, None]
    ids, ways = target("expression/units/asian/mouth-open")
    mouth[ids] = ways * TALKING / size
    return lids, mouth


def lash_moves(P, V, lids):
    """The upper lashes sit on the edge of the upper lid."""
    out = np.zeros_like(P)
    other = mirror()
    for side in (1, -1):
        edge = np.array([a if side > 0 else other[a] for a, _ in LIDS])
        edge = edge[np.argsort(V[edge, 0])]
        low = np.array([b if side > 0 else other[b] for _, b in LIDS])
        low = low[np.argsort(V[low, 0])]
        mine = P[:, 0] * side > 0
        x = P[mine, 0]
        up = P[mine, 2] > 0.5 * (np.interp(x, V[edge, 0], V[edge, 2]) + np.interp(x, V[low, 0], V[low, 2]))
        out[mine] = np.stack([np.interp(x, V[edge, 0], lids[edge, k]) for k in range(3)], -1) * up[:, None]
    return out


def beard_moves(P, V, mouth, marks):
    """A beard goes with the chin it hangs from, a moustache stays on the upper lip."""
    out = np.zeros_like(P)
    face = np.nonzero((np.abs(V[:, 0]) < 0.060) & (V[:, 2] > marks.chin[2] - 0.012) & (V[:, 2] < marks.z - 0.040) & (V[:, 1] < -0.060))[0]
    near = np.nonzero((np.abs(P[:, 0]) < 0.055) & (P[:, 2] < marks.z - 0.040) & (P[:, 1] < -0.060))[0]
    for i in range(0, len(near), 500):
        some = near[i:i + 500]
        out[some] = mouth[face[((P[some, None] - V[None, face]) ** 2).sum(-1).argmin(1)]]
    return out


# Skin ----------------------------------------------------------------------------------------------------------------------
class Skin:
    """The visible pixels of the head's texture: where each lies on the face, and what has been carved into it so far."""

    def __init__(self, place, wide):
        self.shape = place.shape[:2]
        self.ids = np.nonzero(wide.ravel())[0]
        self.P = place.reshape(-1, 3)[self.ids].astype(float)
        self.H = np.zeros(len(self.ids))                # relief in metres
        self.G = np.zeros(len(self.ids))                # how deep in a wrinkle, 0..1

    def near(self, points, reach):
        low, high = points.min(0) - reach, points.max(0) + reach
        return np.nonzero(((self.P > low) & (self.P < high)).all(1))[0]

    def wrinkle(self, line, depth, width, swell=0.0, up=None, ends=(0.35, 0.35), seed=0, dark=1.0):
        """`line` (k, 3) lies on the skin. `swell`: how far the side that `up` points to stands out, as a share of the depth."""
        step = np.linalg.norm(np.diff(line, axis=0), axis=1)
        run = np.r_[0, np.cumsum(step)]
        t = np.linspace(0, run[-1], max(8, int(run[-1] / 0.0006)))
        Q = np.stack([np.interp(t, run, line[:, k]) for k in range(3)], -1)
        some = self.near(Q, 5 * width + 0.0010)
        if not len(some):
            return
        P = self.P[some]
        best, far = np.zeros(len(P), int), np.full(len(P), 9.0)
        for i in range(0, len(Q), 16):
            d = ((P[:, None] - Q[None, i:i + 16]) ** 2).sum(-1)
            k = d.argmin(1)
            d = d[np.arange(len(P)), k]
            closer = d < far
            best[closer], far[closer] = k[closer] + i, d[closer]
        far = np.sqrt(far)
        u = best / (len(Q) - 1)
        live = 0.85 + 0.40 * noise(np.stack([u * run[-1] * 150, 0 * u + seed * 7.3, 0 * u], -1), 1.0, seed)
        fade = smoothstep(0, max(ends[0], 1e-3), u) * smoothstep(0, max(ends[1], 1e-3), 1 - u)
        w = width * (0.75 + 0.35 * fade)
        cut = 1 / (1 + (far / w) ** 2) ** 1.5 - 0.02
        cut = np.maximum(cut, 0) * fade * live
        self.H[some] -= depth * cut
        self.G[some] = np.maximum(self.G[some], np.minimum(cut * dark * min(1.0, depth / 0.0006), 1))
        if swell and up is not None:
            side = ((P - Q[best]) * unit(up)).sum(1)
            self.H[some] += depth * swell * fade * np.exp(-((side - 2.6 * w) / (2.2 * w)) ** 2) * smoothstep(5 * width, 3 * width, far)

    def ball(self, centre, radii):
        return np.exp(-(((self.P - centre) / radii) ** 2).sum(1))

    def lines(self, freq, stretch, seed, sharp=0.16):
        """Fine lines where a noise changes its sign."""
        return 1 / (1 + (noise(self.P * stretch, freq, seed) / sharp) ** 2)


def bow(points, k=24):
    """A soft curve through a few points."""
    p = np.asarray(points, float)
    p = np.concatenate([2 * p[:1] - p[1:2], p, 2 * p[-1:] - p[-2:-1]])
    out = []
    for i in range(1, len(p) - 2):
        t = np.linspace(0, 1, k, endpoint=i == len(p) - 3)[:, None]
        a, b, c, d = p[i - 1:i + 3]
        out.append(0.5 * (2 * b + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t ** 2 + (3 * b - a - 3 * c + d) * t ** 3))
    return np.concatenate(out)


def from_front(face, points):
    """The points moved along the line of sight onto the face. The nearest place would draw both ends of a long line together."""
    out = np.array(points, float)
    for p in out:
        hit = face.tree.ray_cast(Vector((p[0], -0.5, p[2])), Vector((0, 1, 0)))
        if hit[0] is not None:
            p[:] = hit[0]
    return out


def draw_lines(skin, face, marks, looks):
    """Every fold of the face. `looks.lines` is how old and how used it is, `looks.folds` changes single ones."""
    r = rng(looks.tag, "folds")
    z, deep = marks.z, looks.lines * min(1.0, looks.lines / 0.8)          # a young face moves without folding
    want = {**dict(brow=1.0, frown=1.0, crow=1.0, bags=1.0, nose=1.0, corner=1.0, cheek=1.0, chin=1.0, lips=1.0, neck=1.0), **looks.folds}
    lay = lambda points: from_front(face, bow(points))
    side_lay = lambda points: face.nearest(np.asarray(bow(points)))[0]
    # Forehead: long lines that dip in the middle and break off.
    for k in range(5):
        h = z + 0.0375 + 0.0088 * k + r.normal(0, 0.0008)
        a, b = -r.uniform(0.026, 0.046), r.uniform(0.026, 0.046)
        x = np.linspace(a, b, 9)
        wave = 0.0020 * np.cos(x / 0.030 * math.pi / 1.4) - 0.0018 * np.exp(-(x / 0.011) ** 2) + r.normal(0, 0.0006, 9)
        line = lay(np.stack([x, np.full(9, -0.165), h + wave], -1))
        skin.wrinkle(line, 0.00062 * deep * want["brow"] * (0.8, 1.15, 0.9, 0.7, 0.45)[k], 0.00130, 0.55, (0, 0, 1), (0.30, 0.30), 10 + k)
        for _ in range(2):          # a short one beside it
            x0 = r.uniform(a, b - 0.012)
            skin.wrinkle(lay([(x0, -0.165, h + 0.0042), (x0 + 0.007, -0.165, h + 0.0046), (x0 + 0.014, -0.165, h + 0.0040)]), 0.00028 * deep * want["brow"], 0.0007, seed=30 + k)
    for s in (1, -1):
        eye, corner, wing, top = marks("outer", s), marks("corner", s), marks("wing", s), marks("wing_top", s)
        inner = marks("inner", s)
        # Between the brows.
        lean, high = r.uniform(0.5, 1.5), r.uniform(0.020, 0.031)
        skin.wrinkle(lay([(s * (0.0050 + 0.0020 * r.random()), -0.17, z + 0.0055), (s * 0.0088, -0.17, z + 0.014), (s * 0.0095 * lean, -0.17, z + high)]), 0.00062 * r.uniform(0.6, 1.2) * deep * want["frown"], 0.0016, 0.6, (s, 0, 0), (0.45, 0.6), 40 + s, dark=0.7)
        # From the outer corner of the eye.
        for k, angle in enumerate((44, 24, 5, -14, -33)):
            a, long = math.radians(angle + r.normal(0, 4)), r.uniform(0.013, 0.025) * (1.0, 1.15, 1.2, 1.1, 0.9)[k]
            way = lambda t, bend=r.normal(0, 0.18): np.array([s * math.cos(a) * t * 0.62, 0.62 * t, math.sin(a + bend * t / 0.02) * t])
            skin.wrinkle(side_lay([eye + way(0.004) + [s * 0.002, 0, 0], eye + way(long * 0.5) + [s * 0.003, 0, 0], eye + way(long) + [s * 0.003, 0, 0]]), 0.00055 * deep * want["crow"], 0.00072, 0.35, (0, 0, 1), (0.12, 0.6), 50 + k, dark=0.5)
        # Below the eye: the edge of the bag, and the furrow from the nose under it.
        skin.wrinkle(lay([inner + [s * 0.001, 0, -0.0065], inner + [s * 0.010, 0, -0.0125], (s * 0.0335, -0.15, z - 0.0165), eye + [s * 0.000, 0, -0.0110]]), 0.00060 * deep * want["bags"], 0.0010, 0.7, (0, 0, 1), (0.25, 0.5), 60 + s)
        skin.wrinkle(lay([inner + [s * 0.0005, 0, -0.0095], (s * 0.0225, -0.15, z - 0.0215), (s * 0.0330, -0.15, z - 0.0270), (s * 0.0430, -0.14, z - 0.0265)]), 0.00080 * deep * want["bags"], 0.0017, 0.6, (0, 0, 1), (0.25, 0.45), 62 + s)
        for k in range(4):
            x0, long = r.uniform(0.020, 0.030), r.uniform(0.010, 0.016)
            x = np.linspace(x0, x0 + long, 6)
            h = z - 0.0105 - 0.0019 * k + 0.0045 * ((x - 0.031) / 0.015) ** 2
            skin.wrinkle(lay(np.stack([s * x, np.full(6, -0.15), h], -1)), 0.00020 * deep * want["bags"], 0.00060, ends=(0.4, 0.4), seed=65 + k, dark=0.3)
        # From the wing of the nose around the mouth: the fold that shows age before any other.
        path = [top + [s * 0.0005, 0, 0.0030], wing + [s * 0.0022, 0, 0.0045], wing + [s * 0.0060, 0, -0.0050], corner + [s * 0.0070, 0, 0.0085], corner + [s * 0.0082, 0, -0.0010], corner + [s * 0.0070, 0, -0.0085]]
        skin.wrinkle(lay(path), 0.00155 * deep * want["nose"], 0.00175, 0.75, (s, 0, 0.25), (0.10, 0.42), 70 + s)
        skin.wrinkle(lay([corner + [s * 0.0010, 0, -0.0010], corner + [s * 0.0038, 0, -0.0070], corner + [s * 0.0048, 0, -0.0160], corner + [s * 0.0030, 0, -0.0235]]), 0.00085 * deep * want["corner"], 0.00135, 0.55, (s, 0, 0), (0.06, 0.55), 74 + s)
        # Long lines down a thin cheek.
        for k, (x0, shift) in enumerate(((0.0135, 0.0), (0.0205, -0.004), (0.0275, -0.002))):
            if want["cheek"] * deep > 0.45 + 0.35 * k:
                skin.wrinkle(side_lay([corner + [s * (x0 + 0.0045), 0.004, 0.0190 + shift], corner + [s * (x0 + 0.0030), 0.004, 0.0060 + shift], corner + [s * (x0 - 0.0010), 0.004, -0.0090 + shift], corner + [s * (x0 - 0.0060), 0.004, -0.0230 + shift]]),
                             0.00070 * deep * want["cheek"] * (1, 0.75, 0.6)[k], 0.00130, 0.4, (s, 0, 0), (0.35, 0.45), 80 + k + s)
        for k in range(3):              # rings of the neck
            h = marks.chin[2] - 0.040 - 0.017 * k
            if want["neck"] * deep > 0.4:
                skin.wrinkle(side_lay([(0.0, -0.085, h), (s * 0.025, -0.080, h + 0.003), (s * 0.045, -0.055, h + 0.010), (s * 0.055, -0.025, h + 0.018)]), 0.0007 * deep * want["neck"], 0.0013, 0.4, (0, 0, 1), (0.0, 0.4), 90 + k)
    # Root of the nose, and below the lower lip.
    skin.wrinkle(lay([(-0.0095, -0.16, z + 0.0050), (0, -0.17, z + 0.0032), (0.0095, -0.16, z + 0.0050)]), 0.00060 * deep * want["frown"], 0.0010, 0.4, (0, 0, 1), (0.35, 0.35), 95)
    low = marks("lip_end")
    skin.wrinkle(lay([low + [-0.0165, 0, -0.0010], low + [0, 0, -0.0055], low + [0.0165, 0, -0.0010]]), 0.00080 * deep * want["chin"], 0.0021, 0.3, (0, 0, -1), (0.4, 0.4), 96)
    # Upright lines into the lips.
    slit = marks("slit")
    if deep * want["lips"] > 0.6:
        for k in range(15):
            x0 = (k / 14 * 2 - 1) * abs(marks("corner")[0]) * 0.82 + r.normal(0, 0.0007)
            for up in (1, -1):
                start = 0.0105 if up > 0 else -0.0125
                skin.wrinkle(lay([(x0 * 1.12, -0.17, slit[2] + start), (x0 * 1.05, -0.17, slit[2] + start * 0.75), (x0, -0.17, slit[2] + start * 0.45)]), 0.00034 * (deep * want["lips"] - 0.4) * r.uniform(0.5, 1.2), 0.00065, seed=100 + k, dark=0.6)


def weather(D, N, orm, place, face, marks, looks):
    """Changes the baked maps of the head in place: linear colour D, normal N (DirectX), occlusion and roughness in orm. `place` is the
    position of every pixel, `face` the surface."""
    size = int(round(math.sqrt(len(D))))
    P = place[:, :3].reshape(size, size, 3)
    on = (np.abs(P).sum(-1) > 0.05) & (N[:, :3].sum(1).reshape(size, size) > 0.01) & (P[..., 2] > marks.chin[2] - 0.115) & (P[..., 1] < 0.09)
    skin = Skin(P, on)
    p, r, deep, z = skin.P, rng(looks.tag, "weather"), looks.lines, marks.z
    bare = 1 - smoothstep(0.35, 0.8, skin_hair(p, marks, looks))
    draw_lines(skin, face, marks, looks)
    front = smoothstep(-0.055, -0.085, p[:, 1])
    centre = np.array([0.0, -0.14, z - 0.045])
    lips = np.exp(-(((p[:, 0]) / (abs(marks("corner")[0]) * 0.95)) ** 4 + ((p[:, 2] - marks("slit")[2]) / 0.0095) ** 4))
    away = 1 - np.maximum(skin.ball(marks("upper", 1) - [0, 0, 0.004], (0.017, 0.03, 0.0075)), skin.ball(marks("upper", -1) - [0, 0, 0.004], (0.017, 0.03, 0.0075)))
    # Skin that has lost its spring: a net of short lines, crossed on the cheek, level on the forehead, upright beside the mouth.
    net = np.maximum(skin.lines(300, (1.0, 1.0, 1.9), 3), 0.8 * skin.lines(330, (1.9, 1.0, 0.8), 4)) * (0.5 + 0.5 * noise(p, 40, 5))
    level = skin.lines(230, (0.45, 0.45, 2.4), 6) * smoothstep(z + 0.022, z + 0.034, p[:, 2])
    under = skin.lines(420, (0.8, 0.8, 1.8), 7) * (skin.ball((0.031, -0.13, z - 0.019), (0.017, 0.03, 0.010)) + skin.ball((-0.031, -0.13, z - 0.019), (0.017, 0.03, 0.010)))
    skin.H -= away * (1 - lips) * bare * (0.000085 * net + 0.00013 * level + 0.00020 * under) * max(deep - 0.25, 0)
    # Coarse skin on nose, cheeks and chin.
    pits = smoothstep(0.30, 0.72, noise(p, 1050, 11)) * (0.35 + skin.ball(marks.tip + [0, 0.012, 0.006], (0.017, 0.03, 0.020)) + 0.75 * skin.ball((0.030, -0.13, z - 0.042), (0.020, 0.04, 0.018))
                                                         + 0.75 * skin.ball((-0.030, -0.13, z - 0.042), (0.020, 0.04, 0.018)) + 0.4 * skin.ball(marks.chin, (0.02, 0.03, 0.02)))
    skin.H -= 0.000115 * looks.pores * pits * front * (1 - lips) * bare
    skin.H += 0.00015 * looks.pores * noise(p, 170, 12) * bare * (1 - lips) * min(1.0, 0.4 + 0.5 * deep) * away       # and never smooth in the light
    # Colour. Sun gets to forehead, nose, cheekbones and ears first; the bottom of a wrinkle around squinting eyes stays pale.
    colour = np.ones((len(p), 3))

    def tint(share, by):
        nonlocal colour
        colour = colour * (1 - np.clip(share, 0, 1)[:, None] * (1 - np.asarray(by)))
    patch = 0.5 + 0.5 * noise(p, 55, 21)
    fleck = 0.5 + 0.5 * noise(p, 210, 22)
    high = np.maximum.reduce([0.95 * skin.ball((0, marks.tip[1] + 0.012, z - 0.026), (0.013, 0.03, 0.024)), skin.ball((0.050, -0.105, z - 0.026), (0.021, 0.035, 0.013)), skin.ball((-0.050, -0.105, z - 0.027), (0.022, 0.035, 0.013)),
                              0.70 * skin.ball((0, -0.12, z + 0.052), (0.050, 0.05, 0.022)), 0.85 * smoothstep(0.070, 0.078, np.abs(p[:, 0])) * smoothstep(z - 0.05, z - 0.03, p[:, 2])])
    crow = np.maximum(skin.ball(marks("outer", 1) + [0.010, 0.008, 0], (0.014, 0.022, 0.016)), skin.ball(marks("outer", -1) + [-0.010, 0.008, 0], (0.014, 0.022, 0.016)))
    tint(looks.sun * high * (0.45 + 0.55 * patch) * bare, (0.88, 0.68, 0.61))
    tint(looks.sun * 0.55 * smoothstep(0.42, 0.75, patch) * front * bare, (0.80, 0.70, 0.62))
    tint(looks.sun * 0.35 * smoothstep(0.55, 0.85, fleck) * front * bare, (0.72, 0.60, 0.54))
    fold = skin.G * (1 - lips)
    tint(0.50 * fold * (1 - 0.95 * crow), (0.52, 0.35, 0.31))
    colour += (0.22 * looks.sun * fold * crow)[:, None] * np.array([1.0, 0.95, 0.90])
    # Broken veins on nose and cheeks.
    veins = skin.lines(260, (1, 1, 1), 31, 0.05) * smoothstep(0.1, 0.5, noise(p, 60, 32))
    tint(looks.sun * 0.5 * veins * (skin.ball(marks.tip + [0, 0.01, 0.002], (0.020, 0.03, 0.013)) + 0.6 * skin.ball((0.044, -0.11, z - 0.036), (0.018, 0.04, 0.014)) + 0.6 * skin.ball((-0.044, -0.11, z - 0.036), (0.018, 0.04, 0.014))) * (1 - lips), (0.84, 0.46, 0.44))
    # Spots that stay from years in the field.
    for k in range(int(46 * looks.spots)):
        s = 1 if r.random() < 0.5 else -1
        at = np.array([s * r.uniform(0.012, 0.072), r.uniform(-0.12, -0.03), z + r.choice((r.normal(0.045, 0.014), r.normal(-0.028, 0.012), r.normal(0.012, 0.010) * 0 + r.normal(-0.055, 0.012)))])
        at = face.nearest((at * [1, 1, 1] + [0, -0.03, 0])[None])[0][0]
        if min(np.linalg.norm((at - marks("upper", e)) / [1.3, 1, 0.8]) for e in (1, -1)) < 0.0165 or abs(at[2] - marks("slit")[2]) < 0.013 and abs(at[0]) < 0.034:
            continue
        wide = 0.0007 + r.gamma(1.6, 0.00085)
        some = skin.near(at[None], 3 * wide)
        if len(some):
            far = np.linalg.norm(skin.P[some] - at, axis=1) * (1 + 0.45 * noise(skin.P[some], 0.55 / wide, k))
            share = np.zeros(len(p))
            share[some] = r.uniform(0.30, 0.72) * smoothstep(1.35 * wide, 0.55 * wide, far)
            tint(share * bare, (0.60, 0.45, 0.36))
    ids = skin.ids
    out = np.clip(D[ids, :3] * colour, 0, 1)
    alive = (smoothstep(0.05, 0.10, out[:, 0]) * bare)[:, None]         # skin in shadow is brown, never green
    out[:, 1:] = out[:, 1:] * (1 - alive) + np.minimum(out[:, 1:], out[:, :1] * [0.70, 0.60]) * alive
    D[ids, :3] = out
    orm[ids, 0] = np.clip(orm[ids, 0] * (1 - 0.45 * fold), 0, 1)
    orm[ids, 1] = np.clip(orm[ids, 1] + 0.05 * min(deep, 1.0) + 0.10 * fold + 0.05 * looks.sun * (patch - 0.5), 0.2, 1)
    if looks.near:
        import character_near
        character_near.skin(D, N, orm, skin, face, marks, looks, bare, lips)
    # Relief to normals: slopes along both directions of the texture.
    H = np.zeros(size * size)
    H[ids] = skin.H
    H = H.reshape(size, size)
    whole = on & np.roll(on, 1, 0) & np.roll(on, -1, 0) & np.roll(on, 1, 1) & np.roll(on, -1, 1)
    slope = []
    for axis in (1, 0):
        run = np.linalg.norm(np.roll(P, -1, axis) - np.roll(P, 1, axis), axis=-1)
        rise = np.roll(H, -1, axis) - np.roll(H, 1, axis)
        slope.append(np.where(whole & (run < 0.004), rise / np.maximum(run, 2e-5), 0).ravel()[ids])
    n = N[ids, :3] * 2 - 1
    n = unit(np.stack([n[:, 0] - slope[0] * n[:, 2], n[:, 1] + slope[1] * n[:, 2], n[:, 2]], -1))
    N[ids, :3] = n * 0.5 + 0.5


def skin_hair(P, marks, looks):
    """1 where hair covers the skin for certain: no use in ageing it."""
    if looks.hair == "none":
        return np.zeros(len(P))
    up = P - np.array([0.0, -0.015, 1.547])
    return smoothstep(-0.055, -0.010, P[:, 1]) * smoothstep(0.012, 0.030, up[:, 2]) * (0.0 if looks.pate else 1.0)
