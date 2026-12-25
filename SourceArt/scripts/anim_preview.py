"""Quick contact sheets in Blender's Workbench, for posing. The sheets that count are taken in the engine.

  Blender -b --factory-startup --python SourceArt/scripts/anim_preview.py -- <output folder> [--view side|front|game|top] [--count 8] [--zoom 0.6] [--body SK_musketeer] clip names or prefixes

--zoom below 1 shows more of what is around him, for a long shaft. --body shows the clips on another character of the game, with all he wears (anim_body.py).
"""
import math
import fnmatch
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import bpy
import numpy as np
from mathutils import Matrix, Vector

import anim_bake
import anim_standins
from anim_body import Body
from anim_rig import TO_BLENDER, Rig

COLOURS = {"Outfit": (0.30, 0.36, 0.46), "Body": (0.80, 0.60, 0.47), "Hair": (0.05, 0.05, 0.06)}
WORN = {"Head": (0.80, 0.60, 0.47), "Skin": (0.80, 0.60, 0.47), "Hair": (0.05, 0.05, 0.06), "Lash": (0.05, 0.05, 0.06), "Hat": (0.10, 0.10, 0.11), "Lacquer": (0.30, 0.12, 0.08), "Hemp": (0.55, 0.50, 0.40),
        "Cloth": (0.30, 0.36, 0.46), "Straw": (0.75, 0.62, 0.32), "Wood": (0.55, 0.38, 0.20), "Iron": (0.55, 0.57, 0.60)}


def import_weapon(asset, colour):
    if asset in anim_standins.MAKERS:
        return anim_standins.build(asset)
    path = anim_bake.ROOT / "SourceArt" / "fbx" / f"{asset}.fbx"
    for folder in (("anim",), ("rooms", "fbx")):              # a banner that stands in a room is carried there, too
        if not path.exists():
            path = anim_bake.ROOT.joinpath("SourceArt", *folder, f"{asset}.fbx")
    if not path.exists():
        return None
    before = set(bpy.data.objects)
    bpy.ops.wm.fbx_import(filepath=str(path))
    new = [o for o in bpy.data.objects if o not in before]
    keep = next(o for o in new if o.type == "MESH" and o.name.split(".")[0] in (asset, asset + "_LOD0"))
    keep.data.transform(keep.matrix_world)
    keep.parent = None
    keep.matrix_world = Matrix.Identity(4)
    for o in new:
        if o is not keep:
            bpy.data.objects.remove(o)
    keep.color = (*colour, 1)
    return keep


def scene_setup(size):
    scene = bpy.context.scene
    scene.render.engine = "BLENDER_WORKBENCH"
    shading = scene.display.shading
    shading.light, shading.color_type = "STUDIO", "OBJECT"
    shading.show_cavity, shading.show_shadows = True, True
    shading.background_type, shading.background_color = "VIEWPORT", (0.72, 0.74, 0.76)
    scene.display.render_aa = "FXAA"
    scene.render.resolution_x, scene.render.resolution_y = size
    scene.render.image_settings.file_format = "PNG"
    scene.view_settings.view_transform = "Standard"
    camera = bpy.data.objects.new("camera", bpy.data.cameras.new("camera"))
    scene.collection.objects.link(camera)
    scene.camera = camera
    mesh = bpy.data.meshes.new("grid")                       # a metre grid, so that sliding and reach can be read off
    lines, faces = [], []
    for i in range(-6, 7):
        for a, b in (((i, -6), (i, 6)), ((-6, i), (6, i))):
            n = len(lines)
            w = 0.008
            d = (w, 0) if a[0] == b[0] else (0, w)
            lines += [(a[0] - d[0], a[1] - d[1], 0.001), (a[0] + d[0], a[1] + d[1], 0.001), (b[0] + d[0], b[1] + d[1], 0.001), (b[0] - d[0], b[1] - d[1], 0.001)]
            faces.append((n, n + 1, n + 2, n + 3))
    mesh.from_pydata(lines, [], faces)
    grid = bpy.data.objects.new("grid", mesh)
    grid.color = (0.45, 0.46, 0.48, 1)
    scene.collection.objects.link(grid)
    return camera


def look(camera, eye, target, lens):
    camera.data.lens = lens
    camera.location = eye
    camera.rotation_euler = (Vector(target) - Vector(eye)).to_track_quat("-Z", "Y").to_euler()


def view_from(view, centre):
    """The actor walks along -Y in Blender. `game` is the third person camera: 4.2 m behind, a little above."""
    x, y = centre
    if view == "side":
        return (x + 4.6, y, 1.15), (x, y, 0.88), 66
    if view == "left":
        return (x + 4.6, y, 1.15), (x, y, 0.92), 50
    if view == "right":
        return (x - 4.6, y, 1.15), (x, y, 0.92), 50
    if view == "front":
        return (x + 1.2, y - 4.6, 1.35), (x, y, 0.88), 66
    if view == "back":
        return (x - 1.6, y + 4.4, 1.60), (x, y, 0.95), 62
    if view == "head":
        return (x + 1.0, y - 2.2, 1.75), (x, y + 0.1, 1.35), 70
    if view == "nape":
        return (x - 1.3, y + 2.2, 1.90), (x, y, 1.35), 70
    if view == "low":
        return (x + 1.6, y - 1.9, 0.55), (x, y - 0.25, 0.22), 60
    if view == "top":
        return (x, y + 0.02, 6.4), (x, y, 0.0), 50
    return (x + 0.0, y + 4.1, 2.35), (x, y - 0.6, 0.95), 60


def main():
    args = sys.argv[sys.argv.index("--") + 1:]
    out = Path(args.pop(0))
    options = {"view": "side,game", "count": "8", "size": "300x300", "frames": "", "body": "", "zoom": "1"}
    while args and args[0].startswith("--"):
        name, value = args.pop(0)[2:], args.pop(0)
        options[name] = value
    out.mkdir(parents=True, exist_ok=True)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    armature = anim_bake.load_rig(meshes=not options["body"])
    rig = Rig(armature)
    body = Body(options["body"], rig) if options["body"] else None
    for o in list(bpy.data.objects):
        if o.type == "MESH" and not body:
            if any(k in o.name for k in ("Eye", "Teeth")):
                o.hide_render = True
                continue
            o.color = (*next((c for k, c in COLOURS.items() if k in o.name), (0.5, 0.5, 0.5)), 1)
            mod = o.modifiers.new("less", "DECIMATE")
            mod.ratio = 0.12
            o.modifiers.move(len(o.modifiers) - 1, 0)
            with bpy.context.temp_override(object=o, active_object=o, selected_objects=[o]):
                bpy.context.view_layer.objects.active = o
                bpy.ops.object.modifier_apply(modifier="less")
    size = tuple(int(v) for v in options["size"].split("x"))
    camera = scene_setup(size)
    armature.hide_render = True
    if body:
        body.armature.hide_render = True
        bpy.context.scene.display.shading.color_type = "MATERIAL"
        for material in bpy.data.materials:
            material.diffuse_color = (*next((c for key, c in WORN.items() if key in material.name), (0.45, 0.42, 0.36)), 1)
    tools = {}
    clips = [c for c in anim_bake.all_clips() if any(fnmatch.fnmatchcase(c.name, a) for a in args)]
    if not clips:
        sys.exit("no clip matches " + " ".join(args))
    for clip in clips:
        baked = anim_bake.bake(rig, clip)
        for o in tools.values():
            if o:
                o.hide_render = True
        rows = baked.rows if baked.rows is not None else anim_bake.usual(baked.style, baked.main, baked.off, baked.thing)
        seats = [anim_bake.seat(rig, baked, row) for row in rows]
        def tool(asset, one):
            """`one`: 0, or 1 for the second of two that are seen at once and look the same."""
            if (asset, one) not in tools:
                tools[asset, one] = import_weapon(asset, (0.55, 0.42, 0.25) if "Spear" in asset else (0.75, 0.77, 0.80))
            return tools[asset, one]
        count = int(options["count"])
        if options["frames"]:
            shown = [int(f) for f in options["frames"].split(",")]
        elif clip.active:
            s, a, r = clip.startup, clip.active, clip.recovery
            shown = [0, round(s * 0.45), round(s * 0.78), s, s + a // 2, s + a, s + a + round(r * 0.25), s + a + round(r * 0.6)][:count]
        else:
            shown = [round(i * clip.frames / (count if clip.loop else count - 1)) for i in range(count)]
        views, tiles = options["view"].split(","), []
        for view in views:
            row = []
            for t in shown:
                if body:
                    body.pose(baked, t)
                else:
                    anim_bake.apply_pose(armature, rig, baked, t)
                for o in tools.values():
                    if o:
                        o.hide_render = True
                there = []
                for shown_row, m in anim_bake.seen(rig, baked, rows, seats, t):
                    o = tool(shown_row.spec.asset, there.count(shown_row.spec.asset))
                    there.append(shown_row.spec.asset)
                    if o:
                        o.matrix_world = (body.prop(baked, shown_row, m, t) if body else TO_BLENDER.to_4x4() @ m) @ Matrix.Scale(shown_row.spec.scale, 4)
                        o.hide_render = False
                bpy.context.view_layer.update()
                eye, target, lens = view_from(view, (0, 0) if clip.loop or clip.lunge > 2 or "dodge" in clip.name else (0, -0.25))
                look(camera, eye, target, lens * float(options["zoom"]))
                path = out / "_tile.png"
                bpy.context.scene.render.filepath = str(path)
                bpy.ops.render.render(write_still=True)
                image = bpy.data.images.load(str(path), check_existing=False)
                pixels = np.empty(size[0] * size[1] * 4, np.float32)
                image.pixels.foreach_get(pixels)
                bpy.data.images.remove(image)
                tile = pixels.reshape(size[1], size[0], 4).copy()
                tile[:, :2] = (0.2, 0.2, 0.2, 1)
                if clip.active and clip.startup <= t <= clip.startup + clip.active:
                    tile[:8] = (0.9, 0.2, 0.1, 1)            # red foot: the core can hit now
                row.append(tile)
            tiles.append(np.concatenate(row, axis=1))
        sheet = np.concatenate(tiles[::-1], axis=0)
        image = bpy.data.images.new("sheet", sheet.shape[1], sheet.shape[0])
        image.pixels.foreach_set(sheet.ravel())
        image.filepath_raw, image.file_format = str(out / f"{clip.name}.png"), "PNG"
        image.save()
        bpy.data.images.remove(image)
        n = baked.notes
        print("CLIP %-26s frames %3d slide %.3f drop %.3f stretch %.3f reach %.3f wrist %3.0f gap %.3f floor %.2f contacts %s" % (
            clip.name, clip.frames, baked.slide, n["drop"], n["stretch"], n["reach"], n["wrist"], n["gap"], n["floor"], baked.contacts))
    (out / "_tile.png").unlink(missing_ok=True)


main()
