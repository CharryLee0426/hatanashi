"""Build the people of chapter 1: MakeHuman (CC0) bodies made with MPFB, dressed by our own scripts, all on one skeleton.

Run Tools/Art/fetch_character_sources.py first, then
  BLENDER_USER_RESOURCES=SourceArt/_cache/blender_user Blender -b --python SourceArt/scripts/build_character.py -- [--skip-bake] [--jobs N] [name ...]
A name selects every person whose asset name contains it. --skip-bake keeps the skin textures, --repaint paints wrinkles and hairs
again on what Blender has baked last time (SourceArt/_cache/character/bake; only right while the shape of the head is the same).
With more than one person each gets a Blender of its own, N (4) at a time.

Who wears what is in character_cast.py, garments and armour in character_wear.py and character_kosode.py, hair, eyes and
skin in character_head.py, wrinkles, weather and the movement of the face in character_face.py. Everything is modelled in the A-pose of the UE-style "game_engine" rig. +X is the character's
left, the face looks to -Y. Each file holds three merged meshes <name>_LOD0.._LOD2 under the LOD group <name>.
"""
import json
import math
import shutil
import subprocess
import sys
import time
from itertools import combinations
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import bmesh
import bpy
import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree
from mathutils.kdtree import KDTree

import character_face
import character_gear
import character_head
import character_near
import hata_fbx
import hata_materials
from character_cast import ASIAN, PEOPLE as CHAPTER_1
from character_cast_ch2 import PEOPLE as CHAPTER_2
from character_cast_ch3 import PEOPLE as CHAPTER_3
from character_cast_ch4 import PEOPLE as CHAPTER_4
from character_cast_ch5 import BUDGETS, PEOPLE as CHAPTER_5
from character_wear import LIFT, Dresser, Surface, coords
from hata_mesh import Asset, clear_scene, frame, smoothstep, triangles, unit

ROOT = Path(__file__).resolve().parents[2]
PARTS = ROOT / "SourceArt" / "_cache" / "character" / "parts"
BAKED = ROOT / "SourceArt" / "_cache" / "character" / "bake"
TEXTURES = ROOT / "SourceArt" / "textures"
FBX = ROOT / "SourceArt" / "fbx"
MANIFEST = ROOT / "SourceArt" / "asset_manifest.json"
BUDGET = {True: (300000, 70000, 22000), False: (60000, 24000, 8000)}         # triangles per level: the player, everybody else
MASK = "SM_GonzoMask_C"
PEOPLE = CHAPTER_1 + CHAPTER_2 + CHAPTER_3 + CHAPTER_4 + CHAPTER_5
ENEMIES = ("SK_ashigaru_swarmer", "SK_spear_wall", "SK_archer", "SK_charger")        # nobody sees their faces from close up
# Joints of the player. Clothes are cut to these, see Fit.
MARKS = dict(ankle=0.079, knee=0.476, hip=0.871, shoulder=1.304, neck=1.404, head=1.494)
SHOULDER, EYE, EYES_APART, EYE_TO_CROWN = 0.182, np.array([0.0, -0.118, 1.538]), 0.0577, 0.115


class Fit:
    """Maps a body of another size into the player's proportions, where all clothes are cut, and back."""

    def __init__(self, J):
        names = dict(ankle="l-ankle", knee="l-knee", hip="l-upper-leg", shoulder="l-shoulder", neck="neck", head="head")
        self.real = np.array([0.0] + [float(J[names[k]][2]) for k in MARKS])
        self.cut = np.array([0.0] + list(MARKS.values()))
        self.size = float(self.real[4] / self.cut[4])           # legs and trunk
        self.wide = float(J["l-shoulder"][0]) / SHOULDER
        self.y = float(J["l-shoulder"][1]) + 0.010 * self.wide

    def _z(self, z, a, b):
        above = b[-1] + (z - a[-1]) * (b[-1] / a[-1])
        return np.where(z > a[-1], above, np.interp(z, a, b))

    def there(self, P):
        P = np.asarray(P, float)
        return np.stack([P[..., 0] / self.wide, (P[..., 1] - self.y) / self.wide, self._z(P[..., 2], self.real, self.cut)], -1)

    def back(self, P):
        return np.stack([P[..., 0] * self.wide, P[..., 1] * self.wide + self.y, self._z(P[..., 2], self.cut, self.real)], -1)


class HeadFit:
    """The same for the head: moved and scaled until the eyes are where the player's are."""

    def __init__(self, J, V):
        self.eye = (J["l-eye"] + J["r-eye"]) / 2
        crown = V[np.abs(V[:, 0]) < 0.05][:, 2].max()
        self.size = float(((J["l-eye"][0] - J["r-eye"][0]) / EYES_APART + (crown - self.eye[2]) / EYE_TO_CROWN) / 2)

    def there(self, P):
        return (np.asarray(P, float) - self.eye) / self.size + EYE

    def back(self, P):
        return (np.asarray(P, float) - EYE) * self.size + self.eye


# Body ------------------------------------------------------------------------------------------------------------------
def make_body(person):
    from bl_ext.user_default.mpfb.services import HumanService, LocationService, TargetService
    for obj in list(bpy.data.objects):
        bpy.data.objects.remove(obj)
    macro = TargetService.get_default_macro_info_dict()
    macro.update(person.macro, race=ASIAN)
    body = HumanService.create_human(scale=0.1, macro_detail_dict=macro)
    folder = Path(LocationService.get_mpfb_data("targets"))
    for name, weight in person.targets.items():
        path = folder / f"{name}.target.gz"
        assert path.exists(), f"MakeHuman has no target {name}"
        TargetService.load_target(body, str(path), weight=weight)
    parts = {}
    for kind, path in (("Eyes", "eyes/high-poly/high-poly.mhclo"), ("Eyelashes", "eyelashes/eyelashes01/eyelashes01.mhclo")):
        parts[kind] = HumanService.add_mhclo_asset(str(PARTS / path), body, kind, subdiv_levels=0)
    TargetService.bake_targets(body)
    joints = {}
    groups = {g.index: g.name for g in body.vertex_groups}
    for v in body.data.vertices:
        for g in v.groups:
            if groups[g.group].startswith("joint-"):
                joints.setdefault(groups[g.group][6:], []).append(np.array(v.co))
    joints = {k: np.mean(v, 0) + [0, 0, LIFT] for k, v in joints.items()}
    for obj in [body, *parts.values()]:
        for v in obj.data.vertices:
            v.co.z += LIFT
        obj.modifiers.clear() if obj is not body else None
    rig = HumanService.add_builtin_rig(body, "game_engine")
    for modifier in list(body.modifiers):
        if modifier.type == "MASK":
            body.modifiers.remove(modifier)
    keep = body.vertex_groups["body"].index
    bm = bmesh.new()
    bm.from_mesh(body.data)
    deform = bm.verts.layers.deform.active
    bmesh.ops.delete(bm, geom=[v for v in bm.verts if keep not in v[deform]], context="VERTS")
    bm.to_mesh(body.data)
    bm.free()
    return body, parts, rig, joints


def group_indices(obj, name, limit=0.5):
    index = obj.vertex_groups[name].index
    return np.array([v.index for v in obj.data.vertices if any(g.group == index and g.weight > limit for g in v.groups)])


def set_coords(me, V):
    me.vertices.foreach_set("co", np.asarray(V, float).ravel())
    me.update()


def enclosed(P, axis, tree, reach=0.34):
    """Points with cloth all round them, seen at right angles to `axis`; one gap in twelve does not count."""
    e1, e2 = frame(axis)
    gaps = np.zeros(len(P), int)
    for t in np.linspace(0, 2 * math.pi, 12, endpoint=False):
        way = Vector(math.cos(t) * e1 + math.sin(t) * e2)
        gaps += [tree.ray_cast(Vector(p), way, reach)[0] is None for p in P]
    return gaps < 2


def deep_inside(V, tree, joints):
    """What nobody sees even if he looks into the cloth. Returns the skin of thighs and seat that goes, because the cloth closes round it and goes
    on for a hand's breadth further down, and for the elbows the points as they are drawn back into the sleeve: there one could see a stump."""
    size = joints["l-shoulder"][2] / MARKS["shoulder"]
    gone, out = np.zeros(len(V), bool), V.copy()
    for side, s in (("l", 1), ("r", -1)):
        hip, knee, ankle = (joints[f"{side}-{k}"] for k in ("upper-leg", "knee", "ankle"))
        some = np.nonzero((V[:, 0] * s >= 0) & (V[:, 0] * s < 0.27 * size) & (V[:, 2] > knee[2] + 0.11 * size) & (V[:, 2] < hip[2] + 0.02 * size))[0]        # a knee bends out of short trousers
        heights = np.arange(ankle[2] + 0.03 * size, hip[2] + 0.03 * size, 0.012)
        middle = np.where((heights > knee[2])[:, None], hip + (knee - hip) * ((heights - hip[2]) / (knee[2] - hip[2]))[:, None], knee + (ankle - knee) * ((heights - knee[2]) / (ankle[2] - knee[2]))[:, None])
        shut = enclosed(middle, [0, 0, 1.0], tree)
        for i, near in zip(some, enclosed(V[some], [0, 0, 1.0], tree)):
            on = (heights < V[i, 2] + 0.01) & (heights > V[i, 2] - 0.15 * size)
            gone[i] = near and shut[on].all()

        shoulder, elbow, wrist = (joints[f"{side}-{k}"] for k in ("shoulder", "elbow", "hand"))
        upper, lower = np.linalg.norm(elbow - shoulder), np.linalg.norm(wrist - elbow)
        run = np.arange(0.40 * upper, upper + lower, 0.01)
        on = np.where((run < upper)[:, None], shoulder + (elbow - shoulder) * (run / upper)[:, None], elbow + (wrist - elbow) * ((run - upper) / lower)[:, None])
        closed = np.array([enclosed(p[None], (elbow - shoulder) if q < upper else (wrist - elbow), tree)[0] for p, q in zip(on, run)])
        end = run[np.argmin(closed)] if not closed.all() else run[-1]                 # so far the sleeve goes on
        for a, b, start, length in ((shoulder, elbow, 0.0, upper), (elbow, wrist, upper, lower)):
            along = unit(b - a)
            u = (V - a) @ along
            axis = a + u[:, None] * along
            mine = (u > (0.40 * length if start == 0 else 0)) & (u <= length) & (np.linalg.norm(V - axis, axis=1) < 0.085 * size) & (V[:, 0] * s > 0)
            share = 0.52 * smoothstep(0.40 * upper, 0.60 * upper, start + u) * smoothstep(end - 0.05 * size, end - 0.13 * size, start + u)
            out = np.where(mine[:, None], V + (axis - V) * share[:, None], out)
    return gone, out


def covered(V, me, tree, joints, margin, sink, reach=0.10, cuff=None, collar=None, deep=False):
    """Skin that the clothes hide from every side. It is removed, so that it cannot poke through in motion.

    With `sink` the skin next to it is pressed below cloth that touches it; V changes. `cuff`: how many rings of skin stay inside a sleeve,
    at the sides and on the back, if that is less than `margin`; more would come through the cloth in a deep squat or a bow.
    With `cuff` the ribs count as covered although one could look at them up the sleeve. `collar`: so far from the middle the whole margin
    stays on the chest nevertheless, because one looks into the collar there.

    Below, `seen[...] |= ...` takes only one of the edges that meet in a point, so here and there the margin is a ring or more too narrow. The
    margins of chapters 1 and 2 were chosen with that and their bodies are looked through; only what lies inside `collar` counts every edge.
    """
    N = np.empty(len(me.vertices) * 3)
    me.vertices.foreach_get("normal", N)
    N = N.reshape(-1, 3)
    hidden = np.zeros(len(V), bool)
    hands = np.zeros(len(V), bool)
    for side in "lr":
        wrist, elbow = joints[f"{side}-hand"], joints[f"{side}-elbow"]
        hands |= ((V - wrist) @ unit(wrist - elbow) > -0.035) & (V[:, 0] * (1 if side == "l" else -1) > 0.7 * abs(wrist[0]))
    for i in np.nonzero((V[:, 2] < joints["head"][2] - 0.01) & ~hands)[0]:
        n = N[i]
        a = unit(np.cross(n, [0.3, 0.5, 0.8]))
        b = np.cross(n, a)
        at = Vector(V[i] + n * 0.0015)
        rays = (0 * n, 1.7 * a, -1.7 * a, 1.7 * b, -1.7 * b, 0.8 * (a + b), -0.8 * (a + b), 0.8 * (a - b), 0.8 * (b - a))
        low, high = joints["l-upper-leg"][2], joints["l-shoulder"][2] + 0.02
        spare = 0 if cuff is None or not low < V[i, 2] < high or not 0.085 < abs(V[i, 0]) < 1.25 * joints["l-shoulder"][0] else 5 if abs(n[0]) > 0.5 and n[2] < 0.3 else 2
        for d in rays:
            spare -= tree.ray_cast(at, Vector(unit(n + d)), reach)[0] is None
            if spare < 0:
                break
        hidden[i] = spare >= 0
    if cuff is not None:                # the armpit side of the upper arm: every sleeve reaches further down
        for side in "lr":
            a, b = joints[f"{side}-shoulder"], joints[f"{side}-elbow"]
            u = (V - a) @ (b - a) / ((b - a) @ (b - a))
            hidden |= (u > 0.0) & (u < 0.52) & (N[:, 2] < 0.1) & (np.linalg.norm(V - a - u[:, None] * (b - a), axis=1) < 0.10) & ~hands
    under = hidden.copy()
    # What stays gives way to cloth that lies on it.
    for i in np.nonzero(~hidden & ~hands & (V[:, 2] < joints["head"][2] - 0.01) & (V[:, 2] > joints["l-ankle"][2] + 0.03))[0] if sink else ():
        n = N[i]
        hit = tree.ray_cast(Vector(V[i] - n * 0.014), Vector(n), 0.019)[0]
        if hit is not None:
            V[i] -= n * (0.0055 - ((np.array(hit) - V[i]) @ n))
    # Keep a margin under every edge of cloth.
    e = np.empty(len(me.edges) * 2, np.int32)
    me.edges.foreach_get("vertices", e)
    e = e.reshape(-1, 2)
    waist, sleeve = None, np.zeros(len(V), bool)
    chest = (np.abs(V[:, 0]) < (collar or 0)) & (V[:, 1] < joints["l-shoulder"][1]) & (V[:, 2] > joints["l-shoulder"][2] - 0.16)
    for ring in range(margin):
        if ring == cuff:
            top, wide = joints["l-shoulder"][2], joints["l-shoulder"][0] / 0.182
            x, front = np.abs(V[:, 0]) / wide, V[:, 1] < joints["l-shoulder"][1]
            sleeve = hidden & (V[:, 2] > joints["l-upper-leg"][2] - 0.02) & (V[:, 2] < top + np.where(x > 0.092, 0.105, 0.055)) & (x < 0.26) & ~(front & (x < (collar or 0.105))) & ~((x < 0.090) & (V[:, 2] > top - 0.02))
            for side in "lr":
                a, b = joints[f"{side}-shoulder"], joints[f"{side}-elbow"]
                u = (V - a) @ (b - a) / ((b - a) @ (b - a))
                sleeve |= hidden & (u > 0.0) & (u < 1.15) & (np.linalg.norm(V - a - u[:, None] * (b - a), axis=1) < 0.10)
                a, b = joints[f"{side}-knee"], joints[f"{side}-ankle"]          # a wrapped shin: the wraps and the trousers part at the back of a bent knee
                u = (V - a) @ (b - a) / ((b - a) @ (b - a))
                near = (np.linalg.norm(V - a - u[:, None] * (b - a), axis=1) < 0.10) & (V[:, 0] * a[0] > 0)
                shin = near & (u > 0.12) & (u < 0.45)
                if hidden[shin].mean() > 0.9:
                    sleeve |= near & (u > -0.25) & (u < 0.45)
        if ring == 1:                   # nothing opens at the belt, and there the cloth moves most when he squats
            low, high = np.array((0.49, 0.69)) * joints["head"][2] / 0.87          # of his height: a child's neck is where a man's belt is
            waist = hidden & (np.abs(V[:, 0]) < 0.19) & (V[:, 2] > low) & (V[:, 2] < high)
        seen = np.zeros(len(V), bool)
        seen[e[:, 0]] |= ~hidden[e[:, 1]]
        seen[e[:, 1]] |= ~hidden[e[:, 0]]
        if collar:
            every = np.zeros(len(V), bool)
            np.logical_or.at(every, e.ravel(), ~hidden[e[:, ::-1]].ravel())
            seen |= every & chest
        hidden &= ~seen
    if cuff is not None:                # beside the neck the skin has to stay, but lower: the collar moves with the neck and the coat with the arm
        x = np.abs(V[:, 0]) / (joints["l-shoulder"][0] / 0.182)
        low = under & ~hidden & (V[:, 2] > joints["l-shoulder"][2] - 0.03) & (V[:, 2] < joints["neck"][2] + 0.02)
        V -= N * (0.011 * np.clip((x - 0.045) / 0.020, 0, 1) * low)[:, None]
    if deep:
        gone, V[:] = deep_inside(V, tree, joints)
        sleeve = sleeve | gone
        side = under & chest & ~hidden              # one looks into the collar there, but never as far as the ribs
        V -= N * (0.012 * smoothstep(0.070, 0.105, np.abs(V[:, 0]) / (joints["l-shoulder"][0] / 0.182)) * side)[:, None]
    return hidden | sleeve if waist is None else hidden | waist | sleeve


# Output ----------------------------------------------------------------------------------------------------------------
def material(name):
    return bpy.data.materials.get("MI_" + name) or bpy.data.materials.new("MI_" + name)


def activate(obj):
    for o in bpy.context.selected_objects:
        o.select_set(False)
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj


def neutral_mask(me):
    for a in list(me.color_attributes):
        me.color_attributes.remove(a)
    layer = me.color_attributes.new("Mask", "BYTE_COLOR", "CORNER")
    layer.data.foreach_set("color", np.tile([0.0, 0.0, 0.5, 1.0], len(me.loops)).astype(np.float32))


def object_of(asset, back):
    me = asset.build(60)
    set_coords(me, back(coords(me)))
    if "BagAt" in me.attributes:
        at = np.empty(len(me.vertices) * 3, np.float32)
        me.attributes["BagAt"].data.foreach_get("vector", at)
        me.attributes["BagAt"].data.foreach_set("vector", back(at.reshape(-1, 3)).astype(np.float32).ravel())
    obj = bpy.data.objects.new(asset.name, me)
    bpy.context.scene.collection.objects.link(obj)
    return obj


def hang_tail(obj, joints, outfit):
    """A long tail of hair turns with the head only as far as the neck. Below that it lies on the robe and goes with it."""
    neck = joints["neck"]
    size = joints["l-shoulder"][2] / MARKS["shoulder"]
    names, cloth = [g.name for g in outfit.vertex_groups], [v for v in outfit.data.vertices if v.co.y > 0 and abs(v.co.x) < 0.10 * size]
    tree = KDTree(len(cloth))
    for i, v in enumerate(cloth):
        tree.insert(v.co, i)
    tree.balance()
    for v in obj.data.vertices:
        if v.co.y > neck[1] + 0.045 * size:
            share = float(np.clip((neck[2] + 0.030 * size - v.co.z) / (0.080 * size), 0, 1))
            share = share * share * (3 - 2 * share)
            if share > 0.01:
                below = cloth[tree.find(v.co)[1]].groups
                total = max(sum(g.weight for g in below), 1e-9)
                obj.vertex_groups["head"].add([v.index], 1 - share, "REPLACE")
                for g in below:
                    obj.vertex_groups[names[g.group]].add([v.index], share * g.weight / total, "ADD")


def even_weights(obj, soft, body, rounds=16, reach=0.016, limit=8):
    """Evens out the weights of cloth. Nearest-point weights jump at the armpit and between the legs.

    Points on the same spot count as one, otherwise a hem tears off the cloth it is sewn to. What is small and lies on a
    garment (patches, stitches, neckbands) moves like the garment below it, not like the skin.
    """
    me, groups = obj.data, len(obj.vertex_groups)
    W = np.zeros((len(me.vertices), groups))
    for v in me.vertices:
        for g in v.groups:
            W[v.index, g.group] = g.weight
    ids = np.nonzero(soft)[0]
    if not len(ids):
        return
    V = coords(me)
    _, first, node = np.unique(np.round(V[ids] / 2e-5).astype(np.int64), axis=0, return_index=True, return_inverse=True)
    node, n = node.ravel(), len(first)
    where = np.full(len(V), -1)
    where[ids] = node
    e = np.empty(len(me.edges) * 2, np.int32)
    me.edges.foreach_get("vertices", e)
    e = where[e.reshape(-1, 2)]
    e = np.unique(np.sort(e[(e >= 0).all(1) & (e[:, 0] != e[:, 1])], 1), axis=0)
    near = np.maximum(np.bincount(e.ravel(), minlength=n), 1)[:, None]
    X = np.zeros((n, groups))
    np.add.at(X, node, W[ids])
    X /= np.maximum(X.sum(1), 1e-9)[:, None]
    if "Hang" in me.attributes:         # the side of a jacket is nearer to the arm than to the trunk, but the trunk carries it
        hang = np.empty(len(me.vertices), np.float32)
        me.attributes["Hang"].data.foreach_get("value", hang)
        hang = hang[ids][first].astype(float)
        names = [g.name for g in obj.vertex_groups]
        arm = {g.index for g in body.vertex_groups if g.name.startswith(("upperarm", "lowerarm", "hand", "thumb", "index", "middle", "ring", "pinky"))}
        carry = [v for v in body.data.vertices if sum(g.weight for g in v.groups if g.group in arm) < 0.02]
        tree = KDTree(len(carry))
        for i, v in enumerate(carry):
            tree.insert(v.co, i)
        tree.balance()
        for i in np.nonzero(hang > 0)[0]:
            w = np.zeros(groups)
            for g in carry[tree.find(V[ids[first[i]]])[1]].groups:
                name = body.vertex_groups[g.group].name
                if name in names:
                    w[names.index(name)] = g.weight
            X[i] = X[i] * (1 - hang[i]) + w / max(w.sum(), 1e-9) * hang[i]

    bag = np.zeros(n)
    if "Bag" in me.attributes:          # the lower corner of a sleeve is nearer to the hip than to the arm that carries it
        at, bag = np.empty(len(me.vertices) * 3, np.float32), np.empty(len(me.vertices), np.float32)
        me.attributes["BagAt"].data.foreach_get("vector", at)
        me.attributes["Bag"].data.foreach_get("value", bag)
        at, bag = at.reshape(-1, 3)[ids][first], bag[ids][first].astype(float)
        names = [g.name for g in obj.vertex_groups]
        hand = {g.index for g in body.vertex_groups if g.name.startswith(("hand", "thumb", "index", "middle", "ring", "pinky"))}
        carry = [v for v in body.data.vertices if sum(g.weight for g in v.groups if g.group in hand) < 0.02]       # a cuff lies on the hand, but it does not turn with it
        tree = KDTree(len(carry))
        for i, v in enumerate(carry):
            tree.insert(v.co, i)
        tree.balance()
        for i in np.nonzero(bag > 0)[0]:
            w = np.zeros(groups)
            for g in carry[tree.find(at[i])[1]].groups:
                name = body.vertex_groups[g.group].name
                if name in names:
                    w[names.index(name)] = g.weight
            X[i] = X[i] * (1 - bag[i]) + w / max(w.sum(), 1e-9) * bag[i]

    def smooth(X, rounds):
        for _ in range(rounds):
            total = np.zeros_like(X)
            np.add.at(total, e[:, 0], X[e[:, 1]])
            np.add.at(total, e[:, 1], X[e[:, 0]])
            X = 0.5 * X + 0.5 * total / near
        return X / np.maximum(X.sum(1), 1e-9)[:, None]

    X = smooth(X, rounds)
    part = np.arange(n)                     # connected parts
    while True:
        low = part.copy()
        np.minimum.at(low, e[:, 0], part[e[:, 1]])
        np.minimum.at(low, e[:, 1], part[e[:, 0]])
        low = low[low]
        if (low == part).all():
            break
        part = low
    size = np.bincount(part, minlength=n)[part]
    large = size > 0.25 * size.max()
    P = V[ids][first]
    tree = KDTree(int(large.sum()))
    for i in np.nonzero(large)[0]:
        tree.insert(P[i], int(i))
    tree.balance()
    reach = np.full(n, reach)
    if "Laid" in me.attributes:         # a stole stands further off, and every point of it has to go with the robe
        laid = np.empty(len(me.vertices), np.float32)
        me.attributes["Laid"].data.foreach_get("value", laid)
        laid = laid[ids][first]
        reach = np.where(laid < 0, 0.0, np.maximum(reach, laid))        # below zero: it goes with the trunk ("Hang") and with no garment
    trunk = tree
    if (bag < 0).any():
        trunk = KDTree(int((large & (bag <= 0)).sum()))
        for i in np.nonzero(large & (bag <= 0))[0]:
            trunk.insert(P[i], int(i))
        trunk.balance()
    for i in np.nonzero(~large)[0]:
        found = [(k, d) for _, k, d in (trunk if bag[i] < 0 else tree).find_n(P[i], 4) if d < reach[i]]
        if found:
            w = np.array([1 / (d + 0.002) for _, d in found])
            X[i] = (X[[k for k, _ in found]] * w[:, None]).sum(0) / w.sum()
    X = np.where(large[:, None], X, smooth(X, 4))
    X[X < np.sort(X, 1)[:, -limit][:, None]] = 0
    for k, group in enumerate(obj.vertex_groups):
        group.remove(ids.tolist())
        w = X[node, k]
        for i in np.nonzero(w > 0.002)[0]:
            group.add([int(ids[i])], float(w[i]), "REPLACE")


def numbers(me):
    """Where the points of an Asset with `numbered` have gone, by their old number; None for any other."""
    if "Origin" not in me.attributes:
        return None
    old = np.empty(len(me.vertices), np.int32)
    me.attributes["Origin"].data.foreach_get("value", old)
    return {int(j): i for i, j in enumerate(old)}


def bind(obj, asset, body, bones, only=None):
    """Cloth takes the weights of the skin below it, evened out; stiff parts take the weights they were built with."""
    for name in bones:
        obj.vertex_groups.new(name=name)
    count = len(obj.data.vertices)
    if only:
        obj.vertex_groups[only].add(range(count), 1.0, "REPLACE")
        return
    copy = obj.modifiers.new("weights", "DATA_TRANSFER")
    copy.object, copy.use_vert_data = body, True
    copy.data_types_verts, copy.vert_mapping = {"VGROUP_WEIGHTS"}, "POLYINTERP_NEAREST"
    copy.layers_vgroup_select_src, copy.layers_vgroup_select_dst = "ALL", "NAME"
    activate(obj)
    bpy.ops.object.modifier_apply(modifier=copy.name)
    piece = np.zeros(count, np.int32)
    if "Piece" in obj.data.attributes:
        obj.data.attributes["Piece"].data.foreach_get("value", piece)
    even_weights(obj, piece == 0, body)
    if "Hold" in obj.data.attributes:
        hold = np.empty(count, np.float32)
        obj.data.attributes["Hold"].data.foreach_get("value", hold)
        for v in obj.data.vertices:
            if hold[v.index] > 0.01 and piece[v.index] == 0:
                share = float(hold[v.index])
                for g in v.groups:
                    g.weight *= 1 - share
                for bone, weight in asset.held_by.items():
                    obj.vertex_groups[bone].add([v.index], weight * share, "ADD")
    starts, now = np.concatenate([[0], np.cumsum([len(v) for v in asset.V])]), numbers(obj.data)
    for k, shares in asset.given.items():
        for j in range(starts[k], starts[k + 1]):
            i = j if now is None else now.get(j)
            if i is None:
                continue
            own = {obj.vertex_groups[g.group].name: g.weight for g in obj.data.vertices[i].groups}
            for bone, into in (("calf_l", "thigh_l"), ("calf_r", "thigh_r")):       # what hangs over a knee does not bend with it
                own[into] = own.get(into, 0) + own.pop(bone, 0)
            keep = float(shares[None][j - starts[k]])
            new = {bone: w * keep / max(sum(own.values()), 1e-9) for bone, w in own.items()}
            for bone, w in shares.items():
                if bone is not None:
                    new[bone] = new.get(bone, 0) + float(w[j - starts[k]])
            for g in obj.vertex_groups:
                g.remove([i])
            for bone, w in new.items():
                if w > 0.002:
                    obj.vertex_groups[bone].add([i], w, "REPLACE")
    if "Piece" in obj.data.attributes:
        for k in np.unique(piece[piece > 0]):
            ids = np.nonzero(piece == k)[0].tolist()
            for g in obj.vertex_groups:
                g.remove(ids)
            for bone, weight in asset.pieces[k].items():
                obj.vertex_groups[bone].add(ids, weight, "REPLACE")


def tidy(obj, bones):
    """One UV layer, one mask, no left-over data, so that all parts can be joined."""
    me = obj.data
    if "Mask" not in me.color_attributes:
        neutral_mask(me)
    for g in list(obj.vertex_groups):
        if g.name not in bones:
            obj.vertex_groups.remove(g)
    while len(me.uv_layers) > 1:
        me.uv_layers.remove(me.uv_layers[-1])
    me.uv_layers[0].name = "UVMap"
    for name in ("Piece", "Hang", "Bag", "BagAt", "Hold", "Laid", "Origin"):
        if name in me.attributes:
            me.attributes.remove(me.attributes[name])
    if obj.data.shape_keys:
        obj.shape_key_clear()
    obj.modifiers.clear()
    obj.parent = None


def worn_name(material):
    """What a body wears has materials of its own (people_assets.py), so that the props keep theirs."""
    name = material.removeprefix("MI_")
    return "MI_" + hata_materials.worn(name)


def set_moves(me, ways, lids):
    """How far every point goes when the lids close (`lids` 1) or the mouth opens (0), for pack_masks()."""
    me.attributes.new("Move", "FLOAT_VECTOR", "POINT").data.foreach_set("vector", np.asarray(ways, np.float32).ravel())
    me.attributes.new("Lid", "FLOAT", "POINT").data.foreach_set("value", np.asarray(lids, np.float32).ravel())


def pack_masks(me):
    """The masks once more as coordinates: R and G in the second layer, B in the third. Unreal 5.8 leaves the vertex colour out when
    it builds a skinned mesh for Nanite. The importer turns V around, therefore 1 - G.

    Skin, lashes and hair know neither dirt nor moss. There the same places say how the point moves (character_face.py), in
    centimetres along Unreal's axes: X and Y instead of R and G, Z in the free half of the third layer. For skin and lashes B is
    1 where the way belongs to the lids and 0 where it belongs to the mouth; on hair it stays the tone, a beard only speaks."""
    loops = np.empty(len(me.loops), np.int32)
    me.loops.foreach_get("vertex_index", loops)
    rgba = np.empty(len(loops) * 4, np.float32)
    me.color_attributes["Mask"].data.foreach_get("color", rgba)
    r, g, b, _ = rgba.reshape(-1, 4).T
    z = np.ones(len(loops))
    if "Move" in me.attributes:
        kinds = [hata_materials.DEFS[m.name.removeprefix("MI_")].get("kind") for m in me.materials]
        used, count = np.empty(len(me.polygons), np.int32), np.empty(len(me.polygons), np.int32)
        me.polygons.foreach_get("material_index", used)
        me.polygons.foreach_get("loop_total", count)
        kind = np.repeat(np.array([("skin", "lash", "hair").index(k) if k in ("skin", "lash", "hair") else 9 for k in kinds])[used], count)
        way, lid = np.empty(len(me.vertices) * 3, np.float32), np.empty(len(me.vertices), np.float32)
        me.attributes["Move"].data.foreach_get("vector", way)
        me.attributes["Lid"].data.foreach_get("value", lid)
        way = way.reshape(-1, 3)[loops] * [100, -100, 100]
        r, g, z = np.where(kind < 9, way[:, 0], r), np.where(kind < 9, way[:, 1], g), np.where(kind < 9, way[:, 2], 1)
        b = np.where(kind < 2, lid[loops] > 0.5, b)
        for name in ("Move", "Lid"):
            me.attributes.remove(me.attributes[name])
    for name, u, v in (("MaskRG", r, 1 - g), ("MaskB", b, 1 - z)):
        me.uv_layers.new(name=name, do_init=False).data.foreach_set("uv", np.stack([u, v], 1).astype(np.float32).ravel())
    me.uv_layers.active_index = 0
    me.uv_layers[0].active_render = True


def soften(me):
    """Cards take the normals that were set for them, everything else keeps its own."""
    if "Soft" not in me.attributes:
        return
    soft = np.empty(len(me.vertices) * 3, np.float32)
    me.attributes["Soft"].data.foreach_get("vector", soft)
    me.attributes.remove(me.attributes["Soft"])
    loops = np.empty(len(me.loops), np.int32)
    me.loops.foreach_get("vertex_index", loops)
    soft = soft.reshape(-1, 3)[loops]
    N = np.empty(len(loops) * 3, np.float32)
    me.corner_normals.foreach_get("vector", N)
    N = np.where((soft ** 2).sum(1)[:, None] > 0.25, soft, N.reshape(-1, 3))
    me.normals_split_custom_set(N.tolist())


def half_twice(me):
    """Collapsing can lay one quad over another so that they share three corners. Cut into triangles both have the same one, and importers drop
    it, so it must not be counted either. Without such quads nothing is touched."""
    owners = {}
    for p in me.polygons:
        for t in combinations(sorted(p.vertices), 3):
            owners.setdefault(t, set()).add(p.index)
    pairs = {i for ps in owners.values() if len(ps) > 1 for i in ps}
    if not pairs:
        return
    bm = bmesh.new()
    bm.from_mesh(me)
    bm.faces.ensure_lookup_table()
    if bmesh.ops.triangulate(bm, faces=[bm.faces[i] for i in sorted(pairs)])["face_map_double"]:
        bm.to_mesh(me)
        me.validate()
    bm.free()


def merged(name, objects, bones, budget, hair=()):
    """Joins copies of the parts; everything but `hair` is thinned until the level fits its budget. Where a part has a group "cloth", only that
    is thinned: a plate that loses points gets a crooked edge and spikes."""
    copies = []
    fixed = sum(triangles(o.data) for o in hair)
    limit = min(1.0, max(0.02, (budget - fixed) / sum(triangles(o.data) for o in objects)))
    for obj in [*objects, *hair]:
        copy = obj.copy()
        copy.data = obj.data.copy()
        bpy.context.scene.collection.objects.link(copy)
        if limit < 1 and obj not in hair:
            thin = copy.modifiers.new("thin", "DECIMATE")
            thin.ratio, thin.use_collapse_triangulate = limit, True
            if "cloth" in copy.vertex_groups:
                thin.vertex_group = "cloth"
            activate(copy)
            bpy.ops.object.modifier_apply(modifier="thin")
        if "cloth" in copy.vertex_groups:
            copy.vertex_groups.remove(copy.vertex_groups["cloth"])
        copies.append(copy)
    activate(copies[0])
    for c in copies:
        c.select_set(True)
    if len(copies) > 1:
        bpy.ops.object.join()
    obj = copies[0]
    obj.name = obj.data.name = name
    used = np.empty(len(obj.data.polygons), np.int32)
    obj.data.polygons.foreach_get("material_index", used)
    names = [worn_name(m.name) for m in obj.data.materials]
    order = sorted({names[k] for k in np.unique(used)})             # the same slots in the same order on every level
    lookup = np.array([order.index(n) if n in order else 0 for n in names], np.int32)
    obj.data.materials.clear()
    for n in order:
        obj.data.materials.append(material(n.removeprefix("MI_")))
    obj.data.polygons.foreach_set("material_index", lookup[used])
    obj.data.validate()             # collapsing can leave a face twice; importers drop it, so it must not be counted
    half_twice(obj.data)
    obj.data.update()
    activate(obj)
    bpy.ops.object.vertex_group_limit_total(limit=8)
    bpy.ops.object.vertex_group_normalize_all(lock_active=False)
    pack_masks(obj.data)
    soften(obj.data)
    return obj


def loose_piece(name, asset, back, pivot=None):
    """A stiff piece that the game can take off, as a mesh of its own. It is modelled on the body and stays in its space, so the game
    hangs it on the bone where that stood while the body was modelled. With `pivot`, a place in that space, it becomes a prop instead: its
    axes are still those of the standing body, but its origin is there. Returns facts for the manifest."""
    group = bpy.data.objects.new(name, None)
    group["fbx_type"] = "LodGroup"
    bpy.context.scene.collection.objects.link(group)
    whole = object_of(asset, back)
    if pivot is not None:
        set_coords(whole.data, coords(whole.data) - pivot)
    levels = []
    for k, share in enumerate((1.0, 0.4, 0.12)):
        obj = whole.copy()
        obj.data = whole.data.copy()
        obj.name = obj.data.name = f"{name}_LOD{k}"
        bpy.context.scene.collection.objects.link(obj)
        if share < 1:
            thin = obj.modifiers.new("thin", "DECIMATE")
            thin.ratio, thin.use_collapse_triangulate = share, True
            activate(obj)
            bpy.ops.object.modifier_apply(modifier="thin")
        tidy(obj, ())
        for slot in obj.data.materials:
            assert slot.name.startswith("MI_Mask") or pivot is not None, slot.name
        obj.data.validate()
        pack_masks(obj.data)
        obj.parent = group
        levels.append(obj)
    bpy.data.objects.remove(whole)
    P = coords(levels[0].data)
    facts = dict(category="Characters" if pivot is None else "Props", content_path=f"/Game/Hata/{'Characters' if pivot is None else 'Props'}/{name}", triangle_budget=30000 if pivot is None else 16000,
                 pivot="between the feet of the wearer, faces -Y" if pivot is None else "head bone of the wearer, faces -Y",
                 triangles=[triangles(o.data) for o in levels], size_m=[round(float(v), 3) for v in np.ptp(P, axis=0)], min_m=[round(float(v), 3) for v in P.min(0)],
                 materials=[m.name for m in levels[0].data.materials], collision_hulls=0)
    hata_fbx.write(FBX / f"{name}.fbx", [group, *levels])
    for obj in (group, *levels):
        bpy.data.objects.remove(obj)
    print(f"BUILT {name}: tris {facts['triangles']} size {facts['size_m']}")
    return facts


def record(person):
    """Provenance rows. A person's mesh and skin contain MakeHuman CC0 data; hair and iris are drawn by our script."""
    sys.path.insert(0, str(ROOT / "Tools" / "Art"))
    from record_art import record_character
    record_character(person.name)


def build(person, bake, repaint=False):
    """Writes the files of one person. Returns the facts of each for the manifest, by asset name."""
    start = time.time()
    clear_scene()
    tag, looks = person.looks.tag, person.looks
    near = bake and looks.near == 2     # the head from close by has a texture of its own, whoever the skin belongs to
    bake = bake and not person.borrowed and not looks.near
    body, parts, rig, J = make_body(person)
    V = coords(body.data)
    print(f"{person.name}: height {np.ptp(V[:, 2]):.3f}")
    fit, head = Fit(J), HeadFit(J, V)
    # The face first: its own forms, where its lids hang and how far lids and mouth can go.
    HV, HJ = head.there(V), {k: head.there(v) for k, v in J.items()}
    for obj in parts.values():
        set_coords(obj.data, head.there(coords(obj.data)))
    balls, lashes, marks = character_head.eyeballs(parts["Eyes"].data), coords(parts["Eyelashes"].data), character_face.Marks(HV)
    HV, lashes = character_face.sculpt(HV, marks, looks.shape), character_face.sculpt(lashes, marks, looks.shape)
    lids, mouth = character_face.moves(HV, head.size, balls)
    lashes, HV, lids = lashes + looks.lids * character_face.lash_moves(lashes, HV, lids), HV + looks.lids * lids, (1 - looks.lids) * lids
    set_coords(parts["Eyelashes"].data, lashes)
    marks, V = character_face.Marks(HV), head.back(HV)
    set_moves(body.data, np.where(np.abs(lids).sum(1)[:, None] > 1e-5, lids, mouth) * head.size, np.abs(lids).sum(1) > 1e-5)
    scalp_ids = set(group_indices(body, "scalp").tolist())
    polygons = [tuple(p.vertices) for p in body.data.polygons]
    bones = [b.name for b in rig.data.bones if b.name != "Root"]        # in this order, so that every build writes the same bytes
    # The same body twice more: in the proportions for which clothes are cut, and with its eyes at the player's height.
    stand = body.copy()
    stand.data = body.data.copy()
    stand.modifiers.clear()
    stand.hide_render = True            # it must not cast shadows on the bake
    set_coords(stand.data, fit.there(V))
    set_coords(body.data, HV)
    face = Surface(body.data)

    d = Dresser(tag, stand, {k: fit.there(v) for k, v in J.items()}, face, detail=0 if person.fine else 1)
    person.dress(d)
    if looks.band:
        with d.gear.rigid(head=1.0):
            character_head.make_band(d.gear, face, looks)
    if looks.gap >= 0:
        with d.gear.rigid(head=1.0):
            character_gear.upper_teeth(d.gear, marks, head.size, looks.gap)
    hair = []
    for detail in range(3):
        a = Asset(f"{tag}Hair{detail}", detail)
        character_head.make_hair(a, HV, polygons, scalp_ids, face, looks)
        if looks.near:
            character_near.brows(a, face, HJ, looks, character_head.hairs)
            character_near.moustache(a, face, HJ, marks, looks, character_head.hairs)
        else:
            character_head.make_brows(a, face, HJ, looks)
        character_head.make_stubble(a, face, HJ, looks)
        character_head.make_beard(a, face, HJ, looks)
        hair.append(a)
    # Bake while the whole body mesh is still there: its occlusion needs the parts that are cut away below.
    if near:
        layers = BAKED / (f"{tag}.npz" if person.fine else f"{tag}Near.npz")            # the player's is as large as this one needs
        if not repaint and not person.fine:
            layers.unlink(missing_ok=True)
        character_head.bake_skin(body, HJ, TEXTURES, PARTS / "skins" / person.skin, scalp_ids, looks, balls, face, hair[0].strokes, (2048, 2048) if person.fine else (256, 1024), 24, layers)
        character_near.eye_sheet(TEXTURES / "T_NearEye_D.png", character_head.save, character_head.IRIS)
    elif bake:
        layers = BAKED / f"{tag}.npz"
        if not repaint:
            layers.unlink(missing_ok=True)
        character_head.bake_skin(body, HJ, TEXTURES, PARTS / "skins" / person.skin, scalp_ids, looks, balls, face, hair[0].strokes,
                                 (2048, 2048) if person.fine else (1024, 1024 if person.name in ENEMIES or person not in CHAPTER_1 else 2048), 24 if person.fine else 12, layers)
        if person.fine:
            character_head.detail_sheets(TEXTURES)
            character_head.strand_sheet(TEXTURES / "T_SakichiHair_D.png")
            character_head.eye_sheet(TEXTURES / "T_SakichiEye_D.png")
    else:
        mask = character_head.split_head_uv(body.data)
        body.data.polygons.foreach_set("material_index", mask.astype(np.int32))
        body.data.uv_layers.remove(body.data.uv_layers[0])
    set_coords(body.data, V)

    # Lashes and eyes. No teeth: a mouth that speaks opens by a few millimetres, and what is behind it is dark.
    for kind, slot in (("Eyelashes", "SakichiLash"), ("Eyes", None)):
        obj = parts[kind]
        if kind == "Eyelashes":
            character_head.trim_lashes(obj.data, face, HJ, *([0.85] if looks.near else []))
            P = coords(obj.data)
            set_moves(obj.data, character_face.lash_moves(P, HV, lids) * head.size, np.ones(len(P)))
        if kind == "Eyes":
            obj.data = character_head.make_eyes(obj.data, face, person.fine, looks.near > 0)
        else:
            obj.data.materials.clear()
            obj.data.materials.append(material(slot))
            obj.data.polygons.foreach_set("material_index", np.zeros(len(obj.data.polygons), np.int32))
        set_coords(obj.data, head.back(coords(obj.data)))
        obj.data.shade_smooth()
        obj.vertex_groups.clear()
        obj.vertex_groups.new(name="head").add(range(len(obj.data.vertices)), 1.0, "REPLACE")
    if person.fine and bake:
        shutil.copyfile(PARTS / "eyelashes/eyelashes01/eyelashes01.png", TEXTURES / "T_SakichiLash_D.png")

    d.outfit.numbered = person in CHAPTER_4 + CHAPTER_5
    outfit = object_of(d.outfit, fit.back)
    bind(outfit, d.outfit, body, bones)
    solid, strands = [outfit], []
    if d.gear.V:
        gear = object_of(d.gear, head.back)
        bind(gear, d.gear, body, bones, only="head")
        solid.append(gear)
    for a in hair:
        strands.append([])
        if a.V:
            obj = object_of(a, head.back)
            set_moves(obj.data, character_face.beard_moves(head.there(coords(obj.data)), HV, mouth, marks) * head.size, np.zeros(len(obj.data.vertices)))
            bind(obj, a, body, bones, only="head")
            if looks.hair == "knot" and looks.tail[1] > 0.31:
                hang_tail(obj, J, outfit)
            strands[-1].append(obj)
    tree = BVHTree.FromPolygons([v.co for v in outfit.data.vertices], [tuple(p.vertices) for p in outfit.data.polygons])
    hidden = covered(V, body.data, tree, J, person.margin, not person.fine, cuff=person.cuff, collar=person.collar, deep=person.deep) | d.out_of_sight(fit.there(V))
    set_coords(body.data, V)
    bm = bmesh.new()
    bm.from_mesh(body.data)
    bm.verts.ensure_lookup_table()
    bmesh.ops.delete(bm, geom=[bm.verts[i] for i in np.nonzero(hidden)[0]], context="VERTS")
    bm.to_mesh(body.data)
    bm.free()
    faces = np.empty(len(body.data.polygons), np.int32)
    body.data.polygons.foreach_get("material_index", faces)
    body.data.materials.clear()
    for part in ("Skin", "Head"):
        body.data.materials.append(material(tag + ("Near" if looks.near and part == "Head" else "") + part))
    body.data.polygons.foreach_set("material_index", faces)
    for modifier in list(body.modifiers):
        body.modifiers.remove(modifier)
    if person.fine:
        body.modifiers.new("smooth", "SUBSURF").levels = 1
        activate(body)
        bpy.ops.object.modifier_apply(modifier="smooth")
    else:                           # fingers and toes need fewer edges than MakeHuman gives them
        ends = body.vertex_groups.new(name="ends")
        ends.add([v.index for v in body.data.vertices if v.co.z < J["neck"][2] - 0.05], 1.0, "REPLACE")
        thin = body.modifiers.new("thin", "DECIMATE")
        thin.vertex_group, thin.ratio = "ends", 0.55
        activate(body)
        bpy.ops.object.modifier_apply(modifier="thin")
    neutral_mask(body.data)
    body.data.shade_smooth()

    solid += [body, *parts.values()]
    soft = np.zeros(len(outfit.data.vertices), np.int32)
    if d.firm:                      # cords are no thicker than a finger of a glove: thinned, they are shards
        outfit.data.attributes["Piece"].data.foreach_get("value", soft)
        starts, now = np.concatenate([[0], np.cumsum([len(v) for v in d.outfit.V])]), numbers(outfit.data)
        for k in {*d.outfit.given, *d.outfit.kept}:
            soft[[now[j] for j in range(starts[k], starts[k + 1]) if j in now]] = 1
    for obj in solid + [o for level in strands for o in level]:
        tidy(obj, bones)
    if d.firm:
        outfit.vertex_groups.new(name="cloth").add(np.nonzero(soft == 0)[0].tolist(), 1.0, "REPLACE")
    # The rig object becomes the bone "Root" in the file, so the armature's own Root bone has to go.
    activate(rig)
    bpy.ops.object.mode_set(mode="EDIT")
    root = rig.data.edit_bones["Root"]
    assert root.head.length < 0.02, "the root bone has to stand between the feet"
    rig.data.edit_bones.remove(root)
    bpy.ops.object.mode_set(mode="OBJECT")
    rig.name, rig.data.name = "Root", person.name + "_Rig"
    # Unreal wants no scale on the skeleton, and the parts are told apart only in this print.
    print("  parts", {o.name: triangles(o.data) for o in solid + strands[0]})
    group = bpy.data.objects.new(person.name, None)
    group["fbx_type"] = "LodGroup"
    bpy.context.scene.collection.objects.link(group)
    budget = BUDGETS.get(person.name, BUDGET[person.fine])
    # The first level keeps the face, the hands and the helmet as they are and thins only the clothes.
    levels = [merged(f"{person.name}_LOD0", [outfit], bones, budget[0], [*solid[1:], *strands[0]])]
    if d.firm:
        outfit.vertex_groups.remove(outfit.vertex_groups["cloth"])
    left = {m.name for m in levels[0].data.materials}
    lost = {k for k, m in enumerate(outfit.data.materials) if worn_name(m.name) not in left}
    if lost:                        # sewing thread that is gone from close by must not come back from far away, and all levels need the same slots
        bm = bmesh.new()
        bm.from_mesh(outfit.data)
        bmesh.ops.delete(bm, geom=[f for f in bm.faces if f.material_index in lost], context="FACES")
        bm.to_mesh(outfit.data)
        bm.free()
    levels += [merged(f"{person.name}_LOD{k}", solid, bones, budget[k], strands[k]) for k in (1, 2)]
    keep = {rig, group, *levels}
    for obj in list(bpy.data.objects):
        if obj not in keep:
            bpy.data.objects.remove(obj)
    for obj in levels:
        arm = obj.modifiers.new("Armature", "ARMATURE")
        arm.object = rig
        obj.parent = group
    tris = [triangles(o.data) for o in levels]
    P = coords(levels[0].data)
    facts = dict(category="Characters", content_path=f"/Game/Hata/Characters/{person.name}", triangle_budget=budget[0],
                 pivot="between the feet on the ground, faces -Y", triangles=tris, size_m=[round(float(v), 3) for v in np.ptp(P, axis=0)],
                 min_m=[round(float(v), 3) for v in P.min(0)], materials=[m.name for m in levels[0].data.materials], collision_hulls=0, bones=len(rig.data.bones) + 1)
    hata_fbx.write(FBX / f"{person.name}.fbx", [rig, group, *levels])
    pieces = {MASK: loose_piece(MASK, d.mask, head.back)} if d.mask.V else {}
    pieces.update({name: loose_piece(name, a, head.back, J["head"]) for name, a in d.loose.items() if a.V})
    print(f"BUILT {person.name}: tris {tris} size {facts['size_m']} materials {len(facts['materials'])} {time.time() - start:.0f}s")
    return {person.name: facts, **pieces}


def main():
    args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    jobs = int(args.pop(args.index("--jobs") + 1)) if "--jobs" in args else 4
    names = [a for a in args if not a.startswith("--")]
    known = {p.name for p in PEOPLE}            # a whole name means only this person: SK_saku is not SK_sakube
    chosen = [p for p in PEOPLE if not names or any(n == p.name if n in known else n in p.name for n in names)]
    assert chosen, f"nobody is called {names}"
    if "--facts" in args:                       # one person in this process, facts go to a file for the parent
        facts = build(chosen[0], "--skip-bake" not in args, "--repaint" in args)
        (FBX / f".{chosen[0].name}.json").write_text(json.dumps(facts))
        return
    waiting, running, failed = list(chosen), [], []
    while waiting or running:
        while waiting and len(running) < jobs:
            person = waiting.pop(0)
            log = open(FBX / f".{person.name}.log", "w+")
            # Several threads share the sums of the subdivided surfaces that only the player has, and who comes first varies: from one run to
            # the next a few points lay hundredths of a millimetre elsewhere, and the file was another one. One thread always gives the same.
            command = [bpy.app.binary_path, "-b", *(("-t", "1") if person.fine else ()), "--python-exit-code", "1", "--python", __file__, "--", "--facts", person.name, *[a for a in args if a in ("--skip-bake", "--repaint")]]
            running.append((person, log, subprocess.Popen(command, stdout=log, stderr=subprocess.STDOUT)))
        time.sleep(0.3)
        for item in [r for r in running if r[2].poll() is not None]:
            running.remove(item)
            person, log, job = item
            log.seek(0)
            text = log.read()
            log.close()
            Path(log.name).unlink()
            print("\n".join(line for line in text.splitlines() if line.startswith(("SK_", "BUILT", "  parts"))) if job.returncode == 0 else f"FAILED {person.name}\n{text[-3000:]}", flush=True)
            if job.returncode:
                failed.append(person.name)
    manifest = json.loads(MANIFEST.read_text())
    for person in chosen:
        path = FBX / f".{person.name}.json"
        if path.exists():
            manifest.update(json.loads(path.read_text()))
            path.unlink()
    MANIFEST.write_text(json.dumps({k: manifest[k] for k in sorted(manifest)}, indent=1) + "\n")
    hata_materials.write_json(ROOT / "SourceArt" / "materials.json")
    if failed:
        print("FAILED", ", ".join(failed))
        sys.exit(1)
    for person in chosen:
        record(person)


if __name__ == "__main__":
    main()
