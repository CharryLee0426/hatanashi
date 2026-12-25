"""Plain bodies of the right measures for weapons that are not modelled yet, so that clips can be made and looked at before the art.

The measures here and in the stances (anim_style_gun.py and the rest) are what the clips assume; Docs/DESIGN.md 7.3 repeats them for
whoever builds the real thing. A mesh in SourceArt/fbx with the same name always wins over its stand-in. Metres; +X is the muzzle, the tip or the
top, +Z the upper side, and the pivot is where the main hand holds it.

  Blender -b --factory-startup --python SourceArt/scripts/anim_standins.py -- <folder>      writes them as FBX, only to look at in the engine
"""
import math
import sys
from pathlib import Path

import bpy
from mathutils import Matrix, Vector

IRON, WOOD, BRASS, BAMBOO, CLAY, ROPE = (0.16, 0.16, 0.18), (0.34, 0.20, 0.11), (0.62, 0.47, 0.20), (0.62, 0.58, 0.30), (0.42, 0.27, 0.19), (0.72, 0.62, 0.42)

# name -> [(shape, colour)]: ("rod", from, to, radius, radius at the end), ("box", middle, size), ("ball", middle, radius)
PARTS = {
    # A matchlock of 1.35 m without a shoulder stock: the butt ends at the cheek.
    "SM_Teppo_A": [
        (("rod", (0.05, 0, 0.040), (1.08, 0, 0.040), 0.0145, 0.0125), IRON), (("rod", (1.05, 0, 0.040), (1.08, 0, 0.040), 0.017, 0.018), IRON),
        (("rod", (0.06, 0, 0.010), (0.98, 0, 0.018), 0.022, 0.016), WOOD), (("rod", (-0.05, 0, -0.002), (0.08, 0, 0.006), 0.018, 0.023), WOOD),
        (("box", (-0.155, 0, -0.012), (0.23, 0.034, 0.058)), WOOD), (("box", (0.075, -0.024, 0.030), (0.12, 0.008, 0.034)), BRASS),
        (("rod", (0.035, -0.032, 0.030), (0.085, -0.032, 0.075), 0.005, 0.004), BRASS), (("box", (0.100, -0.030, 0.040), (0.030, 0.018, 0.012)), BRASS),
        (("rod", (0.045, 0, -0.022), (0.045, 0, -0.050), 0.004, 0.006), BRASS), (("box", (1.04, 0, 0.058), (0.02, 0.004, 0.010)), IRON), (("box", (0.22, 0, 0.060), (0.02, 0.012, 0.010)), IRON),
        (("rod", (0.45, 0, -0.008), (1.07, 0, 0.012), 0.004, 0.004), WOOD)],
    # A short gun for one hand, 0.46 m.
    "SM_Tanzutsu_A": [
        (("rod", (0.02, 0, 0.032), (0.36, 0, 0.032), 0.0145, 0.0135), IRON), (("rod", (0.34, 0, 0.032), (0.36, 0, 0.032), 0.018, 0.018), IRON),
        (("rod", (-0.02, 0, 0.0), (0.30, 0, 0.012), 0.019, 0.015), WOOD), (("rod", (0.01, 0, 0.0), (-0.10, 0, -0.030), 0.017, 0.021), WOOD),
        (("rod", (0.02, -0.024, 0.030), (0.055, -0.024, 0.065), 0.005, 0.004), BRASS), (("box", (0.06, -0.022, 0.030), (0.07, 0.008, 0.026)), BRASS)],
    # A hand cannon, 0.98 m and as thick as an arm.
    "SM_Ozutsu_A": [
        (("rod", (0.02, 0, 0.055), (0.72, 0, 0.055), 0.052, 0.046), IRON), (("rod", (0.66, 0, 0.055), (0.72, 0, 0.055), 0.058, 0.060), IRON), (("rod", (0.02, 0, 0.055), (0.07, 0, 0.055), 0.058, 0.058), IRON),
        (("rod", (0.715, 0, 0.055), (0.722, 0, 0.055), 0.036, 0.036), (0.03, 0.03, 0.03)), (("rod", (0.02, 0, 0.012), (0.56, 0, 0.020), 0.036, 0.030), WOOD), (("rod", (-0.06, 0, 0.0), (0.05, 0, 0.012), 0.022, 0.034), WOOD),
        (("box", (-0.155, 0, -0.012), (0.21, 0.050, 0.085)), WOOD), (("box", (0.08, -0.052, 0.050), (0.14, 0.012, 0.045)), BRASS), (("rod", (0.03, -0.064, 0.050), (0.08, -0.064, 0.120), 0.007, 0.006), BRASS)],
    # The iron rod of the gun master, 1.17 m, a brass knob at the end and a grip of cord.
    "SM_Ramrod_A": [(("rod", (-0.20, 0, 0), (0.95, 0, 0), 0.0095, 0.0085), IRON), (("rod", (0.90, 0, 0), (0.965, 0, 0), 0.017, 0.019), BRASS), (("rod", (-0.10, 0, 0), (0.10, 0, 0), 0.0125, 0.0125), ROPE), (("ball", (-0.205, 0, 0), 0.015), BRASS)],
    # A ball of burnt clay in rope, 14 cm, the fuse on top.
    "SM_FirePot_A": [(("ball", (0, 0, 0), 0.068), CLAY), (("rod", (0, 0, 0.055), (0, 0, 0.088), 0.022, 0.026), CLAY), (("rod", (0, 0, 0.085), (0.018, 0, 0.135), 0.006, 0.004), ROPE)]
    + [(("rod", (0.069 * math.cos(a) , 0.069 * math.sin(a), -0.006), (0.069 * math.cos(a + 0.55), 0.069 * math.sin(a + 0.55), 0.006), 0.005, 0.005), ROPE) for a in (k * math.pi / 6 for k in range(12))],
    # A charge of powder in a tube, on a cord at the belt.
    "SM_Hayago_A": [(("rod", (-0.045, 0, 0), (0.050, 0, 0), 0.011, 0.011), BAMBOO), (("rod", (0.050, 0, 0), (0.062, 0, 0), 0.008, 0.006), WOOD)],
    # Bamboo tied into a wall as tall as a man, with an upright handle behind it: 1.70 m, the bundle 0.46 m thick, its middle 0.29 m before the handle.
    "SM_BambooBundle_A": [(("rod", (-1.05 + 0.03 * math.sin(7 * k), y, z), (0.62 + 0.03 * math.sin(5 * k), y, z), 0.030, 0.028), tuple(c * (0.85 + 0.15 * math.sin(3 * k)) for c in BAMBOO))
                          for k, (y, z) in enumerate([(0.0, -0.29)] + [(0.105 * math.cos(a), -0.29 + 0.105 * math.sin(a)) for a in (i * math.pi / 3 for i in range(6))]
                                                     + [(0.198 * math.cos(a), -0.29 + 0.198 * math.sin(a)) for a in (i * math.pi / 6 for i in range(12))])]
    + [(("rod", (x, 0, -0.29), (x + 0.05, 0, -0.29), 0.236, 0.236), ROPE) for x in (-0.80, -0.22, 0.34)]
    + [(("rod", (-0.24, 0, 0), (0.24, 0, 0), 0.017, 0.017), WOOD), (("rod", (-0.20, 0, 0), (-0.20, 0, -0.08), 0.013, 0.013), WOOD), (("rod", (0.20, 0, 0), (0.20, 0, -0.08), 0.013, 0.013), WOOD)],
}
MAKERS = PARTS


def exists(asset):
    return (Path(__file__).resolve().parents[1] / "fbx" / f"{asset}.fbx").exists()


def build(asset):
    """One mesh object with a colour per part."""
    verts, faces, colours = [], [], []

    def add(points, polygons, colour):
        base = len(verts)
        verts.extend(points)
        faces.extend([tuple(base + i for i in p) for p in polygons])
        colours.extend([colour] * len(polygons))
    for shape, colour in PARTS[asset]:
        kind = shape[0]
        if kind == "rod":
            a, b, ra, rb = Vector(shape[1]), Vector(shape[2]), shape[3], shape[4]
            x = (b - a).normalized()
            y = x.cross(Vector((0, 0, 1)) if abs(x.z) < 0.9 else Vector((0, 1, 0))).normalized()
            z, n = x.cross(y), 12
            ring = [(y * math.cos(2 * math.pi * k / n) + z * math.sin(2 * math.pi * k / n)) for k in range(n)]
            add([tuple(a + r * ra) for r in ring] + [tuple(b + r * rb) for r in ring],
                [(k, (k + 1) % n, n + (k + 1) % n, n + k) for k in range(n)] + [tuple(reversed(range(n))), tuple(range(n, 2 * n))], colour)
        elif kind == "box":
            c, s = Vector(shape[1]), Vector(shape[2]) / 2
            add([tuple(c + Vector((s.x * i, s.y * j, s.z * k))) for i in (-1, 1) for j in (-1, 1) for k in (-1, 1)],
                [(0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)], colour)
        else:
            c, r, rows, n = Vector(shape[1]), shape[2], 8, 14
            points = [tuple(c + Vector((0, 0, r)))]
            for i in range(1, rows):
                a = math.pi * i / rows
                points += [tuple(c + Vector((r * math.sin(a) * math.cos(2 * math.pi * k / n), r * math.sin(a) * math.sin(2 * math.pi * k / n), r * math.cos(a)))) for k in range(n)]
            points.append(tuple(c - Vector((0, 0, r))))
            polygons = [(0, 1 + k, 1 + (k + 1) % n) for k in range(n)]
            for i in range(rows - 2):
                polygons += [(1 + i * n + k, 1 + (i + 1) * n + k, 1 + (i + 1) * n + (k + 1) % n, 1 + i * n + (k + 1) % n) for k in range(n)]
            polygons += [(len(points) - 1, 1 + (rows - 2) * n + (k + 1) % n, 1 + (rows - 2) * n + k) for k in range(n)]
            add(points, polygons, colour)
    mesh = bpy.data.meshes.new(asset)
    mesh.from_pydata(verts, [], faces)
    mesh.validate()
    kinds = sorted(set(colours))
    for colour in kinds:
        name = "M_Standin_%02x%02x%02x" % tuple(int(min(c, 1.0) * 255) for c in colour)
        material = bpy.data.materials.get(name) or bpy.data.materials.new(name)
        material.diffuse_color = (*colour, 1)
        mesh.materials.append(material)
    mesh.polygons.foreach_set("material_index", [kinds.index(c) for c in colours])
    o = bpy.data.objects.new(asset, mesh)
    average = Vector((0, 0, 0))
    for c in colours:
        average += Vector(c)
    o.color = (*(average / len(colours)), 1)
    bpy.context.scene.collection.objects.link(o)
    return o


def main(folder):
    folder = Path(folder)
    folder.mkdir(parents=True, exist_ok=True)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    for asset in PARTS:
        if exists(asset):
            continue
        o = build(asset)
        # The project's props are exported with +X ahead and the left side mirrored by the importer, as in SourceArt/scripts.
        for other in bpy.context.scene.objects:
            other.select_set(other is o)
        bpy.context.view_layer.objects.active = o
        bpy.ops.export_scene.fbx(filepath=str(folder / f"{asset}.fbx"), use_selection=True, object_types={"MESH"}, axis_forward="-Y", axis_up="Z", apply_unit_scale=True, bake_space_transform=False, mesh_smooth_type="FACE")
        bpy.data.objects.remove(o)
        print("STANDIN", asset)


if __name__ == "__main__" and "--" in sys.argv:
    main(sys.argv[sys.argv.index("--") + 1])
