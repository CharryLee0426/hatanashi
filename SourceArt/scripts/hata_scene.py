"""Scene helpers for the review renders: FBX import, preview materials, HDRI, Cycles settings and the caption strip."""
import json
import math
import sys
from pathlib import Path

import bpy
import numpy as np
from mathutils import Matrix, Vector

sys.path.insert(0, str(Path(__file__).resolve().parent))
import hata_materials

ROOT = Path(__file__).resolve().parents[2]
FBX = ROOT / "SourceArt" / "fbx"
HDRI = ROOT / "SourceArt" / "hdri"
LIBRARY = {}


def reset(samples=128, size=(1600, 900), exposure=0.0, look="AgX - Medium High Contrast"):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    LIBRARY.clear()
    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    prefs = bpy.context.preferences.addons["cycles"].preferences
    prefs.compute_device_type = "METAL" if sys.platform == "darwin" else "NONE"
    prefs.get_devices()
    for device in prefs.devices:
        device.use = device.type != "CPU"
    scene.cycles.device = "GPU" if sys.platform == "darwin" else "CPU"
    scene.cycles.samples = samples
    scene.cycles.use_adaptive_sampling = True
    scene.cycles.adaptive_threshold = 0.02
    scene.cycles.use_denoising = True
    scene.cycles.max_bounces = 6
    scene.cycles.transparent_max_bounces = 32       # rows of cut-out foliage
    scene.cycles.sample_clamp_indirect = 4.0
    scene.render.resolution_x, scene.render.resolution_y = size
    scene.view_settings.view_transform = "AgX"
    try:
        scene.view_settings.look = look
    except TypeError:
        pass
    scene.view_settings.exposure = exposure
    return scene


def load(name, wet=0.0, lod=0):
    """Import one FBX and return the mesh datablock of one level of detail. Repeated calls share the mesh."""
    if (name, lod) in LIBRARY:
        return LIBRARY[name, lod]
    before = set(bpy.data.objects)
    bpy.ops.wm.fbx_import(filepath=str(FBX / f"{name}.fbx"), import_colors="LINEAR")
    new = [o for o in bpy.data.objects if o not in before]
    level = next(o for o in new if o.type == "MESH" and o.name.split(".")[0] == f"{name}_LOD{lod}")
    mesh = level.data
    mesh.transform(level.matrix_world)        # apply the importer's axis and unit conversion
    LIBRARY[name, lod] = mesh
    for o in new:
        bpy.data.objects.remove(o)
    for i, material in enumerate(mesh.materials):
        key = material.name.split(".")[0].removeprefix("MI_")
        full = f"MI_{key}" + (f"_wet{int(wet * 100)}" if wet else "")
        ready = bpy.data.materials.get(full + "_ready")
        if ready is None:
            ready = hata_materials.setup(bpy.data.materials.new(full + "_ready"), key, wet)
        mesh.materials[i] = ready
    return mesh


def place(name, position=(0, 0, 0), yaw=0.0, scale=1.0, tilt=(0.0, 0.0), wet=0.0, matrix=None, lod=0):
    obj = bpy.data.objects.new(name, load(name, wet, lod))
    bpy.context.scene.collection.objects.link(obj)
    if matrix is not None:
        obj.matrix_world = matrix
    else:
        obj.location, obj.rotation_euler, obj.scale = position, (tilt[0], tilt[1], yaw), (scale,) * 3
    return obj


def scatter(name, points, yaws, scales, wet=0.0, tilts=None, lod=0):
    mesh = load(name, wet, lod)
    for k, (p, yaw, s) in enumerate(zip(points, yaws, scales)):
        obj = bpy.data.objects.new(name, mesh)
        obj.location, obj.scale = p, (s,) * 3
        obj.rotation_euler = (*(tilts[k] if tilts is not None else (0, 0)), yaw)
        bpy.context.scene.collection.objects.link(obj)


def world(file, rotation=0.0, strength=1.0, tint=(1, 1, 1), background=None):
    """Light from an HDRI. `background` replaces what the camera sees with a flat colour (for haze or night sky)."""
    w = bpy.data.worlds.new("World")
    bpy.context.scene.world = w
    w.use_nodes = True
    tree = w.node_tree
    tree.nodes.clear()
    out = tree.nodes.new("ShaderNodeOutputWorld")
    light = tree.nodes.new("ShaderNodeBackground")
    env = tree.nodes.new("ShaderNodeTexEnvironment")
    env.image = bpy.data.images.load(str(HDRI / file))
    coord, mapping = tree.nodes.new("ShaderNodeTexCoord"), tree.nodes.new("ShaderNodeMapping")
    mapping.inputs["Rotation"].default_value[2] = rotation
    tree.links.new(coord.outputs["Generated"], mapping.inputs[0])
    tree.links.new(mapping.outputs[0], env.inputs[0])
    mix = tree.nodes.new("ShaderNodeMix")
    mix.data_type, mix.blend_type = "RGBA", "MULTIPLY"
    mix.inputs[0].default_value = 1.0
    mix.inputs[7].default_value = (*tint, 1)
    tree.links.new(env.outputs[0], mix.inputs[6])
    tree.links.new(mix.outputs[2], light.inputs[0])
    light.inputs[1].default_value = strength
    final = light.outputs[0]
    if background is not None:
        flat, choose, path = tree.nodes.new("ShaderNodeBackground"), tree.nodes.new("ShaderNodeMixShader"), tree.nodes.new("ShaderNodeLightPath")
        flat.inputs[0].default_value = (*background, 1)
        tree.links.new(path.outputs["Is Camera Ray"], choose.inputs[0])
        tree.links.new(light.outputs[0], choose.inputs[1])
        tree.links.new(flat.outputs[0], choose.inputs[2])
        final = choose.outputs[0]
    tree.links.new(final, out.inputs[0])
    return w


def camera(position, target, lens=50.0, fstop=None, focus=None, roll=0.0, sensor=36.0):
    data = bpy.data.cameras.new("Camera")
    data.lens, data.sensor_width, data.clip_end = lens, sensor, 2000.0
    obj = bpy.data.objects.new("Camera", data)
    obj.location = position
    obj.rotation_euler = (Vector(target) - Vector(position)).to_track_quat("-Z", "Y").to_euler()
    obj.rotation_euler.rotate_axis("Z", roll)
    if fstop:
        data.dof.use_dof = True
        data.dof.aperture_fstop = fstop
        data.dof.focus_distance = focus or (Vector(target) - Vector(position)).length
    bpy.context.scene.collection.objects.link(obj)
    bpy.context.scene.camera = obj
    return obj


def light(kind, position, target=None, energy=100.0, colour=(1, 1, 1), size=0.3, angle=0.02):
    data = bpy.data.lights.new("Light", kind)
    data.energy, data.color = energy, colour
    if kind == "AREA":
        data.size = size
    elif kind == "SUN":
        data.angle = angle
    else:
        data.shadow_soft_size = size
    obj = bpy.data.objects.new("Light", data)
    obj.location = position
    if target is not None:
        obj.rotation_euler = (Vector(target) - Vector(position)).to_track_quat("-Z", "Y").to_euler()
    bpy.context.scene.collection.objects.link(obj)
    return obj


def render(path, caption="Blender preview - not a game screenshot"):
    """Render and burn the label into the picture, so that it cannot be mistaken for a game capture later."""
    scene = bpy.context.scene
    r = scene.render
    r.image_settings.file_format = "JPEG"
    r.image_settings.quality = 92
    r.filepath = str(path)
    r.use_stamp = True
    for flag in ("date", "time", "render_time", "frame", "camera", "scene", "filename", "memory", "hostname", "frame_range", "lens", "marker", "sequencer_strip"):
        if hasattr(r, "use_stamp_" + flag):
            setattr(r, "use_stamp_" + flag, False)
    r.use_stamp_note, r.stamp_note_text = True, caption
    r.stamp_font_size = max(12, r.resolution_y // 50)
    r.stamp_foreground, r.stamp_background = (1, 1, 1, 0.9), (0, 0, 0, 0.45)
    bpy.ops.render.render(write_still=True)
