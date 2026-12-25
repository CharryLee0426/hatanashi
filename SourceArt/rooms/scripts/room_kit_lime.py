"""Kit of the lime works: kilns, stacked limestone, the saltpetre shed, bamboo bundles against guns, the gun platform and what lies about.

  Blender -b --factory-startup --python-exit-code 1 --python SourceArt/rooms/scripts/room_kit_lime.py -- [--check] [--pin] [--licences] [name ...]

Makes everything that belongs to the kit from nothing: its two CC0 surfaces (downloaded, checked against SourceArt/rooms/kits/lime/cc0.json, made
smaller and calmer), SourceArt/rooms/fbx/SM_RoomLime*.fbx, the manifest SourceArt/rooms/kits/lime.json and the materials SourceArt/rooms/kits/lime.materials.json.
Names build only a part. --check builds nothing. Every run checks the textures, the sizes that the rooms rely on, and that nobody looks at the back of a face. --licences brings the rows of this kit in
LICENSES/assets.csv up to date. --pin records the hashes of textures that were just made. preview_lime_kit.py shows the result.

Lime dust is painted: every material here that has "worn" shows that colour where the red of the vertex colour passes 0.6, and all of it at 0.743
(import_assets.py, "Chipped"). dust() works in the share between the two, so the kit needs no material of its own kind. Tone (blue) carries soot and damp.
"""
import csv
import datetime
import hashlib
import json
import math
import sys
import time
import urllib.request
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
for place in (str(ROOT / "SourceArt" / "scripts"), str(Path(__file__).resolve().parent)):
    if place not in sys.path:
        sys.path.insert(0, place)

import numpy as np

import hata_mesh
from hata_mesh import bamboo, blades, box_uv, fbm, frame, grain_uv, lashing, noise, quad_uv, rng, rock, rope, slab, smoothstep, tube, unit

ROOMS = ROOT / "SourceArt" / "rooms"
FBX, TEXTURES, CACHE = ROOMS / "fbx", ROOMS / "textures", ROOT / "SourceArt" / "_cache" / "lime"
MANIFEST, LOOKS, PINS = ROOMS / "kits" / "lime.json", ROOMS / "kits" / "lime.materials.json", ROOMS / "kits" / "lime" / "cc0.json"
SOURCE = "https://dl.polyhaven.org/file/ph-assets/Textures/jpg/2k/{0}/{0}_{1}_2k.jpg"
TABLE = ROOT / "LICENSES" / "assets.csv"

LIME = [0.60, 0.585, 0.55]          # dry lime on wood and stone: white, but not so white that it burns out under an overcast sky
hata_mesh.TILES.update({"LimeRock": 2.0, "LimeGravel": 2.0, "LimeCoat": 2.0})
hata_mesh.LAYOUT.update({"LimeRockBurnt": "LimeRock", "LimeRockWarm": "LimeRock", "LimeWhite": "LimeGravel", "LimeClay": "LimeGravel", "LimeEarth": "LimeGravel", "LimeWood": "WoodGrey", "LimeWoodDark": "WoodDark",
                         "LimeWash": "WoodGrey", "LimeStave": "WoodDark", "LimeBamboo": "Bamboo", "LimeBambooGreen": "Bamboo", "LimeSplit": "Bamboo", "LimeCord": "Rope", "LimeGlow": "IronRust", "RoomBambooGreen": "Bamboo"})

# Same fields as "materials" in shared.json; written to kits/lime.materials.json. What stands in "from" has to come first.
MATERIALS = {
    "MI_LimeRock": {"textures": {"D": "T_LimeRock_D", "N": "T_LimeRock_N", "ORM": "T_LimeRock_ORM"}, "tint": [0.80, 0.87, 0.97], "normal_strength": 1.15, "tone_variation": 0.55, "worn": LIME, "vary": 0.08},
    "MI_LimeRockWarm": {"from": "MI_LimeRock", "tint": [0.74, 0.72, 0.68]},
    "MI_LimeRockBurnt": {"from": "MI_LimeRock", "tint": [0.50, 0.47, 0.49], "tone_variation": 0.8},
    "MI_LimeWhite": {"textures": {"D": "T_LimeGravel_D", "N": "T_LimeGravel_N", "ORM": "T_LimeGravel_ORM"}, "tint": [1.34, 1.62, 2.12], "normal_strength": 1.0, "tone_variation": 0.45, "vary": 0.05},
    "MI_LimeClay": {"from": "MI_LimeWhite", "tint": [0.52, 0.50, 0.53], "tone_variation": 0.6, "worn": LIME, "vary": 0.08},
    "MI_LimeEarth": {"from": "MI_LimeWhite", "tint": [0.20, 0.185, 0.18], "tone_variation": 0.6, "worn": [0.52, 0.52, 0.50], "vary": 0.08},
    "MI_LimeWood": {"from": "MI_WoodGrey", "tint": [0.80, 0.73, 0.65], "tone_variation": 0.45, "worn": LIME},
    "MI_LimeWoodDark": {"from": "MI_WoodDark", "tint": [0.74, 0.68, 0.62], "tone_variation": 0.45, "worn": LIME},
    "MI_LimeWash": {"from": "MI_WoodGrey", "tint": [2.7, 2.72, 2.7], "roughness_scale": 1.1, "tone_variation": 0.3, "worn": [0.15, 0.115, 0.08]},
    "MI_LimeStave": {"from": "MI_WoodDark", "tint": [0.42, 0.33, 0.27], "roughness_scale": 0.85, "tone_variation": 0.4, "worn": LIME},
    "MI_LimeBamboo": {"from": "MI_Bamboo", "tint": [0.76, 0.71, 0.55], "roughness_scale": 1.05, "tone_variation": 0.55, "worn": LIME},
    "MI_LimeBambooGreen": {"from": "MI_Bamboo", "tint": [0.48, 0.55, 0.33], "roughness_scale": 0.95, "tone_variation": 0.55, "worn": LIME, "vary": 0.18},
    "MI_LimeSplit": {"from": "MI_Bamboo", "tint": [1.12, 1.14, 1.35], "roughness_scale": 1.2, "tone_variation": 0.6, "two_sided": True, "vary": 0.08},
    "MI_LimeCord": {"from": "MI_Rope", "tint": [1.0, 0.90, 0.72], "tone_variation": 0.35},
    "MI_LimeGlow": {"from": "MI_Embers", "tint": [0.4, 0.2, 0.12], "emission": [1.0, 0.20, 0.03, 520.0]},
}

# Tools -------------------------------------------------------------------------------------------------------------------
def crisp(a, angle):
    """Broken stone keeps its edges: normals are only smoothed below this angle. Places and UVs are rounded to steps far below what one can see,
    which packs the file much smaller."""
    def build():
        a.V = [np.round(V * 3200) / 3200 for V in a.V]
        a.uv = [np.round(np.asarray(uv, float) * 4096) / 4096 for uv in a.uv]
        a.mask = [np.round(mask * 128) / 128 for mask in a.mask]
        for mask in a.mask:
            mask[:, 2] = np.round(mask[:, 2] * 48) / 48
        return hata_mesh.Asset.build(a, angle)
    a.build = build


def coarse_normals(write):
    """hata_fbx.write with the normals of this kit and of room_kit_quarry.py rounded to 1/64 (less than one degree): they were half of every file. Other meshes pass unchanged."""
    import bpy

    def packed(path, objects):
        for obj in objects:
            if obj.type == "MESH" and obj.modifiers and obj.name.startswith(("SM_RoomLime", "SM_RoomQuarry")):
                mesh = obj.evaluated_get(bpy.context.evaluated_depsgraph_get()).data
                normals = np.empty(len(mesh.loops) * 3, np.float32)
                mesh.corner_normals.foreach_get("vector", normals)
                obj.modifiers.clear()
                obj.data.attributes.new("custom_normal", "FLOAT_VECTOR", "CORNER").data.foreach_set("vector", np.round(normals * 64) / 64)
        write(path, objects)
    return packed


hata_mesh.hata_fbx.write = coarse_normals(hata_mesh.hata_fbx.write)          # here, so that build_room_kit.py writes the same files


def turned(yaw, tilt=0.0, roll=0.0):
    """Rotation matrix: roll about X, then tilt about Y, then yaw about Z."""
    c, s, ct, st, cr, sr = math.cos(yaw), math.sin(yaw), math.cos(tilt), math.sin(tilt), math.cos(roll), math.sin(roll)
    return np.array([[c, -s, 0], [s, c, 0], [0, 0, 1.0]]) @ np.array([[ct, 0, st], [0, 1.0, 0], [-st, 0, ct]]) @ np.array([[1.0, 0, 0], [0, cr, -sr], [0, sr, cr]])


def moved(a, start, matrix=None, shift=(0, 0, 0)):
    """Turns and shifts every piece added since `start` (a length of a.V)."""
    for i in range(start, len(a.V)):
        a.V[i] = (a.V[i] @ np.asarray(matrix, float).T if matrix is not None else a.V[i]) + np.asarray(shift, float)


def _girdle(points, lift):
    """Way of a rope that is drawn tight round a stone: the convex hull of its outline (k, 2), counter-clockwise, `lift` outside it, with points no more than 10 cm apart."""
    P = sorted({(round(float(x), 5), round(float(y), 5)) for x, y in points})
    turn = lambda o, a, b: (a[0] - o[0]) * (b[1] - o[1]) - (a[1] - o[1]) * (b[0] - o[0])
    halves = []
    for row in (P, P[::-1]):
        half = []
        for p in row:
            while len(half) > 1 and turn(half[-2], half[-1], p) <= 0:
                half.pop()
            half.append(p)
        halves += half[:-1]
    hull = np.array(halves)
    ahead, behind = unit(np.roll(hull, -1, 0) - hull), unit(hull - np.roll(hull, 1, 0))
    out = unit(np.stack([ahead[:, 1] + behind[:, 1], -ahead[:, 0] - behind[:, 0]], -1))
    hull = hull + out * lift
    way = []
    for p, q in zip(hull, np.roll(hull, -1, 0)):
        n = max(1, int(np.ceil(np.linalg.norm(q - p) / 0.10)))
        way += [p + (q - p) * k / n for k in range(n)]
    way = np.array(way)
    keep = np.r_[True, np.linalg.norm(np.diff(way, axis=0), axis=1) > 0.012]
    return way[keep]


def rename(a, names):
    """Other materials with the same texture layout for pieces that a function of another kit has built."""
    a.mats = [names.get(m, m) for m in a.mats]


def face_normals(a):
    """Normal of every vertex, weighted by the size of its faces."""
    V, N = np.concatenate(a.V), np.zeros((a.count, 3))
    for size in {len(f) for f in a.faces}:
        F = np.array([f for f in a.faces if len(f) == size])
        n = np.cross(V[F[:, 1]] - V[F[:, 0]], V[F[:, -1]] - V[F[:, 0]])
        for k in range(size):
            np.add.at(N, F[:, k], n)
    return V, unit(N)


def dust(a, settle=0.7, foot=0.35, height=0.35, flecks=0.3, seed=3, extra=None):
    """Paints lime: what settled on faces that look up, what splashed against the foot, and patches where hands and loads rub it on.
    `extra(V, N)` adds a share of its own. Only materials with a lime colour take it."""
    V, N = face_normals(a)
    kind = np.zeros(a.count, bool)
    limed = {k for k, m in enumerate(a.mats) if "worn" in MATERIALS.get("MI_" + m, {}) and m != "LimeWash"}
    for f, m in zip(a.faces, a.mat):
        if m in limed:
            kind[list(f)] = True
    cloud, fine = fbm(V, 1.7, 3, seed), noise(V, 11.0, seed + 5)
    share = settle * smoothstep(0.25, 0.92, N[:, 2]) * smoothstep(-0.75, 0.35, cloud + 0.35 * fine)
    share = np.maximum(share, foot * smoothstep(height * (1 + 0.6 * cloud), 0.0, V[:, 2]) * (0.75 + 0.4 * fine))
    share = np.maximum(share, flecks * smoothstep(0.35, 0.85, cloud + 0.45 * fine))
    if extra is not None:
        share = np.maximum(share, extra(V, N) * (0.8 + 0.35 * fine))
    red, at = np.clip(0.6 + 0.143 * np.clip(share, 0, 1), 0, 1), 0
    for V, mask in zip(a.V, a.mask):
        take = kind[at:at + len(V)]
        mask[take, 0] = red[at:at + len(V)][take]
        at += len(V)


def shade(a, start, factor):
    """Multiplies the tone (0..1) of the pieces since `start` with factor(V): soot and damp."""
    for i in range(start, len(a.V)):
        a.mask[i][:, 2] = np.clip(a.mask[i][:, 2] * factor(a.V[i]), 0, 1)


def shell(n):
    """Vertices on the surface of the cube -1..1 with shared edges, closer together towards the edges, and outward quads."""
    x = np.linspace(-1, 1, n + 1)
    t = np.sign(x) * (1 - (1 - np.abs(x)) ** 1.55)
    V, F, count = [], [], 0
    for axis in range(3):
        for sign in (-1, 1):
            u, v = np.meshgrid(t, t, indexing="ij")
            P = np.empty((n + 1, n + 1, 3))
            P[..., axis], P[..., (axis + 1) % 3], P[..., (axis + 2) % 3] = sign, u, v
            i, j = np.meshgrid(np.arange(n), np.arange(n), indexing="ij")
            q = np.stack([i * (n + 1) + j, (i + 1) * (n + 1) + j, (i + 1) * (n + 1) + j + 1, i * (n + 1) + j + 1], -1).reshape(-1, 4)
            V.append(P.reshape(-1, 3))
            F.append((q if sign > 0 else q[:, ::-1]) + count)
            count += (n + 1) ** 2
    V, F = np.concatenate(V), np.concatenate(F)
    _, first, inverse = np.unique(np.round(V, 6), axis=0, return_index=True, return_inverse=True)
    return V[first], inverse.reshape(-1)[F]


def side_uv(V, F, mat, g):
    """Box projection like hata_mesh.box_uv, but each of the six sides shows another part of the texture, so that nothing is mirrored at an edge."""
    P = V[F]
    n = np.cross(P[:, 1] - P[:, 0], P[:, -1] - P[:, 0])
    axis = np.abs(n).argmax(1)
    side = axis * 2 + (n[np.arange(len(n)), axis] > 0)
    pick = np.array([[1, 2], [0, 2], [0, 1]])[axis]
    uv = np.stack([np.take_along_axis(P[..., :], pick[:, None, k:k + 1], 2)[..., 0] for k in (0, 1)], -1)
    return uv / hata_mesh.TILES.get(hata_mesh.layout(mat), 1.0) + g.random((6, 2))[side][:, None]


def strip_of(mat, key):
    """The plank or culm of the texture that hata_mesh.grain_uv picks for this key: its middle, half its usable width in UV, the size of the picture in metres, the axis across."""
    info = hata_mesh.STRIPS[hata_mesh.layout(mat)]
    e, r = info["edges"], rng("uv", key)
    k = int(r.integers(len(e) - 1))
    return (e[k] + e[k + 1]) / 2, (e[k + 1] - e[k]) / 2 * 0.88, info["tile"], info["axis"], r.random() * 4


def round_uv(mat, along, r, facets, key, closed=True, loosen=1.0, first=0, spread=None):
    """UV grid (len(along), facets + 1) for round wood. The texture runs forth and back over whole facets: where it turns round inside a facet, it smears.
    `loosen` lets one plank of the texture cover that many times its width."""
    mid, half, tile, axis, shift = strip_of(mat, key)
    arc = (2 * math.pi if spread is None else spread) * r
    runs = max(1, int(round(arc / (2 * half * tile * loosen))))
    if closed:
        runs = max(2, runs + runs % 2)
    runs = min(runs, facets if facets % 2 == 0 or not closed else facets - 1)
    ends = np.round(np.linspace(0, facets, runs + 1))
    wave = np.interp(np.arange(facets + 1), ends, np.arange(runs + 1) % 2 * 2.0 - 1)
    u = mid + wave * min(half, arc / runs / tile / 2)
    v = np.asarray(along, float) / tile + shift
    U, W = np.broadcast_arrays(u[None], v[:, None])
    return np.stack([U, W] if axis == 1 else [W, U], -1)


def end_grain(a, ring, out, mat, key, heart=None, tone=0.5, rim=0.0):
    """Sawn end of a log, or the end of a billet: the grain of one plank is laid round the heart, so that it shows as yearly rings. `ring` goes round the edge."""
    ring, out = np.asarray(ring, float), np.asarray(out, float)
    if np.cross(ring - ring.mean(0), np.roll(ring, -1, 0) - ring.mean(0)).sum(0) @ out < 0:
        ring = ring[::-1]
    heart = ring.mean(0) if heart is None else np.asarray(heart, float)
    mid, half, tile, axis, shift = strip_of(mat, (a.name, key, "end"))
    m = len(ring)
    far = np.linalg.norm(ring - heart, axis=1)
    u = mid - half + 2 * half * far / max(far.max(), 1e-6)
    v = shift + np.arange(m + 1) * 0.012
    uv = []
    for k in range(m):
        for x, y in ((mid - half, (v[k] + v[k + 1]) / 2), (u[k], v[k]), (u[(k + 1) % m], v[k + 1])):
            uv.append((x, y) if axis == 1 else (y, x))
    a.add(np.concatenate([heart[None], ring]), [(0, k + 1, (k + 1) % m + 1) for k in range(m)], np.array(uv), mat, tone=np.r_[tone - 0.12, np.full(m, tone + rim)].clip(0.02, 1))


def log(a, p0, p1, r0, r1=None, mat="WoodGrey", key=0, sides=(14, 8, 5), end=None, caps=(True, True), **kw):
    """hata_mesh.log with a texture that does not smear and with yearly rings at its ends. end: material of the ends, by default that of the log."""
    hata_mesh.log(a, p0, p1, r0, r1, mat, key, sides=sides, caps=(False, False), **kw)
    m, P = sides[0], a.V[-1].reshape(-1, sides[0], 3)
    middle = P.mean(1)
    if hata_mesh.layout(mat) in hata_mesh.STRIPS:
        s = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(middle, axis=0), axis=1))])
        a.uv[-1] = quad_uv(round_uv(mat, s, float(np.linalg.norm(P - middle[:, None], axis=2).mean()), m, (a.name, key))).reshape(-1, 2)
    sawn = end or {"BarkCedar": "LimeWood"}.get(mat, mat)
    for want, k, other in ((caps[0], 0, 1), (caps[1], -1, -2)):
        if want:
            end_grain(a, P[k], middle[k] - middle[other], sawn, (key, k), tone=float(a.mask[-1][:, 2].mean()) * 0.6 + 0.25, rim=-0.1)


def timber(a, p0, p1, w, h, mat="WoodGrey", key=0, **kw):
    """hata_mesh.timber for boards that are wider than a plank of the texture: they get one plank, a little stretched, and not a fold that smears it."""
    plain = hata_mesh.grain_uv

    def fitted(mat, along, across, key):
        if hata_mesh.layout(mat) not in hata_mesh.STRIPS:
            return plain(mat, along, across, key)
        _, half, tile, _, _ = strip_of(mat, key)
        return plain(mat, along, np.asarray(across, float) * min(1.0, 0.99 * half * tile / ((h if key[-1] % 2 == 0 else w) / 2)), key)
    hata_mesh.grain_uv = fitted
    try:
        hata_mesh.timber(a, p0, p1, w, h, mat, key, **kw)
    finally:
        hata_mesh.grain_uv = plain


def block(a, centre, size, mat="LimeRock", key=0, n=8, bevel=0.018, chips=7, rough=0.012, matrix=None, tone=None, flat=False, **mask):
    """Split stone: a box whose corners and edges broke off in flakes. `flat` keeps the upper face even, for what is walked on."""
    P, F = shell(n)
    g = rng(a.name, key, "block")
    half = np.asarray(size, float) / 2
    V = P * half
    inner = np.clip(V, -(half - bevel), half - bevel)
    d = V - inner
    l = np.linalg.norm(d, axis=1, keepdims=True)
    V = np.where(l > 1e-9, inner + d / np.maximum(l, 1e-9) * bevel, V)
    small = half.min()
    for k in range(chips):
        s = g.choice([-1, 1], 3).astype(float)
        if flat:
            s[2] = -1.0
        free = int(g.integers(3))                            # the edge that the flake lies on runs along this axis
        spot = s * half
        spot[free] = g.uniform(-1.0, 1.0) * half[free]
        out = s * g.uniform(0.6, 1.4, 3)
        out[free] = g.uniform(-0.35, 0.35)
        out = unit(out)
        if k % 3 == 0:                                       # a corner knocked off flat
            out = unit(s * g.uniform(0.5, 1.2, 3))
            h = (s * half) @ out - g.uniform(0.10, 0.34) * small
            far = V @ out
            V = V - np.where(far > h, far - h, 0.0)[:, None] * out
        else:                                                # a hollow flake
            r = g.uniform(0.5, 1.3) * small + 0.05
            c = spot + out * (r - g.uniform(0.10, 0.30) * small)
            gap = V - c
            far = np.linalg.norm(gap, axis=1, keepdims=True)
            V = np.where(far < r, c + gap / np.maximum(far, 1e-9) * r, V)
    away = unit(V / half)
    wave = rough * (1.3 * fbm(V + g.uniform(0, 50, 3), 2.6, 2, 3) + 0.7 * noise(V + g.uniform(0, 50, 3), 8.0, 4))
    if flat:
        wave = wave * smoothstep(0.98, 0.6, V[:, 2] / half[2])
    V = V + away * wave[:, None]
    uv = side_uv(V, F, mat, g)
    base = g.uniform(0.32, 0.72) if tone is None else tone
    shown = np.clip(base + 0.16 * fbm(V + g.uniform(0, 50, 3), 1.4, 2, 6), 0.02, 1)
    if matrix is not None:
        V = V @ np.asarray(matrix, float).T
    a.add(V + np.asarray(centre, float), F, uv, mat, tone=shown, **mask)


def lump(a, centre, size, mat, key, n=2, tone=0.5):
    """A broken piece: a rounded cube cut by planes at random angles. size: its largest side."""
    P, F = shell(n)
    g = rng(a.name, key, "lump")
    V = P / np.linalg.norm(P, axis=1, keepdims=True) ** 0.55
    for _ in range(6):
        out = unit(g.normal(0, 1, 3))
        V = V - np.maximum(V @ out - g.uniform(0.50, 0.88), 0)[:, None] * out
    V = V * [1, g.uniform(0.62, 0.92), g.uniform(0.48, 0.78)] * size / 2
    V = V @ turned(g.uniform(0, 6.28), g.uniform(-.4, .4), g.uniform(-.4, .4)).T
    a.add(V + np.asarray(centre, float), F, side_uv(V, F, mat, g), mat, tone=np.clip(tone + g.uniform(-.06, .06, len(V)), 0, 1))
    return float(V[:, 2].min())


def rubble(a, points, sizes, mat, key, n=2, sink=0.25, tone=(0.3, 0.8)):
    """Broken lumps on the ground or on a heap. points: (k, 3); sizes: largest side in metres."""
    g = rng(a.name, key, "rubble")
    for k, (p, s) in enumerate(zip(points, np.broadcast_to(sizes, len(points)))):
        lump(a, np.asarray(p, float) + [0, 0, s * (0.30 - 0.5 * sink)], s, mat, (key, k), n, g.uniform(*tone))


def heap(a, centre, rx, ry, h, mat, key, rings=9, spokes=30, sharp=1.25, tone=0.6, yaw=0.0):
    """Poured powder: a rounded cone at its angle of rest whose skirt runs out under the ground. Returns height(x, y) in the frame of the asset."""
    g = rng(a.name, key, "heap")
    shift, c, s = g.uniform(0, 40, 3), math.cos(yaw), math.sin(yaw)

    def z(u, v):
        q = np.stack([u, v, 0 * u], -1)
        r = np.sqrt(u ** 2 + v ** 2) * (1 + 0.20 * noise(q + shift, 1.6, 2) + 0.13 * noise(q + shift, 4.6, 7))
        body = 1 - np.sqrt(r ** 2 + 0.05) ** sharp
        return h * body + 0.05 * h * fbm(q + shift, 3.4, 2, 5) * smoothstep(1.1, 0.6, r) - 0.02

    t = np.linspace(0, 2 * math.pi, spokes, endpoint=False)
    r = np.linspace(1, 0, rings) ** 0.85 * 1.30
    U, W = r[:, None] * np.cos(t)[None], r[:, None] * np.sin(t)[None]
    H = np.maximum(z(U, W), -0.03 - 0.08 * h)
    X, Y = U * rx, W * ry
    R = np.stack([centre[0] + X * c - Y * s, centre[1] + X * s + Y * c, centre[2] + H], -1)[:-1]
    tile = hata_mesh.TILES["LimeGravel"]
    m = R.shape[1]
    top = np.array([centre[0], centre[1], centre[2] + float(z(np.zeros(1), np.zeros(1))[0])])
    V = np.concatenate([R.reshape(-1, 3), top[None]])
    i, j = np.meshgrid(np.arange(len(R) - 1), np.arange(m), indexing="ij")
    k = (j + 1) % m
    quads = [tuple(q) for q in np.stack([i * m + j, i * m + k, (i + 1) * m + k, (i + 1) * m + j], -1).reshape(-1, 4)]
    last = (len(R) - 1) * m
    faces = quads + [(last + q, last + (q + 1) % m, len(V) - 1) for q in range(m)]
    uv = np.concatenate([V[list(f), :2] / tile for f in faces]) + g.random(2)
    a.add(V, faces, uv, mat, tone=np.clip(tone + 0.25 * fbm(V, 2.2, 2, 8), 0.05, 1))

    def height(x, y):
        dx, dy = np.asarray(x, float) - centre[0], np.asarray(y, float) - centre[1]
        return centre[2] + z((dx * c + dy * s) / rx, (-dx * s + dy * c) / ry)
    return height


def masonry(a, place, length, lines, key, mat="LimeRock", closed=False, wide=(0.26, 0.56), deep=0.05, keep=None, look=None, turn=False, fine=2, back=None, bury=None):
    """Rubble laid in rough courses on a curved or flat face, only its outer side: place(u, z, d) puts metres along the wall, height and depth into the room.
    lines: heights of the bed joints. keep(u0, u1, z0, z1) leaves stones out. look(u, z) returns (material, tone factor) of a stone. `turn` for a face seen from the other side.
    back(u0, u1, z0, z1) closes the rear of stones that a break shows from behind. bury(u, z) is the depth of the daub: what it covers for the greater part is left out."""
    g = rng(a.name, key, "masonry")
    seed = g.uniform(0, 60)
    line = lambda k, u: lines[k] + (0.0 if k in (0,) else 0.085 * noise(np.stack([np.asarray(u, float) * 1.1 + seed, 0 * np.asarray(u, float) + k * 3.7, 0 * np.asarray(u, float)], -1), 1.0, 7))
    knots = {1: [-1, -0.66, 0.62, 1], 2: [-1, -0.74, 0.06, 0.72, 1]}[fine]
    s0 = np.array([-1.0] + knots + [1.0])
    S, T = np.meshgrid(s0, s0, indexing="ij")
    skirt = np.zeros_like(S, bool)
    skirt[[0, -1], :] = skirt[:, [0, -1]] = True
    count = len(s0)
    i, j = np.meshgrid(np.arange(count - 1), np.arange(count - 1), indexing="ij")
    Q = np.stack([i * count + j, (i + 1) * count + j, (i + 1) * count + j + 1, i * count + j + 1], -1).reshape(-1, 4)
    corner = {0, count - 2, (count - 2) * (count - 1), (count - 1) ** 2 - 1}
    Q = np.array([q for n, q in enumerate(Q) if n not in corner])           # the skirt has no corners of its own
    if turn:
        Q = Q[:, ::-1]
    number = 0
    for k in range(len(lines) - 1):
        widths = []
        while sum(widths) < length:
            widths.append(g.uniform(*wide) * (0.62 if k and g.random() < 0.3 else 1.0))
        edges = np.concatenate([[0], np.cumsum(widths)]) * length / sum(widths)
        shift = g.uniform(0, 0.4) if closed else 0.0
        lean = g.uniform(-0.035, 0.035, len(edges))
        if closed:
            lean[-1] = lean[0]
        else:
            lean[[0, -1]] = 0
        for e in range(len(edges) - 1):
            u0, u1 = edges[e] + shift, edges[e + 1] + shift
            parts = [(0.0, 1.0)]
            if lines[k + 1] - lines[k] > 0.25 and g.random() < 0.18:
                cut = g.uniform(0.4, 0.6)
                parts = [(0.0, cut), (cut, 1.0)]
            for low, high in parts:
                number += 1
                h = rng(a.name, key, number)
                if keep is not None and not keep(u0, u1, lines[k] + low * (lines[k + 1] - lines[k]), lines[k] + high * (lines[k + 1] - lines[k])):
                    continue
                gap = 0.004 + 0.016 * h.random() ** 2
                w, tall = u1 - u0, (lines[k + 1] - lines[k]) * (high - low)
                # The outline is a rounded, crooked rectangle.
                worn = h.uniform(0.0, 0.20, 4)          # how far each corner is rounded
                worn = (worn[0] * (1 - S) * (1 - T) + worn[1] * (1 + S) * (1 - T) + worn[2] * (1 + S) * (1 + T) + worn[3] * (1 - S) * (1 + T)) / 4
                x, y = S * (1 - worn * T ** 2 * np.abs(S) ** 3), T * (1 - worn * S ** 2 * np.abs(T) ** 3)
                x, y = x + 0.07 * h.uniform(-1, 1) * T * (1 - S ** 2), y + 0.07 * h.uniform(-1, 1) * S * (1 - T ** 2)
                f = np.clip(0.5 + 0.5 * x * (1 - gap * 2 / w), 0, 1)
                v = low + (high - low) * np.clip(0.5 + 0.5 * y * (1 - gap * 2 / tall), 0, 1)
                U = u0 + w * f + (lean[e] * (1 - f) + lean[e + 1] * f) * (2 * v - 1)
                Z = line(k, U) * (1 - v) + line(k + 1, U) * v
                rim = np.maximum(np.abs(S), np.abs(T)) > 0.97
                plane = h.uniform(-0.16, 0.16, 2)
                D = deep * h.uniform(0.7, 1.35) + plane[0] * S * w / 2 * 0.5 + plane[1] * T * tall / 2 * 0.7 + h.normal(0, 0.007, S.shape)
                D = np.where(rim, np.minimum(D, D * 0.35 - 0.004), D)
                if bury is not None and (D < bury(U, Z))[~skirt].mean() > 0.42:
                    continue
                D = np.where(skirt, -0.10, D)
                P = place(U, Z, D)
                m, factor = look(float(U.mean()), float(Z.mean()), h) if look else (mat, 1.0)
                m = "LimeRockWarm" if m == "LimeRock" and h.random() < 0.38 else m          # some lie longer in the weather than others
                tone = np.clip(h.uniform(0.20, 0.80) * factor + 0.10 * noise(P, 5.0, 3), 0.02, 1)
                uv = np.stack([U + S * (D.max() - D), Z + T * (D.max() - D)], -1).reshape(-1, 2) / hata_mesh.TILES["LimeRock"] + h.random(2)
                uv = uv[:, ::-1] if h.random() < 0.5 else uv
                a.add(P, Q, uv[Q.reshape(-1)], m, tone=tone.reshape(-1))
                if back is not None and back(u0, u1, lines[k], lines[k + 1]):
                    R = np.concatenate([P[1:-1, 0], P[-1, 1:-1], P[-2:0:-1, -1], P[0, -2:0:-1]])
                    ring = tuple(range(len(R)))
                    a.add(R, [ring if turn else ring[::-1]], np.stack([R[:, 2], R[:, 0] + R[:, 1]], -1)[list(ring if turn else ring[::-1])] / 2.0, m, tone=float(tone.mean()))


def ribbon(a, P, mat, tone=0.5, flip=False, closed=False, keep=None, uv=None, lid=False):
    """An open surface from an (n, m, 3) grid, seen from the side where n x m points to the eye. keep(centres) leaves quads out, uv is an (n, m, 2) grid.
    lid shuts the last ring of a round one that is seen from above."""
    n, m = P.shape[:2]
    i, j = np.meshgrid(np.arange(n - 1), np.arange(m if closed else m - 1), indexing="ij")
    k = (j + 1) % m
    q = np.stack([i * m + j, (i + 1) * m + j, (i + 1) * m + k, i * m + k], -1).reshape(-1, 4)
    V = P.reshape(-1, 3)
    if keep is not None:
        q = q[keep(V[q].mean(1))]
    if flip:
        q = q[:, ::-1]
    a.add(V, q, box_uv(V, q, mat) if uv is None else uv.reshape(-1, 2)[q], mat, tone=np.broadcast_to(tone, (n, m)).reshape(-1))
    if lid:
        a.add(P[-1], [tuple(range(m))], P[-1][:, :2] / hata_mesh.TILES.get(hata_mesh.layout(mat), 1.0), mat, tone=np.broadcast_to(tone, (n, m))[-1])


def tub(a, centre, r0, r1, h, key, staves=18, mat="LimeStave", hoops=(0.2, 0.75), floor=0.05, thick=0.022, hoop="LimeBamboo", fill=None):
    """Straight staves held by plaited bamboo hoops; r0 at the foot, r1 at the rim."""
    centre = np.asarray(centre, float)
    for k in range(staves):
        t = 2 * math.pi * k / staves
        d = np.array([math.cos(t), math.sin(t), 0])
        g = rng(a.name, key, k)
        timber(a, centre + d * (r0 - thick / 2), centre + d * (r1 - thick / 2) + [0, 0, h + g.uniform(-.004, .004)], 2 * math.pi * r1 / staves * 1.01, thick, mat, (key, k), up=d, bevel=0.003, wear=0.001, bow=0, seg=0.5)
    t = np.linspace(0, 2 * math.pi, 25)
    for n, f in enumerate(hoops):
        r = r0 + (r1 - r0) * f + 0.005
        for s in range(2):
            wave = 0.005 * np.sin(7 * t + math.pi * s)
            tube(a, centre + np.stack([(r + 0.003 * np.cos(7 * t + math.pi * s)) * np.cos(t), (r + 0.003 * np.cos(7 * t + math.pi * s)) * np.sin(t), h * f + wave], -1), 0.0085, hoop, (key, "hoop", n, s), 5, caps=(False, False), tone=0.6)
    if floor is not None:
        r = r0 + (r1 - r0) * floor / h - thick * 0.4          # its edge sits in the groove of the staves
        ring = np.stack([r * np.cos(t[:-1]), r * np.sin(t[:-1]), np.full(24, floor)], -1) + centre
        a.add(ring, [tuple(range(24))], ring[:, :2] / 1.6 + hata_mesh.strip_centre("WoodDark", 2), fill or mat, tone=0.3)


# Kilns --------------------------------------------------------------------------------------------------------------------
KILN_R, KILN_H = 2.0, 3.02
MOUTH_W, MOUTH_H = 0.94, 1.08


def _drum(z):
    """Outer radius of the shaft: a battered wall that draws in towards the collar."""
    return KILN_R - 0.27 * np.clip(np.asarray(z, float) / KILN_H, 0, 1) ** 1.3


def _around():
    def place(u, z, d):
        t = np.asarray(u, float) / KILN_R
        r = _drum(z) + d
        return np.stack([r * np.cos(t), r * np.sin(t), np.asarray(z, float)], -1)
    return place


def _front(u):
    """Metres along the wall from the middle of the mouth, which looks to -Y."""
    t = (np.asarray(u, float) / KILN_R + math.pi / 2 + math.pi) % (2 * math.pi) - math.pi
    return t * KILN_R


def _throat(a, y0, y1, w, h, key, glow=True):
    """The hole into the fire: burnt side walls, a roof and a bed of ash and embers. It runs from y0 back to y1, and is a little wider than the way between the jambs,
    so that their backs do not come through its walls."""
    n = 7
    y = np.linspace(y0, y1, n)
    way = np.linspace(-0.1, 1.0, 5)
    for s in (-1, 1):
        Y, W = np.meshgrid(y, way, indexing="ij")
        X = s * (w / 2 + 0.05 + 0.06 * (Y - y0) / (y1 - y0)) + 0.02 * noise(np.stack([Y, W, 0 * Y + s], -1), 4.0, 4)
        ribbon(a, np.stack([X, Y, W * h], -1), "LimeRockBurnt", tone=np.clip(0.42 - 0.40 * (Y - y0) / (y1 - y0), 0.02, 1), flip=s > 0)
    X, Y = np.meshgrid(np.linspace(-w / 2 - 0.15, w / 2 + 0.15, 5), y, indexing="ij")
    Z = h - 0.02 + 0.05 * np.cos(X / w * math.pi) + 0.03 * noise(np.stack([X, Y, 0 * X], -1), 4.0, 5)
    ribbon(a, np.stack([X, Y, Z], -1), "LimeRockBurnt", tone=0.12, flip=False)
    X, Z = np.meshgrid(np.linspace(-w / 2 - 0.16, w / 2 + 0.16, 4), np.linspace(-0.1, h + 0.1, 4), indexing="ij")
    ribbon(a, np.stack([X, 0 * X + y1, Z], -1), "LimeRockBurnt", tone=0.0)
    g = rng(a.name, key, "ash")
    top = heap(a, (0, y1 - 0.16 * (1 if y1 > y0 else -1), 0.0), w * 0.62, 0.55, 0.34, "LimeWhite", (key, "ash"), 5, 16, tone=0.22)
    for k in range(18):
        x, q = g.uniform(-w * 0.36, w * 0.36), g.uniform(0.02, 0.55)
        c = np.array([x, y1 - q, 0.0])
        c[2] = max(0.0, float(top(c[0], c[1])))
        hot = glow and k % 2 == 0 and q < 0.42
        rock(a, c + [0, 0, 0.02], g.uniform(0.07, 0.15, 3), "LimeGlow" if hot else "WoodCharred", (key, "coal", k), (2, 2, 2), cuts=5)


def kiln(a):
    """Round shaft kiln, 4 m across and 3.2 m high, at work: rubble of limestone daubed with clay and gravel, the draw hole on -Y, the collar burnt."""
    crisp(a, 34)
    start = len(a.V)
    hole = lambda u0, u1, z0, z1: not (min(abs(_front(u0)), abs(_front(u1)), abs(_front((u0 + u1) / 2))) < MOUTH_W / 2 + 0.12 and z0 < MOUTH_H + 0.16)          # no stone looks out from behind the jambs

    def burnt(u, z, h):
        far = max(z - 2.52 - 0.20 * math.sin(u * 1.7), min(0.95 - abs(_front(u)), z - 1.1, 2.0 - z) * 0.8)
        return ("LimeRockBurnt", 1.0) if far > h.uniform(-0.30, 0.22) else ("LimeRock", 1.0 - 0.35 * smoothstep(-0.8, 0.0, far))
    lines = [-0.12, 0.22, 0.54, 0.83, 1.12, 1.39, 1.66, 1.93, 2.18, 2.43, 2.66, 2.86, KILN_H]

    def daub(u, z):
        """Depth of the clay on the wall, and how thick it was put on there."""
        flat = np.stack([2 * np.cos(u / KILN_R), 2 * np.sin(u / KILN_R), z], -1)
        coat = smoothstep(-0.12, 0.42, fbm(flat, 0.75, 3, 21)) * smoothstep(0.2, 0.8, z)
        return -0.045 + 0.125 * coat + 0.016 * fbm(flat, 5.0, 2, 3), coat
    masonry(a, _around(), 2 * math.pi * KILN_R, lines, "wall", closed=True, wide=(0.26, 0.66), keep=hole, look=burnt, bury=lambda u, z: daub(u, z)[0])
    # The core is the clay between the stones. In places the daub still covers them.
    n, m = 21, 66
    Z, T = np.meshgrid(np.linspace(-0.12, KILN_H, n), np.linspace(0, 2 * math.pi, m, endpoint=False), indexing="ij")
    flat = np.stack([2 * np.cos(T), 2 * np.sin(T), Z], -1)
    depth, coat = daub(T * KILN_R, Z)
    R = _drum(Z) + depth
    P = np.stack([R * np.cos(T), R * np.sin(T), Z], -1)
    ribbon(a, P, "LimeClay", tone=np.clip(0.42 + 0.22 * fbm(flat, 2.0, 2, 4) + 0.12 * coat, 0.05, 1), closed=True, flip=True,
           keep=lambda C: ~((np.abs(C[:, 0]) < MOUTH_W / 2) & (C[:, 1] < 0) & (C[:, 2] < MOUTH_H)))
    # The collar: a ring of larger stones round the shaft, cracked and red from the fire.
    g = rng(a.name, "collar")
    widths = g.uniform(0.26, 0.62, 23)
    turns = np.concatenate([[0], np.cumsum(widths)]) / widths.sum() * 2 * math.pi
    for k in range(23):
        t, w = (turns[k] + turns[k + 1]) / 2, (turns[k + 1] - turns[k]) * 1.60
        high, deep = g.uniform(0.15, 0.31), g.uniform(0.46, 0.66)
        out = 1.80 - deep / 2 + g.uniform(-0.05, 0.05)
        block(a, (out * math.cos(t), out * math.sin(t), KILN_H + high / 2 - 0.05), (deep, w * g.uniform(0.92, 1.0), high), "LimeRockBurnt", ("collar", k), 4, chips=8, rough=0.022, matrix=turned(t + g.uniform(-.10, .10), g.uniform(-.09, .09), g.uniform(-.06, .06)), tone=g.uniform(0.2, 0.75))
    F, T = np.meshgrid(np.linspace(0, 1, 3), np.linspace(0, 2 * math.pi, 33, endpoint=False), indexing="ij")          # the bed that they lie on
    R = 1.17 + (_drum(KILN_H) - 0.05 - 1.17) * F
    ribbon(a, np.stack([R * np.cos(T), R * np.sin(T), KILN_H + 0.03 - 0.03 * F], -1), "LimeClay", tone=0.2, closed=True)
    # Inside, the last charge: broken limestone and wood in layers.
    Z, T = np.meshgrid(np.linspace(2.35, KILN_H + 0.03, 5), np.linspace(0, 2 * math.pi, 33, endpoint=False), indexing="ij")
    R = 1.20 + 0.03 * noise(np.stack([np.cos(T), np.sin(T), Z], -1), 4.0, 2)
    R[-1] = 1.17                              # one edge with the bed of the collar
    ribbon(a, np.stack([R * np.cos(T), R * np.sin(T), Z], -1), "LimeRockBurnt", tone=0.16, closed=True)
    top = heap(a, (0, 0, 2.44), 1.24, 1.24, 0.22, "LimeWhite", "charge", 5, 20, tone=0.20)
    g = rng(a.name, "charge")
    for k in range(26):
        t, r = g.uniform(0, 6.28), 1.05 * math.sqrt(g.random())
        x, y = r * math.cos(t), r * math.sin(t)
        rubble(a, [(x, y, float(top(x, y)))], g.uniform(0.16, 0.32), "LimeRock" if k % 3 else "LimeRockBurnt", ("load", k), 2, tone=(0.35, 0.8))
    for k in range(5):
        t = g.uniform(0, 3.14)
        c, d = np.array([g.uniform(-.4, .4), g.uniform(-.4, .4), 2.72]), np.array([math.cos(t), math.sin(t), g.uniform(-.12, .12)]) * 0.55
        log(a, c - d, c + d, 0.045, 0.04, "WoodCharred", ("fuel", k), sides=(6, 5, 4), seg=0.5)
    # The mouth: two courses of jambs under one long stone.
    _throat(a, -1.98, -0.95, MOUTH_W, MOUTH_H, "mouth")
    for s in (-1, 1):
        for k, (z, h, d) in enumerate(((0.21, 0.52, 0.60), (0.70, 0.44, 0.52), (1.02, 0.22, 0.58))):
            block(a, (s * (MOUTH_W / 2 + 0.15 + 0.02 * (k % 2)), -1.90 + 0.02 * k, z), (0.36 + 0.05 * (k == 0), d, h), "LimeRockBurnt" if k else "LimeRock", ("jamb", s, k), 5, chips=6, rough=0.014, matrix=turned(s * 0.12))
    block(a, (0.03, -1.95, MOUTH_H + 0.21), (1.72, 0.56, 0.33), "LimeRockBurnt", "lintel", 8, bevel=0.03, chips=9, rough=0.018, matrix=turned(0.0, 0.02), tone=0.4)
    shade(a, start, lambda V: 1 - 0.80 * np.clip(1.05 - np.abs(V[:, 0]) / 0.55, 0, 1) * smoothstep(2.7, 1.25, V[:, 2]) * smoothstep(0.75, 1.15, V[:, 2]) * (V[:, 1] < -1.3))
    # What was raked out of it.
    top = heap(a, (0.10, -2.25, 0.0), 0.95, 0.62, 0.20, "LimeWhite", "raked", 6, 22, sharp=1.1, tone=0.55)
    g = rng(a.name, "raked", "lumps")
    x, y = g.uniform(-.95, 1.05, 24), -2.25 + g.uniform(-.62, .42, 24)
    rubble(a, np.stack([x, y, np.maximum(top(x, y), 0)], -1), g.uniform(0.06, 0.17, 24), "LimeWhite", "raked", 2)
    dust(a, 0.55, 0.65, 0.55, 0.16, extra=lambda V, N: 0.85 * smoothstep(1.35, 3.0, V[:, 2]) * smoothstep(0.18, 0.62, noise(np.stack([np.arctan2(V[:, 1], V[:, 0]) * 3.2, V[:, 2] * 0.35, 0 * V[:, 2]], -1), 1.6, 9)) * (V[:, 2] < 3.0))
    ring = np.linspace(0, 2 * math.pi, 12, endpoint=False)
    a.ucx_hull([(r * math.cos(t), r * math.sin(t), z) for r, z in ((2.04, -0.1), (1.95, 1.4), (1.84, 3.22)) for t in ring])
    a.ucx_box((0, -1.98, 0.68), (1.62, 0.44, 1.38))


def _ruin_top(t):
    """Height of the broken wall round the ruin: it came down course by course, so its edge is a flight of steps. The breach looks to -Y."""
    t = np.asarray(t, float)
    q = np.abs((t + math.pi / 2 + math.pi) % (2 * math.pi) - math.pi)          # angle from the breach
    flat = np.stack([np.cos(t) * 2.2, np.sin(t) * 2.2, 0 * t], -1)
    whole = 0.42 + 1.95 * smoothstep(0.50, 1.45, q + 0.10 * noise(flat, 2.4, 8)) + 0.26 * noise(flat, 1.5, 5) * smoothstep(0.6, 1.2, q) - 0.45 * smoothstep(0.55, 0.0, np.abs(q - 2.35)) * (np.cos(t) > 0)
    step = 0.27
    part = whole / step - np.floor(whole / step)
    return step * (np.floor(whole / step) + smoothstep(0.32, 0.68, part))


RUIN_CUTS = (34, 45, 56, 67.5, 90, 112.5, 135, 157.5, 180)          # degrees from the breach


def kiln_ruin(a):
    """The same kiln, given up: one side fallen out to -Y, the lining bare and red, its stones lying where they fell. Three quarters of it hide a standing man."""
    crisp(a, 34)
    lines = [-0.12, 0.22, 0.54, 0.83, 1.12, 1.39, 1.66, 1.93, 2.18, 2.43]
    keep = lambda u0, u1, z0, z1: z0 + 0.62 * (z1 - z0) < float(_ruin_top(np.array((u0 + u1) / 2 / KILN_R)))
    edge = lambda radius: lambda u0, u1, z0, z1: z1 + 0.30 > min(float(_ruin_top(np.array(u / radius))) for u in np.linspace(u0 - 0.3, u1 + 0.3, 7))
    masonry(a, _around(), 2 * math.pi * KILN_R, lines, "wall", closed=True, wide=(0.30, 0.62), keep=keep, fine=1, back=edge(KILN_R))
    inner = 1.22

    def lining(u, z, d):
        t = np.asarray(u, float) / inner
        r = inner + 0.10 * np.asarray(z, float) / 2.4 - d
        return np.stack([r * np.cos(t), r * np.sin(t), np.asarray(z, float)], -1)

    masonry(a, lining, 2 * math.pi * inner, lines, "lining", "LimeRockBurnt", closed=True, wide=(0.28, 0.5), deep=0.035, turn=True, fine=1, back=edge(inner),
            keep=lambda u0, u1, z0, z1: z0 + 0.6 * (z1 - z0) < float(_ruin_top(np.array((u0 + u1) / 2 / inner))) and z1 > 0.3)
    m = 80
    t = np.linspace(0, 2 * math.pi, m, endpoint=False)
    H = _ruin_top(t)
    for r0, sign in ((None, 1), (inner, -1)):
        f = np.linspace(0, 1, 9)[:, None]
        Z = -0.12 + (H + 0.12)[None] * f
        R = (_drum(Z) - 0.04 if r0 is None else r0 + 0.10 * Z / 2.4 + 0.035) + 0.012 * noise(np.stack(np.broadcast_arrays(np.cos(t)[None] * 2, np.sin(t)[None] * 2, Z), -1), 5.0, 2)
        ribbon(a, np.stack([R * np.cos(t)[None], R * np.sin(t)[None], Z], -1), "LimeClay", tone=0.40 if sign > 0 else 0.18, closed=True, flip=sign > 0)
    f = np.linspace(0, 1, 5)[:, None]
    R = 1.26 + (_drum(H) - 0.03 - 1.26)[None] * f
    Z = H[None] + (0.05 + 0.10 * noise(np.stack(np.broadcast_arrays(R * np.cos(t)[None], R * np.sin(t)[None], 0 * R), -1), 3.2, 8)) * np.sin(math.pi * f)
    ribbon(a, np.stack([R * np.cos(t)[None], R * np.sin(t)[None], Z], -1), "LimeClay", tone=0.45, closed=True)
    g = rng(a.name, "top")
    for k in range(76):          # the heart of the wall shows as stones, two deep, all along the broken edge
        q = 2 * math.pi * (k // 2 + g.uniform(-.2, .2)) / 38
        h = min(float(_ruin_top(np.array(q + d))) for d in (-0.05, 0.0, 0.05))
        r = 1.42 + g.uniform(-.05, .05) if k % 2 else 1.73 + g.uniform(-.05, .03) - 0.05 * h
        s = g.uniform(0.26, 0.42)
        block(a, (r * math.cos(q), r * math.sin(q), h - 0.02 + g.uniform(-.03, .05)), (s * 0.95, s, s * g.uniform(0.55, 0.8)), "LimeRockBurnt" if k % 2 or g.random() < 0.1 else ("LimeRock", "LimeRockWarm")[k // 2 % 2], ("crown", k), 3, chips=6, rough=0.018, matrix=turned(q + g.uniform(-.4, .4), g.uniform(-.22, .22), g.uniform(-.22, .22)), tone=g.uniform(0.25, 0.75))
    # The fall: a fan of rubble from inside the shaft out through the breach.
    top = heap(a, (0.0, -1.15, -0.02), 1.30, 1.60, 0.56, "LimeClay", "fall", 8, 28, sharp=1.05, tone=0.42)
    inside = heap(a, (0.0, 0.25, 0.0), 1.30, 1.25, 0.62, "LimeClay", "inside", 6, 20, tone=0.30)
    for k in range(46):
        q, r = g.uniform(-1, 1), g.random() ** 0.7
        x, y = q * (0.55 + 0.75 * r) * 1.05, 0.7 - 3.6 * r
        z = max(float(top(x, y)), float(inside(x, y)), 0.0) if y < 1.2 else 0.0
        s = g.uniform(0.16, 0.46) * (1.0 if r < 0.8 else 0.75)
        block(a, (x, y, z + s * 0.12), (s, s * g.uniform(0.65, 0.95), s * g.uniform(0.5, 0.75)), "LimeRockBurnt" if g.random() < 0.35 else ("LimeRock", "LimeRockWarm")[k % 2], ("fallen", k), 5 if s > 0.3 else 3, chips=5, rough=0.05 * s,
              matrix=turned(g.uniform(0, 6.28), g.uniform(-.35, .35), g.uniform(-.35, .35)))
    dust(a, 0.42, 0.55, 0.5, 0.18)
    # Collision: the wall in short pieces whose tops follow the broken edge, right up to the breach, and the rubble as two low cones.
    for side in (-1, 1):
        for q0, q1 in zip(RUIN_CUTS[:-1], RUIN_CUTS[1:]):
            q0, q1 = math.radians(q0), math.radians(q1)
            ends = [(q, float(_ruin_top(np.array(side * q - math.pi / 2 + d))) + 0.07) for q, d in ((q0, side * 0.03), (q1, -side * 0.03))]
            low = [(r, -0.1) for r in (1.20, 2.04)]
            a.ucx_hull([(r * math.cos(side * q - math.pi / 2), r * math.sin(side * q - math.pi / 2), z) for q, tall in ends for r, z in low + [(1.24, tall), (2.04 - 0.09 * tall, tall)]])
    for height, more, x0, x1, y0, y1 in ((top, 0.16, -0.98, 0.98, -2.35, -0.55), (inside, 0.05, -1.05, 1.05, -0.62, 1.10)):          # more: the stones on it
        X, Y = np.meshgrid(np.linspace(x0, x1, 7), np.linspace(y0, y1, 6), indexing="ij")
        inner = np.hypot(X, Y) < 1.16 if height is inside else np.hypot(X, Y) < 9
        P = np.stack([X, Y, height(X, Y) + more], -1)[inner]
        P = P[P[:, 2] > more - 0.01]
        a.ucx_hull(np.concatenate([P, P * [1, 1, 0]]))


def kiln_mouth(a):
    """Front of a kiln that is dug into a slope: 4 m of retaining wall along X, 2.4 m high, with the stoking hole in the middle and a vent. The front faces -Y; the back belongs in the earth."""
    crisp(a, 34)
    H = 2.36
    crown = lambda u: H - 0.42 * smoothstep(0.95, 2.15, np.abs(np.asarray(u, float) - 2.0)) + 0.05 * noise(np.stack([np.asarray(u, float), 0 * np.asarray(u, float), 0 * np.asarray(u, float)], -1), 2.0, 3)

    def place(u, z, d):
        u, z, d = (np.asarray(v, float) for v in (u, z, d))
        return np.stack([u - 2.0, -0.42 + 0.16 * z / H - d + 0.10 * ((u - 2.0) / 2.0) ** 2, z], -1)

    w, h = 1.04, 1.16
    vent = (0.98, 1.60)
    keep = lambda u0, u1, z0, z1: not (u0 - 2.0 < w / 2 + 0.12 and u1 - 2.0 > -w / 2 - 0.12 and z0 < h + 0.18) and z0 + 0.6 * (z1 - z0) < float(crown((u0 + u1) / 2)) and not (abs((u0 + u1) / 2 - 2.0 - vent[0]) < 0.24 and z0 < vent[1] + 0.12 and z1 > vent[1] - 0.12)

    def look(u, z, g):
        far = min(0.80 - 0.25 * (z - 1.2) - abs(u - 2.0), z - 1.0)
        return ("LimeRockBurnt", 1.0) if far > g.uniform(-0.25, 0.20) else ("LimeRock", 1.0 - 0.3 * smoothstep(-0.7, 0.0, far))

    def daub(u, z):
        flat = np.stack([u, 0 * u, z], -1)
        return -0.045 + 0.115 * smoothstep(-0.05, 0.45, fbm(flat, 0.9, 3, 12)) * smoothstep(0.3, 0.9, z) + 0.012 * noise(flat, 6.0, 3)
    masonry(a, place, 4.0, [-0.12, 0.24, 0.57, 0.88, 1.17, 1.45, 1.72, 1.97, 2.20, 2.42], "wall", wide=(0.24, 0.62), keep=keep, look=look, bury=daub)
    U, F = np.meshgrid(np.linspace(0, 4.0, 45), np.linspace(0, 1, 15), indexing="ij")
    Z = -0.12 + (crown(U) + 0.10) * F
    flat = np.stack([U, 0 * U, Z], -1)
    P = place(U, Z, daub(U, Z))
    in_hole = lambda C: ((np.abs(C[:, 0]) < w / 2) & (C[:, 2] < h)) | ((np.abs(C[:, 0] - vent[0]) < 0.12) & (np.abs(C[:, 2] - vent[1]) < 0.12))
    ribbon(a, P, "LimeClay", tone=np.clip(0.42 + 0.2 * fbm(flat, 2.0, 2, 4), 0.05, 1), keep=lambda C: ~in_hole(C))
    U, F = np.meshgrid(np.linspace(0, 4.0, 14), np.linspace(0, 1, 4), indexing="ij")          # top and rough back
    Y0 = place(U, crown(U), -0.05)[..., 1]
    ribbon(a, np.stack([U - 2.0, Y0 + (0.55 - Y0) * F, crown(U) - 0.03 - 0.05 * F], -1), "LimeClay", tone=0.45)
    ribbon(a, np.stack([U - 2.0, 0 * U + 0.55, (crown(U) - 0.08) * (1 - F) - 0.12 * F], -1), "LimeClay", tone=0.35)
    for s in (0, 1):
        G, F = np.meshgrid(np.linspace(0, 1, 4), np.linspace(0, 1, 6), indexing="ij")          # from the face of the wall back, up to its top
        top = float(crown(4.0 * s)) - 0.05
        Z = -0.12 + (top + 0.02 - 0.05 * G + 0.12) * F
        front = place(0 * Z + 4.0 * s, Z, daub(0 * Z + 4.0 * s, Z))[..., 1]
        ribbon(a, np.stack([0 * Z + (-2.0 + 4.0 * s) * 0.999, front + (0.55 - front) * G, Z], -1), "LimeClay", tone=0.4, flip=s == 0)
        for k, z in enumerate((0.20, 0.62, 1.02, 1.40)):
            if z < top:
                block(a, ((-1 + 2 * s) * 1.86, 0.04 + 0.03 * (k % 2), z), (0.34, 0.86, 0.38), "LimeRock", ("quoin", s, k), 5, chips=6, rough=0.016, matrix=turned(0.04 * (k % 2)))
    for k in range(9):
        g = rng(a.name, "cope", k)
        u = 0.24 + 0.44 * k
        block(a, (u - 2.0, -0.02 + g.uniform(-.04, .04), float(crown(u)) + 0.03), (0.43, 0.72, g.uniform(0.17, 0.24)), "LimeRock", ("cope", k), 5, chips=6, rough=0.016, matrix=turned(g.uniform(-.06, .06), -math.atan(float(crown(u + 0.15) - crown(u - 0.15)) / 0.30)))
    _throat(a, -0.40, 0.50, w, h, "mouth")
    for s in (-1, 1):
        for k, (z, tall, d) in enumerate(((0.24, 0.58, 0.62), (0.76, 0.46, 0.54), (1.09, 0.22, 0.60))):
            block(a, (s * (w / 2 + 0.16 + 0.02 * (k % 2)), -0.32, z), (0.38, d, tall), "LimeRockBurnt" if k else "LimeRock", ("jamb", s, k), 5, chips=6, rough=0.015, matrix=turned(s * -0.03))
    block(a, (-0.02, -0.34, h + 0.22), (1.86, 0.58, 0.36), "LimeRockBurnt", "lintel", 8, bevel=0.03, chips=9, rough=0.018, matrix=turned(0, -0.015), tone=0.4)
    X, Z = np.meshgrid(np.linspace(-0.25, 0.25, 3), np.linspace(-0.25, 0.25, 3), indexing="ij")
    ribbon(a, np.stack([X + vent[0], 0 * X - 0.13, Z + vent[1]], -1), "LimeRockBurnt", tone=0.0)
    for k, (dx, dz, sx, sz) in enumerate(((0, 0.19, 0.48, 0.16), (0, -0.19, 0.44, 0.15), (-0.19, 0, 0.16, 0.27), (0.19, 0, 0.16, 0.25))):
        block(a, (vent[0] + dx, -0.30, vent[1] + dz), (sx, 0.40, sz), "LimeRockBurnt", ("vent", k), 4, chips=4, rough=0.012)
    shade(a, 0, lambda V: 1 - 0.80 * np.maximum(np.clip(1.1 - np.abs(V[:, 0]) / 0.62, 0, 1) * smoothstep(2.5, 1.35, V[:, 2]) * smoothstep(0.85, 1.25, V[:, 2]), np.clip(1.1 - np.abs(V[:, 0] - vent[0]) / 0.2, 0, 1) * smoothstep(2.3, 1.7, V[:, 2]) * (V[:, 2] > 1.68)) * (V[:, 1] < 0.0))
    g = rng(a.name, "raked")
    top = heap(a, (-0.12, -0.92, 0.0), 1.05, 0.55, 0.19, "LimeWhite", "raked", 6, 22, sharp=1.1, tone=0.55)
    x, y = g.uniform(-1.2, 1.0, 22), -0.95 + g.uniform(-.5, .3, 22)
    rubble(a, np.stack([x, y, np.maximum(top(x, y), 0)], -1), g.uniform(0.06, 0.18, 22), "LimeWhite", "raked", 2)
    dust(a, 0.5, 0.6, 0.5, 0.16)
    a.ucx_hull([(x, y, z) for x, z in ((-2.0, -0.1), (2.0, -0.1), (-2.0, 1.78), (2.0, 1.78), (-1.2, 2.46), (1.2, 2.46)) for y in (-0.44, 0.55)])


# Limestone for the kilns ----------------------------------------------------------------------------------------------------
def _wedges(a, piece, centre, size, matrix, key, side=-1, count=4):
    """A row of wedge holes along an upper edge, by which the block was split off: dark notches that lie on the surface of the piece."""
    M = np.asarray(matrix, float)
    V = (a.V[piece] - np.asarray(centre, float)) @ M
    face = V[V[:, 1] * side > size[1] * 0.30]
    for k in range(count):
        g = rng(a.name, key, "hole", k)
        x, tall, wide = size[0] * (-0.5 + (k + 0.7) / (count + 0.4)), g.uniform(0.085, 0.125), g.uniform(0.050, 0.068)
        near = face[np.abs(face[:, 0] - x) < 0.12]
        top = float(near[near[:, 1] * side > (near[:, 1] * side).max() - 0.05][:, 2].max())
        rows = []
        for f, w in ((0.0, 1.0), (0.4, 0.92), (0.8, 0.70), (1.0, 0.40)):
            for u in (-0.5, 0.0, 0.5):
                p = np.array([x + u * wide * w, 0.0, top - 0.004 - f * tall])
                d = np.hypot(face[:, 0] - p[0], face[:, 2] - p[2])
                n = np.argsort(d)[:4]
                p[1] = side * ((face[n, 1] * side).max() + (0.007 if u else 0.003))
                rows.append(p)
        P = np.array(rows).reshape(4, 3, 3) @ M.T + np.asarray(centre, float)
        ribbon(a, P, "LimeRockBurnt", tone=0.0, flip=side > 0)


def _pile(a, blocks, skids=(), key="pile"):
    """blocks: (centre, size, yaw in degrees, wedge holes). Each one is a hull of its own, so that a blade stops where the stone is."""
    for k, (c, s, yaw, holes) in enumerate(blocks):
        M = turned(math.radians(yaw))
        block(a, c, s, ("LimeRock", "LimeRockWarm", "LimeRock")[k % 3], (key, k), 10, bevel=0.022, chips=13, rough=0.016, matrix=M, tone=(0.62, 0.45, 0.70, 0.52, 0.38, 0.6)[k % 6])
        if holes:
            _wedges(a, len(a.V) - 1, c, s, M, (key, k), holes, 4 if s[0] > 1.0 else 3)
        a.ucx_box(c, np.asarray(s) - 0.02, M)
    for k, (p, q) in enumerate(skids):
        timber(a, p, q, 0.10, 0.075, "LimeWoodDark", (key, "skid", k), bevel=0.008, wear=0.006)


def _spalls(a, key, count, reach, size=(0.05, 0.17)):
    g = rng(a.name, key, "spalls")
    t = g.uniform(0, 6.28, count)
    r = 1 + 0.32 * g.random(count) ** 1.6
    edge = 1 / np.maximum(np.abs(np.cos(t)) / reach[0], np.abs(np.sin(t)) / reach[1])
    rubble(a, np.stack([edge * r * np.cos(t), edge * r * np.sin(t), 0 * t], -1), g.uniform(*size, count), "LimeRock", key, 2, tone=(0.5, 0.95))


def stack_a(a):
    """Limestone on wooden skids, 2.1 m along X and 1.78 m high."""
    crisp(a, 32)
    _pile(a, [((-0.50, 0.02, 0.36), (1.12, 1.00, 0.70), 2, 0), ((0.60, -0.03, 0.34), (0.94, 0.94, 0.68), -4, -1), ((0.02, 0.03, 1.035), (1.92, 0.88, 0.55), 1, -1), ((-0.36, -0.02, 1.55), (1.10, 0.80, 0.46), -3, 0), ((0.58, 0.05, 1.53), (0.70, 0.74, 0.42), 6, 0)],
          [((-0.62, -0.50, 0.735), (-0.60, 0.50, 0.735)), ((0.55, -0.48, 0.725), (0.58, 0.49, 0.725))], "a")
    _spalls(a, "chips", 22, (1.08, 0.54))
    dust(a, 0.75, 0.6, 0.40, 0.22)


def stack_b(a):
    """Four blocks and a sling, 1.5 m square and 1.76 m high; a lever leans on it."""
    crisp(a, 32)
    _pile(a, [((-0.40, 0.02, 0.33), (0.68, 1.30, 0.66), 3, 0), ((0.38, -0.05, 0.325), (0.72, 1.22, 0.65), -2, 0), ((0.02, -0.30, 0.955), (1.42, 0.60, 0.58), 2, -1), ((0.00, 0.33, 0.945), (1.30, 0.58, 0.56), -3, 1), ((-0.03, 0.02, 1.512), (1.36, 0.98, 0.50), 5, -1)], (), "b")
    M, c = turned(math.radians(5)), np.array([-0.03, 0.02, 1.512])
    stone = [(V - c) @ M for V in a.V if len(V) > 200 and V[:, 2].mean() > 1.4][0]
    for s in (-0.30, 0.34):                 # the ropes that lifted the last block are still under it, drawn tight round the stone
        near = stone[np.abs(stone[:, 0] - s) < 0.10][:, 1:]
        path = _girdle(near, 0.010)
        path = np.concatenate([path, path[:2]])
        rope(a, np.stack([0 * path[:, 0] + s, *path.T], -1) @ M.T + c, 0.014, ("sling", s), mat="LimeCord", smooth=False, caps=(False, False))
        knot = c + M @ np.array([s, *path[np.argmax(path[:, 1] - 0.4 * np.abs(path[:, 0] + 0.25))]])
        lashing(a, knot, M @ np.array([0, 1.0, 0]), 0.024, 3, 0.011, ("knot", s), 0.3)
    log(a, (1.05, -0.62, 0.0), (0.66, -0.36, 1.92), 0.040, 0.033, "LimeWood", "lever", bow=0.01, sides=(9, 6, 4))
    _spalls(a, "chips", 18, (0.80, 0.74))
    dust(a, 0.75, 0.6, 0.40, 0.22)


def stack_c(a):
    """A longer stack, 2.9 m along X: 1.75 m high on the left, half as high on the right, where a stone was taken away."""
    crisp(a, 32)
    _pile(a, [((-0.80, 0.0, 0.325), (1.22, 0.90, 0.65), -2, 0), ((0.46, 0.03, 0.34), (1.18, 0.96, 0.68), 3, 1), ((-0.66, 0.02, 0.945), (1.42, 0.84, 0.58), 2, -1), ((0.56, -0.02, 0.875), (0.92, 0.80, 0.38), -5, 0), ((-0.72, -0.02, 1.49), (1.46, 0.78, 0.50), -1, 0)],
          (), "c")
    block(a, (1.36, -0.05, 0.27), (0.52, 0.76, 0.50), "LimeRock", ("c", "slid"), 7, chips=10, rough=0.016, matrix=turned(0.35, 0.10, 0.06), tone=0.66)
    a.ucx_box((1.36, -0.05, 0.26), (0.52, 0.74, 0.50), turned(0.35))
    _spalls(a, "chips", 24, (1.52, 0.50))
    dust(a, 0.75, 0.6, 0.40, 0.22)


def quicklime(a):
    """Burnt lime as it comes from the kiln: lumps that fall to powder, 2 m across and 0.7 m high, with a wooden shovel in it."""
    crisp(a, 40)
    top = heap(a, (0, 0, 0), 1.06, 0.92, 0.72, "LimeWhite", "pour", 11, 36, tone=0.66)
    g = rng(a.name, "lumps")
    n = 74
    t, r = g.uniform(0, 6.28, n), g.random(n) ** 0.55 * 1.12
    x, y = r * 1.06 * np.cos(t), r * 0.92 * np.sin(t)
    rubble(a, np.stack([x, y, np.maximum(top(x, y), 0.0)], -1), g.uniform(0.05, 0.19, n) * (0.7 + 0.5 * r), "LimeWhite", "lumps", 2, tone=(0.45, 0.95))
    log(a, (0.30, -0.12, 0.42), (0.86, -0.50, 1.18), 0.017, 0.016, "LimeWood", "handle", sides=(8, 5, 4), bow=0.004)
    d = unit(np.array([0.30, -0.12, 0.42]) - np.array([0.86, -0.50, 1.18]))
    timber(a, np.array([0.30, -0.12, 0.42]) - d * 0.06, np.array([0.30, -0.12, 0.42]) + d * 0.30, 0.19, 0.020, "LimeWood", "blade", up=(0.3, -0.2, 1), bevel=0.006, wear=0.002, taper=0.9)
    dust(a, 0.8, 0.8, 0.8, 0.3)
    a.ucx_hull([(rr * 1.06 * math.cos(q), rr * 0.92 * math.sin(q), z) for rr, z in ((0.98, 0.0), (0.52, 0.36), (0.12, 0.62)) for q in np.linspace(0, 2 * math.pi, 10, endpoint=False)])


def quicklime_covered(a):
    """A long heap under straw mats, because rain sets quicklime on fire: 2.6 m along X, 0.75 m high, stones on the mats."""
    crisp(a, 40)
    top = heap(a, (0, 0, 0), 1.34, 0.80, 0.70, "LimeWhite", "pour", 9, 34, sharp=1.5, tone=0.62)
    pour = lambda x, y: np.maximum(top(x, y), (top(x - 0.1, y) + top(x + 0.1, y) + top(x, y - 0.1) + top(x, y + 0.1)) / 4)          # the mesh cuts the hollow at the foot short
    g = rng(a.name, "mats")
    MATS = ((-0.52, 0.02, 0.10, 0.62, 0.86), (0.42, -0.04, -0.12, 0.60, 0.84))
    for k, (cx, cy, yaw, l, w) in enumerate(MATS):
        U, W = np.meshgrid(np.linspace(-l, l, 15), np.linspace(-w, w, 19), indexing="ij")
        c, s = math.cos(yaw), math.sin(yaw)
        X, Y = cx + U * c - W * s, cy + U * s + W * c
        Z = np.maximum(pour(X, Y), 0.0) + 0.030 + 0.022 * k + 0.012 * noise(np.stack([X, Y, 0 * X], -1), 5.0, 3) + 0.05 * smoothstep(0.7, 1.0, np.abs(W) / w) * np.maximum(noise(np.stack([X, Y, 0 * X + 4], -1), 2.4, 3), 0)
        slab(a, np.stack([X, Y, Z], -1), 0.022, np.stack([U, W], -1) / 0.91, "ThatchCut", tone=0.42 + 0.12 * k)
        for v in (-0.8, -0.28, 0.28, 0.8):          # the twine that holds the straw
            P = np.stack([X[:, 0] * 0 + cx + U[:, 0] * c - v * w * s, cy + U[:, 0] * s + v * w * c, np.zeros(15)], -1)
            P[:, 2] = np.maximum(pour(P[:, 0], P[:, 1]), 0.0) + 0.052 + 0.022 * k
            tube(a, P[::2], 0.006, "Rope", ("twine", k, v), 4, uv_rope=True, caps=(False, False))
        for side in (-1, 1):
            n = 120
            q = g.uniform(-l, l, n)
            B = np.stack([cx + q * c - side * w * s, cy + q * s + side * w * c, 0 * q], -1)
            B[:, 2] = np.maximum(pour(B[:, 0], B[:, 1]), 0.0) + 0.035 + 0.02 * k
            blades(a, B, np.stack([-side * s + g.normal(0, .3, n), side * c + g.normal(0, .3, n), g.normal(-.15, .2, n)], -1), g.uniform(0.04, 0.14, n), 0.008, "StrawGold", ("fringe", k, side), 0.35, tone=g.uniform(0.1, 0.6, n))
    for k, (x, y) in enumerate(((-0.95, -0.38), (-0.40, 0.42), (0.02, -0.46), (0.55, 0.36), (0.86, -0.30), (-0.03, 0.06))):
        s, high = g.uniform(0.21, 0.31), lambda u, v: max(float(top(u, v)), 0.0)
        up = unit(np.array([(high(x - 0.1, y) - high(x + 0.1, y)) / 0.2, (high(x, y - 0.1) - high(x, y + 0.1)) / 0.2, 1.0]))
        e1, e2 = frame(up)                    # field stones, flat on the slope and a little sunk into the straw
        before, thick = len(a.V), s * g.uniform(0.42, 0.55)
        rock(a, (0, 0, 0), (s, s * g.uniform(0.62, 0.85), thick), ("LimeRock", "LimeRockWarm")[k % 2], ("weight", k), (5, 3, 2), cuts=8, rough=0.09, rot=g.uniform(0, 6.28), tone=g.uniform(0.35, 0.6))
        moved(a, before, np.stack([e1, e2, up], 1), np.array([x, y, high(x, y)]) + up * (0.043 + 0.36 * thick))
    x, y = g.uniform(-1.5, 1.5, 90), g.choice([-1, 1], 90) * g.uniform(0.40, 1.02, 90)
    bare = np.ones(90, bool)
    for cx, cy, yaw, l, w in MATS:
        u, v = (x - cx) * math.cos(yaw) + (y - cy) * math.sin(yaw), -(x - cx) * math.sin(yaw) + (y - cy) * math.cos(yaw)
        bare &= (np.abs(u) > l + 0.10) | (np.abs(v) > w + 0.10)
    x, y = x[bare][:26], y[bare][:26]
    rubble(a, np.stack([x, y, np.maximum(top(x, y), 0.0)], -1), g.uniform(0.05, 0.13, len(x)), "LimeWhite", "lumps", 2, tone=(0.45, 0.95))
    dust(a, 0.8, 0.6, 0.5, 0.3)
    a.ucx_hull([(rr * 1.34 * math.cos(q), rr * 0.80 * math.sin(q), z) for rr, z in ((0.98, 0.0), (0.62, 0.48), (0.25, 0.72)) for q in np.linspace(0, 2 * math.pi, 10, endpoint=False)])


def crumbs(a):
    """Lime and stone that fell from baskets and carts, over about 1.6 m of ground."""
    crisp(a, 40)
    g = rng(a.name)
    n = 46
    r, t = 0.85 * g.random(n) ** 0.65, g.uniform(0, 6.28, n)
    size = 0.022 + 0.085 * g.random(n) ** 2.6
    P = np.stack([r * np.cos(t), r * np.sin(t), 0 * r], -1)
    pick = g.random(n) < 0.6
    rubble(a, P[pick], size[pick], "LimeWhite", "white", 2, 0.30, (0.4, 0.9))
    rubble(a, P[~pick], size[~pick] * 1.15, "LimeRock", "stone", 2, 0.30, (0.4, 0.8))
    dust(a, 0.4, 0.0, 0.1, 0.2)


# Bamboo against guns --------------------------------------------------------------------------------------------------------
def _culm(a, p0, p1, r, key, mat, out=None, node=0.30, tone=None, sides=8, crush=None):
    """One bamboo of a bundle. With `out` only the half that looks that way is built, because the rest lies against its neighbours.
    crush: (metres from p0, metres either way) is trodden flat. Returns what _torn needs to go on with the same culm."""
    g = rng(a.name, key, "culm")
    p0, p1 = np.asarray(p0, float), np.asarray(p1, float)
    axis, length = unit(p1 - p0), float(np.linalg.norm(p1 - p0))
    s, k = [(0.0, 1.0)], g.uniform(0.15, 1.0) * node
    while k < length - 0.04:
        s += [(k - 0.012, 0.975), (k, 1.09), (k + 0.012, 0.975)]
        k += node * g.uniform(0.85, 1.2)
    s = np.array([v for v in s if v[0] >= 0] + [(length, 1.0)])
    if crush is not None:
        more = crush[0] + crush[1] * np.array([-1.0, -0.5, 0.0, 0.5, 1.0])
        more = more[(more > 0.03) & (more < length - 0.03)]
        s = np.concatenate([s, np.stack([more, 0 * more + 1], -1)])
        s = s[np.argsort(s[:, 0])]
    if out is None:
        e1, e2 = frame(axis)
        t, closed = np.linspace(0, 2 * math.pi, sides, endpoint=False), True
    else:
        e1 = unit(np.asarray(out, float) - axis * (np.asarray(out, float) @ axis))
        e2 = np.cross(axis, e1)
        t, closed = np.linspace(-1.95, 1.95, sides), False
    taper = 1 - 0.10 * s[:, 0] / length
    bend = 0.006 * length * np.sin(math.pi * s[:, 0] / length)[:, None] * (g.uniform(-1, 1) * e1 + g.uniform(-1, 1) * e2)
    ring = np.repeat((np.cos(t)[:, None] * e1 + np.sin(t)[:, None] * e2)[None], len(s), 0)
    if crush is not None:                    # flat and wide, split along both edges
        flat = np.clip(1 - np.abs(s[:, 0] - crush[0]) / crush[1], 0, 1)[:, None, None] ** 0.6
        ring = ring + flat * ((ring @ e1)[..., None] * e1 * 0.35 - (ring @ e2)[..., None] * e2 * 0.72)
        bend = bend - flat[:, 0] * r * 0.70 * e2          # and down on the ground
    R = (p0 + s[:, :1] * axis + bend)[:, None] + (r * taper * s[:, 1])[:, None, None] * ring
    facets = sides if closed else sides - 1
    grid = round_uv(mat, s[:, 0], r, facets, (a.name, key), closed, 2.0, spread=None if closed else 3.9)
    tone = g.uniform(0.2, 0.85) if tone is None else tone
    a.loft(R, quad_uv(grid), mat, caps=(False, False), closed=closed, tone=tone)
    return dict(key=key, mat=mat, tone=tone, length=length, r=r, sides=facets, ends=((p0, -axis, 0.0), (p1, axis, length)), taper=(1.0, 0.90))


def _torn(a, culm, end, kind, key, reach=1.0):
    """How a culm of _culm ends (0 at its foot, 1 at its head). "snap": broken across, short uneven teeth; "burst": a ball or a blow has split it, a few long slats of
    unequal length bend out. The slats are the wall of the culm itself, so they have its colour outside and the pale wood only inside."""
    p, axis, at = culm["ends"][end]
    r, m = culm["r"] * culm["taper"][end], culm["sides"]
    e1, e2 = frame(culm["ends"][1][1])
    g = rng(a.name, key, "torn")
    grid = round_uv(culm["mat"], np.array([0.0, 1.0]), culm["r"], m, (a.name, culm["key"]), True, 2.0)
    slope, base = grid[1, 0] - grid[0, 0], grid[0]          # UV per metre along the culm, and round it
    around = lambda t: np.stack([np.interp(t, np.arange(m + 1), base[:, k]) for k in (0, 1)], -1)
    wall = lambda t, rr: p + rr * (np.cos(t * 2 * math.pi / m)[..., None] * e1 + np.sin(t * 2 * math.pi / m)[..., None] * e2)
    # The dark inside, closed by the last joint.
    t = np.arange(m)
    deep = r * g.uniform(1.0, 2.2)
    R = np.stack([wall(t, r), wall(t, r * 0.80) - axis * 0.006, wall(t, r * 0.80) - axis * deep])
    R = R if end else R[:, ::-1]
    uv = np.stack(np.broadcast_arrays(np.linspace(0.12, 0.155, m + 1)[None], np.array([0, 0.004, 0.06])[:, None]), -1)
    a.loft(R[:2], quad_uv(uv[:2]), "LimeSplit", caps=(False, False), tone=0.45)
    a.loft(R[1:], quad_uv(uv[1:]), "LimeSplit", caps=(False, True), tone=0.10)
    if kind == "snap":
        cuts = np.sort(np.r_[0, g.choice(np.arange(1, m), 3, replace=False)])
    else:
        cuts = np.sort(np.r_[0, g.choice(np.arange(1, m), int(g.integers(2, 4)), replace=False)])
    cuts = np.r_[cuts, cuts[0] + m]
    longest = int(g.integers(len(cuts) - 1))
    for k in range(len(cuts) - 1):
        t0, t1 = cuts[k] + 0.0, cuts[k + 1] + 0.0
        if kind == "snap":
            long, bend, steps = g.uniform(0.008, 0.055), g.uniform(-0.1, 0.15), np.array([0.0, 1.0])
        else:
            long, bend, steps = (g.uniform(0.22, 0.42) if k == longest else g.uniform(0.02, 0.05) if g.random() < 0.35 else g.uniform(0.07, 0.22)), g.uniform(0.02, 0.32), np.array([0.0, 0.45, 0.8, 1.0])
        long = long * reach
        tip, side = g.uniform(0.10, 0.55), g.uniform(-0.7, 0.7)          # how blunt it ends, and towards which edge
        rows, inner, across = [], [], []
        middle, half, columns = (t0 + t1) / 2, (t1 - t0) / 2, max(3, int(t1 - t0) + 1)
        push = wall(np.array(middle), 1.0) - p
        for f in steps:
            w = half * (1 - (1 - tip) * f ** 1.7) * (1 + 0.10 * g.uniform(-1, 1) * (0 < f < 1))
            c = middle + side * (half - w)
            q = np.linspace(c - w, c + w, columns)
            shift = axis * long * f * (1 + 0.04 * g.uniform(-1, 1)) + push * long * bend * f ** 2
            ring = wall(q, r)
            rows.append(ring + shift)
            inner.append(ring + shift - push * r * 0.16 * np.sin(np.linspace(0, math.pi, columns))[:, None])
            across.append(around(q % m if t1 <= m else np.where(q > m, q - m, q)) + slope * (at + (1 if end else -1) * long * f))
        O, I, U = np.array(rows), np.array(inner), np.array(across)
        n = len(steps)
        i, j = np.meshgrid(np.arange(n - 1), np.arange(columns - 1), indexing="ij")
        quad = np.stack([i * columns + j, i * columns + j + 1, (i + 1) * columns + j + 1, (i + 1) * columns + j], -1).reshape(-1, 4)
        quad = quad if end else quad[:, ::-1]
        a.add(O, quad, U.reshape(-1, 2)[quad.reshape(-1)], culm["mat"], tone=culm["tone"])
        quad = quad[:, ::-1]
        pale = np.stack(np.broadcast_arrays(np.linspace(0.121, 0.153, columns)[None], steps[:, None] * long / 0.9), -1).reshape(-1, 2)
        a.add(I, quad, pale[quad.reshape(-1)], "LimeSplit", tone=g.uniform(0.35, 0.65))


def _half(a, p0, p1, r, key, mat, up):
    """Half a culm, split along its length; `up` is where its hollow looks."""
    g = rng(a.name, key, "half")
    p0, p1 = np.asarray(p0, float), np.asarray(p1, float)
    axis, length = unit(p1 - p0), float(np.linalg.norm(p1 - p0))
    e1 = unit(np.asarray(up, float) - axis * (np.asarray(up, float) @ axis))
    e2 = np.cross(axis, e1)
    joints = np.arange(g.uniform(0.08, 0.25), length - 0.05, 0.29)
    s = np.unique(np.round(np.r_[0, joints, length * 0.6, length], 4))
    t = np.linspace(math.pi * 0.5, math.pi * 1.5, 6)
    width = np.interp(s, [0, length * 0.6, length], [1, 1, g.uniform(0.25, 0.8)])          # it runs out where it tore
    bend = 0.02 * length * np.sin(math.pi * s / length)[:, None] * e1 * g.uniform(-1, 1)
    arc = lambda rr: (p0 + s[:, None] * axis + bend)[:, None] + rr * (np.cos(t)[None, :, None] * e1 + (np.sin(t)[None] * width[:, None])[..., None] * e2)
    shell, hollow = arc(r), arc(r * 0.80)
    tone = g.uniform(0.3, 0.8)
    n = len(s)
    i, j = np.meshgrid(np.arange(n - 1), np.arange(5), indexing="ij")
    quad = np.stack([i * 6 + j, i * 6 + j + 1, (i + 1) * 6 + j + 1, (i + 1) * 6 + j], -1).reshape(-1, 4)
    grid = round_uv(mat, s, r, 5, (a.name, key), False, 2.0, spread=math.pi)
    a.add(shell, quad, grid.reshape(-1, 2)[quad.reshape(-1)], mat, tone=tone)
    pale = np.stack(np.broadcast_arrays(np.linspace(0.121, 0.153, 6)[None], s[:, None] / 0.9), -1).reshape(-1, 2)
    a.add(hollow, quad[:, ::-1], pale[quad[:, ::-1].reshape(-1)], "LimeSplit", tone=g.uniform(0.3, 0.6))
    for k in (0, 5):                          # the torn edges
        rim = np.stack([shell[:, k], hollow[:, k]], 1)
        ribbon(a, rim, "LimeSplit", tone=0.75, flip=k == 5)
    for joint in joints:                      # the walls between the joints
        k = int(np.abs(s - joint).argmin())
        disc = hollow[k]
        for flip in (False, True):
            order = range(6) if not flip else range(5, -1, -1)
            a.add(disc, [tuple(order)], np.tile([0.137, 0.2], (6, 1)), "LimeSplit", tone=0.4)


def _cut_end(a, p, axis, r, key, wall=0.24):
    """The sawn end of a culm: a pale ring round a dark hole."""
    g = rng(a.name, key, "end")
    e1, e2 = frame(axis)
    t = np.linspace(0, 2 * math.pi, 8, endpoint=False)
    ring = np.cos(t)[:, None] * e1 + np.sin(t)[:, None] * e2
    axis = unit(axis)
    lean = g.uniform(-0.25, 0.25, 2)
    rise = (ring @ e1 * lean[0] + ring @ e2 * lean[1])[:, None] * axis
    R = np.stack([p + r * 0.93 * ring + r * rise - 0.10 * axis, p + r * ring + r * rise, p + r * (1 - wall) * ring + r * rise, p + r * (1 - wall) * ring - 0.035 * axis])
    uv = np.stack(np.broadcast_arrays(np.linspace(0.12, 0.155, 9)[None], np.linspace(0, 0.05, 4)[:, None]), -1)
    a.loft(R[:3], quad_uv(uv[:3]), "LimeSplit", caps=(False, False), tone=g.uniform(0.35, 0.8))
    a.loft(R[2:], quad_uv(uv[2:]), "WoodCharred", caps=(False, True), tone=0.12)


def _splinters(a, p, axis, r, key, count=7, length=(0.06, 0.24)):
    """A culm that a ball has burst: pale slats standing out from the break."""
    g = rng(a.name, key, "burst")
    e1, e2 = frame(axis)
    axis = unit(axis)
    t = 2 * math.pi * np.arange(count) / count + g.uniform(-.2, .2, count)
    out = np.cos(t)[:, None] * e1 + np.sin(t)[:, None] * e2
    for k in range(count):
        l = g.uniform(*length)
        w = 2 * math.pi * r / count * 0.9
        side = np.cross(axis, out[k])
        base = p + out[k] * r * 0.96 - axis * 0.03
        mid, tip = base + axis * l * 0.55 + out[k] * l * g.uniform(0.02, 0.25), base + axis * l + out[k] * l * g.uniform(0.1, 0.7)
        P = np.stack([np.stack([base - side * w / 2, base + side * w / 2]), np.stack([mid - side * w * 0.42, mid + side * w * 0.42]), np.stack([tip - side * w * 0.05, tip + side * w * 0.05])])
        slab(a, P, 0.004, np.stack(np.broadcast_arrays(np.array([0.125, 0.15])[None], np.linspace(0, l, 3)[:, None] / 0.9), -1), "LimeSplit", tone=g.uniform(0.35, 0.95))


def _bundle(a, foot, head, radius, key, count=13):
    """Bamboos tied into a roll. Returns the unit vector of its axis."""
    foot, head = np.asarray(foot, float), np.asarray(head, float)
    axis = unit(head - foot)
    e1, e2 = frame(axis)
    g = rng(a.name, key, "roll")
    r = math.pi * radius / count * 0.98
    for k in range(count):
        t = 2 * math.pi * (k + g.uniform(-.12, .12)) / count
        out = math.cos(t) * e1 + math.sin(t) * e2
        rr = r * g.uniform(0.84, 1.12)
        at = out * (radius - rr + g.uniform(-.006, .006))
        end = head + axis * g.uniform(-0.045, 0.045)
        green = "LimeBambooGreen" if g.random() < 0.42 else "LimeBamboo"
        _culm(a, foot + at + axis * g.uniform(0, .02), end + at, rr, (key, k), green, out, sides=5)
        _cut_end(a, end + at, axis, rr * 0.91, (key, k))
    t = np.linspace(0, 2 * math.pi, 12, endpoint=False)[:, None]          # nothing shines through between them
    core = (np.cos(t) * e1 + np.sin(t) * e2) * (radius - 1.05 * r)
    a.loft(np.stack([foot + core, head - axis * 0.035 + core]), np.zeros((1, 12, 4, 2)) + 0.3, "WoodCharred", caps=(False, True), tone=0.05)
    for k in range(6):           # the ones inside only show their ends
        t = 2 * math.pi * k / 5
        at = (math.cos(t) * e1 + math.sin(t) * e2) * radius * 0.42 * (k < 5)
        end = head + axis * g.uniform(-0.05, 0.03) + at
        _culm(a, end - axis * 0.12, end, r * 0.95, (key, "in", k), "LimeBamboo", None, sides=6)
        _cut_end(a, end, axis, r * 0.86, (key, "in", k))
    return axis


BUNDLES = ((-0.735, 0.186), (-0.365, 0.180), (0.005, 0.192), (0.378, 0.182), (0.742, 0.184))


def bundle(a):
    """Bamboo bundles against guns: five rolls side by side on a trestle, 1.9 m along X and 1.74 m high. The front looks to -Y."""
    crisp(a, 62)
    lean = 0.27
    for k, (x, r) in enumerate(BUNDLES):
        g = rng(a.name, "roll", k)
        foot, head = np.array([x + g.uniform(-.012, .012), -0.24 + g.uniform(-.015, .015), 0.0]), np.array([x + g.uniform(-.02, .02), -0.24 + lean + g.uniform(-.02, .02), 1.71 + g.uniform(-.035, .045)])
        axis = _bundle(a, foot, head, r, ("roll", k))
        for n, z in enumerate((0.26, 0.86, 1.45)):
            lashing(a, foot + axis * (z + g.uniform(-.03, .03)), axis, r + 0.008, 3, 0.0105, ("tie", k, n), 0.03)
    # A pole across the front and one behind, tied through the gaps.
    slope = lean / 1.71
    for z, y, mat in ((1.16, -1, "LimeBamboo"), (0.56, 1, "LimeWood"), (1.40, 1, "LimeWood")):
        mid = -0.24 + slope * z + y * 0.222
        if mat == "LimeBamboo":
            bamboo(a, (-1.00, mid, z), (1.00, mid + 0.01, z + 0.02), 0.026, 0.023, ("pole", z, y), mat=mat, sides=(8, 6, 4))
        else:
            log(a, (-0.98, mid + 0.01, z), (0.98, mid + 0.01, z), 0.036, 0.032, mat, ("pole", z, y), sides=(8, 6, 4))
        for x in (-0.55, 0.19, 0.56):
            lashing(a, (x, mid, z), (1, 0, 0), 0.048, 3, 0.007, ("knot", z, y, x), 0.4)
    # The trestle behind: two legs that carry the load, a brace each and a beam on the ground.
    for s in (-1, 1):
        log(a, (s * 0.80, 0.86, 0.0), (s * 0.74, 0.225, 1.50), 0.045, 0.038, "LimeWoodDark", ("leg", s), sides=(9, 6, 4))
        log(a, (s * 0.80, 0.05, 0.07), (s * 0.80, 0.98, 0.05), 0.045, 0.040, "LimeWoodDark", ("sole", s), sides=(8, 6, 4))
        log(a, (s * 0.79, 0.09, 0.60), (s * 0.79, 0.66, 0.58), 0.030, 0.028, "LimeWoodDark", ("tie", s), sides=(7, 5, 4))
        lashing(a, (s * 0.745, 0.255, 1.40), (1, 0, 0.3), 0.070, 3, 0.008, ("leg", s), 0.3)
    log(a, (-0.98, 0.80, 0.115), (0.98, 0.82, 0.115), 0.038, 0.034, "LimeWoodDark", "spreader", sides=(8, 6, 4))
    g = rng(a.name, "shots")
    for k in range(12):             # it has been shot at before: a dark hole in a long pale split
        (x0, r), z = BUNDLES[(k * 2 + k // 5) % 5], g.uniform(0.45, 1.6)
        q = g.uniform(-0.75, 0.75)
        out = unit(np.array([math.sin(q), -math.cos(q), 0.0]) + [0, 0, slope * math.cos(q)])
        side = unit(np.cross([0, 0, 1.0], -out))
        p = np.array([x0, -0.24 + slope * z, z]) + out * (r + 0.004)
        l, w = g.uniform(0.05, 0.17), g.uniform(0.007, 0.012)
        gash = [(0.2 * w, -l), (w * 0.5, -l * 0.55), (w * 0.4, -l * 0.30), (w * 1.1, 0), (w * 0.8, l * 0.35), (w * 0.3, l * 0.45), (0, l * 1.1), (-w * 0.7, l * 0.5), (-w * 0.5, l * 0.2), (-w * 1.1, 0), (-w * 0.3, -l * 0.5)]
        _patch(a, p, side, np.cross(out, side), gash, "LimeSplit", 0.0, g.uniform(0.35, 0.8))
        q = np.linspace(0, 2 * math.pi, 8, endpoint=False)
        _patch(a, p, side, np.cross(out, side), np.stack([0.009 * np.cos(q), 0.013 * np.sin(q)], -1), "WoodCharred", 0.002, 0.0)
        _splinters(a, p - out * 0.004, out, 0.010, ("ball", k), 3, (0.02, 0.05))
    dust(a, 0.55, 0.65, 0.45, 0.22)
    a.ucx_hull([(x, y, z) for x in (-0.94, 0.94) for y, z in ((-0.44, 0.0), (-0.03, 0.0), (-0.19, 1.74), (0.24, 1.74))])
    a.ucx_hull([(x, y, z) for x in (-0.86, 0.86) for y, z in ((0.0, 0.0), (0.94, 0.0), (0.20, 1.50), (0.30, 1.50))])


def bundle_broken(a):
    """What five volleys leave of it: one roll shot off and fallen forward, one fallen back, both still held by a rope, stumps of the other three, and loose culms,
    some split along their length and some trodden flat. Nothing higher than the knee, no collision; it covers 2.6 m along X and 3.1 m along Y."""
    crisp(a, 62)
    g = rng(a.name, "wreck")
    shades = ("LimeBamboo", "LimeBambooGreen")

    def broken(p0, p1, r, key, kinds, **more):
        culm = _culm(a, p0, p1, r, key, shades[int(rng(a.name, key).random() < 0.42)], None, sides=7, **more)
        for end, kind in enumerate(kinds):
            if kind == "cut":
                p, axis, _ = culm["ends"][end]
                _cut_end(a, p, axis, r * culm["taper"][end], (key, end))
            elif kind:
                _torn(a, culm, end, kind, (key, end))
    # Two rolls on the ground: the rope at the foot still holds, the broken ends spread.
    for name, foot, way, r, count in (("front", (-0.86, -0.24), (0.30, -1.0), 0.150, 9), ("back", (0.34, 0.16), (0.36, 0.95), 0.145, 8)):
        way = unit(np.array([*way, 0.0]))
        across = np.array([-way[1], way[0], 0.0])
        foot = np.array([*foot, 0.0])
        for k in range(count + 3):
            t = 2 * math.pi * k / count + 0.3
            ring = (math.cos(t), math.sin(t)) if k < count else (0.42 * math.cos(2.1 * k), 0.42 * math.sin(2.1 * k))
            rr = g.uniform(0.033, 0.040)
            x, z = ring[0] * (r - rr) * 1.15, max(rr, r * 0.86 + ring[1] * (r - rr) * 0.86)
            long = g.uniform(0.55, 0.92)
            far = x * (1 + 1.1 * long) + g.uniform(-.03, .03)
            low = max(rr, z - 0.55 * long * z * g.uniform(0.5, 1.0))
            p0, p1 = foot + way * g.uniform(-.04, .02) + across * x + [0, 0, z], foot + way * long + across * far + [0, 0, low]
            broken(p0, p1, rr, (name, k), ("cut", ("burst", "snap", "snap", "burst", "burst")[k % 5]))
        lashing(a, foot + way * 0.17 + [0, 0, r * 0.86], way, r * 1.03, 3, 0.0105, (name, "tie"), 0.04)
    # Stumps of the other three, still in the ground where they stood.
    for k, (x, r, n) in enumerate(((-0.365, 0.180, 6), (0.005, 0.192, 4), (0.742, 0.184, 6))):
        for c in range(n):
            t = 2 * math.pi * (c + g.uniform(-.2, .2)) / n
            rr = g.uniform(0.034, 0.041)
            p = np.array([x + math.cos(t) * (r - rr) * 0.9, -0.10 + math.sin(t) * (r - rr) * 0.9, 0.0])
            d = unit(np.array([math.cos(t) * g.uniform(0, .22) + g.uniform(-.08, .08), math.sin(t) * g.uniform(0, .22) + g.uniform(-.08, .08), 1.0]))
            culm = _culm(a, p, p + d * (g.uniform(0.13, 0.30) if c % 3 else g.uniform(0.16, 0.28)), rr, ("stump", k, c), shades[int(g.random() < 0.42)], None, sides=7)
            _torn(a, culm, 1, "snap" if c % 3 else "burst", ("stump", k, c), 1.0 if c % 3 else 0.7)
        lashing(a, (x, -0.10, 0.085), (0, 0, 1), r * 0.96, 3 if k != 1 else 2, 0.0105, ("foot", k), 0.08)
    # Loose culms: thrown about, so none lies like the next.
    loose = ((-1.15, 0.10, 62, 0.95), (-0.62, 0.42, 128, 0.80), (-0.20, 0.30, 84, 0.92), (-0.86, 0.95, 12, 0.70), (0.95, 0.30, 100, 0.78), (0.62, -0.30, -52, 0.86), (0.15, -0.34, -96, 0.98),
             (0.38, -0.98, 14, 0.74), (-0.28, -0.62, -20, 0.66), (-1.28, -0.55, -72, 0.60), (1.18, -0.42, -118, 0.72), (-0.05, 1.02, 164, 0.62))
    for k, (x, y, yaw, long) in enumerate(loose):
        yaw = math.radians(yaw + g.uniform(-6, 6))
        d, rr = np.array([math.cos(yaw), math.sin(yaw), 0.0]), g.uniform(0.031, 0.041)
        lift = (0.0, 0.0, 0.075, 0.0, 0.0, 0.06)[k % 6]
        p0, p1 = np.array([x, y, rr + lift]), np.array([x, y, rr]) + d * long
        if k % 4 == 1:
            _half(a, p0, p1, rr, ("loose", k), shades[k // 4 % 2], (g.uniform(-.4, .4), g.uniform(-.4, .4), 1.0))
        else:
            broken(p0, p1, rr, ("loose", k), (("burst", "cut"), None, ("snap", "burst"), ("cut", "snap"))[k % 4], crush=(long * g.uniform(0.35, 0.65), 0.16) if k % 4 == 3 else None)
    log(a, (-0.98, 0.62, 0.115), (0.02, 0.88, 0.048), 0.045, 0.040, "LimeWoodDark", "leg", sides=(8, 6, 4))
    log(a, (0.52, 0.42, 0.045), (1.22, 1.06, 0.050), 0.042, 0.036, "LimeWoodDark", "leg2", sides=(8, 6, 4))
    log(a, (-0.62, -1.02, 0.036), (0.72, -0.74, 0.105), 0.034, 0.030, "LimeWood", "rail", sides=(8, 6, 4))
    for k in range(4):                                        # cut ropes
        x, y = g.uniform(-.8, .8), g.uniform(-.75, .75)
        P, way = [(x, y, 0.03)], g.uniform(0, 6.28)
        for _ in range(6):
            way += g.normal(0, 0.9)
            P.append((P[-1][0] + 0.11 * math.cos(way), P[-1][1] + 0.11 * math.sin(way), g.uniform(0.012, 0.03)))
        rope(a, P, 0.0105, ("cut", k))
    n = 110
    base = np.stack([g.normal(0, 0.50, n).clip(-1.2, 1.2), -0.05 + g.normal(0, 0.48, n).clip(-1.2, 1.2), g.uniform(0.002, 0.008, n)], -1)
    yaw = g.uniform(0, 6.28, n)
    blades(a, base, np.stack([np.cos(yaw), np.sin(yaw), g.normal(0.04, 0.05, n)], -1), g.uniform(0.04, 0.20, n), 0.012, "LimeSplit", "slivers", 0.04, tone=g.uniform(0.2, 0.7, n))
    dust(a, 0.16, 0.26, 0.09, 0.05)


# Gun platform ---------------------------------------------------------------------------------------------------------------
DECK = 1.2


def _crib(a, x0, x1, y, top, key, count, r=0.098):
    """Logs laid on each other along X; top(x) is where the deck begins, and six logs of the usual radius reach it. Logs that would come out of a sloping top end earlier."""
    for k in range(count):
        z = r + 2 * r * 0.97 * k
        lo = x0
        while lo < x1 and top(lo) < z + r:
            lo += 0.02
        if x1 - lo < 0.35:
            continue
        g = rng(a.name, key, k)
        log(a, (lo + g.uniform(0, 0.015), y, z), (x1 - g.uniform(0, 0.015), y, z), r * g.uniform(0.97, 1.02), r * g.uniform(0.92, 1.0), "BarkCedar" if g.random() < 0.4 else "LimeWood", (key, k), bow=0.001, rough=0.005, sides=(11, 7, 5), seg=0.4)


def _closed_end(a, x, side, top, key, r=0.098):
    """The end of a crib: logs across, as high as those along the sides, and the rubble and earth that they hold back. side: +1 for the end that looks to +X."""
    for k in range(6):
        z = r + 2 * r * 0.97 * k
        log(a, (x, -0.79, z), (x, 0.79, z), r * 0.98, r * 0.95, "LimeWood", (key, "end", k), sides=(10, 6, 4), bow=0.001, rough=0.004, seg=0.6)
    Y, F = np.meshgrid(np.linspace(-0.82, 0.82, 12), np.linspace(0, 1, 8), indexing="ij")
    X = x - side * 0.055 + side * 0.022 * noise(np.stack([0 * Y + x, Y * 2, F * 2], -1), 3.0, 2)
    ribbon(a, np.stack([X, Y, -0.05 + (top + 0.05) * F], -1), "LimeClay", tone=0.30, flip=side < 0)
    g = rng(a.name, key, "fill")
    for k in range(9):                        # stones between the logs
        s = g.uniform(0.10, 0.17)
        lump(a, (x + side * 0.02, -0.72 + 0.18 * k + g.uniform(-.04, .04), 2 * r * 0.97 * int(g.integers(1, 6)) + 0.004), s, "LimeRock", (key, "fill", k), 2, g.uniform(0.3, 0.7))


def platform(variant):
    """Two metres of the gun platform along +X, 2 m deep and 1.2 m high: a crib of logs filled with rubble and earth under a plank deck."""
    def make(a):
        crisp(a, 40)
        top = lambda x: DECK - 0.050
        for s in (-1, 1):
            _crib(a, 0.03, 1.97, s * 0.86, top, ("long", s), 6)
            for x in (0.32, 1.68):          # stakes outside the logs hold them
                g = rng(a.name, "stake", s, x)
                log(a, (x + g.uniform(-.05, .05), s * 1.0, -0.35), (x, s * 0.985, 1.10 + g.uniform(-.03, .02)), 0.055, 0.050, "LimeWoodDark", ("stake", s, x), sides=(9, 6, 4))
        for x, s in ((0.13, -1), (1.87, 1)):          # the ends, so that the row may stop anywhere
            _closed_end(a, x, s, DECK - 0.05, ("cross", s))
        n = 7
        for s in (-1, 1):                    # earth between the logs
            X, Z = np.meshgrid(np.linspace(0.13, 1.87, n), np.linspace(-0.05, DECK - 0.05, 5), indexing="ij")
            ribbon(a, np.stack([X, s * (0.80 + 0.01 * noise(np.stack([X, Z, 0 * X], -1), 4.0, 2)), Z], -1), "LimeClay", tone=0.28, flip=s > 0)
        x, k = 0.0, 0
        g = rng(a.name, "deck")
        widths = g.uniform(0.14, 0.20, 12)
        widths *= 2.0 / widths.sum()
        for w in widths:
            mat = "LimeWood" if (k + variant) % 4 else "WoodPale"
            timber(a, (x + w / 2, -1.02 + g.uniform(-.03, .03), DECK - 0.0275), (x + w / 2, 1.02 + g.uniform(-.03, .03), DECK - 0.0275), w - 0.010, 0.055, mat, ("plank", k), bevel=0.006, wear=0.002, bow=0.0, seg=0.4, tone=g.uniform(0.25, 0.8))
            x, k = x + w, k + 1
        if variant:                          # powder has burnt here, and stones wedge the foot
            for q in range(7):
                h = rng(a.name, "wedge", q)
                s = h.uniform(0.20, 0.42)
                lump(a, (0.16 + 0.28 * q + h.uniform(-.05, .05), -1.09 - h.uniform(0, 0.10), s * 0.16), s, "LimeRock", ("wedge", q), 3, h.uniform(0.3, 0.75))
        dust(a, 0.42, 0.55, 0.45, 0.16)
        a.ucx_box((1.0, 0, DECK / 2), (2.0, 2.04, DECK))
    return make


def ramp(a):
    """Way up to the platform: 4 m along +X from the ground to 1.2 m, 2 m wide, planks with cleats. The collision is one even slope."""
    crisp(a, 40)
    L = 4.0
    top = lambda x: DECK * x / L - 0.075
    slope = np.array([L, 0, DECK]) / math.hypot(L, DECK)
    normal = np.array([-slope[2], 0, slope[0]])
    for s in (-1, 1):
        _crib(a, 0.25, L - 0.03, s * 0.86, top, ("side", s), 6)
        for x in (1.75, 2.75, 3.68):
            log(a, (x, s * 1.0, -0.35), (x, s * 0.985, top(x) - 0.05), 0.055, 0.050, "LimeWoodDark", ("stake", s, x), sides=(9, 6, 4))
        timber(a, np.array([0.10, s * 0.93, 0]) - normal * 0.075 + slope * 0.02, np.array([L, s * 0.93, DECK]) - normal * 0.105 - slope * 0.03, 0.10, 0.11, "LimeWoodDark", ("string", s), up=normal, bevel=0.008, wear=0.004, bow=0.0)
        F, X = np.meshgrid(np.linspace(0, 1, 4), np.linspace(0.3, L - 0.13, 12), indexing="ij")
        Z = -0.05 + (np.maximum(DECK * X / L - 0.07, 0) + 0.05) * F
        ribbon(a, np.stack([X, 0 * X + s * 0.80, Z], -1), "LimeClay", tone=0.28, flip=s < 0)
    _closed_end(a, L - 0.13, 1, DECK - 0.09, "cross", 0.0955)
    length, x, k = math.hypot(L, DECK), 0.0, 0
    g = rng(a.name, "deck")
    widths = g.uniform(0.15, 0.20, 24)
    widths *= length / widths.sum()
    for w in widths:
        p = slope * (x + w / 2) - normal * 0.0225
        timber(a, p + [0, -1.02 + g.uniform(-.03, .03), 0], p + [0, 1.02 + g.uniform(-.03, .03), 0], w - 0.010, 0.045, "LimeWood" if k % 5 else "WoodPale", ("plank", k), up=normal, bevel=0.006, wear=0.002, bow=0.0, seg=0.5, tone=g.uniform(0.25, 0.8))
        if k % 2:                            # cleats, no higher than a sandal
            timber(a, p + normal * 0.030 + [0, -0.80, 0], p + normal * 0.030 + [0, 0.80, 0], 0.035, 0.016, "LimeWoodDark", ("cleat", k), up=normal, bevel=0.004, wear=0.002, bow=0.0, seg=0.8)
        x, k = x + w, k + 1
    dust(a, 0.42, 0.55, 0.45, 0.16)
    a.ucx_hull([(0, y, z) for y in (-1.02, 1.02) for z in (0.0, -0.12)] + [(L, y, z) for y in (-1.02, 1.02) for z in (0.0, DECK)])


# Fire for the guns -----------------------------------------------------------------------------------------------------------
def _hank(a, hook, drop, key, wide=0.075, turns=6, flat=None, tail=True):
    """Slow match, a cord as thick as a small finger, in a hank over a peg; the free end hangs lower and glows. `flat` lays it on the ground at that height."""
    g = rng(a.name, key, "hank")
    t = np.linspace(0, 2 * math.pi * turns, 11 * turns + 1)
    grow = 1 + 0.10 * np.sin(t * 0.31 + g.uniform(0, 6)) + 0.03 * t / turns
    spread = 0.036 / turns * (t / (2 * math.pi) - turns / 2) + 0.004 * np.sin(2.3 * t)
    x, z = wide * np.sin(t) * grow * (0.75 + 0.35 * np.cos(t)), -drop / 2 * (1 - np.cos(t)) * grow
    if flat is None:
        P = np.stack([hook[0] + x, hook[1] + spread, hook[2] + z], -1)
        if tail:
            end = P[-1]
            l = drop * g.uniform(1.12, 1.38)
            P = np.concatenate([P, end + np.stack([0.03 * np.sin(np.linspace(0, 2.4, 6)[1:]) + wide * 0.9 * np.linspace(0, 1, 6)[1:], 0 * np.linspace(0, 1, 5) - 0.022, -l * np.linspace(0, 1, 6)[1:]], -1)])
    else:
        yaw = g.uniform(0, 6.28)
        c, s = math.cos(yaw), math.sin(yaw)
        u, v = x * 1.7, z + drop / 2
        P = np.stack([hook[0] + u * c - v * s, hook[1] + u * s + v * c, flat + 0.006 + 0.012 * np.abs(np.sin(t * 1.3)) + 0 * t], -1)
        if tail:
            d = np.array([math.cos(yaw + 0.6), math.sin(yaw + 0.6), 0])
            P = np.concatenate([P, P[-1] * [1, 1, 0] + [0, 0, flat + 0.006] + d * np.linspace(0, 0.34, 5)[1:, None]])
    tube(a, P, 0.0060, "LimeCord", (key, "cord"), 5, uv_rope=True, tone=g.uniform(0.4, 0.8))
    if tail:
        d = unit(P[-1] - P[-2])
        tube(a, np.stack([P[-1], P[-1] + d * 0.016]), [0.0066, 0.0066], "WoodCharred", (key, "ash"), 5, tone=0.5, caps=(False, False))
        tube(a, np.stack([P[-1] + d * 0.014, P[-1] + d * 0.036]), [0.0078, 0.0045], "LimeGlow", (key, "tip"), 5)


def _firepot(a, centre, key, whole=True):
    """Clay pot with embers in sand, from which the matches are lit."""
    centre = np.asarray(centre, float)
    from room_kit_village import lathe
    if whole:
        lathe(a, [(0.085, 0.0), (0.135, 0.05), (0.155, 0.13), (0.142, 0.205), (0.155, 0.225), (0.135, 0.225), (0.125, 0.20), (0.120, 0.165)], "ClayBaked", centre, (20, 12, 8), rough=0.006, tone=0.45)
        g = rng(a.name, key)
        for k in range(12):
            t, r = g.uniform(0, 6.28), 0.095 * math.sqrt(g.random())
            rock(a, centre + [r * math.cos(t), r * math.sin(t), 0.178], g.uniform(0.035, 0.065, 3), "LimeGlow" if k % 3 else "WoodCharred", (key, "coal", k), (2, 2, 2), cuts=4)


RACK = 0.70
_pent = lambda y: 1.680 - 0.316 * abs(y)          # middle of the roof boards over the rack


def match_rack(a):
    """Rack for the slow matches of one file of guns: hanks on pegs under a narrow board roof, their ends alight, a fire pot and a water bucket. 1.7 m along X, 1.75 m high; it faces -Y."""
    crisp(a, 45)
    for s in (-1, 1):
        timber(a, (s * RACK, 0, 0.0), (s * RACK, 0, 1.655), 0.085, 0.085, "LimeWoodDark", ("post", s), bevel=0.010, wear=0.004)
        timber(a, (s * RACK, -0.36, 0.045), (s * RACK, 0.36, 0.045), 0.10, 0.09, "LimeWoodDark", ("sole", s), bevel=0.010, wear=0.006)
        for q in (-1, 1):
            timber(a, (s * RACK, q * 0.30, 0.09), (s * RACK, q * 0.045, 0.46), 0.045, 0.05, "LimeWoodDark", ("strut", s, q), up=(1, 0, 0), bevel=0.006, wear=0.003)
        for q in (-1, 1):                    # rafters, let into the post under the ridge
            timber(a, (s * RACK, q * 0.01, _pent(0.01) - 0.036), (s * RACK, q * 0.33, _pent(0.33) - 0.036), 0.055, 0.050, "LimeWoodDark", ("rafter", s, q), bevel=0.006, wear=0.002, bow=0.0)
    timber(a, (-0.86, 0, 1.38), (0.86, 0, 1.38), 0.055, 0.090, "LimeWood", "bar", bevel=0.010, wear=0.004)
    timber(a, (-0.74, 0, 0.44), (0.74, 0, 0.44), 0.050, 0.065, "LimeWood", "low", bevel=0.008, wear=0.004)
    for s in (-1, 1):                        # two boards on each side keep the rain off, the upper one laps over the lower
        for k, (y, x0, x1) in enumerate(((0.262, -0.93, 0.95), (0.098, -0.95, 0.925))):
            c = np.array([0, s * y, _pent(y) + 0.016 * k])
            timber(a, c + [x0 - 0.01 * s, 0, 0], c + [x1 + 0.012 * s, 0, 0], 0.182, 0.020, "LimeWood", ("roof", s, k), up=(0, s * (0.30 - 0.09 * k), 0.95), bevel=0.004, wear=0.003, bow=0.0, tone=(0.35, 0.62)[k] + 0.08 * s)
    timber(a, (-0.96, 0, _pent(0) + 0.030), (0.96, 0, _pent(0) + 0.030), 0.085, 0.030, "LimeWoodDark", "ridge", bevel=0.006, wear=0.002, bow=0.0)
    for k in range(6):
        g = rng(a.name, "peg", k)
        x = -0.55 + 0.22 * k
        log(a, (x, 0.01, 1.375), (x, -0.125, 1.402), 0.012, 0.010, "WoodPale", ("peg", k), sides=(6, 5, 4), bow=0)
        if k != 4:
            _hank(a, (x, -0.075, 1.405), g.uniform(0.40, 0.52), ("hank", k))
    log(a, (0.33, 0.0, 1.375), (0.33, 0.125, 1.402), 0.012, 0.010, "WoodPale", "peg_back", sides=(6, 5, 4), bow=0)
    _hank(a, (0.33, 0.080, 1.405), 0.46, "spare", tail=False)
    _firepot(a, (-0.34, -0.10, 0.0), "pot")
    tub(a, (0.36, 0.02, 0.0), 0.125, 0.150, 0.26, "bucket", 14, "LimeWood", (0.22, 0.78), 0.19, 0.014, fill="RoomStillWater")
    dust(a, 0.55, 0.6, 0.35, 0.18)
    a.ucx_box((0, 0, 0.84), (1.62, 0.34, 1.68))


def match_rack_broken(a):
    """The rack after somebody has smashed it: posts snapped, bar and roof on the ground, matches trodden out, the pot in pieces. Below the knee, no collision."""
    crisp(a, 45)
    for s, (h, dx) in ((-1, (0.40, 0.06)), (1, (0.22, -0.03))):
        timber(a, (s * RACK, -0.36, 0.045), (s * RACK + 0.02 * s, 0.36, 0.045), 0.10, 0.09, "LimeWoodDark", ("sole", s), bevel=0.010, wear=0.006)
        timber(a, (s * RACK, 0, 0.0), (s * RACK + dx, 0.03, h), 0.085, 0.085, "LimeWoodDark", ("post", s), bevel=0.010, wear=0.005)
        g = rng(a.name, "snap", s)
        for k in range(6):
            p = np.array([s * RACK + dx + g.uniform(-.032, .032), 0.03 + g.uniform(-.032, .032), h - 0.03])
            timber(a, p, p + [g.uniform(-.02, .02), g.uniform(-.02, .02), g.uniform(0.05, 0.13)], 0.024, 0.018, "WoodPale", ("snap", s, k), bevel=0.003, wear=0.002, taper=0.15)
    # The bar broke in two: one half still leans on the right sole, the other was kicked away. The left post lies across the back.
    timber(a, (-0.93, -0.62, 0.030), (-0.18, -0.80, 0.030), 0.055, 0.060, "LimeWood", "bar", up=(0, 0.2, 1), bevel=0.010, wear=0.004)
    timber(a, (0.20, -0.36, 0.030), (0.86, -0.14, 0.148), 0.055, 0.060, "LimeWood", "bar2", bevel=0.010, wear=0.004, taper=0.9)
    timber(a, (-0.44, 0.58, 0.043), (0.62, 0.44, 0.043), 0.085, 0.085, "LimeWoodDark", "fallen", bevel=0.010, wear=0.005)
    timber(a, (-1.02, 0.12, 0.024), (-0.90, 0.50, 0.024), 0.05, 0.045, "LimeWoodDark", "strut", bevel=0.006, wear=0.003)
    # Roof boards: one lies over the post with its far end on the ground, one is split, one flat in front.
    p, over = np.array([-0.86, 0.945, 0.011]), np.array([0.09, 0.51, 0.043 + 0.0425 + 0.012])          # its end on the ground; where it lies on the post
    timber(a, p, p + (over - p) * 1.09, 0.175, 0.022, "LimeWood", "roof", bevel=0.005, wear=0.002, bow=0.0)
    timber(a, (0.34, -0.92, 0.012), (1.12, -0.62, 0.012), 0.165, 0.022, "LimeWood", "roof2", up=(0, 0, 1), bevel=0.005, wear=0.002, bow=0.0)
    timber(a, (0.93, 0.30, 0.012), (1.04, 0.86, 0.012), 0.10, 0.022, "LimeWood", "roof3", up=(0, 0, 1), bevel=0.005, wear=0.002, bow=0.0, taper=0.55)
    for k, (x, y) in enumerate(((-0.30, -0.36), (0.12, -0.02), (0.55, -0.44), (-0.58, 0.14))):
        _hank(a, (x, y, 0), 0.36, ("hank", k), turns=4, flat=0.0, tail=k < 2)
    g = rng(a.name, "pot")
    for k in range(8):                       # shards
        t, r = g.uniform(0, 6.28), g.uniform(0.05, 0.26)
        q = np.linspace(-1, 1, 4)
        U, W = np.meshgrid(q * g.uniform(0.035, 0.065), q * g.uniform(0.035, 0.06), indexing="ij")
        M = turned(g.uniform(0, 6.28), g.uniform(-.3, .3), g.uniform(-.3, .3))
        P = np.stack([U, W, 0.035 - 3.0 * (U ** 2 + W ** 2)], -1) @ M.T
        P = P + [-0.34 + r * math.cos(t), -0.02 + r * math.sin(t), 0.004 - P[..., 2].min()]
        slab(a, P, 0.011, np.stack([U, W], -1) / 1.3, "ClayBaked", tone=g.uniform(0.3, 0.6))
    for k in range(20):
        t, r = g.uniform(0, 6.28), 0.40 * g.random() ** 0.6
        rock(a, (-0.34 + r * math.cos(t), -0.02 + r * math.sin(t), 0.014), g.uniform(0.022, 0.055, 3), "LimeGlow" if k % 4 == 0 else "WoodCharred", ("coal", k), (2, 2, 2), cuts=4)
    tub(a, (0.50, 0.13, 0.0), 0.125, 0.150, 0.13, "bucket", 14, "LimeWood", (0.45,), 0.02, 0.014)
    dust(a, 0.4, 0.4, 0.12, 0.2)


# Range, powder and guns -------------------------------------------------------------------------------------------------------
def _patch(a, centre, right, up, points, mat, lift, tone=0.5):
    """A flat painted shape on a board: points in metres from its centre."""
    P = np.asarray(points, float)
    P = np.vstack([P.mean(0), P])
    out = np.cross(right, up)
    V = np.asarray(centre, float) + P[:, :1] * np.asarray(right, float) + P[:, 1:] * np.asarray(up, float) + out * lift
    faces = [(0, k, k % (len(P) - 1) + 1) for k in range(1, len(P))]
    a.add(V, faces, np.vstack([P[list(f)] for f in faces]) / 1.6, mat, tone=tone)


def target(broken):
    """Target of the gun school: a whitewashed board with one black spot on a post, 1.9 m high. It faces -Y. B has lost half of its board."""
    def make(a):
        crisp(a, 40)
        log(a, (0, 0, -0.4), (0.02, 0.01, 1.92 if not broken else 1.70), 0.058, 0.050, "LimeWoodDark", "post", sides=(12, 7, 5), rough=0.006)
        for s in (-1, 1):
            log(a, (s * 0.42, 0.22, -0.15), (s * 0.03, 0.055, 0.62), 0.030, 0.026, "LimeWoodDark", ("stay", s), sides=(8, 6, 4))
            lashing(a, (s * 0.02, 0.035, 0.60), (0, 0, 1), 0.068, 3, 0.007, ("stay", s), 0.1)
        M = turned(0, 0.0 if not broken else -0.17)
        c0 = np.array([0.01, -0.092, 1.50])
        start = len(a.V)
        widths = (0.215, 0.235, 0.205)
        x = -0.3275
        hits = [(0.05, 0.10), (-0.13, 0.03), (0.02, -0.07), (0.17, 0.13), (-0.21, -0.20), (0.11, -0.22), (0.24, -0.06), (-0.05, 0.24), (-0.07, -0.02)]
        for k, w in enumerate(widths):
            if broken and k == 2:
                before = len(a.V)
                timber(a, (x + w / 2, 0, -0.335), (x + w / 2, 0, -0.10), w - 0.006, 0.026, "LimeWash", ("board", k), up=(0, -1, 0), bevel=0.004, wear=0.002, bow=0, seg=0.12, tone=0.55)
                for q in range(6):
                    p = np.array([x + 0.03 + 0.03 * q, 0, -0.11])
                    timber(a, p, p + [0.004 * (q - 3), 0, 0.03 + 0.07 * (q % 3)], 0.028, 0.020, "WoodPale", ("torn", q), up=(0, -1, 0), bevel=0.003, wear=0.002, taper=0.2)
                nail = np.array([x + 0.045, 0, -0.215])
                M2 = turned(0, math.radians(17))
                moved(a, before, M2, nail - M2 @ nail + [0.012, 0, 0])
                tube(a, [nail + [0.012, -0.022, 0], nail + [0.012, 0.03, 0]], 0.005, "IronRust", "nail", 6)
            else:
                timber(a, (x + w / 2, 0, -0.335), (x + w / 2, 0, 0.335 - 0.05 * (broken and k == 0)), w - 0.006, 0.026, "LimeWash", ("board", k), up=(0, -1, 0), bevel=0.004, wear=0.002, bow=0, seg=0.12, tone=(0.55, 0.62, 0.5)[k])
            x += w
        for z in (-0.22, 0.22 - 0.02 * broken):
            timber(a, (-0.31, 0.029, z), (0.30 if not broken else 0.245 if z < 0 else 0.13, 0.029, z), 0.034, 0.055, "LimeWoodDark", ("batten", z), bevel=0.005, wear=0.002)
        t = np.linspace(0, 2 * math.pi, 26, endpoint=False)
        spot = 0.125 * (1 + 0.035 * np.sin(3 * t + 1) + 0.02 * np.sin(7 * t))
        points = np.stack([spot * np.cos(t), spot * np.sin(t)], -1)
        if broken:
            points[:, 0] = np.minimum(points[:, 0], 0.118)
        right, up = np.array([1.0, 0, 0]), np.array([0, 0, 1.0])
        _patch(a, (0, -0.0150, 0), right, up, points, "WoodCharred", 0.0, 0.25)
        for k, (u, v) in enumerate(hits):
            if broken and u > 0.10:
                continue
            g = rng(a.name, "hit", k)
            r = g.uniform(0.010, 0.014)
            tear = np.stack([r * (1.5 + 0.7 * g.random(9)) * np.cos(np.linspace(0, 2 * math.pi, 9, endpoint=False)), r * (1.8 + 1.7 * g.random(9)) * np.sin(np.linspace(0, 2 * math.pi, 9, endpoint=False))], -1)
            _patch(a, (u, -0.0162, v), right, up, tear, "WoodPale", 0.0, 0.7)
            _patch(a, (u, -0.0172, v), right, up, np.stack([r * np.cos(t[::3]), r * np.sin(t[::3])], -1), "WoodCharred", 0.0, 0.05)
        for i in range(start, len(a.V)):
            mask = a.mask[i]
            mask[:, 0] = 0.6 + 0.143 * np.clip(0.9 * smoothstep(0.25, 0.8, noise(a.V[i], 9.0, 4) + 0.9 * smoothstep(0.24, 0.34, np.maximum(np.abs(a.V[i][:, 0]), np.abs(a.V[i][:, 2])))), 0, 1) if len(mask) > 40 else mask[:, 0]
        moved(a, start, M, c0 if not broken else c0 + [0.0, 0, -0.10])
        for s in (-1, 1):
            lashing(a, (0.012, -0.012, 1.50 + s * 0.22 - 0.10 * broken), (0, 0, 1), 0.075, 3, 0.007, ("tie", s), 0.35)
        if broken:                            # the missing piece lies in front of it
            timber(a, (0.12, -0.52, 0.018), (0.46, -0.70, 0.020), 0.20, 0.026, "LimeWash", "lost", bevel=0.004, wear=0.002, bow=0, tone=0.5)
            timber(a, (-0.30, -0.36, 0.014), (-0.14, -0.50, 0.016), 0.07, 0.022, "LimeWash", "lost2", bevel=0.004, wear=0.002, bow=0, tone=0.5, taper=0.4)
        dust(a, 0.5, 0.55, 0.4, 0.12)
        a.ucx_beam((0, 0, 0), (0.02, 0, 1.9 if not broken else 1.7), 0.09)
        a.ucx_box(c0 - [0, 0, 0.10 * broken], (0.66, 0.09, 0.68))
    return make


def keg(a):
    """Powder keg, 0.52 m across and 0.72 m high: dark staves, three hoops, the lid tied down and sealed with paper, a red cord as a warning."""
    crisp(a, 40)
    r0, r1, H = 0.225, 0.258, 0.68
    side = lambda z: r0 + (r1 - r0) * z / H
    tub(a, (0, 0, 0), r0, r1, H, "staves", 18, "LimeStave", (0.10, 0.50, 0.90), H - 0.018, 0.022)
    timber(a, (-0.232, 0.0, H - 0.006), (0.232, 0.0, H - 0.006), 0.055, 0.026, "LimeStave", "batten", bevel=0.005, wear=0.001, bow=0, tone=0.35)
    for s in (0, 1):                          # paper strips over the lid and down the staves
        yaw = math.radians(38 + 90 * s)
        d, n = np.array([math.cos(yaw), math.sin(yaw), 0]), np.array([-math.sin(yaw), math.cos(yaw), 0])
        line = [(-side(H - 0.20) - 0.003, H - 0.20), (-side(H - 0.12) - 0.003, H - 0.12), (-side(H - 0.05) - 0.003, H - 0.05), (-r1 - 0.002, H + 0.006), (-r1 + 0.03, H + 0.008), (-0.06, H + 0.014 + 0.004 * s),
                (0.06, H + 0.014 + 0.004 * s), (r1 - 0.03, H + 0.008), (r1 + 0.002, H + 0.006), (side(H - 0.05) + 0.003, H - 0.05), (side(H - 0.17) + 0.003, H - 0.17)]
        P = np.array([[d * x + n * w + [0, 0, z] for w in (-0.036, 0.0, 0.036)] for x, z in line])
        along = np.append(0, np.cumsum(np.linalg.norm(np.diff(P[:, 1], axis=0), axis=1)))
        slab(a, P, 0.0024, np.stack(np.meshgrid(along, [0, 0.036, 0.072], indexing="ij"), -1) / 0.35 + 0.3 * s, "Paper", tone=0.55)
    t = np.linspace(0, 2 * math.pi, 25)
    for k in range(2):
        z = H - 0.105 - 0.013 * k
        tube(a, np.stack([(side(z) + 0.010) * np.cos(t), (side(z) + 0.010) * np.sin(t), z + 0.004 * np.sin(3 * t + k)], -1), 0.0060, "ClothRed", ("cord", k), 5, caps=(False, False), uv_rope=True)
    for k, drops in enumerate((((0.0, 0.112), (0.06, 0.20), (0.02, 0.31)), ((0.0, 0.112), (-0.07, 0.18), (-0.03, 0.26)))):          # the ends hang from the knot
        rope(a, [((side(H - z) + 0.012) * math.cos(q - 1.2), (side(H - z) + 0.012) * math.sin(q - 1.2), H - z) for q, z in drops], 0.0055, ("end", k), mat="ClothRed")
    tube(a, np.array([[(side(H - 0.11) + 0.016) * math.cos(q), (side(H - 0.11) + 0.016) * math.sin(q), H - 0.112] for q in (-1.245, -1.2, -1.155)]), 0.0105, "ClothRed", "knot", 6, uv_rope=True)
    dust(a, 0.35, 0.55, 0.20, 0.10)
    a.ucx_beam((0, 0, 0), (0, 0, H + 0.02), 0.268, 10)


def keg_wrapped(a):
    """The same keg in its straw mat for the road, bound with rope; the lid and the red cord show above it."""
    crisp(a, 45)
    H, R = 0.70, 0.292
    n, m = 34, 17
    t, z = np.linspace(0, 2 * math.pi, n, endpoint=False), np.linspace(0.0, 1.0, m)
    prof = R * (0.90 + 0.10 * np.sin(math.pi * np.clip(z * 1.05, 0, 1)) ** 0.6)
    for b in (0.18, 0.50, 0.82):
        prof = prof - 0.014 * np.exp(-((z - b) / 0.035) ** 2)
    P = np.stack(np.broadcast_arrays(prof[:, None] * np.cos(t)[None], prof[:, None] * np.sin(t)[None], (z * (H - 0.09))[:, None]), -1)
    P = P + unit(P * [1, 1, 0]) * (0.005 * fbm(P, 9.0, 2, 3))[..., None]
    uv = np.stack(np.broadcast_arrays(np.linspace(0, 2.0, n + 1)[None], (z * H / 0.91)[:, None]), -1)
    a.loft(P, quad_uv(uv), "ThatchCut", caps=(False, True), tone=np.clip(0.42 + 0.2 * noise(P, 3.0, 5), 0, 1).reshape(-1))
    tub(a, (0, 0, 0.30), 0.248, 0.256, H - 0.30, "staves", 18, "LimeStave", (0.93,), H - 0.335, 0.020)
    timber(a, (-0.233, 0.02, H - 0.022), (0.233, -0.02, H - 0.022), 0.055, 0.026, "LimeStave", "batten", bevel=0.005, wear=0.001, bow=0, tone=0.4)
    q = np.linspace(0, 2 * math.pi, 25)
    for k, b in enumerate((0.18, 0.50, 0.82)):
        for d in range(2):
            rr = float(np.interp(b, z, prof)) + 0.006
            tube(a, np.stack([rr * np.cos(q), rr * np.sin(q), b * (H - 0.09) + 0.018 * (d - 0.5) + 0.004 * np.sin(2 * q + d)], -1), 0.0095, "Rope", ("band", k, d), 5, caps=(False, False), uv_rope=True)
    mat_at = lambda height: float(np.interp(height / (H - 0.09), z, prof))
    for k in range(2):                        # two ropes go under the foot, up the mat and over the rim, and are knotted on the lid
        w = math.pi * k / 2 + 0.5
        d = np.array([math.cos(w), math.sin(w), 0])
        half = [(0.0, 0.004), (mat_at(0) - 0.02, 0.004), (mat_at(0.02) + 0.007, 0.018)] + [(mat_at(h) + (0.017 if min(abs(h / (H - 0.09) - b) for b in (0.18, 0.50, 0.82)) < 0.045 else 0.007), h) for h in np.linspace(0.06, H - 0.10, 13)]
        half += [(0.276, H - 0.075), (0.272, H - 0.035), (0.264, H + 0.004), (0.248, H + 0.012), (0.225, H + 0.004), (0.10, H - 0.005 + 0.012 * k), (0.0, H - 0.002 + 0.015 * k)]
        path = [d * r + [0, 0, h] for r, h in half] + [-d * r + [0, 0, h] for r, h in half[-2::-1]]
        rope(a, path, 0.0085, ("up", k), smooth=False)
    q2 = np.linspace(0, 4.4 * math.pi, 30)          # the knot and its two ends
    rope(a, np.stack([(0.020 + 0.004 * np.sin(3 * q2)) * np.cos(q2), (0.020 + 0.004 * np.cos(2 * q2)) * np.sin(q2), H + 0.012 + 0.0011 * q2], -1), 0.0085, "knot", smooth=False)
    for k, (x1, y1, x2, y2) in enumerate(((0.05, 0.03, 0.125, 0.030), (-0.04, 0.04, -0.075, 0.115))):
        rope(a, [(0.0, 0.0, H + 0.022), (x1, y1, H + 0.016), (x2, y2, H - 0.008)], 0.0085, ("tail", k))
    tube(a, np.stack([0.268 * np.cos(q), 0.268 * np.sin(q), H - 0.05 + 0.004 * np.sin(3 * q)], -1), 0.0085, "ClothRed", "cord", 5, caps=(False, False), uv_rope=True)
    g = rng(a.name, "fringe")
    c = 240
    w, up = g.uniform(0, 6.28, c), g.random(c) < 0.6
    foot = np.where(up, float(prof[-1]), float(prof[0])) - 0.004          # they grow out of the edges of the mat
    base = np.stack([foot * np.cos(w), foot * np.sin(w), np.where(up, H - 0.095, 0.015)], -1)
    blades(a, base, np.stack([np.cos(w) * 0.5 + g.normal(0, .2, c), np.sin(w) * 0.5 + g.normal(0, .2, c), np.where(up, 0.8, 0.05)], -1), g.uniform(0.03, 0.09, c), 0.007, "StrawGold", "fringe", 0.4, tone=g.uniform(0.1, 0.7, c))
    dust(a, 0.4, 0.4, 0.2, 0.1)
    a.ucx_beam((0, 0, 0), (0, 0, H + 0.02), 0.290, 10)


def _gun(a, M, origin, key):
    """Matchlock of about 1570, 1.32 m long, built along +X from the butt with the lock on -Y: octagonal barrel, short curved stock, brass lock."""
    before = len(a.V)
    line = np.array([(0.000, -0.030, 0.026, 0.016), (0.060, -0.022, 0.030, 0.018), (0.130, -0.004, 0.024, 0.018), (0.200, 0.006, 0.023, 0.019), (0.300, 0.008, 0.026, 0.022), (0.420, 0.008, 0.025, 0.021), (0.620, 0.006, 0.020, 0.018), (0.900, 0.004, 0.017, 0.016), (1.230, 0.003, 0.014, 0.014)])
    t = np.linspace(0, 2 * math.pi, 8, endpoint=False) + math.pi / 8
    R = np.stack([np.broadcast_to(line[:, :1], (len(line), 8)), line[:, 3:] * np.cos(t)[None] * 1.08, line[:, 1:2] + line[:, 2:3] * np.sin(t)[None] * 1.08], -1)
    run = line[:, 0]
    grid = grain_uv("WoodHandle", run[:, None], (np.linspace(0, 0.14, 9))[None], (a.name, key))
    a.loft(R, quad_uv(grid), "WoodHandle", tone=rng(a.name, key).uniform(0.15, 0.7))
    tube(a, [(0.225, 0, 0.032), (0.30, 0, 0.032), (1.28, 0, 0.024), (1.285, 0, 0.024), (1.32, 0, 0.024)], [0.0175, 0.0175, 0.0125, 0.0150, 0.0150], "IronForged", (key, "barrel"), 8, tone=0.45)
    tube(a, [(1.318, 0, 0.024), (1.3205, 0, 0.024)], [0.0085, 0.0085], "WoodCharred", (key, "bore"), 7, tone=0.0)
    log(a, (0.52, 0, -0.018), (1.27, 0, -0.014), 0.0050, 0.0050, "WoodHandle", (key, "rod"), sides=(5, 4, 3), bow=0, rough=0)
    for x in (0.62, 0.90, 1.17):
        h = float(np.interp(x, line[:, 0], line[:, 2]))
        q = np.linspace(0, 2 * math.pi, 9)
        tube(a, np.stack([0 * q + x, (h * 0.98 + 0.004) * np.cos(q), 0.012 + (h + 0.014) * np.sin(q)], -1), 0.0036, "Copper", (key, "band", x), 4, caps=(False, False))
    timber(a, (0.235, -0.0235, 0.012), (0.375, -0.0235, 0.012), 0.004, 0.030, "Copper", (key, "plate"), bevel=0.001, wear=0, bow=0)
    timber(a, (0.352, -0.026, 0.035), (0.382, -0.026, 0.035), 0.024, 0.012, "Copper", (key, "pan"), bevel=0.002, wear=0, bow=0)
    tube(a, [(0.262, -0.030, 0.014), (0.268, -0.031, 0.040), (0.292, -0.031, 0.062), (0.322, -0.031, 0.066), (0.340, -0.030, 0.054)], [0.0050, 0.0042, 0.0038, 0.0045, 0.0065], "Copper", (key, "serpent"), 5)
    tube(a, [(0.245, 0, -0.016), (0.250, 0, -0.036), (0.285, 0, -0.040), (0.310, 0, -0.018)], 0.0028, "Copper", (key, "guard"), 4)
    moved(a, before, M, origin)


def gun_rack(a):
    """Two metres of armoury wall along +X, 2.4 m high: boards between posts, guns upright in a notched rail, flasks and slow match above. The front faces -Y."""
    crisp(a, 40)
    for x in (0.075, 1.925):
        timber(a, (x, 0.05, 0.0), (x, 0.05, 2.36), 0.13, 0.13, "LimeWoodDark", ("post", x), bevel=0.012, wear=0.006)
        timber(a, (x, -0.33, 0.045), (x, 0.40, 0.045), 0.11, 0.09, "LimeWoodDark", ("sole", x), bevel=0.012, wear=0.005)
        timber(a, (x, 0.34, 0.09), (x, 0.11, 0.80), 0.06, 0.07, "LimeWoodDark", ("back", x), up=(1, 0, 0), bevel=0.008, wear=0.004)
    g = rng(a.name, "boards")
    for k in range(12):
        z = 0.15 + 0.1825 * k
        timber(a, (0.02, 0.080, z), (1.98, 0.080, z), 0.024, 0.178, "LimeWood", ("board", k), bevel=0.004, wear=0.003, bow=0.0, tone=g.uniform(0.2, 0.75))
    for s in (-1, 1):
        timber(a, (0.0, 0.03 + 0.061 * s, 2.375), (2.0, 0.03 + 0.061 * s, 2.375), 0.118, 0.05, "LimeWoodDark", ("cap", s), bevel=0.008, wear=0.003, bow=0.0)
    timber(a, (0.02, -0.215, 0.36), (1.98, -0.215, 0.36), 0.20, 0.045, "LimeWood", "shelf", bevel=0.006, wear=0.003, bow=0)
    timber(a, (0.02, -0.318, 0.395), (1.98, -0.318, 0.395), 0.022, 0.085, "LimeWoodDark", "lip", bevel=0.005, wear=0.002, bow=0)
    for x in (0.075, 1.925):
        timber(a, (x, 0.0, 0.16), (x, -0.27, 0.325), 0.055, 0.06, "LimeWoodDark", ("bracket", x), up=(1, 0, 0), bevel=0.006)
        timber(a, (x, 0.0, 1.27), (x, -0.215, 1.27), 0.05, 0.06, "LimeWoodDark", ("arm", x), bevel=0.006)
    timber(a, (0.02, -0.075, 1.27), (1.98, -0.075, 1.27), 0.050, 0.055, "LimeWoodDark", "rail", bevel=0.006, wear=0.003, bow=0)
    spots = [0.29 + 0.2055 * k for k in range(8)]
    for k in range(9):                        # fingers between which the barrels stand
        x = spots[0] - 0.103 + 0.2055 * k
        timber(a, (x, -0.09, 1.27), (x, -0.205, 1.275), 0.040, 0.046, "LimeWood", ("finger", k), bevel=0.006, wear=0.002, bow=0)
    lean = math.radians(5.2)
    for k, x in enumerate(spots):
        h = rng(a.name, "gun", k)
        if k in (2, 6):                       # two are out
            continue
        up = np.array([h.uniform(-.012, .012), math.sin(lean), math.cos(lean)])
        side = unit(np.cross(up, [0, -1.0, 0]))          # the lock looks sideways, the barrel to the front
        ahead = np.cross(side, up)
        M = np.stack([unit(up), side, ahead], 1)
        if np.linalg.det(M) < 0:
            M[:, 1] *= -1
        _gun(a, M, np.array([x, -0.235, 0.392]), ("gun", k))
    for k, x in enumerate((0.42, 0.62, 1.10, 1.62)):          # flasks for priming powder on their cords
        z = 1.92
        log(a, (x, 0.07, z), (x, -0.05, z + 0.02), 0.011, 0.009, "WoodPale", ("peg", k), sides=(6, 5, 4), bow=0)
        if k == 2:
            _hank(a, (x, -0.02, z + 0.02), 0.42, "spare", tail=False)
            continue
        drop = 0.22 + 0.05 * (k % 2)
        rope(a, [(x - 0.03, 0.035, z - drop), (x - 0.012, 0.0, z - 0.03), (x, -0.02, z + 0.030), (x + 0.012, 0.0, z - 0.03), (x + 0.03, 0.035, z - drop)], 0.004, ("cord", k), mat="LimeCord")
        from room_kit_village import lathe
        lathe(a, [(0.020, -0.075), (0.040, -0.060), (0.046, -0.02), (0.036, 0.015), (0.016, 0.040), (0.011, 0.070), (0.013, 0.074)], "LacquerBlack", (x, 0.022, z - drop - 0.06), (12, 8, 6), tone=0.5)
    dust(a, 0.45, 0.45, 0.35, 0.14)
    a.ucx_box((1.0, 0.03, 1.2), (2.0, 0.26, 2.4))
    a.ucx_box((1.0, -0.20, 0.72), (1.96, 0.28, 1.44))


# Saltpetre ------------------------------------------------------------------------------------------------------------------
def salt_shed(a):
    """Open shed over the earth that makes saltpetre, 4 m along X and 3.4 m deep: six posts on stones, 2 m apart, a low thatched roof with one bay bare to the rafters. Clear height under the beams 2.05 m."""
    crisp(a, 45)
    X, Y, E, RIDGE = (-1.9, 0.0, 1.9), 1.45, 2.15, 3.02
    for x in X:
        for s in (-1, 1):
            g = rng(a.name, "post", x, s)
            block(a, (x, s * Y, 0.05), (0.42, 0.38, 0.20), "LimeRock", ("pad", x, s), 5, chips=6, rough=0.014, matrix=turned(g.uniform(0, 3)))
            log(a, (x + g.uniform(-.02, .02), s * Y, 0.12), (x, s * Y, E), 0.085, 0.072, "LimeWoodDark", ("post", x, s), rough=0.007, bow=0.004, sides=(11, 7, 5))
            a.ucx_beam((x, s * Y, 0), (x, s * Y, E), 0.10)
            if x:
                log(a, (x, s * Y, 1.62), (x - 0.50 * np.sign(x), s * Y, E - 0.02), 0.034, 0.030, "LimeWoodDark", ("knee", x, s), sides=(7, 5, 4))
        log(a, (x, -1.82, E + 0.055), (x, 1.82, E + 0.055), 0.075, 0.068, "LimeWoodDark", ("tie", x), rough=0.006, bow=0.002, sides=(10, 7, 5))
        log(a, (x, 0, E + 0.05), (x, 0, RIDGE), 0.055, 0.050, "LimeWoodDark", ("king", x), sides=(8, 6, 4))
        for s in (-1, 1):
            lashing(a, (x, s * Y, E - 0.01), (0, 0, 1), 0.092, 4, 0.010, ("head", x, s), 0.35)
    for s in (-1, 1):
        log(a, (-2.12, s * (Y + 0.02), E + 0.165), (2.12, s * (Y + 0.02), E + 0.165), 0.060, 0.055, "LimeWoodDark", ("plate", s), rough=0.005, bow=0.002, sides=(9, 6, 4))
    log(a, (-2.15, 0, RIDGE), (2.15, 0, RIDGE), 0.060, 0.055, "LimeWoodDark", "ridge", rough=0.005, bow=0.002, sides=(9, 6, 4))
    pitch = (RIDGE - E - 0.165) / (Y + 0.02)
    roof = lambda y: RIDGE - pitch * np.abs(y)
    for s in (-1, 1):
        for k in range(9):
            x = -2.0 + 0.5 * k
            bamboo(a, (x, s * 0.03, roof(0.03) + 0.085), (x + 0.01, s * 1.98, roof(1.98) + 0.085), 0.027, 0.022, ("rafter", s, k), mat="LimeBamboo", sides=(6, 5, 4), node=0.7)
        for k in range(5):
            y = s * (0.25 + 0.40 * k)
            bamboo(a, (-2.22, y, roof(y) + 0.128), (2.22, y, roof(y) + 0.128), 0.016, 0.014, ("lath", s, k), mat="LimeBamboo", sides=(5, 4, 3), node=1.1)
    # Thatch: the whole back slope, and the front slope up to a torn edge near x = 0.75.
    for s in (-1, 1):
        n, m = 30, 13
        F, V = np.meshgrid(np.linspace(0, 1, n), np.linspace(0, 1, m), indexing="ij")
        right = 2.32 - (0.0 if s > 0 else 1) * (1.42 + 0.30 * noise(np.stack([V * 5, 0 * V, 0 * V], -1), 1.0, 6) + 0.10 * noise(np.stack([V * 17, 0 * V, 0 * V], -1), 1.0, 7))
        left = -2.32 + 0.05 * noise(np.stack([V * 9, 0 * V + 3, 0 * V], -1), 1.0, 8)
        XX = left + (right - left) * F
        YY = s * (0.02 + 2.05 * V)
        flat = np.stack([XX, YY, 0 * XX], -1)
        thick = 0.17 * smoothstep(-0.02, 0.10, 1 - F) if s < 0 else 0.17 + 0 * F
        ZZ = roof(YY) + 0.155 + thick / 2 + 0.030 * fbm(flat, 1.3, 2, 3) + 0.018 * fbm(flat, 6.0, 2, 4) - 0.04 * V ** 6
        P = np.stack([XX, YY, ZZ], -1)
        slab(a, P if s < 0 else P[::-1], 0.15, (np.stack([XX, 2.3 * V], -1) if s < 0 else np.stack([XX, 2.3 * V], -1)[::-1]) / 1.82, "ThatchWeathered", tone=np.tile(np.clip(0.42 + 0.22 * fbm(flat if s < 0 else flat[::-1], 1.1, 2, 5), 0, 1).reshape(-1), 2))
        g = rng(a.name, "eave", s)
        c = 420
        x = g.uniform(-2.3, 2.3 if s > 0 else 0.80, c)
        blades(a, np.stack([x, s * (2.06 + g.uniform(-.05, .02, c)), roof(2.06) + 0.155 + g.uniform(-.02, .16, c)], -1), np.array([0, s * 1.0, -0.65]) + g.normal(0, 0.30, (c, 3)), g.uniform(0.07, 0.22, c), 0.010, "ThatchWeathered", ("eave", s), 0.3)
        if s < 0:
            v = g.random(170)
            edge = 2.32 - 1.42 - 0.25 * noise(np.stack([v * 5, 0 * v, 0 * v], -1), 1.0, 6)
            blades(a, np.stack([edge - 0.10, -(0.05 + 2.0 * v), roof(2.0 * v) + 0.20 + g.uniform(-.04, .06, 170)], -1), np.array([0.9, -0.5, -0.45]) + g.normal(0, 0.35, (170, 3)), g.uniform(0.10, 0.34, 170), 0.010, "ThatchWeathered", "torn", 0.35)
    P = np.array([[(x, y, RIDGE + 0.30 - 0.9 * abs(y) + 0.015 * math.sin(7 * x)) for y in (-0.26, -0.12, 0.0, 0.12, 0.26)] for x in np.linspace(-2.36, 1.0, 14)])
    slab(a, P, 0.05, np.stack(np.meshgrid(np.linspace(0, 1.9, 14), np.linspace(0, 0.3, 5), indexing="ij"), -1), "ThatchWeathered", tone=0.3)
    for x in (-1.9, -1.1, -0.3, 0.5):
        log(a, (x, -0.33, RIDGE + 0.07), (x + 0.03, 0.02, RIDGE + 0.42), 0.022, 0.018, "LimeWoodDark", ("sod", x, 0), sides=(6, 5, 4))
        log(a, (x + 0.05, 0.33, RIDGE + 0.07), (x + 0.02, -0.02, RIDGE + 0.42), 0.022, 0.018, "LimeWoodDark", ("sod", x, 1), sides=(6, 5, 4))
    dust(a, 0.35, 0.5, 0.45, 0.10)
    a.ucx_hull([(x, y, z) for x in (-2.3, 2.3) for y, z in ((-2.05, float(roof(2.05)) + 0.13), (0, RIDGE + 0.05), (0, RIDGE + 0.36), (2.05, float(roof(2.05)) + 0.13), (-2.05, float(roof(2.05)) + 0.32), (2.05, float(roof(2.05)) + 0.32))])


def salt_bed(a):
    """Bed of old earth, straw and ash between boards, 2 m along X, 1.1 m deep and 0.6 m high. White salt blooms on it; it is scraped off and leached."""
    crisp(a, 45)
    for s in (-1, 1):
        for k, z in enumerate((0.082, 0.232, 0.382)):
            timber(a, (-1.0, s * 0.54, z), (1.0, s * 0.54, z + 0.006 * s), 0.032, 0.146, "LimeWoodDark", ("long", s, k), bevel=0.005, wear=0.004, bow=0.002)
            timber(a, (s * 0.96, -0.52, z), (s * 0.96, 0.52, z), 0.032, 0.144, "LimeWoodDark", ("short", s, k), bevel=0.005, wear=0.004, bow=0.002)
        for x in (-0.72, 0.05, 0.76):
            log(a, (x, s * 0.60, -0.2), (x + 0.01, s * 0.59, 0.56), 0.034, 0.028, "LimeWood", ("stake", s, x), sides=(7, 5, 4))

    def ground(x, y):                         # with the hollow where it was scraped off
        rim = np.minimum(1 - np.abs(x) / 0.95, 1 - np.abs(y) / 0.525)
        return 0.40 + 0.20 * smoothstep(0, 0.7, rim) + 0.030 * fbm(np.stack([x, y, 0 * x], -1), 3.0, 3, 5) - 0.10 * smoothstep(0.30, 0.0, np.hypot(x - 0.55, y + 0.18))
    X, Y = np.meshgrid(np.linspace(-0.95, 0.95, 24), np.linspace(-0.525, 0.525, 15), indexing="ij")
    ribbon(a, np.stack([X, Y, ground(X, Y)], -1), "LimeEarth", tone=np.clip(0.5 + 0.3 * fbm(np.stack([X, Y, 0 * X], -1), 2.0, 2, 3), 0, 1))
    g = rng(a.name, "straw")
    c = 150
    x, y = g.uniform(-.9, .9, c), g.uniform(-.48, .48, c)
    w = g.uniform(0, 6.28, c)
    blades(a, np.stack([x, y, ground(x, y) + 0.004], -1), np.stack([np.cos(w), np.sin(w), g.normal(0.12, 0.15, c)], -1), g.uniform(0.06, 0.22, c), 0.008, "StrawGold", "straw", 0.15, tone=g.uniform(0.05, 0.6, c))
    x, y = g.uniform(-.85, .85, 16), g.uniform(-.42, .42, 16)
    rubble(a, np.stack([x, y, ground(x, y)], -1), g.uniform(0.05, 0.13, 16), "LimeEarth", "clods", 2, 0.35, (0.3, 0.7))
    log(a, (0.42, 0.20, 0.52), (0.95, -0.62, 1.42), 0.016, 0.015, "LimeWood", "rake", sides=(7, 5, 4), bow=0.004)
    timber(a, (0.30, 0.13, 0.545), (0.53, 0.29, 0.545), 0.035, 0.05, "LimeWood", "rake_head", bevel=0.006, wear=0.002)
    dust(a, 0.4, 0.3, 0.25, 0.10, extra=lambda V, N: 0.85 * (np.maximum(np.abs(V[:, 0]) / 0.95, np.abs(V[:, 1]) / 0.525) < 1.0) * smoothstep(0.38, 0.44, V[:, 2]) * smoothstep(0.62, 0.50, V[:, 2] * 0.6 + 0.4 * (0.5 + 0.5 * noise(V, 4.5, 11))) * smoothstep(-0.05, 0.45, fbm(V, 3.0, 3, 13)))
    a.ucx_box((0, 0, 0.29), (2.02, 1.16, 0.58))


def leach_tub(a):
    """Tub in which the earth is leached, on a stand of stones and beams so that a pail fits under its spout: 1.15 m high. The spout is on -Y."""
    crisp(a, 45)
    for s in (-1, 1):
        block(a, (s * 0.30, 0.08, 0.16), (0.30, 0.66, 0.34), "LimeRock", ("stand", s), 7, chips=9, rough=0.016, matrix=turned(0.05 * s))
        timber(a, (s * 0.26, -0.50, 0.375), (s * 0.27, 0.50, 0.375), 0.11, 0.10, "LimeWoodDark", ("beam", s), bevel=0.010, wear=0.006)
    tub(a, (0, 0, 0.425), 0.400, 0.450, 0.66, "tub", 24, "LimeWoodDark", (0.13, 0.48, 0.86), None, 0.030)
    n, m = 7, 20
    R, T = np.meshgrid(np.linspace(0.425, 0.02, n), np.linspace(0, 2 * math.pi, m, endpoint=False), indexing="ij")
    flat = np.stack([R * np.cos(T), R * np.sin(T), 0 * R], -1)
    Z = 0.425 + 0.50 + 0.07 * np.cos(R / 0.43 * 1.5) + 0.02 * fbm(flat, 6.0, 2, 3)
    ribbon(a, np.stack([R * np.cos(T), R * np.sin(T), Z], -1), "LimeEarth", tone=0.35, closed=True, flip=True, lid=True)
    g = rng(a.name, "straw")
    c = 110
    w, r = g.uniform(0, 6.28, c), 0.40 * np.sqrt(g.random(c))
    blades(a, np.stack([r * np.cos(w), r * np.sin(w), 0.425 + 0.52 + 0.07 * np.cos(r / 0.43 * 1.5) + 0 * r], -1), np.stack([np.cos(w * 3), np.sin(w * 3), g.normal(0.2, 0.2, c)], -1), g.uniform(0.06, 0.22, c), 0.008, "StrawGold", "straw", 0.2, tone=g.uniform(0.05, 0.6, c))
    bamboo(a, (0.0, -0.36, 0.50), (0.0, -0.62, 0.455), 0.022, 0.021, "spout", mat="LimeBamboo", sides=(8, 6, 4), node=0.2)
    tub(a, (0.0, -0.66, 0.0), 0.135, 0.160, 0.27, "pail", 14, "LimeWood", (0.22, 0.78), 0.17, 0.014, fill="RoomStillWater")
    log(a, (0.52, 0.10, 0.0), (0.30, 0.42, 1.55), 0.017, 0.016, "LimeWood", "paddle", sides=(7, 5, 4), bow=0.004)
    timber(a, (0.314, 0.40, 1.44), (0.288, 0.437, 1.66), 0.10, 0.018, "LimeWood", "paddle_blade", up=(0.6, -0.8, 0.1), bevel=0.005, wear=0.002)
    for k in range(5):
        h = rng(a.name, "foot", k)
        t = 1.1 * k + 0.4
        rubble(a, [(0.62 * math.cos(t), 0.12 + 0.5 * math.sin(t), 0)], h.uniform(0.07, 0.15), "LimeRock", ("foot", k), 2)
    dust(a, 0.45, 0.5, 0.40, 0.14, extra=lambda V, N: 0.75 * smoothstep(0.10, 0.03, np.abs(np.hypot(V[:, 0], V[:, 1]) - 0.44)) * smoothstep(0.62, 1.06, V[:, 2]) * (V[:, 2] < 1.10) * smoothstep(0.0, 0.6, noise(V, 6.0, 7)))
    a.ucx_beam((0, 0, 0.0), (0, 0, 1.10), 0.47, 10)
    a.ucx_beam((0, -0.66, 0.0), (0, -0.66, 0.27), 0.165)


# Carrying -------------------------------------------------------------------------------------------------------------------
def _wicker(a, key, r0, r1, h, M=None, shift=(0, 0, 0), bands=9, ribs=18):
    """Open bamboo basket: bands that pass over and under the ribs."""
    before = len(a.V)
    n = ribs * 2
    t = np.linspace(0, 2 * math.pi, n, endpoint=False)
    for k in range(bands):
        g = rng(a.name, key, "band", k)
        f0, f1 = (k + 0.08) / bands, (k + 0.96) / bands
        wave = 0.0065 * np.where((np.arange(n) // 1 + k) % 2, 1, -1)
        rows = []
        for f, d in ((f0, 0.003), (f1, 0.003), (f1, -0.003), (f0, -0.003)):
            r = r0 + (r1 - r0) * f ** 0.7
            rows.append(np.stack([(r + wave + d) * np.cos(t), (r + wave + d) * np.sin(t), np.full(n, 0.015 + h * f)], -1))
        R = np.stack(rows + rows[:1])
        uv = np.stack(np.broadcast_arrays(np.linspace(0, 1.6, n + 1)[None], (0.09 + np.array([0, 0.03, 0.03, 0.0, 0.0]))[:, None]), -1)
        uv = np.stack([uv[..., 1], uv[..., 0]], -1)
        a.loft(R, quad_uv(uv), "LimeBamboo", caps=(False, False), tone=g.uniform(0.25, 0.8))
    for k in range(ribs):
        q = 2 * math.pi * (k + 0.25) / ribs
        d = np.array([math.cos(q), math.sin(q), 0])
        P = np.stack([d * (r0 + (r1 - r0) * f ** 0.7) + [0, 0, 0.012 + (h + 0.012) * f] for f in (0.0, 0.35, 1.0)])
        tube(a, P, 0.0065, "LimeBamboo", (key, "rib", k), 4, caps=(False, True), tone=0.35)
    ring = np.linspace(0, 2 * math.pi, 25)
    for k in range(2):
        tube(a, np.stack([(r1 + 0.004) * np.cos(ring), (r1 + 0.004) * np.sin(ring), h + 0.010 + 0.014 * k + 0.004 * np.sin(9 * ring + 3.1 * k)], -1), 0.0095, "LimeBamboo", (key, "rim", k), 5, caps=(False, False), tone=0.6)
    disc = np.stack([(r0 + 0.004) * np.cos(t[::2]), (r0 + 0.004) * np.sin(t[::2]), np.full(ribs, 0.018)], -1)
    a.add(np.concatenate([disc, disc - [0, 0, 0.008]]), [tuple(range(ribs)), tuple(range(2 * ribs - 1, ribs - 1, -1))], np.concatenate([disc[:, :2], disc[::-1, :2]]) / 0.9, "LimeBamboo", tone=0.3)
    ribbon(a, np.stack([disc - [0, 0, 0.008], disc]), "LimeBamboo", tone=0.3, closed=True, flip=True)
    for s in (-1, 1):                         # rope ears for the carrying pole
        P = [(s * (r1 - 0.01), -0.075, h - 0.03), (s * (r1 + 0.025), -0.06, h + 0.07), (s * (r1 - 0.005), 0.0, h + 0.13), (s * (r1 + 0.025), 0.06, h + 0.07), (s * (r1 - 0.01), 0.075, h - 0.03)]
        rope(a, P, 0.0095, (key, "ear", s))
    moved(a, before, M, shift)


def basket(a):
    """Carrying basket full of burnt lime, 0.56 m across."""
    crisp(a, 45)
    _wicker(a, "basket", 0.17, 0.275, 0.31)
    top = heap(a, (0, 0, 0.26), 0.19, 0.19, 0.12, "LimeWhite", "load", 5, 16, tone=0.6)
    g = rng(a.name, "load")
    t, r = g.uniform(0, 6.28, 20), 0.20 * np.sqrt(g.random(20))
    x, y = r * np.cos(t), r * np.sin(t)
    rubble(a, np.stack([x, y, top(x, y)], -1), g.uniform(0.07, 0.14, 20), "LimeWhite", "load", 2, 0.2, (0.45, 0.95))
    dust(a, 0.8, 0.7, 0.3, 0.55)
    a.ucx_beam((0, 0, 0), (0, 0, 0.36), 0.26)


def basket_empty(a):
    """The same basket tipped over, with the last of its load in front of it (towards +X)."""
    crisp(a, 45)
    M = turned(0.0, math.pi / 2 - 0.27)
    _wicker(a, "basket", 0.17, 0.275, 0.31, M, (-0.18, 0, 0.232))
    top = heap(a, (0.34, 0.02, 0.0), 0.36, 0.30, 0.10, "LimeWhite", "spill", 5, 16, tone=0.6)
    g = rng(a.name, "spill")
    x, y = 0.36 + g.normal(0, 0.18, 18), g.normal(0, 0.16, 18)
    rubble(a, np.stack([x, y, np.maximum(top(x, y), 0)], -1), g.uniform(0.04, 0.12, 18), "LimeWhite", "spill", 2, 0.25, (0.45, 0.95))
    dust(a, 0.6, 0.6, 0.3, 0.45)
    a.ucx_beam((-0.20, 0, 0.23), (0.10, 0, 0.27), 0.25)


def lime_cart(a):
    """Two-wheeled cart with a load of limestone, 1.75 m high, everything on it white. The shafts point to +X and rest on a prop."""
    from room_kit_village import _cart_bed
    crisp(a, 40)
    _cart_bed(a)
    a.ucx = []
    rename(a, {"WoodGrey": "LimeWood", "WoodDark": "LimeWoodDark"})
    for s in (-1, 1):
        for k, z in enumerate((0.985, 1.165)):
            timber(a, (-1.32, s * 0.585, z), (1.32, s * 0.585, z), 0.026, 0.168, "LimeWood", ("side", s, k), bevel=0.005, wear=0.004, bow=0.002)
        for x in (-1.15, 0.0, 1.15):
            timber(a, (x, s * 0.625, 0.80), (x, s * 0.635, 1.29), 0.055, 0.045, "LimeWoodDark", ("stake", s, x), bevel=0.006, wear=0.003)
        for k, z in enumerate((0.985, 1.165)):
            timber(a, (s * 1.29, -0.57, z), (s * 1.29, 0.57, z), 0.026, 0.165, "LimeWood", ("end", s, k), bevel=0.005, wear=0.004, bow=0.002)
    log(a, (1.95, -0.30, 0.0), (1.90, 0.06, 0.72), 0.034, 0.030, "LimeWood", "prop", sides=(8, 6, 4))
    log(a, (1.95, 0.30, 0.0), (1.90, -0.06, 0.72), 0.034, 0.030, "LimeWood", "prop2", sides=(8, 6, 4))
    log(a, (1.90, -0.50, 0.735), (1.90, 0.50, 0.735), 0.030, 0.028, "LimeWood", "rest", sides=(7, 5, 4))
    X, Y = np.meshgrid(np.linspace(-1.27, 1.27, 17), np.linspace(-0.565, 0.565, 9), indexing="ij")
    flat = np.stack([X, Y, 0 * X], -1)
    load = lambda x, y: 1.05 + 0.20 * smoothstep(0, 0.45, np.minimum(1 - np.abs(x) / 1.27, (1 - np.abs(y) / 0.565) * 0.7))
    ribbon(a, np.stack([X, Y, load(X, Y) + 0.02 * fbm(flat, 4.0, 2, 3)], -1), "LimeWhite", tone=0.35)
    g = rng(a.name, "load")
    for k in range(34):
        x, y = g.uniform(-1.10, 1.10), g.uniform(-0.42, 0.42)
        s = g.uniform(0.16, 0.42) * (1 - 0.35 * abs(x) / 1.1)
        block(a, (x, y, float(load(x, y)) + s * 0.16 + 0.10 * (k % 4 == 0)), (s, s * g.uniform(0.65, 0.95), s * g.uniform(0.5, 0.75)), ("LimeRock", "LimeRockWarm")[k % 3 == 1], ("stone", k), 5 if s > 0.28 else 3, chips=6, rough=0.05 * s, matrix=turned(g.uniform(0, 6.28), g.uniform(-.35, .35), g.uniform(-.35, .35)), tone=g.uniform(0.45, 0.85))
    stones = np.concatenate(a.V)
    for k, x in enumerate((-0.62, 0.55)):     # a rope over the load at each end: straight from one stone to the next
        near = stones[(np.abs(stones[:, 0] - x) < 0.09) & (stones[:, 2] > 1.1) & (np.abs(stones[:, 1]) < 0.56)]
        points = [(-0.612, 1.262), (0.612, 1.262)] + [(float(v[1]), float(v[2]) + 0.012) for v in near]
        points.sort()
        hull = []
        for p in points:                      # upper convex hull
            while len(hull) > 1 and (hull[-1][0] - hull[-2][0]) * (p[1] - hull[-2][1]) - (hull[-1][1] - hull[-2][1]) * (p[0] - hull[-2][0]) >= 0:
                hull.pop()
            hull.append(p)
        rope(a, [(x, -0.655, 0.86), (x, -0.640, 1.20)] + [(x, y, z) for y, z in hull] + [(x, 0.640, 1.20), (x, 0.655, 0.86)], 0.014, ("over", k), mat="LimeCord", smooth=False)
    x, y = g.uniform(-1.4, 1.2, 14), g.choice([-1, 1], 14) * g.uniform(0.55, 1.05, 14)
    rubble(a, np.stack([x, y, 0 * x], -1), g.uniform(0.04, 0.12, 14), "LimeRock", "dropped", 2, tone=(0.5, 0.9))
    dust(a, 0.8, 0.5, 0.5, 0.42, extra=lambda V, N: 0.8 * smoothstep(0.80, 1.25, V[:, 2]) * smoothstep(-0.2, 0.5, noise(V, 3.0, 9)))
    a.ucx_box((0.0, 0, 1.13), (2.72, 1.30, 0.86))
    for s in (-1, 1):
        a.ucx_box((-0.1, s * 0.78, 0.66), (0.95, 0.12, 1.30))
    a.ucx_box((1.95, 0, 0.42), (1.30, 1.0, 0.82))


def rope_coil(a):
    """Hauling rope in a coil, 0.7 m across, one end running off."""
    crisp(a, 60)
    g = rng(a.name)
    t = np.linspace(0, 2 * math.pi * 7.4, 136)
    f = t / (2 * math.pi)
    layer = np.clip(np.floor(f / 2.5), 0, 2)
    inside = f / 2.5 - layer
    wide = np.where(layer % 2 == 0, 0.315 - 0.100 * inside, 0.215 + 0.100 * inside)          # in, out and in again
    z = 0.022 + 0.040 * (layer + smoothstep(0.90, 1.0, inside) * (layer < 2)) + 0.005 * np.sin(t * 1.9)
    wide = wide + 0.006 * np.sin(t * 2.7)
    run = np.array([(0.98, -0.20, 0.021), (0.74, -0.18, 0.021), (0.55, -0.30, 0.021), (0.36, -0.22, 0.021), (0.325, -0.10, 0.022)])
    path = np.concatenate([hata_mesh.catmull(run, 4)[:-1], np.stack([wide * np.cos(t), wide * np.sin(t) * 0.94, z], -1)])
    tube(a, path, 0.021, "Rope", "coil", 7, uv_rope=True, tone=0.5)
    run = run[::-1]
    for k in range(11):                       # the end is frayed
        way = np.array([1.0, g.normal(0, 0.45), g.uniform(-0.12, 0.25)]) * g.uniform(0.04, 0.09)
        tube(a, np.stack([run[-1] + [-0.01, way[1] * 0.12, way[2] * 0.12], run[-1] + way * 0.55, run[-1] + way * [1, 1.25, 0.2]]), [0.006, 0.0045, 0.002], "Rope", ("fray", k), 3, uv_rope=True)


def lime_pail(a):
    """Bucket for slaking lime: its inside and one side are caked white, a stirring stick stands in it."""
    crisp(a, 45)
    H = 0.33
    tub(a, (0, 0, 0), 0.155, 0.185, H, "pail", 15, "LimeWood", (0.20, 0.76), None, 0.017)
    n = 20
    R, T = np.meshgrid(np.linspace(0.172, 0.01, 4), np.linspace(0, 2 * math.pi, n, endpoint=False), indexing="ij")
    ribbon(a, np.stack([R * np.cos(T), R * np.sin(T), 0.235 + 0.008 * noise(np.stack([R * np.cos(T), R * np.sin(T), 0 * R], -1), 9.0, 2)], -1), "LimeWhite", tone=0.75, closed=True, flip=True, lid=True)
    for s in (-1, 1):
        timber(a, (s * 0.178, 0, H - 0.08), (s * 0.186, 0, H + 0.10), 0.05, 0.016, "LimeWood", ("ear", s), up=(1, 0, 0), bevel=0.003, wear=0.001)
    log(a, (-0.205, 0, H + 0.075), (0.205, 0, H + 0.075), 0.012, 0.012, "LimeWood", "bar", sides=(7, 5, 4), bow=0)
    log(a, (-0.08, 0.06, 0.12), (0.17, -0.13, 0.62), 0.013, 0.012, "LimeWood", "stick", sides=(6, 5, 4))
    dust(a, 0.8, 0.5, 0.12, 0.3, extra=lambda V, N: np.maximum(0.95 * (np.hypot(V[:, 0], V[:, 1]) < 0.158 + 0.09 * V[:, 2]) * (V[:, 2] > 0.18), 0.9 * smoothstep(0.35, 0.8, noise(V * [4, 4, 0.9], 1.6, 4) + 0.5 * (V[:, 0] > 0.05))))
    a.ucx_beam((0, 0, 0), (0, 0, H), 0.19)


def firewood(a):
    """Split wood for the kiln between four stakes, 1.6 m along X, 0.9 m deep and 1.15 m high."""
    crisp(a, 38)
    g = rng(a.name)
    z, row = 0.075, 0
    while z < 1.05:
        x = -0.72 + 0.055 * (row % 2)
        while x < 0.74:
            r = g.uniform(0.058, 0.085)
            h = rng(a.name, row, round(x, 3))
            y0, y1 = -0.44 + g.uniform(-.05, .05), 0.44 + g.uniform(-.05, .05)
            fresh = ("WoodPale", "LimeWood", "WoodGrey")[int(g.integers(3))]
            tone = g.uniform(0.25, 0.8)
            if g.random() < 0.72:             # billets: split faces that meet in the heart, and a rounded back of bark
                turnby, open_, n = g.uniform(0, 6.28), g.uniform(0.62, 1.25), 6
                way = turnby + np.linspace(-open_, open_, n)
                heart = np.array([[-0.78 * r * math.cos(turnby), -0.78 * r * math.sin(turnby)]])
                back = np.stack([np.cos(way), np.sin(way)], -1) * r * h.uniform(0.98, 1.16, n)[:, None]
                ring = np.concatenate([heart, back]) + [x + r, z]
                twist = h.uniform(-0.010, 0.010, 2)
                P = np.stack([np.stack([ring[:, 0], 0 * ring[:, 0] + y, ring[:, 1]], -1) + (y - y0) * np.array([twist[0], 0, twist[1]]) for y in (y0, y1)])
                bark = P[:, 1:]
                ribbon(a, bark, "BarkCedar", tone=h.uniform(0.3, 0.8), uv=grain_uv("BarkCedar", np.array([[0.0], [y1 - y0]]), (way - turnby)[None] * r, (a.name, row, x, "bark")))
                for k, edge in enumerate((P[:, [0, 1]], P[:, [-1, 0]])):
                    wide = float(np.linalg.norm(edge[0, 1] - edge[0, 0]))
                    _, half, tile, _, _ = strip_of(fresh, (a.name, row, x, k))
                    grid = grain_uv(fresh, np.array([[0.0], [y1 - y0]]), np.array([[-0.5, 0.5]]) * min(wide, 1.98 * half * tile), (a.name, row, x, k))
                    a.add(edge.reshape(-1, 3), [(0, 2, 3, 1)], grid.reshape(-1, 2)[[0, 2, 3, 1]], fresh, tone=tone)
                for k, out in ((0, -1), (1, 1)):
                    end_grain(a, P[k], (0, out, 0), fresh, (row, x, k), heart=P[k, 0], tone=tone, rim=-0.12)
            else:
                log(a, (x + r, y0, z), (x + r, y1, z), r, r * 0.95, "BarkCedar", ("round", row, x), sides=(10, 6, 4), end=fresh, seg=1.0, rough=0.007, bow=0.0)
            x += 2 * r * 0.93
        z += 0.118
        row += 1
    box = np.array([(x, y, z) for z in (0.02, 1.0) for y in (-0.30, 0.30) for x in (-0.70, 0.70)])          # nothing shines through the gaps
    a.add(box, [(0, 1, 5, 4), (3, 2, 6, 7), (1, 3, 7, 5), (2, 0, 4, 6), (4, 5, 7, 6)], np.tile([(0, 0), (1, 0), (1, 1), (0, 1)], (5, 1)) * 0.1 + 0.3, "WoodCharred", tone=0.0)
    for x in (-0.785, 0.86):
        for s in (-1, 1):
            log(a, (x, s * 0.30, -0.3), (x * 1.01, s * 0.30, 1.22 + 0.05 * s), 0.038, 0.032, "LimeWoodDark", ("stake", x, s), sides=(8, 6, 4))
    a.ground_dirt(0.2, 0.7)
    dust(a, 0.4, 0.4, 0.25, 0.10)
    a.ucx_box((0, 0, 0.56), (1.72, 0.92, 1.12))


KIT = {
    "SM_RoomLimeKiln_A": (kiln, "centre on the ground, mouth to -Y"),
    "SM_RoomLimeKiln_B": (kiln_ruin, "centre on the ground, breach to -Y"),
    "SM_RoomLimeMouth_A": (kiln_mouth, "middle of the wall on the ground, along X, front to -Y, back in the slope"),
    "SM_RoomLimeStack_A": (stack_a, "centre on the ground, along X"),
    "SM_RoomLimeStack_B": (stack_b, "centre on the ground"),
    "SM_RoomLimeStack_C": (stack_c, "centre on the ground, along X, high side to -X"),
    "SM_RoomLimeShed_A": (salt_shed, "centre on the ground, along X, bare bay to +X -Y"),
    "SM_RoomLimeSaltBed_A": (salt_bed, "centre on the ground, along X"),
    "SM_RoomLimeTub_A": (leach_tub, "centre on the ground, spout to -Y"),
    "SM_RoomLimeBundle_A": (bundle, "centre on the ground, along X, front to -Y"),
    "SM_RoomLimeBundle_B": (bundle_broken, "as A, shot to pieces, no collision"),
    "SM_RoomLimePlatform_A": (platform(0), "left end on the ground, along +X, 2 m deep about the axis, deck at 1.2 m"),
    "SM_RoomLimePlatform_B": (platform(1), "as A, with stones along its foot on -Y"),
    "SM_RoomLimeRamp_A": (ramp, "foot on the ground, rises along +X to 1.2 m at 4 m, 2 m wide about the axis"),
    "SM_RoomLimeMatchRack_A": (match_rack, "centre on the ground, along X, front to -Y"),
    "SM_RoomLimeMatchRack_B": (match_rack_broken, "as A, smashed, no collision"),
    "SM_RoomLimeTarget_A": (target(False), "post on the ground, board to -Y"),
    "SM_RoomLimeTarget_B": (target(True), "as A, half of the board shot off"),
    "SM_RoomLimeKeg_A": (keg, "centre on the ground"),
    "SM_RoomLimeKeg_B": (keg_wrapped, "centre on the ground"),
    "SM_RoomLimeGunRack_A": (gun_rack, "left end on the ground, along +X, front to -Y"),
    "SM_RoomLimeHeap_A": (quicklime, "centre on the ground"),
    "SM_RoomLimeHeap_B": (quicklime_covered, "centre on the ground, along X"),
    "SM_RoomLimeCrumbs_A": (crumbs, "centre on the ground"),
    "SM_RoomLimeBasket_A": (basket, "centre on the ground"),
    "SM_RoomLimeBasket_B": (basket_empty, "centre on the ground, spilt to +X"),
    "SM_RoomLimeCart_A": (lime_cart, "under the axle on the ground, shafts to +X"),
    "SM_RoomLimeRope_A": (rope_coil, "centre on the ground"),
    "SM_RoomLimePail_A": (lime_pail, "centre on the ground"),
    "SM_RoomLimeFirewood_A": (firewood, "centre on the ground, along X"),
}


# Files -----------------------------------------------------------------------------------------------------------------------
def sha256(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def _pixels(path):
    import bpy
    image = bpy.data.images.load(str(path))
    image.colorspace_settings.name = "Non-Color"           # keep the stored values as they are
    values = np.empty(len(image.pixels), np.float32)
    image.pixels.foreach_get(values)
    side = image.size[0]
    bpy.data.images.remove(image)
    return values.reshape(side, side, -1)[..., :3]


def _write(path, values, quality):
    import bpy
    side = len(values)
    out = np.ones((side, side, 4), np.float32)
    out[..., :3] = values
    image = bpy.data.images.new("out", side, side)
    image.colorspace_settings.name = "Non-Color"
    image.pixels.foreach_set(out.ravel())
    image.filepath_raw, image.file_format = str(path), "JPEG"
    image.save(quality=quality)
    bpy.data.images.remove(image)


MAPS = {"D": "diff", "N": "nor_dx", "ORM": "arm"}


def textures(check=False, pin=False):
    """The CC0 surfaces: downloads what is missing into the ignored cache, checks it, writes the smaller copy that the game uses and checks that too."""
    pins, bad = json.loads(PINS.read_text(encoding="utf-8")), []
    for name, entry in pins["textures"].items():
        for slot, part in entry["made"].items():
            target = TEXTURES / ("T_%s_%s.jpg" % (name, slot))
            if not target.exists() and not check:
                CACHE.mkdir(parents=True, exist_ok=True)
                url = SOURCE.format(entry["asset"], MAPS[slot])
                source = CACHE / url.rsplit("/", 1)[1]
                if not source.exists():
                    with urllib.request.urlopen(urllib.request.Request(url, headers={"User-Agent": "art-asset-fetch/1.0"}), timeout=120) as answer:
                        if not answer.url.startswith("https://dl.polyhaven.org/"):
                            raise SystemExit("refusing " + answer.url)
                        source.write_bytes(answer.read(64 << 20))
                if sha256(source) != part["download_sha256"]:
                    raise SystemExit("%s is not the file named in %s" % (source.name, PINS.name))
                values = _pixels(source)
                step = len(values) // part["size"]
                values = values.reshape(part["size"], step, part["size"], step, 3).mean((1, 3))
                if "contrast" in part:                  # the scan is a veined marble: what is darker than the rest is drawn still closer to it
                    middle = np.median(values, axis=(0, 1))
                    dark = np.clip((middle - values) / 0.12, 0, 1).mean(-1, keepdims=True)
                    values = middle + (values - middle) * (part["contrast"] * (1 - dark) + part.get("veins", part["contrast"]) * dark)
                if "weather" in part:                   # broad patches of yellow-grey, as stone has them that lies in the rain
                    side = part["size"]
                    wave = np.fft.fftfreq(side)[:, None] ** 2 + np.fft.fftfreq(side)[None] ** 2
                    patch = np.fft.ifft2(np.fft.fft2(rng(name, "weather").normal(size=(side, side))) * np.exp(-wave * (side / 7) ** 2)).real
                    patch = np.clip(patch / patch.std() * 0.5, -1, 1)[..., None]
                    values = values * (1 + part["weather"] * patch * np.array([0.35, -0.15, -1.0]) - part["weather"] * 0.5 * np.abs(patch))
                if slot == "N":
                    n = values * 2 - 1
                    values = n / np.maximum(np.linalg.norm(n, axis=-1, keepdims=True), 1e-6) / 2 + 0.5
                _write(target, values, part["quality"])
                if pin:
                    entry["sha256"][slot] = sha256(target)
            found = sha256(target) if target.exists() else "missing"
            if found != entry["sha256"][slot]:
                bad.append("%s: %s instead of %s" % (target.name, found, entry["sha256"][slot]))
    if pin:
        PINS.write_text(json.dumps(pins, indent=1) + "\n", encoding="utf-8")
    if bad:
        raise SystemExit("\n".join(bad))


def licences():
    """One row for every binary file of the kit. The scans keep the address, author and licence of their source."""
    pins = json.loads(PINS.read_text(encoding="utf-8"))["textures"]
    today, rows = datetime.date.today().isoformat(), []
    for name in KIT:
        path = FBX / (name + ".fbx")
        rows.append(dict(path=path.relative_to(ROOT).as_posix(), source_url="SourceArt/rooms/scripts/build_room_kit.py", author="Hatanashi project", licence="Original", sha256=sha256(path), date=today))
    for name, entry in pins.items():
        for slot in entry["made"]:
            path = TEXTURES / ("T_%s_%s.jpg" % (name, slot))
            rows.append(dict(path=path.relative_to(ROOT).as_posix(), source_url=SOURCE.format(entry["asset"], MAPS[slot]) + "#resized", author=entry["author"], licence="CC0-1.0", sha256=sha256(path), date=today))
    with TABLE.open(encoding="utf-8", newline="") as stream:
        reader = csv.DictReader(stream)
        fields, kept = reader.fieldnames, list(reader)
    known = {(row["path"], row["sha256"]): row["date"] for row in kept}
    rows = sorted((dict(row, date=known.get((row["path"], row["sha256"]), row["date"])) for row in rows), key=lambda row: row["path"])
    mine = {row["path"] for row in rows}
    kept = [row for row in kept if row["path"] not in mine and not Path(row["path"]).name.startswith("SM_RoomLime")]
    place = next((i for i, row in enumerate(kept) if row["path"].startswith("Content/")), len(kept))        # generated files stay at the end
    with TABLE.open("w", encoding="utf-8", newline="") as stream:
        writer = csv.DictWriter(stream, fields, lineterminator="\n")
        writer.writeheader()
        writer.writerows(kept[:place] + rows + kept[place:])
    print("%d rows" % len(rows))


# What the rooms and the rules rely on: mesh -> (axis or "top", least, most) in metres.
MEASURES = {
    "SM_RoomLimeKiln_A": [("x", 3.8, 4.3), ("z", 3.0, 3.6)], "SM_RoomLimeKiln_B": [("x", 3.8, 4.4)],
    "SM_RoomLimeMouth_A": [("x", 3.9, 4.2), ("z", 2.3, 2.75)],
    "SM_RoomLimeStack_A": [("z", 1.70, 1.95)], "SM_RoomLimeStack_B": [("z", 1.70, 2.05)], "SM_RoomLimeStack_C": [("z", 1.70, 1.95)],
    "SM_RoomLimeBundle_A": [("z", 1.68, 1.85), ("x", 1.8, 2.1)], "SM_RoomLimeBundle_B": [("z", 0.0, 0.62)],
    "SM_RoomLimePlatform_A": [("x", 1.9, 2.1), ("top", 1.19, 1.215)], "SM_RoomLimePlatform_B": [("x", 1.9, 2.1), ("top", 1.19, 1.215)], "SM_RoomLimeRamp_A": [("x", 3.9, 4.1), ("top", 1.18, 1.23)],
    "SM_RoomLimeMatchRack_A": [("z", 1.5, 1.85)], "SM_RoomLimeMatchRack_B": [("z", 0.0, 0.62)],
    "SM_RoomLimeGunRack_A": [("x", 1.95, 2.05), ("z", 2.35, 2.45)],
}


def check_measures(manifest):
    bad = []
    for name, tests in MEASURES.items():
        entry = manifest.get(name)
        if entry is None:
            bad.append("%s is missing" % name)
            continue
        for axis, least, most in tests:
            value = entry["min_m"][2] + entry["size_m"][2] if axis in ("top", "z") else entry["size_m"]["xyz".index(axis)]
            if not least <= value <= most:
                bad.append("%s: %s is %.3f m, not %.2f to %.2f" % (name, axis, value, least, most))
    for name in ("SM_RoomLimeBundle_B", "SM_RoomLimeMatchRack_B", "SM_RoomLimeCrumbs_A", "SM_RoomLimeRope_A"):
        if manifest.get(name, {}).get("collision_hulls"):
            bad.append("%s must not collide" % name)
    size = sum(f.stat().st_size for f in list(FBX.glob("SM_RoomLime*.fbx")) + list(TEXTURES.glob("T_Lime*"))) / 1e6
    print("lime kit: %d meshes, %d triangles, %.1f MB" % (len(manifest), sum(e["triangles"][0] for e in manifest.values()), size))
    if size > 12.0:
        bad.append("%.1f MB, the kit may take 12" % size)
    return bad


def two_sided():
    """Materials whose back faces the engine draws."""
    art = json.loads((ROOT / "SourceArt" / "materials.json").read_text(encoding="utf-8"))["materials"]
    own = {**json.loads((ROOMS / "shared.json").read_text(encoding="utf-8"))["materials"], **MATERIALS}

    def ask(name, table):
        entry = table.get(name) or art.get(name, {})
        if "two_sided" in entry or "from" not in entry:
            return entry.get("two_sided", False)
        return ask(entry["from"], {} if entry["from"] == name else table)           # MI_GrassWithered of the rooms comes from the art material of the same name
    return {name for name in {**art, **own} if ask(name, own)}


def seen_from_behind(name, both, side=84):
    """Looks at a finished FBX from 36 directions, as the engine does: it leaves out faces that turn their back, so where such a face comes first there is a hole.
    Returns the share of all rays that hit one, and the worst places. A ray counts only if one beside it finds a back face too: slits of a millimetre between two
    parts are no fault that anybody can see."""
    import bpy
    from mathutils import Vector
    from mathutils.bvhtree import BVHTree
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.wm.fbx_import(filepath=str(FBX / (name + ".fbx")))
    mesh = next(o for o in bpy.data.objects if o.type == "MESH" and not o.name.startswith("UCX_"))
    looks = [m.name.split(".")[0] for m in mesh.data.materials]
    V = np.array([mesh.matrix_world @ v.co for v in mesh.data.vertices])
    mesh.data.calc_loop_triangles()
    F = np.array([t.vertices[:] for t in mesh.data.loop_triangles])
    kind = [looks[t.material_index] for t in mesh.data.loop_triangles]
    N = unit(np.cross(V[F[:, 1]] - V[F[:, 0]], V[F[:, 2]] - V[F[:, 0]]))
    tree = BVHTree.FromPolygons(V.tolist(), F.tolist(), all_triangles=True)
    low, high = V.min(0), V.max(0)
    low[2] = max(low[2], 0.0)                 # the player never looks from below the ground
    middle, reach = (low + high) / 2, float(np.linalg.norm(high - low)) / 2
    seen, holes = 0, []
    for turn in range(12):
        for up in (4, 25, 55):
            t, e = math.radians(30 * turn + 7), math.radians(up)
            ahead = -np.array([math.cos(t) * math.cos(e), math.sin(t) * math.cos(e), math.sin(e)])
            right = unit(np.cross(ahead, [0, 0, 1.0]))
            above, look = np.cross(right, ahead), Vector(ahead)
            steps = np.linspace(-reach, reach, side)
            starts = middle - ahead * (reach + 2) + (steps[:, None, None] * right + steps[None, :, None] * above).reshape(-1, 3)
            found = {}
            for number, start in enumerate(starts.tolist()):
                place, _, face, _ = tree.ray_cast(Vector(start), look)
                if face is None or place.z < 0:
                    continue
                seen += 1
                if N[face] @ ahead > 0.02 and kind[face] not in both:
                    found[number // side, number % side] = (kind[face], *(round(v, 1) for v in place))
            holes += [hit for (i, j), hit in found.items() if {(i - 1, j), (i + 1, j), (i, j - 1), (i, j + 1)} & found.keys()]
    places = sorted(((holes.count(h), h) for h in set(holes)), reverse=True)
    return len(holes) / max(seen, 1), places[:4]


def main():
    arguments = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    wanted, check = [v for v in arguments if not v.startswith("--")], "--check" in arguments
    textures(check, "--pin" in arguments)
    manifest = json.loads(MANIFEST.read_text(encoding="utf-8")) if MANIFEST.exists() else {}
    if not check:
        FBX.mkdir(parents=True, exist_ok=True)
        for name, (function, pivot) in KIT.items():
            if wanted and not any(w in name for w in wanted):
                continue
            start, made = time.time(), []
            facts = hata_mesh.export_asset(name, lambda a: (function(a), made.append(a)), FBX, levels=1)
            posts = []
            for points in made[0].ucx:            # as in build_room_kit.py: what stops an arrow in a mesh that is open in the middle
                low, high = points.min(0), points.max(0)
                if low[2] < 0.35 and high[2] > 1.0 and max(high[:2] - low[:2]) < 0.8:
                    posts.append([round(float(v), 3) for v in (*((low + high) / 2)[:2], max(high[:2] - low[:2]) / 2)])
            manifest[name] = dict(pivot=pivot, posts=posts, **facts)
            print("%s: tris %s size %s hulls %d %.1fs" % (name, facts["triangles"], facts["size_m"], facts["collision_hulls"], time.time() - start), flush=True)
        manifest = {name: manifest[name] for name in sorted(manifest) if name in KIT}
        MANIFEST.write_text(json.dumps(manifest, indent=1) + "\n", encoding="utf-8")
        LOOKS.write_text("{\n" + ",\n".join(" %s: %s" % (json.dumps(name), json.dumps(MATERIALS[name])) for name in MATERIALS) + "\n}\n", encoding="utf-8")
    bad, both = [], two_sided()
    for name in sorted(manifest):
        if wanted and not any(w in name for w in wanted):
            continue
        share, places = seen_from_behind(name, both)
        if share > 0.0004:
            bad.append("%s: %.3f %% of what one sees of it are back faces, which the engine leaves out: %s" % (name, share * 100, "; ".join("%s at %s (%d)" % (h[0], h[1:], n) for n, h in places)))
    bad += [] if wanted else check_measures(manifest)
    if bad:
        raise SystemExit("\n".join(bad))
    if "--licences" in arguments:
        licences()


if __name__ == "__main__":
    main()
