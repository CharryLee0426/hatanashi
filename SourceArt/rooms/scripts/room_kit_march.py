"""Soldiers on the march, as still poses of one stride: AHataRoomMarch shows them one after the other and moves the whole file along, so a column walks past for as long as
one watches it, at the price of a few unmoving things.

They are the bodies of the first chapter (SK_ashigaru_swarmer, SK_spear_wall), put into the stride that the solver of the animations finds, with a spear on the
shoulder or a flag pole without a flag. Nobody can touch them. See build_room_kit.py."""
import math

import bpy
import numpy as np
from mathutils import Matrix, Vector

import anim_bake
import anim_gait
from anim_keys import sphere as S
from anim_pose import BODY, Style
from anim_rig import Rig, Weapon
from hata_mesh import bamboo, log, tube
from room_kit_lime import crisp, ribbon

POSES, FRAMES, SPEED = 20, 32, 1.2              # poses of a stride, its length in frames at 30 a second, metres a second. shared.json "march" tells the engine
LEVEL = "_LOD2"
SHAFT = Weapon("SM_MarchShaft", 0.0150, 2.0, -0.9, round=True)
CARRY = dict(BODY, ch=(0, 5, 0), hd=(0, 3, 0), rh=S(0.225, -0.15, -0.20), wd=(174, 52), er=8, lh=S(0.05, 0.27, -0.46), ld=(-3, 14))
STYLE = Style("march", SHAFT, None, CARRY, CARRY, CARRY)
BODIES = {"Spear": "SK_ashigaru_swarmer", "Pole": "SK_spear_wall"}
# The materials of the characters as room materials. What is too small to be seen from the road is left out.
CALLED = {"SakichiHair": "HairBlack", "SakichiEye": None, "SakichiLash": None}
made = {}


def _bodies(which):
    """[{material: (V, faces, uv, dirt, moss, tone)}, (grip, along)] for every pose. All poses are solved at once and kept."""
    if which in made:
        return made[which]
    before = set(bpy.data.objects)
    anim_bake.STYLES["march"] = STYLE
    kept, anim_gait.WALK = anim_gait.WALK, anim_gait.Gait(SPEED, FRAMES, 0.63, 0.02, 0.075, 24, 0.016, 0.25, 0.018, 7, 3.5, 4, 0.085, -0.055, 34, -15, 6)
    plain = anim_bake.ROOT / "SourceArt" / "fbx" / (BODIES[which] + ".fbx")
    bpy.ops.wm.fbx_import(filepath=str(plain), import_colors="LINEAR")
    new = [o for o in bpy.data.objects if o not in before]
    armature = next(o for o in new if o.type == "ARMATURE")
    body = next(o for o in new if o.name.endswith(LEVEL))
    bpy.context.view_layer.update()
    rig = Rig(armature)
    clip = anim_gait.locomotion(STYLE, "walk", "f", CARRY, 0.8, 0.6)
    baked = anim_bake.bake(rig, clip)
    anim_gait.WALK = kept
    out = []
    for k in range(POSES):
        t = k * FRAMES / POSES
        anim_bake.apply_pose(armature, rig, _between(baked, t), 0)
        bpy.context.view_layer.update()
        out.append((_skin(body), _shaft(baked, t)))
    for o in new:
        bpy.data.objects.remove(o)
    made[which] = out
    return out


class _between:
    """The pose between two frames, as the engine would show it."""

    def __init__(self, baked, t):
        i, s = int(t), t - int(t)
        j = min(i + 1, len(baked.turns) - 1)
        self.turns = [{n: q.slerp(baked.turns[j][n], s) for n, q in baked.turns[i].items()}]
        self.places = [{n: p.lerp(baked.places[j][n], s) for n, p in baked.places[i].items()}]


def _shaft(baked, t):
    i, s = int(t), t - int(t)
    a, b = baked.weapons[i]["main"], baked.weapons[min(i + 1, len(baked.weapons) - 1)]["main"]
    grip, along = a[0].lerp(b[0], s), a[1].lerp(b[1], s).normalized()
    turn = lambda v: np.array([v.y, -v.x, v.z])                  # anim_rig.TO_BLENDER
    return turn(grip), turn(along)


def _skin(obj):
    seen = obj.evaluated_get(bpy.context.evaluated_depsgraph_get())
    me = seen.to_mesh()
    me.calc_loop_triangles()
    read = lambda src, name, width, kind=float: _all(src, name, width, kind)
    V = np.c_[read(me.vertices, "co", 3), np.ones(len(me.vertices))] @ np.array(obj.matrix_world).T
    V = V[:, :3]
    loops, corner = read(me.loop_triangles, "loops", 3, np.int32), read(me.loops, "vertex_index", 1, np.int32)[:, 0]
    slot = read(me.loop_triangles, "material_index", 1, np.int32)[:, 0]
    uv, rg, b = (read(me.uv_layers[n].data, "uv", 2) for n in ("UVMap", "MaskRG", "MaskB"))
    mask = np.zeros((len(V), 3))
    mask[corner] = np.stack([rg[:, 0], 1 - rg[:, 1], b[:, 0]], -1)
    parts = {}
    for k, material in enumerate(me.materials):
        name = material.name.split(".")[0][3:]
        name = CALLED.get(name, name[4:] if name.startswith("Wear") else name)
        f = loops[slot == k]
        if name is None or not len(f):
            continue
        use, back = np.unique(corner[f], return_inverse=True)
        parts[name] = (V[use], back.reshape(-1, 3), uv[f.reshape(-1)], mask[use])
    seen.to_mesh_clear()
    return parts


def _all(src, name, width, kind):
    values = np.empty(len(src) * width, kind)
    src.foreach_get(name, values)
    return values.reshape(-1, width)


def soldier(which, k):
    def make(a):
        crisp(a, 80)
        parts, (grip, along) = _bodies(which)[k]
        own, a.name = a.name, "SM_RoomMarch" + which                             # what is drawn by lot must be the same in every pose
        for name, (V, faces, uv, mask) in parts.items():
            a.add(V, faces, uv, name, dirt=np.clip(mask[:, 0] + 0.25, 0, 1), moss=mask[:, 1], tone=mask[:, 2])
        if which == "Spear":
            log(a, grip - along * 0.95, grip + along * 2.05, 0.0145, 0.0125, "LacquerBrown", "shaft", sides=(8, 8, 8), bow=0.0, rough=0.0, tone=0.4)
            tip = grip + along * 2.05
            side = np.cross(along, [0, 0, 1.0])
            side /= np.linalg.norm(side)
            flat = np.cross(along, side)
            rings = [np.stack([tip + along * s + side * w * math.cos(q) + flat * h * math.sin(q) for q in np.linspace(0, 2 * math.pi, 9)]) for s, w, h in ((-0.10, 0.020, 0.020), (0.0, 0.018, 0.018), (0.03, 0.024, 0.012), (0.20, 0.020, 0.010), (0.29, 0.001, 0.001))]
            ribbon(a, np.stack(rings, 1), "Leather", tone=0.35)                    # the blade is in its sheath, as on any long way
        else:
            bamboo(a, grip - along * 1.05, grip + along * 3.05, 0.021, 0.013, "pole", node=0.34, bow=0.0, mat="Bamboo", tone=0.5)
            top = grip + along * 2.98
            side = np.cross(along, [0, 0, 1.0])
            side /= np.linalg.norm(side)
            bamboo(a, top - side * 0.05, top + side * 0.62, 0.010, 0.007, "arm", node=0.2, bow=0.0, mat="BambooPale", tone=0.6)
            for j, s in enumerate((0.02, 0.30, 0.58)):                            # cords that held the cloth
                p = top + side * s
                tube(a, [p, p - [0, 0, 0.10], p - [0.01, 0.015 * j, 0.24]], 0.0045, "Rope", ("cord", j), 4, uv_rope=True, tone=0.5)
        a.name = own
    return make


KIT = {"SM_RoomMarch%s_%02d" % (which, k): (soldier(which, k), "between the feet, face to -Y, pose %d of %d of a stride" % (k + 1, POSES)) for which in BODIES for k in range(POSES)}
