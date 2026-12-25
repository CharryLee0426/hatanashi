"""Clips on the body that wears them. They are made on the player's skeleton; in the game every other character keeps the length of his own
bones, and only his hips are moved by as much as they are higher or lower (HataAnimBody.cpp). What he wears is in none of the clips either:
a barrel that lies well on the bare shoulder of the player goes through the armour of a musketeer.

  Blender -b --factory-startup --python SourceArt/scripts/anim_body.py -- <body> [--every 4] [--hands] clip names or patterns

prints for each frame where the middle line of what he holds enters and leaves his body, in centimetres from its rear end and with the bone
it does so at, or else how near it comes to him further than 45 cm from that end. The hands are left out. <body> is the mesh: SK_musketeer.
With --hands it says instead how deep each wrist, palm and fingertip is in his trunk and his legs, and nothing about a frame in which none is deeper
than half a centimetre.
"""
import fnmatch
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import bpy
from mathutils import Matrix, Vector
from mathutils.bvhtree import BVHTree

import anim_bake
from anim_rig import TO_BLENDER, Rig

HAND = ("hand_", "thumb_", "index_", "middle_", "ring_", "pinky_")
ARM = HAND + ("lowerarm_", "upperarm_", "clavicle_")


class Body:
    """A character of the game in the scene, for the poses of a clip that was baked on the player's rig."""

    def __init__(self, mesh, rig):
        before = set(bpy.data.objects)
        bpy.ops.wm.fbx_import(filepath=str(anim_bake.ROOT / "SourceArt" / "fbx" / (mesh + ".fbx")))
        new = [o for o in bpy.data.objects if o not in before]
        self.rig, self.armature = rig, next(o for o in new if o.type == "ARMATURE")
        self.meshes = [o for o in new if o.type == "MESH" and o.name.split(".")[0].endswith("_LOD0")]
        for o in new:
            if o.type == "MESH" and o not in self.meshes:
                bpy.data.objects.remove(o)
        self.size = self.armature.matrix_world.to_scale().x
        self.hips = self.armature.data.bones["pelvis"].matrix_local.translation.z * self.size / rig.p["pelvis"].z

    def pose(self, baked, t):
        anim_bake.apply_pose(self.armature, self.rig, baked, t)
        bone = self.armature.data.bones["pelvis"]
        here = (TO_BLENDER @ baked.places[t]["pelvis"]) * self.hips / self.size
        self.armature.pose.bones["pelvis"].location = bone.matrix_local.inverted() @ here
        bpy.context.view_layer.update()

    def bone(self, name):
        return self.armature.matrix_world @ self.armature.pose.bones[name].matrix

    def prop(self, baked, row, m, t):
        """Where the mesh of a row (anim_bake.seen) is on this body; `m` is where it is on the player's."""
        theirs = TO_BLENDER.to_4x4() @ m
        if row.bone == anim_bake.GROUND:
            return theirs
        turn, place = anim_bake.local_pose(self.rig, baked, t)[row.bone]
        mine = self.bone(row.bone)
        return Matrix.Translation(mine.translation) @ (mine.to_quaternion() @ turn.inverted()).to_matrix().to_4x4() @ Matrix.Translation(-place) @ theirs

    def skin(self, without=HAND):
        """The body as it stands now, without its hands: a tree of triangles, and the bone that each hangs on most."""
        corners, faces, bones = [], [], []
        graph = bpy.context.evaluated_depsgraph_get()
        for o in self.meshes:
            names = {g.index: g.name for g in o.vertex_groups}
            most = [names[max(v.groups, key=lambda g: g.weight).group] if v.groups else "" for v in o.data.vertices]
            now = o.evaluated_get(graph)
            mesh, base = now.to_mesh(), len(corners)
            corners += [now.matrix_world @ v.co for v in mesh.vertices]
            mesh.calc_loop_triangles()
            for triangle in mesh.loop_triangles:
                if not all(most[i].startswith(without) for i in triangle.vertices):
                    faces.append(tuple(i + base for i in triangle.vertices))
                    bones.append(most[triangle.vertices[0]])
            now.to_mesh_clear()
        return BVHTree.FromPolygons(corners, faces), bones


def through(tree, bones, start, end, radius):
    """What a line from `start` to `end` crosses, or how near a stick of this radius comes to the body."""
    length, way = (end - start).length, (end - start).normalized()
    at, crossed = 0.0, []
    while len(crossed) < 12:
        place, normal, face, far = tree.ray_cast(start + way * at, way, length - at)
        if place is None:
            break
        at += far + 1e-4
        crossed.append("%d %s %s" % (at * 100, "into" if normal.dot(way) < 0 else "out of", bones[face]))
    if crossed:
        return "THROUGH " + ", ".join(crossed)
    near = min((tree.find_nearest(start.lerp(end, k / 60))[3] - radius, k / 60) for k in range(61) if k / 60 * length > min(0.45, length * 0.5))
    return "clear by %.0f cm at %.0f" % (near[0] * 100, near[1] * length * 100)


def sunk(body, side):
    """[(centimetres under the skin, which part of the hand, under the skin of which bone)], the deepest first. What counts is the middle of the
    wrist, of the palm and of the last joint of two fingers, less the half centimetre by which a hand lies in cloth."""
    tree, bones = body.skin(ARM)
    at = lambda name: body.bone(name + "_" + side).translation
    palm, found = (at("hand") + at("middle_01")) / 2, []
    for part, place, thick in (("wrist", at("hand"), 0.024), ("palm", palm, 0.014), ("index", at("index_03"), 0.008), ("ring", at("ring_03"), 0.008)):
        near, normal, face, far = tree.find_nearest(place)
        inside = (place - near).dot(normal) < 0.0
        depth = (far if inside else -far) + thick - 0.005
        if depth > 0.005 and far < 0.12:
            found.append((round(depth * 100, 1), part, bones[face]))
    return sorted(found, reverse=True)


def main():
    args = sys.argv[sys.argv.index("--") + 1:]
    mesh, every, hands = args.pop(0), 4, False
    while args[0].startswith("--"):
        if args.pop(0) == "--hands":
            hands = True
        else:
            every = int(args.pop(0))
    bpy.ops.wm.read_factory_settings(use_empty=True)
    rig = Rig(anim_bake.load_rig())
    body = Body(mesh, rig)
    for clip in anim_bake.all_clips():
        if not any(fnmatch.fnmatchcase(clip.name, a) for a in args):
            continue
        baked = anim_bake.bake(rig, clip)
        rows = baked.rows if baked.rows is not None else anim_bake.usual(baked.style, baked.main, baked.off, baked.thing)
        seats = [anim_bake.seat(rig, baked, row) for row in rows]
        for t in range(0, clip.frames + 1, every):
            body.pose(baked, t)
            if hands:
                deep = {side: sunk(body, side) for side in "lr"}
                if any(deep.values()):
                    print("HANDS %s %3d  %s" % (clip.name, t, "; ".join("%s %s" % (side, ", ".join("%s %.1f in %s" % (part, cm, bone) for cm, part, bone in found)) for side, found in deep.items() if found)))
                continue
            tree, bones = body.skin()
            found = []
            for row, m in anim_bake.seen(rig, baked, rows, seats, t):
                spec = row.spec
                if row.worn:
                    continue
                place, up = body.prop(baked, row, m, t), 0.04 if spec.asset == "SM_Teppo_A" else 0.0
                ends = [((end + spec.slide) * spec.scale, z) for end, z in ((spec.butt, 0.0), (spec.tip, up))]
                rear, front = (place @ (Vector((along, 0, z)) if spec.up is None else Vector((0, 0, along))) for along, z in ends)        # a pole stands on its pivot
                found.append("%s %s" % (spec.asset[3:-2], through(tree, bones, rear, front, spec.radius)))
            print("BODY %s %3d  %s" % (clip.name, t, "; ".join(found)))


if __name__ == "__main__":
    main()
