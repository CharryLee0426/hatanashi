"""The one place that writes FBX files.

Blender's default export leaves the data in metres and puts a 100x scale and a -90 degree turn on the top nodes. Unreal
then imports a skeleton whose root bone carries that scale, which breaks retargeting and physics assets. Here the data
itself is in centimetres and the file uses Unreal's import axes (Z up, right-handed, UnitScaleFactor 1), so that every
node has scale 1, no rotation, and the importer has nothing to convert.

The files are reproducible: the same scene gives the same bytes, so a rebuild without changes adds nothing to Git LFS.
Tangents are left out for that reason: Blender sums them in several threads and the last digit varies. Unreal builds its
own MikkTSpace tangents on import, the same kind that the normal maps are baked with.
"""
import datetime
import hashlib
import types

import bpy
from mathutils import Matrix

CM = 100.0


def _make_reproducible():
    from io_scene_fbx import export_fbx_bin, fbx_utils
    fixed = types.SimpleNamespace(datetime=types.SimpleNamespace(now=lambda: datetime.datetime(2000, 1, 1)))
    export_fbx_bin.datetime = fixed
    # Python salts hash() for strings in every process; object ids must not depend on that.
    fbx_utils.hash = lambda key: int.from_bytes(hashlib.md5(repr(key).encode()).digest()[:7], "little")
    fbx_utils._keys_to_uuids.clear()
    fbx_utils._uuids_to_keys.clear()


def write(path, objects):
    """Export metre-based objects. Their data is changed to centimetres on the way, so use them for nothing else."""
    scene = bpy.context.scene
    scene.unit_settings.system, scene.unit_settings.scale_length = "METRIC", 0.01
    done = set()
    for obj in objects:
        if obj.name.startswith("SOCKET_"):          # a mark for the engine, the only node with a place of its own
            obj.location *= CM
            continue
        assert obj.matrix_world.is_identity, f"{obj.name} has a transform of its own; apply it first"
        if obj.data is not None and obj.data.name_full not in done:
            done.add(obj.data.name_full)
            obj.data.transform(Matrix.Scale(CM, 4))
    for obj in bpy.data.objects:
        obj.select_set(obj in objects)
    _make_reproducible()
    # A rig object is written as a bone. Name it "Root" and give it no root bone: it is the top of the skeleton itself.
    bpy.ops.export_scene.fbx(filepath=str(path), use_selection=True, object_types={"EMPTY", "ARMATURE", "MESH"}, use_custom_props=False,
                             mesh_smooth_type="FACE", use_tspace=False, use_triangles=True, colors_type="LINEAR", bake_anim=False, path_mode="STRIP",
                             axis_forward="Y", axis_up="Z", armature_nodetype="LIMBNODE", add_leaf_bones=False)
