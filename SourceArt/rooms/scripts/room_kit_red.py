"""Kit of the red banners, chapter 4: the great banner with the names of the dead, small banners, the camp and the field round them. A border province about 1575.

  Blender -b --factory-startup --python-exit-code 1 --python SourceArt/rooms/scripts/room_kit_red.py -- [--check] [--shared] [name ...]
  ... -- --pictures FOLDER [views|ridge|camp|field|tent|small ...] [--draft] [--only name,name]
  ... -- --licences                                                  brings the rows of this kit in LICENSES/assets.csv up to date

Makes everything that belongs to the kit from nothing: its own textures SourceArt/rooms/textures/T_Red*, SourceArt/rooms/fbx/SM_RoomRed*.fbx, the manifest
SourceArt/rooms/kits/red.json and the materials SourceArt/rooms/kits/red.materials.json. Names build only a part, --check builds nothing. Every run checks the measures
that rooms and rules rely on, that nobody looks at the back of a face, and that nobody runs into something that he does not see.

Cloth. Every cloth that hangs, lies or was thrown over something is let fall by drape(), a small solver of threads that do not stretch: it sags between its ties, buckles
over a back, piles up on the ground. Seams are sewn a little shorter than the cloth, so that they pucker. Nothing here is a sine wave.

Colour. The red is madder on hemp and cotton, linear about (0.13, 0.014, 0.009) where it is new, and it goes towards brown and pale brick where sun, rain and hands were.
It never gets near the vermilion of the warnings on the ground, which is (1.0, 0.05, 0.02) and shines by itself. The sheet T_RedCloth is 1.6 m wide and 3.2 m high, four
widths of cloth sewn together, with mends, faded folds and tide marks; every piece takes another part of it and one of five dyes.

The great banner, SM_RoomRedBanner_A (names), _B (none yet) and _C (black), stands 4.20 m out of the ground with its pole, the pivot at the ground, because it is pulled out,
carried and planted again; the small ones stand 2.40 m (ARCHITECTURE.md 13.1). SM_RoomRedBannerPole_A is the pole alone, when the cloth has been taken down;
SM_RoomRedBannerDown_A what lies there when it was cut. All three cloths lie on the texture in the same way, so "mats" of a room, or the game, may also change the
material of one of them: {"MI_RedNames": "MI_RedPlain"}, "MI_RedWhite" (undyed) or "MI_RedBlack".

The names. Whoever is sewn on this banner does not get up again (STORY.md), so none of the men who still walk in chapter 4 may be on it: they stand in LIVING, and names() leaves
them out. The last two are Shigehachi, the cook, and beside him the horse Kuriko; they are threads of their own on the mesh, not on the texture, because the same cloth lies in the
tent before the horse died. The last line is empty: it waits for the man who owns the banner.

The horse fence. A body is a capsule from 0.45 to 1.68 m; the rails at 0.60 and 1.00 m stop it, whoever charges. An arrow flies at 1.30 m and nothing of a fence that stops it is higher
than 1.05 m: not the third rail at 1.66 m, not the posts. So a room must not put "post" on a fence (rows have it by default) and no "cover" either.

What is documented and what is a guess stands beside each piece.
"""
import csv
import datetime
import hashlib
import json
import math
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
for place in (str(ROOT / "SourceArt" / "scripts"), str(Path(__file__).resolve().parent)):
    if place not in sys.path:
        sys.path.insert(0, place)

import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree

import hata_mesh
from hata_mesh import blades, box_uv, catmull, fbm, frame, lashing, noise, quad_uv, rng, rock, rope, smoothstep, tube, unit
from room_kit_fort import drum_hide
from room_kit_lime import block, crisp, moved, rename, ribbon, seen_from_behind, timber, tub, turned
from room_kit_lime import log as plain_log, round_uv
from room_kit_town import bale, blur, field, photo, run_into
from room_kit_village import lathe

ROOMS = ROOT / "SourceArt" / "rooms"
FBX, TEXTURES = ROOMS / "fbx", ROOMS / "textures"
MANIFEST, LOOKS, TABLE = ROOMS / "kits" / "red.json", ROOMS / "kits" / "red.materials.json", ROOT / "LICENSES" / "assets.csv"
WIDE, HIGH = 1.6, 3.2                                    # metres of cloth on the sheets T_RedCloth, T_RedRaw and T_RedNames
FULL = 2 * math.pi

hata_mesh.TILES.update({"RedCloth": WIDE, "RedCoat": 0.5})
hata_mesh.LAYOUT.update({"RedOld": "RedCloth", "RedDeep": "RedCloth", "RedPale": "RedCloth", "RedBrown": "RedCloth", "RedNames": "RedCloth", "RedLaid": "RedCloth", "RedWorn": "RedCloth", "RedWool": "RedCloth", "RedPlain": "RedCloth", "RedWhite": "RedCloth", "RedBlack": "RedCloth",
                         "RedRaw": "RedCloth", "RedRawOld": "RedCloth", "RedWeave": "Linen", "RedWeaveOld": "Linen", "RedWeaveRaw": "Linen", "RedSewing": "Rope", "RedSewingRaw": "Rope", "RedSewingBlack": "Rope", "RedThread": "Rope", "RedThreadLaid": "Rope", "RedChalk": "Linen", "RedTrim": "Linen", "RedFloss": "Linen", "RedFlossRaw": "Linen",
                         "RedInk": "Linen", "RedCord": "Rope", "RedPole": "WoodGrey", "RedWood": "WoodGrey", "RedWoodDark": "WoodDark", "RedWoodNew": "WoodGrey", "RedBamboo": "Bamboo", "RedEarth": "PaddySoil", "RedSod": "GrassWithered", "RedStone": "Stone",
                         "RedStraw": "ThatchCut", "RedGrain": "Hemp", "RedHoof": "PlasterAged", "RedCoatDark": "RedCoat", "RedCoatBlack": "RedCoat", "RedCoatGrey": "RedCoat", "RedMane": "RedCoat", "RedPlate": "Lacquer", "RedLeather": "PlasterAged",
                         "RedBowl": "Lacquer", "RedGruel": "PlasterAged", "RedPot": "IronForged", "RedClay": "PlasterAged"})

# Same fields as "materials" in shared.json; written to kits/red.materials.json. What stands in "from" has to come first.
SHEET = {"N": "T_RedCloth_N", "ORM": "T_RedCloth_ORM"}
MATERIALS = {
    "MI_RedCloth": {"textures": {"D": "T_RedCloth_D", **SHEET}, "tint": [1.0, 1.0, 1.0], "normal_strength": 1.0, "tone_variation": 0.75, "vary": 0.10, "translucent": 0.22, "two_sided": True},
    "MI_RedDeep": {"from": "MI_RedCloth", "tint": [0.72, 0.64, 0.68], "translucent": 0.0},
    "MI_RedOld": {"from": "MI_RedCloth", "tint": [0.90, 1.28, 1.05]},
    "MI_RedWorn": {"from": "MI_RedOld", "tint": [0.88, 1.28, 1.05], "translucent": 0.0},
    "MI_RedPale": {"from": "MI_RedCloth", "tint": [1.15, 1.95, 1.80]},
    "MI_RedBrown": {"from": "MI_RedCloth", "tint": [0.64, 1.05, 0.85]},
    "MI_RedRaw": {"textures": {"D": "T_RedRaw_D", **SHEET}, "tint": [0.92, 0.90, 0.86], "normal_strength": 1.0, "tone_variation": 0.75, "vary": 0.10, "translucent": 0.22, "two_sided": True},
    "MI_RedRawOld": {"from": "MI_RedRaw", "tint": [0.50, 0.455, 0.39], "translucent": 0.0},
    "MI_RedNames": {"textures": {"D": "T_RedNames_D", "N": "T_RedNames_N", "ORM": "T_RedNames_ORM"}, "tint": [1.0, 1.0, 1.0], "normal_strength": 1.0, "tone_variation": 0.75, "vary": 0.0, "translucent": 0.22, "two_sided": True},
    "MI_RedLaid": {"from": "MI_RedNames", "translucent": 0.0},
    "MI_RedPlain": {"from": "MI_RedCloth", "vary": 0.0},
    "MI_RedWhite": {"from": "MI_RedRaw", "tint": [1.08, 1.08, 1.06], "vary": 0.0},
    "MI_RedBlack": {"textures": {"N": "T_RedNames_N", "ORM": "T_RedNames_ORM"}, "tint": [0.0155, 0.0145, 0.0160], "normal_strength": 1.0, "roughness_scale": 1.10, "tone_variation": 0.75, "vary": 0.0, "two_sided": True},
    "MI_RedWeave": {"from": "MI_Linen", "tint": [0.40, 0.054, 0.033], "tone_variation": 0.7, "vary": 0.10},
    "MI_RedFloss": {"from": "MI_Linen", "tint": [0.40, 0.050, 0.033], "roughness_scale": 0.78, "tone_variation": 0.6, "vary": 0.0},
    "MI_RedFlossRaw": {"from": "MI_Linen", "tint": [0.92, 0.80, 0.60], "roughness_scale": 0.78, "tone_variation": 0.6, "vary": 0.0},
    "MI_RedWeaveOld": {"from": "MI_Linen", "tint": [0.38, 0.100, 0.058], "tone_variation": 0.7, "vary": 0.10},
    "MI_RedWeaveRaw": {"from": "MI_Linen", "tint": [0.95, 0.82, 0.62], "tone_variation": 0.7, "vary": 0.10},
    "MI_RedSewing": {"from": "MI_Rope", "tint": [0.50, 0.060, 0.040], "roughness_scale": 0.8, "tone_variation": 0.6, "vary": 0.0},
    "MI_RedSewingRaw": {"from": "MI_Rope", "tint": [1.18, 1.05, 0.84], "roughness_scale": 0.7, "normal_strength": 0.6, "tone_variation": 0.55, "vary": 0.0},
    "MI_RedThread": {"textures": {"N": "T_Rope_N", "ORM": "T_Rope_ORM"}, "tint": [0.660, 0.590, 0.455], "normal_strength": 0.6, "roughness_scale": 0.7, "tone_variation": 0.45, "vary": 0.0, "translucent": 0.22, "two_sided": True},
    "MI_RedThreadLaid": {"from": "MI_RedThread", "translucent": 0.0},
    "MI_RedSewingBlack": {"from": "MI_Rope", "tint": [0.070, 0.065, 0.080], "roughness_scale": 0.75, "normal_strength": 0.6, "tone_variation": 0.5, "vary": 0.0},
    "MI_RedWool": {"from": "MI_RedCloth", "tint": [0.80, 0.66, 0.70], "translucent": 0.0, "roughness_scale": 1.05, "vary": 0.0},
    "MI_RedTrim": {"from": "MI_Linen", "tint": [0.050, 0.046, 0.050], "roughness_scale": 0.95, "tone_variation": 0.6, "vary": 0.0},
    "MI_RedChalk": {"from": "MI_Linen", "tint": [1.55, 1.42, 1.20], "tone_variation": 0.5, "vary": 0.0},
    "MI_RedInk": {"from": "MI_Linen", "tint": [0.040, 0.036, 0.034], "roughness_scale": 0.8, "tone_variation": 0.5, "vary": 0.0},
    "MI_RedCord": {"from": "MI_Rope", "tint": [0.80, 0.70, 0.52], "tone_variation": 0.45},
    "MI_RedPole": {"from": "MI_WoodGrey", "tint": [0.92, 0.74, 0.54], "tone_variation": 0.6},
    "MI_RedWood": {"from": "MI_WoodGrey", "tint": [0.68, 0.57, 0.45], "tone_variation": 0.65},
    "MI_RedWoodDark": {"from": "MI_WoodDark", "tint": [0.46, 0.38, 0.32], "tone_variation": 0.65},
    "MI_RedWoodNew": {"from": "MI_WoodGrey", "tint": [1.45, 1.15, 0.82], "tone_variation": 0.5},
    "MI_RedBamboo": {"from": "MI_Bamboo", "tint": [0.66, 0.62, 0.48], "roughness_scale": 1.1, "tone_variation": 0.55},
    "MI_RedEarth": {"from": "MI_PaddySoil", "tint": [0.60, 0.52, 0.43], "roughness_scale": 1.05, "tone_variation": 0.8, "vary": 0.0},
    "MI_RedStone": {"from": "MI_Stone", "tint": [0.52, 0.47, 0.41], "tone_variation": 0.6},
    "MI_RedSod": {"from": "MI_GrassWithered", "tint": [0.52, 0.50, 0.30], "tone_variation": 0.7, "vary": 0.12},
    "MI_RedStraw": {"from": "MI_ThatchCut", "tint": [1.25, 1.02, 0.66], "tone_variation": 0.6},
    "MI_RedGrain": {"from": "MI_Hemp", "tint": [0.95, 0.80, 0.52], "roughness_scale": 0.9, "tone_variation": 0.6, "vary": 0.0},
    "MI_RedCoat": {"textures": {"D": "T_RedCoat_D", "N": "T_RedCoat_N", "ORM": "T_RedCoat_ORM"}, "tint": [0.165, 0.078, 0.038], "normal_strength": 0.40, "roughness_scale": 1.25, "tone_variation": 0.92, "vary": 0.0},
    "MI_RedCoatDark": {"from": "MI_RedCoat", "tint": [0.076, 0.041, 0.025]},
    "MI_RedCoatBlack": {"from": "MI_RedCoat", "tint": [0.030, 0.026, 0.024]},
    "MI_RedCoatGrey": {"from": "MI_RedCoat", "tint": [0.300, 0.250, 0.200]},
    "MI_RedMane": {"from": "MI_RedCoat", "tint": [0.026, 0.0195, 0.016], "roughness_scale": 1.35, "two_sided": True},
    "MI_RedHoof": {"from": "MI_ClayPot", "tint": [0.105, 0.082, 0.062], "roughness_scale": 1.05, "tone_variation": 0.6, "vary": 0.0},
    "MI_RedEye": {"from": "MI_LacquerBlack", "tint": [0.05, 0.035, 0.03], "roughness_scale": 0.22, "vary": 0.0},
    "MI_RedPlate": {"from": "MI_LacquerBlack", "tint": [0.062, 0.043, 0.034], "roughness_scale": 2.0, "tone_variation": 0.7, "vary": 0.0},
    "MI_RedLeather": {"from": "MI_LeatherSmoked", "tint": [0.215, 0.125, 0.066], "tone_variation": 0.6, "vary": 0.0},
    "MI_RedBowl": {"from": "MI_LacquerBlack", "tint": [0.115, 0.075, 0.052], "roughness_scale": 1.1, "tone_variation": 0.5},
    "MI_RedGruel": {"from": "MI_PlasterAged", "tint": [0.62, 0.47, 0.27], "roughness_scale": 0.42, "normal_strength": 0.5, "tone_variation": 0.5, "vary": 0.0},
    "MI_RedPot": {"from": "MI_IronForged", "tint": [0.22, 0.205, 0.195], "roughness_scale": 1.15, "tone_variation": 0.5, "vary": 0.0},
    "MI_RedClay": {"from": "MI_ClayPot", "tint": [0.30, 0.205, 0.145], "normal_strength": 0.4, "tone_variation": 0.6},
}
WIND, FADES, SLENDER = {}, [], []          # filled beside KIT


# Tools ---------------------------------------------------------------------------------------------------------------------------------------------------
def packed_normals(write):
    """hata_fbx.write with the normals of this kit rounded to 1/64 (less than one degree) and without the list of edges, as room_kit_town.py does it for its own: half of every file."""
    import bpy

    def packed(path, objects):
        from io_scene_fbx import export_fbx_bin
        ours, plain = Path(path).name.startswith("SM_RoomRed"), export_fbx_bin.elem_data_single_int32_array
        for obj in objects:
            if ours and obj.type == "MESH" and obj.modifiers:
                mesh = obj.evaluated_get(bpy.context.evaluated_depsgraph_get()).data
                normals = np.empty(len(mesh.loops) * 3, np.float32)
                mesh.corner_normals.foreach_get("vector", normals)
                obj.modifiers.clear()
                obj.data.attributes.new("custom_normal", "FLOAT_VECTOR", "CORNER").data.foreach_set("vector", np.round(normals * 64) / 64)
        if ours:
            export_fbx_bin.elem_data_single_int32_array = lambda elem, name, data: None if name == b"Edges" else plain(elem, name, data)
        try:
            write(path, objects)
        finally:
            export_fbx_bin.elem_data_single_int32_array = plain
    return packed


hata_mesh.hata_fbx.write = packed_normals(hata_mesh.hata_fbx.write)          # here, so that build_room_kit.py writes the same files


def soil(a, height=0.30, strength=0.6, start=0, low=0.0):
    """Mud on what stands in it: `low` is the height of the ground."""
    for V, mask in zip(a.V[start:], a.mask[start:]):
        edge = height * (0.7 + 0.6 * noise(V, 3.0, 5) + 0.35 * noise(V, 13.0, 6))
        mask[:, 0] = np.maximum(mask[:, 0], strength * smoothstep(edge, 0.0, V[:, 2] - low))


def log(a, p0, p1, r0, r1=None, mat="RedWood", key=0, sides=(14, 8, 5), **more):
    """room_kit_lime.log. Its picture runs once out and back round the wood; what stands upright turns both lines where it is mirrored to +X and -X, away from who looks at it, because grain
    that is mirrored in the middle of a post looks like a mask."""
    first = len(a.V)
    plain_log(a, p0, p1, r0, r1, mat, key, sides=sides, **more)
    d, m = unit(np.asarray(p1, float) - np.asarray(p0, float)), sides[0]
    if abs(d[2]) < 0.7 or hata_mesh.layout(mat) not in hata_mesh.STRIPS:
        return
    P = a.V[first].reshape(-1, m, 3)
    middle = P.mean(1)
    run = np.r_[0, np.cumsum(np.linalg.norm(np.diff(middle, axis=0), axis=1))]
    r = float(np.linalg.norm(P - middle[:, None], axis=2).mean())
    uv = quad_uv(round_uv(mat, run, r, m, (a.name, key), loosen=8.0))
    a.uv[first] = np.roll(uv, int(np.argmax((P - middle[:, None])[..., 0].sum(0))), axis=1).reshape(-1, 2)


def settle(a, start, floor=0.004, most=0.12, sink=0.0008):
    """Lets the pieces from `start` on sink together until they touch what was there before, or the ground."""
    first = sum(len(V) for V in a.V[:start])
    V = np.concatenate(a.V)
    old, new = [f for f in a.faces if f[0] < first], [f for f in a.faces if f[0] >= first]
    P = [Vector(p) for p in V]
    below, piece = BVHTree.FromPolygons(P, old), BVHTree.FromPolygons(P, new)
    low, high = V[first:].min(0), V[first:].max(0)
    drop = min(most, low[2] - floor)
    under = V[:first][((V[:first] > low - [0, 0, most]) & (V[:first] < high)).all(1)]
    for tree, points, way in ((below, np.vstack([V[first:], [V[list(f)].mean(0) for f in new], *[(V[list(f)] + V[[*f[1:], f[0]]]) / 2 for f in new]]), -1), (piece, under, 1)):
        for p in points:
            hit = tree.ray_cast(Vector(p), Vector((0, 0, way)), most)
            if hit[0] is not None:
                drop = min(drop, hit[3])
    moved(a, start, None, (0, 0, -max(drop, 0) - sink))


def pole(a, p0, p1, r0, r1, key, mat="RedPole", sides=10, **more):
    more.setdefault("bow", 0.008)
    more.setdefault("rough", 0.003)
    log(a, p0, p1, r0, r1, mat, key, sides=(sides, 6, 4), **more)


def culm(a, p0, p1, r0, r1, key, sides=8, **more):
    more.setdefault("bow", 0.006)
    hata_mesh.bamboo(a, p0, p1, r0, r1, key, node=0.29, sides=(sides, 6, 4), mat="RedBamboo", **more)


# Cloth that falls -------------------------------------------------------------------------------------------------------------------------------------------
class Fall:
    """What drape() needs to know about the world: a floor and solids, each a function P -> P that puts points outside."""

    def __init__(self, floor=None, solids=(), rub=0.5):
        self.floor, self.solids, self.rub = floor, solids, rub

    def __call__(self, P, before):
        Q = P
        for solid in self.solids:
            Q = solid(Q)
        if self.floor is not None:
            low = self.floor(Q[..., 0], Q[..., 1]) if callable(self.floor) else self.floor
            Q = np.where((Q[..., 2] < low)[..., None], np.stack([Q[..., 0], Q[..., 1], np.broadcast_to(low, Q[..., 2].shape)], -1), Q)
        touched = np.abs(Q - P).sum(-1) > 1e-9
        if touched.any() and self.rub:
            Q = np.where(touched[..., None], Q + (before - Q) * self.rub * [1, 1, 0.0], Q)
        return Q


def rod_solid(p, q, r):
    """A round bar that cloth does not go through."""
    p, q = np.asarray(p, float), np.asarray(q, float)
    d = q - p
    l2 = float(d @ d)

    def out(P):
        t = np.clip(((P - p) @ d) / l2, 0, 1)
        near = p + t[..., None] * d
        off = P - near
        far = np.linalg.norm(off, axis=-1, keepdims=True)
        return np.where(far < r, near + off / np.maximum(far, 1e-6) * r, P)
    return out


def box_solid(centre, half, matrix=None, r=0.012):
    """A box with round edges."""
    centre, half = np.asarray(centre, float), np.asarray(half, float)
    M = np.eye(3) if matrix is None else np.asarray(matrix, float)

    def out(P):
        L = (P - centre) @ M
        q = np.abs(L) - half
        inside = (q < r).all(-1)
        axis = q.argmax(-1)
        push = np.zeros_like(L)
        sign = np.where(L >= 0, 1.0, -1.0)
        np.put_along_axis(push, axis[..., None], (r - np.take_along_axis(q, axis[..., None], -1)) * np.take_along_axis(sign, axis[..., None], -1), -1)
        return np.where(inside[..., None], (L + push) @ M.T + centre, P)
    return out


def drape(P, size, pins=(), world=None, steps=(160, 90, 50), firm=0.06, slant=0.25, shrink=None, push=None, levels=3, turns=10, air=0.985, dt=0.016, slit=None):
    """Lets a sheet of cloth fall and come to rest. P: (n, m, 3) where it begins, size: how wide and high it is in metres, along the two axes of the grid. n - 1 and m - 1 must be
    divisible by 2 ** (levels - 1). pins: (u, v, xyz) with u, v in metres: points that are held. firm: how much it resists folds (0.02 silk, 0.06 hemp, 0.2 quilted); slant:
    resistance against being pulled askew. shrink(U, V) -> two factors for the lengths along both axes; seams that were sewn tight pucker. push(P, step share) -> acceleration,
    the wind. slit: (u, v), the cloth is cut open at u, from its lower edge up to v. It is solved from coarse to fine, because long folds come first and small ones ride on them. Returns the grid."""
    n, m = P.shape[:2]

    def resample(P, n2, m2):
        a, b = np.linspace(0, 1, P.shape[0]), np.linspace(0, 1, P.shape[1])
        a2, b2 = np.linspace(0, 1, n2), np.linspace(0, 1, m2)
        i = np.clip(np.searchsorted(a, a2, "right") - 1, 0, len(a) - 2)
        t = ((a2 - a[i]) / (a[i + 1] - a[i]))[:, None, None]
        P = P[i] * (1 - t) + P[i + 1] * t
        j = np.clip(np.searchsorted(b, b2, "right") - 1, 0, len(b) - 2)
        t = ((b2 - b[j]) / (b[j + 1] - b[j]))[None, :, None]
        return P[:, j] * (1 - t) + P[:, j + 1] * t

    for level in range(levels):
        part = 2 ** (levels - 1 - level)
        n2, m2 = (n - 1) // part + 1, (m - 1) // part + 1
        P = resample(P, n2, m2)
        U, V = np.meshgrid(np.linspace(0, size[0], n2), np.linspace(0, size[1], m2), indexing="ij")
        du, dv = size[0] / (n2 - 1), size[1] / (m2 - 1)
        su, sv = shrink(U, V) if shrink else (np.ones_like(U), np.ones_like(U))
        free = np.ones((n2, m2, 1))
        held = []
        for u, v, at in pins:
            i, j = int(round(u / du)), int(round(v / dv))
            free[i, j] = 0
            held.append((i, j, at))
        for i, j, at in held:
            P[i, j] = at
        links = []

        def link(i0, i1, j0, j1, di, dj, length, stiff, step_i, step_j, only=0):
            """Batches of pairs that share no point."""
            for a0 in range(step_i):
                for b0 in range(step_j):
                    A = (slice(i0 + a0, i1, step_i), slice(j0 + b0, j1, step_j))
                    B = (slice(i0 + a0 + di, i1 + di, step_i), slice(j0 + b0 + dj, j1 + dj, step_j))
                    if P[A].size and P[B].size:
                        links.append((A, B, np.broadcast_to(length, U.shape + (1,))[A], stiff, only))
        mid = lambda s, di, dj: s[..., None]
        link(0, n2 - 1, 0, m2, 1, 0, du * mid(su, 1, 0), 1.0, 2, 1)
        link(0, n2, 0, m2 - 1, 0, 1, dv * mid(sv, 0, 1), 1.0, 1, 2)
        diagonal = math.hypot(du, dv)
        link(0, n2 - 1, 0, m2 - 1, 1, 1, diagonal, slant, 2, 1)
        for a0 in range(2):
            A, B = (slice(a0, n2 - 1, 2), slice(1, m2)), (slice(a0 + 1, n2, 2), slice(0, m2 - 1))
            if P[A].size and P[B].size:
                links.append((A, B, np.full(U.shape + (1,), diagonal)[A], slant, 0))
        for a0 in (0, 1):                          # every second point: against folds, never against being stretched
            for A, B, l in (((slice(a0, None, 4), slice(None)), (slice(a0 + 2, None, 4), slice(None)), 2 * du), ((slice(a0 + 2, None, 4), slice(None)), (slice(a0 + 4, None, 4), slice(None)), 2 * du),
                            ((slice(None), slice(a0, None, 4)), (slice(None), slice(a0 + 2, None, 4)), 2 * dv), ((slice(None), slice(a0 + 2, None, 4)), (slice(None), slice(a0 + 4, None, 4)), 2 * dv)):
                k = min(P[A].shape[0], P[B].shape[0]), min(P[A].shape[1], P[B].shape[1])
                if min(k):
                    A = tuple(slice(s.start or 0, (s.start or 0) + (s.step or 1) * c, s.step) for s, c in zip(A, k))
                    B = tuple(slice(s.start or 0, (s.start or 0) + (s.step or 1) * c, s.step) for s, c in zip(B, k))
                    links.append((A, B, np.full(U.shape + (1,), l)[A], firm * (1 + level), 1))
        if slit:
            for k, (A, B, l, stiff, only) in enumerate(links):
                over = ((U[A] - slit[0]) * (U[B] - slit[0]) < 0) & (np.minimum(V[A], V[B]) < slit[1])
                links[k] = (A, B, l, np.where(over[..., None], 0.0, stiff), only)
        ropes = [(np.asarray(at, float), np.hypot(U - u, V - v)[..., None] * 1.001 + 1e-6) for u, v, at in pins]

        def tethered(P):
            """Nothing is farther from what holds it than the cloth between them is long: without this the weight of a long sheet pulls it out like dough."""
            for at, most in ropes:
                d = P - at
                far = np.sqrt((d * d).sum(-1, keepdims=True)) + 1e-9
                P = np.where((far > most) & (free > 0), at + d * (most / far), P)
            return P
        Q, count = P.copy(), steps[level]
        for step in range(count):
            speed = (P - Q) * (air if step < count * 0.8 else 0.90)
            speed = np.clip(speed, -0.05, 0.05)
            pull = np.array([0, 0, -9.81]) + (push(P, step / count) if push else 0.0)
            Q = P
            P = P + free * (speed + pull * dt * dt)
            for turn in range(turns):
                for A, B, l, stiff, only in links:
                    d = P[B] - P[A]
                    far = np.sqrt((d * d).sum(-1, keepdims=True)) + 1e-9
                    w = free[A] + free[B]
                    c = (far - l) / far * stiff / np.maximum(w, 1e-9) * (w > 0)
                    if only:
                        c = np.minimum(c, 0)
                    d = d * c
                    P[A] += d * free[A]
                    P[B] -= d * free[B]
                if ropes and turn % 3 == 2:
                    P = tethered(P)
                if world is not None and (turn % 3 == 2 or turn == turns - 1):
                    P = np.where(free > 0, world(P, Q), P)
    return P


def sewn_widths(seams=(0.4, 0.8, 1.2), along="v", tight=0.975, hem=0.97, size=None, key=0, uneven=0.012):
    """shrink() of a sheet that was sewn together: threads of the seams are shorter than the cloth beside them."""
    seat = rng("widths", key).uniform(0, 50)

    def shrink(U, V):
        across, down = (U, V) if along == "v" else (V, U)
        near = np.min([np.abs(across - s) for s in seams], 0) if len(seams) else np.full(U.shape, 9.0)
        f = 1 - (1 - tight) * smoothstep(0.035, 0.0, near)
        if size is not None:
            edge = np.minimum(across, (size[0] if along == "v" else size[1]) - across)
            f = f - (1 - hem) * smoothstep(0.03, 0.0, edge)
        f = f + uneven * noise(np.stack([U * 2.4, V * 2.4, 0 * U + seat], -1), 1.6, 3)
        g = 1 + uneven * noise(np.stack([U * 2.4, V * 2.4, 0 * U + seat + 20], -1), 1.6, 4)
        return (g, f) if along == "v" else (f, g)
    return shrink


def lay(a, P, size, mat, seat=(0.0, 0.0), tone=0.5, flip=False, stain=0.0, turn=False, key=0, mud=0.0, top=None, cut=None, clean=False, keep=None):
    """Adds a sheet of cloth from drape(). seat: where its lower left corner lies on the sheet of the texture, in metres; turn: it lies across the sheet. The hollows of its folds
    are darker. keep: (n - 1, m - 1), which squares there are. mud: how high (metres along the cloth from its lower edge, v = 0) it was dragged through the dirt; top: height above the ground up to which it is muddy; cut(u): what is torn off
    below, in metres."""
    n, m = P.shape[:2]
    U, V = np.meshgrid(np.linspace(0, size[0], n), np.linspace(0, size[1], m), indexing="ij")
    if cut is not None:                                     # the grid ends where the cloth does, so that the edge is no staircase
        low = cut(U[:, 0])[:, None]
        V = low + V * (size[1] - low) / size[1]
        P = on_cloth(P, size, 0.0)(U, V)
    x, z = (V, U) if turn else (U, V)
    uv = np.stack([(seat[0] + x) / WIDE, (seat[1] + z) / HIGH], -1)
    du, dv = np.gradient(P, axis=0), np.gradient(P, axis=1)
    N = unit(np.cross(du, dv))
    bend = (np.gradient(N, axis=0) * unit(du)).sum(-1) * (n - 1) / size[0] + (np.gradient(N, axis=1) * unit(dv)).sum(-1) * (m - 1) / size[1]
    seat3 = rng(a.name, key, "lay").uniform(0, 50)
    cloud = fbm(np.stack([U * 1.3, V * 1.3, 0 * U + seat3], -1), 1.5, 3, 4)
    shown = tone + 0.05 * np.tanh(bend * 0.10) * (0 if clean else 1) + 0.10 * cloud - stain * smoothstep(0.5, 0.0, V + 0.2 * cloud)
    dirt = np.zeros_like(U)
    if mud:
        dirt = 0.85 * smoothstep(mud * (1 + 0.8 * cloud), 0.0, V)
    if top:
        dirt = np.maximum(dirt, 0.75 * smoothstep(top * (1 + 0.8 * cloud), 0.0, P[..., 2]))
    ribbon(a, P, mat, np.clip(shown, 0.02, 1), flip=flip, uv=uv, keep=None if keep is None else lambda _: keep.reshape(-1))
    a.mask[-1][:, 0] = dirt.reshape(-1)


def on_cloth(P, size, lift):
    """place(u, v) -> points that lie `lift` metres off the sheet P, on its front (n x m)."""
    n, m = P.shape[:2]
    N = unit(np.cross(np.gradient(P, axis=0), np.gradient(P, axis=1)))

    def place(u, v, more=0.0):
        s, t = np.clip(np.asarray(u, float) / size[0] * (n - 1), 0, n - 1.001), np.clip(np.asarray(v, float) / size[1] * (m - 1), 0, m - 1.001)
        i, j = s.astype(int), t.astype(int)
        s, t = (s - i)[..., None], (t - j)[..., None]
        mix = lambda G: (G[i, j] * (1 - s) + G[i + 1, j] * s) * (1 - t) + (G[i, j + 1] * (1 - s) + G[i + 1, j + 1] * s) * t
        return mix(P) + unit(mix(N)) * (lift + np.asarray(more, float))[..., None]
    return place


# Writing ------------------------------------------------------------------------------------------------------------------------------------------------
# Every character drawn stroke by stroke for this project, from no typeface: the way of the brush in a square of side 100, y down. The letter says how it presses:
# h across, s down, p falling to the left, n falling to the right, d a dot, t a flick upwards, z with a corner, g with a hook at its end.
STROKES = {
    "一": "h 6 52 94 47", "二": "h 20 30 80 26;h 6 80 94 76", "三": "h 16 20 84 16;h 24 48 76 45;h 5 84 95 80", "四": "s 14 22 20 84;z 14 22 86 18 80 82;p 38 22 36 45 26 60;g 60 21 60 48 64 54 76 52;h 20 78 82 76",
    "五": "h 14 14 86 11;s 46 13 36 86;z 20 46 74 42 68 86;h 4 88 96 85", "六": "d 46 4 56 20;h 8 34 92 30;p 36 46 28 68 12 88;d 62 46 74 64 90 86", "七": "h 8 46 92 34;g 42 8 44 72 54 84 82 80 88 64",
    "八": "p 38 22 32 54 8 84;n 54 14 66 46 94 82", "九": "p 40 8 36 50 8 90;g 14 38 64 30 62 72 72 86 92 82 94 66", "十": "h 6 44 94 39;s 50 6 50 95",
    "太": "h 8 36 92 31;p 50 6 46 44 8 90;n 48 42 64 68 95 88;d 46 72 56 86", "郎": "d 28 2 38 12;z 14 18 46 16 45 50;h 16 33 44 32;h 16 50 44 48;s 14 18 15 86;t 15 86 42 70;d 34 60 48 78;z 60 14 90 12 72 44 90 62 66 72;s 62 14 62 97",
    "次": "d 8 22 20 34;t 6 74 28 52;p 50 6 44 26 32 42;z 48 26 92 22 82 40;p 64 36 60 62 28 92;n 64 54 76 74 96 90", "助": "s 12 14 12 78;z 12 14 40 12 40 74;h 14 34 38 33;h 14 53 38 52;t 4 84 48 70;z 50 34 92 30 86 84 74 80;p 68 8 66 52 44 92",
    "吉": "h 10 20 90 16;s 50 3 50 42;h 22 44 78 41;s 24 58 28 94;z 24 58 76 55 72 92;h 28 88 72 86", "平": "h 14 14 86 11;d 28 26 36 40;p 72 22 64 40;h 4 54 96 50;s 50 14 50 97",
    "作": "p 30 4 22 34 4 56;s 20 36 20 96;p 54 6 48 24 36 42;h 48 26 96 22;s 62 26 62 96;h 63 48 90 45;h 63 70 90 67", "松": "h 4 32 44 29;s 25 4 25 96;p 24 34 18 54 4 70;d 28 42 42 58;p 66 10 60 34 46 52;n 72 8 82 32 97 48;p 70 50 62 70 48 86;t 48 88 88 78;d 76 64 92 88",
    "又": "z 14 20 80 14 62 54 10 92;n 26 32 56 66 96 90", "小": "s 50 5 50 86;t 50 88 36 76;p 26 34 18 54 6 70;d 72 32 94 62", "久": "p 38 5 30 28 10 48;z 34 22 70 18 52 56 10 94;n 46 50 66 74 96 92",
    "市": "d 46 2 56 13;h 8 22 92 18;s 22 36 22 82;z 22 36 80 33 78 80 68 76;s 50 20 50 97", "兵": "p 60 4 44 12 24 17;s 24 16 24 60;h 26 36 78 33;s 62 36 62 60;h 3 62 97 58;p 36 68 28 82 8 95;d 62 68 76 80 92 94",
    "右": "h 8 26 92 22;p 48 4 38 46 4 84;s 36 52 38 94;z 36 52 84 49 80 92;h 38 88 82 86", "仁": "p 32 6 24 36 4 60;s 22 38 22 96;h 46 32 88 29;h 38 82 96 78",
    "甚": "h 6 20 94 16;s 28 4 28 58;s 70 3 70 58;h 30 33 68 31;h 30 46 68 44;h 3 60 97 56;s 16 62 18 94;h 18 94 92 91;p 42 64 38 74 28 84;d 58 66 74 82", "弥": "z 8 14 40 12 38 34;h 10 35 38 34;z 10 35 8 58 42 55 36 92 24 86;p 62 4 56 20 46 32;z 56 22 94 19 86 32;s 70 32 70 90;p 56 46 52 62 46 74;d 82 44 95 68",
    "清": "d 8 10 20 22;d 3 36 15 46;t 6 92 24 58;h 36 16 92 13;h 40 29 88 27;h 32 43 97 40;s 64 3 64 43;s 42 54 40 95;z 42 54 86 52 85 92 76 88;h 43 67 84 66;h 43 80 84 79",
    "源": "d 8 10 20 22;d 3 36 15 46;t 6 92 24 58;h 32 11 96 8;p 36 11 36 50 24 92;p 66 15 58 26;s 48 30 49 58;z 48 30 84 28 82 56;h 50 43 82 42;h 50 57 82 56;s 66 58 66 90;p 52 66 46 78 40 88;d 78 64 92 84",
    "長": "s 28 6 28 54;h 28 8 80 5;h 30 22 74 20;h 30 37 74 35;h 4 54 96 50;s 30 54 30 90;t 30 91 52 76;p 74 58 60 70;n 46 56 66 78 96 92", "佐": "p 28 4 20 34 3 56;s 18 36 18 96;h 36 24 96 20;p 62 4 54 44 30 88;h 52 52 92 49;s 70 52 70 88;h 40 90 97 87",
    "留": "p 40 3 26 10 14 14;s 14 14 16 42;t 16 43 42 32;d 34 22 45 36;z 52 10 90 8 84 42 74 38;p 68 10 64 28 50 44;s 18 54 20 95;z 18 54 82 51 80 93;h 22 72 80 70;s 50 54 50 92;h 20 92 80 90", "吾": "h 12 10 88 7;s 48 9 40 48;z 22 28 74 25 70 48;h 3 50 97 47;s 24 62 28 96;z 24 62 76 59 72 94;h 28 90 72 88",
    "彦": "d 46 1 55 11;h 14 17 86 14;p 66 18 46 30 26 36;d 32 20 62 35;h 18 41 88 38;p 18 41 18 66 4 95;p 66 45 52 55 34 61;p 74 58 56 70 34 78;p 82 72 58 88 28 98", "石": "h 8 14 92 11;p 44 13 34 44 4 78;s 32 48 34 94;z 32 48 84 45 80 92;h 34 88 82 86",
    "千": "p 76 7 52 16 20 20;h 5 48 95 43;s 50 18 50 97", "金": "p 48 3 32 26 4 42;n 50 5 68 24 97 38;h 28 42 72 40;h 16 60 84 57;s 50 42 50 92;d 26 68 34 80;p 74 66 66 80;h 6 94 94 91", "木": "h 6 34 94 30;s 50 5 50 97;p 48 34 34 58 6 78;n 52 34 68 56 96 76",
    "辰": "h 16 8 88 5;p 18 8 18 52 4 94;h 30 24 80 22;h 24 42 96 39;s 34 44 34 88;t 34 90 54 74;p 74 52 60 64;n 48 44 66 74 96 94", "喜": "h 14 12 86 9;s 50 2 50 26;h 24 28 76 25;s 30 36 32 50;z 30 36 70 34 68 48;h 32 50 68 49;d 36 54 40 62;p 64 53 58 62;h 6 66 94 63;s 28 74 30 98;z 28 74 74 72 70 96;h 30 94 70 93",
    "茂": "h 8 15 92 12;s 33 3 34 27;s 68 3 66 26;h 18 40 92 36;p 20 40 19 66 4 96;g 50 25 56 52 70 78 90 95 95 79;p 82 48 66 72 40 92;d 70 21 84 31",
    "栗": "h 8 9 92 6;s 16 20 20 48;z 16 20 84 17 80 46;s 38 8 38 46;s 62 8 62 45;h 20 47 80 45;h 6 64 94 61;s 50 48 50 98;p 48 64 34 80 8 95;n 52 64 68 80 94 93",
    "子": "z 20 12 78 9 54 34;g 52 34 55 60 50 91 34 82;h 4 53 96 48", "乙": "g 14 18 76 14 44 48 16 80 26 92 84 90 92 68",
    "百": "h 8 12 92 9;p 52 12 46 24 36 32;s 22 34 24 95;z 22 34 80 31 77 94;h 26 62 74 60;h 26 90 74 88",
    "零": "h 22 6 78 4;s 10 16 7 30;z 10 16 90 14 84 28;s 50 5 50 44;d 28 22 38 26;d 26 34 37 38;d 62 22 73 26;d 61 33 73 37;p 50 45 30 58 6 69;n 50 46 70 58 96 67;h 36 64 62 62;z 28 76 72 74 56 88;d 44 86 60 98",
    "六": "d 46 4 56 20;h 8 34 92 30;p 36 46 28 68 12 88;d 62 46 74 64 90 86", "丑": "z 20 16 76 12 66 88;h 24 48 70 45;s 42 14 34 88;h 4 90 96 87", "寅": "d 46 1 54 10;s 12 16 9 28;z 12 16 90 13 82 26;h 26 27 74 25;s 28 36 30 72;z 28 36 74 34 72 70;h 30 53 72 52;h 29 71 72 70;s 50 26 50 71;p 34 76 24 87 8 96;d 62 75 78 84 94 96",
}
PRESS = {"h": (.075, .052, .048, .056, .085), "s": (.088, .070, .064, .064, .056), "p": (.090, .076, .062, .040, .010), "n": (.026, .050, .076, .110, .020), "d": (.030, .076, .104, .084), "t": (.092, .064, .036, .008), "z": (.072, .056, .076, .070, .034), "g": (.080, .064, .068, .074, .012)}


def strokes_of(sign):
    """The strokes of a character: (points in the unit square, y down; widths along them)."""
    out = []
    for item in STROKES[sign].split(";"):
        kind, *numbers = item.split()
        P = np.array(numbers, float).reshape(-1, 2) / 100
        if kind in "zg":                                # a corner stays a corner
            Q = [P[0]]
            for p, q in zip(P, P[1:]):
                Q += [p + (q - p) * f for f in (0.25, 0.5, 0.75, 0.93)] + [q]
            P = np.array(Q)
            P[1:-1] += 0.12 * (np.roll(P, 1, 0) + np.roll(P, -1, 0) - 2 * P)[1:-1]
        else:
            if len(P) == 2:                             # no hand draws a ruled line
                d = P[1] - P[0]
                P = np.array([P[0], P[0] + d * 0.5 + np.array([-d[1], d[0]]) * (0.018 if kind == "h" else -0.012), P[1]])
            P = catmull(P, 5)
        s = np.r_[0, np.cumsum(np.linalg.norm(np.diff(P, axis=0), axis=1))]
        out.append((P, np.interp(s / s[-1], np.linspace(0, 1, len(PRESS[kind])), PRESS[kind])))
    return out


# Plain given names of that time put together from the same signs. No family names, nobody from history: what everybody knows from there (Yasuke, Yoichi, the brothers Soga, Matabei ...)
# stands in NEVER, with names that sound like something else today. LIVING are the men of the story who still stand, or stand again, in chapter 4.
LIVING = ("弥平", "三郎太", "松吉", "長七", "源吉", "佐平", "留吉", "小吾", "孫七", "左吉", "嘉平", "与市", "勘太", "兵六", "吾作", "文次", "仁助", "清次", "又四郎", "作兵", "新八", "藤吉")
FIRST = ("弥", "源", "佐", "松", "又", "清", "仁", "甚", "長", "久", "石", "作", "吉", "千", "彦", "喜", "辰", "寅", "金", "留", "市", "木")
LAST = ("平", "助", "吉", "次", "七", "八", "六", "作", "太", "松", "三", "五郎", "三郎", "四郎", "十郎", "兵")
NEVER = set(("弥助 弥太 弥太郎 弥七 弥五郎 源五郎 源四郎 源三郎 源平 源三 源兵 又八 又兵 又五郎 松平 松松 松三 松七 清三 清八 清兵 清十郎 甚五郎 甚助 仁吉 長兵 作作 佐吉 佐助 佐七 吉平 吉吉 吉次 吉太 吉兵 久作 久四郎 "
             "市三郎 市平 市七 市六 市八 石兵 千吉 千八 千次 千七 千六 千兵 千五郎 千三 千四郎 千三郎 千十郎 彦五郎 喜三郎 辰五郎 寅次 金平 金太 金次 金吉 金兵 金四郎 金三郎 木市 木兵 木七 木六 木八 木次 留作 石松 市松 甚六 彦三郎 又七 又六 清七 久兵").split()) | set(LIVING)


def names(count, key):
    """That many names, each once."""
    g = rng("red", "names", key)
    many = [f + l for f in FIRST for l in LAST if f + l not in NEVER]
    many += ["%s郎" % n for n in ("太", "次", "三", "六", "七")] + ["小七", "小吉", "小太", "小次", "太七", "次平", "七助", "六助", "八助", "五平", "六兵", "七兵", "右平", "右次", "又右", "太平次", "小源太", "小弥太", "又小次"]
    return [many[k] for k in g.permutation(len(many))][:count]


def written(a, text, place, at, size, mat, key, kind="sewn", side=1, bold=1.0, sewn=1.0, gap=1.10, tone=0.55, back=False):
    """A name from above to below as something that lies on cloth or wood: threads that stand up a little ("sewn"), or ink and chalk ("flat"). place(u, v, lift) -> points, u to the
    right and v upwards in metres; at: the middle of its first character; sewn: share of its strokes that are there. Its faces look to where place() lifts them."""
    g = rng(a.name, "written", key)
    todo = [(k, P, W) for k, sign in enumerate(text) for P, W in strokes_of(sign)]
    count = len(todo) * sewn
    across = np.array([-1.0, -0.62, 0.0, 0.62, 1.0]) if kind == "sewn" else np.array([-1.0, 1.0])
    up = np.array([-0.2, 0.75, 1.0, 0.75, -0.2]) * 0.0016 * size / 0.12 if kind == "sewn" else np.zeros(2)
    for number, (k, P, W) in enumerate(todo):
        if number >= count:
            break
        if number + 1 > count:                          # the stroke that the needle is still in
            m = max(2, int(len(P) * (count - number)))
            P, W = P[:m], W[:m]
        P = P + g.normal(0, 0.006, 2)
        d = unit(np.gradient(P, axis=0))
        side_way = np.stack([-d[:, 1], d[:, 0]], -1)
        Q = P[:, None] + side_way[:, None] * (across[None, :, None] * W[:, None, None] * 0.5 * bold)
        u, v = at[0] + (Q[..., 0] - 0.5) * size, at[1] - (Q[..., 1] - 0.5) * size - k * size * gap
        R = place(u, v, (np.broadcast_to(up, u.shape) + 0.00012 * (number % 5)) * side)      # no two strokes lie in one plane
        n, m = R.shape[:2]
        run = np.r_[0, np.cumsum(np.linalg.norm(np.diff(P, axis=0), axis=1))] * size
        uv = np.stack(np.broadcast_arrays(across[None] * 0.5 + g.random(), run[:, None] / 0.028 + g.random()), -1)      # the twist of the rope is that of the thread
        ribbon(a, R, mat, np.clip(tone + g.uniform(-.10, .10) + 0.05 * noise(np.stack([u, v, 0 * u], -1), 40.0, 3), 0.03, 1), flip=side > 0, uv=uv)


# The sheets of cloth ------------------------------------------------------------------------------------------------------------------------------------
class Sheet:
    """Cloth sewn together from four widths of 0.40 m, 640 points to the metre: how much dye it has, how high it stands, what lies in its folds. Row 0 is the lower edge."""
    metre = 640

    def __init__(self, seed):
        n, m = int(HIGH * self.metre), int(WIDE * self.metre)
        self.g, self.shape = np.random.default_rng(seed), (n, m)
        self.z, self.x = np.meshgrid((np.arange(n) + 0.5) / self.metre, (np.arange(m) + 0.5) / self.metre, indexing="ij")
        self.dye = np.full(self.shape, 0.86)            # 1 is new madder, 0.5 the brick it fades to, 0 cloth that was never dyed
        self.brown = np.zeros(self.shape)               # rain, smoke and hands
        self.high = np.zeros(self.shape)                # metres
        self.hollow = np.ones(self.shape)
        self.light = np.ones(self.shape)
        self.thread = np.zeros(self.shape)              # sewing thread, undyed
        self.mud = np.zeros(self.shape)

    def noise(self, seed, low, high, power):
        """Without a seam from edge to edge; waves per 3.2 m."""
        f = field(self.shape[0], seed, low, high, power)
        return f[:, :self.shape[1]] if seed % 2 else f[:, self.shape[1]:]

    def crumple(self, many, seed):
        """0 to 1, highest on the borders between the cells that lie nearest to so many points thrown at random."""
        g = np.random.default_rng(seed)
        P = g.uniform(-0.1, 1.1, (many, 2)) * [WIDE, HIGH]
        x, z = self.x[::2, ::2] + 0.02 * self.noise(seed + 200, 1, 14, 1.0)[::2, ::2], self.z[::2, ::2] + 0.02 * self.noise(seed + 210, 1, 14, 1.0)[::2, ::2]
        first, second = np.full(x.shape, 9.0), np.full(x.shape, 9.0)
        for px, pz in P:
            far = np.hypot(x - px, (z - pz) * 0.75)
            second = np.minimum(second, np.maximum(far, first))
            first = np.minimum(first, far)
        edge = np.exp(-(second - first) / (0.16 * math.sqrt(WIDE * HIGH / many)))
        edge = np.repeat(np.repeat(edge, 2, 0), 2, 1)
        return (edge + np.roll(edge, 1, 0) + np.roll(edge, 1, 1) + np.roll(edge, (1, 1), (0, 1))) / 4

    def window(self, x, z, rx, rz):
        n, m = self.shape
        return slice(max(0, int((z - rz) * self.metre)), min(n, int((z + rz) * self.metre) + 1)), slice(max(0, int((x - rx) * self.metre)), min(m, int((x + rx) * self.metre) + 1))

    def line(self, p, q, width, on, amount=1.0):
        """max() of a straight thread into the field `on`."""
        p, q = np.asarray(p, float), np.asarray(q, float)
        c, r = (p + q) / 2, np.abs(p - q) / 2 + width + 0.004
        w = self.window(*c, *r)
        x, z, d = self.x[w], self.z[w], q - p
        if not x.size:
            return
        t = np.clip(((x - p[0]) * d[0] + (z - p[1]) * d[1]) / max(float(d @ d), 1e-12), 0, 1)
        far = np.hypot(x - p[0] - t * d[0], z - p[1] - t * d[1])
        on[w] = np.maximum(on[w], amount * np.clip((width / 2 - far) * self.metre + 0.5, 0, 1))

    def stitches(self, p, q, key, step=0.013, share=0.55, width=0.0024, wander=0.0012):
        """A running stitch: the thread shows, dives, shows."""
        g, p, q = rng("red", "stitch", key), np.asarray(p, float), np.asarray(q, float)
        l = float(np.linalg.norm(q - p))
        d, k = (q - p) / l, 0.004
        off = np.array([-d[1], d[0]])
        while k < l - 0.004:
            e = min(k + step * share * g.uniform(0.8, 1.2), l)
            w = off * g.normal(0, wander, 1)
            self.line(p + d * k + w, p + d * e + w, width, self.thread, g.uniform(0.75, 1.0))
            c = p + d * (k + e) / 2
            s = self.window(*c, 0.010, 0.010)
            self.high[s] -= 0.0007 * np.exp(-((self.x[s] - c[0]) ** 2 + (self.z[s] - c[1]) ** 2) / 0.005 ** 2)
            k = e + step * (1 - share) * g.uniform(0.8, 1.2)

    def cloth(self, seams=(0.4, 0.8, 1.2)):
        """The dye as it took and as it went: every width from another vat, streaks, clouds, folds of storage bleached on their edge."""
        g, own = self.g, self.noise
        for k in range(4):
            part = (self.x >= 0.4 * k) & (self.x < 0.4 * (k + 1))
            self.dye[part] += g.uniform(-.10, .06)
            self.brown[part] += g.uniform(0, .16)
            self.light[part] *= g.uniform(0.93, 1.05)
        streak = field(self.shape[0], 11, 4, 90, 1.0)[0]
        way = (np.arange(self.shape[1])[None] + 22 * own(12, 1, 8, 1.4)).astype(int) % self.shape[0]
        self.dye += 0.030 * streak[way] + 0.045 * own(13, 1, 9, 1.0) + 0.020 * own(14, 9, 120, 1.0)
        slub = 0.55 * np.repeat(field(self.shape[0], 15, 20, 700, 0.4)[:1], self.shape[0], 0)[:, :self.shape[1]] + 0.55 * np.repeat(field(self.shape[0], 16, 20, 700, 0.4)[:, :1], self.shape[1], 1)
        self.light *= 1 + 0.030 * slub * (0.7 + 0.3 * own(17, 2, 40, 1.0))          # threads that are thicker than others
        self.high += 0.00006 * slub
        fade = smoothstep(-0.4, 1.9, own(18, 1, 5, 1.2) + 0.35 * own(19, 5, 60, 1.2))
        self.dye -= 0.26 * fade                                                      # where the sun stood on it
        self.brown += 0.30 * smoothstep(0.2, 2.2, own(20, 1, 7, 1.2) + 0.25 * own(21, 8, 90, 1.0))
        for z in (0.41, 0.80, 1.22, 1.60, 2.03, 2.41, 2.79):                         # it lay folded in a chest
            c = z + 0.004 * own(22, 2, 12, 1.0)
            edge = np.exp(-((self.z - c) / 0.0035) ** 2) * np.clip(0.55 + 0.4 * own(23, 3, 60, 1.0), 0, 1)
            self.dye -= 0.16 * edge
            self.high += 0.0009 * np.exp(-((self.z - c) / 0.007) ** 2)
        for k, (many, deep) in enumerate(((70, 0.0032), (190, 0.0017), (620, 0.0007))):    # crumpled when it was wet: flat bits between sharp straight ridges
            self.high += deep * self.crumple(many, 30 + k) * smoothstep(-1.0, 1.4, own(40 + k, 1, 9, 1.0))
        self.high += 0.0016 * own(50, 2, 22, 1.5)
        for k in range(4):                                                           # water that dried in rings
            x, z, r = g.uniform(0.1, 1.5), g.uniform(0.5, 3.0), g.uniform(0.07, 0.20)
            w = self.window(x, z, r * 1.7, r * 1.7)
            q = np.hypot(self.x[w] - x, (self.z[w] - z) * g.uniform(0.6, 0.9)) / r + 0.16 * own(24, 3, 50, 1.2)[w]
            self.brown[w] += 0.42 * np.exp(-((q - 1) / 0.035) ** 2) * smoothstep(1.06, 0.97, q) + 0.12 * smoothstep(1.0, 0.9, q)
            self.dye[w] -= 0.05 * smoothstep(1.0, 0.9, q)
        for s in seams:                                                              # two edges laid on each other and sewn
            c = s + 0.0015 * own(25, 1, 14, 0.8)
            self.high += 0.0011 * smoothstep(0.012, 0.008, np.abs(self.x - c + 0.010)) + 0.0010 * own(26, 30, 130, 0.5) * np.exp(-((self.x - c) / 0.026) ** 2)
            self.hollow *= 1 - 0.55 * np.exp(-((self.x - c) / 0.0024) ** 2)
            self.brown += 0.10 * np.exp(-((self.x - c) / 0.010) ** 2)
            self.stitches((s + 0.004, 0.0), (s + 0.004, HIGH), ("seam", s), 0.010, 0.5, 0.0020)
        for x in (0.0, WIDE):
            self.high += 0.0010 * smoothstep(0.014, 0.010, np.abs(self.x - x))
            if x:
                self.stitches((x - 0.012, 0.0), (x - 0.012, HIGH), ("edge", x), 0.012, 0.5, 0.0020)
            else:                                                                    # the weaver skips one stitch, always there: one long thread
                self.stitches((0.012, 0.0), (0.012, 0.478), ("edge", x), 0.012, 0.5, 0.0020)
                self.stitches((0.012, 0.522), (0.012, HIGH), ("edge", x, 2), 0.012, 0.5, 0.0020)
                self.line((0.012, 0.476), (0.0135, 0.524), 0.0022, self.thread, 0.95)
        for z in (0.0, HIGH):
            self.high += 0.0014 * smoothstep(0.036, 0.031, np.abs(self.z - z))
            self.stitches((0.0, abs(z - 0.032)), (WIDE, abs(z - 0.032)), ("hem", z), 0.012, 0.5, 0.0022)

    def mends(self, places, key):
        """Patches sewn on with rows of stitches, each of another cloth than what it covers. (x, z, wide, high, turn, dye, brown)"""
        for k, (x, z, w, h, turn, dye, brown) in enumerate(places):
            c, s = math.cos(turn), math.sin(turn)
            v = self.window(x, z, (w + h) * 0.75, (w + h) * 0.75)
            X, Z = self.x[v] - x, self.z[v] - z
            p, q = X * c + Z * s + 0.003 * noise(np.stack([X, Z, 0 * X + k], -1), 22.0, 3), Z * c - X * s + 0.003 * noise(np.stack([X, Z, 0 * X + k + 9], -1), 22.0, 3)
            far = np.maximum(np.abs(p) - w / 2, np.abs(q) - h / 2)
            on = np.clip(-far * self.metre + 0.5, 0, 1)
            weave = 0.03 * noise(np.stack([X, Z, 0 * X + 3 * k], -1), 9.0, 4) + 0.03 * noise(np.stack([X * 3, Z * 60, 0 * X], -1), 2.0, 6)
            self.dye[v] += (dye + weave - self.dye[v]) * on
            self.brown[v] += (brown - self.brown[v]) * on
            self.light[v] += (0.97 + weave - self.light[v]) * on
            self.high[v] += 0.0011 * smoothstep(0.0, -0.002, far) + 0.0006 * np.exp(-((far + 0.006) / 0.004) ** 2) + 0.0005 * noise(np.stack([X, Z, 0 * X + k], -1), 34.0, 5) * on
            self.hollow[v] *= 1 - 0.45 * np.exp(-((far - 0.0012) / 0.0020) ** 2)
            self.thread[v] *= 1 - on
            corner = lambda a, b: (x + a * c - b * s, z + a * s + b * c)
            rows = int(h / 0.020)
            for r in range(rows):
                b = -h / 2 + (r + 0.6) * h / (rows + 0.2)
                self.stitches(corner(-w / 2 + 0.006, b), corner(w / 2 - 0.006, b), (key, k, r), 0.012, 0.5, 0.0021)

    def darns(self, count):
        """Tears drawn together with a few threads across."""
        for k in range(count):
            g = rng("red", "darn", k, self.g.integers(1000))
            x, z, l, t = g.uniform(0.08, 1.52), g.uniform(0.25, 3.05), g.uniform(0.03, 0.09), g.uniform(-1.2, 1.2)
            d = np.array([math.sin(t), math.cos(t)])
            p, q = np.array([x, z]) - d * l / 2, np.array([x, z]) + d * l / 2
            dark = np.zeros(self.shape, np.float32)
            self.line(p, q, 0.0026, dark)
            self.hollow *= 1 - 0.6 * dark
            for e in np.arange(0.004, l, 0.006):
                c, o = p + d * e, np.array([-d[1], d[0]]) * g.uniform(0.006, 0.010)
                self.line(c - o, c + o + d * g.uniform(-.003, .003), 0.0019, self.thread, g.uniform(0.6, 0.95))

    def splash(self, height, amount):
        """Mud at the hem: soaked below, drops above."""
        g, fine, mid = self.g, self.noise(60, 24, 260, 1.0), self.noise(61, 4, 90, 1.2)
        up = self.z / (height * (1 + 0.35 * self.noise(62, 1, 9, 0.8)[:1])) + 0.16 * mid
        soak = smoothstep(1.15, 0.0, up)
        self.mud = np.maximum(self.mud, amount * smoothstep(0.55 - 0.6 * soak, 1.10 - 0.6 * soak, 0.5 + 0.12 * fine + 0.14 * mid) * soak ** 0.7)
        for _ in range(int(900 * amount)):
            h, r = height * (0.25 + 2.6 * g.random() ** 2.6), 0.0012 + 0.0050 * g.random() ** 3
            x, tall = g.uniform(0, WIDE), g.uniform(1.0, 2.4)
            w = self.window(x, h, r * 2, r * 2 * tall)
            q = np.hypot(self.x[w] - x, (self.z[w] - h) / tall) / r
            self.mud[w] = np.maximum(self.mud[w], smoothstep(1.25, 0.6, q + 0.15 * fine[w]) * g.uniform(0.3, 0.8) * amount)

    def finish(self, raw=False):
        """Colour, normals and ORM as pictures. raw: the same cloth before any dye, a little darker for its age."""
        dye, brown = np.clip(self.dye, 0.0, 1.0), np.clip(self.brown, 0, 1)
        new, faded, never = (np.log(np.array(c)) for c in ((0.128, 0.0142, 0.0092), (0.208, 0.060, 0.034), (0.420, 0.345, 0.235)))
        if raw:
            C = np.exp(never)[None, None] * (0.80 + 0.35 * (1 - dye))[..., None] * np.array([1, 1, 1.0])
            brown = brown * 0.8
        else:
            t = dye[..., None]
            C = np.exp(np.where(t > 0.5, faded + (new - faded) * (t * 2 - 1), never + (faded - never) * t * 2))
        rust = np.array([0.080, 0.036, 0.020]) if not raw else np.array([0.230, 0.150, 0.080])
        C = C + (rust - C) * (brown * 0.62)[..., None]
        linear = lambda c: np.where(c <= 0.04045, c / 12.92, ((c + 0.055) / 1.055) ** 2.4)
        coded = lambda c: np.where(c <= 0.0031308, c * 12.92, 1.055 * np.maximum(c, 1e-6) ** (1 / 2.4) - 0.055)
        tiled = lambda name: np.concatenate([np.tile(np.roll(photo("textures/%s.jpg" % name, 256), (int(rng("red", "tile", k).integers(256)), 0), (0, 1)), (8, 1, 1)) for k in range(4)], 1)
        weave = linear(tiled("T_Linen_D")).mean(-1, keepdims=True)
        C = C * np.clip(weave / weave.mean(), 0.5, 1.7) ** 0.9 * self.light[..., None] * (0.55 + 0.45 * self.hollow)[..., None]
        sewing = np.array([0.42, 0.33, 0.215]) if not raw else np.array([0.27, 0.20, 0.13])
        C = C + (sewing - C) * (0.85 * self.thread)[..., None]
        C = self.over(C) if hasattr(self, "over") else C
        dirt = np.array([0.092, 0.057, 0.034]) * (1 + 0.10 * self.noise(63, 10, 300, 0.8))[..., None]
        C = C + (dirt - C) * (np.clip(self.mud, 0, 1) * 0.86)[..., None]
        H = self.high + 0.0006 * self.thread + 0.0004 * self.mud
        dz, dx = np.gradient(H, 1 / self.metre)
        B = tiled("T_Linen_N") * 2 - 1
        B = np.stack([B[..., 0] / np.maximum(B[..., 2], 0.3) * 1.1 - dx, B[..., 1] / np.maximum(B[..., 2], 0.3) * 1.1 + dz, np.ones(self.shape)], -1)       # G points down, as DirectX has it
        B = B / np.linalg.norm(B, axis=-1, keepdims=True) * 0.5 + 0.5
        rough = np.clip(0.88 + 0.04 * self.noise(64, 5, 200, 0.8) + 0.08 * self.mud, 0.6, 1.0)
        if hasattr(self, "silk"):
            rough = rough - 0.30 * self.silk
        O = np.stack([np.clip(0.5 + 0.5 * self.hollow, 0, 1), rough, np.zeros(self.shape)], -1)
        return coded(np.clip(C, 0, 1)), B, O

    def sign(self, sign, x, z, size, colour, key, bold=1.0, wear=0.0):
        """One character in satin stitch, its middle at (x, z)."""
        g = rng("red", "sign", key)
        for P, W in strokes_of(sign):
            P = P + g.normal(0, 0.012, 2)
            C = np.stack([x + (P[:, 0] - 0.5) * size, z - (P[:, 1] - 0.5) * size], -1)
            W = np.maximum(W * size * bold, 0.0034) / 2
            shade, run = g.uniform(0.88, 1.12), 0.0
            for p, q, r0, r1 in zip(C, C[1:], W, W[1:]):
                d, l = q - p, float(np.linalg.norm(q - p))
                if l < 1e-6:
                    continue
                w = self.window(*((p + q) / 2), abs(d[0]) / 2 + 0.012, abs(d[1]) / 2 + 0.012)
                X, Z = self.x[w] - p[0], self.z[w] - p[1]
                t = np.clip((X * d[0] + Z * d[1]) / (l * l), 0, 1)
                half = r0 + (r1 - r0) * t
                off = np.hypot(X - t * d[0], Z - t * d[1])
                on = np.clip((half - off) * self.metre + 0.5, 0, 1)
                if not on.any():
                    continue
                silk = 1 + 0.16 * np.sin((run + t * l) * FULL / 0.0040 + 2 * off / half.max())
                lost = 1.0 if not wear else smoothstep(wear + 0.15, wear - 0.15, 0.5 + 0.5 * noise(np.stack([self.x[w], self.z[w], 0 * X + 5], -1), 70.0, 3))
                on = on * lost
                here = on > self.silk[w]
                self.paint[w] = np.where(here[..., None], colour * (shade * silk)[..., None], self.paint[w])
                self.silk[w] = np.maximum(self.silk[w], on)
                self.high[w] = np.where(here, np.maximum(self.high[w], self.under[w] + 0.0013 * np.sqrt(np.clip(1 - (off / half) ** 2, 0, 1)) * on), self.high[w])
                run += l


LAST_LINE, LAST_NAMES = (0, 0), 0.44                      # width and row of the line that is empty, and how much of the one before it is left for the last two names
THREADS = ((0.560, 0.490, 0.365), (0.610, 0.555, 0.440), (0.520, 0.430, 0.290), (0.430, 0.300, 0.115), (0.040, 0.048, 0.072), (0.050, 0.040, 0.036))


def cloth_sheets(folder):
    """T_RedCloth: the red as it is after some years in the field. T_RedRaw: the same cloth undyed. T_RedNames: the great banner, sewn by many hands."""
    s = Sheet(5)
    s.cloth()
    s.mends(((0.30, 0.92, 0.16, 0.11, 0.05, 0.62, 0.50), (1.28, 0.62, 0.11, 0.17, -0.08, 0.95, 0.15), (0.98, 1.72, 0.20, 0.14, 0.03, 0.42, 0.30), (0.17, 2.34, 0.12, 0.13, -0.10, 0.80, 0.70), (0.63, 2.86, 0.10, 0.08, 0.12, 0.16, 0.35), (1.45, 2.52, 0.13, 0.21, 0.02, 0.70, 0.10)), "cloth")
    s.darns(9)
    s.splash(0.30, 0.9)
    colour, bumps, packed = s.finish()
    write(folder / "T_RedCloth_D.jpg", colour, 86)
    write(folder / "T_RedCloth_N.jpg", bumps, 82)
    write(folder / "T_RedCloth_ORM.jpg", halved(packed), 82)
    write(folder / "T_RedRaw_D.jpg", halved(s.finish(raw=True)[0]), 86)

    s = Sheet(8)
    s.dye += 0.05
    s.cloth()
    s.mends(((1.33, 0.80, 0.10, 0.12, 0.04, 0.60, 0.40), (0.58, 0.40, 0.14, 0.10, -0.05, 0.90, 0.10), (0.24, 1.96, 0.09, 0.13, 0.06, 0.45, 0.25)), "names")
    s.darns(5)
    s.silk, s.paint, s.under = np.zeros(s.shape), np.zeros(s.shape + (3,)), s.high.copy()
    many, g, at = names(260, "banner"), rng("red", "rows"), 0
    for width in range(3, -1, -1):                            # from the right to the left, four rows on each width of the cloth
        for row in range(3, -1, -1):
            x, z = 0.4 * width + 0.062 + 0.092 * row, HIGH - 0.075 - g.uniform(0, 0.03)
            while at < len(many):
                name, size = many[at], 0.076 * g.uniform(0.84, 1.14)
                if z - size * 1.04 * len(name) < 0.085 + (9.0 if (width, row) == LAST_LINE else LAST_NAMES if (width, row) == (0, 1) else 0.0):
                    break
                hand = int(g.integers(0, 9))                  # nine women, each with her own thread and way
                own = rng("red", "hand", hand)
                colour = np.array(THREADS[int(own.integers(0, len(THREADS)))]) * g.uniform(0.88, 1.06)
                bold, lean, wear = own.uniform(0.85, 1.35), own.uniform(-.10, .10), g.choice([0.0, 0.0, 0.0, 0.62, 0.40])
                for k, sign in enumerate(name):
                    s.sign(sign, x + g.normal(0, 0.002) + lean * size * (k - 1) * 0.3, z - size / 2, size, colour, (name, k), bold, wear)
                    z -= size * 1.04
                z -= g.uniform(0.026, 0.050)
                at += 1
    print("names on the banner: %d" % at)
    s.over = lambda C: C + (s.paint - C) * s.silk[..., None]
    s.splash(0.16, 0.55)
    colour, bumps, packed = s.finish()
    write(folder / "T_RedNames_D.jpg", colour, 88)
    write(folder / "T_RedNames_N.jpg", bumps, 84)
    write(folder / "T_RedNames_ORM.jpg", halved(packed), 82)


def coat_sheet(folder):
    """The coat of a horse, 0.5 m: short hair that lies along +v, 3 mm from lock to lock, in whorls and streaks. Only light and shade, the colour comes from the material."""
    n = 1024
    side = np.arange(n)
    bend = np.round(9 * field(n, 90, 1, 5, 1.2)).astype(int)
    f = np.fft.fftfreq(n, 1 / n)
    fz, fx = np.meshgrid(f, f, indexing="ij")
    waves = np.exp(-((np.abs(fx) - 165) / 95) ** 2) * np.exp(-(fz / 30) ** 2) * (np.abs(fx) > 24) * np.exp(2j * math.pi * np.random.default_rng(91).random((n, n)))
    hair = np.real(np.fft.ifft2(waves))
    hair = (hair / hair.std())[side[:, None], (side[None] + bend) % n]
    clump = field(n, 92, 3, 40, 1.0)
    value = np.clip(0.74 + 0.034 * hair + 0.040 * clump + 0.05 * field(n, 93, 1, 4, 0.8), 0.2, 1)
    dz, dx = np.gradient(0.000028 * hair + 0.0003 * clump, 0.5 / n)          # flat: in a low sun deeper furrows look like carved wood
    B = np.stack([-dx, dz, np.ones((n, n))], -1)
    write(folder / "T_RedCoat_D.jpg", np.repeat(value[..., None], 3, 2), 80)
    write(folder / "T_RedCoat_N.jpg", B / np.linalg.norm(B, axis=-1, keepdims=True) * 0.5 + 0.5, 78)
    write(folder / "T_RedCoat_ORM.jpg", halved(np.stack([np.clip(0.93 + 0.05 * hair, 0, 1), np.clip(0.60 + 0.05 * hair + 0.05 * clump, 0, 1), np.zeros((n, n))], -1)), 78)


def halved(v):
    n, m = v.shape[:2]
    return v.reshape(n // 2, 2, m // 2, 2, 3).mean((1, 3))


def write(path, values, quality):
    import bpy
    n, m = values.shape[:2]
    out = np.ones((n, m, 4), np.float32)
    out[..., :3] = np.clip(values, 0, 1)
    image = bpy.data.images.new("out", m, n)
    image.colorspace_settings.name = "Non-Color"
    image.pixels.foreach_set(out.ravel())
    image.filepath_raw, image.file_format = str(path), "JPEG"
    image.save(quality=quality)
    bpy.data.images.remove(image)


# Banners ------------------------------------------------------------------------------------------------------------------------------------------------
# Documented: long narrow banners on a pole, held by loops along one side and along a rod at the top, from the middle of the 15th century on; older ones that hang from a rod alone; the
# standard of a commander far larger than those of his men; crests, single letters and prayers on them. Our guess, from the story: names of the dead, sewn on by the women of the
# camp. The sizes are guesses as well: no banner that size has come down to us from the 1570s with its pole.
TALL, SMALL = 4.20, 2.40                                  # how far the great banner and the small ones stand out of the ground
BAR = (0.0, -0.118, 3.965)                                # the rod of the great banner


def loops(a, at, r, mat, tone=0.45, wide=0.040, drop=0.045, way=(1, 0, 0)):
    """Tabs of cloth sewn to an edge that go round a bar of the radius r. at: points on the axis of the bar; way: along the bar."""
    way = unit(way)
    down = np.array([0, 0, -1.0]) if abs(way[2]) < 0.5 else np.array([1.0, 0, 0])
    out = np.cross(way, down)
    q = np.linspace(-0.45, math.pi + 0.45, 9)
    ring = np.concatenate([[[0.0, drop]], np.stack([(r + 0.003) * np.cos(q), -(r + 0.003) * np.sin(q)], -1), [[-0.001, drop]]])
    for k, p in enumerate(np.asarray(at, float)):
        P = np.stack([p + out * ring[:, :1] + down * ring[:, 1:] + way * s * wide / 2 for s in (-1, 1)])
        ribbon(a, P, mat, tone + 0.06 * (k % 3 - 1), uv=np.stack(np.meshgrid([0.3, 0.3 + wide / WIDE], np.linspace(0.5, 0.56, len(ring)), indexing="ij"), -1))


def last_names(a, P, size, horse=True, sewn=1.0, lift=0.0022, sides=(1,), mat="RedThreadLaid"):
    """The two names that were sewn on last, in the line before the empty one: the cook, and beside him the horse. No rain has washed their thread yet: it is the lightest on the cloth. On a cloth that
    hangs it lets as much light through as the cloth does (RedThread), or it would be black against the sun."""
    x, big = 0.4 * LAST_LINE[0] + 0.062 + 0.092, 0.080
    for side in sides:
        place = on_cloth(P, size, lift * side)
        written(a, "茂八", place, (x, LAST_NAMES + 0.030), big, mat, "cook", side=side, bold=1.40, sewn=sewn, gap=1.06, tone=0.62)
        if horse:
            written(a, "栗子", place, (x + 0.002, LAST_NAMES - 0.175), big, mat, "horse", side=side, bold=1.15, gap=1.06, tone=0.75)


def bare_pole(a):
    """A peeled cypress that stands 4.20 m out of the ground, 7 cm thick, with an arm for the rod."""
    x = BAR[2]
    log(a, (0, 0, -0.42), (0.012, 0, 4.09), 0.0355, 0.027, "RedPole", "pole", sides=(12, 7, 5), seg=0.36, bow=0.003, rough=0.0022, tone=0.5)
    lathe(a, [(0.008, -0.56), (0.030, -0.44), (0.0385, -0.37), (0.0385, -0.22), (0.0375, -0.21)], "IronForged", (0, 0, 0), (12, 7, 5), caps=(True, True), tone=0.4)      # shod for the ground
    lathe(a, [(0.027, 4.03), (0.032, 4.045), (0.032, 4.085), (0.023, 4.10), (0.035, 4.128), (0.039, 4.158), (0.030, 4.185), (0.009, 4.20)], "RedWoodDark", (0.012, 0, 0), (12, 7, 5), tone=0.25)
    timber(a, (0.011, 0.055, x + 0.056), (0.011, -0.150, x + 0.056), 0.030, 0.038, "RedWoodDark", "arm", bevel=0.005, wear=0.0015, seg=0.1, tone=0.4)      # the rod lies below its end
    lashing(a, (0.012, 0, x + 0.056), (0, 0, 1), 0.032, 5, 0.005, "lash", cross=(1, 0, 0))
    lashing(a, (0.011, BAR[1], x + 0.028), (1, 0, 0), 0.024, 4, 0.005, "hold")
    for k in range(5):                                     # twine where hands and a shoulder carry it
        lashing(a, (0.004, 0, 1.02 + 0.045 * k), (0, 0, 1), 0.0325, 4, 0.0045, ("grip", k))
    soil(a, 0.30, 0.75)
    a.ucx_beam((0, 0, 0), (0.007, 0, 2.3), 0.05)


def great_pole(a):
    """What stands there when the cloth has been taken down."""
    crisp(a, 40)
    bare_pole(a)
    x = BAR[2]
    for s, l in ((-1, 0.30), (1, 0.52)):                   # the ends of the cords that held the rod
        rope(a, [(0.012, -0.10, x + 0.075), (0.012 + s * 0.02, -0.135, x - 0.02), (0.012 + s * 0.034, -0.120, x - l)], 0.0045, ("end", s), mat="RedCord")


def great_banner(state):
    """Pole and cloth, 1.6 x 3.2 m, four widths. The cloth hangs in front of the pole (-Y); its lower edge is 0.70 m above the ground."""
    def make(a):
        crisp(a, 60)
        bare_pole(a)
        start = len(a.V)
        size, top = (WIDE, HIGH), -0.062
        n, m = 53, 105
        U, V = np.meshgrid(np.linspace(0, WIDE, n), np.linspace(0, HIGH, m), indexing="ij")
        turn = {"names": 0.0, "empty": 1.7, "black": 3.9}[state]
        P = np.stack([U - WIDE / 2, 0.03 * np.sin(V * 2 + turn) * (HIGH - V) / HIGH, top - (HIGH - V)], -1)
        g = rng(a.name)
        along = np.linspace(0, WIDE, 14)                    # the loops have slipped on the rod: here the cloth is tight, there it bulges
        ties = (along - WIDE / 2) * 0.955 + np.r_[0, g.uniform(-.014, .014, 12), 0]
        pins = [(u, HIGH, (x, 0.0, top + 0.004 * (-1) ** k)) for k, (u, x) in enumerate(zip(along, ties))]
        seat = g.uniform(0, 50)
        lean = {"names": (0.5, -1.5), "empty": (-0.6, -0.8), "black": (0.2, -1.0)}[state]

        def push(P, t):                                    # the breath of air it hangs in, never the same over its width
            q, r = P * [0.5, 0.0, 0.45] + [seat, 0, 0], P * [2.1, 0.0, 0.35] + [seat, 5, 0]
            return np.stack([0 * q[..., 0] + lean[0], lean[1] * (0.7 + 1.1 * noise(q, 1.0, 3)) + 2.4 * noise(r, 1.0, 4), 0 * q[..., 0]], -1) * smoothstep(0.0, 0.4, t)
        P = drape(P, size, pins, Fall(None, (rod_solid((0, -BAR[1], -4), (0, -BAR[1], 0.2), 0.050),), 0.3), (200, 110, 60), 0.10, 0.25, sewn_widths(size=size, key=a.name, tight=0.982, hem=0.985, uneven=0.016), push, 3)
        mat = {"names": "RedNames", "empty": "RedPlain", "black": "RedBlack"}[state]
        lay(a, P, size, mat, tone=0.5, key="cloth", clean=False)
        if state == "names":
            last_names(a, P, size, sides=(1, -1), mat="RedThread")
        culm(a, (-0.90, 0, 0), (0.90, 0, 0), 0.019, 0.017, "rod", sides=8, bow=0.002, tone=0.5)
        loops(a, [(x, 0, 0) for x in ties], 0.019, {"names": "RedDeep", "empty": "RedOld", "black": "RedBlack"}[state], 0.45, 0.05, 0.062)
        for s in (-1, 1):                                  # cords that keep the rod level
            rope(a, [(s * 0.78, 0.0, 0.019), (s * 0.42, 0.045, 0.085), (0.012 + s * 0.028, 0.115, 0.150)], 0.0045, ("sling", s), mat="RedCord")
            lashing(a, (s * 0.78, 0, 0), (1, 0, 0), 0.020, 3, 0.0045, ("knot", s))
        moved(a, start, None, BAR)
    return make


def great_down(a):
    """The great banner after its pole was cut: a stump of 0.40 m at the pivot, the rest lies towards +X, the cloth half on itself. Nobody stumbles over it."""
    crisp(a, 60)
    g = rng(a.name)
    log(a, (0, 0, -0.42), (0.008, 0, 0.38), 0.0355, 0.0345, "RedPole", "stump", sides=(12, 7, 5), seg=0.2, bow=0.0, rough=0.0022, tone=0.5, caps=(True, False))
    t = np.linspace(0, FULL, 12, endpoint=False)
    lip = np.stack([0.008 + 0.0345 * np.cos(t), 0.0345 * np.sin(t), 0.385 + 0.040 * np.sin(t + 0.6) + 0.045 * g.random(12)], -1)      # three blows went through it from one side
    heart = np.array([[0.014, 0.0, 0.350]])
    base = np.stack([0.008 + 0.0348 * np.cos(t), 0.0348 * np.sin(t), 0 * t + 0.365], -1)
    ribbon(a, np.stack([base, lip]), "RedWoodNew", 0.45, closed=True, flip=True)
    a.add(np.concatenate([heart, lip]), [(0, k + 1, (k + 1) % 12 + 1) for k in range(12)], np.random.default_rng(3).uniform(0.02, 0.10, (36, 2)), "RedWoodNew", tone=0.6)
    start, end = np.array([0.34, 0.12, 0.036]), np.array([4.06, 0.82, 0.028])
    log(a, start, end, 0.0345, 0.027, "RedPole", "pole", sides=(12, 7, 5), seg=0.40, bow=0.003, rough=0.0022, tone=0.5)
    d = unit(end - start)
    for k in range(9):
        q = g.uniform(0, FULL)
        blades(a, start + [[0.0, 0.02 * math.cos(q), 0.02 * math.sin(q)]], [[-1.0, 0.25 * math.cos(q), 0.25 * math.sin(q)]], g.uniform(0.05, 0.12), 0.010, "RedWoodNew", ("split", k), droop=0.0, tone=0.7)
    size, n, m = (WIDE, HIGH), 65, 129
    U, V = np.meshgrid(np.linspace(0, WIDE, n), np.linspace(0, HIGH, m), indexing="ij")
    side = np.array([-d[1], d[0], 0])
    ahead = unit(-d * 0.93 - side * 0.38)
    cross = np.cross([0, 0, 1.0], ahead)
    rod = np.array([end[0], end[1], 0.020]) + unit(d * [1, 1, 0]) * 0.09       # it lies on the ground, just beyond the end of the pole
    s, l = U - WIDE / 2, HIGH - V
    q = np.stack([U * 0.7 + 3, V * 0.6, 0 * U], -1)          # it came down in the wind: wide folds across, pushed together where the rod stopped, drawn out further off
    wave = 0.11 * np.sin(l * 4.4 + 2.4 * noise(q, 1.0, 3) + 1.5 * s) + 0.10 * noise(q, 1.8, 4)
    far = 0.62 * l + 0.10 * l * l / HIGH
    P = rod + ahead * (far + 0.05 * wave)[..., None] + cross * (-s * (0.90 - 0.10 * smoothstep(0.4, 2.6, l)) + (0.20 * noise(q, 0.8, 9) + 0.10 * np.sin(l * 3.4 + 0.6)) * smoothstep(0, 0.6, l) - 0.10 * l)[..., None]
    P = P + np.array([0, 0, 1.0]) * (0.20 + wave * smoothstep(0, 0.4, l))[..., None]
    ties = np.array([-0.70, -0.60, -0.55, -0.36, -0.22, -0.13, 0.08, 0.17, 0.33, 0.42, 0.60, 0.66, 0.74])                    # the loops have slid together
    pins = [(u, HIGH, rod - cross * x + ahead * 0.022 + [0, 0, 0.004]) for u, x in zip(np.linspace(0, WIDE, 13), ties)]

    def field_(x, y):                                      # clods, grass and what else lies under it
        k = np.stack([x, y, 0 * x], -1)
        return 0.012 + 0.030 * smoothstep(0.05, 0.75, noise(k @ np.array([[0.8, -0.6, 0], [0.45, 0.6, 0], [0, 0, 1]]), 3.2, 12)) + 0.006 * (1 + noise(k, 9.0, 13))
    P = drape(P, size, pins, Fall(field_, (rod_solid(start, end, 0.041),), 0.90), (60, 50, 40), 0.16, 0.35, sewn_widths(size=size, key=a.name, tight=0.970, hem=0.965, uneven=0.020), None, 3)
    for _ in range(3):                                     # the crests of the folds are round, not saw teeth
        P[1:-1] = 0.5 * P[1:-1] + 0.25 * (P[:-2] + P[2:])
        P[:, 1:-1] = 0.5 * P[:, 1:-1] + 0.25 * (P[:, :-2] + P[:, 2:])
    P = Fall(field_, (rod_solid(start, end, 0.041),), 0)(P, P)
    lift = np.zeros((n, m))
    for corner, way, reach, r in (((WIDE, 0.0), (-0.80, 0.60), 0.46, 0.030), ((0.0, 0.0), (0.45, 0.89), 0.20, 0.022)):         # two corners were blown over: the cloth lies double there
        way = unit(np.array(way))
        over = reach - ((U - corner[0]) * way[0] + (V - corner[1]) * way[1]) + 0.03 * noise(q, 2.0, 21)
        i, j = np.unravel_index(np.argmin(np.abs(over - 0.02) + 9 * ((U - corner[0]) ** 2 + (V - corner[1]) ** 2 > 0.6 ** 2)), over.shape)
        J = np.stack([(P[min(i + 2, n - 1), j] - P[max(i - 2, 0), j]), (P[i, min(j + 2, m - 1)] - P[i, max(j - 2, 0)])])
        inward = unit((J * way[:, None]).sum(0) * [1, 1, 0])
        fold = np.maximum(over, 0)
        turn = np.minimum(fold / r, math.pi)
        ahead_ = np.where(fold < math.pi * r, r * np.sin(turn), -(fold - math.pi * r))
        Q = P + inward * (fold - ahead_)[..., None]
        lying = P[over <= 0]
        beneath = np.array([lying[np.argsort(((lying[:, :2] - c) ** 2).sum(1))[:6], 2].max() for c in Q[over > 0][:, :2]])
        z = Q[..., 2].copy()
        z[over > 0] = np.where(turn[over > 0] < math.pi * 0.5, P[over > 0][:, 2], np.maximum(beneath, 0.012)) + r * (1 - np.cos(turn[over > 0])) * 0.55
        P = np.stack([Q[..., 0], Q[..., 1], z], -1)
        lift = np.maximum(lift, smoothstep(0.02, 0.10, over))
    g2 = rng(a.name, "edge")
    seats = g2.uniform(0, 50, 2)
    frayed = lambda u: 0.022 + 0.020 * noise(np.stack([u * 3.0, 0 * u + seats[0], 0 * u], -1), 1.0, 5) + 0.012 * noise(np.stack([u * 21, 0 * u + seats[1], 0 * u], -1), 1.0, 6)
    lay(a, P, size, "RedLaid", tone=0.46, key="cloth", flip=True, cut=frayed)
    q = np.stack([U * 1.0, V * 1.0, 0 * U + 7], -1)          # mud where it was trodden on, where its hem was dragged and where a hollow lies in the wet; not all over
    patch = smoothstep(0.10, 0.42, fbm(q, 2.1, 5, 4) + 0.06 * noise(q, 14.0, 6))
    hem = smoothstep(0.24, 0.02, V + 0.30 * noise(q, 3.0, 8) + 0.06 * noise(q, 15.0, 10)) + 0.6 * smoothstep(0.07, 0.0, np.minimum(U, WIDE - U) + 0.12 * noise(q, 4.0, 9))
    a.mask[-1][:, 0] = np.clip(0.50 * patch * (1 - 0.7 * smoothstep(0.03, 0.09, P[..., 2])) + 0.45 * hem, 0, 0.58).reshape(-1) * (1 - 0.5 * lift.reshape(-1))
    last_names(a, P, size, sides=(-1,), lift=0.0016)
    culm(a, rod - cross * 0.90, rod + cross * 0.90, 0.019, 0.017, "rod", bow=0.002)
    loops(a, [rod - cross * x for x in ties], 0.019, "RedDeep", 0.42, 0.05, 0.004, way=cross)
    soil(a, 0.10, 0.6)


def spread(a):
    """The banner as it lies in the tent where the women sit round it: 3.0 x 1.6 m on straw mats, its top to -X and already rolled together, because that end is done. At the corner at
    (1.35, 0.62) the cook's name is half sewn. The place for the horse is still empty."""
    crisp(a, 60)
    g = rng(a.name)
    for k in range(4):                                     # mats, edge to edge, none quite straight
        X, Y = np.meshgrid(np.linspace(-0.46, 0.46, 13), np.linspace(-0.98, 0.98, 25), indexing="ij")
        q = np.stack([X + 2 * k, Y, 0 * X], -1)
        out = np.maximum(np.abs(X) / 0.46, np.abs(Y) / 0.98)
        turn, at = g.normal(0, 0.012), np.array([-1.36 + 0.915 * k, g.uniform(-.03, .03), 0.0])
        ribbon(a, np.stack([X, Y, (0.013 + 0.004 * fbm(q, 2.2, 2, 3)) * smoothstep(1.0, 0.97, out) + 0.002], -1) @ turned(turn).T + at, "RedStraw", np.clip(0.42 + 0.22 * fbm(q, 2.6, 3, 5) + 0.03 * (k % 2), 0, 1), uv=np.stack([X, Y], -1) / 0.80 + 0.21 * k)
    size, n, m = (WIDE, HIGH), 65, 129
    U, V = np.meshgrid(np.linspace(0, WIDE, n), np.linspace(0, HIGH, m), indexing="ij")
    done = smoothstep(1.9, 3.2, V)                         # the end that is done was pushed together
    q = np.stack([U * 0.8 + 7, V * 0.8, 0 * U], -1)
    x = 1.50 - V + 0.62 * done * (V - 1.9) / 1.3
    wave = 0.16 * np.sin(V * 15 + 1.6 * noise(q, 1.0, 3) + 0.8 * U) * done + 0.050 * np.abs(noise(q, 1.9, 4)) + 0.030 * np.abs(noise(q, 4.4, 6))
    P = np.stack([x, 0.80 - U * (1 - 0.018 * np.sin(V * 2.1)) + 0.03 * noise(q, 0.9, 8), 0.030 + np.maximum(wave, 0) + 0.10 * done], -1)
    P = drape(P, size, (), Fall(0.020, (), 0.97), (45, 40, 40), 0.018, 0.25, sewn_widths(size=size, key=a.name, uneven=0.022), None, 3)
    lay(a, P, size, "RedLaid", tone=0.52, key="cloth", clean=False, flip=True)
    N = np.cross(np.gradient(P, axis=0), np.gradient(P, axis=1))
    up = 1 if N[..., 2].mean() > 0 else -1
    last_names(a, P, size, horse=False, sewn=0.80, sides=(up,), lift=0.0012)
    place = on_cloth(P, size, 0.0010 * up)
    written(a, "八", place, (0.154, LAST_NAMES + 0.030 - 0.080 * 1.06), 0.080, "RedChalk", "drawn", side=up, kind="flat", bold=0.42)
    stuck = place(np.array([0.150]), np.array([LAST_NAMES - 0.055]))[0]          # the needle stands where she left off
    tube(a, [stuck + [0.002, 0, -0.008], stuck + [0.012, 0.010, 0.030]], 0.0011, "SteelBlade", "needle", 4)
    rope(a, [stuck + [0.012, 0.010, 0.029], stuck + [0.05, 0.05, 0.014], stuck + [0.05, 0.12, 0.006], stuck + [0.10, 0.20, 0.012], stuck + [0.05, 0.27, 0.004]], 0.0013, "loose", mat="RedSewingRaw")
    for k, (u, v) in enumerate(((0.07, 0.10), (1.50, 0.09), (1.49, 1.42), (0.10, 1.60))):      # stones that hold it
        c = place(np.array([u]), np.array([v]))[0]
        rock(a, c + [0, 0, 0.0105], (0.052, 0.040, 0.026), "RedStone", ("weight", k), (2, 2, 1), cuts=2, rough=0.08, rot=g.uniform(0, 3), tone=g.uniform(0.3, 0.7))
    spool(a, (1.30, 0.905, 0.016), "s1", "RedSewingRaw", 0.4)
    spool(a, (1.16, 0.930, 0.016), "s2", "RedSewing", 1.3, up=False)
    snips(a, (1.02, 0.900, 0.016), 0.5)
    folded(a, (0.10, -0.955, 0.012), (0.30, 0.20), 4, "RedWorn", "spare", 0.1, 0.45)


def small_banner(kind):
    """A banner on bamboo as every file carries one, 2.40 m out of the ground. Pivot at the foot of the bamboo. A: four lines of names, so long that a corner lies on the ground; the one of the
    front camp. B: old, a corner torn off, mended, one name. C: its rod is broken, it hangs on the pole alone, and no name was sewn on it yet. D: one name, the last sign of which
    Sakichi can read. E and F: other names, shorter, for a hillside where A must not stand beside itself."""
    wide, high, mat, text = {"A": (0.40, 2.40, "RedNames", ""), "B": (0.36, 1.45, "RedBrown", "甚太"), "C": (0.38, 1.60, "RedPale", ""), "D": (0.38, 1.62, "RedCloth", "乙吉"), "E": (0.40, 1.92, "RedNames", ""), "F": (0.40, 1.56, "RedNames", "")}[kind]
    tall = SMALL

    def make(a):
        crisp(a, 60)
        g = rng(a.name)
        size, top = (wide, high), tall - 0.075
        lean = np.array([{"A": 0.02, "B": -0.05, "C": 0.03, "D": -0.02, "E": -0.04, "F": 0.05}[kind], 0.02, 0])
        culm(a, lean * (-0.30 / tall) + [0, 0, -0.30], lean + [0, 0, tall], 0.0145, 0.0095, "pole", sides=7, bow=0.003, tone=0.55)
        rings = a.V[0].reshape(-1, 7, 3).mean(1)            # its axis, bent as it has grown
        rings = rings - np.array([np.interp(0.0, rings[:, 2], rings[:, 0]), np.interp(0.0, rings[:, 2], rings[:, 1]), 0]) * [1, 1, 0]
        a.V[0] = (a.V[0].reshape(-1, 7, 3) + (rings - a.V[0].reshape(-1, 7, 3).mean(1))[:, None]).reshape(-1, 3)
        at = lambda z: np.stack([np.interp(np.maximum(z, 0), rings[:, 2], rings[:, 0]), np.interp(np.maximum(z, 0), rings[:, 2], rings[:, 1]), 0 * np.asarray(z, float)], -1)
        tab = {"RedNames": "RedDeep"}.get(mat, mat)         # cut from another end of the cloth, not from the names
        n, m = 17, 81 if kind == "A" else 57
        U, V = np.meshgrid(np.linspace(0, wide, n), np.linspace(0, high, m), indexing="ij")
        z = top - high + V
        P = np.stack([0.030 + U * (0.98 if kind != "C" else 0.55), 0.03 * np.sin(V * 3) * U / wide - 0.10 * smoothstep(0.12, -0.1, z), np.maximum(z, 0.014)], -1) + at(z)
        side = np.linspace(0.38 if kind == "A" else 0, high, 7)
        pins = [(0.0, v, at(top - high + v) + [0.028, 0, top - high + v]) for v in side]
        if kind != "C":
            pins += [(u, high, at(top) + [0.028 + u * 0.955, 0.012 * (-1) ** k, top + 0.004 - 0.010 * (k % 2)]) for k, u in enumerate(np.linspace(0, wide, 5))]
        seat = g.uniform(0, 50)

        def push(P, t):
            q = P * [1.0, 0.0, 0.9] + [seat, 0, 0]
            return np.stack([0.9 + 0 * q[..., 0], -2.6 * (0.3 + 2.0 * noise(q, 1.3, 3)), 0 * q[..., 0]], -1) * smoothstep(0.0, 0.4, t) * (1.0 if kind != "C" else 0.35) * smoothstep(0.02, 0.4, P[..., 2:])
        P = drape(P, size, pins, Fall(0.012, (), 0.9), (150, 80, 50), 0.07, 0.25, sewn_widths((), size=size, key=a.name, hem=0.98, uneven=0.02), push, 3)
        torn = None
        if kind == "B":                                    # the corner that beat against a tree for a year
            torn = lambda u: 0.02 + 0.30 * smoothstep(0.06, wide, u) + 0.05 * noise(np.stack([u * 14, 0 * u, 0 * u], -1), 1.0, 5) + 0.025 * noise(np.stack([u * 60, 0 * u, 0 * u], -1), 1.0, 6) * (u > 0.05)
            u = g.uniform(0.05, wide, 44)                  # threads that hang from the tear
            blades(a, on_cloth(P, size, 0.0)(u, torn(u) + 0.004), np.stack([g.normal(0, .25, 44), g.normal(0, .25, 44), -1 + 0 * u], -1), g.uniform(0.02, 0.10, 44), 0.0022, "RedSewing", "threads", droop=0.2)
        lay(a, P, size, mat, {"A": (0.80, HIGH - high), "B": (0.0, 0.0), "C": (0.79, 0.0), "D": (0.41, 0.0), "E": (0.40, HIGH - high), "F": (1.20, HIGH - high)}[kind], 0.5, key="cloth", cut=torn, top=0.30 if kind == "A" else None)
        for side_of in (1, -1) if text else ():                            # the threads go through: it can be read from behind, turned round
            place = on_cloth(P, size, 0.0022 * side_of)
            written(a, text, place, (wide * 0.51, high - 0.24), {"B": 0.24, "D": 0.27}[kind], "RedThread" if kind != "B" else "RedSewingBlack", "name", side=side_of, bold=1.30 if kind == "D" else 1.15, tone=0.62 if kind == "D" else 0.5)
        for v in side:
            c = at(top - high + v) + [0, 0, top - high + v]
            loops(a, [c], float(np.interp(c[2], [0, tall], [0.0158, 0.0112])), tab, 0.42, 0.028, 0.030, way=(0, 0, 1))
        arm = at(top) + [0, 0, top + 0.010]
        if kind != "C":
            culm(a, arm + [-0.045, 0, 0], arm + [wide + 0.06, 0, 0.0], 0.0075, 0.006, "arm", sides=6, bow=0.0, tone=0.6)
            loops(a, [arm + [0.028 + u, 0, 0] for u in np.linspace(0.02, wide - 0.02, 5)], 0.0075, tab, 0.42, 0.028, 0.010)
        else:
            culm(a, arm + [-0.045, 0, 0], arm + [0.08, 0.0, 0.01], 0.0075, 0.007, "arm", sides=6, bow=0.0, tone=0.6)
            c = arm + [0.08, 0, 0.0]
            culm(a, c, c + [0.09, 0.02, -0.30], 0.007, 0.006, "arm2", sides=6, bow=0.0, tone=0.6)
        lashing(a, arm, (0, 0, 1), 0.012, 3, 0.0035, "cross", cross=(1, 0, 0))
        soil(a, 0.30, 0.8)
        a.ucx_beam((0, 0, 0), (*at(1.9)[:2], 1.9), 0.025, 6)
    return make


def ridge(key):
    """A piece of a hillside full of small banners for 40 m and more: 26 m along X, 8 m deep, one mesh. The poles go 1.4 m into the ground, so that it may stand on a slope."""
    def make(a):
        crisp(a, 60)
        g = rng(a.name)
        shapes = []
        for k in range(5):                                 # five ways to hang, let fall once and set up many times
            size, n, m = (0.41, 1.6), 9, 25
            U, V = np.meshgrid(np.linspace(0, size[0], n), np.linspace(0, size[1], m), indexing="ij")
            P = np.stack([U, 0.03 * np.sin(V * 3 + k) * U, V], -1)
            pins = [(0.0, v, (0, 0, v)) for v in np.linspace(0, 1.6, 5)] + ([(u, 1.6, (u, 0, 1.6)) for u in np.linspace(0, 0.41, 3)] if k < 4 else [])
            q0, force = g.uniform(0, 50), g.uniform(0.6, 2.2)
            P = drape(P, size, pins, None, (90, 60), 0.10, 0.25, None, lambda P, t: np.stack([0 * P[..., 0] + 0.8, -force * (0.3 + 1.6 * noise(P + q0, 1.1, 3)), 0 * P[..., 0]], -1), 2, 8)
            shapes.append(P[::4, ::4])
        mats = ("RedNames", "RedNames", "RedNames", "RedOld", "RedBrown", "RedDeep", "RedPale", "RedNames")
        placed = []
        while len(placed) < 74:
            x, y = g.uniform(-13, 13), g.uniform(-4, 4)
            if all(math.hypot(x - p, (y - q) * 1.3) > 0.95 for p, q in placed):
                placed.append((x, y))
        for k, (x, y) in enumerate(placed):
            tall, yaw, lean = SMALL * g.uniform(0.94, 1.22), g.normal(0.0, 0.35), g.normal(0, 0.05, 2)
            foot = np.array([x, y, 0.0])
            axis = unit([lean[0], lean[1], 1.0])
            t = np.arange(4) * FULL / 4
            ring = np.stack([np.cos(t), np.sin(t), 0 * t], -1)
            R = np.stack([foot + axis * z + ring * r for z, r in ((-1.4, 0.019), (tall * 0.5, 0.015), (tall, 0.010))])
            a.loft(R, quad_uv(np.stack(np.broadcast_arrays(np.linspace(0.08, 0.11, 5)[None], np.array([0, 2.0, 4.0])[:, None]), -1)), "RedBamboo", caps=(False, False), tone=g.uniform(0.3, 0.8))
            P = shapes[int(g.integers(5))] @ turned(yaw).T + foot + axis * (tall - 1.68)
            P = P + axis * 0.0 + (P[..., 2:] - foot[2] - tall + 1.68) * [axis[0], axis[1], 0]
            mat, seat = mats[int(g.integers(len(mats)))], (0.4 * int(g.integers(0, 4)) + 0.0, g.uniform(0.35, 1.55))
            lay(a, P + unit([math.cos(yaw), math.sin(yaw), 0]) * 0.02, (0.395, 1.6), mat, seat, g.uniform(0.32, 0.66), key=k)
    return make


# Where the names are sewn -------------------------------------------------------------------------------------------------------------------------------
# Documented: frames with two rollers and two stretchers on low trestles, worked at kneeling; satin stitch laid over a drawing; hanks of thread on pegs, thread wound on small wooden
# frames; iron snips. Our guess: that such a frame went along with an army, and names on it.
def folded(a, centre, size, layers, mat, key, yaw=0.0, tone=0.5, thick=0.0085, seat=(0.0, 0.6), sway=0.006):
    """Cloth folded to and fro and laid down by hand: one sheet of which one sees the folds at the front and the edges at the sides. No layer lies exactly on the one below, and all of them
    droop at the corners. size: along X and Y. Returns its height."""
    g, start = rng(a.name, key, "folded"), len(a.V)
    w, d = size
    lay_z = np.r_[0, np.cumsum(thick * g.uniform(0.75, 1.30, layers))]
    front, twist, slip = g.normal(0, 0.010, (layers, 2)), g.normal(0, 0.014, layers), np.cumsum(g.normal(0, 0.0035, layers))
    path, which = [], []
    for k in range(layers):
        way, z = 1 if k % 2 else -1, (lay_z[k] + lay_z[k + 1]) / 2
        reach = d / 2 * np.array([1.0 + front[k, 0], 1.0 + front[k, 1]])
        path += [(-way * reach[0] * f if f > 0 else -way * reach[1] * f, z) for f in (0.95, 0.5, 0.0, -0.5, -0.95)]
        which += [k] * 5
        if k < layers - 1:                                  # the fold: a round lip as thick as both layers
            q, r = np.linspace(-math.pi / 2, math.pi / 2, 7)[1:-1], (lay_z[k + 2] - lay_z[k]) / 4
            path += [(way * (reach[1] * 0.965 + r * 1.5 * math.cos(v)), lay_z[k + 1] + r * 1.05 * math.sin(v)) for v in q]
            which += [k + (v > 0) for v in q]
    path, which = np.array(path), np.array(which)
    x = np.linspace(-1, 1, 10)
    top = float(lay_z[-1])
    seat3 = g.uniform(0, 40)
    P = np.empty((len(x), len(path), 3))
    for i, u in enumerate(x):
        px = u * w / 2 * (1 + 0.012 * np.sin(which * 2.1 + seat3)) + slip[which]
        py = path[:, 0] + sway * noise(np.stack([0 * px + u * 3, path[:, 1] * 30, 0 * px + seat3], -1), 1.0, 4)
        droop = 0.20 * smoothstep(0.55, 1.05, np.abs(u) + 0.35 * np.abs(path[:, 0]) / (d / 2) - 0.12) + 0.07 * noise(np.stack([px * 7, py * 7, 0 * px + seat3], -1), 1.0, 5)
        P[i] = np.stack([px - twist[which] * py, py + twist[which] * px, np.maximum(path[:, 1] * (1 - droop), 0.0012)], -1)
    run = np.r_[0, np.cumsum(np.linalg.norm(np.diff(path, axis=0), axis=1))]
    uv = np.stack(np.broadcast_arrays((seat[0] + (x[:, None] + 1) * w / 2) / WIDE, (seat[1] + run[None]) / HIGH), -1)
    shade = np.clip(tone + 0.10 * noise(P, 6.0, 5) - 0.07 * (np.abs(P[..., 1]) > d * 0.48), 0.03, 1)
    ribbon(a, P, mat, shade, uv=uv, flip=True)
    for s in (-1, 1):                                       # the edges of the layers at the sides, close on each other
        y = np.linspace(-0.485, 0.485, 9) * d
        rows, tones = [], []
        for k in range(layers):
            for f, out, shine in ((0.10, 0.4860, 0.10), (0.35, 0.4955, tone), (0.70, 0.4950, tone), (0.94, 0.4855, 0.12)):
                z = lay_z[k] + (lay_z[k + 1] - lay_z[k]) * f
                px = s * (out * w + 0.002 * noise(np.stack([y * 30, 0 * y + k, 0 * y + s], -1), 1.0, 7)) + slip[k]
                droop = 0.20 * smoothstep(0.55, 1.05, 1.0 + 0.35 * np.abs(y) / (d / 2) - 0.12)
                rows.append(np.stack([px - twist[k] * y, y + twist[k] * px, z * (1 - droop)], -1))
                tones.append(shine)
        ribbon(a, np.array(rows), mat, np.array(tones)[:, None], uv=np.stack(np.broadcast_arrays((seat[1] + y[None]) / WIDE, 0.3 + 0.0012 * np.arange(len(rows))[:, None]), -1), flip=s > 0)
    moved(a, start, turned(yaw), centre)
    return top * 0.985


def skein(a, hook, drop, key, mat="RedSewing", thick=0.017, wide=0.036, flat=False, twist=2.5):
    """A hank of thread, a long ring of many windings twisted once or twice. hook: where it hangs; flat: it lies along +X from there."""
    g = rng(a.name, key, "skein")
    t = np.linspace(0, FULL, 21)
    along, across = drop / 2 * (1 - np.cos(t)), wide * np.sin(t)
    turn = twist * smoothstep(0.1, 0.9, along / drop) + g.uniform(-.4, .4)
    if flat:
        P = np.stack([along, across * (1 + 0.5 * g.random()) + 0.02 * np.sin(along * 9), 0 * t + thick * 0.8], -1)
    else:
        P = np.stack([across * np.cos(turn), across * np.sin(turn) * 0.8, -along], -1)
    P[-1] = P[0]
    tone = g.uniform(0.35, 0.65)
    mat = {"RedSewing": "RedFloss", "RedSewingRaw": "RedFlossRaw", "RedSewingBlack": "RedInk"}[mat]
    for k in range(4):                                     # four strands lie beside each other, each a flat bundle of threads
        q = k * FULL / 4 + t * 0.8
        C = np.asarray(hook, float) + P + thick * 0.46 * np.stack([np.cos(q), np.sin(q), 0.3 * np.sin(q + 1)], -1)
        s = len(a.V)
        tube(a, C, thick * 0.50 * g.uniform(0.85, 1.15), mat, (key, k), 6, caps=(False, False), tone=tone + 0.10 * (k % 3 - 1))
        a.uv[s] = quad_uv(np.stack(np.broadcast_arrays(np.linspace(0, 1, 7)[None] * 0.11 + 0.2 * k, np.linspace(0, drop * 0.5, len(C))[:, None] * 0.10), -1)).reshape(-1, 2)      # the weave drawn out into threads
    m = 5 if flat else 4
    lashing(a, np.asarray(hook, float) + P[m] * [1, 0, 1] + ([0, 0, thick * 0.0] if flat else [0, 0, 0]), (1, 0, 0) if flat else (0, 0, 1), wide * 0.75 if flat else wide * 0.62, 2, 0.003, (key, "tie"))


def spool(a, centre, key, mat="RedSewing", yaw=0.0, size=1.0, up=True):
    """Four little posts between two crosses, thread wound round them."""
    start, g = len(a.V), rng(a.name, key, "spool")
    for z in (0.012, 0.088):
        for s in (0, 1):
            d = np.array([math.cos(s * math.pi / 2 + 0.78), math.sin(s * math.pi / 2 + 0.78), 0])
            timber(a, -0.034 * d + [0, 0, z + 0.006 * s], 0.034 * d + [0, 0, z + 0.006 * s], 0.010, 0.006, "RedWoodDark", (key, z, s), bevel=0.001, wear=0, seg=1, tone=0.5)
    for k in range(4):
        q = k * math.pi / 2 + 0.78
        p = np.array([0.029 * math.cos(q), 0.029 * math.sin(q), 0])
        tube(a, [p + [0, 0, 0.002], p + [0, 0, 0.106]], 0.004, "RedWoodDark", (key, "post", k), 5, tone=0.5)
    q = np.arange(16) * FULL / 16
    square = 0.036 / (np.abs(np.cos(q - 0.78)) ** 4 + np.abs(np.sin(q - 0.78)) ** 4) ** 0.25 * 0.92
    prof = ((0.022, 0.9), (0.030, 1.02), (0.050, 1.10), (0.070, 1.03), (0.080, 0.9))
    R = np.stack([np.stack([square * f * np.cos(q), square * f * np.sin(q), 0 * q + z], -1) for z, f in prof])
    a.loft(R, quad_uv(np.stack(np.broadcast_arrays(np.linspace(0, 1, 17)[None] * 0.5, np.array([z for z, _ in prof])[:, None] * 26), -1)), mat, tone=g.uniform(0.35, 0.65))
    M = turned(yaw) if up else turned(yaw) @ turned(0, math.pi / 2)
    moved(a, start, M * size, np.asarray(centre, float) + ([0, 0, 0] if up else [0, 0, 0.036 * size]))


def snips(a, centre, yaw):
    """Iron scissors from one bent piece."""
    start = len(a.V)
    q = np.linspace(-math.pi / 2, math.pi / 2, 7)
    bow = np.stack([-0.052 - 0.011 * np.cos(q), 0.011 * np.sin(q), 0 * q + 0.004], -1)
    tube(a, np.concatenate([[[0.0, -0.008, 0.004]], bow, [[0.0, 0.008, 0.004]]]), 0.0032, "IronForged", "bow", 5, tone=0.5)
    for s in (-1, 1):
        V = np.array([[-0.002, s * 0.0115, 0.001], [-0.002, s * 0.0035, 0.001], [0.058, s * 0.001, 0.002], [-0.002, s * 0.0115, 0.006], [-0.002, s * 0.0035, 0.006], [0.058, s * 0.001, 0.005]])
        F = [f if s > 0 else f[::-1] for f in ((0, 1, 2), (5, 4, 3), (0, 3, 4, 1), (1, 4, 5, 2), (2, 5, 3, 0))]
        F = [f[::-1] for f in F]
        a.add(V, F, np.random.default_rng(1).uniform(0.1, 0.2, (sum(map(len, F)), 2)), "SteelBlade", tone=0.4)
    moved(a, start, turned(yaw), centre)


def trestle(a, x, half, top, key):
    """A low horse that a frame lies on."""
    timber(a, (x, -half, top - 0.03), (x, half, top - 0.03), 0.055, 0.060, "RedWood", (key, "top"), bevel=0.006, wear=0.003, seg=0.25)
    for s in (-1, 1):
        for q in (-1, 1):
            timber(a, (x + q * 0.09, s * (half - 0.06), 0.0), (x + q * 0.008, s * (half - 0.10), top - 0.055), 0.036, 0.040, "RedWood", (key, "leg", s, q), bevel=0.005, wear=0.002, seg=0.3)
        timber(a, (x - 0.058, s * (half - 0.075), top * 0.42), (x + 0.058, s * (half - 0.075), top * 0.42), 0.022, 0.030, "RedWood", (key, "rung", s), bevel=0.003, wear=0.001, seg=0.3)


def frame_long(a):
    """A length of the great banner between two rollers, 1.55 m along X, at the height of somebody who kneels: one name done, one half done, the rest drawn with chalk. She who sews sits
    at -Y."""
    crisp(a, 50)
    g, top, w, l = rng(a.name), 0.44, 0.40, 1.16
    for s in (-1, 1):
        trestle(a, s * 0.50, 0.33, top + 0.0255, ("trestle", s))
        log(a, (s * 0.60, -0.345, top + 0.030), (s * 0.60, 0.345, top + 0.030), 0.029, 0.029, "RedWoodDark", ("roller", s), sides=(10, 6, 4), seg=0.3, bow=0, rough=0.001, tone=0.5)
    for s in (-1, 1):                                      # stretchers with a row of holes, a peg in one of them
        timber(a, (-0.72, s * 0.292, top + 0.034), (0.72, s * 0.292, top + 0.034), 0.034, 0.018, "RedWoodDark", ("stretcher", s), bevel=0.004, wear=0.001, seg=0.3, tone=0.45)
        for q in (-1, 1):
            tube(a, [(q * 0.655, s * 0.292, top + 0.016), (q * 0.655, s * 0.292, top + 0.075)], 0.006, "RedWood", ("peg", s, q), 6, tone=0.6)
    n, m = 9, 33                                           # n goes along -X (that is up on the banner), so that the front looks up
    U, V = np.meshgrid(np.linspace(0, w, n), np.linspace(0, l, m), indexing="ij")
    P = np.stack([-l / 2 + V, w / 2 - U, top + 0.058 - 0.010 * np.sin(math.pi * V / l) * np.sin(math.pi * U / w) + 0.0015 * noise(np.stack([U, V, 0 * U], -1), 9.0, 3)], -1)
    P[:, 0, 2] -= 0.002
    size = (w, l)
    lay(a, P, size, "RedPlain", (0.8, 0.52), 0.52, key="cloth", flip=False)
    # what is rolled up on both rollers
    for s, r in ((-1, 0.046), (1, 0.060)):
        t = np.linspace(0, FULL, 15)
        y = np.linspace(-w / 2, w / 2, 9)
        R = np.stack([np.stack([s * 0.60 + r * np.cos(t), 0 * t + v, top + 0.030 + r * np.sin(t)], -1) for v in y])
        ribbon(a, R, "RedPlain", np.clip(0.45 + 0.08 * noise(R, 9.0, 3), 0, 1), flip=True, uv=np.stack(np.broadcast_arrays((0.8 + y[:, None] + w / 2) / WIDE, (1.7 + r * t[None]) / HIGH), -1))
        for q in (-1, 1):
            ends = np.stack([np.stack([s * 0.60 + r * f * np.cos(t), 0 * t + q * (w / 2 - 0.004 * (1 - f) * 6), top + 0.030 + r * f * np.sin(t)], -1) for f in (1.0, 0.86, 0.72, 0.55)])
            ribbon(a, ends, "RedPlain", np.array([0.45, 0.16, 0.42, 0.14])[:, None], flip=q < 0, uv=np.zeros((4, 15, 2)) + 0.3 + np.arange(15)[None, :, None] * 0.002)
    for s in (-1, 1):                                      # laced to the stretchers
        x = np.linspace(-0.50, 0.50, 15)
        z = np.array([(p, s * (w / 2 - 0.006) if k % 2 else s * 0.276, top + (0.060 if k % 2 else 0.040)) for k, p in enumerate(x)])
        rope(a, z, 0.0026, ("lace", s), mat="RedCord", smooth=False, caps=(False, False))
    place = on_cloth(P, size, 0.0012)
    chalk = on_cloth(P, size, 0.0009)
    x = 0.135
    written(a, "喜三", place, (x, l - 0.13), 0.125, "RedThreadLaid", "done", bold=1.10)
    written(a, "辰", place, (x + 0.155, l - 0.14), 0.125, "RedThreadLaid", "doing", bold=1.10, sewn=0.62)
    written(a, "辰次", chalk, (x + 0.155, l - 0.14), 0.125, "RedChalk", "doing", kind="flat", bold=0.42)
    written(a, "金助", chalk, (x + 0.155, l - 0.62), 0.125, "RedChalk", "next", kind="flat", bold=0.42)
    written(a, "久七", chalk, (x, l - 0.70), 0.125, "RedChalk", "last", kind="flat", bold=0.42)
    needle = place(np.array([x + 0.18]), np.array([l - 0.20]))[0]          # it stands where she left off
    tube(a, [needle + [0.002, 0, -0.012], needle + [0.012, -0.010, 0.030]], 0.0011, "SteelBlade", "needle", 4)
    rope(a, [needle + [0.012, -0.010, 0.029], needle + [0.05, -0.05, 0.010], needle + [0.06, -0.12, 0.004], needle + [0.02, -0.21, -0.02], needle + [0.0, -0.25, -0.12], needle + [0.03, -0.26, -0.22]], 0.0013, "loose", mat="RedSewingRaw")
    folded(a, (0.02, 0.02, 0.0), (0.34, 0.30), 5, "RedWorn", "spare", 0.2, 0.45)          # on the ground under the frame
    spool(a, (-0.30, -0.42, 0.0), "s1", "RedSewingRaw", 0.3)
    spool(a, (-0.20, -0.47, 0.0), "s2", "RedSewing", 1.1, up=False)
    snips(a, (-0.05, -0.44, 0.0), 0.7)
    a.ucx_box((0, 0, 0.27), (1.34, 0.70, 0.54))


def frame_small(a):
    """A square frame that leans on a chest, a small banner in it whose lower end hangs to the ground. She who sews sits at -Y."""
    crisp(a, 50)
    g = rng(a.name)
    for k, z in enumerate((0.075, 0.215, 0.345)):          # the chest: boards, two battens, a lid
        for s in (-1, 1):
            timber(a, (-0.33, 0.30 + s * 0.155, z), (0.33, 0.30 + s * 0.155, z), 0.018, 0.138, "RedWood", ("side", k, s), bevel=0.003, wear=0.002, seg=0.3)
            timber(a, (s * 0.332, 0.150, z), (s * 0.332, 0.450, z), 0.018, 0.138, "RedWood", ("end", k, s), bevel=0.003, wear=0.002, seg=0.3)
    for k, y in enumerate((0.185, 0.30, 0.415)):
        timber(a, (-0.365, y, 0.426), (0.365, y, 0.426), 0.113, 0.020, "RedWood", ("lid", k), bevel=0.003, wear=0.002, seg=0.3)
    tilt = math.radians(24)
    start = len(a.V)
    w, l = 0.44, 0.62
    for s in (-1, 1):
        timber(a, (-0.36, s * l / 2, 0), (0.36, s * l / 2, 0), 0.034, 0.030, "RedWoodDark", ("bar", s), bevel=0.005, wear=0.001, seg=0.3, tone=0.5)
        timber(a, (s * 0.29, -0.37, 0.024), (s * 0.29, 0.37, 0.024), 0.030, 0.018, "RedWoodDark", ("arm", s), bevel=0.004, wear=0.001, seg=0.3, tone=0.45)
        y = np.linspace(-0.27, 0.27, 11)
        rope(a, np.array([(s * (w / 2 - 0.006) if k % 2 else s * 0.276, v, 0.026 if k % 2 else 0.034) for k, v in enumerate(y)]), 0.0024, ("lace", s), mat="RedCord", smooth=False, caps=(False, False))
    n, m = 9, 17
    U, V = np.meshgrid(np.linspace(0, w, n), np.linspace(0, l, m), indexing="ij")
    P = np.stack([U - w / 2, V - l / 2, 0.022 - 0.008 * np.sin(math.pi * V / l) * np.sin(math.pi * U / w)], -1)
    lay(a, P, (w, l), "RedDeep", (1.2, 1.35), 0.55, key="cloth")
    place, chalk = on_cloth(P, (w, l), 0.0012), on_cloth(P, (w, l), 0.0009)
    written(a, "寅", place, (w / 2, l - 0.17), 0.24, "RedThreadLaid", "doing", bold=1.10)
    written(a, "吉", place, (w / 2, l - 0.44), 0.24, "RedThreadLaid", "doing2", bold=1.10, sewn=0.30)
    written(a, "吉", chalk, (w / 2, l - 0.44), 0.24, "RedChalk", "drawn", kind="flat", bold=0.30)
    M, at = turned(0, 0, tilt), np.array([0, -0.02, 0.32])
    moved(a, start, M, at)
    low = np.array([0, -l / 2 - 0.012, -0.004]) @ M.T + at
    n, m = 17, 33                                          # the end that is done, or still empty, falls over the bar
    U, V = np.meshgrid(np.linspace(0, w, n), np.linspace(0, 0.62, m), indexing="ij")
    l = 0.62 - V
    P = np.stack([(U - w / 2) * (1 - 0.22 * smoothstep(0.2, 0.6, l)) + 0.05 * l * np.sin(l * 9), low[1] - 0.012 - 0.16 * l + 0.05 * np.sin(l * 21 + 3 * U), low[2] - 0.016 - l * 0.55 + 0.03 * noise(np.stack([U * 3, V * 3, 0 * U], -1), 1.6, 3)], -1)
    P[..., 2] = np.maximum(P[..., 2], 0.01)
    P = drape(P, (w, 0.62), [(u, 0.62, (u - w / 2, low[1] - 0.010, low[2] - 0.010)) for u in np.linspace(0, w, 9)], Fall(0.012, (), 0.8), (110, 60, 40), 0.08, 0.25, sewn_widths((), size=(w, 0.62), key="end", uneven=0.03), None, 3)
    lay(a, P, (w, 0.62), "RedDeep", (1.2, 0.73), 0.5, key="end")
    folded(a, (-0.16, 0.30, 0.437), (0.30, 0.24), 6, "RedWorn", "pile1", 0.1, 0.5)
    folded(a, (-0.17, 0.29, 0.437 + 0.052), (0.28, 0.22), 4, "RedRawOld", "pile2", -0.1, 0.55)
    for k in range(3):
        skein(a, (0.05 + 0.02 * k, 0.21 + 0.075 * k, 0.438), 0.24, ("skein", k), ("RedSewing", "RedSewingRaw", "RedSewing")[k], 0.015, 0.028, flat=True)
    a.ucx_box((0, 0.30, 0.22), (0.72, 0.36, 0.44))
    a.ucx_hull([(x, y, z) for x in (-0.37, 0.37) for y, z in ((-0.36, 0.0), (-0.36, 0.20), (0.12, 0.44), (0.12, 0.0))])


def cloth_store(a):
    """What the banners are cut from: folded lengths of five dyes on a mat, two bolts, a bundle tied up in a cloth, another that has come open. 1.7 m along X."""
    crisp(a, 50)
    g = rng(a.name)
    X, Y = np.meshgrid(np.linspace(-0.88, 0.88, 21), np.linspace(-0.47, 0.47, 9), indexing="ij")
    ribbon(a, np.stack([X, Y, 0.012 + 0.008 * fbm(np.stack([X, Y, 0 * X], -1), 2.0, 2, 3) * (1 - np.abs(Y))], -1), "RedStraw", np.clip(0.45 + 0.2 * fbm(np.stack([X, Y, 0 * X], -1), 3.0, 3, 5), 0, 1), uv=np.stack([Y, X], -1) / 0.91)
    for k, (x, y, looks, w) in enumerate(((-0.62, 0.16, ("RedDeep", "RedWool", "RedWorn", "RedDeep"), 0.40), (-0.14, 0.17, ("RedWorn", "RedWool", "RedDeep"), 0.42), (-0.60, -0.22, ("RedWorn", "RedRawOld"), 0.38))):
        z = 0.018
        for j, mat in enumerate(looks):
            start = len(a.V)
            z += folded(a, (x + g.uniform(-.015, .015), y + g.uniform(-.015, .015), z), (w * g.uniform(0.93, 1.0), 0.29 * g.uniform(0.92, 1.0)), int(g.integers(5, 10)), mat, (k, j), g.normal(0, 0.06), g.uniform(0.38, 0.62), seat=(0.4 * int(g.integers(3)), g.uniform(0.5, 2.0))) + 0.002
            settle(a, start)
    for k, (y, r, mat) in enumerate(((-0.16, 0.062, "RedWool"), (-0.30, 0.055, "RedWorn"))):
        start, t = len(a.V), np.linspace(0, FULL * 1.02, 17)
        spin = r * (1 - 0.06 * t / FULL)
        x = np.linspace(-0.20, 0.20, 5)
        R = np.stack([np.stack([0 * t - 0.12 + v, y + spin * np.cos(t), 0.018 + r + spin * np.sin(t)], -1) for v in x])
        ribbon(a, R, mat, np.clip(0.5 + 0.10 * noise(R, 8.0, 3), 0, 1), uv=np.stack(np.broadcast_arrays((0.4 + x[:, None] + 0.2) / WIDE, (1.1 + r * t[None]) / HIGH), -1), flip=True)
        for q in (-1, 1):
            ends = np.stack([np.stack([0 * t - 0.12 + q * 0.198, y + r * f * np.cos(t), 0.018 + r + r * f * np.sin(t)], -1) for f in (0.99, 0.82, 0.66, 0.5, 0.34, 0.12)])
            ribbon(a, ends, mat, np.array([0.5, 0.15, 0.46, 0.13, 0.4, 0.2])[:, None], flip=q < 0, uv=np.zeros((6, 17, 2)) + 0.3 + np.arange(17)[None, :, None] * 0.002)
        settle(a, start)
    # tied up: a square cloth over a lump, its corners knotted on top
    c = np.array([0.52, 0.06, 0.018])
    n, m = 61, 19
    q, h = np.linspace(0, FULL, n), np.linspace(0, 1, m)
    ring = 1 + 0.07 * np.cos(2 * q + 0.6) + 0.05 * np.cos(4 * q + 0.3)
    prof = np.array([(0.150, 0.0), (0.205, 0.022), (0.232, 0.075), (0.228, 0.135), (0.190, 0.190), (0.125, 0.228), (0.066, 0.256), (0.036, 0.280), (0.028, 0.300)])
    s = np.r_[0, np.cumsum(np.linalg.norm(np.diff(prof, axis=0), axis=1))]
    wide, tall = (np.interp(h * s[-1], s, prof[:, k]) for k in (0, 1))
    pull = smoothstep(0.42, 0.95, h)[None]                  # the folds run to the knot, more and deeper towards it
    ridge_ = np.sin(q * 11 + 1.8 * np.sin(q * 2 + 1) + 0.9 * np.sin(q * 3))[:, None]
    gather = (0.24 * ridge_ + 0.10 * np.sin(q * 23 + 2)[:, None]) * pull * wide[None] * 0.55
    lump = 0.026 * noise(np.stack([np.cos(q)[:, None] * wide[None] * 8, np.sin(q)[:, None] * wide[None] * 8, np.broadcast_to(tall * 8, (n, m))], -1), 1.0, 3) * smoothstep(0.02, 0.25, h)[None]
    R = np.stack([(wide[None] + gather + lump) * ring[:, None] * np.cos(q)[:, None] * 1.12, (wide[None] + gather + lump) * ring[:, None] * np.sin(q)[:, None], np.broadcast_to(tall, (n, m)) + 0.4 * lump], -1)
    R[-1] = R[0]
    ribbon(a, c + R, "RedRawOld", np.clip(0.46 + 5 * gather, 0.08, 0.9), uv=np.stack(np.broadcast_arrays(q[:, None] * 0.24 / WIDE, (1.0 + 0.45 * h[None]) / HIGH), -1))
    tube(a, c + [[-0.035, 0, 0.292], [0.0, 0.012, 0.312], [0.035, 0, 0.292]], [0.022, 0.034, 0.022], "RedWeaveRaw", "knot", 8, tone=0.35)
    for s in (-1, 1):
        ear = np.linspace(0, 1, 5)
        E = np.stack([np.stack([s * (0.03 + 0.13 * ear), w * (0.018 + 0.050 * np.sin(math.pi * ear ** 0.8) * (1 - 0.7 * ear)) + 0.02 * s * ear, 0.300 + 0.050 * np.sin(ear * 2.6) - 0.05 * ear ** 2 + 0.010 * abs(w)], -1) for w in (-1, 0, 1)])
        ribbon(a, c + E, "RedRawOld", 0.5, uv=np.stack(np.meshgrid([0.3, 0.33, 0.36], ear * 0.05 + 0.4, indexing="ij"), -1))
    # one that has come open
    n, m = 33, 25
    U, V = np.meshgrid(np.linspace(0, 0.80, n), np.linspace(0, 0.60, m), indexing="ij")
    P = np.stack([0.30 + 0.56 * U / 0.8, -0.46 + 0.40 * V / 0.6 + 0.04 * np.sin(U * 9), 0.13 + 0.10 * np.sin(U * 17 + 2 * np.sin(V * 5)) * smoothstep(0, 0.2, V) + 0.10 * noise(np.stack([U, V, 0 * U], -1), 3.0, 3)], -1)
    P = drape(P, (0.80, 0.60), (), Fall(lambda x, y: 0.026 + 0.075 * np.exp(-(((x - 0.62) / 0.14) ** 2 + ((y + 0.22) / 0.09) ** 2) ** 2), (), 0.97), (40, 40, 40), 0.012, 0.25, sewn_widths((), size=(0.80, 0.60), key="open", uneven=0.03), None, 3)
    lay(a, P, (0.80, 0.60), "RedWool", (0.4, 1.75), 0.5, key="open")
    a.ucx_box((-0.36, 0.05, 0.09), (0.96, 0.78, 0.18))
    a.ucx_beam((0.52, 0.06, 0), (0.52, 0.06, 0.30), 0.23)


def thread_store(a):
    """The red thread: a stand with hanks over its two bars, a basket with spools, three hanks on the ground. The same thread that laces the armour of these men."""
    crisp(a, 50)
    g = rng(a.name)
    for s in (-1, 1):
        timber(a, (s * 0.42, -0.21, 0.030), (s * 0.42, 0.21, 0.030), 0.060, 0.055, "RedWoodDark", ("foot", s), bevel=0.008, wear=0.003, seg=0.2)
        timber(a, (s * 0.42, 0, 0.05), (s * 0.42, 0, 1.06), 0.042, 0.042, "RedWoodDark", ("post", s), bevel=0.005, wear=0.002, seg=0.4)
    for k, z in enumerate((1.02, 0.60)):
        log(a, (-0.50, (-0.036, 0.036)[k], z), (0.50, (-0.036, 0.036)[k], z), 0.014, 0.014, "RedWoodDark", ("bar", k), sides=(7, 5, 4), seg=0.4, bow=0.002, rough=0.001, tone=0.5)
    for k in range(9):
        skein(a, (-0.335 + 0.083 * k + g.uniform(-.008, .008), -0.036, 1.02 + 0.020), g.uniform(0.33, 0.37), ("up", k), "RedSewing" if k not in (2, 7) else "RedSewingRaw", 0.020, 0.030, twist=g.uniform(1.6, 3.2))
    for k in range(6):
        skein(a, (-0.33 + 0.128 * k + g.uniform(-.02, .02), 0.036, 0.60 + 0.020), g.uniform(0.33, 0.40), ("low", k), "RedSewing" if k != 4 else "RedSewingBlack", 0.020, 0.030, twist=g.uniform(1.6, 3.2))
    start = len(a.V)
    from room_kit_lime import _wicker
    _wicker(a, "basket", 0.13, 0.185, 0.17, None, (0.10, -0.42, 0.0), bands=6, ribs=14)
    rename(a, {"LimeBamboo": "RedBamboo"})
    for k in range(9):
        q, r = k * 2.4, 0.105 * math.sqrt((k + 0.4) / 9)
        spool(a, (0.10 + r * math.cos(q), -0.42 + r * math.sin(q), 0.085 + 0.022 * (k % 3)), ("spool", k), "RedSewing" if k % 4 else "RedSewingRaw", g.uniform(0, 3), up=k % 2 == 0)
    for k, (x, y) in enumerate(((-0.42, -0.36), (-0.38, -0.46), (-0.34, -0.40))):
        s0 = len(a.V)
        skein(a, (0, 0, 0), 0.30, ("flat", k), "RedSewing", 0.018, 0.032, flat=True)
        moved(a, s0, turned(g.uniform(-.4, .4)), (x, y, 0.004 + 0.016 * (k == 2)))
    a.ucx_box((0, 0, 0.54), (1.0, 0.16, 1.08))
    a.ucx_beam((0.10, -0.42, 0), (0.10, -0.42, 0.24), 0.18)


# In the field -------------------------------------------------------------------------------------------------------------------------------------------
# The fence. Documented: rows of posts with rails lashed to them against horsemen, the best known of 1575; that they stood in short pieces with gaps to come out by. Measures are ours: they
# are chosen so that a body is stopped and an arrow is not. The door is Kahei's, the carpenter of chapter 1, who cuts a sparrow into the back of every gatepost: that is the story's.
RAILS = ((0.60, 0.044), (1.00, 0.042), (1.66, 0.045))
FENCE_STOPS = 1.05                                         # nothing of a fence stops an arrow above this height


def fence_post(a, x, y, key, lean=(0.0, 0.0), tall=None, r=0.058, tip=True, foot=-0.45):
    """A trunk with the bark off, pointed with an axe, driven into the ground."""
    g = rng(a.name, key, "post")
    tall = g.uniform(1.98, 2.16) if tall is None else tall
    p, q = np.array([x, y, foot]), np.array([x + lean[0], y + lean[1], tall - 0.17])
    log(a, p, q, r * g.uniform(0.95, 1.08), r * g.uniform(0.80, 0.90), "RedWood", (key, "post"), sides=(9, 6, 4), seg=0.36, bow=0.008, rough=0.006, caps=(False, not tip), tone=g.uniform(0.30, 0.70))
    if tip:
        ring = a.V[-1].reshape(-1, 9, 3)[-1]
        d = unit(q - p)
        out = unit(ring - ring.mean(0))
        cut = g.uniform(0, 1.2)                            # three or four strokes, no turned cone
        faces = np.round((np.arctan2(out[:, 1], out[:, 0]) + cut) / (FULL / 4)) * (FULL / 4) - cut
        flat = np.stack([np.cos(faces), np.sin(faces), 0 * faces], -1)
        mid = ring.mean(0) + d * 0.09 + out * 0.030 * np.abs((out * flat).sum(-1))[:, None] + out * 0.004
        point = ring.mean(0) + d * 0.17
        ribbon(a, np.stack([ring, mid, point + out * 0.004]), "RedWoodNew", g.uniform(0.30, 0.55), closed=True, lid=True, flip=True)
    d = (q - p) / (q[2] - p[2])
    a.ucx_beam((x, y, 0.0), tuple(p + d * (0.98 - p[2])), r + 0.002, 8)


def rail(a, p, q, r, key, hull=True):
    g = rng(a.name, key, "rail")
    log(a, p, q, r * g.uniform(0.95, 1.05), r * g.uniform(0.80, 0.92), "RedWood", (key, "rail"), sides=(8, 6, 4), seg=0.45, bow=0.006, rough=0.005, tone=g.uniform(0.35, 0.75))
    if hull and max(p[2], q[2]) + r < FENCE_STOPS + 0.01:
        a.ucx_beam(p, q, r, 6)


def tied(a, x, y, z, key, r=0.062, along=(1, 0, 0)):
    """Straw rope round post and rail, its ends standing off."""
    g = rng(a.name, key, "tied")
    lashing(a, (x, y, z), unit(np.array(along, float) + [0, 0, 1.0]), r, 3, 0.009, (key, 0), cross=unit(np.array([0, 0, 1.0]) - np.array(along, float)))
    out = np.array([-along[1], along[0], 0.0]) * (-1 if y <= 0 else 1)
    c = np.array([x, y, z]) + out * r
    blades(a, np.repeat(c[None], 5, 0), out + g.normal(0, .5, (5, 3)) - [0, 0, 0.5], g.uniform(0.05, 0.12, 5), 0.006, "RedStraw", (key, "ends"), droop=0.3)


def spoil(a, points, key):
    """Earth thrown up where a post was driven in."""
    from room_kit_lime import heap
    g = rng(a.name, key, "spoil")
    for k, (x, y) in enumerate(points):
        s = len(a.V)
        heap(a, (x, y, -0.02), g.uniform(0.17, 0.26), g.uniform(0.15, 0.22), g.uniform(0.07, 0.12), "RedEarth", (key, k), 5, 11, 1.2, 0.4, g.uniform(0, 3))


def fence_run(a, x0, count, y=0.0, key="run", step=1.0):
    """Posts at x0, x0 + step ... with three rails on their inner side (+Y), each rail of two trunks that overlap at a post."""
    g = rng(a.name, key)
    for k in range(count):
        fence_post(a, x0 + step * k, y + g.uniform(-.012, .012), (key, k), (g.uniform(-.03, .03), g.uniform(-.03, .03)))
    return g


def fence_straight(a):
    """Four metres of fence, posts at 0.5, 1.5, 2.5 and 3.5 m, rails from 0 to 4 m, so that the next piece goes on without a gap. The enemy stands at -Y."""
    crisp(a, 42)
    g = fence_run(a, 0.5, 4)
    for k, (z, r) in enumerate(RAILS):
        s, y = (2.62, 1.62, 2.58)[k], 0.058 + r * 0.92
        rail(a, (0.0, y, z + g.uniform(-.015, .015)), (s, y + 0.004, z + g.uniform(-.015, .015)), r, ("a", k))
        rail(a, (s - 0.24, y + 0.066, z + 0.012), (4.0, y + 0.004, z + g.uniform(-.015, .015)), r, ("b", k))
        for j in range(4):
            tied(a, 0.5 + j, 0.03, z, ("tie", k, j), 0.082)
    for x in (1.5, 3.5):                                   # stays behind, against the push of horses
        q = np.array([x + 0.02, 0.095, 1.34])
        log(a, (x + 0.05, 1.02, -0.18), q, 0.046, 0.038, "RedWood", ("stay", x), sides=(8, 6, 4), seg=0.4, bow=0.008, rough=0.005, tone=g.uniform(0.3, 0.6))
        tied(a, x + 0.02, 0.05, 1.27, ("staytie", x), 0.072)
        a.ucx_beam((x + 0.05, 0.95, 0.0), (x + 0.027, 0.31, 0.93), 0.042, 6)
    spoil(a, [(0.5, -0.02), (1.5, 0.02), (2.5, 0.0), (3.5, 0.01)], "foot")
    soil(a, 0.34, 0.75)


def fence_corner(a):
    """A corner: 2 m along +X and 2 m along +Y, the enemy outside at -X and -Y."""
    crisp(a, 42)
    g = rng(a.name)
    fence_post(a, 0.0, 0.0, "corner", (0.01, 0.01), 2.18, 0.068)
    for k in (0, 1):
        for x in (0.98, 1.72):
            p = (x, 0.0) if k == 0 else (0.0, x)
            fence_post(a, *p, ("p", k, x), (g.uniform(-.03, .03), g.uniform(-.03, .03)))
        for j, (z, r) in enumerate(RAILS):
            u, d = 0.060 + r, 0.060 + r + 0.085 * 0          # rails of one side lie on those of the other
            lift = 0.085 * k
            p, q = np.array([-0.14, u, z + lift - 0.04]), np.array([2.0, u, z - 0.01])
            if k:
                p, q = p[[1, 0, 2]] + [0, 0, 0], q[[1, 0, 2]]
            rail(a, p, q, r, ("r", k, j))
            for x in (0.98, 1.72):
                c = (x, 0.03, z) if k == 0 else (0.03, x, z)
                tied(a, *c, ("tie", k, j, x), 0.082, (1, 0, 0) if k == 0 else (0, 1, 0))
    for j, (z, r) in enumerate(RAILS):
        tied(a, 0.04, 0.04, z + 0.02, ("cornertie", j), 0.112)
    log(a, (1.05, 1.05, -0.18), (0.10, 0.10, 1.30), 0.048, 0.040, "RedWood", "stay", sides=(8, 6, 4), seg=0.4, bow=0.008, rough=0.005, tone=0.5)
    a.ucx_beam((0.98, 0.98, 0.0), (0.32, 0.32, 0.93), 0.044, 6)
    spoil(a, [(0, 0), (0.98, 0), (1.72, 0), (0, 0.98), (0, 1.72)], "foot")
    soil(a, 0.34, 0.75)


def fence_broken(a):
    """Four metres that a horse has gone through: whole at both ends, 1.9 m of it lie on the ground, low enough to step over."""
    crisp(a, 42)
    g = rng(a.name)
    fence_post(a, 0.5, 0.0, "p0", (-0.03, 0.05))
    fence_post(a, 3.5, 0.0, "p3", (0.05, 0.03))
    log(a, (1.45, 0.02, -0.45), (1.47, 0.07, 0.29), 0.058, 0.055, "RedWood", "stump1", sides=(9, 6, 4), seg=0.25, bow=0, rough=0.006, caps=(False, True), tone=0.45)       # broken off
    log(a, (2.52, 0.0, -0.45), (2.50, 0.10, 0.17), 0.058, 0.055, "RedWood", "stump2", sides=(9, 6, 4), seg=0.25, bow=0, rough=0.006, caps=(False, True), tone=0.55)
    for c, z in (((1.47, 0.07), 0.285), ((2.50, 0.10), 0.165)):
        for j in range(15):
            q, r = g.uniform(0, FULL), 0.048 * math.sqrt(g.random())
            hata_mesh.timber(a, (c[0] + r * 0.8 * math.cos(q), c[1] + r * 0.8 * math.sin(q), z - 0.07), (c[0] + r * math.cos(q) * 1.1, c[1] + r * math.sin(q) + 0.015 + 0.03 * g.random(), z + g.uniform(0.02, 0.11)), 0.016, 0.011, "RedWoodNew", ("splinter", c[0], j), bevel=0, taper=0.15, seg=1, wear=0, tone=0.6)
    for k, (z, r) in enumerate(RAILS):
        l, m = (0.98, 1.22, 0.86)[k], (2.92, 2.74, 3.10)[k]
        rail(a, (0.0, 0.058 + r, z), (l, 0.075 + r + 0.03 * k, z - 0.05 * (k + 1)), r, ("left", k))
        rail(a, (4.0, 0.058 + r, z), (m, 0.085 + r, z - 0.04 * (3 - k)), r, ("right", k))
        tied(a, 0.5, 0.03, z - 0.01, ("tl", k), 0.082)
        tied(a, 3.5, 0.03, z - 0.01, ("tr", k), 0.082)
        for end, way in ((l, 1), (m, -1)):                 # the breaks
            y, h = 0.080 + r, z - 0.05 * (k + 1) if way > 0 else z - 0.04 * (3 - k)
            for j in range(8):
                q, f = g.uniform(0, FULL), r * 0.8 * math.sqrt(g.random())
                hata_mesh.timber(a, (end - 0.07 * way, y + f * 0.7 * math.cos(q), h + f * 0.7 * math.sin(q)), (end + way * g.uniform(0.03, 0.15), y + f * math.cos(q), h + f * math.sin(q) - 0.02), 0.013, 0.010, "RedWoodNew", ("end", k, way, j), bevel=0, taper=0.15, seg=1, wear=0, tone=0.6)
    for k, (p, q, r) in enumerate((((1.28, 0.95, 0.055), (2.72, 1.62, 0.050), 0.045), ((1.55, 0.42, 0.055), (2.95, 0.70, 0.050), 0.043), ((1.10, 1.50, 0.050), (2.30, 0.66, 0.135), 0.042), ((1.72, 1.85, 0.05), (3.10, 1.30, 0.10), 0.05))):
        log(a, p, q, r, r * 0.88, "RedWood", ("down", k), sides=(8, 6, 4), seg=0.4, bow=0.008, rough=0.005, tone=g.uniform(0.35, 0.7))
    blades(a, np.stack([g.uniform(1.2, 2.9, 40), g.uniform(0.2, 1.7, 40), 0 * np.arange(40) + 0.012], -1), np.stack([g.normal(0, 1, 40), g.normal(0, 1, 40), g.uniform(0, 0.15, 40)], -1), g.uniform(0.08, 0.24, 40), 0.009, "RedStraw", "rope ends", droop=0.05)
    spoil(a, [(0.5, 0), (1.45, 0.02), (2.52, 0.02), (3.5, 0)], "foot")
    soil(a, 0.30, 0.75)


def cat_door(a, x0, y, key):
    """The lower half of a house door, 0.80 m wide, sawn off at 1.08 m: four boards and two battens. In the third board a hole for the cat, its rim worn smooth in ten years. It is seen
    from +Y."""
    g = rng(a.name, key)
    foot, top, w, thick = 0.035, 1.075, 0.200, 0.026
    for k in range(4):
        x = x0 + w * (k + 0.5)
        low = foot + (0.198 if k == 2 else g.uniform(0, 0.012))
        timber(a, (x, y, low), (x, y, top + g.uniform(-.012, .012)), w - 0.003, thick, "RedWoodDark", (key, k), up=(0, 1, 0), bevel=0.003, wear=0.0025, bow=0.0, seg=0.12, tone=(0.52, 0.34, 0.60, 0.44)[k])
    for z in (0.40, 0.86):
        timber(a, (x0 + 0.02, y + 0.027, z), (x0 + 0.78, y + 0.027, z + g.uniform(-.006, .006)), 0.030, 0.062, "RedWoodDark", (key, "batten", z), bevel=0.005, wear=0.002, seg=0.2, tone=0.30)
        for k in range(8):
            x = x0 + 0.05 + 0.1 * k
            c = np.array([x, y + 0.0415, z + 0.010 * (-1) ** k])
            t = np.linspace(0, FULL, 7)[:-1]
            ribbon(a, np.stack([c + np.stack([r * np.cos(t), 0 * t + o, r * np.sin(t)], -1) for r, o in ((0.0075, -0.002), (0.0065, 0.0025), (0.0010, 0.0035))]), "IronRust", 0.4, closed=True)
    # the hole: an arch of 0.15 x 0.19 m in the width of one board
    cx, half = x0 + w * 2.5, 0.075
    t = np.linspace(0, 1, 25)
    legs = 0.115 / (2 * 0.115 + math.pi * half)
    q = np.clip((t - legs) / (1 - 2 * legs), 0, 1) * math.pi
    arch = np.stack([cx - half * np.cos(q), foot + np.where(t < legs, t / legs * 0.115, np.where(t > 1 - legs, (1 - t) / legs * 0.115, 0.115 + half * np.sin(q) * 1.02))], -1)
    outer = np.stack([np.clip(cx + (arch[:, 0] - cx) * 1.9, cx - 0.0985, cx + 0.0985), np.where((t < legs * 0.98) | (t > 1 - legs * 0.98), arch[:, 1], foot + 0.115 + np.minimum(0.090, np.maximum(np.sin(q) * 0.20, 0)))], -1)
    for s in (1, -1):                                      # what is left of the board round it, in front and behind
        P = np.stack([np.stack([(outer + (arch - outer) * f)[:, 0], 0 * t + y + s * (thick / 2 - 0.002 * (f == 1.0)), (outer + (arch - outer) * f)[:, 1]], -1) for f in (0.0, 0.55, 0.88, 1.0)])
        ribbon(a, P, "RedWoodDark", np.array([0.56, 0.58, 0.72, 0.86])[:, None], flip=s > 0, uv=hata_mesh.grain_uv("RedWoodDark", P[..., 2], P[..., 0] - cx, (key, "hole")))
    rim = np.stack([np.stack([arch[:, 0], 0 * t + y + o, arch[:, 1] + 0 * t], -1) + np.stack([(cx - arch[:, 0]) / half, 0 * t, np.where(q * (math.pi - q) > 0, -np.sin(q), 0)], -1) * inn for o, inn in ((thick / 2 - 0.002, 0.0), (thick / 4, 0.0045), (-thick / 4, 0.0045), (-thick / 2 + 0.002, 0.0))])
    ribbon(a, rim, "RedWoodDark", 0.92, flip=True, uv=hata_mesh.grain_uv("RedWoodDark", t[None] * 0.5 + 0 * rim[..., 0], np.linspace(-.012, .012, 4)[:, None] + 0 * rim[..., 0], (key, "rim")))


def fence_door(a):
    """A piece of the fence that was made from what stood in the village: between the second and the third post the lower half of a house door with a hole for the cat, and the third post is a
    gatepost with a sparrow cut into its back (+Y), a hand wide, at 1.33 m. Both are seen at once from +Y."""
    from room_kit_fort import carved_sparrow
    crisp(a, 42)
    g = rng(a.name)
    for k in (0, 1, 3):
        fence_post(a, 0.5 + k, g.uniform(-.012, .012), ("run", k), (g.uniform(-.03, .03), g.uniform(-.03, .03)))
    log(a, (2.5, 0, -0.45), (2.5, 0, 2.02), 0.092, 0.088, "RedWoodDark", "gatepost", sides=(16, 10, 6), seg=0.30, bow=0.0, rough=0.003, tone=0.42)
    a.ucx_beam((2.5, 0, 0), (2.5, 0, 0.98), 0.09, 8)
    for z, w in ((0.72, 0.11), (1.62, 0.10)):              # where its crossbeams were let in: the holes are still there
        P = np.stack([np.stack([2.5 + s * 0.026, r, z + w * v], -1) for r, s_ in ((0.0910, 1.0),) for s in (-1, 1) for v in (-0.5, 0.5)]).reshape(2, 2, 3)
        ribbon(a, P + [0, 0.0015, 0], "WoodCharred", 0.05, flip=False)
    first = len(a.V)
    carved_sparrow(a, (2.5, 0.0), 0.0905 - 0.0125, math.pi / 2, 1.335, 0.150)
    middle, wide = hata_mesh.strip_centre("WoodPale", 2), 0.0
    for i in range(first, len(a.V)):
        away = a.V[i][:, :2] - [2.5, 0.0]
        r = np.linalg.norm(away, axis=1, keepdims=True)
        dark = r.mean() > 0.0905 + 0.0050                  # the knife went in here
        a.V[i][:, :2] = [2.5, 0.0] + away / r * (0.0918 + (0.0004 if dark else 0.0003 * (i - first)))
        a.uv[i] = a.uv[i] * 0.55 + [middle, 0.37]
        a.mask[i][:, 2] = 0.10 if dark else 0.46 + 0.25 * np.clip((a.V[i][:, 2] - 1.335) / 0.05, -1, 1)
        a.mask[i][:, 0] = 0.0 if dark else 0.28             # ten years of hands
    for k, (z, r) in enumerate(RAILS):
        s, y = (2.62, 1.62, 2.58)[k], 0.058 + r * 0.92
        out = 0.040                                        # the gatepost is thicker than the others
        rail(a, (0.0, y, z + g.uniform(-.015, .015)), (s, y + out, z), r, ("a", k))
        rail(a, (s - 0.24, y + out + 0.062, z + 0.012), (4.0, y + 0.012, z + g.uniform(-.015, .015)), r, ("b", k))
        for j in (0, 1, 3):
            tied(a, 0.5 + j, 0.03, z, ("tie", k, j), 0.082)
        tied(a, 2.5, 0.05, z, ("tie", k, 2), 0.112)
    cat_door(a, 1.60, 0.262, "door")
    for x, z in ((1.66, 1.00), (2.34, 1.00), (1.68, 0.60), (2.32, 0.60)):         # tied to both rails through holes beside its battens
        lashing(a, (x, 0.205, z), (1, 0, 0), 0.062, 2, 0.007, ("hold", x, z))
    a.ucx_box((2.0, 0.262, 0.50), (0.80, 0.05, 0.98))
    log(a, (3.55, 1.02, -0.18), (3.52, 0.095, 1.34), 0.046, 0.038, "RedWood", "stay", sides=(8, 6, 4), seg=0.4, bow=0.008, rough=0.005, tone=0.5)
    tied(a, 3.52, 0.05, 1.27, "staytie", 0.072)
    a.ucx_beam((3.55, 0.95, 0.0), (3.527, 0.31, 0.93), 0.042, 6)
    spoil(a, [(0.5, -0.02), (1.5, 0.02), (2.5, 0.0), (3.5, 0.01)], "foot")
    soil(a, 0.34, 0.75)


# The drum. Documented: war drums hung in a frame or laid on a stand, carried on a pole by two men while a third beat them; ox hide nailed with iron. The size and the stand are ours.
def war_drum(a):
    """A large drum on a low stand, its hides to -Y and +Y, 1.8 m high. A cloth against the dew is thrown back over it, the sticks lie on the stand, the pole that carries it on the
    ground. For signals that one hears over a whole valley; SM_RoomDrum_A of the fort is the smaller one in a tall frame."""
    crisp(a, 45)
    g, k, half, high = rng(a.name), 0.90, 0.56, 1.20
    R = np.array([[1, 0, 0], [0, 0, 1], [0, -1, 0.0]])
    prof = [(0.4500, -0.545), (0.4950, -0.45), (0.5350, -0.31), (0.5600, -0.15), (0.5680, 0.0), (0.5600, 0.15), (0.5350, 0.31), (0.4950, 0.45), (0.4500, 0.545)]
    lathe(a, prof, "RedWoodDark", sides=(48, 18, 10), caps=(False, False), tone=0.55)
    V = a.V[-1]
    a.mask[-1][:, 2] = np.clip(0.50 + 0.25 * fbm(V * [6, 6, 1.0], 1.2, 3, 4), 0.05, 1)
    for s in (-1, 1):
        start = len(a.V)
        drum_hide(a, s)
        moved(a, start, np.diag([k, k, k]), (0, 0, s * (half - 0.43 * k)))
        for row, off in ((0.0, 0.0), (0.5, 0.045)):        # two rows of nails
            for j in range(34):
                t = FULL * (j + row) / 34
                r = 0.4785 + off * 0.22
                rock(a, (r * math.cos(t), r * math.sin(t), s * (half - 0.052 - off)), (0.026, 0.026, 0.026), "IronForged", ("nail", s, row, j), (1, 1, 1), cuts=0, rough=0)
    for i in range(len(a.V)):
        a.V[i] = a.V[i] @ R.T + [0, 0, high]
    for k, y in enumerate((-0.27, 0.27)):                  # two rope slings go round it, the pole for two men goes through their loops
        w = np.linspace(0, FULL, 41)
        r = float(np.interp(abs(y), [0.0, 0.15, 0.31], [0.568, 0.560, 0.535])) + 0.013
        rope(a, np.stack([r * np.cos(w), 0 * w + y + 0.01 * np.sin(w * 2), high + r * np.sin(w)], -1), 0.014, ("sling", k), mat="RedCord", smooth=False, caps=(False, False))
    for y in (-0.31, 0.31):                                # the stand: two crossed frames under the belly, tied by long rails
        for s in (-1, 1):
            timber(a, (s * 0.62, y, 0.0), (-s * 0.50, y + 0.004 * s, 0.985), 0.085, 0.095, "RedWood", ("cross", y, s), bevel=0.010, wear=0.004, seg=0.25)
        lashing(a, (0.045, y, 0.545), (1, 0, 0.9), 0.088, 5, 0.010, ("crosslash", y), cross=(1, 0, -0.9))
        timber(a, (-0.58, y, 0.155), (0.58, y, 0.155), 0.070, 0.070, "RedWood", ("low", y), bevel=0.008, wear=0.003, seg=0.3)
    for s in (-1, 1):
        timber(a, (s * 0.500, -0.50, 0.905), (s * 0.500, 0.50, 0.905), 0.080, 0.090, "RedWood", ("rail", s), bevel=0.010, wear=0.004, seg=0.3)
        timber(a, (s * 0.545, -0.44, 0.2235), (s * 0.545, 0.44, 0.2235), 0.060, 0.070, "RedWood", ("foot", s), bevel=0.008, wear=0.003, seg=0.3)      # they lie on the ends of the low bars
        for y in (-0.31, 0.31):
            lashing(a, (s * 0.545, y, 0.190), unit((1.0, 1.0, 0)), 0.082, 3, 0.008, ("footlash", s, y), cross=unit((1.0, -1.0, 0)))
    for j, (x, z, q) in enumerate(((0.500, 0.968, 0.04), (0.545, 0.966, -0.05))):      # the sticks
        log(a, (x - 0.03 * j, -0.62 + 0.05 * j, z), (x + q, -0.10 + 0.06 * j, z), 0.017, 0.021, "RedWoodNew", ("stick", j), sides=(8, 6, 4), seg=0.2, bow=0, rough=0.001, tone=0.45)
    y_, r_ = np.array([v for _, v in prof]), np.array([r for r, _ in prof])

    def body(P):                                           # the drum as it is, with its ropes
        away = P[..., [0, 2]] - [0, high]
        r = np.linalg.norm(away, axis=-1)
        y = np.abs(P[..., 1])
        least = np.interp(P[..., 1], y_, r_) + 0.007 + 0.028 * np.exp(-((y - 0.27) / 0.026) ** 2)
        inside = (r < least) & (y < 0.55)
        Q = P.copy()
        Q[..., 0] = np.where(inside, away[..., 0] / np.maximum(r, 1e-6) * least, P[..., 0])
        Q[..., 2] = np.where(inside, high + away[..., 1] / np.maximum(r, 1e-6) * least, P[..., 2])
        return Q
    size, n, m = (0.96, 2.10), 49, 105                       # thrown over it: long at -X, where it hangs over the rail, short on the other side, and with more width than the drum needs
    U, V = np.meshgrid(np.linspace(0, size[0], n), np.linspace(0, size[1], m), indexing="ij")
    turn = -2.00 + (V + 0.10 * np.sin(U * 5 + 1)) / 0.62      # its way round the drum, 0 is the top
    q = np.stack([U * 1.6, V * 0.7, 0 * U + 3], -1)
    r = 0.625 + 0.050 * np.sin(U * 26 + 2.2 * noise(q, 1.0, 3)) + 0.05 * noise(q, 2.2, 4)
    P = np.stack([r * np.sin(turn), -0.40 + U * 0.80 + 0.05 * np.sin(V * 2.6) + 0.02 * noise(q, 1.7, 8), high + r * np.cos(turn)], -1)
    hang = turn < -1.45                                     # over the rail it falls straight down
    P[..., 0] = np.where(hang, -0.620 - 0.02 * np.sin(U * 26), P[..., 0])
    P[..., 2] = np.where(hang, high + 0.625 * math.cos(1.45) - (-1.45 - turn) * 0.62, P[..., 2])
    rails = [box_solid((s * 0.500, 0, 0.905), (0.041, 0.50, 0.046), r=0.008) for s in (-1, 1)]
    P = drape(P, size, (), Fall(0.02, (body, *rails), 0.92), (90, 70, 60), 0.030, 0.25, sewn_widths((0.4, 0.8), size=size, key="drum", uneven=0.035), None, 3)
    N = np.cross(np.gradient(P, axis=0), np.gradient(P, axis=1))
    lay(a, P, size, "RedOld", (0.4, 0.95), 0.5, key="cover", flip=bool((N * (P - [0, 0, high]) * [1, 0, 1]).sum() < 0), mud=0.10)
    pole(a, (-1.32, 0.66, 0.045), (1.30, 0.76, 0.045), 0.045, 0.040, "carry", seg=0.5, sides=9)
    soil(a, 0.24, 0.7)
    a.ucx_box((0, 0, 0.90), (1.16, 1.02, 1.76))


# Carts. Documented: carts with two high wheels and an ox belong to the roads round the capital; whether any army of that time had carts is not known, and one old writer says that there were none:
# loads went on horses and on backs. The game needs them, so this is a guess: a light cart of the plain, drawn by men, wheels of seven felloes.
def wheel(a, centre, axis, key, R=0.56, spokes=14, gone=(), rim=range(7), deep=0.082, thick=0.070, hub=True):
    """A wheel of seven curved pieces, two spokes each, and a turned nave."""
    e1, e2 = frame(axis)
    ax, centre, g = unit(axis), np.asarray(centre, float), rng(a.name, key, "wheel")
    out = lambda t: math.cos(t) * e1 + math.sin(t) * e2
    bevel = 0.010
    ring = np.array([(-deep / 2 + bevel, -thick / 2), (deep / 2 - bevel, -thick / 2), (deep / 2, -thick / 2 + bevel), (deep / 2, thick / 2 - bevel), (deep / 2 - bevel, thick / 2), (-deep / 2 + bevel, thick / 2), (-deep / 2, thick / 2 - bevel), (-deep / 2, -thick / 2 + bevel)])
    around = np.r_[0, np.cumsum(np.linalg.norm(np.diff(np.vstack([ring, ring[:1]]), axis=0), axis=1))]
    for k in rim:
        t = np.linspace(k, k + 1, 7) * FULL / 7 + np.array([0.004, 0, 0, 0, 0, 0, -0.004])
        slip = g.uniform(-.003, .003, 2)
        P = np.stack([centre + (R - deep / 2 + slip[0] + ring[:, :1]) * out(q) + (ring[:, 1:] + slip[1]) * ax for q in t])
        worn = 1 + 0.010 * noise(P, 9.0, 3)
        P = centre + (P - centre) * worn[..., None]
        if np.cross(P[0, 1] - P[0, 0], P[0, 2] - P[0, 1]) @ (P[1, 0] - P[0, 0]) < 0:
            P = P[:, ::-1]
        uv = hata_mesh.grain_uv("RedWood", ((t - t[0]) * R)[:, None], (around - around[-1] / 2)[None] * 0.5, (a.name, key, k))
        a.loft(P, quad_uv(uv), "RedWood", tone=g.uniform(0.30, 0.70))
    for k in range(spokes):
        if k in gone:
            continue
        d = out((k + 0.5) * FULL / spokes)
        timber(a, centre + 0.055 * d, centre + (R - deep + 0.006) * d, 0.048, 0.030, "RedWood", (key, "spoke", k), up=ax, bevel=0.005, wear=0.002, seg=0.2, tone=g.uniform(0.3, 0.7))
    if hub:
        start = len(a.V)
        lathe(a, [(0.050, -0.150), (0.066, -0.145), (0.070, -0.110), (0.088, -0.060), (0.096, 0.0), (0.088, 0.060), (0.070, 0.110), (0.066, 0.145), (0.050, 0.150)], "RedWoodDark", sides=(16, 9, 6), tone=0.4)
        for z in (-0.125, 0.125):
            q = np.linspace(0, FULL + 0.2, 17)
            tube(a, np.stack([0.071 * np.cos(q), 0.071 * np.sin(q), 0 * q + z], -1), 0.0065, "IronForged", (key, "band", z), 5, caps=(False, False))
        moved(a, start, np.stack([e1, e2, ax], -1) if np.cross(e1, e2) @ ax > 0 else np.stack([e2, e1, ax], -1), centre)


def cart_body(a, shafts=2.35, boards=None, rails=True, sprung=()):
    """Frame, floor and side rails. Wheels stand at x = 0, the shafts point to +X."""
    g = rng(a.name, "body")
    for s in (-1, 1):
        timber(a, (-1.18, s * 0.40, 0.655), (shafts, s * (0.40 if shafts < 1.6 else 0.36), 0.655 if shafts < 1.6 else 0.60), 0.075, 0.095, "RedWood", ("shaft", s), bevel=0.010, wear=0.005, seg=0.3)
    timber(a, (0, -0.80, 0.56), (0, 0.80, 0.56), 0.085, 0.085, "RedWoodDark", "axle", bevel=0.012, wear=0.003, seg=0.3)
    for x in (-1.10, -0.42, 0.42, 1.08):
        timber(a, (x, -0.50, 0.718), (x, 0.50, 0.718), 0.060, 0.045, "RedWoodDark", ("bearer", x), bevel=0.006, wear=0.003, seg=0.3)
    for k in range(7):
        if k in sprung:
            continue
        y = -0.435 + 0.145 * k
        timber(a, (-1.20 + g.uniform(-.02, .02), y, 0.752), (1.18 + g.uniform(-.02, .02), y, 0.752), 0.138, 0.022, "RedWood", ("floor", k), bevel=0.004, wear=0.003, seg=0.35, tone=g.uniform(0.25, 0.75))
    if rails:
        for s in (-1, 1):
            for x in (-1.10, -0.37, 0.37, 1.08):
                timber(a, (x, s * 0.500, 0.66), (x, s * 0.535, 1.10), 0.042, 0.036, "RedWood", ("stake", s, x), bevel=0.005, wear=0.002, seg=0.3)
            for z in (0.90, 1.055):
                pole(a, (-1.24, s * (0.512 + 0.05 * (z - 0.9)) - s * 0.036, z), (1.22, s * (0.512 + 0.05 * (z - 0.9)) - s * 0.036, z + 0.01), 0.022, 0.018, ("siderail", s, z), "RedWood", 7, seg=0.5)
            for x in (-1.10, 1.08):
                lashing(a, (x, s * 0.505, 1.055), (0, 0, 1), 0.034, 3, 0.006, ("raillash", s, x), cross=(1, 0, 0))


def straw_bale(a, key, at, yaw=0.0, flat=0.182, roll=0.0, tilt=None, loose=True):
    """A bale of rice as in the castle town, in the straw of this kit."""
    start = len(a.V)
    bale(a, key, (0, 0, 0), 0.0, flat, roll, loose)
    rename(a, {"StrawGold": "RedStraw"})
    moved(a, start, turned(yaw) if tilt is None else tilt, at)


def supply_cart(a):
    """A cart with fourteen bales and what the cooks need, the shafts propped up on a stick. 1.65 m high, one can hide behind it."""
    crisp(a, 42)
    g = rng(a.name)
    cart_body(a)
    for s in (-1, 1):
        wheel(a, (0, s * 0.665, 0.56), (0, s, 0), ("wheel", s))
        tube(a, [(0, s * 0.805, 0.50), (0, s * 0.805, 0.63)], 0.010, "RedWoodNew", ("pin", s), 6)
        blk = turned(0, 0.35)
        hata_mesh.timber(a, (0.45, s * 0.665 - 0.07, 0.055), (0.45, s * 0.665 + 0.07, 0.055), 0.16, 0.11, "RedWood", ("chock", s), bevel=0.02, tone=0.4)
    timber(a, (2.22, -0.50, 0.63), (2.22, 0.50, 0.63), 0.052, 0.052, "RedWoodDark", "yoke", bevel=0.010, wear=0.004, seg=0.3)
    log(a, (2.05, 0.05, -0.04), (2.12, 0.0, 0.62), 0.028, 0.024, "RedWood", "prop", sides=(7, 5, 4), seg=0.3)
    for k in range(5):
        straw_bale(a, ("one", k), (-0.86 + 0.425 * k, g.uniform(-.03, .03), 0.763), math.pi / 2 + g.uniform(-.06, .06))
    for k in range(4):
        straw_bale(a, ("two", k), (-0.65 + 0.425 * k, g.uniform(-.04, .04), 1.105), math.pi / 2 + g.uniform(-.07, .07))
    straw_bale(a, "three", (-0.42, 0.02, 1.440), math.pi / 2 + 0.05)
    # a bundle of banners that are not up yet, wrapped, across the load
    for k in range(7):
        y, z = 0.10 + 0.042 * (k % 4) + 0.02 * (k // 4), 1.462 + 0.036 * (k // 4)
        culm(a, (-0.02 + 0.02 * k, y, z), (1.95 + g.uniform(-.12, .12), y + g.uniform(-.03, .03), z - 0.17 + g.uniform(-.01, .02)), 0.017, 0.012, ("poles", k), sides=6, bow=0.002, tone=g.uniform(0.4, 0.7))
    q = np.linspace(0, FULL, 15)
    x = np.linspace(0.06, 0.98, 13)
    R = np.stack([np.stack([0 * q + v, 0.165 + (0.105 + 0.012 * math.sin(v * 19)) * np.cos(q), 1.512 - 0.082 * v + (0.066 + 0.010 * math.sin(v * 17 + 1)) * np.sin(q)], -1) for v in x])
    R = R + 0.022 * noise(R * [1, 2, 2], 5.0, 3)[..., None] * [0, 1, 1] - 0.012 * np.exp(-((x[:, None, None] - np.array([0.16, 0.52, 0.88])) ** 2).min(-1) / 0.0011)[..., None] * (R - R.mean(1, keepdims=True)) / 0.09
    R[:, -1] = R[:, 0]
    ribbon(a, R, "RedWorn", np.clip(0.5 + 0.12 * noise(R, 6.0, 5), 0, 1), flip=True, uv=np.stack(np.broadcast_arrays((0.45 + x[:, None] * 0.5) / WIDE, (1.0 + 0.10 * q[None]) / HIGH), -1))
    for k, v in enumerate((0.16, 0.52, 0.88)):
        rope(a, np.stack([0 * q + v, 0.165 + 0.118 * np.cos(q), 1.512 - 0.082 * v + 0.080 * np.sin(q)], -1), 0.007, ("wrap", k), mat="RedCord", smooth=False, caps=(False, False))
    for k, v in enumerate((-0.62, 0.36)):                  # ropes over the load
        rope(a, [(v, -0.52, 0.92), (v, -0.440, 1.14), (v, -0.415, 1.38), (v, -0.20, 1.475 if k else 1.60), (v, 0.0, 1.478 if k else 1.82 - 0.17), (v, 0.415, 1.38), (v, 0.440, 1.14), (v, 0.52, 0.92)], 0.010, ("tie", k), mat="RedCord")
    tub(a, (-1.02, 0.02, 1.108), 0.115, 0.135, 0.22, "pail", 14, "RedWood", hoops=(0.25, 0.75), hoop="RedBamboo")
    soil(a, 0.42, 0.75)
    a.ucx_box((0.0, 0, 1.10), (2.42, 1.10, 1.06))
    for s in (-1, 1):
        a.ucx_box((0, s * 0.665, 0.56), (1.02, 0.14, 1.10))
    a.ucx_box((1.72, 0, 0.62), (1.15, 0.90, 0.12))


def spilled(a, centre, reach, key, count=260):
    """Rice in the husk that ran out: a low heap and single grains. Not a thing to stumble over."""
    from room_kit_lime import heap
    top = heap(a, (*centre, 0.0), reach[0], reach[1], reach[2], "RedGrain", (key, "heap"), 6, 20, 1.2, 0.55, 0.4)
    g = rng(a.name, key, "grain")
    x, y = centre[0] + g.normal(0, reach[0] * 0.85, count), centre[1] + g.normal(0, reach[1] * 0.85, count)
    z = np.maximum(top(x, y), 0.0) + 0.002
    d = np.stack([g.normal(0, 1, count), g.normal(0, 1, count), g.uniform(0, 0.4, count)], -1)
    blades(a, np.stack([x, y, z], -1), d, 0.011, 0.0052, "RedGrain", (key, "grains"), droop=0.0, tone=0.7)


def burst(a, key, at, yaw):
    """A bale that has split: half empty, its straw spread."""
    g, start = rng(a.name, key, "burst"), len(a.V)
    n, m = 13, 16
    s, t = np.linspace(-1, 1, n), np.linspace(0, FULL, m, endpoint=False)
    prof = 0.195 * (1 - 0.40 * np.abs(s) ** 9) * (1 - 0.30 * smoothstep(-0.2, 1.0, s))
    P = np.stack(np.broadcast_arrays(0.37 * s[:, None], prof[:, None] * np.cos(t)[None] * 1.15, prof[:, None] * np.sin(t)[None]), -1)
    P[..., 2] = np.maximum(P[..., 2], -0.10) * (1 - 0.35 * smoothstep(-0.2, 1.0, s))[:, None] + 0.10
    P[..., 1:] *= 1 + 0.10 * fbm(P * [1, 3, 3] + g.uniform(0, 40), 5.0, 2, 3)[..., None]
    a.loft(P, quad_uv(np.stack(np.broadcast_arrays(np.linspace(0, 1.38, m + 1)[None], 0.37 * s[:, None] / 0.91), -1)), "RedStraw", tone=0.36)
    c = 70
    blades(a, np.stack([0.34 + 0.05 * g.random(c), g.normal(0, .09, c), 0.05 + 0.10 * g.random(c)], -1), np.stack([1.0 + 0 * g.random(c), g.normal(0, .55, c), g.normal(0.05, .30, c)], -1), g.uniform(0.10, 0.30, c), 0.012, "RedStraw", (key, "straw"), droop=0.5)
    q = np.linspace(0, FULL, 13)
    for k, b in enumerate((-0.62, -0.21)):
        rope(a, np.stack([0 * q + 0.37 * b, 0.215 * np.cos(q), np.maximum(0.193 * np.sin(q), -0.095) + 0.102], -1), 0.009, (key, "rope", k), mat="RedCord", smooth=False, caps=(False, False))
    moved(a, start, turned(yaw), at)


def cart_over(a):
    """The cart on its side, its floor like a wall along X, 1.5 m high: whoever charges runs into it once. Bales lie before the open side (-Y). The middle of the mesh is its pivot, as
    the marker of a cover needs it."""
    crisp(a, 42)
    g = rng(a.name)
    cart_body(a, 1.42, sprung=(5,))
    for s in (-1, 1):
        wheel(a, (0, s * 0.665, 0.56), (0, s, 0), ("wheel", s), gone=() if s < 0 else (3, 4))
        tube(a, [(0, s * 0.805, 0.50), (0, s * 0.805, 0.63)], 0.010, "RedWoodNew", ("pin", s), 6)
    for s, x in ((-1, 1.42), (1, 1.42)):                   # both shafts broke when it went over
        for j in range(9):
            y, z = s * 0.40 + g.uniform(-.030, .030), 0.655 + g.uniform(-.040, .040)
            hata_mesh.timber(a, (x - 0.03, y, z), (x + g.uniform(0.04, 0.17), y, z), 0.017, 0.012, "RedWoodNew", ("splinter", s, j), bevel=0, taper=0.12, seg=1, wear=0, tone=0.6)
    moved(a, 0, turned(0.0, 0.0, math.radians(83)))       # +Y goes up; what was above looks to -Y
    V = np.concatenate(a.V)
    moved(a, 0, None, (-0.10, 0.60, -0.035 - V[:, 2].min()))
    for k, (x, y, z, yaw, roll) in enumerate(((-0.72, -0.40, 0.0, 0.25, 0.0), (0.02, -0.52, 0.0, -0.30, 0.0), (0.76, -0.36, 0.0, 0.10, 0.0), (-0.36, -0.36, 0.340, 0.05, 0.0), (0.42, -0.34, 0.335, -0.16, 0.0))):
        straw_bale(a, ("bale", k), (x, y, z), yaw)
    burst(a, "burst", (-1.02, -0.76, 0.0), 0.9)
    spilled(a, (-0.72, -0.62), (0.30, 0.22, 0.10), "rice")
    rope(a, [(-1.1, -0.18, 0.02), (-0.75, -0.80, 0.012), (-0.2, -0.92, 0.012), (0.35, -0.82, 0.012), (0.85, -0.90, 0.012), (1.2, -0.55, 0.012)], 0.010, "rope", mat="RedCord")
    timber(a, (0.45, -0.86, 0.022), (1.42, -0.66, 0.026), 0.138, 0.022, "RedWood", "sprung", bevel=0.004, wear=0.003, seg=0.35, tone=0.6)
    soil(a, 0.30, 0.8)
    a.ucx_box((-0.05, -0.13, 0.70), (2.55, 0.36, 1.40))          # floor and rails
    w = np.linspace(0, FULL, 10, endpoint=False)           # both wheels, the upper one is at the height of a head
    a.ucx_hull([(-0.10 + 0.55 * math.cos(v), 0.06 + 0.55 * math.sin(v), z) for v in w for z in (0.0, 1.62)])
    a.ucx_hull([(x, y, z) for x in (-1.08, 1.10) for y, z in ((-0.60, 0.0), (-0.60, 0.34), (-0.10, 0.70), (-0.10, 0.0))])


def cart_pieces(a):
    """What a charge leaves of it: nothing higher than a knee, everybody walks over it."""
    crisp(a, 42)
    g = rng(a.name)
    start = len(a.V)
    wheel(a, (0, 0, 0), (0, 0, 1), "whole", gone=(2, 9))
    moved(a, start, turned(0.4, 0.05, 0.07), (0.92, 0.42, 0.125))
    start = len(a.V)
    wheel(a, (0, 0, 0), (0, 0, 1), "half", gone=(0, 1, 2, 3, 12, 13), rim=(2, 3, 4, 5), hub=True)
    moved(a, start, turned(2.0, 0.10, 0.14), (-1.05, -0.30, 0.150))
    for k in range(3):                                     # felloes and spokes by themselves
        start = len(a.V)
        wheel(a, (0, 0, 0), (0, 0, 1), ("felloe", k), spokes=0, rim=(0,), hub=False)
        moved(a, start, turned(g.uniform(0, 6)), ((-0.3, -1.25, 0.036), (-0.75, 0.62, 0.036), (0.55, -0.95, 0.036))[k])
        settle(a, start)
    for k in range(9):
        x, y, q = g.uniform(-1.4, 1.4), g.uniform(-1.0, 1.0), g.uniform(0, 6.3)
        d, start = np.array([math.cos(q), math.sin(q), 0]) * g.uniform(0.12, 0.20), len(a.V)
        timber(a, np.array([x, y, 0.018 + 0.02 * (k % 3)]) - d, np.array([x, y, 0.018 + 0.03 * (k % 2)]) + d, 0.048, 0.030, "RedWood", ("spoke", k), bevel=0.005, wear=0.002, seg=0.2)
        settle(a, start)
    for s, (x, y, q, l) in enumerate(((-0.25, 0.35, 0.22, 2.1), (0.30, -0.50, -0.38, 1.7))):          # the two long beams
        d = np.array([math.cos(q), math.sin(q), 0]) * l / 2
        timber(a, np.array([x, y, 0.050]) - d, np.array([x, y, 0.055 + 0.05 * s]) + d, 0.075, 0.095, "RedWood", ("beam", s), bevel=0.010, wear=0.005, seg=0.3)
    timber(a, (-0.95, 0.55, 0.048), (0.30, 0.98, 0.145), 0.085, 0.085, "RedWoodDark", "axle", bevel=0.012, wear=0.003, seg=0.3)
    for k in range(8):                                     # boards, some of them broken across
        x, y, q, l = g.uniform(-1.0, 1.0), g.uniform(-0.8, 0.8), g.normal(0.1, 0.7), g.uniform(0.45, 1.25)
        d = np.array([math.cos(q), math.sin(q), 0]) * l / 2
        z, start = 0.085 + 0.024 * k * 0.8, len(a.V)
        rise = g.uniform(-.02, .05)
        timber(a, np.array([x, y, z - 0.05]) - d, np.array([x, y, z + rise]) + d, 0.138, 0.022, "RedWood", ("board", k), bevel=0.004, wear=0.003, seg=0.3, tone=g.uniform(0.25, 0.75))
        for j in range(5):
            o = np.array([-math.sin(q), math.cos(q), 0]) * g.uniform(-.06, .06)
            tip = np.array([x, y, z + rise]) + d + o
            hata_mesh.timber(a, tip - unit(d) * 0.02, tip + unit(d) * g.uniform(0.03, 0.11), 0.018, 0.010, "RedWoodNew", ("tip", k, j), bevel=0, taper=0.15, seg=1, wear=0, tone=0.6)
        settle(a, start)
    burst(a, "b0", (-0.20, -0.72, 0.0), 2.6)
    burst(a, "b1", (0.35, 0.02, 0.0), 0.5)
    burst(a, "b2", (-0.95, 0.20, 0.0), 3.9)
    spilled(a, (-0.40, -0.55), (0.42, 0.34, 0.10), "rice", 300)
    spilled(a, (0.72, 0.06), (0.30, 0.26, 0.08), "rice2", 160)
    c = 110
    blades(a, np.stack([g.normal(0, .7, c), g.normal(0, .5, c), 0.01 + 0.01 * g.random(c)], -1), np.stack([g.normal(0, 1, c), g.normal(0, 1, c), g.uniform(0, 0.2, c)], -1), g.uniform(0.10, 0.32, c), 0.010, "RedStraw", "straw", droop=0.08)
    soil(a, 0.14, 0.7)


# The ground of the banner -------------------------------------------------------------------------------------------------------------------------------
MOUND = (3.0, 1.90, 0.40)                                  # radius at the ground, radius of its top, height


def mound(a):
    """A low round platform of rammed earth, 6 m wide and 0.40 m high, cut sods round its edge, in the middle five stones round the hole for the pole. One walks up everywhere: 20
    degrees. A guess: that a commander stood raised is documented, how high his ground was not."""
    crisp(a, 60)
    g = rng(a.name)
    low, high, top = MOUND
    radii = np.r_[3.30, 3.14, np.linspace(low, 1.88, 12), np.linspace(1.72, 0.32, 8), 0.12]
    t = np.linspace(0, FULL, 97)
    knots, levels = np.array([0, 1.70, 2.00, 2.30, 2.62, 2.86, 3.0, 3.14, 3.30]), np.array([top, top - 0.004, top - 0.045, top - 0.145, 0.098, 0.034, 0.0, -0.05, -0.14])
    around = lambda w: 1 + 0.020 * np.sin(2 * w + 0.7) + 0.013 * np.sin(3 * w + 2.1) + 0.008 * np.sin(7 * w)
    outward = lambda r, w: r * (1 + (around(w) - 1) * smoothstep(1.2, 2.2, r))
    wide = outward(radii[:, None], t[None])
    x, y = wide * np.cos(t)[None], wide * np.sin(t)[None]
    q = np.stack([x, y, 0 * x], -1)
    base = np.interp(radii, knots, levels)[:, None]
    calm = smoothstep(low + 0.05, low - 0.15, radii)[:, None]
    rough = 0.010 * fbm(q, 1.4, 3, 3) + 0.006 * noise(q, 7.0, 4)
    steps = np.zeros_like(x)                               # trodden: heels and wheels have left dents
    for _ in range(46):
        r, w = high * 0.95 * math.sqrt(g.random()), g.uniform(0, FULL)
        steps -= 0.008 * np.exp(-(((x - r * math.cos(w)) / 0.10) ** 2 + ((y - r * math.sin(w)) / 0.07) ** 2))
    z = base + (rough + steps) * calm - 0.10 * smoothstep(0.13, 0.05, radii)[:, None]
    P = np.stack([x, y, z], -1)
    P[:, -1] = P[:, 0]
    tone = np.clip(0.52 + 0.28 * fbm(q, 0.9, 3, 7) + 6 * steps - 0.18 * smoothstep(0.30, 0.10, radii)[:, None] - 0.10 * smoothstep(high, low, radii)[:, None], 0.03, 1)
    ribbon(a, P, "RedEarth", tone, uv=q[..., :2] / 1.3, flip=True)
    a.add(P[-1, :-1], [tuple(range(96))], np.zeros((96, 2)) + 0.3, "RedEarth", tone=0.02)
    for k in range(5):
        w = k * FULL / 5 + 0.3
        rock(a, (0.175 * math.cos(w), 0.175 * math.sin(w), top + 0.018), (0.20, 0.13, 0.12), "RedStone", ("wedge", k), (5, 3, 2), rot=w + math.pi / 2, tone=g.uniform(0.3, 0.6))
    # sods: slabs of turf laid on the slope like shingles, grass still in them
    c = 3400
    w, r = g.uniform(0, FULL, c), high - 0.10 + (low - high + 0.30) * g.random(c)
    keep = noise(np.stack([r * np.cos(w), r * np.sin(w), 0 * w], -1), 1.1, 5) > -0.42
    w, r = w[keep], r[keep]
    zz, r = np.interp(r, knots, levels), outward(r, w)
    out = np.stack([np.cos(w), np.sin(w), 0 * w], -1)
    d = out * g.uniform(0.1, 0.7, (len(w), 1)) + g.normal(0, .35, (len(w), 3)) + [0, 0, 0.75]
    blades(a, np.stack([r * np.cos(w), r * np.sin(w), zz - 0.01], -1), d, g.uniform(0.06, 0.22, len(w)) * (0.6 + 0.5 * g.random(len(w))), 0.011, "RedSod", "sods", droop=0.45, seg=2)
    n = 26
    w, r = g.uniform(0, FULL, n), g.uniform(high * 0.4, low + 0.12, n)
    for k in range(n):
        s = g.uniform(0.03, 0.08)
        zz, far = float(np.interp(r[k], knots, levels)), float(outward(r[k], w[k]))
        rock(a, (far * math.cos(w[k]), far * math.sin(w[k]), zz + s * 0.10), (s, s * 0.8, s * 0.55), "RedStone", ("stone", k), (2, 2, 2), rot=g.uniform(0, 3), tone=g.uniform(0.2, 0.7))
    p = np.linspace(0, FULL, 24, endpoint=False)
    a.ucx_hull([(low * math.cos(v), low * math.sin(v), 0.0) for v in p] + [(high * math.cos(v), high * math.sin(v), top) for v in p] + [(low * math.cos(v), low * math.sin(v), -0.3) for v in p])


# Horses' things -----------------------------------------------------------------------------------------------------------------------------------------
def tether_rail(a):
    """A rail for three horses, 3.8 m along X, 1.05 m high: three posts, a trough, what is left of the hay, droppings, a halter that nobody wears. Horses stand at -Y."""
    crisp(a, 42)
    from room_kit_lime import heap
    g = rng(a.name)
    for k, x in enumerate((-1.75, 0.02, 1.78)):
        fence_post(a, x, 0.0, ("post", k), (g.uniform(-.02, .02), g.uniform(-.02, .02)), 1.24 + 0.05 * k, 0.062, tip=False)
        tied(a, x, 0.03, 1.02, ("tie", k), 0.090)
    log(a, (-1.98, 0.108, 1.03), (1.98, 0.112, 1.01), 0.052, 0.044, "RedWood", "rail", sides=(9, 6, 4), seg=0.35, bow=0.010, rough=0.004, tone=0.62)
    a.ucx_beam((-1.98, 0.11, 1.02), (1.98, 0.11, 1.02), 0.052, 6)
    for k, x in enumerate((-1.05, 0.72)):                  # turns of rope where a horse was, or is: its line starts here
        for j in range(4):
            q = np.linspace(0, FULL, 11)
            rope(a, np.stack([0 * q + x + 0.022 * j, 0.11 + 0.056 * np.cos(q), 1.02 + 0.056 * np.sin(q)], -1), 0.008, ("turn", k, j), mat="RedCord", smooth=False, caps=(False, False))
    rope(a, [(0.79, 0.055, 1.02), (0.84, 0.03, 0.80), (0.82, 0.00, 0.52), (0.90, -0.02, 0.30), (0.86, -0.10, 0.10), (0.98, -0.26, 0.015), (1.16, -0.30, 0.012), (1.24, -0.18, 0.012)], 0.008, "empty", mat="RedCord")
    q = np.linspace(0, FULL, 19)
    rope(a, np.stack([1.34 + 0.13 * np.cos(q), -0.14 + 0.09 * np.sin(q), 0.013 + 0.004 * np.sin(q * 3)], -1), 0.008, "halter", mat="RedCord", smooth=False, caps=(False, False))
    # the trough: half a trunk, hollowed out
    s, t = np.linspace(-0.58, 0.58, 9), np.linspace(math.pi, FULL, 11)
    R = np.stack([np.stack([0 * t + v - 0.72, 0.42 + 0.20 * np.cos(t), 0.30 + 0.225 * np.sin(t)], -1) for v in s])
    R = R + 0.008 * noise(R, 5.0, 3)[..., None]
    inner = np.stack([np.stack([0 * t + v * 0.88 - 0.72, 0.42 + 0.155 * np.cos(t), 0.30 + 0.155 * np.sin(t)], -1) for v in s])
    grid = hata_mesh.grain_uv("RedWoodDark", s[:, None], (np.linspace(0, 1, 11)[None] - 0.5) * 0.12, "trough")
    ribbon(a, R, "RedWoodDark", np.clip(0.45 + 0.2 * noise(R * [1, 5, 5], 2.0, 4), 0, 1), uv=grid, flip=True)
    ribbon(a, inner, "RedWoodDark", 0.25, uv=grid)
    for k in (0, -1):
        ribbon(a, np.stack([R[:, k], inner[:, k]]), "RedWoodDark", 0.5, flip=k == 0)
        end = np.stack([R[k], R[k] * [1, 1, 0] + [0, 0, 0.30]])
        ribbon(a, end, "RedWoodDark", 0.45, flip=k != 0, uv=end[..., 1:] / 0.9)
        rim = np.stack([[R[k, 0], R[k, -1]], [inner[k, 0], inner[k, -1]]])
        ribbon(a, rim, "RedWoodDark", 0.5, flip=k != 0)
        lid = np.stack([inner[k], np.stack([inner[k][:, 0], inner[k][:, 1], 0 * inner[k][:, 2] + 0.30], -1)])          # the end wall of the hollow
        ribbon(a, lid, "RedWoodDark", 0.25, flip=k == 0)
    W = np.stack(np.meshgrid(np.linspace(-1.225, -0.215, 5), np.linspace(0.285, 0.555, 3), indexing="ij"), -1)
    ribbon(a, np.concatenate([W, 0 * W[..., :1] + 0.232], -1), "RedEye", 0.4)
    for x in (-1.12, -0.32):
        timber(a, (x, 0.22, 0.045), (x, 0.62, 0.045), 0.09, 0.09, "RedWood", ("cradle", x), bevel=0.012, wear=0.004, seg=0.3)
    a.ucx_box((-0.72, 0.42, 0.16), (1.16, 0.40, 0.32))
    # hay
    top = heap(a, (0.95, 0.48, 0.0), 0.44, 0.26, 0.13, "RedStraw", "hay", 6, 18, 1.1, 0.45, 0.2)
    c = 420
    x, y = 0.95 + g.normal(0, 0.28, c), 0.48 + g.normal(0, 0.17, c)
    blades(a, np.stack([x, y, np.maximum(top(x, y), 0) + 0.004], -1), np.stack([g.normal(0, 1, c), g.normal(0, 1, c), g.uniform(-0.1, 0.55, c)], -1), g.uniform(0.12, 0.34, c), 0.007, "RedStraw", "haystalks", droop=0.30)
    c = 170
    blades(a, np.stack([g.uniform(-2.0, 2.0, c), g.normal(-0.75, 0.42, c), 0 * np.arange(c) + 0.008], -1), np.stack([g.normal(0, 1, c), g.normal(0, 1, c), g.uniform(0, 0.12, c)], -1), g.uniform(0.08, 0.28, c), 0.007, "RedStraw", "litter", droop=0.06)
    for k, (cx, cy) in enumerate(((-1.02, -1.75), (0.92, -1.62))):
        for j in range(9):
            w, r = g.uniform(0, FULL), 0.10 * math.sqrt(g.random())
            r *= 0.35 if j > 6 else 1.0                      # the last ones lie on the others
            rock(a, (cx + r * math.cos(w), cy + r * math.sin(w), 0.020 + 0.026 * (j > 6)), (0.062, 0.052, 0.045), "RedEarth", ("dung", k, j), (2, 2, 2), cuts=0, rough=0.10, rot=w, tone=0.12)
    soil(a, 0.26, 0.75)


# The camp -----------------------------------------------------------------------------------------------------------------------------------------------
# Curtains. Documented: lengths of cloth sewn together lying, about 1.5 m high, hung from a rope on poles by loops, with a crest across them. Ours have none, and the piece of four metres follows
# the older curtain of the game (SM_RoomCampCurtain_A).
ROPE = 1.86                                               # where the curtain hangs on its poles; between them the rope sags


def sagging(x):
    return -0.055 * np.sin(np.pi * (np.asarray(x, float) % 2.0) / 2.0) ** 2


def curtain_poles(a):
    """Two poles, at 0 and 2 m, and the rope from 0 to 4 m. The next piece goes on from there; the last one ends at SM_RoomRedCurtainPole_A."""
    crisp(a, 45)
    for k, x in enumerate((0.0, 2.0)):
        curtain_pole(a, x, k)
    x = np.linspace(0, 4, 33)
    rope(a, np.stack([x, 0 * x, ROPE + sagging(x)], -1), 0.0085, "line", mat="RedCord", caps=(False, False))
    soil(a, 0.28, 0.75)
    a.ucx_box((2.0, 0.02, 0.96), (4.0, 0.12, 1.92))


def curtain_pole(a, x, key, y=0.075):
    pole(a, (x, y, -0.40), (x + 0.01, y, 2.10), 0.033, 0.026, ("pole", key), "RedWoodDark", 9, seg=0.4)
    tube(a, [(x, y - 0.012, 1.985), (x + 0.005, y - 0.060, 1.975), (x + 0.005, y - 0.085, 2.015)], 0.0065, "IronForged", ("hook", key), 5)
    rope(a, [(x + 0.004, y - 0.074, 1.985), (x + 0.004, 0.002, ROPE + 0.06), (x, 0.0, ROPE)], 0.007, ("hang", key), mat="RedCord")
    lashing(a, (x, 0.0, ROPE), (1, 0, 0), 0.0085, 5, 0.006, ("knot", key))


def curtain_end(a):
    """The last pole of a row and the line that holds it, pegged at +X."""
    crisp(a, 45)
    curtain_pole(a, 0.0, 0)
    lashing(a, (0.008, 0.075, 1.94), (0, 0, 1), 0.030, 4, 0.0075, "guyknot")
    rope(a, [(0.03, 0.075, 1.94), (0.55, 0.08, 0.98), (1.02, 0.08, 0.10)], 0.0085, "guy", mat="RedCord")
    log(a, (1.10, 0.08, -0.22), (0.99, 0.08, 0.17), 0.021, 0.024, "RedWoodNew", "peg", sides=(7, 5, 4), seg=0.2, tone=0.4)
    lashing(a, (1.018, 0.08, 0.085), (-0.27, 0, 1), 0.026, 3, 0.0085, "pegknot")
    soil(a, 0.28, 0.75)
    a.ucx_beam((0, 0.075, 0), (0.01, 0.075, 2.1), 0.033)


def curtain(kind):
    """The cloth: 4 m along X, 1.6 m high, its pivot at the rope, at the pole of x = 0. A and B hang in full length, C is pushed together towards x = 0 and leaves two metres free."""
    def make(a):
        crisp(a, 60)
        g = rng(a.name)
        mat = {"A": "RedCloth", "B": "RedOld", "C": "RedCloth"}[kind]
        l, h, reach = (4.28, 1.60, 4.0) if kind != "C" else (3.0, 1.60, 1.28)
        n, m = (129, 41) if kind != "C" else (129, 41)
        U, V = np.meshgrid(np.linspace(0, l, n), np.linspace(0, h, m), indexing="ij")
        top = -0.055
        count = 21 if kind != "C" else 17
        at = np.linspace(0, l, count)
        if kind != "C":
            x = at / l * reach
            hold = np.stack([x, 0 * x, top + sagging(x)], -1)
        else:                                               # loops crowded on the rope
            x = 0.03 + (at / l) ** 1.15 * reach
            hold = np.stack([x, np.where(np.arange(count) % 2, 0.045, -0.045), top + sagging(x) - 0.012 * (np.arange(count) % 2)], -1)
        pins = [(u, h, p) for u, p in zip(at, hold)]
        X = np.interp(U, at, hold[:, 0])
        Y = np.interp(U, at, hold[:, 1])
        P = np.stack([X, Y + 0.02 * np.sin(U * 2.1 + V), top + V - h], -1)
        seat = g.uniform(0, 50)

        def push(P, t):                                     # it fills between the poles, and never in the same way
            q = P * [0.6, 0, 0.5] + [seat, 0, 0]
            return np.stack([0 * P[..., 0], -2.0 * noise(q, 1.0, 3) - (0.9 if kind == "A" else 0.4), 0 * P[..., 0]], -1) * smoothstep(0.0, 0.4, t) * (1 if kind != "C" else 0.3)

        def poles(P):                                      # the cloth cannot go through the poles behind it
            near = np.minimum(np.abs(P[..., 0]), np.minimum(np.abs(P[..., 0] - 2.0), np.abs(P[..., 0] - 4.0)))
            return np.where(((near < 0.06) & (P[..., 1] > 0.012))[..., None], P * [1, 0, 1] + [0, 0.012, 0], P)
        P = drape(P, (l, h), pins, Fall(None, (poles,), 0), (170, 100, 50), 0.09, 0.25, sewn_widths((0.4, 0.8, 1.2), "u", size=(l, h), key=a.name, tight=0.98, hem=0.982, uneven=0.014), push, 3)
        half = (n - 1) // 2                                # two lengths, joined where the middle pole stands
        for k, part in enumerate((slice(0, half + 1), slice(half, n))):
            lay(a, P[part], (l / 2, h), mat, ((0.0, 0.8)[k] if kind != "B" else (1.2, 0.4)[k], (0.45, 1.12)[k] - (0.10 if kind == "B" else 0.0)), 0.5, turn=True, key=("half", k), mud=0.0)
            a.mask[-1][:, 0] = np.maximum(a.mask[-1][:, 0], (0.46 * smoothstep(0.34, 0.0, V[part] + 0.20 * noise(np.stack([U[part], V[part], 0 * V[part]], -1), 2.2, 6))).reshape(-1))
        if kind != "C":
            join = P[half] + [0, -0.0035, 0]
            tube(a, join[::2], 0.0032, mat, "join", 5, caps=(False, False), tone=0.3)
        for k, p in enumerate(hold):
            way = np.array([1.0, 0, 0]) if kind != "C" else unit(np.array([0.9, 0.5 * (-1) ** k, 0]))
            loops(a, [p * [1, 0, 1] + [0, 0, -top]], 0.0115, mat, 0.40 + 0.03 * (k % 4), 0.050, 0.062, way=way)
    return make


# Where they sleep. Documented: soldiers of low rank lay on straw and mats, under their straw coats or whatever cloth they had; padded bedding was for the rich. Numbers instead of names on tags:
# from our story.
def sleeping_place(kind):
    """A place in the straw, 1.9 x 0.85 m, the head at +X; over it a tag of wood with a number and nothing else. A, 407: somebody has just thrown his cloth back. B, 408: the cloth is
    folded, the bowl stands upside down. C, 409: the bundle is pushed aside; under it lay a straw rope with seven knots and a long end without. D: as B, its tag hangs the wrong
    way round, so that it may stand there many times."""
    folds = kind in "BD"

    def make(a):
        crisp(a, 50)
        from room_kit_lime import heap
        g = rng(a.name)
        n, m = 41, 21
        X, Y = np.meshgrid(np.linspace(-1.02, 1.02, n), np.linspace(-0.50, 0.50, m), indexing="ij")
        q = np.stack([X, Y, 0 * X + {"A": 0, "B": 0, "C": 4, "D": 9}[kind]], -1)
        worn = 0.03 * np.exp(-((X / 0.8) ** 2 + (Y / 0.3) ** 2)) if folds else 0.055 * np.exp(-((X / 0.75) ** 2 + (Y / 0.26) ** 2) ** 2)
        edge = np.minimum(1.02 - np.abs(X), 0.50 - np.abs(Y)) - 0.07 * (0.6 + noise(q, 3.4, 8)) + 0.03 * noise(q, 9.0, 9)
        H = (0.090 + 0.020 * fbm(q, 2.0, 3, 5) - worn) * smoothstep(-0.02, 0.20, edge) - 0.012
        ribbon(a, np.stack([X, Y, H], -1), "RedStraw", np.clip(0.40 + 0.3 * fbm(q, 3.0, 3, 6), 0.05, 1), uv=np.stack([Y, X], -1) / 0.91, flip=False)
        c = 1500
        x, y = g.uniform(-1.10, 1.10, c), g.uniform(-0.58, 0.58, c)
        z = np.array([H[min(n - 1, int((u + 1.02) / 2.04 * (n - 1) + 0.5)), min(m - 1, int((v + 0.5) * (m - 1) + 0.5))] if abs(u) < 1.02 and abs(v) < 0.5 else 0.0 for u, v in zip(x, y)])
        blades(a, np.stack([x, y, np.maximum(z, 0) + 0.003], -1), np.stack([g.normal(0, 1, c), g.normal(0, 1, c), g.uniform(-0.05, 0.22, c)], -1), g.uniform(0.10, 0.30, c), 0.0065, "RedStraw", "stalks", droop=0.12)
        # a mat over the straw, shorter than the man
        U, V = np.meshgrid(np.linspace(-0.84, 0.90, 29), np.linspace(-0.37, 0.37, 13), indexing="ij")
        i = lambda x, y: (np.clip(((x + 1.02) / 2.04 * (n - 1)).round().astype(int), 0, n - 1), np.clip(((y + 0.5) * (m - 1)).round().astype(int), 0, m - 1))
        lift = blurred(H)[i(U, V)]
        matting = np.stack([U, V + 0.01 * np.sin(U * 5), lift + 0.020 + 0.006 * noise(np.stack([U, V, 0 * U], -1), 4.0, 4)], -1)
        ribbon(a, matting, "RedStraw", np.clip(0.62 + 0.15 * fbm(np.stack([U, V, 0 * U], -1), 3.0, 3, 9) - 0.22 * np.exp(-((V / 0.2) ** 2)), 0, 1), uv=np.stack([V, U], -1) / 0.60)
        ground = lambda x, y: np.where((np.abs(x) < 1.0) & (np.abs(y) < 0.48), blurred(H)[i(x, y)] + 0.036, 0.012)
        # what the head lies on: a bundle of clothes, tied
        t, s, start = np.linspace(0, FULL, 17), np.r_[-1, np.linspace(-1, 1, 11), 1], len(a.V)
        slim = np.r_[0.02, 1 - 0.55 * np.abs(np.linspace(-1, 1, 11)) ** 5, 0.02]
        R = np.stack([np.stack([0.085 * f * np.cos(t) * (1 + 0.05 * np.sin(3 * t + v * 4)), 0 * t + 0.20 * v, 0.118 + 0.058 * f * np.sin(t)], -1) for v, f in zip(s, slim)])
        R = R + 0.010 * noise(R + [0.70 + 0.3 * "ABCD".index(kind), 0, 0], 9.0, 3)[..., None]
        R[:, -1] = R[:, 0]
        ribbon(a, R, "RedRawOld", np.clip(0.5 + 0.2 * noise(R, 7.0, 6), 0, 1), flip=True, uv=np.stack(np.broadcast_arrays((0.8 + 0.20 * s[:, None]) / WIDE, (1.0 + 0.075 * t[None]) / HIGH), -1))
        for k, v in enumerate((-0.10, 0.10)):
            rope(a, np.stack([0.090 * np.cos(t), 0 * t + v, 0.118 + 0.063 * np.sin(t)], -1), 0.0055, ("pillow", k), mat="RedCord", smooth=False, caps=(False, False))
        moved(a, start, turned(0.85 if kind == "C" else 0.0), (0.72, 0.20, -0.004) if kind == "C" else (0.70, 0, 0))
        if kind == "C":                                    # he counted days: seven knots, and a good piece that was still to come
            path = np.array([(0.80, -0.06), (0.76, -0.16), (0.66, -0.20), (0.56, -0.15), (0.50, -0.05), (0.41, -0.01), (0.31, -0.06), (0.24, -0.15), (0.12, -0.17), (0.02, -0.11), (-0.10, -0.08), (-0.24, -0.13), (-0.36, -0.10)])
            P = catmull(np.c_[path, ground(path[:, 0], path[:, 1]) - 0.002], 9)
            P[:, 2] = ground(P[:, 0], P[:, 1]) - 0.002
            rope(a, P, 0.0062, "days", mat="RedStraw", smooth=False)
            run = np.r_[0, np.cumsum(np.linalg.norm(np.diff(P, axis=0), axis=1))]
            for k in range(7):
                c, d = (np.array([np.interp(l, run, P[:, j]) for j in range(3)]) for l in (0.035 + 0.062 * k + 0.006 * (k % 3), 0.055 + 0.062 * k + 0.006 * (k % 3)))
                along = unit(d - c)
                lashing(a, c + [0, 0, 0.002], along, 0.0072, 3, 0.0050, ("knot", k), cross=unit(np.cross([0, 0, 1.0], along)))
                rock(a, c + [0, 0, 0.003], (0.0125, 0.0115, 0.0105), "RedStraw", ("lump", k), (2, 1, 1), cuts=0, rough=0.10, tone=0.55)
        if kind in "AC":                                    # his cloth, thrown back to the feet
            size, nn, mm = (0.95, 1.45), 33, 49
            U, V = np.meshgrid(np.linspace(0, size[0], nn), np.linspace(0, size[1], mm), indexing="ij")
            over = smoothstep(0.55, 1.05, V)
            lie, seat = {"A": (0.0, 0.0), "C": (-0.10, 3.0)}[kind]
            P = np.stack([-0.95 + lie + 0.72 * V * (1 - 0.95 * over) + 0.30 * over + 0.05 * np.sin(U * 6 + seat), -0.42 + 0.86 * U / size[0] + 0.10 * np.sin(V * 3 + seat), 0.16 + 0.10 * over + 0.09 * np.abs(noise(np.stack([U, V, 0 * U + seat], -1), 2.6, 3))], -1)
            P = drape(P, size, (), Fall(ground, (), 0.95), (60, 50, 40), 0.03, 0.25, sewn_widths((0.4, 0.8), size=size, key=("cover", kind) if kind == "C" else "cover", uneven=0.03), None, 3)
            lay(a, P, size, {"A": "RedWorn", "C": "RedRawOld"}[kind], (0.0, 1.20), 0.52, key="cover", flip=False)
        else:
            at, yaw = {"B": ((-0.25, 0.0), 0.06), "D": ((-0.55, 0.05), -0.22)}[kind]
            z = float(blurred(H)[i(np.array([at[0]]), np.array([at[1]]))][0]) + 0.034
            top = folded(a, (*at, z), (0.52, 0.36), 7, {"B": "RedWorn", "D": "RedDeep"}[kind], "cover", yaw, 0.45, thick=0.011)
            if kind == "B":
                lathe(a, [(0.060, 0.0), (0.061, 0.010), (0.056, 0.032), (0.040, 0.050), (0.030, 0.054), (0.030, 0.066), (0.026, 0.066), (0.024, 0.058)], "RedBowl", (-0.25, 0.02, z + top - 0.001), (24, 9, 6), caps=(False, True), tone=0.55)
                for k in (0, 1):
                    start = len(a.V)
                    log(a, (-0.14, -0.10 + 0.012 * k, z + top + 0.004), (0.06, -0.085 + 0.016 * k, z + top + 0.004), 0.0035, 0.0025, "RedWoodNew", ("stick", k), sides=(5, 4, 3), seg=0.2, bow=0, rough=0)
                    settle(a, start)
        # the tag on its stick
        tx, ty = 1.02, {"A": 0.22, "B": -0.18, "C": 0.05, "D": -0.24}[kind]
        log(a, (tx, ty, -0.22), (tx + 0.01, ty, 0.58), 0.012, 0.010, "RedWoodDark", "stick", sides=(6, 5, 4), seg=0.2, bow=0.004, rough=0.002)
        tag(a, (tx - 0.0158, ty + 0.002, 0.44), {"A": "四百零七", "B": "四百零八", "C": "四百零九", "D": ""}[kind], "tag", -math.pi / 2)
        for k in (0, 1) if kind == "A" else ():            # his sandals wait beside the straw
            from room_kit_town import sandal
            s0 = len(a.V)
            sandal(a, k, 0.235, 0.12 - 0.3 * k)
            moved(a, s0, None, (-0.42 + 0.12 * k, -0.66 - 0.02 * k, 0.007))
        soil(a, 0.10, 0.5)
    return make


def blurred(H):
    """A height field with its small bumps taken off."""
    K = np.pad(H, 1, mode="edge")
    return (K[:-2, 1:-1] + K[2:, 1:-1] + K[1:-1, :-2] + K[1:-1, 2:] + 2 * H) / 6


def tag(a, centre, text, key, yaw=0.0, size=(0.062, 0.215)):
    """A slip of cedar with a number in ink, hung from a string. It looks to -Y before it is turned."""
    start = len(a.V)
    w, h = size
    timber(a, (0, 0, -h / 2), (0, 0, h / 2), w, 0.007, "RedWoodNew", (key, "slip"), up=(0, 1, 0), bevel=0.0015, wear=0.0008, seg=0.08, tone=0.55)
    P = np.stack([np.stack([np.full(5, x), np.full(5, -0.0036), np.linspace(-h / 2, h / 2, 5)], -1) for x in np.linspace(-w / 2, w / 2, 5)])
    each = min(0.046, (h - 0.045) / max(len(text), 1) / 1.08)
    if text:
        written(a, text, on_cloth(P, size, 0.0007), (w / 2, h - 0.030 - each / 2), each, "RedInk", (key, "ink"), kind="flat", bold=1.25)
    tube(a, [(0, 0.004, h / 2 - 0.012), (0.0, 0.012, h / 2 + 0.022), (0, 0.022, h / 2 + 0.030)], 0.0016, "RedCord", (key, "string"), 4)
    moved(a, start, turned(yaw), centre)


# The table of the empty village: they got up from it. The pieces are of the time: lacquered bowls of the plainest kind, a low board, an iron pot; that a farmhouse ate from one board is a guess.
def bowl(a, x, y, z, key, full=0.7, r=0.060, mat="RedBowl", tilt=None, chip=False):
    g, start = rng(a.name, key, "bowl"), len(a.V)
    lathe(a, [(0.024, 0.004), (0.027, 0.0), (0.030, 0.0), (0.0295, 0.011), (0.040, 0.015), (0.054, 0.032), (r, 0.056), (r + 0.0005, 0.063), (r - 0.002, 0.0645), (r - 0.0045, 0.062), (r - 0.006, 0.054), (0.047, 0.034), (0.033, 0.021), (0.010, 0.017)], mat, sides=(26, 10, 6), caps=(True, True), tone=g.uniform(0.35, 0.65))
    if chip:                                               # a piece of the rim is gone, at the side where a child drinks
        V = a.V[-1]
        turn, far = np.arctan2(V[:, 1], V[:, 0]), np.hypot(V[:, 0], V[:, 1])
        gone = np.clip(1 - np.abs(turn + 1.2) / 0.30, 0, 1) ** 0.6 * (V[:, 2] > 0.045) * (far > r - 0.012)
        V[:, 2] -= 0.0115 * gone
        a.mask[-1][:, 2] = np.where(gone > 0.05, 0.95, a.mask[-1][:, 2])
    if full:
        h = 0.017 + 0.040 * full
        rr = float(np.interp(h, [0.017, 0.021, 0.034, 0.054, 0.062], [0.010, 0.033, 0.047, r - 0.006, r - 0.0045])) + 0.001
        t = np.linspace(0, FULL, 21)
        S = np.stack([np.stack([rr * f * np.cos(t), rr * f * np.sin(t), h + 0.0030 * noise(np.stack([f * np.cos(t) * 3, f * np.sin(t) * 3, 0 * t + g.uniform(0, 30)], -1), 1.5, 3) * (f < 0.97) + 0.002 * (f > 0.97)], -1) for f in (0.02, 0.35, 0.7, 0.93, 1.0)])
        S[:, -1] = S[:, 0]
        ribbon(a, S, "RedGruel", 0.55, uv=S[..., :2] * 4, flip=False)
        c = 26                                             # grains of millet and a leaf or two
        w, q = rr * 0.9 * np.sqrt(g.random(c)), g.uniform(0, FULL, c)
        for k in range(c):
            rock(a, (w[k] * math.cos(q[k]), w[k] * math.sin(q[k]), h + 0.0012), (0.007, 0.0055, 0.004), "RedGruel" if k % 6 else "RedSod", ("grain", key, k), (1, 1, 1), cuts=0, rough=0.05, rot=q[k], tone=0.75)
    moved(a, start, turned(g.uniform(0, 6)) if tilt is None else tilt, (x, y, z))


def chopsticks(a, x, y, z, yaw, key, apart=0.006):
    d, o = np.array([math.cos(yaw), math.sin(yaw), 0]), np.array([-math.sin(yaw), math.cos(yaw), 0])
    for k in (0, 1):
        p = np.array([x, y, z + 0.0035]) + o * apart * (2 * k - 1)
        log(a, p - d * 0.115, p + d * 0.115 + o * 0.004 * k, 0.0036, 0.0022, "RedWoodDark", ("chop", key, k), sides=(6, 4, 3), seg=0.2, bow=0, rough=0, tone=0.5)


def table(a):
    """A meal that nobody began: a low board of 1.30 x 0.62 m, five bowls of millet gruel, the smallest with a chip in its rim, the pot still full. They rose minutes ago; steam is for the engine."""
    crisp(a, 45)
    g = rng(a.name)
    top = 0.262
    for k in range(3):
        timber(a, (-0.65 + g.uniform(-.006, .006), -0.205 + 0.205 * k, top - 0.013), (0.65 + g.uniform(-.006, .006), -0.205 + 0.205 * k, top - 0.013), 0.202, 0.026, "RedWoodDark", ("board", k), bevel=0.004, wear=0.003, seg=0.25, tone=g.uniform(0.45, 0.65))
    for s in (-1, 1):
        timber(a, (s * 0.50, -0.27, 0.118), (s * 0.50, 0.27, 0.118), 0.034, 0.236, "RedWoodDark", ("leg", s), bevel=0.005, wear=0.003, seg=0.25)
    timber(a, (-0.485, 0.0, 0.13), (0.485, 0.0, 0.13), 0.030, 0.055, "RedWoodDark", "stretcher", bevel=0.004, wear=0.002, seg=0.3)
    for k, (x, y, full, yaw) in enumerate(((-0.46, -0.20, 0.75, 0.1), (-0.05, -0.215, 0.62, -0.2), (-0.50, 0.19, 0.80, 3.3), (0.02, 0.21, 0.70, 2.9))):
        bowl(a, x, y, top, k, full, 0.060)
        if k != 1:
            chopsticks(a, x + 0.11 * math.cos(yaw + 1.2), y + (0.082 if y < 0 else -0.082) * 0.9, top, yaw, k)
    bowl(a, 0.47, -0.17, top, "child", 0.55, 0.048, tilt=turned(0.6), chip=True)
    chopsticks(a, 0.36, -0.205, top, 1.3, "child", 0.005)
    chopsticks(a, 0.20, -0.36, 0.0, 0.9, "fallen", 0.03)
    chopsticks(a, -0.17, -0.18, top, 1.3, "crossed", 0.010)
    # pot on a ring of straw, ladle in it
    q = np.linspace(0, FULL, 25)
    for k in range(2):
        rope(a, np.stack([0.22 + (0.098 - 0.012 * k) * np.cos(q), 0.03 + (0.098 - 0.012 * k) * np.sin(q), 0 * q + top + 0.011 + 0.012 * k], -1), 0.012, ("ring", k), mat="RedStraw", smooth=False, caps=(False, False))
    s0 = len(a.V)
    lathe(a, [(0.020, 0.0), (0.070, 0.004), (0.112, 0.030), (0.132, 0.070), (0.134, 0.100), (0.126, 0.128), (0.124, 0.136), (0.136, 0.144), (0.136, 0.149), (0.120, 0.147), (0.118, 0.128), (0.126, 0.100), (0.124, 0.080)], "RedPot", sides=(32, 12, 8), caps=(True, False), tone=0.5)
    S = np.stack([np.stack([0.1262 * f * np.cos(q), 0.1262 * f * np.sin(q), 0 * q + 0.098 + 0.004 * noise(np.stack([f * np.cos(q) * 4, f * np.sin(q) * 4, 0 * q], -1), 1.4, 3) * (f < 0.95)], -1) for f in (0.02, 0.4, 0.75, 1.0)])
    S[:, -1] = S[:, 0]
    ribbon(a, S, "RedGruel", 0.5, uv=S[..., :2] * 4)
    for s in (-1, 1):
        w = np.linspace(-0.2, math.pi + 0.2, 9)
        tube(a, np.stack([s * 0.128 + 0 * w, 0.026 * np.cos(w), 0.142 + 0.026 * np.sin(w)], -1), 0.0055, "RedPot", ("ear", s), 6)
    log(a, (0.02, -0.03, 0.075), (0.13, 0.15, 0.285), 0.0075, 0.0085, "RedWoodDark", "ladle", sides=(7, 5, 4), seg=0.1, bow=0.002, rough=0.001, tone=0.5)
    moved(a, s0, turned(0.5), (0.22, 0.03, top + 0.012))
    # a plate of pickles, and the cloth of whoever sat at the end
    lathe(a, [(0.030, 0.0), (0.034, 0.0), (0.062, 0.010), (0.078, 0.020), (0.077, 0.023), (0.060, 0.0145), (0.030, 0.008)], "RedClay", (-0.235, 0.02, top), (26, 10, 6), caps=(True, True), tone=0.5)
    for k in range(9):
        w, r = g.uniform(0, FULL), 0.040 * math.sqrt(g.random())
        block(a, (-0.235 + r * math.cos(w), 0.02 + r * math.sin(w), top + 0.014 + 0.006 * (k > 5)), (0.030, 0.012, 0.009), "RedGrain" if k % 3 else "RedSod", ("pickle", k), 2, 0.003, 0, 0.001, turned(g.uniform(0, 3)))
    folded(a, (0.585, 0.03, top), (0.10, 0.17), 3, "RedRawOld", "rag", 0.3, 0.5, thick=0.006)
    a.ucx_box((0, 0, 0.17), (1.30, 0.62, 0.34))


def stool(a):
    """A low stool that went over when somebody rose: 0.36 x 0.20 m, 0.22 m high. It lies on its long side, its legs towards +Y."""
    crisp(a, 45)
    timber(a, (-0.18, 0, 0.205), (0.18, 0, 0.205), 0.20, 0.030, "RedWoodDark", "seat", bevel=0.006, wear=0.004, seg=0.08, tone=0.62)
    for s in (-1, 1):
        timber(a, (s * 0.150, 0, 0.0), (s * 0.118, 0, 0.195), 0.17, 0.024, "RedWoodDark", ("leg", s), up=(1, 0, 0), bevel=0.004, wear=0.003, seg=0.08, tone=0.45)
    timber(a, (-0.135, 0, 0.095), (0.135, 0, 0.095), 0.022, 0.045, "RedWoodDark", "bar", bevel=0.004, wear=0.002, seg=0.1, tone=0.40)
    moved(a, 0, turned(0.30) @ turned(0, 0, -math.pi / 2), (0, -0.11, 0.1015))
    a.ucx_box((0, 0, 0.10), (0.38, 0.26, 0.20))


# Horses -------------------------------------------------------------------------------------------------------------------------------------------------
# Documented: bones of some 130 horses of the 14th century from Kamakura stood 1.10 to 1.40 m at the withers, the old breed of Kiso stands about 1.30 m: short legs, a deep trunk, a heavy head, a thick
# mane. Armour cloth for horses, small lacquered plates of leather sewn on cloth, has survived from the end of the 16th century on, mostly for show; that one wore it into a charge is a guess.
class Flesh:
    """A body from soft pieces that run into each other: a field of distances on a grid, cut out as a mesh."""

    def __init__(self, xs, ys, zs):
        self.axes = [np.asarray(v, float) for v in (xs, ys, zs)]
        self.D = np.full([len(v) for v in self.axes], 1.0)

    def window(self, low, high):
        cut = [slice(int(np.searchsorted(v, l)), int(np.searchsorted(v, h, "right"))) for v, l, h in zip(self.axes, low, high)]
        return tuple(cut), np.stack(np.meshgrid(*[v[c] for v, c in zip(self.axes, cut)], indexing="ij"), -1)

    def bone(self, points, tall, wide, blend=0.02, side=(0, 1, 0), hollow=False):
        """A limb along points; tall and wide are its half axes in the plane of the limb and across it. hollow: it is taken away instead."""
        points = np.asarray(points, float)
        tall, wide = np.broadcast_to(np.asarray(tall, float), len(points)), np.broadcast_to(np.asarray(wide, float), len(points))
        far = max(tall.max(), wide.max()) + 0.05 + 2 * blend
        cut, P = self.window(points.min(0) - far, points.max(0) + far)
        best = np.full(P.shape[:3], 9.0)
        single = len(points) == 1
        for k in range(max(1, len(points) - 1)):
            p, q = points[k], points[min(k + 1, len(points) - 1)]
            d = unit(q - p) if not single else np.array([1.0, 0, 0])
            length = float(np.linalg.norm(q - p))
            s = np.asarray(side, float)
            s = unit(s - d * (s @ d))
            n = np.cross(s, d)
            o = P - p
            t = np.clip(o @ d / max(length, 1e-6), 0, 1)
            e = min(k + 1, len(points) - 1)
            ra, rb = tall[k] + (tall[e] - tall[k]) * t, wide[k] + (wide[e] - wide[k]) * t
            rest = o - t[..., None] * length * d
            u, v, w, rc = rest @ n, rest @ s, rest @ d, np.minimum(ra, rb)
            a, b = np.sqrt((u / ra) ** 2 + (v / rb) ** 2 + (w / rc) ** 2) + 1e-6, np.sqrt((u / ra ** 2) ** 2 + (v / rb ** 2) ** 2 + (w / rc ** 2) ** 2) + 1e-6
            here = a * (a - 1) / b
            h = np.clip(0.5 + 0.5 * (best - here) / 0.012, 0, 1)
            best = best * (1 - h) + here * h - 0.012 * h * (1 - h)
        D = self.D[cut]
        if hollow:
            h = np.clip(0.5 - 0.5 * (D + best) / blend, 0, 1)
            self.D[cut] = D * (1 - h) - best * h + blend * h * (1 - h)
        else:
            h = np.clip(0.5 + 0.5 * (D - best) / blend, 0, 1)
            self.D[cut] = D * (1 - h) + best * h - blend * h * (1 - h)

    def skull(self, H, d, face, side, blend=0.03):
        """The head from its outline and its sections: H is the poll, d points to the muzzle, face to where the forehead looks. Table SKULL."""
        S = np.arange(-0.10, 0.5605, 0.001)
        near = np.exp(-(np.arange(-24, 25) / 8.0) ** 2)
        even = lambda v: np.convolve(np.pad(np.interp(S, SKULL[:, 0], v), 24, mode="edge"), near / near.sum(), "valid")
        top, low, wide = (even(SKULL[:, k]) for k in (1, 2, 3))
        shape = [even(v) for v in np.array([np.polyfit([-1, -0.5, 0, 0.5, 1], row, 3) for row in SKULL[:, 4:]]).T]
        box = np.array([H + d * s + face * o + side * w for s in (-0.09, 0.53) for o in (-0.15, 0.13) for w in (-0.13, 0.13)])
        cut, P = self.window(box.min(0), box.max(0))
        L = P - H
        s, o, w = L @ d, L @ face, np.abs(L @ side)
        T, B, W = (np.interp(s, S, v) for v in (top, low, wide))
        half = np.maximum((T - B) / 2, 0.003)
        e = np.clip((o - (T + B) / 2) / half, -40, 40)
        q = np.clip(e, -1, 1)
        m = np.clip(sum(np.interp(s, S, c) * q ** (3 - k) for k, c in enumerate(shape)), 0.25, 1.3)
        g = ((w / np.maximum(W * m, 0.003)) ** 2.5 + np.abs(e) ** 2.5) ** 0.4 - 1 + np.maximum(np.maximum(s - 0.502, -0.095 - s), 0) / 0.002       # the table ends there
        rise = np.sqrt(sum(v * v for v in np.gradient(g, *[v[c] for v, c in zip(self.axes, cut)])))
        best = np.clip(g / np.maximum(rise, 4.0), -0.2, 1.0)
        D = self.D[cut]
        h = np.clip(0.5 + 0.5 * (D - best) / blend, 0, 1)
        self.D[cut] = D * (1 - h) + best * h - blend * h * (1 - h)

    def at(self, P):
        """Distance to the body, beyond the grid as at its border."""
        index, part = [], []
        for v, x in zip(self.axes, np.moveaxis(np.asarray(P, float), -1, 0)):
            i = np.clip(np.searchsorted(v, x, "right") - 1, 0, len(v) - 2)
            index.append(i)
            part.append(np.clip((x - v[i]) / (v[i + 1] - v[i]), 0, 1))
        out = 0.0
        for k in range(8):
            c = [(k >> j) & 1 for j in range(3)]
            w = 1.0
            for j in range(3):
                w = w * (part[j] if c[j] else 1 - part[j])
            out = out + w * self.D[index[0] + c[0], index[1] + c[1], index[2] + c[2]]
        return out

    def way(self, P, e=0.006):
        P = np.asarray(P, float)
        return unit(np.stack([self.at(P + e * np.eye(3)[k]) - self.at(P - e * np.eye(3)[k]) for k in range(3)], -1))

    def outside(self, gap):
        """A solid for drape()."""
        def out(P):
            d = self.at(P)
            near = d < gap
            if not near.any():
                return P
            Q = P.copy()
            q = P[near]
            Q[near] = q + self.way(q) * (gap - d[near])[:, None]
            return Q
        return out

    def skin(self):
        """Points and quads of the surface (surface nets), points drawn onto the zero of the field."""
        D = self.D
        inside = D < 0
        cell = np.zeros([n - 1 for n in D.shape], int)
        corner = lambda v, i, j, k: v[i:v.shape[0] - 1 + i, j:v.shape[1] - 1 + j, k:v.shape[2] - 1 + k]
        for c in np.ndindex(2, 2, 2):
            cell += corner(inside, *c)
        used = (cell > 0) & (cell < 8)
        where = np.argwhere(used)
        number = np.full(used.shape, -1)
        number[used] = np.arange(len(where))
        total, count = np.zeros((len(where), 3)), np.zeros(len(where))
        ax = self.axes
        for axis in range(3):
            for c in np.ndindex(2, 2):
                a = np.insert(np.array(c), axis, 0)
                b = a + np.eye(3, dtype=int)[axis]
                i, j = where + a, where + b
                d0, d1 = D[tuple(i.T)], D[tuple(j.T)]
                cross = (d0 < 0) != (d1 < 0)
                t = np.where(cross, d0 / np.where(cross, d0 - d1, 1), 0)[:, None]
                p = np.stack([ax[m][i[:, m]] for m in range(3)], -1)
                q = np.stack([ax[m][j[:, m]] for m in range(3)], -1)
                total += np.where(cross[:, None], p + (q - p) * t, 0)
                count += cross
        V = total / count[:, None]
        faces = []
        for axis in range(3):
            e = np.eye(3, dtype=int)
            u, v = e[(axis + 1) % 3], e[(axis + 2) % 3]
            top = [n - 1 for n in D.shape]
            first = inside[tuple(slice(0, n - 1) if m == axis else slice(1, n - 1) for m, n in enumerate(D.shape))]
            second = inside[tuple(slice(1, n) if m == axis else slice(1, n - 1) for m, n in enumerate(D.shape))]
            at = np.argwhere(first != second)
            leaves = first[tuple(at.T)]
            at = at + (1 - e[axis])
            quad = np.stack([number[tuple((at - u - v).T)], number[tuple((at - v).T)], number[tuple(at.T)], number[tuple((at - u).T)]], -1)
            faces.append(np.where(leaves[:, None], quad, quad[:, ::-1]))
        F = np.concatenate(faces)
        for _ in range(3):
            total, count = np.zeros_like(V), np.zeros(len(V))
            for k in range(4):
                np.add.at(total, F[:, k], V[F[:, (k + 1) % 4]] + V[F[:, (k + 3) % 4]])
                np.add.at(count, F[:, k], 2)
            N = self.way(V)
            step = total / count[:, None] - V
            V = V + 0.5 * (step - N * (step * N).sum(-1, keepdims=True))
            V = V - self.way(V) * self.at(V)[:, None]
        return V, F


STAND = dict(neck=[(0.44, 0, 1.055), (0.70, 0, 1.255), (0.90, 0, 1.445)], head=(0.955, 0, 1.475), look=(0.60, 0.0, -0.80), front=[[(0.40, 0.74), (0.415, 0.47), (0.42, 0.425), (0.415, 0.38), (0.405, 0.19), (0.405, 0.16), (0.44, 0.075)]] * 2,
             hind=[[(-0.50, 1.02), (-0.36, 0.80), (-0.60, 0.47), (-0.602, 0.43), (-0.598, 0.19), (-0.598, 0.16), (-0.560, 0.075)]] * 2, tail=[(-0.70, 0, 1.16), (-0.78, 0, 1.08), (-0.79, 0, 0.80), (-0.76, 0, 0.42)])


# The outline of the head of a small heavy horse, 0.50 m long: how far from the poll; the line of forehead and nose; the line of jaw and chin; half its width; and how wide a section is, from
# the jaw up to the forehead, as shares of that: broad between the eyes, thin at the edge of the jaw, flat on the nose, square at the nostrils.
EYE = 0.160
SKULL = np.array([
    (-0.100, 0.010, 0.000, 0.010, .60, .90, 1.00, .90, .60), (-0.055, 0.045, -0.030, 0.045, .60, .90, 1.00, .90, .60), (-0.020, 0.074, -0.075, 0.062, .60, .88, 1.00, .92, .62), (0.020, 0.086, -0.112, 0.070, .52, .92, 1.02, .98, .66),
    (0.060, 0.090, -0.130, 0.079, .42, .86, 1.00, 1.02, .74), (0.110, 0.090, -0.134, 0.087, .36, .78, .95, 1.04, .80), (0.158, 0.085, -0.124, 0.088, .34, .76, .93, 1.02, .78), (0.200, 0.079, -0.107, 0.079, .34, .78, .97, 1.00, .72),
    (0.245, 0.072, -0.088, 0.066, .38, .82, 1.00, .96, .66), (0.300, 0.064, -0.070, 0.054, .46, .86, 1.00, .94, .62), (0.350, 0.058, -0.061, 0.048, .58, .92, 1.00, .94, .60), (0.390, 0.054, -0.062, 0.049, .66, .96, 1.02, .96, .60),
    (0.425, 0.051, -0.067, 0.053, .66, .94, 1.04, 1.02, .62), (0.450, 0.046, -0.066, 0.053, .62, .90, 1.04, 1.04, .68), (0.470, 0.037, -0.055, 0.049, .62, .90, 1.02, 1.02, .76), (0.486, 0.022, -0.037, 0.040, .70, .92, 1.00, 1.00, .84),
    (0.497, 0.003, -0.018, 0.022, .80, .95, 1.00, 1.00, .90), (0.503, -0.007, -0.009, 0.004, .9, 1, 1, 1, .9), (0.560, -0.007, -0.009, 0.004, .9, 1, 1, 1, .9)])
MOUTH = ((0.4940, -0.0150, 0.004), (0.4890, -0.0160, 0.021), (0.4780, -0.0190, 0.037), (0.4600, -0.0230, 0.048), (0.4350, -0.0275, 0.052), (0.4120, -0.0310, 0.051), (0.3920, -0.0355, 0.048))      # along, out, aside


class Horse:
    """The body of a horse of 1.30 m, its head towards +X, left is +Y. Joints of the legs are (x, z) and stand at the side they belong to; three numbers give the side as well. The head is worked out
    once more on a finer grid; the two skins meet under the rope behind its ears."""

    def __init__(self, pose, lying=False, fine=0.0065):
        self.body = Flesh(np.r_[np.arange(-0.92, 0.80, 0.0205), np.arange(0.80, 1.62, 0.0165)], np.arange(-0.36, 0.36, 0.0165), np.r_[np.arange(0.0, 0.62, 0.0185), np.arange(0.62, 1.72, 0.0195)])
        self.marks = flesh_out(self.body, pose, lying)
        p, reach = self.marks["head"], []
        for s in (-0.10, 0.53):
            reach += [p(s, o, w) for o in (-0.18, 0.14) for w in (-0.15, 0.15)]
        self.low, self.high = np.min(reach, 0), np.max(reach, 0)
        self.fine = Flesh(*[np.arange(l, h, fine) for l, h in zip(self.low, self.high)])
        flesh_out(self.fine, pose, lying)

    def at(self, P):
        P = np.asarray(P, float)
        inside = ((P > self.low + 0.012) & (P < self.high - 0.024)).all(-1)
        return np.where(inside, self.fine.at(P), self.body.at(P))

    way, outside = Flesh.way, Flesh.outside

    def ahead(self, P):
        """How far a point lies on the side of the head: beyond the rope behind the ears, and above the crease between jaw and neck. With the direction in which that grows."""
        d, face = self.marks["d"], self.marks["face"]
        L = P - self.marks["head"](0)
        ways = np.array([unit(d + 0.25 * face), unit(face + 0.30 * d)])
        far = L @ ways.T + np.array([-0.005 / math.hypot(1, 0.25), 0.122 / math.hypot(1, 0.30)])
        k = far.argmin(-1)
        return np.take_along_axis(far, k[..., None], -1)[..., 0], ways[k]

    def skins(self):
        """Body and head: points and quads. Both end at the same line, each 3 mm beyond it, so that no light falls through."""
        for part, sign in ((self.body, 1), (self.fine, -1)):
            V, F = part.skin()
            c = V[F].mean(1)
            gone = sign * self.ahead(c)[0] > 0
            if sign > 0:                                   # the breast may lie on that side as well: only what hangs together with the head goes
                gone &= ((c > self.low) & (c < self.high)).all(-1)
                with_head = np.zeros(len(V), bool)
                with_head[F[gone][np.linalg.norm(c[gone] - self.marks["head"](0.25), axis=1).argmin()]] = True
                while True:
                    more = with_head[F].any(1) & gone
                    if with_head[F[more]].all():
                        break
                    with_head[F[more]] = True
                gone &= with_head[F].any(1)
            keep = ~gone
            border = np.intersect1d(np.unique(F[keep]), np.unique(F[~keep]))
            F = F[keep]
            for _ in range(8):
                far, way = self.ahead(V[border])
                V[border] -= way * np.clip(far - 0.003 * sign, -0.02, 0.02)[:, None]
                V[border] -= self.way(V[border]) * np.clip(self.at(V[border]), -0.02, 0.02)[:, None]
            used, back = np.unique(F, return_inverse=True)
            yield V[used], back.reshape(-1, 4)


def flesh_out(f, pose, lying=False):
    """Puts the horse into a field; returns where its head is."""
    thick = 1.22 if lying else 1.0
    trunk = np.array([(0.60, 0.94, .125, .105), (0.50, 0.94, .215, .165), (0.36, 0.955, .300, .190), (0.15, 0.930, .300, .222), (-0.08, 0.918, .290, .240), (-0.28, 0.945, .270, .228), (-0.46, 0.995, .255, .212), (-0.60, 1.025, .200, .165), (-0.69, 1.04, .115, .095)])
    f.bone(np.stack([trunk[:, 0], 0 * trunk[:, 0], trunk[:, 1]], -1), trunk[:, 2], trunk[:, 3] * thick, 0.03)
    f.bone([(0.44, 0, 1.225), (0.20, 0, 1.212)], [.070, .055], [.050, .050], 0.09)                # withers
    f.bone([(0.10, 0, 1.18), (-0.46, 0, 1.215)], [.035, .040], [.040, .060], 0.08)                 # spine
    for s in (-1, 1):
        f.bone([(0.47, s * .105, 0.93), (0.38, s * .110, 1.16)], [.125, .085], [.072, .040], 0.06)      # shoulder blade
        f.bone([(-0.40, s * .108, 1.125)], .115, .090, 0.10)                                           # point of the hip
        f.bone([(0.585, s * .065, 0.92)], .085, .065, 0.05)                                           # breast
    neck = np.array(pose["neck"], float)
    f.bone(neck, [.255, .170, .112], [.115, .082, .062], 0.09)
    f.bone(neck + [[-.10, 0, .16], [-.075, 0, .105], [-.030, 0, .075]], [.055, .048, .042], [.040, .034, .030], 0.05)      # the crest, thick in this breed
    side_of = lambda q, s, y: (q[0], q[2], q[1]) if len(q) == 3 else (q[0], s * y, q[1])
    for k, s in enumerate((-1, 1)):
        q = [side_of(v, s, y) for v, y in zip(pose["front"][k], (.120, .120, .120, .118, .118, .118, .120))]
        f.bone(q[:2], [.100, .046], [.070, .041], 0.055)
        f.bone([np.array(q[0]) + [0.03, -0.012 * s, 0.10], q[0]], [.115, .095], [.060, .066], 0.06)
        f.bone(q[1:4], [.044, .046, .036], [.040, .045, .032], 0.02)
        f.bone(q[3:6], [.036, .030, .038], [.030, .0245, .034], 0.015)
        f.bone(q[5:7], [.036, .030], [.033, .033], 0.02)
        q = [side_of(v, s, y) for v, y in zip(pose["hind"][k], (.115, .130, .118, .118, .116, .116, .118))]
        f.bone(q[:2], [.195, .135], [.105, .088], 0.07)
        f.bone([np.array(q[0]) + [-.115, 0, -.02], np.array(q[0]) * [.45, .5, .45] + np.array(q[2]) * [.55, .5, .55]], [.085, .060], [.080, .055], 0.06)       # buttock, down to the back of the shank
        f.bone(q[1:3], [.120, .046], [.080, .037], 0.05)
        heel = unit(np.array(q[2]) - np.array(q[1])) * 0.030 + np.array(q[2]) + np.array([-0.030, 0, 0.0])
        f.bone([q[2], heel], [.040, .024], [.036, .024], 0.025)
        f.bone(q[2:4], [.044, .040], [.037, .034], 0.02)
        f.bone(q[3:6], [.039, .031, .040], [.031, .0255, .035], 0.015)
        f.bone(q[5:7], [.038, .031], [.034, .034], 0.02)
    d = unit(pose["look"])
    side = unit(np.cross([0, 0, 1.0], [d[0], d[1], 0]))
    face = np.cross(d, side)                               # away from the throat
    if face[2] < 0 and not lying:
        face = -face
    H = np.array(pose["head"], float)
    p = lambda along, out=0.0, aside=0.0: H + d * along + face * out + side * aside
    f.bone([neck[2], p(0.015, -0.005)], [.100, .078], [.060, .060], 0.05)
    f.skull(H, d, face, side)
    marks = dict(head=p, d=d, face=face, side=side)
    for s in (-1, 1):
        f.bone([p(EYE - 0.017, 0.044, s * 0.070), p(EYE + 0.019, 0.036, s * 0.064)], [.022, .018], [.021, .018], 0.018, side)      # the rim of the socket
        f.bone([p(EYE - 0.061, 0.062, s * 0.070), p(EYE - 0.039, 0.066, s * 0.066)], [.012, .010], [.012, .010], 0.020, side, hollow=True)     # the hollow over the eye
        f.bone([p(0.200, -0.008, s * 0.066), p(0.255, -0.010, s * 0.055), p(0.310, -0.010, s * 0.048)], [.007, .007, .004], [.011, .010, .008], 0.020, side)        # the ridge of the cheek
        f.bone([p(0.418, 0.030, s * 0.038), p(0.452, 0.012, s * 0.042)], [.017, .015], [.017, .015], 0.014, side)      # the wing of the nostril
        f.bone([p(0.424, 0.027, s * 0.057), p(0.440, 0.018, s * 0.057), p(0.453, 0.006, s * 0.054)], [.0040, .0068, .0060], [.013, .015, .013], 0.006, side, hollow=True)      # the nostril: a comma
        f.bone([p(u, o, s * (w + 0.002)) for u, o, w in MOUTH], 0.0032, 0.0055, 0.007, side, hollow=True)
        f.bone([p(EYE + 0.001, 0.029, s * 0.066)], [.021], [.025], 0.014, side)        # the ball of the eye under its lids
    if lying:                                               # what the ground presses flat
        X, Y, Z = np.meshgrid(*f.axes, indexing="ij")
        f.D = np.maximum(f.D, -(Y - lying))
    return marks


def comb(V, F, N, way, tile=0.5):
    """UV of a hide without a seam: hair lies along way(P) everywhere. Two fields are looked for whose slopes come nearest to it and to what lies across it (least squares on the triangles, conjugate
    gradients). Going round a limb the sheet runs forth and back; it turns where the hide turns from one side to the other, along the back, the belly and the edges of the legs."""
    T = np.concatenate([F[:, [0, 1, 2]], F[:, [0, 2, 3]]])
    P = V[T]
    n = np.cross(P[:, 1] - P[:, 0], P[:, 2] - P[:, 0])
    double = np.linalg.norm(n, axis=1, keepdims=True) + 1e-12
    n = n / double
    G = np.stack([np.cross(n, P[:, (k + 2) % 3] - P[:, (k + 1) % 3]) / double for k in range(3)], 1)
    h = way(P.mean(1))
    h = h - n * (h * n).sum(-1, keepdims=True)
    long_ = np.linalg.norm(h, axis=1, keepdims=True)
    h = h / np.maximum(long_, 1e-6)
    left = N[:, 1].copy()                                   # which side of the animal; evened out, so that the line between them is not ragged
    for _ in range(5):
        total = np.zeros(len(V))
        for k in range(4):
            total += np.bincount(F[:, k], left[F[:, (k + 1) % 4]] + left[F[:, (k + 3) % 4]], len(V))
        left = 0.5 * left + 0.5 * total / np.maximum(np.bincount(F.reshape(-1), minlength=len(V)) * 2, 1)
    sign = np.where(left[T].mean(1) >= 0, 1.0, -1.0)[:, None]
    want = np.stack([sign * np.cross(n, h), h], -1) / tile
    w = double * np.clip(long_, 0.08, 1) ** 2
    K = np.einsum("tic,tjc->tij", G, G) * w[:, :, None]
    gather = lambda local: np.stack([np.bincount(T.reshape(-1), local[..., k].reshape(-1), len(V)) for k in range(2)], -1)
    b = gather(np.einsum("tic,tck->tik", G, want) * w[:, :, None])
    easy = 1 / np.maximum(np.bincount(T.reshape(-1), np.einsum("tii->ti", K).reshape(-1), len(V)), 1e-12)[:, None]
    x, r = np.zeros_like(b), b.copy()
    z = easy * r
    d, old = z.copy(), (r * z).sum(0)
    first = old.copy()
    for _ in range(1500):
        q = gather(K @ d[T])
        step = old / np.maximum((d * q).sum(0), 1e-30)
        x, r = x + step * d, r - step * q
        z = easy * r
        new = (r * z).sum(0)
        if (new < first * 1e-9).all():
            break
        d, old = z + new / np.maximum(old, 1e-30) * d, new
    return (x - x.min(0))[F].reshape(-1, 2)


def grain_of(pose, marks):
    """way(P) for comb(): how the hair of a horse lies. Back and down on the trunk, down the legs, from the poll to the withers on the neck, down the face."""
    side_of = lambda v, s: np.array((v[0], v[2], v[1]) if len(v) == 3 else (v[0], s * 0.118, v[1]), float)
    neck, p = np.array(pose["neck"], float), marks["head"]
    parts = [(np.array([0.42, 0, 0.98]), np.array([-0.62, 0, 1.02]), np.array([-0.86, 0, -0.50]), 0.25)]
    parts += [(a, b, unit(unit(a - b) + [0, 0, -0.30]), r) for a, b, r in zip(neck, neck[1:], (0.20, 0.13))]
    parts += [(p(0.03), p(0.24), -marks["d"], 0.10), (p(0.24), p(0.48), -marks["d"], 0.06)]
    for limb in ("front", "hind"):
        for k, s in enumerate((-1, 1)):
            q = [side_of(v, s) for v in pose[limb][k]]
            parts += [(a, b, unit(unit(b - a) + ([-0.45, 0, 0] if j == 0 else [0, 0, 0])), 0.09 if j == 0 else 0.05) for j, (a, b) in enumerate(zip(q, q[1:]))]

    def way(P):
        out = np.zeros_like(P)
        for a, b, d, r in parts:
            t = np.clip((P - a) @ (b - a) / ((b - a) @ (b - a)), 0, 1)[:, None]
            far = ((P - a - t * (b - a)) ** 2).sum(-1, keepdims=True) / (r * r)
            out += d / (far + 0.05) ** 2.5
        return unit(out)
    return way


def hide_and_hair(a, f, marks, pose, coat, key, mane_side=1, lying=False, bare=0.10):
    """Skin, hooves, ears, eyes, mane, forelock, tail and the tufts over the hooves."""
    g = rng(a.name, key, "hair")
    head, way = marks["head"], grain_of(pose, marks)
    for skin, (V, F) in enumerate(f.skins()):              # the body, the head
        if lying:                                          # nobody sees what lies flat on the ground
            used, back = np.unique(F[~((V[F][..., 1] < lying + 0.002).all(1))], return_inverse=True)
            V, F = V[used], back.reshape(-1, 4)
        N = f.way(V)
        x, y, z = V.T
        q = 0.5 + 0.5 * fbm(V * [1, 1, 1], 2.4, 3, 7)
        if not skin:
            legs = smoothstep(0.62, 0.34, z) * (np.abs(y) > 0.03 if not lying else (z < 0.62))
            tone = 0.56 + 0.16 * (q - 0.5) - 0.50 * legs + 0.13 * smoothstep(0.86, 0.68, z) * (np.abs(x) < 0.45) - 0.12 * smoothstep(1.18, 1.30, z) * (x < 0.55)
        else:                                              # the skin round nostrils, lips and eyes is bare and dark
            L = V - head(0)
            s, o, w = L @ marks["d"], L @ marks["face"], np.abs(L @ marks["side"])
            tone = 0.56 + 0.16 * (q - 0.5) - 0.27 * smoothstep(0.375, 0.465, s + 0.02 * noise(V, 14.0, 5)) + 0.05 * smoothstep(0.05, 0.075, o) * smoothstep(0.40, 0.30, s) - 0.06 * smoothstep(-0.06, -0.11, o)
            tone -= 0.20 * np.exp(-(((s - EYE) / 0.036) ** 2 + ((o - 0.028) / 0.024) ** 2) ** 1.5) * (w > 0.045)
            line = np.array([(u, v) for u, v, _ in MOUTH])
            tone -= 0.20 * np.exp(-(np.min([np.hypot(s - u, o - v) for u, v in catmull(line, 4)], 0) / 0.006) ** 2)
            hole = np.min([np.hypot(s - u, (o - v)) for u, v in catmull(np.array([(0.424, 0.027), (0.440, 0.018), (0.453, 0.006)]), 5)], 0)
            tone = np.where(w > 0.030, tone * smoothstep(0.004, 0.0115, hole), tone)
        mud = 0.62 * smoothstep(0.42, 0.10, z + 0.12 * noise(V, 5.0, 4)) if not lying else 0.70 * smoothstep(0.09, 0.0, y - lying + 0.05 * noise(V, 5.0, 4))
        a.add(V, F, comb(V, F, N, way), coat, tone=np.clip(tone, 0.02, 1), dirt=np.clip(mud, 0, 1))
    on = lambda P, lift=0.0: skin_deep(f, P, lift)
    for s in (-1, 1):
        if lying and s < 0:
            continue                                       # this side lies on the ground
        lips = catmull(np.array([head(u, o, s * w) for u, o, w in MOUTH]), 5)
        tube(a, on(lips, -0.0004), np.interp(np.linspace(0, 1, len(lips)), [0, 0.7, 1], [0.0021, 0.0019, 0.0006]), "RedMane", (key, "lips", s), 5, tone=0.06)
        if not pose.get("asleep"):                          # awake: a dark ball between two lids
            u, v = np.linspace(-1, 1, 13), np.linspace(0, 1, 8)
            over = [head(EYE + 0.0200 * w, 0.031 - 0.0040 * w + 0.0125 * (1 - w * w) ** 0.8, s * 0.092) for w in u]
            under = [head(EYE + 0.0200 * w, 0.031 - 0.0040 * w - 0.0085 * (1 - w * w) ** 0.8, s * 0.092) for w in u]
            over, under = on(np.array(over)), on(np.array(under))
            ball = over[:, None] * v[None, :, None] + under[:, None] * (1 - v[None, :, None])
            ball = on(ball.reshape(-1, 3)).reshape(ball.shape) + marks["side"] * (s * (0.0008 + 0.0042 * (1 - u[:, None] ** 2) * 4 * v[None] * (1 - v[None])))[..., None]
            ribbon(a, ball, "RedEye", 0.5, flip=s > 0, uv=np.stack(np.meshgrid(u * 0.01, v * 0.01, indexing="ij"), -1))
            for line, r, tone in ((over, 0.0030, 0.10), (under, 0.0020, 0.14)):
                tube(a, line, r * np.sqrt(np.clip(1.10 - u * u, 0, 1)) + 0.0004, coat, (key, "rim", s, r), 6, tone=tone)
            m = 26
            v = np.sort(g.uniform(-0.85, 0.85, m))
            root = np.stack([np.interp(v, u, over[:, j]) for j in range(3)], -1)
            blades(a, root, f.way(root) * 1.0 + marks["face"] * (0.10 + g.uniform(-.15, .15, m))[:, None] + marks["d"] * (0.35 * v)[:, None], g.uniform(0.006, 0.011, m), 0.0015, "RedMane", (key, "lash", s), 0.25, 2, tone=0.10)
        else:
            u = np.linspace(-1, 1, 17)
            lid = on(np.array([head(EYE + 0.0265 * v, 0.030 - 0.0095 * v - 0.0125 * (1 - v * v), s * 0.092) for v in u]), 0.0002)
            tube(a, lid, 0.0021 * np.sqrt(np.clip(1.06 - u * u, 0, 1)) + 0.0004, "RedMane", (key, "lid", s), 6, tone=0.05)
            fold = on(np.array([head(EYE + 0.0250 * v, 0.043 - 0.0085 * v - 0.0045 * (1 - v * v), s * 0.092) for v in u]), -0.0006)          # the crease over it
            tube(a, fold, 0.0011 * np.sqrt(np.clip(1.06 - u * u, 0, 1)) + 0.0003, coat, (key, "fold", s), 5, tone=0.16)
            m = 34
            v = np.sort(g.uniform(-0.92, 0.80, m))
            root = np.stack([np.interp(v, u, lid[:, j]) for j in range(3)], -1)
            blades(a, root, f.way(root) * 0.55 - marks["face"] * (0.85 + g.uniform(-.15, .15, m))[:, None] - marks["d"] * (0.35 * v)[:, None], g.uniform(0.007, 0.013, m), 0.0015, "RedMane", (key, "lash", s), 0.25, 2, tone=0.10)
    side_of = lambda v, s, w: np.array((v[0], v[2], v[1]) if len(v) == 3 else (v[0], s * w, v[1]), float)
    for name, wide in (("front", .118), ("hind", .117)):
        for k, s in enumerate((-1, 1)):
            q0, q1 = side_of(pose[name][k][5], s, wide), side_of(pose[name][k][6], s, wide)
            d = unit(q1 - q0)
            aside = unit(np.cross([0, 1.0, 0], d))
            t = np.linspace(0, FULL, 15)
            tip = pose.get("tip", {}).get((name, k), False)
            down = np.array([0, 0, -1.0]) if not lying and not tip else d
            fore = np.array([1.0, 0, 0]) if not lying and not tip else aside * (1 if aside[0] > 0 or tip else 1)
            fore = unit(fore - down * (fore @ down))
            left = np.cross(down, fore)
            c = q1 + d * 0.004
            h = c[2] if not lying and not tip else 0.074
            R = []
            for m, (u, r, shift, slant) in enumerate(((-0.01, .0360, -.001, .016), (0.05, .0435, .003, .015), (0.13, .0455, .006, .013), (0.6, .0535, .017, .004), (1.0, .0600, .025, 0.0), (1.0, .0520, .023, 0.0), (0.93, .0440, .021, 0.0), (0.90, .0080, .008, 0.0))):
                R.append(c + down * (h * u + slant * (0.5 - 0.5 * np.cos(t)))[:, None] + fore * (shift + r * np.cos(t)[:, None] * np.where(np.cos(t) > 0, 1.06, 0.90)[:, None]) + left * (r * 0.94 * np.sin(t))[:, None])
            R = np.array(R)
            shade = np.array([0.30, 0.34, 0.52, 0.50, 0.44, 0.62, 0.24, 0.20])[:, None] + 0.12 * noise(R, 30.0, 3)
            ribbon(a, R, "RedHoof", np.clip(shade, 0, 1), flip=True, uv=np.stack(np.broadcast_arrays(t[None] * 0.06, np.arange(8)[:, None] * 0.03), -1))
            a.mask[-1][:, 0] = np.where(np.repeat(np.arange(8), 15) < 5, 0.35, 0.80)
            if lying or tip:                                # the frog, which one sees when a hoof is lifted
                frog = np.array([(0.030, 0.0, 0.0), (-0.020, 0.021, 0.0), (-0.011, 0.0, -0.006), (-0.020, -0.021, 0.0), (0.004, 0.0, 0.007)])
                a.add(c + down * h * 0.915 + fore * (0.012 + frog[:, :1]) + left * frog[:, 1:2] + down * frog[:, 2:], [(0, 1, 4), (4, 1, 2), (4, 2, 3), (0, 4, 3)], np.random.default_rng(5).uniform(0.1, 0.13, (12, 2)), "RedHoof", tone=0.30, dirt=0.6)
            m = 46                                          # tufts over the hoof
            w = g.uniform(0, FULL, m)
            back = smoothstep(0.6, -1.0, np.cos(w))
            foot = q0 + (q1 - q0) * g.uniform(0.05, 0.75, m)[:, None] + (fore * np.cos(w)[:, None] + left * np.sin(w)[:, None]) * 0.031
            hair(a, foot, (fore * np.cos(w)[:, None] + left * np.sin(w)[:, None]) * 0.35 + d, 0.040 + 0.035 * back, 0.0075, (name, k, "tuft"), 0.22)
    for s in (-1, 1):                                       # ears: a leaf rolled to a cone
        c, out = head(-0.030, 0.058, s * 0.048), unit(-marks["d"] * 0.86 + marks["face"] * (0.30 if not pose.get("asleep") else -0.25) + marks["side"] * s * (0.26 if not lying else 0.10))
        front = unit(marks["face"] * 0.75 + marks["d"] * 0.35 + marks["side"] * s * 0.45)
        front = unit(front - out * (front @ out))
        left = np.cross(out, front)
        gape = 0.42 if not lying else 0.16
        t = np.linspace(gape, FULL - gape, 13)
        R = np.array([c + out * (0.135 * u) + (front * np.cos(t)[:, None] * 0.85 + left * np.sin(t)[:, None]) * r for u, r in ((-0.12, .022), (0.12, .026), (0.35, .030), (0.6, .026), (0.82, .015), (0.96, .005), (1.0, .001))])
        ribbon(a, R, coat, 0.36, flip=True, uv=np.stack(np.broadcast_arrays(t[None] * 0.05, np.linspace(0, 0.27, 7)[:, None]), -1))
        ribbon(a, R + (R.mean(1, keepdims=True) - R) * 0.12, coat, 0.22, flip=False, uv=np.stack(np.broadcast_arrays(t[None] * 0.05, np.linspace(0, 0.27, 7)[:, None]), -1))
    # mane: locks from the crest that fall to one side, a forelock between the ears
    crest = catmull(np.vstack([np.array([(0.28, 0, 1.30)]) if not lying else [(0.30, 0, 1.285)], np.array(pose["neck"], float) + [[-.10, 0, .205], [-.080, 0, .145], [-.020, 0, .115]], [head(-0.03, 0.075)]]), 24)
    run = np.r_[0, np.cumsum(np.linalg.norm(np.diff(crest, axis=0), axis=1))]
    for layer, (m, long_, off) in enumerate(((290, 0.25, 0.005), (270, 0.21, 0.011))):
        u = np.sort(g.uniform(bare, 1.0, m)) * run[-1]
        for k in range(m):
            c = np.array([np.interp(u[k], run, crest[:, j]) for j in range(3)]) + [0, g.uniform(-.012, .012), 0]
            c = c - f.way(c[None])[0] * (f.at(c[None])[0] + 0.006)
            s = mane_side if g.random() < 0.86 else -mane_side
            l, path = long_ * g.uniform(0.6, 1.15), [c]
            v = unit(np.array([g.normal(-0.10, .25), s * 0.7, 0.75]))
            for step in range(5):
                v = unit(v + (np.array([-0.05, 0.10 * s, -0.72]) if not lying else np.array([-0.05, -0.45, -0.25])) + g.normal(0, .07, 3))
                q = path[-1] + v * l / 5
                far = f.at(q[None])[0]
                if far < off:
                    q = q + f.way(q[None])[0] * (off - far)
                if lying:
                    q[1] = max(q[1], lying + 0.006)
                path.append(q)
            strand(a, np.array(path), g.uniform(0.0045, 0.0095), f, (key, "mane", layer, k), g.uniform(0.2, 0.8))
    for k in range(70):                                     # the forelock falls between the eyes, or to the ground
        c = head(-0.012 + g.uniform(-.012, .012), 0.074, g.uniform(-.036, .036))
        path, v, l = [c], unit(marks["face"] * 0.8 + marks["d"] * 0.4), g.uniform(0.10, 0.19)
        for step in range(6):
            v = unit(v + marks["d"] * 0.34 + np.array([0, 0, -0.35]) * (not lying) + (np.array([0, -0.75, 0]) - marks["face"] * 0.10) * bool(lying) + g.normal(0, .10, 3))
            q = path[-1] + v * l / 6
            far = f.at(q[None])[0]
            q = q + f.way(q[None])[0] * max(0.0, 0.006 - far)
            if lying:
                q[1] = max(q[1], lying + 0.006)
            path.append(q)
        strand(a, np.array(path), g.uniform(0.0045, 0.0085), f, (key, "forelock", k), g.uniform(0.25, 0.75))
    tail = catmull(np.array(pose["tail"], float), 6)
    run = np.linspace(0, 1, len(tail))
    for k in range(190):
        w, r = g.uniform(0, FULL), g.random() ** 0.5
        body = 0.016 + 0.052 * smoothstep(0.0, 0.45, run) - 0.030 * smoothstep(0.7, 1.0, run)
        end = g.uniform(0.62, 1.0)
        s = np.linspace(0.0 if k % 3 else g.uniform(0, 0.25), end, 9)
        C = np.stack([np.interp(s, run, tail[:, j]) for j in range(3)], -1)
        O = np.stack([np.cos(w) * np.ones(9), np.sin(w) * np.ones(9), 0 * s], -1) * (np.interp(s, run, body) * r)[:, None]
        C = C + O + 0.012 * noise(C * 3 + k, 2.0, 3)[:, None] * [1, 1, 0]
        if lying:
            C[:, 1] = np.maximum(C[:, 1], lying + 0.004 + 0.02 * g.random())
        strand(a, C, g.uniform(0.0065, 0.013), None, (key, "tail", k), g.uniform(0.2, 0.8))


def skin_deep(f, P, lift=0.0):
    """Points drawn onto the skin, or `lift` metres off it."""
    P = np.array(P, float)
    for _ in range(14):
        P = P - f.way(P, 0.003) * np.clip(f.at(P) - lift, -0.008, 0.008)[:, None]
    return P


def strand(a, path, width, f, key, tone):
    """A lock of hair: a narrow strip that lies flat on what is under it and runs out to a point."""
    g = rng(a.name, key, "strand")
    d = unit(np.gradient(path, axis=0))
    up = f.way(path) if f is not None else unit(np.cross(d, unit(g.normal(0, 1, 3))))
    side = unit(np.cross(d, up))
    s = np.linspace(0, 1, len(path))
    w = (width / 2 * np.interp(s, [0, 0.25, 0.7, 1.0], [0.55, 1.0, 0.75, 0.06]))[:, None]
    run = np.r_[0, np.cumsum(np.linalg.norm(np.diff(path, axis=0), axis=1))] / 0.5
    u = g.random()
    ribbon(a, np.stack([path - side * w, path + side * w]), "RedMane", tone, uv=np.stack(np.broadcast_arrays((u + np.array([0, 1.0]) * width / 0.5)[:, None], run[None] + g.random()), -1))


def hair(a, base, way, length, width, key, droop):
    blades(a, base, way, length, width, "RedMane", key, droop, 2)


def halter(a, marks, end, key="halter", mat="RedCord", lying=False, slack=0.25):
    """A head rope as grooms make it: round the nose, over the poll, under the jaw; from there a line to `end`."""
    p, t = marks["head"], np.linspace(0, FULL, 23)
    f = marks["flesh"]

    def ring(at, r0, r1, lean=0.0, lift=0.006):
        R = np.array([p(at + lean * math.cos(v), r0 * math.cos(v), r1 * math.sin(v)) for v in t])
        for _ in range(60):                                 # where the neck begins it finds the crease behind the jaw
            deep = (f.at(R) < lift) & (np.cos(t) < -0.2)
            R = R + np.where(deep[:, None], unit(0.6 * marks["d"] - marks["face"]) * 0.004, 0)
        for _ in range(4):
            R[1:-1] = 0.5 * R[1:-1] + 0.25 * (R[:-2] + R[2:])
            for _ in range(3):
                R = R - f.way(R) * np.clip(f.at(R) - lift, -0.01, 0.01)[:, None]
        return R
    rope(a, ring(0.285, 0.10, 0.09), 0.0065, (key, "nose"), mat=mat, smooth=False, caps=(False, False))
    rope(a, ring(0.005, 0.12, 0.10, -0.030), 0.0065, (key, "poll"), mat=mat, smooth=False, caps=(False, False))
    for s in (-1, 1):
        C = np.array([p(0.285 - 0.275 * u, -0.030 + 0.01 * u, s * (0.075 + 0.02 * u)) for u in np.linspace(0, 1, 9)])
        for _ in range(3):
            C = C - f.way(C) * (f.at(C) - 0.006)[:, None]
        rope(a, C, 0.006, (key, "cheek", s), mat=mat)
    if end is not None:
        start = p(0.27, -0.085)
        start = start - f.way(start[None])[0] * (f.at(start[None])[0] - 0.012)
        lashing(a, start, (0, 1, 0), 0.010, 3, 0.006, (key, "knot"))
        # it falls from the knot, passes the mouth at the left and only then goes up to the rail
        end, r = np.array(end, float), 0.0075
        below = p(0.385, -0.150, 0.075) - [0, 0, 0.035]
        s = np.linspace(0, 1, 13)[1:, None]
        way = np.vstack([start, start - marks["face"] * 0.022 + [0, 0, -0.012], (start + below) / 2 - marks["face"] * 0.030 + [0, 0, -0.018], below, below + (end - below) * s - np.array([0, 0, slack]) * 4 * s * (1 - s)])
        for _ in range(12):
            d = f.at(way[1:]) - (r + 0.006)
            way[1:] -= f.way(way[1:]) * np.minimum(d, 0)[:, None]
        rope(a, way, r, (key, "line"), mat=mat)
        deep = f.at(a.V[-1])
        if deep.min() < -0.002:
            raise SystemExit("%s: the line runs %.0f mm inside the horse" % (a.name, -deep.min() * 1000))


def tethered_horse(kind):
    """A horse that stands, for places 8 m away and more: nothing of it moves. A: awake, a cloth over its saddle, its line drawn to a rail. B: asleep on its feet, one hind foot on the
    tip of its hoof."""
    pose = dict(STAND)
    if kind == "A":
        pose["front"] = [[(0.40, 0.74), (0.43, 0.47), (0.438, 0.425), (0.435, 0.38), (0.435, 0.19), (0.435, 0.16), (0.470, 0.075)], STAND["front"][0]]
        pose["hind"] = [STAND["hind"][0], [(-0.50, 1.02), (-0.39, 0.80), (-0.665, 0.475), (-0.672, 0.43), (-0.690, 0.19), (-0.692, 0.16), (-0.655, 0.075)]]
        pose["neck"], pose["head"], pose["look"] = [(0.44, 0, 1.055), (0.69, 0.005, 1.27), (0.875, 0.02, 1.47)], (0.930, 0.03, 1.500), (0.655, 0.16, -0.74)
    else:
        pose["neck"], pose["head"], pose["look"] = [(0.44, 0, 1.030), (0.73, -0.005, 1.140), (0.955, -0.015, 1.195)], (1.010, -0.015, 1.200), (0.46, -0.06, -0.885)
        pose["hind"] = [STAND["hind"][0], [(-0.48, 0.98), (-0.30, 0.775), (-0.520, 0.470), (-0.530, 0.43), (-0.478, 0.200), (-0.470, 0.170), (-0.462, 0.090)]]
        pose["tip"] = {("hind", 1): True}
        pose["asleep"] = True

    def make(a):
        crisp(a, 70)
        f = Horse(pose, fine=0.0095)
        marks = f.marks
        marks["flesh"] = f
        hide_and_hair(a, f, marks, pose, {"A": "RedCoat", "B": "RedCoatDark"}[kind], "horse", mane_side={"A": 1, "B": -1}[kind], bare={"A": 0.24, "B": 0.10}[kind])
        halter(a, marks, (1.62, 0.0, 1.03), slack={"A": 0.16, "B": 0.10}[kind])
        if kind == "A":                                     # saddle under a red cloth, two bows of wood that one sees through it, a girth
            arches = [rod_solid((x, -0.13, z - 0.055), (x, 0.13, z - 0.055), 0.085) for x, z in ((0.235, 1.335), (-0.155, 1.320))]
            size, n, m = (1.12, 1.16), 45, 45
            U, V_ = np.meshgrid(np.linspace(0, size[0], n), np.linspace(0, size[1], m), indexing="ij")
            P = np.stack([-0.50 + U * 0.94, -0.55 + V_ * 0.95, 1.46 - 0.18 * np.abs(V_ / size[1] - 0.5) * 2 + 0.03 * np.sin(U * 13) * np.sin(V_ * 9)], -1)
            P = drape(P, size, (), Fall(None, (f.outside(0.016), *arches), 0.93), (110, 70, 50), 0.03, 0.25, sewn_widths((0.4, 0.8), size=size, key="saddle", uneven=0.03), None, 3)
            lay(a, P, size, "RedWorn", (0.4, 1.15), 0.48, key="saddle")
            t = np.linspace(0, FULL, 41)
            G = np.stack([0.17 + 0 * t, 0.33 * np.cos(t), 0.93 + 0.40 * np.sin(t)], -1)
            for _ in range(4):
                G = G - f.way(G) * (f.at(G) - 0.022 - 0.010 * (G[:, 2] > 0.95))[:, None]
            low = G[:, 2] < P[..., 2].min() + 0.10           # where the cloth ends one sees the girth
            i = np.nonzero(low)[0]
            C = G[i[0]:i[-1] + 1]
            ribbon(a, np.stack([C + [-0.030, 0, 0], C, C + [0.030, 0, 0]]) + f.way(C)[None] * np.array([0, .004, 0])[:, None, None], "RedWeaveRaw", 0.4, flip=True, uv=np.stack(np.broadcast_arrays(np.array([0, .03, .06])[:, None] / 0.5, np.linspace(0, 1, len(C))[None]), -1))
        a.ucx_box((-0.06, 0, 0.92), (1.40, 0.46, 0.80))
        for x in (-0.60, 0.42):
            a.ucx_box((x, 0, 0.26), (0.18, 0.34, 0.52))
    return make


def battle_coat(a, below, body):
    """The sleeveless coat that a commander wears over his armour, spread over the shoulder of the horse, its collar towards the head: scarlet cloth with black edges, slit from the hem up to
    the small of the back, so that one can sit in a saddle. No crest on it. below: the armour cloth that it lies on in part, as a grid."""
    size, n, m, slit = (0.94, 1.00), 57, 57, (0.4705, 0.42)
    cell, low = 0.02, np.full((110, 80), 0.012)             # how high the armour cloth lies, on a grid of 2 cm from (-1.0, -0.8) on
    Q = below.reshape(-1, 3)
    np.maximum.at(low, (np.clip(((Q[:, 0] + 1.0) / cell).astype(int), 0, 109), np.clip(((Q[:, 1] + 0.8) / cell).astype(int), 0, 79)), Q[:, 2] + 0.017)
    K = np.pad(low, 1, mode="edge")                         # beside a hump the coat keeps clear of it as well
    low = np.maximum(low, np.max([K[:-2, 1:-1], K[2:, 1:-1], K[1:-1, :-2], K[1:-1, 2:]], 0) - 0.008)
    for _ in range(3):
        K = np.pad(low, 1, mode="edge")
        low = np.maximum(low, (K[:-2, 1:-1] + K[2:, 1:-1] + K[1:-1, :-2] + K[1:-1, 2:]) / 4)

    def floor(x, y):
        s, t = np.clip((x + 1.0) / cell - 0.5, 0, 108.99), np.clip((y + 0.8) / cell - 0.5, 0, 78.99)
        i, j = s.astype(int), t.astype(int)
        s, t = s - i, t - j
        return (low[i, j] * (1 - s) + low[i + 1, j] * s) * (1 - t) + (low[i, j + 1] * (1 - s) + low[i + 1, j + 1] * s) * t

    def solid(P):                                          # a little further out than the armour cloth
        Q = body(P)
        d = Q - P
        far = np.sqrt((d * d).sum(-1, keepdims=True))
        return np.where(far > 1e-6, Q + d / np.maximum(far, 1e-6) * 0.014, P)

    ways = turned(-0.20) @ np.array([(0, -1.0, 0), (1.0, 0, 0)]).T         # where u and v run on the ground

    def spread_out(P):                                     # seen from above no part of it lies on another: threads know nothing of each other, a fold laid over would come through the cloth below
        P = P.copy()
        for k in (0, 1):
            least = 0.24 * size[k] / (P.shape[k] - 1)
            for _ in range(2):
                short = np.maximum(least - np.diff(P, axis=k) @ ways[:, k], 0)[..., None] * ways[:, k] / 2
                P[1:] += short if k == 0 else 0
                P[:-1] -= short if k == 0 else 0
                P[:, 1:] += short if k else 0
                P[:, :-1] -= short if k else 0
        return P

    def shape(U, V):                                       # narrower at the shoulders
        g, f = sewn_widths((), size=size, key="battle coat", uneven=0.02)(U, V)
        return g * (1 - 0.26 * smoothstep(0.35, 0.95, V)), f
    U, V = np.meshgrid(np.linspace(0, size[0], n), np.linspace(0, size[1], m), indexing="ij")
    narrow = 1 - 0.26 * smoothstep(0.35, 0.95, V)
    P = np.stack([V * 0.94 - 0.47, -(U - size[0] / 2) * narrow * 0.96, 0.62 + 0.05 * noise(np.stack([U, V, 0 * U], -1), 2.2, 3) - 0.40 * smoothstep(0.25, 0.5, np.abs(U - size[0] / 2 + 0.02)) ** 2], -1) @ turned(-0.20).T + [0.42, -0.10, 0.10]
    P = drape(P, size, (), Fall(floor, (spread_out, solid), 0.80), (140, 90, 70), 0.16, 0.30, shape, None, 3, slit=slit)          # thick wool, no fine folds
    c = int(slit[0] / size[0] * (n - 1))                    # the squares between this column and the next are open
    keep = np.ones((n - 1, m - 1), bool)
    keep[c, :int(slit[1] / size[1] * (m - 1))] = False
    N = np.cross(np.gradient(P, axis=0), np.gradient(P, axis=1))
    up = 1 if N[..., 2].mean() > 0 else -1
    lay(a, P, size, "RedWool", (0.42, 1.62), 0.50, key="battle coat", keep=keep, flip=up < 0)
    a.mask[-1][:, 0] = np.maximum(a.mask[-1][:, 0], (0.45 * smoothstep(0.09, 0.0, P[..., 2])).reshape(-1))
    place, du = on_cloth(P, size, 0.0016 * up), size[0] / (n - 1)
    v = np.linspace(0, size[1], m)

    def edging(u0, u1, v0, v1, along):
        s, l = np.linspace(0, 1, 4), np.linspace(0, 1, 60)
        A, B = np.meshgrid(s, l, indexing="ij") if along == "v" else np.meshgrid(l, s, indexing="ij")
        uu, vv = u0 + (u1 - u0) * A, v0 + (v1 - v0) * B
        R = place(uu, vv, 0.0008 * up * np.sin(math.pi * (A if along == "v" else B)))
        ribbon(a, R, "RedTrim", np.clip(0.5 + 0.12 * noise(R, 6.0, 3), 0, 1), flip=up < 0, uv=np.stack([uu, vv], -1) / 0.35)
    wide = 0.042
    edging(0.0, wide, 0.0, size[1], "v")
    edging(size[0] - wide, size[0], 0.0, size[1], "v")
    edging(0.0, (c * du), 0.0, wide, "u")
    edging((c + 1) * du, size[0], 0.0, wide, "u")
    edging(c * du - 0.030, c * du, wide, slit[1], "v")
    edging((c + 1) * du, (c + 1) * du + 0.030, wide, slit[1], "v")
    edging(0.0, size[0], size[1] - 0.030, size[1], "u")
    u = np.linspace(0.27, 0.67, 23)                         # the collar, folded over once and stiff
    C = place(u, 0 * u + size[1] - 0.012, 0.016 * up * np.sin(np.linspace(0, math.pi, 23)) ** 0.4)
    tube(a, C, 0.006 + 0.012 * np.sin(np.linspace(0, math.pi, 23)) ** 0.5, "RedTrim", "collar", 8, tone=0.45)


def horse_down(a):
    """Kuriko, the chestnut horse of the commander. She lies on her right side as if asleep, her head towards +X, her back to -Y, under her armour cloth: red cloth with small lacquered plates, over a
    saddle that one only guesses; and over her shoulder he has laid his own sleeveless coat. Her eye is shut; there is no wound and no blood. A body runs into her and an arrow flies over
    her (the hull of her trunk is 0.52 m high, that of neck and head 0.30 m, low enough to step on)."""
    crisp(a, 70)
    g = rng(a.name)
    floor = -0.205
    pose = dict(asleep=True, neck=[(0.46, -0.01, 1.03), (0.76, -0.055, 1.16), (1.03, -0.092, 1.255)], head=(1.085, -0.098, 1.262), look=(0.76, -0.085, -0.65),
                front=[[(0.42, 0.74, -0.09), (0.60, 0.53, -0.145), (0.62, 0.485, -0.155), (0.60, 0.45, -0.165), (0.47, 0.30, -0.172), (0.45, 0.275, -0.172), (0.435, 0.19, -0.172)],
                       [(0.42, 0.74, 0.100), (0.68, 0.60, 0.010), (0.715, 0.565, -0.010), (0.725, 0.53, -0.025), (0.735, 0.335, -0.115), (0.735, 0.305, -0.125), (0.775, 0.225, -0.150)]],
                hind=[[(-0.50, 1.00, -0.06), (-0.34, 0.78, -0.105), (-0.60, 0.50, -0.160), (-0.602, 0.46, -0.165), (-0.500, 0.25, -0.172), (-0.488, 0.22, -0.172), (-0.440, 0.15, -0.172)],
                      [(-0.50, 1.00, 0.125), (-0.38, 0.76, 0.110), (-0.70, 0.55, 0.020), (-0.715, 0.51, 0.010), (-0.765, 0.28, -0.090), (-0.768, 0.25, -0.100), (-0.735, 0.17, -0.135)]],
                tail=[(-0.70, 0, 1.13), (-0.79, -0.08, 1.12), (-0.93, -0.19, 1.05), (-1.12, -0.20, 0.86)])
    f = Horse(pose, floor)
    marks = f.marks
    marks["flesh"] = f
    hide_and_hair(a, f, marks, pose, "RedCoat", "horse", lying=floor)
    halter(a, marks, None, mat="RedCord", lying=True)
    # so far it stands; it is laid down: its left (+y) goes up, its back (+z) to -Y
    down, middle = np.array([[1.0, 0, 0], [0, 0, -1.0], [0, 1.0, 0]]), np.array([0.0, 0.85, -floor])
    world = lambda P: np.asarray(P, float) @ down.T + middle
    back = lambda P: (np.asarray(P, float) - middle) @ down
    for i in range(len(a.V)):
        a.V[i] = world(a.V[i])
    skin = f.outside(0.014)
    bows = [rod_solid(world((x, -0.10, 1.235)), world((x, 0.16, 1.225)), 0.090) for x in (0.200, -0.170)]
    size, n, m = (1.34, 1.14), 65, 57
    U, V = np.meshgrid(np.linspace(0, size[0], n), np.linspace(0, size[1], m), indexing="ij")
    wave = noise(np.stack([U * 1.6, V * 1.6, 0 * U + 5], -1), 1.0, 3)
    P = np.stack([-0.80 + U * 0.90 + 0.05 * np.sin(V * 5), 0.24 - (size[1] - V) * 0.70 + 0.04 * np.sin(U * 6), 0.66 - 0.40 * smoothstep(0.62, 0.0, V) ** 2 + 0.07 * wave + 0.03 * np.sin(U * 16 + 3 * wave)], -1)
    P = drape(P, size, (), Fall(0.012, (lambda q: world(skin(back(q))), *bows), 0.94), (110, 70, 60), 0.045, 0.25, sewn_widths((0.4, 0.8), size=size, key="armour", uneven=0.02), None, 3)
    lay(a, P, size, "RedDeep", (0.15, 1.30), 0.50, key="armour")
    a.mask[-1][:, 0] = np.maximum(a.mask[-1][:, 0], (0.55 * smoothstep(0.10, 0.0, P[..., 2])).reshape(-1))
    place = on_cloth(P, size, 0.0016)
    u, v = np.meshgrid(np.arange(0.075, size[0] - 0.05, 0.0425), np.arange(0.075, size[1] - 0.05, 0.0465), indexing="ij")
    u, v = u.reshape(-1), v.reshape(-1)
    lost = noise(np.stack([u, v, 0 * u + 2], -1), 3.2, 6) > 0.52          # where the threads gave way years ago
    u, v = u[~lost], v[~lost]
    k = len(u)
    lean = g.normal(0, 0.05, k)
    corners = np.array([(-1, -1), (1, -1), (1, 1), (-1, 1)]) * [0.0170, 0.0195]
    ring = lambda f_, more: place(u[:, None] + f_ * (corners[None, :, 0] - lean[:, None] * corners[None, :, 1]), v[:, None] + f_ * (corners[None, :, 1] + lean[:, None] * corners[None, :, 0]), more)
    flat, high = ring(1.0, 0.0), place(u, v)                # a plate does not bend: where the cloth bulges it rides on the bulge
    bulge = np.linalg.norm(high - flat.mean(1), axis=1) * (((high - flat.mean(1)) * np.cross(flat[:, 1] - flat[:, 0], flat[:, 3] - flat[:, 0])).sum(-1) > 0)
    low, top = ring(1.0, -0.0010), ring(0.90, 0.0034 + 1.1 * bulge[:, None])
    W = np.concatenate([low, top], 1).reshape(-1, 3)
    base = np.arange(k)[:, None, None] * 8
    F = (base + np.array([[4, 5, 6, 7], [0, 1, 5, 4], [1, 2, 6, 5], [2, 3, 7, 6], [3, 0, 4, 7]])[None]).reshape(-1, 4)
    uv = np.concatenate([g.random((k, 1, 1, 2)) + np.array([[[0, 0], [.03, 0], [.03, .04], [0, .04]]] + [[[0, 0], [.03, 0], [.03, .004], [0, .004]]] * 4)[None]], 0).reshape(-1, 2)
    tone = np.repeat(np.clip(g.normal(0.50, 0.15, k), 0.05, 1), 8)
    a.add(W, F, uv, "RedPlate", tone=tone, dirt=np.clip(0.50 * smoothstep(0.16, 0.0, W[:, 2]) + 0.10 * (tone > 0.6), 0, 1))
    for edge in (0.036, size[1] - 0.036):                  # a cord of red silk sewn along the edge, as on the armour of its rider
        c = np.linspace(0.02, size[0] - 0.02, 60)
        rope(a, place(c, 0 * c + edge, 0.002), 0.0045, ("hem", edge), mat="RedSewing", smooth=False)
    c = np.linspace(0.05, size[0] - 0.05, 30)               # tassels at the lower hem
    root = place(c, 0 * c + 0.010)
    blades(a, np.repeat(root, 5, 0), np.stack([g.normal(0, .4, 150), g.normal(0.8, .4, 150), g.normal(-0.4, .3, 150)], -1), g.uniform(0.04, 0.075, 150), 0.004, "RedSewing", "tassel", droop=0.5)
    battle_coat(a, P, lambda q: world(skin(back(q))))
    # the rein has slid to the ground, its end lies before her breast
    root = skin_deep(f, marks["head"](0.285, -0.055, 0.050)[None], 0.012)[0]
    lashing(a, world(root), unit(marks["d"] @ down.T), 0.010, 3, 0.006, "rein knot")
    root = world(root)
    lie = np.array([(root[0] + 0.004, root[1] + 0.045, 0.035), (root[0] - 0.05, root[1] + 0.10, 0.0085), (1.17, 0.13, 0.0085), (1.06, 0.31, 0.0085), (0.90, 0.40, 0.0085), (0.80, 0.33, 0.0085), (0.86, 0.23, 0.0085), (0.95, 0.24, 0.0085)])
    rope(a, np.vstack([root, root + [0.004, 0.020, 0.004], lie]), 0.0075, "rein", mat="RedSewing")
    a.ucx_hull([(x, y, z) for x, y in ((-0.66, -0.28), (-0.50, -0.40), (0.40, -0.40), (0.58, -0.28), (0.58, 0.06), (0.40, 0.14), (-0.50, 0.14), (-0.66, 0.04)) for z in (0.0, 0.52)])      # as high as she is; upright sides: what slopes may be climbed up to 0.60 m
    at = [world(marks["head"](s, o)) for s, o in ((-0.05, 0.07), (0.10, 0.09), (0.47, 0.04), (0.47, -0.05), (0.10, -0.13))]
    a.ucx_hull([(x, y, z) for x, y in [(0.56, -0.30), (0.56, 0.02), *((q[0], q[1]) for q in at)] for z in (0.0, 0.30)])


KIT = {
    "SM_RoomRedBanner_A": (great_banner("names"), "foot of the pole, which stands 4.20 m out of the ground; the cloth hangs before it (-Y) and is read from there"),
    "SM_RoomRedBanner_B": (great_banner("empty"), "as A, before the names"),
    "SM_RoomRedBanner_C": (great_banner("black"), "as A, dyed over: the names are there and cannot be read"),
    "SM_RoomRedBannerPole_A": (great_pole, "as A without its cloth"),
    "SM_RoomRedBannerDown_A": (great_down, "foot of the stump, the rest lies towards +X"),
    "SM_RoomRedBannerSpread_A": (spread, "middle on the ground, 3.0 m along X, its top at -X; the corner where the cook's name is sewn at (1.35, 0.62)"),
    "SM_RoomRedNobori_A": (small_banner("A"), "foot of the bamboo, 2.40 m high, the cloth towards +X, its writing to -Y; four lines of names"),
    "SM_RoomRedNobori_B": (small_banner("B"), "as A; one name, a corner is torn off"),
    "SM_RoomRedNobori_C": (small_banner("C"), "as A; no name yet, the rod at its top is broken"),
    "SM_RoomRedNobori_D": (small_banner("D"), "as A; one name, its last sign is the one that Sakichi can read"),
    "SM_RoomRedNobori_E": (small_banner("E"), "as A, shorter, other names"),
    "SM_RoomRedNobori_F": (small_banner("F"), "as E, shorter still, other names again"),
    "SM_RoomRedRidge_A": (ridge("A"), "middle of 26 x 8 m, height of the ground; for 40 m and more"),
    "SM_RoomRedRidge_B": (ridge("B"), "as A, other places"),
    "SM_RoomRedFrame_A": (frame_long, "middle on the ground; she who sews sits at -Y"),
    "SM_RoomRedFrame_B": (frame_small, "middle on the ground; she who sews sits at -Y"),
    "SM_RoomRedCloth_A": (cloth_store, "middle on the ground"),
    "SM_RoomRedThread_A": (thread_store, "middle on the ground"),
    "SM_RoomRedFence_A": (fence_straight, "one end on the ground, 4 m along +X, the enemy at -Y"),
    "SM_RoomRedFence_B": (fence_corner, "the corner post, 2 m along +X and +Y, the enemy at -X and -Y"),
    "SM_RoomRedFence_C": (fence_broken, "one end on the ground, 4 m along +X; between 1.0 and 3.0 m one walks through"),
    "SM_RoomRedFence_D": (fence_door, "as A; from 1.60 to 2.40 m half a house door with a hole for the cat, and in the back (+Y) of the post at 2.5 m a sparrow, 1.33 m high"),
    "SM_RoomRedDrum_A": (war_drum, "middle of the stand on the ground, the hides to -Y and +Y"),
    "SM_RoomRedCart_A": (supply_cart, "under the axle on the ground, the shafts towards +X"),
    "SM_RoomRedCart_B": (cart_over, "middle on the ground, the floor of the cart along X, the bales at -Y"),
    "SM_RoomRedCart_C": (cart_pieces, "as B, what is left of it; low enough to walk over"),
    "SM_RoomRedMound_A": (mound, "middle at the height of the field; its top lies at 0.40 m"),
    "SM_RoomRedHorse_A": (horse_down, "middle of her trunk on the ground, the head at +X, the back to -Y"),
    "SM_RoomRedHorseTied_A": (tethered_horse("A"), "between its hooves on the ground, the head at +X; its line ends at (1.62, 0, 1.03), which belongs on a rail"),
    "SM_RoomRedHorseTied_B": (tethered_horse("B"), "as A, asleep on its feet"),
    "SM_RoomRedTetherRail_A": (tether_rail, "middle on the ground; horses at -Y"),
    "SM_RoomRedCurtainPoles_A": (curtain_poles, "first pole, on the ground; the rope runs 4 m along +X at 1.86 m"),
    "SM_RoomRedCurtainPole_A": (curtain_end, "the last pole of a row, on the ground, its line towards +X"),
    "SM_RoomRedCurtain_A": (curtain("A"), "the rope at the first pole, 1.86 m above its foot"),
    "SM_RoomRedCurtain_B": (curtain("B"), "as A, older"),
    "SM_RoomRedCurtain_C": (curtain("C"), "as A, pushed together: from 1.4 m on one walks through"),
    "SM_RoomRedBed_A": (sleeping_place("A"), "middle on the ground, the head at +X"),
    "SM_RoomRedBed_B": (sleeping_place("B"), "as A"),
    "SM_RoomRedBed_C": (sleeping_place("C"), "as A; the rope with the knots lies at (0.55, -0.10)"),
    "SM_RoomRedBed_D": (sleeping_place("D"), "as A; no number to be read, for as many as one likes"),
    "SM_RoomRedTable_A": (table, "middle on the ground"),
    "SM_RoomRedStool_A": (stool, "middle of the stool as it lies on the ground"),
}
# What moves in the wind, for shared.json: mesh -> [sway in cm, height in cm (below zero: it hangs from its pivot), softness, light that comes through]. Softness is for grass, which is lit like
# the meadow it stands in: its normals point up. A cloth that hangs would shine with the sky, black would be grey and red crimson; so it is 0 here, as for the cloth of the town.
WIND.update({**{"SM_RoomRedBanner_" + k: [14, 420, 0.0, 0.22 if k < "C" else 0.0] for k in "ABC"}, **{"SM_RoomRedNobori_" + k: [7, 240, 0.0, 0.22] for k in "ABCDEF"}, "SM_RoomRedRidge_A": [9, 290, 0.0, 0.22], "SM_RoomRedRidge_B": [9, 290, 0.0, 0.22],
             "SM_RoomRedCurtain_A": [4, -170, 0.0, 0.22], "SM_RoomRedCurtain_B": [4, -170, 0.0, 0.22], "SM_RoomRedCurtain_C": [3, -170, 0.0, 0.22]})
FADES[:] = ["SM_RoomRedBanner_A", "SM_RoomRedBanner_B", "SM_RoomRedBanner_C", "SM_RoomRedCurtain_A", "SM_RoomRedCurtain_B", "SM_RoomRedCurtain_C", "SM_RoomRedCurtainPoles_A", "SM_RoomRedDrum_A", "SM_RoomRedCart_A", "SM_RoomRedCart_B"]
SLENDER[:] = ["SM_RoomRedBannerPole_A", "SM_RoomRedNobori_A", "SM_RoomRedNobori_B", "SM_RoomRedNobori_C", "SM_RoomRedNobori_D", "SM_RoomRedNobori_E", "SM_RoomRedNobori_F", "SM_RoomRedFence_A", "SM_RoomRedFence_B", "SM_RoomRedFence_C", "SM_RoomRedFence_D", "SM_RoomRedTetherRail_A", "SM_RoomRedCurtainPole_A"]
# A hull that stands where nothing is seen, on purpose: which one, and why nobody minds.
HOLLOW = {"HorseTied_A": "between its legs", "HorseTied_B": "between its legs", "Cart_A": "under its floor, between the wheels", "Cart_B": "between its wheels, one of which is at the height of a head", "Drum_A": "between the legs of the stand", "CurtainPoles_A": "its cloth is a mesh of its own", "Thread_A": "between two bars", "Frame_A": "between the trestles", "Table_A": "under the board"}
PASSABLE = ("BannerDown_A", "BannerSpread_A", "Ridge_A", "Ridge_B", "Cart_C", "Curtain_A", "Curtain_B", "Curtain_C", "Bed_A", "Bed_B", "Bed_C", "Bed_D")      # without a hull
MEASURES = {                                             # what rooms and rules rely on: mesh -> (axis, "low" or "top", least, most) in metres
    **{"Banner_" + k: [("top", 4.19, 4.21), ("low", -0.60, -0.40), ("x", 1.72, 1.95)] for k in "ABC"}, "BannerPole_A": [("top", 4.19, 4.21)], "BannerDown_A": [("top", 0.38, 0.60)], "BannerSpread_A": [("top", 0.05, 0.30)],
    **{"Nobori_" + k: [("top", 2.39, 2.43)] for k in "ABCDEF"}, "Fence_A": [("x", 3.98, 4.10), ("top", 1.95, 2.30)], "Fence_B": [("top", 1.95, 2.30)], "Fence_C": [("x", 3.98, 4.10)], "Fence_D": [("x", 3.98, 4.10), ("top", 1.95, 2.30)],
    "Drum_A": [("top", 1.75, 1.95)], "Cart_A": [("top", 1.62, 1.85)], "Cart_B": [("top", 1.45, 1.70)], "Cart_C": [("top", 0.10, 0.45)], "Mound_A": [("top", 0.40, 0.62), ("x", 6.0, 6.8)], "TetherRail_A": [("top", 1.05, 1.35)],
    "Curtain_A": [("x", 3.95, 4.20), ("low", -1.80, -1.60)], "Curtain_B": [("x", 3.95, 4.20), ("low", -1.80, -1.60)], "Curtain_C": [("x", 1.1, 1.6), ("low", -1.80, -1.60)], "CurtainPoles_A": [("top", 2.05, 2.15)],
    "Table_A": [("top", 0.38, 0.60)], "Horse_A": [("top", 0.50, 0.68)], "HorseTied_A": [("top", 1.55, 1.75)], "HorseTied_B": [("top", 1.28, 1.42)],
}
MOST_MB = 20.0


def check_measures(manifest):
    bad = ["%s is missing" % name for name in KIT if name not in manifest]
    for short, tests in MEASURES.items():
        entry = manifest.get("SM_RoomRed" + short)
        for axis, least, most in tests if entry else ():
            value = entry["min_m"][2] + entry["size_m"][2] if axis == "top" else entry["min_m"][2] if axis == "low" else entry["size_m"]["xyz".index(axis)]
            if not least <= value <= most:
                bad.append("%s: %s is %.3f m, not %.3f to %.3f" % (short, axis, value, least, most))
    for name, entry in manifest.items():
        if (name[len("SM_RoomRed"):] in PASSABLE) == bool(entry["collision_hulls"]):
            bad.append("%s: %d hulls" % (name, entry["collision_hulls"]))
        if WIND.get(name, [0, 1])[1] < 0 and entry["min_m"][2] + entry["size_m"][2] > 0.55:
            bad.append("%s hangs in the wind and must have its pivot at its top" % name)
    size = sum(f.stat().st_size for f in list(FBX.glob("SM_RoomRed*.fbx")) + list(TEXTURES.glob("T_Red*"))) / 1e6
    print("red kit: %d meshes, %d triangles, %.1f MB" % (len(manifest), sum(e["triangles"][0] for e in manifest.values()), size))
    if size > MOST_MB:
        bad.append("%.1f MB, the kit may take %d" % (size, MOST_MB))
    return bad


def hulls_top():
    """How high the hulls of the mesh reach that seen_from_behind() has just loaded."""
    import bpy
    return max((thing.matrix_world @ v.co).z for thing in bpy.data.objects if thing.type == "MESH" and thing.name.startswith("UCX_") for v in thing.data.vertices)


def shared():
    """What shared.json needs for this kit."""
    print(json.dumps({"wind": WIND, "camera": {"fades": FADES, "slender": SLENDER}}, indent=1))


def two_sided():
    """Materials whose back faces the engine draws."""
    return {name for name, look in all_looks().items() if look.get("two_sided")}


def all_looks():
    """Every material by name, of the figures, of all kits and of this one, as the engine has it: "from" is resolved."""
    art = json.loads((ROOT / "SourceArt" / "materials.json").read_text(encoding="utf-8"))["materials"]
    own = dict(json.loads((ROOMS / "shared.json").read_text(encoding="utf-8"))["materials"])
    for path in sorted((ROOMS / "kits").glob("*.materials.json")):
        own.update(json.loads(path.read_text(encoding="utf-8")))
    own.update(MATERIALS)

    def ask(name, table):
        entry = table.get(name) or art.get(name, {})
        if "from" not in entry:
            return dict(entry)
        base = ask(entry["from"], {} if entry["from"] == name else table)
        return {**base, **{k: v for k, v in entry.items() if k != "from"}}
    return {name: ask(name, own) for name in {**art, **own}}


def sha256(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def licences():
    """One row for every binary file of the kit; all of them are our own work."""
    today, rows = datetime.date.today().isoformat(), []
    files = [(FBX / (name + ".fbx"), "SourceArt/rooms/scripts/build_room_kit.py") for name in KIT] + [(path, "SourceArt/rooms/scripts/room_kit_red.py") for path in sorted(TEXTURES.glob("T_Red*.jpg"))]
    for path, maker in files:
        rows.append(dict(path=path.relative_to(ROOT).as_posix(), source_url=maker, author="Hatanashi project", licence="Original", sha256=sha256(path), date=today))
    with TABLE.open(encoding="utf-8", newline="") as stream:
        reader = csv.DictReader(stream)
        fields, kept = reader.fieldnames, list(reader)
    known = {(row["path"], row["sha256"]): row["date"] for row in kept}
    rows = sorted((dict(row, date=known.get((row["path"], row["sha256"]), row["date"])) for row in rows), key=lambda row: row["path"])
    kept = [row for row in kept if row["path"].startswith("Content/") or not Path(row["path"]).name.startswith(("SM_RoomRed", "T_Red"))]
    place = next((i for i, row in enumerate(kept) if row["path"].startswith("Content/")), len(kept))        # generated files stay at the end
    with TABLE.open("w", encoding="utf-8", newline="") as stream:
        writer = csv.DictWriter(stream, fields, lineterminator="\n")
        writer.writeheader()
        writer.writerows(kept[:place] + rows + kept[place:])
    print("%d rows" % len(rows))


# Pictures in Blender. Nothing here goes into the game ------------------------------------------------------------------------------------------------
def a_stage(samples, size, day=True):
    """The stage of the keep kit with the materials of every kit on it."""
    import room_kit_keep as keep
    from hata_materials import _image  # noqa: F401  (loads the module that keep._material asks for)

    def looks():
        found = all_looks()
        for look in found.values():
            look["files"] = {}
            for slot, file in look.get("textures", {}).items():
                for folder in (TEXTURES, ROOT / "SourceArt" / "textures"):
                    for end in (".jpg", ".png"):
                        if (folder / (file + end)).exists():
                            look["files"].setdefault(slot, folder / (file + end))
        return found
    keep._looks = looks

    class Red(keep.Stage):
        def mesh(self, name):
            """As the keep kit has it, and also the files of the first kits, whose single level bears the name of the mesh."""
            if name not in self.meshes and (FBX / (name + ".fbx")).exists():
                before = set(self.bpy.data.objects)
                self.bpy.ops.wm.fbx_import(filepath=str(FBX / (name + ".fbx")), import_colors="LINEAR")
                new = [o for o in self.bpy.data.objects if o not in before]
                found = [o for o in new if o.type == "MESH" and not o.name.startswith("UCX_") and o.name.split(".")[0] in (name, name + "_LOD0")]
                level = max(found or [o for o in new if o.type == "MESH" and not o.name.startswith("UCX_")], key=lambda o: len(o.data.polygons))
                mesh = level.data
                mesh.transform(level.matrix_world)
                for o in new:
                    self.bpy.data.objects.remove(o)
                for i, material in enumerate(mesh.materials):
                    key = material.name.split(".")[0]
                    if key not in self.made:
                        self.made[key] = keep._material(key, self.looks[key], 0.25 if self.day else 1.0)
                    mesh.materials[i] = self.made[key]
                self.meshes[name] = mesh
            return super().mesh(name)

        def put(self, name, x=0.0, y=0.0, yaw=0.0, z=0.0, scale=1.0, mats=None, tilt=0.0):
            full = name if name.startswith("SM_") else "SM_RoomRed" + name
            obj = self.bpy.data.objects.new(full, self.mesh(full))
            obj.location, obj.rotation_euler, obj.scale = (x, y, z), (0, math.radians(tilt), math.radians(yaw)), (scale,) * 3
            self.bpy.context.scene.collection.objects.link(obj)
            for slot in obj.material_slots if mats else ():
                own = slot.material.name.split("_seen")[0]
                if own in mats:
                    if mats[own] not in self.made:
                        self.made[mats[own]] = keep._material(mats[own], self.looks[mats[own]])
                    slot.link = "OBJECT"
                    slot.material = self.made[mats[own]]
            return obj

        def land(self, height, material, low, high, step=0.5, tile=1.3):
            """Ground from height(x, y), between two corners."""
            x, y = np.arange(low[0], high[0] + step, step), np.arange(low[1], high[1] + step, step)
            X, Y = np.meshgrid(x, y, indexing="ij")
            V, n, m = np.stack([X, Y, height(X, Y)], -1).reshape(-1, 3), len(x), len(y)
            i, j = np.meshgrid(np.arange(n - 1), np.arange(m - 1), indexing="ij")
            Q = np.stack([i * m + j, (i + 1) * m + j, (i + 1) * m + j + 1, i * m + j + 1], -1).reshape(-1, 4)
            mesh = self.bpy.data.meshes.new("land")
            mesh.from_pydata(V.tolist(), [], Q.tolist())
            mesh.uv_layers.new(name="UVMap").data.foreach_set("uv", (V[Q.reshape(-1), :2] / tile).astype(np.float32).ravel())
            mask = np.zeros((Q.size, 4), np.float32)
            mask[:, 2], mask[:, 3] = np.clip(0.5 + 0.35 * fbm(V[Q.reshape(-1)], 0.22, 3, 4), 0, 1), 1
            mesh.color_attributes.new("Mask", "BYTE_COLOR", "CORNER").data.foreach_set("color", mask.ravel())
            mesh.shade_smooth()
            if material not in self.made:
                self.made[material] = keep._material(material, self.looks[material])
            mesh.materials.append(self.made[material])
            self.bpy.context.scene.collection.objects.link(self.bpy.data.objects.new("land", mesh))

        def strewn(self, name, many, low, high, seed, height=lambda x, y: 0 * x, keep_off=None, scale=(0.7, 1.3), z=0.0):
            """Plants thrown over a field."""
            g = np.random.default_rng(seed)
            for _ in range(many):
                x, y = g.uniform(low[0], high[0]), g.uniform(low[1], high[1])
                if keep_off is None or not keep_off(x, y):
                    self.put(name, x, y, g.uniform(0, 360), float(height(np.array(x), np.array(y))) + z, g.uniform(*scale))

        def shot(self, path, eye, target, exposure, lens=23.0):
            self.hs.camera(eye, target, lens)
            self.bpy.context.scene.view_settings.exposure = exposure
            self.hs.render(path, "Blender preview of the red kit - not a game screenshot")
    return Red(samples, size, day)


LIFTED = {"Curtain_A": 1.86, "Curtain_B": 1.86, "Curtain_C": 1.86}


def views(folder, wanted, samples=40):
    """One sheet of four views for each piece."""
    import bpy
    folder.mkdir(parents=True, exist_ok=True)
    wide, high = 800, 600
    for name in KIT:
        if wanted and not any(w in name for w in wanted):
            continue
        short = name[len("SM_RoomRed"):]
        stage = a_stage(samples, (wide, high))
        stage.hs.world("HDRI_OvercastDay.hdr", 0.6, 1.0)
        obj = stage.put(name, z=LIFTED.get(short, 0.0))
        if short.startswith("Curtain_"):
            stage.put("CurtainPoles_A")
        V = np.empty(len(obj.data.vertices) * 3)
        obj.data.vertices.foreach_get("co", V)
        V = V.reshape(-1, 3) + [0, 0, LIFTED.get(short, 0.0)]
        low, top = V.min(0), V.max(0)
        low[2] = max(low[2], 0.0)
        c, size = (low + top) / 2, float(np.linalg.norm(top - low))
        stage.ground("MI_RedEarth", 60, -0.004, 1.3)
        stage.hs.light("SUN", (0, 0, 10), (4, 5, 4), 1.8, (1.0, 0.95, 0.88), angle=0.12)
        if size > 1.1:
            stage.man(top[0] + 0.55, min(0.3, c[1]), 200)
        slim = top[2] - low[2] > 2.5 * max(top[0] - low[0], top[1] - low[1]) and size < 5
        near = 1.75 if top[2] - low[2] > 2.2 and size < 8 else 2.0 if slim else 1.42 if size < 3 else 1.18
        out = np.ones((2 * high, 2 * wide, 4), np.float32)
        for k, d in enumerate(((-0.62, -1.0, 0.45), (0.95, 0.85, 0.65), (0.05, -1.0, 0.10), (0.42, -0.75, 0.30))):
            d = np.array(d) / np.linalg.norm(d)
            far = max(size * near * (0.55 if k == 3 else 1.0), 0.7)
            aim = c + [0, 0, 0.30 * size] if slim and k == 3 else c - [0, 0, 0.05 * size]
            path = folder / ("_%s_%d.jpg" % (name, k + 1))
            stage.shot(path, aim + d * far, aim, -0.1, 40)
            image = bpy.data.images.load(str(path))
            image.colorspace_settings.name = "Non-Color"
            pixels = np.empty(wide * high * 4, np.float32)
            image.pixels.foreach_get(pixels)
            row, column = 1 - k // 2, k % 2
            out[row * high:(row + 1) * high, column * wide:(column + 1) * wide] = pixels.reshape(high, wide, 4)
            bpy.data.images.remove(image)
            path.unlink()
        sheet = bpy.data.images.new("sheet", 2 * wide, 2 * high)
        sheet.colorspace_settings.name = "Non-Color"
        sheet.pixels.foreach_set(out.ravel())
        sheet.filepath_raw, sheet.file_format = str(folder / (name + ".jpg")), "JPEG"
        sheet.save(quality=90)
        print("views", name, flush=True)


def curtains(stage, points, kinds="AB", z=lambda x, y: 0.0):
    """A row of curtains along a line of points: a module every four metres, the last pole at its end."""
    k = 0
    for p, q in zip(points, points[1:]):
        p, q = np.asarray(p, float), np.asarray(q, float)
        count, yaw = max(1, int(round(np.linalg.norm(q - p) / 4.0))), math.degrees(math.atan2(*(q - p)[::-1]))
        for j in range(count):
            x, y = p + unit(q - p) * 4.0 * j
            stage.put("CurtainPoles_A", x, y, yaw, z(x, y))
            stage.put("Curtain_" + kinds[k % len(kinds)], x, y, yaw, z(x, y) + ROPE)
            k += 1
        x, y = p + unit(q - p) * 4.0 * count
        stage.put("CurtainPole_A", x, y, yaw + 180, z(x, y))


def the_ridge(folder, draft):
    """A path along a hillside, small banners beside it, whole pieces of the ridge behind."""
    stage = a_stage(24 if draft else 96, (1200, 675) if draft else (1920, 1080))
    stage.hs.world("HDRI_OvercastDay.hdr", 2.3, 0.75)
    stage.hs.light("SUN", (0, 0, 10), (7, 9, 2.6), 2.6, (1.0, 0.86, 0.68), angle=0.02)
    height = lambda x, y: 0.05 * fbm(np.stack([x, y, 0 * x], -1), 0.35, 3, 2) + 13.0 * smoothstep(5, 62, y + 0.10 * x) + 9.0 * smoothstep(40, 110, y - 0.35 * x + 6 * np.sin(x * 0.06))
    stage.land(height, "MI_RedSod", (-60, -14), (70, 120), 0.8, 2.0)
    g = np.random.default_rng(12)
    at = lambda x, y: float(height(np.array(float(x)), np.array(float(y))))
    placed = []
    for t in range(900):
        x, y = (0.9, 1.9) if t == 0 else (g.uniform(-13, 15), g.uniform(1.6, 26))
        if len(placed) < 46 and all(math.hypot(x - p, y - q) > 1.5 for p, q in placed):
            placed.append((x, y))
            kind = "DECAFBECFAE"[len(placed) - 1 if len(placed) < 11 else 1 + len(placed) % 10]      # one name is read, the others only seen
            stage.put("Nobori_" + kind, x, y, g.normal(-8, 16), at(x, y) - 0.02, g.uniform(0.96, 1.05), tilt=g.normal(0, 2.5),
                      mats=[None, {"MI_RedCloth": "MI_RedOld"}, {"MI_RedCloth": "MI_RedDeep"}, {"MI_RedBrown": "MI_RedCloth"}, {"MI_RedCloth": "MI_RedPale"}][int(g.integers(5))])
    for k, (x, y) in enumerate(((-26, 40), (2, 42), (30, 41), (-14, 53), (16, 54), (42, 56), (-40, 58), (0, 66), (28, 70), (-26, 72), (52, 78), (8, 84))):
        z = at(x, y)
        stage.put("Ridge_" + "AB"[k % 2], x, y, 180 * (k % 3 == 1) + g.uniform(-6, 6), z)
    stage.strewn("SM_GrassSusuki_A", 170, (-16, -5), (18, 34), 3, height, lambda x, y: abs(y + 0.4) < 1.5, (0.5, 1.0), -0.03)
    stage.strewn("SM_GrassTuft_A", 260, (-14, -7), (16, 24), 4, height, lambda x, y: abs(y + 0.4) < 1.1, (0.8, 1.6), -0.02)
    stage.man(-0.7, -0.6, 200, at(-0.7, -0.6))
    stage.man(3.4, 3.2, 20, at(3.4, 3.2))
    stage.shot(folder / "ridge.jpg", (-2.6, -6.4, 2.5), (1.2, 8, 2.6), 0.15, 22)
    stage.shot(folder / "ridge_wide.jpg", (-9, -11, 5.0), (4, 30, 7), 0.15, 26)


def the_camp(folder, draft):
    """The camp of the red ones at dusk: places to sleep under a roof, frames and cloth, the drum before the curtain, two horses at a rail."""
    stage = a_stage(32 if draft else 128, (1200, 675) if draft else (1920, 1080))
    stage.hs.world("HDRI_OvercastDay.hdr", 1.2, 0.16)
    stage.hs.light("SUN", (0, 0, 10), (9, 5, 1.35), 2.4, (1.0, 0.62, 0.34), angle=0.03)
    height = lambda x, y: 0.03 * fbm(np.stack([x, y, 0 * x], -1), 0.5, 3, 2)
    stage.land(height, "MI_RedEarth", (-30, -14), (30, 40), 0.5)
    curtains(stage, ((-11, 9.0), (-3, 9.4), (5, 9.0), (13, 7.4)), "ABBA")
    curtains(stage, ((-11.4, -3), (-11.0, 9.0)), "BAC")
    stage.put("Drum_A", 1.6, 6.6, 8)
    stage.put("Nobori_A", 4.4, 7.2, -6)
    stage.put("Nobori_B", -1.6, 7.8, 10)
    stage.put("Nobori_E", 6.7, 6.6, -12, mats={"MI_RedCloth": "MI_RedOld"})
    stage.put("SM_RoomLeanTo_A", -7.2, 5.6, 20)
    for k, (x, y, yaw) in enumerate(((-8.3, 4.2, 104), (-7.2, 4.5, 98), (-6.0, 4.8, 110))):
        stage.put("Bed_" + "ABC"[k], x, y, yaw)
    stage.put("Frame_A", -3.4, 2.4, 25)
    stage.put("Frame_B", -5.4, 0.6, 70)
    stage.put("Cloth_A", -1.5, 4.4, -12)
    stage.put("Thread_A", -3.9, 4.7, 12)
    stage.put("Cart_A", 11.6, -0.6, 250)
    stage.put("TetherRail_A", 9.6, 5.9, 172)
    stage.put("HorseTied_A", 8.5, 4.4, 97)
    stage.put("HorseTied_B", 10.6, 4.2, 82)
    stage.put("SM_RoomShield_A", 5.9, 3.0, 30)
    stage.put("SM_RoomSpearRack_A", 3.6, 8.3, 0)
    for x, y, yaw in ((12.6, 3.4, 20), (-9.4, -1.2, 100)):
        stage.put("SM_RoomRoadBales_A", x, y, yaw)
    for x, y in ((0.4, 1.4), (-9.2, 0.8)):
        stage.put("SM_RoomRoadTorch_A", x, y, 0)
        stage.hs.light("POINT", (x, y, 2.05), None, 90, (1.0, 0.46, 0.16), 0.10)
    stage.strewn("SM_GrassTuft_A", 150, (-14, -6), (15, 14), 5, height, lambda x, y: abs(x) < 9 and -2 < y < 6, (0.6, 1.3), -0.02)
    stage.man(1.5, -1.6, 190)
    stage.man(-3.0, 1.3, 150)
    stage.shot(folder / "camp.jpg", (2.9, -7.2, 2.5), (-0.6, 5, 1.2), 0.9, 22)
    stage.shot(folder / "camp_near.jpg", (-0.6, -0.9, 1.9), (-5.2, 4.2, 0.7), 0.9, 24)
    stage.shot(folder / "camp_horses.jpg", (4.6, -1.6, 2.1), (9.7, 5.2, 0.9), 0.9, 26)


def the_field(folder, draft):
    """The field of the commander: the mound with the banner in the middle, his horse six metres from it, two carts at the edge of a circle of 24 m, curtains four metres behind it."""
    stage = a_stage(32 if draft else 128, (1200, 675) if draft else (1920, 1080))
    stage.hs.world("HDRI_OvercastDay.hdr", 0.2, 0.30)
    stage.hs.light("SUN", (0, 0, 10), (-8, 7, 1.9), 3.0, (1.0, 0.68, 0.42), angle=0.03)
    height = lambda x, y: 0.05 * fbm(np.stack([x, y, 0 * x], -1), 0.30, 3, 2) * smoothstep(3, 6, np.hypot(x, y)) + 1.6 * smoothstep(22, 60, np.hypot(x, y))
    stage.land(height, "MI_RedEarth", (-60, -26), (60, 70), 0.6)
    top = MOUND[2]
    stage.put("Mound_A", 0, 0, 30)
    stage.put("Banner_A", 0, 0, 6, top)
    stage.put("Horse_A", 5.6, 2.2, 205)
    stage.put("Cart_B", -9.6, 4.6, 118)
    stage.put("Cart_B", 9.4, -4.9, -52)
    curtains(stage, ((-8, 16.2), (8, 16.2)), "ABBA")
    curtains(stage, ((-12.5, 14.2), (-8, 16.2)), "C")
    for k, (x, y, yaw) in enumerate(((-6.8, 15.0, 0), (6.6, 15.1, 5), (-10.6, 13.0, 14), (9.8, 14.0, -10), (13.0, 11.6, -16))):
        stage.put("Nobori_" + "BCAFE"[k], x, y, yaw, mats=({"MI_RedCloth": "MI_RedOld"} if k == 1 else None))
    stage.put("Drum_A", 3.0, 14.6, -4)
    stage.put("TetherRail_A", 13.6, 14.8, 160)
    stage.put("Cart_A", -14.8, 12.4, 30)
    stage.strewn("SM_GrassSusuki_A", 200, (-40, 13), (40, 46), 8, height, lambda x, y: math.hypot(x, y) < 18.5, (0.6, 1.1), -0.03)
    stage.strewn("SM_GrassTuft_A", 260, (-22, -14), (22, 24), 9, height, lambda x, y: math.hypot(x, y) < 6.5, (0.5, 1.4), -0.03)
    stage.man(-1.5, -6.2, 195)
    stage.man(2.7, 1.5, -20, top * 0.75)
    for k, (x, y, yaw) in enumerate(((-2.5, 1.9, 40), (-2.9, -0.5, 70))):
        stage.man(x, y, yaw, top * 0.55)
    stage.shot(folder / "field.jpg", (0.3, -11.2, 2.7), (0.4, 3, 1.55), 0.35, 23)
    stage.shot(folder / "field_near.jpg", (-3.2, -4.6, 2.0), (3.4, 2.4, 1.0), 0.35, 25)
    stage.shot(folder / "field_horse.jpg", (3.2, -1.4, 1.85), (5.9, 2.4, 0.25), 0.35, 28)


def the_tent(folder, draft):
    """Where the names are sewn: six places round the banner that lies on mats."""
    stage = a_stage(32 if draft else 128, (1200, 675) if draft else (1920, 1080))
    stage.hs.world("HDRI_OvercastDay.hdr", 0.8, 0.55)
    stage.hs.light("AREA", (1.5, -4.0, 4.5), (0, 0, 0), 260, (1.0, 0.95, 0.88), 3.0)
    stage.land(lambda x, y: 0.02 * fbm(np.stack([x, y, 0 * x], -1), 0.7, 3, 2), "MI_RedEarth", (-14, -10), (14, 14), 0.4)
    stage.put("BannerSpread_A")
    stage.put("Frame_A", -3.4, 1.0, 70)
    stage.put("Frame_B", 3.3, 1.7, -40)
    stage.put("Cloth_A", -1.2, 2.5, 6)
    stage.put("Thread_A", 1.2, 2.6, -8)
    curtains(stage, ((-6, 4.0), (6, 4.0)), "BAB")
    stage.man(1.9, -1.5, 150)
    stage.shot(folder / "tent.jpg", (1.9, -4.6, 2.3), (0.1, 0.8, 0.3), 0.35, 24)
    stage.shot(folder / "tent_name.jpg", (1.75, 1.95, 1.35), (1.12, 0.55, 0.0), 0.35, 32)


def the_small_things(folder, draft):
    """What the lines of the chapter speak of, from near: the door and the sparrow, the number and the knots, the bowls, the horse."""
    stage = a_stage(32 if draft else 96, (1000, 620) if draft else (1600, 1000))
    stage.hs.world("HDRI_OvercastDay.hdr", 0.6, 1.0)
    stage.hs.light("SUN", (0, 0, 10), (4, 5, 4), 1.8, (1.0, 0.95, 0.88), angle=0.12)
    stage.ground("MI_RedEarth", 60, -0.004, 1.3)
    stage.put("Fence_D")
    stage.put("Bed_C", 10, 0)
    stage.put("Bed_A", 10, 1.4)
    stage.put("Table_A", 20, 0)
    stage.put("Stool_A", 20.75, -0.62, 25)
    stage.put("Horse_A", 30, 0)
    stage.put("Nobori_D", 40, 0)
    stage.shot(folder / "small_door.jpg", (2.05, 2.7, 1.55), (2.15, 0.2, 0.78), -0.1, 32)
    stage.shot(folder / "small_sparrow.jpg", (2.42, 0.95, 1.40), (2.47, 0.1, 1.33), -0.1, 40)
    stage.shot(folder / "small_bed.jpg", (9.3, -1.5, 1.25), (10.45, 0.1, 0.12), -0.1, 30)
    stage.shot(folder / "small_table.jpg", (20.7, -1.6, 1.15), (20.15, 0.0, 0.25), -0.1, 32)
    stage.shot(folder / "small_horse.jpg", (31.6, 1.9, 1.7), (30.15, 0.0, 0.2), -0.1, 27)
    stage.shot(folder / "small_horse_back.jpg", (30.4, -2.7, 1.7), (30.2, 0.0, 0.2), -0.1, 27)


SCENES = {"ridge": the_ridge, "camp": the_camp, "field": the_field, "tent": the_tent, "small": the_small_things}


def pictures(arguments):
    folder, rest = Path(arguments[0]), [v for v in arguments[1:] if not v.startswith("--")]
    folder.mkdir(parents=True, exist_ok=True)
    asked = [v for v in rest if v in SCENES or v == "views"] or ["views", *SCENES]
    if "views" in asked:
        views(folder / "views", [v for v in rest if v not in SCENES and v != "views"], 14 if "--draft" in arguments else 40)
    for name in asked:
        if name in SCENES:
            SCENES[name](folder, "--draft" in arguments)


def main():
    arguments = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    if "--shared" in arguments:
        return shared()
    if "--pictures" in arguments:
        return pictures([v for v in arguments if v != "--pictures"])
    if "--licences" in arguments:
        return licences()
    wanted, check = [v for v in arguments if not v.startswith("--")], "--check" in arguments
    manifest = json.loads(MANIFEST.read_text(encoding="utf-8")) if MANIFEST.exists() else {}
    if not check:
        FBX.mkdir(parents=True, exist_ok=True)
        if not wanted or "sheets" in wanted or not (TEXTURES / "T_RedNames_D.jpg").exists():
            cloth_sheets(TEXTURES)
            coat_sheet(TEXTURES)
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
            print("%s: tris %s size %s hulls %d %.1fs %d kB" % (name, facts["triangles"], facts["size_m"], facts["collision_hulls"], time.time() - start, (FBX / (name + ".fbx")).stat().st_size // 1000), flush=True)
        manifest = {name: manifest[name] for name in sorted(manifest) if name in KIT}
        MANIFEST.write_text(json.dumps(manifest, indent=1) + "\n", encoding="utf-8")
        LOOKS.write_text("{\n" + ",\n".join(" %s: %s" % (json.dumps(name), json.dumps(MATERIALS[name])) for name in MATERIALS) + "\n}\n", encoding="utf-8")
    bad, both = [], two_sided()
    for name in sorted(manifest):
        if wanted and not any(w in name for w in wanted):
            continue
        share, places = seen_from_behind(name, both)
        if share > 0.0012:                                # single edges of splinters and stalks
            bad.append("%s: %.3f %% of what one sees of it are back faces, which the engine leaves out: %s" % (name, share * 100, "; ".join("%s at %s (%d)" % (h[0], h[1:], n) for n, h in places)))
        if name.startswith("SM_RoomRedFence_"):          # an arrow flies over what stops a body
            reach = hulls_top()
            if not 0.95 <= reach <= FENCE_STOPS + 0.01 or manifest[name]["posts"]:
                bad.append("%s: its hulls reach up to %.3f m, posts %s; an arrow at 1.30 m has to pass" % (name, reach, manifest[name]["posts"]))
        stops = run_into(name)
        if len(stops) > 3 and name[len("SM_RoomRed"):] not in HOLLOW:
            bad.append("%s: its hulls reach more than 0.12 m past what one sees at %d places, one of them %s" % (name, len(stops), stops[len(stops) // 2]))
    bad += [] if wanted else check_measures(manifest)
    if bad:
        raise SystemExit("\n".join(bad))


if __name__ == "__main__":
    main()
