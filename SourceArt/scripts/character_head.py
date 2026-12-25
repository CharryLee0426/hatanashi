"""Heads: strand cards and single hairs for the scalp, brows and stubble, the headband, eyes and the baked skin.

All heads are worked on with the eyes at the player's height and distance (HeadFit in build_character.py), so that one set
of measures fits everybody. `Looks` holds what makes a head different from the others.
"""
import dataclasses
import math
import sys

import bmesh
import bpy
import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree

import character_face
import character_near
import hata_materials
from hata_mesh import fbm, frame, noise, rng, slab, smoothstep, tube, unit

HEAD_UV = (0.634, 0.142, 0.366, 0.684)      # the head's island in MakeHuman's layout: it gets a texture of its own
HANDS_UV = (0.355, 0.002, 0.415, 0.203)     # both hands; they move into the place that the head leaves, 1.75 times larger
BAND = 0.36                                 # rise of the headband seen from the middle of the head
IRIS = 0.405                                # iris radius in eyeball radii
SOFT_LIPS = ("Alin", "Child", "Otsune", "Nun", "Kneeler", "Twin", "AlinInk", "TownChild")
COLUMNS = 8                                 # strand sheet: 0-3 dense, 4-5 loose, 6 stray hairs, 7 hairline


@dataclasses.dataclass
class Looks:
    tag: str = "Sakichi"                # name of the head material and its textures
    hair: str = "knot"                  # knot: tied up; hang: falls straight; under: what shows below a helmet; none: shaved
    hair_mat: str = "SakichiHair"
    brow_mat: str = "SakichiBrow"
    back: tuple = (0.0, 0.78, 0.55)     # direction of the knot from the middle of the head
    tail: tuple = (0.070, 0.135)        # its length
    droop: float = 1.0                  # and how fast it falls
    mess: float = 1.0                   # how far strands stray
    cut: float = 1.50                   # where hanging hair ends
    fringe: float = 1.572               # the same above the face
    below: float = 9.0                  # hair grows only below this height
    nape: float = 0.0                   # and of combed hair only above this one: from lower down it would span the hollow of the neck like a board
    strand: float = 9.0                 # longest hanging hair, in metres
    count: float = 1.0                  # share of the player's strands
    brow: float = 1.0                   # thickness of the brows; 0 for none
    brow_form: tuple = (0.0, 0.0, 0.0)  # higher than usual by, inner end higher by, more arched by; in metres
    beard: tuple = (1.0, 0.95, 0.30, 0.8)       # chin, upper lip, jaw, below the lip
    beard_length: float = 1.0
    tie: float = 0.0                    # how far the cord round the knot leans back with a tail that falls at once, in degrees; upright one sees half of it
    band: str = "Linen"                 # cloth around the brow, or nothing
    tan: tuple = (0.55, 0.485, 0.432)   # colour of the skin relative to the source photograph
    lines: float = 1.0                  # depth of the wrinkles
    dirt: float = 1.0
    scar: tuple = ()                    # points ((x, z) seen from between the eyes, ...) of an old cut
    pate: bool = False                  # crown shaved as men in service wear it
    bald: tuple = ()                    # with `pate`: nothing was shaved, the crown is bare skin of this colour (linear), mottled like a forehead
    thin: float = 0.0                   # share of the crown that shows through an old man's hair
    ropes: tuple = ()                   # chafed rings around the arms: ((joint, next joint, place between them), ...)
    soot: float = 0.0                   # black in the pores and folds
    shape: dict = dataclasses.field(default_factory=dict)       # own forms of the face, see fields() in character_face.py
    folds: dict = dataclasses.field(default_factory=dict)       # single wrinkles that differ from `lines`, see draw_lines() there
    sun: float = 0.4                    # burnt forehead, nose and cheekbones
    spots: float = 0.0                  # what years in the field leave
    pores: float = 0.7
    lips: float = 0.8                   # how red they are
    lids: float = 0.0                   # how far they hang over the eyes at rest, as a share of the way to closed
    grey: float = 0.0                   # share of white hairs in the stubble, and of grey locks at the temples
    gap: int = -1                       # upper front tooth that is missing (0 right, 1 left of the middle); -1: nobody sees his teeth
    lime: float = 0.0                   # white dust from the hands to the elbows, and a little in the face
    burns: float = 0.0                  # old burns: hands, forearms and one side of the jaw, tight, shiny and without a hair
    powder: float = 0.0                 # blue-black grains under the skin of the right cheek, where the pan of a gun flashes
    neat: bool = False                  # with `ink`: only the three fingers that hold the brush, and none on the face
    near: int = 0                       # 1: a talk shows this face from one metre: own head texture, eyes and brows, see character_near.py; 2: this body is the one that paints them
    lighter: float = 0.0                # hanging hair: added to the tone of every lock
    wisps: float = 0.0                  # hanging hair seen from one metre: more and thinner locks that end in points, and shorter ones among them, up to so many metres
    ink: float = 0.0                    # ten fingers black with ink that no water takes off, the right hand further up, a smear where she rubbed her eye


# Textures ----------------------------------------------------------------------------------------------------------------
def save(px, path, size, jpeg=None):
    image = bpy.data.images.new("save", size[0], size[1], alpha=jpeg is None)
    image.colorspace_settings.name = "Non-Color"
    image.alpha_mode = "CHANNEL_PACKED"
    image.pixels.foreach_set(np.clip(px, 0, 1).astype(np.float32).ravel())
    image.filepath_raw, image.file_format = str(path), "JPEG" if jpeg else "PNG"
    image.save(quality=jpeg) if jpeg else image.save()
    bpy.data.images.remove(image)


def strand_sheet(path, size=1024):
    """Hair drawn strand by strand, roots at the bottom. RGB is the strand's tone, alpha its coverage. Roots and tips are
    staggered, so that no card begins or ends in a line, and the strands lie in locks with gaps between them."""
    r = rng("strands")
    wide = size // COLUMNS
    colour, alpha = np.full((size, size), 0.55), np.zeros((size, size))
    v = (np.arange(size) + 0.5) / size
    x = np.arange(wide) + 0.5
    for column in range(COLUMNS):
        count = (104, 92, 78, 66, 38, 28, 9, 24)[column]
        locks = np.sort(r.uniform(0.08, 0.92, (9, 8, 8, 7, 6, 5, 9, 8)[column])) * wide
        tone, cover = np.full((size, wide), 0.55), np.zeros((size, wide))
        for _ in range(count):
            root, tip = r.uniform(0.05, 0.95, 2) * wide
            if column < 6:
                tip = 0.55 * root + 0.45 * locks[np.abs(locks - root).argmin()] + r.normal(0, 2.0)
            else:
                tip = root + (tip - root) * 0.5
            line = root + (tip - root) * v ** 1.4 + r.uniform(0, 3.0) * np.sin(v * r.uniform(3, 9) + r.uniform(0, 6))
            line = np.clip(line, 2, wide - 2)
            end = r.uniform(0.72, 1.0) if column < 6 else r.uniform(0.45, 1.0)
            start = r.uniform(0, 0.09) if column < 6 else r.uniform(0, 0.12)
            thick = r.uniform(0.75, 1.35) * np.clip((end - v) / 0.30, 0, 1) ** 0.6 * np.clip((v - start) / 0.05 + 0.3, 0, 1)
            body = np.clip(thick[:, None] + 0.5 - np.abs(x[None] - line[:, None]), 0, 1) * (thick[:, None] > 0.02)
            shade = r.uniform(0.28, 1.0) * (0.90 + 0.10 * np.sin(v * 40 + r.uniform(0, 6)))
            tone = tone * (1 - body) + shade[:, None] * body
            cover = np.maximum(cover, body)
        colour[:, column * wide:(column + 1) * wide], alpha[:, column * wide:(column + 1) * wide] = tone, cover
    px = np.stack([colour, colour * 0.97, colour * 0.94, alpha], -1)
    save(px, path, (size, size))


def detail_sheets(folder, size=512):
    """What one sees from closer than a metre: T_SkinPore (2 cm of skin) and T_ClothCrease (half a metre of worn cloth). Both tile."""
    def tiled(freq, seed, stretch=(1.0, 1.0)):
        """Noise on two circles, so that both edges meet."""
        a = (np.arange(size) + 0.5) / size * 2 * math.pi
        U, W = np.meshgrid(a, a)
        ru, rw = freq * stretch[0] / (2 * math.pi), freq * stretch[1] / (2 * math.pi)
        one = np.stack([np.cos(U) * ru, np.sin(U) * ru, np.cos(W) * rw], -1)
        return 0.5 * (noise(one, 1.0, seed) + noise(np.stack([np.sin(W) * rw, np.cos(U) * ru + 7.1, np.sin(U) * ru], -1), 1.0, seed + 1)) + 0.0

    def normal(height):
        """`height` in units of the sheet's width; DirectX style, like all the others."""
        dx = (np.roll(height, -1, 1) - np.roll(height, 1, 1)) * size / 2
        dy = (np.roll(height, -1, 0) - np.roll(height, 1, 0)) * size / 2
        N = unit(np.stack([-dx, dy, np.ones_like(dx)], -1))
        return np.concatenate([N * 0.5 + 0.5, np.ones((size, size, 1))], -1)

    r = rng("pores")
    grid = 26                                           # one pore per cell, about 0.75 mm apart
    P = (np.stack(np.meshgrid(np.arange(grid), np.arange(grid)), -1) + r.uniform(0.12, 0.88, (grid, grid, 2))).reshape(-1, 2) / grid
    wide, deep = r.uniform(0.0045, 0.0085, len(P)), r.uniform(0.35, 1.0, len(P))
    x = (np.arange(size) + 0.5) / size
    X, Y = np.meshgrid(x, x)
    near, second, pit = np.full((size, size), 9.0), np.full((size, size), 9.0), np.zeros((size, size))
    for (px, py), w, d in zip(P, wide, deep):
        dx, dy = (X - px + 0.5) % 1 - 0.5, (Y - py + 0.5) % 1 - 0.5
        far = np.hypot(dx, dy)
        second = np.where(far < near, near, np.minimum(second, far))
        near = np.minimum(near, far)
        pit = np.maximum(pit, d * np.exp(-(far / w) ** 2))
    groove = np.exp(-((second - near) / 0.0055) ** 2)   # fine lines run between the pores
    swell = tiled(46, 3)
    height = -0.0042 * pit - 0.0016 * groove * (0.6 + 0.4 * tiled(9, 5)) + 0.0011 * swell
    save(normal(height), folder / "T_SkinPore_N.jpg", (size, size), 95)
    orm = np.ones((size, size, 4))
    orm[..., 0] = 1 - 0.85 * pit - 0.22 * groove
    orm[..., 1] = np.clip(0.5 + 0.30 * tiled(30, 8) + 0.22 * tiled(80, 9) + 0.25 * pit, 0, 1)
    orm[..., 2] = 0
    save(orm, folder / "T_SkinPore_ORM.jpg", (size, size), 95)
    ridge = lambda freq, seed, stretch: 1 / (1 + (tiled(freq, seed, stretch) / 0.10) ** 2)       # soft lines where the noise changes its sign
    crease = 0.0016 * ridge(9, 21, (1.7, 0.6)) + 0.0011 * ridge(17, 24, (0.7, 1.5)) + 0.0045 * tiled(6, 27, (1.6, 0.8)) + 0.0014 * tiled(22, 29, (1.3, 0.8)) + 0.00035 * tiled(70, 33)
    save(normal(crease), folder / "T_ClothCrease_N.jpg", (size, size), 95)
    orm[..., 0] = 1 - 0.25 * np.clip(-tiled(7, 27) * 2, 0, 1)
    orm[..., 1] = np.clip(0.5 + 0.5 * tiled(6, 31) + 0.35 * tiled(17, 33), 0, 1)       # where the dye has gone
    orm[..., 2] = 0
    save(orm, folder / "T_ClothCrease_ORM.jpg", (size, size), 95)


def eye_sheet(path, size=1024):
    """Iris and sclera seen from the front: fibres, dark rim, veins that come from the corners."""
    r = rng("eye")
    u, v = np.meshgrid((np.arange(size) + 0.5) / size * 2 - 1, (np.arange(size) + 0.5) / size * 2 - 1)
    rad, ang = np.hypot(u, v), np.arctan2(v, u)
    P = np.stack([u, v, 0 * u], -1)
    ring = np.stack([np.cos(ang) * 6, np.sin(ang) * 6, rad * 3], -1)
    iris_r = IRIS + 0.004 * noise(ring, 1.0, 1)
    fibre = 0.5 + 0.5 * noise(np.stack([np.cos(ang) * 22, np.sin(ang) * 22, rad * 5], -1), 1.0, 2)
    fibre = 0.6 * fibre + 0.4 * (0.5 + 0.5 * noise(np.stack([np.cos(ang) * 48, np.sin(ang) * 48, rad * 9], -1), 1.0, 3))
    t = np.clip((rad - 0.15) / (iris_r - 0.15), 0, 1)
    brown = np.array([0.19, 0.082, 0.032]) * (0.45 + 1.05 * fibre[..., None])
    amber = np.array([0.34, 0.155, 0.050]) * (0.5 + 0.9 * fibre[..., None])
    iris = amber + (brown - amber) * smoothstep(0.10, 0.45, t)[..., None]
    iris = iris * (1 - 0.80 * smoothstep(0.72, 1.0, t))[..., None]
    pupil = smoothstep(0.140, 0.155, rad + 0.003 * noise(ring, 2.0, 5))[..., None]
    iris = iris * pupil + np.array([0.006, 0.005, 0.005]) * (1 - pupil)
    corner = smoothstep(0.45, 1.0, np.abs(u))
    white = np.array([0.60, 0.525, 0.440]) * (1 + 0.07 * fbm(P, 3.0, 3, 6))[..., None]
    white = white * (1 - corner[..., None] * np.array([0.16, 0.34, 0.38]))
    white = white * (1 - smoothstep(0.16, 0.56, np.abs(v))[..., None] * np.array([0.34, 0.44, 0.48]))         # the lids shade the ball, and blood shines through at their edge
    for k in range(64):                 # veins: random walks towards the iris
        side = 1 if k % 2 else -1
        x, y, heading = side * r.uniform(0.85, 1.0), r.uniform(-0.55, 0.55), r.normal(0, 0.35)
        depth = r.uniform(0.15, 0.5)
        for step in range(int(r.uniform(25, 75))):
            heading += r.normal(0, 0.28)
            heading *= 0.93
            x, y = x - side * 0.0072 * math.cos(heading), y + 0.0072 * math.sin(heading)
            i, j = int((y + 1) / 2 * size), int((x + 1) / 2 * size)
            if 2 < i < size - 3 and 2 < j < size - 3 and math.hypot(x, y) > 0.47:
                white[i - 1:i + 1, j - 1:j + 1] *= 1 - depth * np.array([0.10, 0.45, 0.45]) * (1 - step / 90)
    edge = smoothstep(iris_r - 0.022, iris_r + 0.022, rad)[..., None]
    px = np.concatenate([iris * (1 - edge) + white * edge, np.ones((size, size, 1))], -1)
    save(px, path, (size, size))


# Hair ----------------------------------------------------------------------------------------------------------------------
def cards(asset, paths, widths, normals, column, tone, mat, roll=None):
    """Strips of the strand sheet along paths (n, k, 3). `normals` face away from the head."""
    n, k = paths.shape[:2]
    tangent = unit(np.gradient(paths, axis=1))
    side = unit(np.cross(tangent, normals))
    if roll is not None:
        out = unit(np.cross(side, tangent))
        side = side * np.cos(roll)[:, None, None] + out * np.sin(roll)[:, None, None]
    lit = unit(np.broadcast_to(normals, paths.shape))
    asset.soft[len(asset.V)] = np.stack([unit(lit - 0.45 * side), unit(lit + 0.45 * side)], 2).reshape(-1, 3)      # a lock is round, and the head below it
    side = side * (np.asarray(widths) / 2)[..., None]
    V = np.stack([paths - side, paths + side], 2).reshape(-1, 3)
    i, j = np.meshgrid(np.arange(n), np.arange(k - 1), indexing="ij")
    o = (i * k + j) * 2
    F = np.stack([o, o + 1, o + 3, o + 2], -1).reshape(-1, 4)
    v = np.broadcast_to(np.linspace(0.005, 0.995, k)[None], (n, k))
    left = (np.asarray(column) / COLUMNS)[:, None] + 0.004
    uv = np.stack([np.stack([np.broadcast_to(left, (n, k)), v], -1), np.stack([np.broadcast_to(left + 1 / COLUMNS - 0.008, (n, k)), v], -1)], 2).reshape(-1, 2)
    asset.add(V, F, uv[F.reshape(-1)], mat, tone=np.repeat(tone, k * 2))


def hairs(asset, root, aim, length, bend, normal, width, tone, mat, k=4, solid=True, lit=False):
    """Single hairs as tapered strips. They are also painted on the skin, because a hair is thinner than a pixel from two
    metres on and breaks up into dots. With `solid` False the paint is all there is. `lit`: the engine learns from the UV which way
    each hair runs. Without that a lamp in front of him leaves it black, which nobody sees on black hairs."""
    s = np.linspace(0, 1, k)
    P = root[:, None] + aim[:, None] * (length[:, None] * s)[..., None] + bend[:, None] * (length[:, None] * s ** 2)[..., None]
    asset.strokes.append((P, width))
    if not solid:
        return
    T = unit(np.gradient(P, axis=1))
    side = unit(np.cross(T, np.broadcast_to(normal[:, None], T.shape))) * (width[:, None] / 2 * (1 - 0.75 * s ** 1.5))[..., None]
    n = len(root)
    V = np.stack([P - side, P + side], 2).reshape(-1, 3)
    i, j = np.meshgrid(np.arange(n), np.arange(k - 1), indexing="ij")
    o = (i * k + j) * 2
    F = np.stack([o, o + 1, o + 3, o + 2], -1).reshape(-1, 4)
    uv = np.zeros((F.size, 2))
    if lit:
        uv = np.stack([F % 2 * 0.02, s[F // 2 % k]], -1).reshape(-1, 2)
    asset.add(V, F, uv, mat, tone=np.repeat(tone, k * 2))


class Scalp:
    """Where hair grows: the scalp group of the body mesh, with an irregular hairline."""

    def __init__(self, V, polygons, scalp, centre):
        faces = [p for p in polygons if all(v in scalp for v in p)]
        self.tri = np.array([(f[0], f[k], f[k + 1]) for f in faces for k in range(1, len(f) - 1)])
        self.V, self.c = V, centre
        area = np.linalg.norm(np.cross(V[self.tri[:, 1]] - V[self.tri[:, 0]], V[self.tri[:, 2]] - V[self.tri[:, 0]]), axis=1)
        self.share = area / area.sum()
        count = {}
        for f in faces:
            for a, b in zip(f, f[1:] + f[:1]):
                count[frozenset((a, b))] = count.get(frozenset((a, b)), 0) + 1
        self.rim = np.array([tuple(e) for e, k in count.items() if k == 1])
        mid = (V[self.rim[:, 0]] + V[self.rim[:, 1]]) / 2
        self.rim_points = np.concatenate([V[self.rim[:, 0]], mid])

    def points(self, r, n):
        pick = r.choice(len(self.tri), n, p=self.share)
        a, b = r.random((2, n))
        flip = a + b > 1
        a[flip], b[flip] = 1 - a[flip], 1 - b[flip]
        T = self.V[self.tri[pick]]
        return T[:, 0] + a[:, None] * (T[:, 1] - T[:, 0]) + b[:, None] * (T[:, 2] - T[:, 0])

    def inside(self, P, gap):
        """Which roots stand far enough from the hairline for a whole card. At the sideburns single hairs do the rest."""
        burn = (np.abs(P[:, 0]) > 0.048) & (P[:, 2] < 1.565) & (P[:, 1] < 0.012)
        return self.edge_distance(P) > np.where(burn, 0.012, gap)

    def edge_distance(self, P):
        out = np.empty(len(P))
        for i in range(0, len(P), 400):
            out[i:i + 400] = np.linalg.norm(P[i:i + 400, None] - self.rim_points[None], axis=2).min(1)
        return out


def head_centre(lift):
    return np.array([0.0, -0.015, 1.535 + lift])


def on_skin(surface, P, way, length, k, lift):
    """Paths of k points that start at P and creep over the skin in the direction `way`."""
    s = np.linspace(0, 1, k)
    E = P[:, None] + way[:, None] * (np.asarray(length)[:, None] * s)[..., None]
    q, n = surface.nearest(E.reshape(-1, 3))
    q, n = q.reshape(E.shape), n.reshape(E.shape)
    return q + n * (np.asarray(lift)[:, None] * s[None] ** 0.8 + 0.0003)[..., None], n


def tangent(way, normal, r, stray):
    way = unit(way)
    return unit(way - (way * normal).sum(1)[:, None] * normal + r.normal(0, stray, way.shape))


def hairline(asset, V, scalp, surface, looks, comb, share):
    """Nobody's hair starts at a line: single hairs, thinner and shorter towards the face, and a sideburn that runs out into stubble."""
    r = rng(looks.tag, "hairline", asset.detail)
    thick = 1 / math.sqrt(share)
    n = int(1300 * share)
    pick, f = r.integers(len(scalp.rim), size=n), r.random((n, 1))
    start = V[scalp.rim[pick, 0]] * f + V[scalp.rim[pick, 1]] * (1 - f)
    ok = (start[:, 2] < looks.below) & (start[:, 2] > looks.nape)
    start = start[ok] + unit(start[ok] - comb(start[ok])) * np.abs(r.normal(0, 0.0032, (ok.sum(), 1))) + r.normal(0, 0.0012, (ok.sum(), 3))
    q, nq = surface.nearest(start)
    n = len(q)
    to = tangent(comb(q) - q, nq, r, 0.20 * looks.mess)
    k = 5 if looks.count == 1 else 4
    E, ne = on_skin(surface, q, to, r.uniform(0.018, 0.045, n), k, r.uniform(0.0011, 0.0033, n))
    cards(asset, E, thick * 0.0085 * r.uniform(0.6, 1.2, n)[:, None] * np.interp(np.linspace(0, 1, k), [0, .3, 1], [0.7, 1, 0.8])[None], ne, r.choice((5, 7, 7, 7), n), r.uniform(0.2, 0.9, n), looks.hair_mat, roll=r.normal(0, 0.12, n))
    fine = looks.count == 1
    if asset.detail > (1 if fine else 0):
        return
    n = int((4200 if fine else 2000) * share)
    pick, f = r.integers(len(scalp.rim), size=n), r.random((n, 1))
    start = V[scalp.rim[pick, 0]] * f + V[scalp.rim[pick, 1]] * (1 - f)
    burn = (np.abs(start[:, 0]) > 0.050) & (start[:, 2] < 1.560) & (start[:, 1] < 0.010)
    burn &= max(looks.beard) > 0
    out = unit(start - comb(start))
    out[burn] = unit(np.stack([0 * out[burn, 0], -0.45 + 0 * out[burn, 0], -0.75 + 0 * out[burn, 0]], -1))
    away = np.where(burn, r.gamma(1.5, 0.0052, n) - 0.005, r.gamma(1.3, 0.0030, n) - 0.0025)
    start = start + out * away[:, None] + r.normal(0, 0.0011, (n, 3))
    ok = (start[:, 2] < looks.below) & (start[:, 2] > looks.nape)
    q, nq = surface.nearest(start[ok])
    burn, away = burn[ok], away[ok]
    n = len(q)
    to = comb(q) - q
    to[burn] = np.array([0, 0.45, -1.0])
    to = tangent(to, nq, r, 0.26 * looks.mess)
    length = np.where(burn, r.uniform(0.004, 0.011, n), r.uniform(0.006, 0.020, n)) * np.interp(away, [0, 0.012], [1.0, 0.45])
    aim = unit(to + nq * r.uniform(0.05, 0.30, n)[:, None])
    hairs(asset, q - nq * 0.0003, aim, length, -nq * 0.10, nq, np.full(n, (0.00022 if fine else 0.00030) * thick), r.uniform(0.1, 0.9, n), looks.brow_mat, k=4 if fine else 3, solid=fine)


def make_hair(asset, V, polygons, scalp_ids, surface, looks):
    """Hair in cards over the scalp. The number of strands falls and their width grows with the detail level."""
    if looks.hair == "none":
        return
    centre = head_centre(0.012)
    if looks.pate:
        scalp_ids = {i for i in scalp_ids if not shaved(V[i])}
    scalp = Scalp(V, polygons, scalp_ids, centre)
    (tied_hair if looks.hair == "knot" else hanging_hair)(asset, V, scalp, surface, looks, centre)


def shaved(P):
    """The crown from the forehead to behind the vertex; the hair on both sides and at the back stays long."""
    x, y, z = P
    return z > 1.592 and abs(x) < 0.046 + 0.10 * max(0.0, z - 1.62) and y < 0.030


def turned_grey(P, c, looks, layer):
    """Hair goes grey at the temples first."""
    at_temple = smoothstep(c[1] + 0.045, c[1] - 0.030, P[:, 1]) * smoothstep(c[2] + 0.085, c[2] + 0.030, P[:, 2])
    return rng(looks.tag, "grey", layer).random(len(P)) < looks.grey * (0.2 + 1.9 * at_temple) if looks.grey else np.zeros(len(P), bool)


def hanging_hair(asset, V, scalp, surface, looks, c):
    """Hair that follows the skull down from the crown and then hangs, cut at `cut` and above the eyes at `fringe`."""
    r = rng(looks.tag, "hanging", asset.detail)
    share = looks.count * asset.pick(1.0, 0.45, 0.17)
    thick = min(1.6, 1 / math.sqrt(looks.count)) * asset.pick(1.0, 1.45, 2.3)
    loose = looks.hair == "under"           # a few locks beside the face, seen from close by and against it: thin ones with gaps, and more of them
    if loose:
        share, thick = share * 2.1, thick * 0.55
    if looks.wisps:                         # few strands on each lock: many on a narrow one are smaller than a pixel and turn into dots
        share, thick = share * asset.pick(1.35, 1.1, 1.0), thick * asset.pick(0.62, 0.8, 1.0)
    crown = c + np.array([0.0, 0.030, 0.112])
    step, steps = 0.008, 60
    for layer, (n, lift, columns, wide) in enumerate(((600, 0.0022, (0, 1), 0.021), (460, 0.0062, (0, 1, 2, 3), 0.018), (300, 0.0095, (2, 3, 4, 5), 0.016), (90, 0.0120, (5, 6), 0.012))):
        n = int(n * share)
        columns = ((3, 4), (4, 5), (5, 7), (6, 7))[layer] if looks.wisps else ((1, 2, 3), (2, 3, 4), (4, 5), (5, 6))[layer] if loose else columns
        P0 = scalp.points(r, n * 4 if looks.below < 2 else n * 2)
        edge = looks.below + (np.minimum(r.normal(0, 0.011, len(P0)), 0.012) if looks.bald else 0.0)         # a wreath thins out upwards
        P0 = P0[scalp.inside(P0, 0.0025) & (P0[:, 2] < edge)][:n]
        n = len(P0)
        if not n:
            continue
        front = (P0[:, 1] < c[1] - 0.030) & (np.abs(P0[:, 0]) < 0.050 + 0.02 * r.random(n))
        end = np.where(front, looks.fringe + r.normal(0, 0.0035, n), looks.cut + r.gamma(1.6, 0.0085, n) * looks.mess - 0.012 * looks.mess - 0.004 * layer)
        end = np.maximum(end, P0[:, 2] - looks.strand * r.uniform(0.45, 1.0, n))
        if looks.wisps:
            end = end + looks.wisps * r.random(n) ** (2.2 if layer == 0 else 1.3)
        P, way = P0.copy(), unit(P0 - crown + r.normal(0, 0.010 * looks.mess, (n, 3)))
        track = [P.copy()]
        height = lift * (0.6 + 0.8 * (0.5 + 0.5 * noise(P0, 30.0, 3 + layer)))
        wave = r.uniform(0, 6.28, n)
        for k in range(steps):
            way = unit(0.86 * way + 0.14 * np.array([0, 0, -1.0]) + 0.05 * looks.mess * np.stack([np.sin(wave + k * 0.55), np.cos(wave * 1.7 + k * 0.4), 0 * wave], -1))
            P = P + way * step
            q, nq = surface.nearest(P)
            gap = ((P - q) * nq).sum(1)
            rise = height * min(1.0, (k + 1) / 3)
            P = P + nq * np.maximum(0, rise - gap)[:, None]
            near = gap < rise + 0.002
            way[near] = unit(way[near] - np.minimum((way[near] * nq[near]).sum(1), 0)[:, None] * nq[near])
            track.append(P.copy())
        T = np.array(track).transpose(1, 0, 2)
        # What falls over the brow from further up is cut with the fringe as well.
        brow = np.take_along_axis(T, (T[..., 2] < looks.fringe).argmax(1)[:, None, None], 1)[:, 0]
        face = (T[..., 2] < looks.fringe).any(1) & (brow[:, 1] < c[1] - 0.035) & (np.abs(brow[:, 0] - c[0]) < 0.058)
        end = np.where(face, np.maximum(end, looks.fringe + r.normal(0, 0.0035, n)), end)
        stop = np.where((T[..., 2] < end[:, None]).any(1), (T[..., 2] < end[:, None]).argmax(1), steps)
        stop = np.maximum(stop, 2)
        k = asset.pick(10 if looks.wisps else 8, 5, 3)
        at = np.linspace(0, 1, k)[None] * stop[:, None]
        i = np.minimum(at.astype(int), steps - 1)
        g = (at - i)[..., None]
        row = np.arange(n)[:, None]
        path = T[row, i] * (1 - g) + T[row, i + 1] * g
        _, N = surface.nearest(path.reshape(-1, 3))
        away = unit(N.reshape(path.shape) + unit((path - c) * [1, 1, 0.1]))
        s = np.linspace(0, 1, k)
        greying = turned_grey(P0, c, looks, layer)
        lock = path, thick * wide * r.uniform(0.75, 1.2, n)[:, None] * np.interp(s, [0, 0.2, 1], [0.7, 1, 0.8 if not looks.wisps else 0.42])[None], away, r.choice(columns, n), np.array((0.22, 0.34, 0.46, 0.52))[layer] + looks.lighter + (r.uniform(-0.26, 0.24, n) if looks.wisps else r.uniform(-0.08, 0.16, n))
        roll = r.normal(0, 0.16, n)
        for some, mat in ((~greying, looks.hair_mat), (greying, "HairStreak")):
            if some.any():
                cards(asset, *(part[some] for part in lock), mat, roll=roll[some])
    hairline(asset, V, scalp, surface, looks, lambda P: P + unit(P - crown) + np.array([0, 0, -0.8]), share)


def tied_hair(asset, V, scalp, surface, looks, c):
    """Swept back and tied, a few days without a comb."""
    r = rng("hair-cards", *([] if looks.tag == "Sakichi" and asset.detail == 0 else [looks.tag, asset.detail]))
    share = looks.count * asset.pick(1.0, 0.42, 0.16)
    thick = min(1.25, 1 / math.sqrt(looks.count)) * asset.pick(1.0, 1.45, 2.3)
    back = unit(np.array(looks.back))
    knot = surface.cast(c, back[None])[0] + back * 0.016

    def sweep(P0, k, lift, spread, reach=1.0):
        """Follow the skull from each root to the knot."""
        d0 = unit(P0 - c)
        n = len(P0)
        s = np.linspace(0, 1, k) * reach
        target = unit(back + r.normal(0, spread, (n, 3)))
        w = np.arccos(np.clip((d0 * target).sum(1), -0.98, 0.999))[:, None, None]
        D = unit((np.sin((1 - s)[None, :, None] * w) * d0[:, None] + np.sin(s[None, :, None] * w) * target[:, None]) / np.sin(w))
        S = surface.cast(c, D.reshape(-1, 3)).reshape(n, k, 3)
        far = np.linalg.norm(S - c, axis=-1, keepdims=True)         # rays below the nape would land on the shoulders
        limit = np.maximum(np.linalg.norm(P0 - c, axis=1), 0.112)[:, None, None]
        S = c + (S - c) * np.minimum(1, limit / far)
        loose = (far > limit * 1.01)[..., 0]
        if loose.any():             # in the hollow of the neck: back onto the skin
            S[loose] = surface.nearest(S[loose])[0]
        # Hair lies in locks: neighbours share their height, and the headband presses them down.
        lock = 0.5 + 0.5 * noise(D * [1.6, 0.9, 1.0], 6.0, 4)
        fine = 0.5 + 0.5 * noise(D, 26.0, 5)
        rise = np.clip(s * 3.2 / max(reach, 0.3), 0, 1)[None] ** 0.8
        amount = lift[:, None] * (0.35 + 0.95 * lock * looks.mess) + 0.0016 * fine * (lift[:, None] > 0.003)
        if looks.band:
            level = np.abs(D[..., 2] / np.maximum(np.hypot(D[..., 0], D[..., 1]), 1e-3) - BAND)
            amount = 0.0012 + amount * rise * (1 - 0.85 * np.exp(-(level / 0.11) ** 2))
            amount = np.minimum(amount, 0.0035 + 0.09 * np.maximum(level - 0.16, 0))         # nothing sticks out through the band
            if looks.count != 1:        # above it fewer and longer segments cut across the skull, and pale hair shows every hole
                amount = np.maximum(amount, 0.0040 * smoothstep(0.10, 0.30, level))
        else:
            amount = (0.0012 if looks.count == 1 else 0.0042 if back[2] < 0.5 else 0.0034) + amount * rise           # long segments cut across the skull
        return S + D * amount[..., None], D

    def crown_kept(P0):
        """An old man's hair is thin on top, and one sees the skin between the strands."""
        bald = smoothstep(1.600, 1.640, P0[:, 2]) * smoothstep(0.060, 0.020, np.abs(P0[:, 0]))
        return r.random(len(P0)) > looks.thin * bald if looks.thin else np.ones(len(P0), bool)

    # Under layer that hides the skin, then looser hair above it.
    for layer, (n, low, high, spread, columns, wide, k) in enumerate(((720, 0.0006, 0.0022, 0.05, (0, 1), 0.020, 8), (520, 0.0030, 0.0065, 0.06, (1, 2, 3, 4), 0.015, 8), (330, 0.0060, 0.0110, 0.09, (4, 5, 5, 6), 0.013, 10))):
        n, k = int(n * share), asset.pick(k if looks.count == 1 or back[2] < 0.5 else k - 2, 6, 4)       # over the crown to a low knot it is a long way, and a card is straight between two points
        P0 = scalp.points(r, n * 2)
        P0 = P0[scalp.inside(P0, 0.0035) & (P0[:, 2] < looks.below) & (P0[:, 2] > looks.nape) & crown_kept(P0)][:n]
        P, D = sweep(P0, k, r.uniform(low, high, len(P0)), spread * looks.mess)
        s = np.linspace(0, 1, k)
        gather = (smoothstep(0.82, 1.0, s) * 0.62)[None, :, None]
        P = P * (1 - gather) + knot * gather
        width = thick * wide * r.uniform(0.75, 1.2, len(P0))[:, None] * np.interp(s, [0, 0.15, 0.7, 1], [0.75, 1.0, 1.0, 0.55])[None]
        cards(asset, P, width, D, r.choice(columns, len(P0)), np.array((0.22, 0.38, 0.52))[layer] + r.uniform(-0.10, 0.20, len(P0)), looks.hair_mat, roll=r.normal(0, 0.16, len(P0)))
    # A straight line from the forehead to a low knot points down; hair goes over the crown first.
    over = max(0.0, c[2] + 0.055 - knot[2]) * 2.2
    hairline(asset, V, scalp, surface, looks, lambda P: knot + np.array([0, 0, over]) * smoothstep(c[1] + 0.02, c[1] - 0.06, P[:, 1])[:, None], share)
    # Tail behind the knot, bushy and uneven.
    n = int(150 * max(share, 0.12))
    e1, e2 = frame(back)
    ang, rad = r.uniform(0, 2 * math.pi, n), np.sqrt(r.random(n))
    off = (np.cos(ang) * rad)[:, None] * e1 + (np.sin(ang) * rad)[:, None] * e2
    k = asset.pick(9, 6, 4) if looks.tail[1] <= 0.31 else asset.pick(15, 9, 5)
    s = np.linspace(0, 1, k)
    length = r.uniform(*looks.tail, n)
    fall = r.uniform(0.75, 1.15, n) * looks.droop
    T = knot - back * 0.008 + (length[:, None] * s)[..., None] * (back * 0.85 + np.array([0, 0.22, 0.16])) - np.array([0, 0, 1]) * (fall[:, None] * length[:, None] * s ** 2.0)[..., None]
    T = T + off[:, None] * (0.0085 + 0.020 * s ** 1.2)[None, :, None] + np.stack([noise(np.stack([ang * 3, np.full(n, j * 0.5), rad * 4], -1), 1.0, a) for j in range(k) for a in range(3)], -1).reshape(n, k, 3) * 0.007 * s[None, :, None]
    long_low = looks.tail[1] > 0.31 and back[2] < 0             # women's hair down to the belt: it falls at once and lies on the robe
    if long_low:
        run = length[:, None] * s
        far = 0.030 * (1 - np.exp(-run / 0.028)) + 0.010 * s
        T = knot - back * 0.008 + far[..., None] * np.array([0, 1.0, 0]) - np.array([0, 0, 1]) * np.maximum(0, run - 0.018 * (1 - np.exp(-run / 0.03)))[..., None]
        spread = 0.0085 + 0.0110 * np.sin(math.pi * np.clip(run / 0.17, 0, 1)) ** 2 * (run < 0.17) + 0.021 * smoothstep(0.17, 0.34, run)
        sway = np.stack([noise(np.stack([ang * 3, np.full(n, j * 0.5), rad * 4], -1), 1.0, a) for j in range(k) for a in range(3)], -1).reshape(n, k, 3)
        T = T + np.array([1.0, 0.45, 0.2]) * (off[:, None] * spread[..., None] + 0.006 * sway * smoothstep(0.17, 0.4, run)[..., None])
        T = surface.push_out(T.reshape(-1, 3), 0.004).reshape(T.shape)
        lie = smoothstep(1.440, 1.385, T[..., 2])                # below the collar it lies on cloth, which stands off the skin
        T = T * (1 - lie[..., None]) + surface.push_out(T.reshape(-1, 3), 0.041).reshape(T.shape) * lie[..., None]
        tied = T[int(np.argmin(rad))]                           # and once more a cord between the shoulder blades
        at = np.array([np.interp(0.17, length[int(np.argmin(rad))] * s, tied[:, a]) for a in range(3)])
        turn = np.linspace(0, 2 * math.pi, asset.pick(21, 11, 6))
        for j in range(4):
            tube(asset, at + np.stack([0.0125 * np.cos(turn), 0.0085 * np.sin(turn), 0 * turn + 0.0034 * (j - 1.5)], -1), 0.0019, "Linen", ("backtie", j), asset.pick(6, 4, 3), caps=(False, False))
    T = surface.push_out(T.reshape(-1, 3), 0.004).reshape(T.shape)
    cards(asset, T, thick * 0.012 * r.uniform(0.7, 1.2, n)[:, None] * np.interp(s, [0, .3, 1], [0.7, 1, 1.0])[None], unit(off[:, None] + 1e-4 + 0 * T), r.choice((2, 3, 4, 5), n), r.uniform(0.1, 0.9, n), looks.hair_mat, roll=r.uniform(-.6, .6, n))
    turn = np.linspace(0, 2 * math.pi, asset.pick(25, 13, 7))
    lean, tie_at, u1, u2 = back, knot, e1, e2
    if looks.tie:
        lean = unit(back * math.cos(math.radians(looks.tie)) - np.array([0, 0, 1.0]) * math.sin(math.radians(looks.tie)))
        tie_at, (u1, u2) = knot + back * 0.009 - np.array([0, 0, 0.004]), frame(lean)
    for j in range(5):
        q = tie_at + lean * (0.000 + 0.0032 * j) + (0.0115 + 0.0004 * (j % 2)) * (np.cos(turn)[:, None] * u1 + np.sin(turn)[:, None] * u2)
        tube(asset, q, 0.0018, "Rope", ("hairtie", j), asset.pick(6, 4, 3), caps=(False, False), uv_rope=True)
    # Strands that came loose at the temples, the forehead and the nape.
    rim = scalp.rim_points
    front = rim[(rim[:, 1] < c[1] + 0.02) & (rim[:, 2] > c[2] - 0.02)]
    nape = rim[(rim[:, 1] > c[1] + 0.03) & (rim[:, 2] < max(np.quantile(rim[:, 2], 0.25), looks.nape + 0.006)) & (rim[:, 2] > looks.nape)]
    for spots, n, low, high, forward in ((front, 46, 0.030, 0.080, 0.55), (nape, 70, 0.020, 0.055, 0.15)):
        n = int(n * min(1.0, looks.count * looks.mess) * asset.pick(1.0, 0.5, 0.2))
        if not len(spots):
            continue
        base = spots[r.integers(len(spots), size=n)] + r.normal(0, 0.003, (n, 3))
        q, nq = surface.nearest(base)
        k = asset.pick(9, 6, 4)
        s = np.linspace(0, 1, k)
        length = r.uniform(low, high, n) * looks.mess ** 0.5
        aim = unit(nq * 0.55 + np.stack([np.sign(q[:, 0]) * 0.35 + r.normal(0, .25, n), -forward * np.ones(n) * r.uniform(0.2, 1, n), r.normal(0.15, .25, n)], -1))
        L = q[:, None] + aim[:, None] * (length[:, None] * s * (1 - 0.35 * s))[..., None] - np.array([0, 0, 1]) * (0.75 * length[:, None] * s ** 1.8)[..., None]
        L = L + r.normal(0, 0.0015, (n, 1, 3)) * np.sin(s * 5)[None, :, None]
        L = surface.push_out(L.reshape(-1, 3), 0.0012).reshape(L.shape)
        cards(asset, L, thick * 0.0075 * r.uniform(0.5, 1.1, n)[:, None] * np.interp(s, [0, .4, 1], [0.6, 1, .9])[None], np.broadcast_to(nq[:, None], L.shape), np.full(n, 6), r.uniform(0.3, 0.9, n), looks.hair_mat, roll=r.uniform(-.5, .5, n))


def make_brows(asset, surface, joints, looks):
    if looks.brow <= 0 or asset.detail > 0:
        return
    r = rng(looks.tag, "brows", asset.detail)
    for side, sgn in (("l", 1), ("r", -1)):
        eye = joints[f"{side}-eye"]
        n = int(520 * min(1.3, looks.brow))
        u = r.beta(1.25, 1.30, n)
        x = eye[0] + sgn * (-0.0165 + 0.0415 * u)
        half = 0.0037 * looks.brow ** 0.7 * np.interp(u, [0, 0.12, 0.55, 1], [0.70, 1.0, 0.75, 0.16])
        across = np.clip(r.normal(0, 0.62, n), -1.7, 1.7)           # denser in the middle, single hairs above and below
        lift, inner, arch = looks.brow_form
        z = eye[2] + 0.0172 + lift + inner * (1 - u) ** 1.5 + (0.0050 + arch + 0.0008 * sgn) * np.sin(math.pi * np.clip(u * 0.85 + 0.05, 0, 1)) - 0.0030 * u + half * across
        root = np.array([surface.tree.ray_cast(Vector(p), Vector((0, 1, 0)))[0] for p in np.stack([x, np.full(n, eye[1] - 0.05), z], -1)])
        _, nb = surface.nearest(root)
        rise = np.interp(u, [0, .2, .55, 1], [1.5, .55, .10, -.35]) - 0.35 * across * np.interp(u, [0, .3, 1], [0.2, 1, 1])
        aim = np.stack([sgn * np.interp(u, [0, .2, 1], [0.35, 1, 1]), 0 * u, rise], -1) + r.normal(0, .13, (n, 3))
        aim = unit(aim - (aim * nb).sum(1)[:, None] * nb + nb * r.uniform(0.02, 0.22, n)[:, None])
        hairs(asset, root - nb * 0.0002, aim, r.uniform(.0040, .0085, n) * np.interp(u, [0, .15, .8, 1], [.65, 1, 1, .7]), -nb * 0.12, nb, np.full(n, 0.00015), r.uniform(0.2, 1.0, n), looks.brow_mat, k=4 if looks.count == 1 else 3, solid=False)
        # The paint gives the shadow between the hairs; the hairs themselves stand off the skin and catch the light.
        pick = r.permutation(n)[:int(n * (0.17 if looks.brow < 1.6 else 0.30))]
        s, m = np.linspace(0, 1, 4), len(pick)
        length = r.uniform(.0060, .0100, m) * np.interp(u[pick], [0, .15, .8, 1], [.70, 1, .95, .65])
        way = unit(aim[pick] + nb[pick] * 0.22)
        path = root[pick][:, None] + way[:, None] * (length[:, None] * s)[..., None] - nb[pick][:, None] * (0.30 * length[:, None] * s ** 2)[..., None] + nb[pick][:, None] * 0.00015
        cards(asset, path, np.broadcast_to(0.0021 * r.uniform(0.7, 1.2, m)[:, None], (m, 4)), np.broadcast_to(nb[pick][:, None], path.shape), np.full(m, 6), r.uniform(0.15, 0.6, m), looks.hair_mat, roll=r.normal(0, 0.25, m))


def make_stubble(asset, surface, joints, looks):
    """Four days of beard: short hairs on the chin, the upper lip and thinly along the jaw."""
    if max(looks.beard) <= 0 or asset.detail > 0:
        return
    r = rng(looks.tag, "stubble")
    head_z = joints["l-eye"][2]
    n = 10500 if looks.count == 1 else 5000
    D = unit(np.stack([r.uniform(-0.75, 0.75, n), -np.ones(n), r.uniform(-1.25, -0.15, n)], -1))
    c = np.array([0, -0.045, head_z - 0.035])
    P = surface.cast(c, D)
    _, N = surface.nearest(P)
    grown = np.clip(beard(P, joints, looks), 0, 1)
    keep = r.random(n) < grown * 0.55 * smoothstep(0.08, 0.20, grown)           # single hairs further out look like scratches
    P, N = P[keep], N[keep]
    n = len(P)
    aim = np.stack([np.sign(P[:, 0]) * 0.25 + r.normal(0, .25, n), r.normal(0, .2, n), np.full(n, -1.0) + r.normal(0, .25, n)], -1)
    aim = unit(aim - (aim * N).sum(1)[:, None] * N + N * r.uniform(0.15, 0.50, n)[:, None])
    fine = 0.00017 if looks.count == 1 else 0.00022
    hairs(asset, P - N * 0.0003, aim, r.gamma(4.0, 0.00055, n) * looks.beard_length + 0.0005, -N * 0.15, N, np.full(n, fine), r.uniform(0.0, 0.7, n), looks.brow_mat, k=3, solid=False)


def make_beard(asset, surface, joints, looks):
    """A beard that has been let grow hangs in strands. Shorter ones are only painted, see make_stubble()."""
    if looks.beard_length < 2 or asset.detail > 1:
        return
    r = rng(looks.tag, "beard", asset.detail)
    head_z = joints["l-eye"][2]
    n = asset.pick(2600, 1000)
    D = unit(np.stack([r.uniform(-0.75, 0.75, n), -np.ones(n), r.uniform(-1.25, -0.15, n)], -1))
    P = surface.cast(np.array([0, -0.045, head_z - 0.035]), D)
    _, N = surface.nearest(P)
    grown = np.clip(beard(P, joints, looks), 0, 1.4)
    lip = (P[:, 2] > head_z - 0.070) & (np.abs(P[:, 0]) < 0.034)
    keep = (r.random(n) < grown * np.where(lip, 0.9, 0.42)) & (grown > 0.32) & (lip | (P[:, 2] < head_z - 0.080))      # long hairs on a cheek look like scratches
    P, N, grown, lip = P[keep], N[keep], grown[keep], lip[keep]
    n, k = len(P), asset.pick(6, 4)
    length = looks.beard_length * 0.0062 * (0.35 + 0.75 * grown) * r.uniform(0.6, 1.15, n) * np.where(lip, 0.55, 1.0)
    aim = np.stack([np.sign(P[:, 0]) * np.where(lip, 0.75, 0.10) + r.normal(0, .22, n), r.normal(-0.10, .15, n), np.full(n, -1.0)], -1)
    aim = unit(aim - np.minimum((aim * N).sum(1), 0)[:, None] * N + N * r.uniform(0.10, 0.40, n)[:, None])
    s = np.linspace(0, 1, k)
    path = P[:, None] + aim[:, None] * (length[:, None] * s)[..., None] + np.array([0, 0.10, -0.45]) * (length[:, None] * s ** 2)[..., None]
    path = path + (r.normal(0, 0.10, (n, 3)) * length[:, None])[:, None] * np.sin(s * 4)[None, :, None]
    path = surface.push_out(path.reshape(-1, 3), 0.0006).reshape(path.shape)
    cards(asset, path, asset.pick(1.0, 1.6) * 0.0050 * r.uniform(0.7, 1.2, n)[:, None] * np.interp(s, [0, .4, 1], [0.8, 1, 0.75])[None], np.broadcast_to(N[:, None], path.shape), r.choice((4, 5, 5, 6), n), r.uniform(0.15, 0.85, n), looks.hair_mat, roll=r.normal(0, 0.35, n))


def beard(P, joints, looks):
    """Share of beard growth at the points P."""
    a, b, d, e = looks.beard
    z = joints["l-eye"][2]
    x, h = P[:, 0], P[:, 2] - z
    chin = a * np.exp(-((x / 0.026) ** 2 + ((h + 0.104) / 0.017) ** 2))
    lip = b * np.exp(-((np.abs(x) - 0.015) / 0.013) ** 2 - ((h + 0.060 + 0.25 * np.maximum(np.abs(x) - 0.012, 0)) / 0.0055) ** 2)
    side = smoothstep(0.045, 0.062, np.abs(x)) * smoothstep(-0.012, -0.040, h) * smoothstep(-0.115, -0.095, h) * smoothstep(0.012, -0.004, P[:, 1])
    jaw = d * np.maximum(np.exp(-((h + 0.112) / 0.024) ** 2) * smoothstep(0.085, 0.058, np.abs(x)), 0.85 * side)
    goatee = e * np.exp(-((x / 0.010) ** 2 + ((h + 0.089) / 0.006) ** 2))
    return np.maximum.reduce([chin, lip, jaw, goatee]) * (0.65 + 0.5 * noise(P, 90.0, 6))


def make_band(asset, surface, looks):
    """A folded cotton cloth around the brow, knotted at the back."""
    cloth = looks.band
    c = head_centre(0.012)
    n, m = asset.pick((97, 13), (49, 7), (25, 4))
    th = np.linspace(0, 2 * math.pi, n)
    f = np.linspace(-0.5, 0.5, m)
    D = unit(np.stack([np.cos(th), np.sin(th), BAND + 0.035 * np.sin(2 * th + 0.6) * 0.4 - 0.02 * np.sin(th)], -1))
    wide = 0.034 + 0.004 * noise(np.stack([np.cos(th), np.sin(th), 0 * th], -1), 2.0, 3)
    wide[-1] = wide[0]
    S = surface.cast(c, D)
    up = np.array([0, 0, 1.0]) - D * D[:, 2:3]
    up = unit(up)
    G = S[:, None] + up[:, None] * (f[None] * wide[:, None])[..., None]
    q, nq = surface.nearest(G.reshape(-1, 3))
    G, N = q.reshape(G.shape), nq.reshape(G.shape)
    hairy = smoothstep(-0.092, -0.050, G[..., 1]) * 0.0098 + 0.0016 + 0.0020 * smoothstep(0.0, 0.5, f)[None] * smoothstep(0.02, -0.09, G[..., 1])
    ring = np.stack(np.broadcast_arrays(np.cos(th)[:, None], np.sin(th)[:, None], f[None] * 0), -1)
    phase = f[None] * 3.1 + 0.55 * noise(ring, 1.7, 8) + 0.25
    fold = phase - np.floor(phase)                                  # three pleats that wander along the band
    crumple = 0.0009 * noise(np.concatenate([ring[..., :2] * 0.09, f[None, :, None] * 0.034 + 0 * ring[..., :1]], -1), 75.0, 9)
    height = hairy + 0.0030 * fold ** 0.6 + crumple + 0.0012 * (1 - np.abs(2 * f)[None] ** 4)
    G = G + N * height[..., None]
    G[-1] = G[0]
    G = G[:, ::-1] if (np.cross(np.gradient(G, axis=0), np.gradient(G, axis=1)) * N).sum() < 0 else G
    uv = np.stack(np.broadcast_arrays(th[:, None] * 0.095, f[None] * 0.05), -1) / 0.13
    sweat = np.clip(0.22 + 0.25 * smoothstep(0.1, -0.5, f)[None] + 0.45 * fbm(G, 18.0, 4, 5), 0, 0.85).reshape(-1)
    crease = np.clip(0.75 - 0.75 * np.exp(-(fold / 0.10) ** 2) - 0.2 * np.exp(-((1 - fold) / 0.05) ** 2), 0, 1).reshape(-1)
    slab(asset, G, 0.0022, uv, cloth, tone=np.concatenate([crease, crease]), dirt=np.concatenate([sweat, sweat]))
    # Knot and ends.
    k = int(n * 0.21)
    at = G[k].mean(0) + D[k] * 0.006
    t = np.linspace(0, 1, 15)
    e1, e2 = unit(np.cross(D[k], [0, 0, 1])), D[k]
    for j, (a, b) in enumerate(((1.0, 0.35), (0.35, 1.0))):
        w = 2 * math.pi * np.linspace(0, 1, 15)
        loop = at + e2 * 0.004 + np.cos(w)[:, None] * e1 * 0.009 * a + np.sin(w)[:, None] * np.array([0, 0, 1]) * 0.011 * b
        tube(asset, loop, 0.0062, cloth, ("knot", j), asset.pick(9, 5, 3), 0.0012, caps=(False, False), tone=0.4, dirt=0.35)
    for j, (lean, length) in enumerate(((0.035, 0.125), (-0.022, 0.095))):
        mid = at + e2 * (0.008 + 0.020 * np.sin(t * 2.6))[:, None] + e1 * (lean * t)[:, None] - np.array([0, 0, 1]) * (length * t ** 1.25)[:, None]
        w = np.linspace(-0.5, 0.5, 9) * 0.036
        ripple = 0.0040 * np.sin(w / 0.036 * 9 + 2 * t[:, None] + j)
        P = mid[:, None] + e1 * (w[None] * (0.35 + 0.75 * t[:, None]))[..., None] + e2 * ripple[..., None]
        P = surface.push_out(P.reshape(-1, 3), 0.009).reshape(P.shape)
        slab(asset, P, 0.0013, np.stack(np.broadcast_arrays(w[None], t[:, None] * length), -1) / 0.13, cloth, tone=0.45, dirt=0.35)


def trim_lashes(me, surface, joints, less=0.55):
    """The lower lashes of the asset are as long as the upper ones; nobody's are."""
    V = np.array([v.co for v in me.vertices])
    q, _ = surface.nearest(V)
    eye = np.where(V[:, :1] > 0, joints["l-eye"][None], joints["r-eye"][None])
    low = smoothstep(0.001, -0.003, V[:, 2] - eye[:, 2])
    V = q + (V - q) * (0.90 - less * low)[:, None]
    me.vertices.foreach_set("co", V.ravel())
    me.update()


# Eyes ------------------------------------------------------------------------------------------------------------------------
def eyeballs(old):
    """Centre and radius of MakeHuman's two eyes, the left one first."""
    P = np.array([v.co for v in old.vertices])
    out = []
    for s in (1, -1):
        mine = P[P[:, 0] * s > 0]
        lo, hi = mine.min(0), mine.max(0)
        R = (hi[2] - lo[2]) / 2
        out.append((np.array([(lo[0] + hi[0]) / 2, lo[1] + R + 0.0006, (lo[2] + hi[2]) / 2]), float(R)))
    return out


def make_eyes(old, face, fine=True, near=False):
    """Eyeballs in place of MakeHuman's, both looking 1.2 m ahead. One closed surface with the bulge of the cornea: the iris lies
    behind it only in the material (M_HataEye), because a see-through shell would keep the whole body from being drawn by Nanite.
    Red in the mask is the share of the sky that lids and brows leave to a point: without it the white glows."""
    rings, sides = (19, 32) if fine else (13, 20)
    inner = 10 if fine else 7
    V, F, uv = [], [], []
    for s, (centre, R) in zip((1, -1), eyeballs(old)):
        turn = -s * math.asin(abs(centre[0]) / 1.2)
        spin = np.array([[math.cos(turn), -math.sin(turn), 0], [math.sin(turn), math.cos(turn), 0], [0, 0, 1]])
        q = np.concatenate([np.linspace(0, IRIS + 0.05, inner), IRIS + 0.05 + (0.935 - IRIS) * np.linspace(0, 1, rings - inner + 1)[1:] ** 0.9])       # distance from the axis in eye radii
        th = np.linspace(0, 2 * math.pi, sides, endpoint=False)
        bulge = 0.150 * np.clip(1 - (q / (IRIS + 0.05)) ** 2, 0, 1) ** 1.15
        h = np.sqrt(np.maximum(1 - q ** 2, 0)) + bulge
        G = np.stack(np.broadcast_arrays(q[:, None] * np.cos(th), -h[:, None], q[:, None] * np.sin(th)), -1) * R
        base = len(V)
        V += list((G.reshape(-1, 3) @ spin.T) + centre)
        i, j = np.meshgrid(np.arange(rings - 1), np.arange(sides), indexing="ij")
        f = np.stack([i * sides + j, (i + 1) * sides + j, (i + 1) * sides + (j + 1) % sides, i * sides + (j + 1) % sides], -1).reshape(-1, 4)
        plane = np.stack([G[..., 0], G[..., 2]], -1).reshape(-1, 2) / R * 0.5 * np.array([s, 1]) + 0.5
        F += (f + base).tolist()
        uv.append(plane[f.reshape(-1)])
    V = np.array(V)
    balls_end, slot = len(V), "MI_NearEye" if near else "MI_SakichiEye"
    if near:
        more, faces, corners, lit = character_near.wet_edges(face, eyeballs(old), fine)
        V, F = np.concatenate([V, more]), F + [[v + balls_end for v in f] for f in faces]
        uv += [np.array(corners, float).reshape(-1, 2)]
    me = bpy.data.meshes.new("Eyes")
    me.from_pydata(V.tolist(), [], F)
    me.uv_layers.new(name="UVMap").data.foreach_set("uv", np.concatenate(uv).astype(np.float32).ravel())
    me.materials.append(bpy.data.materials.get(slot) or bpy.data.materials.new(slot))
    N = np.empty(len(V) * 3)
    me.vertices.foreach_get("normal", N)
    N = N.reshape(-1, 3)
    r = rng("sky")
    way = unit(r.normal(0, 1, (160, 3)))
    seen = np.zeros(len(V))
    for i in range(len(V)):
        share = way @ N[i]
        total = 0.0
        for d, w in zip(way[share > 0.05], share[share > 0.05]):
            lashes = 0.55 if d[2] > 0.10 else 0.85              # the lash cards are thin, but they take their part of the sky
            total += 0 if face.tree.ray_cast(Vector(V[i] + N[i] * 0.0004), Vector(d), 0.045)[0] is not None else w * lashes
        seen[i] = total / share[share > 0.05].sum()
    if near:
        seen[balls_end:] = lit
    mask = me.color_attributes.new("Mask", "BYTE_COLOR", "CORNER")
    loops = np.array([v for f in F for v in f])
    rgba = np.zeros((len(loops), 4), np.float32)
    rgba[:, 0], rgba[:, 2], rgba[:, 3] = seen[loops], 0.5, 1
    mask.data.foreach_set("color", rgba.ravel())
    bm = bmesh.new()
    bm.from_mesh(me)
    bmesh.ops.remove_doubles(bm, verts=[v for v in bm.verts], dist=1e-7)        # the rings that start in one point
    bm.to_mesh(me)
    bm.free()
    me.update()
    return me


# Skin ------------------------------------------------------------------------------------------------------------------------
def split_head_uv(me):
    """Second UV layer in which the head fills a texture of its own and the hands take its old place. Returns the mask of head faces."""
    old = np.empty(len(me.loops) * 2)
    me.uv_layers[0].data.foreach_get("uv", old)
    old = old.reshape(-1, 2)
    start = np.array([p.loop_start for p in me.polygons])
    count = np.array([p.loop_total for p in me.polygons])
    mid = np.stack([np.add.reduceat(old[:, k], start) / count for k in (0, 1)], -1)
    # The end of one arm reaches into the same rectangle of the layout, so the place on the body decides as well.
    centre = np.array([p.center for p in me.polygons])
    head = (mid[:, 0] > HEAD_UV[0]) & (mid[:, 1] > HEAD_UV[1]) & (np.abs(centre[:, 0]) < 0.16) & (centre[:, 2] > 1.25)
    new = old.copy()
    loops = np.repeat(head, count)
    new[loops] = np.clip((old[loops] - HEAD_UV[:2]) / HEAD_UV[2:], 0.001, 0.999)
    reach = np.abs(centre[:, 0]) > 0.30 * np.ptp(centre[:, 0]) / 1.1
    for side, (x0, y0) in ((0, (0.648, 0.150)), (1, (0.648, 0.490))):         # one above the other
        left = HANDS_UV[0] + side * 0.2075
        hand = reach & (mid[:, 1] < HANDS_UV[1] + HANDS_UV[3]) & (mid[:, 0] > left) & (mid[:, 0] < left + 0.2075)
        loops = np.repeat(hand, count)
        new[loops] = (old[loops] - [left, HANDS_UV[1]]) * 1.68 + [x0, y0]
    layer = me.uv_layers.new(name="Out")
    layer.data.foreach_set("uv", new.astype(np.float32).ravel())
    return head


def paint_hairs(D, size, me, head_faces, strokes, colour):
    """Draw the hairs in `strokes` into the head texture, each as wide as it is, blurred over its pixels."""
    if not strokes:
        return
    me.calc_loop_triangles()
    tris = [t for t in me.loop_triangles if head_faces[t.polygon_index]]
    V, uv = np.array([v.co for v in me.vertices]), np.empty(len(me.loops) * 2)
    me.uv_layers.active.data.foreach_get("uv", uv)
    corner, loops = np.array([t.vertices for t in tris]), np.array([t.loops for t in tris])
    tree = BVHTree.FromPolygons(V.tolist(), corner.tolist())
    uv = uv.reshape(-1, 2) * size
    ink = np.zeros(size * size)
    for P, width in strokes:
        n, k = P.shape[:2]
        hits = [tree.find_nearest(Vector(p)) for p in P.reshape(-1, 3)]
        q, f = np.array([h[0] for h in hits]), np.array([h[2] for h in hits])
        a, b, c = (V[corner[f, j]] for j in range(3))
        area = np.cross(b - a, c - a)
        whole = np.maximum((area * area).sum(1), 1e-18)
        wb, wc = (np.cross(q - a, c - a) * area).sum(1) / whole, (np.cross(b - a, q - a) * area).sum(1) / whole
        T = (uv[loops[f, 0]] * (1 - wb - wc)[:, None] + uv[loops[f, 1]] * wb[:, None] + uv[loops[f, 2]] * wc[:, None]).reshape(n, k, 2)
        s = np.linspace(0, k - 1.001, 28)
        i, g = s.astype(int), (s % 1)[None, :, None]
        line = T[:, i] * (1 - g) + T[:, i + 1] * g
        run = np.linalg.norm(np.diff(T, axis=1), axis=2)
        real = np.linalg.norm(np.diff(P, axis=1), axis=2)
        scale = np.median(run / np.maximum(real, 1e-9), axis=1)              # pixels per metre
        ok = run.max(1) < 60                                                 # not across a seam
        weight = (width * scale * run.sum(1) / 28)[:, None] * (1 - 0.6 * s / (k - 1))[None]
        line, weight = line[ok].reshape(-1, 2), weight[ok].ravel()
        base = np.floor(line).astype(int)
        for dx in range(-1, 3):
            for dy in range(-1, 3):
                at = base + [dx, dy]
                r2 = ((at + 0.5 - line) ** 2).sum(1)
                inside = ((at >= 0) & (at < size)).all(1)
                np.add.at(ink, at[inside, 1] * size + at[inside, 0], (weight * np.exp(-r2 / 0.9) / (0.9 * math.pi))[inside])
    ink = (1 - np.exp(-1.05 * ink))[:, None]
    D[:, :3] = D[:, :3] * (1 - ink) + np.asarray(colour) ** (1 / 2.2) * ink


def bake_skin(body, joints, textures, source_file, scalp_ids, looks, eyes, face, strokes=(), sizes=(2048, 2048), samples=24, layers=None):
    """Bake tan, veins, nails, dirt, pores, lines and occlusion into T_<tag>Skin_* (body) and T_<tag>Head_* (head).

    `eyes`: centre and radius of both eyeballs; `face`: the surface of the head; `sizes`: width of the body's and of the head's textures. What Blender has baked is
    kept in the file `layers`; if that is there already, only character_face.weather() and the hairs are painted again."""
    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    prefs = bpy.context.preferences.addons["cycles"].preferences
    prefs.compute_device_type = "METAL" if sys.platform == "darwin" else "NONE"
    prefs.get_devices()
    scene.cycles.device = "GPU" if sys.platform == "darwin" else "CPU"
    scene.cycles.samples = samples
    me = body.data
    V = np.empty(len(me.vertices) * 3)
    me.vertices.foreach_get("co", V)
    V = V.reshape(-1, 3)
    # Hair shadow on the scalp and beard shadow, painted per vertex and roughened in the shader.
    e = np.empty(len(me.edges) * 2, np.int32)
    me.edges.foreach_get("vertices", e)
    e = e.reshape(-1, 2)
    grow = np.zeros(len(V))
    grow[list(scalp_ids)] = 1.0
    if looks.pate:
        grow[[i for i in scalp_ids if shaved(V[i])]] = 0.16         # a day's growth
    crown = np.zeros(len(V))
    if looks.bald:                      # an old man's wreath of hair: skin above it and between its hairs
        crown[list(scalp_ids)] = 1.0
        grow *= smoothstep(looks.below + 0.004, looks.below - 0.030, V[:, 2])
        grow[[i for i in scalp_ids if shaved(V[i])]] = 0.0
    if looks.thin:
        grow *= 1 - 0.75 * looks.thin * smoothstep(1.600, 1.640, V[:, 2]) * smoothstep(0.060, 0.020, np.abs(V[:, 0]))
    degree = np.maximum(np.bincount(e.ravel(), minlength=len(V)), 1)
    for _ in range(3):
        total = np.zeros(len(V))
        np.add.at(total, e[:, 0], grow[e[:, 1]])
        np.add.at(total, e[:, 1], grow[e[:, 0]])
        grow = 0.4 * grow + 0.6 * total / degree
        if looks.bald:
            total = np.zeros(len(V))
            np.add.at(total, e[:, 0], crown[e[:, 1]])
            np.add.at(total, e[:, 1], crown[e[:, 0]])
            crown = 0.4 * crown + 0.6 * total / degree
    nail = np.zeros(len(V))
    for group in ("fingernails", "toenails"):
        index = body.vertex_groups[group].index
        for v in me.vertices:
            for g in v.groups:
                if g.group == index:
                    nail[v.index] = max(nail[v.index], g.weight)
    lips = np.zeros(len(V))
    index = body.vertex_groups["lips"].index
    for v in me.vertices:
        lips[v.index] = max((g.weight for g in v.groups if g.group == index), default=0.0)
    forearm = np.zeros(len(V))          # 1 from the fingers to the elbow, 0 above it
    for s, side in ((1, "l"), (-1, "r")):
        elbow, wrist = joints[f"{side}-elbow"], joints[f"{side}-hand"]
        along = ((V - elbow) @ (wrist - elbow)) / np.dot(wrist - elbow, wrist - elbow)
        forearm = np.maximum(forearm, smoothstep(-0.16, 0.10, along) * (V[:, 0] * s > 0.27))
    ink = np.zeros(len(V))              # 1 at the tips of the fingers, 0 from the second joint on
    for s, side in ((1, "l"), (-1, "r")) if looks.ink else ():
        for finger in range(1, 6) if not looks.neat else range(1, 4) if side == "r" else ():
            knuckle, tip = joints[f"{side}-finger-{finger}-2"], joints[f"{side}-finger-{finger}-4"]
            far = tip - knuckle
            along = ((V - knuckle) @ far) / np.dot(far, far)
            low = -0.75 if looks.neat and finger > 1 else 0.0                 # over folded hands one sees no more than the first joint of a finger
            off = np.linalg.norm(V - knuckle - np.clip(along, low, 1.2)[:, None] * far, axis=1)
            start = low - 0.05 if side == "r" and finger < 4 else 0.22        # the three fingers that hold the brush
            ink = np.maximum(ink, smoothstep(start, start + 0.55, along) * (off < 0.014))
    for name, values in (("Forearm", forearm), *((("Ink", ink),) if looks.ink else ()), ("Lips", lips), ("Scalp", grow * (0.35 if looks.hair == "none" else 1.0)), ("Beard", np.where(V[:, 2] > 1.35, beard(V, joints, looks), 0)), ("Nail", nail)):
        me.attributes.new(name, "FLOAT", "POINT").data.foreach_set("value", values.astype(np.float32))
    if looks.bald:
        me.attributes.new("Crown", "FLOAT", "POINT").data.foreach_set("value", crown.astype(np.float32))
    source_uv = me.uv_layers[0].name
    head_faces = split_head_uv(me)
    me.uv_layers.active = me.uv_layers["Out"]
    z0 = joints["l-eye"][2]
    m, mix = hata_materials._math, hata_materials._mix
    knuckles = []
    for side in "lr":
        wrist, middle = joints[f"{side}-hand"], joints[f"{side}-finger-3-1"]
        spread = joints[f"{side}-finger-5-1"] - joints[f"{side}-finger-2-1"]
        back = unit(np.cross(middle - wrist, spread)) * (1 if side == "l" else -1)
        back = back if back[2] > 0 else -back
        for finger in range(1, 6):
            for k in (2, 3):
                here, along = joints[f"{side}-finger-{finger}-{k}"], joints[f"{side}-finger-{finger}-{k + 1}"] - joints[f"{side}-finger-{finger}-{k - 1}"]
                knuckles.append((here + back * 0.006, unit(along), 0.0085 if k == 2 else 0.0065))
    hands = [(joints[f"{side}-hand"] * 0.35 + joints[f"{side}-finger-3-1"] * 0.65, unit(joints[f"{side}-finger-3-1"] - joints[f"{side}-hand"])) for side in "lr"]

    def build(name, is_head):
        mat = bpy.data.materials.new(name)
        mat.use_nodes = True
        t = mat.node_tree
        out = next(n for n in t.nodes if n.type == "OUTPUT_MATERIAL")
        bsdf = next(n for n in t.nodes if n.type == "BSDF_PRINCIPLED")
        source, uv = t.nodes.new("ShaderNodeTexImage"), t.nodes.new("ShaderNodeUVMap")
        source.image = bpy.data.images.load(str(source_file), check_existing=True)
        uv.uv_map = source_uv
        t.links.new(uv.outputs[0], source.inputs[0])
        place = t.nodes.new("ShaderNodeTexCoord").outputs["Object"]
        split = t.nodes.new("ShaderNodeSeparateXYZ")
        t.links.new(place, split.inputs[0])
        x, _, z = split.outputs

        def grain(scale, detail=6.0, stretch=(1, 1, 1), warp=0.0):
            node, mapping = t.nodes.new("ShaderNodeTexNoise"), t.nodes.new("ShaderNodeMapping")
            node.inputs["Scale"].default_value, node.inputs["Detail"].default_value, node.inputs["Distortion"].default_value = scale, detail, warp
            mapping.inputs["Scale"].default_value = stretch
            t.links.new(place, mapping.inputs[0])
            t.links.new(mapping.outputs[0], node.inputs["Vector"])
            return node.outputs[0]

        def cells(scale, feature="F1"):
            node = t.nodes.new("ShaderNodeTexVoronoi")
            node.feature = feature
            node.inputs["Scale"].default_value = scale
            t.links.new(place, node.inputs["Vector"])
            return node

        def ball(centre, r0, r1, squash=(1, 1, 1)):
            """1 inside r0, falling to 0 at r1."""
            node, mapping = t.nodes.new("ShaderNodeVectorMath"), t.nodes.new("ShaderNodeMapping")
            node.operation = "DISTANCE"
            mapping.inputs["Scale"].default_value = squash
            t.links.new(place, mapping.inputs[0])
            t.links.new(mapping.outputs[0], node.inputs[0])
            node.inputs[1].default_value = tuple(np.array(centre) * squash)
            return m(t, "SUBTRACT", 1.0, m(t, "DIVIDE", m(t, "SUBTRACT", node.outputs["Value"], r0), r1 - r0, clamp=True), clamp=True)

        def attribute(key):
            node = t.nodes.new("ShaderNodeAttribute")
            node.attribute_name = key
            return node.outputs["Fac"]

        def tint(colour, share, by):
            return mix(t, share, colour, mix(t, 1.0, colour, by, "MULTIPLY"))

        def ramp(value, low, high):
            return m(t, "DIVIDE", m(t, "SUBTRACT", value, low), high - low, clamp=True)

        times = lambda *v: v[0] if len(v) == 1 else m(t, "MULTIPLY", v[0], times(*v[1:]))
        colour = mix(t, 1.0, source.outputs[0], looks.tan, "MULTIPLY")
        if is_head and looks.bald:      # the photograph shows the shadow of cut hair there
            colour = mix(t, ramp(attribute("Crown"), 0.10, 0.85), colour, looks.bald)
        # Skin is never one colour: blood, melanin and sun change it from centimetre to centimetre.
        colour = tint(colour, times(ramp(grain(34, 5), 0.42, 0.68), 0.55), (1.02, 0.80, 0.76))
        colour = tint(colour, times(ramp(grain(21, 6, (1, 1, 1.3)), 0.45, 0.70), 0.60), (0.80, 0.80, 0.74))
        colour = tint(colour, times(ramp(grain(260, 3), 0.50, 0.75), 0.42), (0.80, 0.70, 0.66))
        if is_head:
            for centre, r0, r1, by, amount in (((0.046, -0.112, z0 - 0.034), 0.004, 0.036, (1.0, 0.78, 0.74), 0.50), ((-0.046, -0.112, z0 - 0.036), 0.004, 0.040, (1.0, 0.77, 0.73), 0.58),
                                               ((0, -0.160, z0 - 0.036), 0.002, 0.022, (1.0, 0.72, 0.68), 0.70), ((0.078, 0.0, z0 - 0.02), 0.01, 0.040, (1.0, 0.74, 0.70), 0.6), ((-0.078, 0.0, z0 - 0.02), 0.01, 0.040, (1.0, 0.74, 0.70), 0.6),
                                               ((0, -0.125, z0 + 0.055), 0.01, 0.060, (0.90, 0.84, 0.74), 0.6)):
                colour = tint(colour, times(ball(centre, r0, r1), amount), by)
            for s in (1, -1):       # tired, shaded lids
                colour = tint(colour, times(ball((s * 0.031, -0.135, z0 - 0.013), 0.002, 0.019, (0.7, 1, 1.5)), 0.75), (0.74, 0.62, 0.64))
                colour = tint(colour, times(ball((s * 0.031, -0.135, z0 + 0.009), 0.002, 0.018, (0.7, 1, 1.4)), 0.55), (0.80, 0.68, 0.64))
                colour = tint(colour, times(ball((s * 0.029, -0.130, z0 + 0.0195 + looks.brow_form[0]), 0.002, 0.018, (0.55, 1, 2.2)), ramp(grain(1100, 3), 0.38, 0.62), 0.40 * min(1, looks.brow)), (0.40, 0.34, 0.31))        # skin under the brows
            lips = ramp(m(t, "ADD", attribute("Lips"), m(t, "MULTIPLY_ADD", grain(420, 4), 0.50, -0.25)), 0.62, 1.02)
            colour = tint(colour, times(lips, 0.72 * looks.lips), (0.96, 0.66, 0.64) if looks.tag in SOFT_LIPS else (0.80, 0.60, 0.59))
            colour = tint(colour, times(lips, ramp(grain(330, 3, (3.2, 1, 0.45)), 0.46, 0.62), 0.50), (0.72, 0.62, 0.60))
            rim = None                  # wet, reddish edge of the lids and the inner corner
            for centre, radius in eyes:
                near = ball(centre, radius * 1.010, radius * 1.075)
                rim = near if rim is None else m(t, "MAXIMUM", rim, near)
            colour = tint(colour, times(rim, 0.60), (0.86, 0.50, 0.46))
            speck = m(t, "MULTIPLY", ramp(m(t, "SUBTRACT", 1.0, cells(185).outputs["Distance"]), 0.80, 0.95), ramp(grain(55, 3), 0.50, 0.62))
            colour = tint(colour, times(speck, 0.55, ball((0, -0.14, z0 - 0.02), 0.05, 0.085)), (0.50, 0.36, 0.28))
            for spot, size_mm in (((0.0405, -0.118, z0 - 0.050), 1.3), ((-0.021, -0.139, z0 - 0.088), 1.0), ((0.058, -0.070, z0 - 0.075), 1.1)):
                colour = mix(t, times(ball(spot, size_mm * 0.0006, size_mm * 0.0014), 0.85), colour, (0.055, 0.028, 0.018))
            stubble = times(attribute("Beard"), ramp(m(t, "SUBTRACT", 1.0, cells(1250).outputs["Distance"]), 0.62, 0.86))        # one dark dot per root
            colour = mix(t, times(attribute("Beard"), 0.22), colour, (0.120, 0.098, 0.090))
            colour = mix(t, times(stubble, 0.55), colour, (0.030, 0.024, 0.022))
            # The scalp shows between the roots along the hairline: streaks as fine as hair, not a painted edge.
            root = m(t, "ADD", m(t, "MULTIPLY", grain(1100, 2, (1.0, 0.30, 0.45)), 0.65), m(t, "MULTIPLY", grain(190, 4), 0.35))
            within = m(t, "MULTIPLY", ramp(attribute("Scalp"), 0.78, 0.97), 0.9)       # further in, no skin between them
            scalp = ramp(m(t, "ADD", m(t, "ADD", attribute("Scalp"), within), m(t, "MULTIPLY_ADD", root, 1.7, -0.85)), 0.34, 0.92)
            if looks.scar:
                points = [np.array([sx, z0 + sz]) for sx, sz in looks.scar]
                cut = None
                for a, b in zip(points, points[1:]):         # distance to each stretch of the line in the plane of the face
                    d = (b - a) / np.dot(b - a, b - a)
                    px, pz = m(t, "SUBTRACT", x, float(a[0])), m(t, "SUBTRACT", z, float(a[1]))
                    f = m(t, "ADD", m(t, "MULTIPLY", px, float(d[0])), m(t, "MULTIPLY", pz, float(d[1])), clamp=True)
                    qx, qz = m(t, "SUBTRACT", px, m(t, "MULTIPLY", f, float((b - a)[0]))), m(t, "SUBTRACT", pz, m(t, "MULTIPLY", f, float((b - a)[1])))
                    far = m(t, "POWER", m(t, "ADD", m(t, "MULTIPLY", qx, qx), m(t, "MULTIPLY", qz, qz)), 0.5)
                    cut = far if cut is None else m(t, "MINIMUM", cut, far)
                cut = m(t, "SUBTRACT", 1.0, ramp(m(t, "ADD", cut, m(t, "MULTIPLY_ADD", grain(240, 3), 0.0022, -0.0011)), 0.0006, 0.0030), clamp=True)
                cut = times(cut, ball((0, -0.16, z0 - 0.02), 0.10, 0.12))
                colour = mix(t, times(cut, 0.55, ramp(grain(150, 3), 0.25, 0.55)), colour, tuple(0.95 * v * w for v, w in zip((0.66, 0.36, 0.30), looks.tan)))
            if looks.pate and not looks.bald:          # shaved every few days: never as rosy as a face
                colour = tint(colour, times(ramp(z, z0 + 0.052, z0 + 0.088), 0.90), (0.74, 0.86, 0.90))
            share, paint = dict(HairOld=(0.86, (0.38, 0.375, 0.365)), HairGrey=(0.96, (0.098, 0.104, 0.108))).get(looks.hair_mat, (0.985, (0.0075, 0.0068, 0.0064)))
            if looks.bald:          # thin white hair over skin, not white paint
                share, paint = 0.50, tuple(0.55 * v + 0.13 for v in looks.bald)
            colour = mix(t, times(scalp, share), colour, paint)
        limbs = m(t, "SUBTRACT", 1.0, ramp(z, 0.95, 1.20))
        if not is_head:
            joints_fold, joints_red = None, None
            for point, along, radius in knuckles:
                near = ball(point, radius * 0.45, radius * 1.25)
                place_along = t.nodes.new("ShaderNodeVectorMath")
                place_along.operation = "DOT_PRODUCT"
                t.links.new(place, place_along.inputs[0])
                place_along.inputs[1].default_value = tuple(float(v) for v in along)
                stripe = m(t, "FRACT", m(t, "MULTIPLY", m(t, "ADD", place_along.outputs["Value"], m(t, "MULTIPLY_ADD", grain(210, 3), 0.0030, 5.0)), 1 / 0.0021))
                fold = times(near, m(t, "SUBTRACT", 1.0, ramp(m(t, "ABSOLUTE", m(t, "SUBTRACT", stripe, 0.5)), 0.04, 0.24)))
                joints_fold = fold if joints_fold is None else m(t, "MAXIMUM", joints_fold, fold)
                joints_red = near if joints_red is None else m(t, "MAXIMUM", joints_red, near)
            vein = None
            for point, along in hands:
                stretched = grain(44, 1, (1.0, 0.8, 0.40), 0.15)
                ridge = m(t, "SUBTRACT", 1.0, ramp(m(t, "ABSOLUTE", m(t, "SUBTRACT", stretched, 0.5)), 0.0, 0.045))
                ridge = times(ridge, ball(point + np.array([0, 0, 0.012]), 0.022, 0.046))
                vein = ridge if vein is None else m(t, "MAXIMUM", vein, ridge)
            colour = tint(colour, times(joints_red, 0.55), (0.90, 0.66, 0.60))
            chafed = None
            for start, stop, share in looks.ropes:
                for side in "lr":
                    a, b = joints[f"{side}-{start}"], joints[f"{side}-{stop}"]
                    along = unit(b - a)
                    place_on = t.nodes.new("ShaderNodeVectorMath")
                    place_on.operation = "DOT_PRODUCT"
                    t.links.new(place, place_on.inputs[0])
                    place_on.inputs[1].default_value = tuple(float(v) for v in along)
                    middle = a + (b - a) * share
                    off = m(t, "ABSOLUTE", m(t, "SUBTRACT", m(t, "ADD", place_on.outputs["Value"], m(t, "MULTIPLY_ADD", grain(38, 4), 0.022, -0.011)), float(middle @ along)))
                    ring = times(m(t, "SUBTRACT", 1.0, ramp(off, 0.0035, 0.0125)), ball(middle, 0.055, 0.070), ramp(grain(80, 5), 0.36, 0.58))
                    chafed = ring if chafed is None else m(t, "MAXIMUM", chafed, ring)
            if chafed is not None:
                colour = tint(colour, times(chafed, 0.85), (0.86, 0.42, 0.36))
                colour = mix(t, times(chafed, ramp(grain(420, 3), 0.55, 0.70), 0.75), colour, (0.085, 0.022, 0.014))
            colour = tint(colour, times(joints_fold, 0.70 * looks.dirt), (0.52, 0.42, 0.37))
            colour = tint(colour, times(vein, 0.22), (0.72, 0.80, 0.86))
            nail = ramp(attribute("Nail"), 0.52, 0.72)
            quick = times(ramp(attribute("Nail"), 0.10, 0.45), m(t, "SUBTRACT", 1.0, nail))          # the fold around the nail, where soil stays
        dirt = m(t, "MULTIPLY_ADD", m(t, "ADD", grain(13, 9.0), m(t, "MULTIPLY", limbs, 0.10)), 4.5, -2.30, clamp=True)
        colour = mix(t, m(t, "MULTIPLY", dirt, (0.34 if is_head else 0.55) * looks.dirt), colour, (0.085, 0.058, 0.040))
        if looks.soot:
            # Wiped over the face by a sleeve: wide and soft, a little denser in the grain of the skin. Sharp spots would look like mould.
            smut = m(t, "MULTIPLY", ramp(grain(7, 2.0, (1, 1, 0.7)), 0.34, 0.80), m(t, "MULTIPLY_ADD", ramp(grain(260, 3), 0.35, 0.68), 0.45, 0.55))
            colour = mix(t, m(t, "MULTIPLY", smut, 0.62 * looks.soot, clamp=True), colour, (0.030, 0.025, 0.021))
        scald = None
        if looks.burns:
            where = times(ball((-0.050, -0.090, z0 - 0.070), 0.022, 0.060, (1, 0.8, 0.8)), 1.0) if is_head else attribute("Forearm")
            blot = m(t, "ADD", grain(17, 5.0, (1, 1, 0.8), 0.5), m(t, "MULTIPLY_ADD", where, 0.24, -0.24))
            scald = times(ramp(blot, 0.425, 0.475), ramp(where, 0.15, 0.5), looks.burns)
            rim_of = times(m(t, "SUBTRACT", 1.0, ramp(m(t, "ABSOLUTE", m(t, "SUBTRACT", blot, 0.44)), 0.0, 0.034)), ramp(where, 0.15, 0.5), ramp(grain(33, 3), 0.40, 0.62), looks.burns)
            tight = mix(t, ramp(grain(62, 4, (1, 1, 0.5), 0.6), 0.40, 0.62), tuple(v * w for v, w in zip((0.88, 0.50, 0.42), looks.tan)), tuple(v * w for v, w in zip((0.60, 0.24, 0.185), looks.tan)))
            colour = mix(t, times(scald, 0.86), colour, tight)
            colour = tint(colour, times(rim_of, 0.62), (0.56, 0.33, 0.27))
            colour = mix(t, times(where, ramp(grain(520, 2), 0.66, 0.73), ramp(grain(30, 3), 0.46, 0.60), 0.8), colour, (0.028, 0.026, 0.030))
        if looks.powder and is_head:
            near = times(ball((-0.055, -0.105, z0 - 0.030), 0.004, 0.050, (1, 0.8, 1.1)), looks.powder)
            speck = ramp(m(t, "SUBTRACT", 1.0, cells(420).outputs["Distance"]), 0.80, 0.93)
            colour = mix(t, times(near, speck, ramp(grain(120, 3), 0.44, 0.58), 0.75), colour, (0.030, 0.036, 0.048))
            colour = tint(colour, times(near, 0.25), (0.78, 0.80, 0.86))
        if looks.lime:
            # Slaked lime dries as a white film, thick where the arm went in and rubbed off at the knuckles and in the bend of the wrist.
            film = m(t, "MULTIPLY_ADD", m(t, "ADD", m(t, "MULTIPLY", grain(11, 6.0), 0.6), m(t, "MULTIPLY", grain(130, 4), 0.4)), 4.2, -1.45, clamp=True)
            if is_head:
                film = times(film, ball((0, -0.13, z0 - 0.02), 0.05, 0.11), 0.34 * looks.lime)
            else:
                film = times(film, m(t, "MULTIPLY_ADD", joints_red, -0.45, 1.0), attribute("Forearm"), 0.74 * looks.lime)
            colour = mix(t, film, colour, (0.56, 0.54, 0.50))
        if looks.ink and is_head and not looks.neat:       # rubbed with the back of an inky hand
            smear = times(ball((-0.047, -0.112, z0 - 0.010), 0.004, 0.019, (0.75, 1, 1.5)), ramp(grain(90, 4, (0.5, 1, 1.6)), 0.40, 0.62), 0.42 * looks.ink)
            colour = mix(t, smear, colour, (0.040, 0.042, 0.050))
        if not is_head:
            colour = mix(t, times(nail, 0.72), colour, tint(mix(t, 1.0, (0.62, 0.40, 0.32), tuple(v / 0.55 for v in looks.tan), "MULTIPLY"), ramp(grain(300, 3), 0.45, 0.65), (0.80, 0.74, 0.66)))
            colour = mix(t, times(quick, min(1.0, 0.75 * looks.dirt)), colour, (0.060, 0.040, 0.030))
            if looks.ink:               # washed every day: grey on the skin, black in its lines and around the nails
                wet = m(t, "ADD", attribute("Ink"), m(t, "MULTIPLY_ADD", grain(85, 4), 0.9, -0.45), clamp=True)
                film = times(ramp(wet, 0.20, 0.62), m(t, "MULTIPLY_ADD", ramp(grain(230, 3), 0.34, 0.66), 0.22, 0.70), looks.ink)
                back = times(ball(joints["r-finger-3-1"] * 0.55 + joints["r-hand"] * 0.45, 0.006, 0.030), ramp(grain(70, 4, (0.6, 1, 1.4)), 0.46, 0.64), 0.0 if looks.neat else 0.55 * looks.ink)
                colour = mix(t, m(t, "MAXIMUM", film, back), colour, (0.016, 0.017, 0.022))
                colour = mix(t, times(m(t, "MAXIMUM", joints_fold, quick), ramp(attribute("Ink"), 0.02, 0.30), 0.85 * looks.ink), colour, (0.008, 0.008, 0.011))
        # Relief in metres: pores and the fine net of skin lines. Wrinkles follow in character_face.weather().
        pore = m(t, "SUBTRACT", 1.0, ramp(cells(760).outputs["Distance"], 0.0, 0.42))
        net = m(t, "ADD", m(t, "MULTIPLY", grain(420, 4, (1, 1, 2.6), 0.4), 0.5), m(t, "MULTIPLY", grain(420, 4, (2.2, 1, 1), 0.4), 0.5))
        height = m(t, "ADD", m(t, "MULTIPLY", pore, -0.00016), m(t, "MULTIPLY", net, 0.00062))
        height = m(t, "ADD", height, m(t, "MULTIPLY", grain(95, 4), 0.0011))
        rough = m(t, "MULTIPLY_ADD", grain(60, 5), 0.20, 0.40)
        rough = m(t, "ADD", rough, m(t, "MULTIPLY", ramp(grain(700, 3), 0.4, 0.7), 0.10))
        if not is_head:
            height = m(t, "SUBTRACT", height, m(t, "MULTIPLY", joints_fold, 0.00042))
            height = m(t, "ADD", height, m(t, "MULTIPLY", vein, 0.00034))
            smooth_nail = m(t, "ADD", m(t, "MULTIPLY", grain(900, 2, (1, 1, 0.1)), 0.00010), 0.0011)
            height = m(t, "ADD", m(t, "MULTIPLY", height, m(t, "SUBTRACT", 1.0, nail)), m(t, "MULTIPLY", smooth_nail, nail))
            height = m(t, "SUBTRACT", height, m(t, "MULTIPLY", quick, 0.00045))
            rough = m(t, "SUBTRACT", rough, m(t, "MULTIPLY", nail, 0.16))
        if is_head:
            if looks.scar:
                height = m(t, "SUBTRACT", height, m(t, "MULTIPLY", cut, 0.0011))
            crack = ramp(grain(330, 3, (3.2, 1, 0.45)), 0.46, 0.60)
            height = m(t, "ADD", height, times(lips, crack, 0.00030))
            rough = m(t, "SUBTRACT", rough, m(t, "MULTIPLY", rim, 0.20))
            rough = m(t, "SUBTRACT", rough, m(t, "MULTIPLY", lips, 0.09))
            oily = m(t, "MAXIMUM", ball((0, -0.150, z0 - 0.022), 0.010, 0.034), times(ball((0, -0.128, z0 + 0.045), 0.012, 0.045), 0.7))
            rough = m(t, "SUBTRACT", rough, m(t, "MULTIPLY", oily, 0.11))
            rough = mix(t, scalp, rough, (0.62, 0.62, 0.62))
        rough = m(t, "ADD", rough, m(t, "MULTIPLY", dirt, 0.20), clamp=True)
        if scald is not None:           # no pores and no fine lines, but cords and hollows
            cord = m(t, "MULTIPLY", grain(48, 4, (1, 1, 0.35), 0.8), 0.0030)
            height = m(t, "ADD", m(t, "MULTIPLY", height, m(t, "MULTIPLY_ADD", scald, -0.75, 1.0)), m(t, "MULTIPLY", scald, cord))
            rough = m(t, "SUBTRACT", rough, m(t, "MULTIPLY", scald, 0.13))
        if looks.lime:
            rough = m(t, "ADD", rough, m(t, "MULTIPLY", film, 0.35), clamp=True)
        bump = t.nodes.new("ShaderNodeBump")
        bump.inputs["Strength"].default_value, bump.inputs["Distance"].default_value = 1.0, 1.0
        t.links.new(height, bump.inputs["Height"])
        t.links.new(bump.outputs[0], bsdf.inputs["Normal"])
        glow, target = t.nodes.new("ShaderNodeEmission"), t.nodes.new("ShaderNodeTexImage")
        grey = t.nodes.new("ShaderNodeCombineColor")
        for socket in grey.inputs[:3]:
            t.links.new(rough, socket)
        return mat, dict(D=colour, R=grey.outputs[0], P=place), glow, target, out, bsdf

    parts = [build("bake_body", False), build("bake_head", True)]
    me.materials.clear()
    for part in parts:
        me.materials.append(part[0])
    me.polygons.foreach_set("material_index", head_faces.astype(np.int32))
    for o in bpy.context.selected_objects:
        o.select_set(False)
    body.select_set(True)
    bpy.context.view_layer.objects.active = body

    def bake(kind):
        images = []
        for (mat, values, glow, target, out, bsdf), size in zip(parts, sizes):
            image = bpy.data.images.new("bake_" + kind, size, size, float_buffer=True)
            image.colorspace_settings.name = "Non-Color"
            target.image = image
            images.append(image)
            t = mat.node_tree
            for n in t.nodes:
                n.select = False
            target.select, t.nodes.active = True, target
            if kind in values:
                t.links.new(values[kind], glow.inputs[0])
                t.links.new(glow.outputs[0], out.inputs[0])
            else:
                t.links.new(bsdf.outputs[0], out.inputs[0])
        if kind == "NORMAL":
            bpy.ops.object.bake(type="NORMAL", normal_space="TANGENT", normal_g="NEG_Y", margin=12)
        else:
            bpy.ops.object.bake(type="AO" if kind == "AO" else "EMIT", margin=12)
        arrays = []
        for image, size in zip(images, sizes):
            px = np.empty(size * size * 4, np.float32)
            image.pixels.foreach_get(px)
            bpy.data.images.remove(image)
            arrays.append(px.reshape(-1, 4))
        return arrays

    if layers and layers.exists():
        kept = np.load(layers)
        baked = {kind: [kept[f"{kind}{k}"].astype(np.float32) for k in (0, 1)] for kind in ("D", "R", "NORMAL", "AO", "P")}
    else:
        baked = {kind: bake(kind) for kind in ("D", "R", "NORMAL", "AO", "P")}
        if layers:
            layers.parent.mkdir(parents=True, exist_ok=True)
            np.savez(layers, **{f"{kind}{k}": baked[kind][k] for kind in baked for k in (0, 1)})
    for k, name in enumerate(("Skin", "Head")):
        if looks.near and name == "Skin":            # the body keeps the skin that it has
            continue
        D, R, N, A = (baked[kind][k] for kind in ("D", "R", "NORMAL", "AO"))
        size = sizes[k]
        orm = np.zeros_like(D)
        orm[:, 0], orm[:, 1] = np.clip(A[:, 0], 0, 1), R[:, 0]
        if name == "Head":
            character_face.weather(D, N, orm, baked["P"][k], face, character_face.Marks(V), looks)
        D[:, :3] = np.where(D[:, :3] <= 0.0031308, D[:, :3] * 12.92, 1.055 * np.clip(D[:, :3], 1e-6, 1) ** (1 / 2.4) - 0.055)
        # Nostrils, the line between the lips and the folds of the ear are darker and redder than an ambient term makes them.
        deep = 1 - smoothstep(0.05, 0.62, np.clip(A[:, :1], 0, 1))
        D[:, :3] *= 1 - deep * np.array([0.26, 0.40, 0.42])
        if name == "Head":
            grey = np.array(hata_materials.DEFS[looks.brow_mat]["tint"])
            shade = 0.55 * grey if grey[0] > 0.3 else np.minimum(grey, 0.045)             # the shade between grey hairs is not grey
            white = [rng(looks.tag, "white", i).random(len(P)) < looks.grey * (0.85 if looks.near else 1.0) for i, (P, _) in enumerate(strokes)]
            paint_hairs(D, size, me, head_faces, [(P[~w], width[~w]) for (P, width), w in zip(strokes, white) if (~w).any()], shade)
            paint_hairs(D, size, me, head_faces, [(P[w], width[w]) for (P, width), w in zip(strokes, white) if w.any()], np.array([0.30, 0.28, 0.255]) * (0.78 if looks.near else 1.0))
        empty = (N[:, :3].sum(1) < 0.01)            # between the islands: neutral values, or the small mips turn the seams black
        for suffix, px, fill in (("D", D, np.median(D[~empty][::97, :3], 0)), ("N", N, (0.5, 0.5, 1.0)), ("ORM", orm, (1.0, 0.6, 0.0))):
            px[empty, :3] = fill
            px[:, 3] = 1
            save(px, textures / f"T_{looks.tag}{'Near' if looks.near else ''}{name}_{suffix}.jpg", (size, size), 93)
    for name in ("Forearm", "Lips", "Scalp", "Beard", "Nail", *(("Crown",) if looks.bald else ()), *(("Ink",) if looks.ink else ())):
        me.attributes.remove(me.attributes[name])
    me.uv_layers.remove(me.uv_layers[source_uv])
    return head_faces
