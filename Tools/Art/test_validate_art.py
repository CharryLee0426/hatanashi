#!/usr/bin/env python3
"""Break copies of good assets, one fault each, and make sure validate_art.py reports every fault and nothing else."""
import csv
import json
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from asset_csv import FIELDS, ROOT, sha256_file

ART = ROOT / "SourceArt"
# new asset name: (good source asset, fault, texts that the validator must print; nothing else may be printed about it)
FAULTS = {
    "SM_Clean_A": ("SM_MinkaPost_A", "none", ()),
    "SM_MinkaPost_A": ("SM_MinkaPost_A", "none", ()),
    "SM_Scaled_A": ("SM_MinkaPost_A", "scale", (r"size .* differs from the manifest", r"minimum .* differs from the manifest")),
    "SM_NoUv_A": ("SM_MinkaPost_A", "uv", (r"has no UVMap",)),
    "SM_Budget_A": ("SM_MinkaPost_A", "budget", (r"exceed the budget",)),
    "SM_OpenHull_A": ("SM_MinkaPost_A", "hull", (r"non-manifold collision edges",)),
    "SM_HighHull_A": ("SM_MinkaPost_A", "hull-up", (r"collision sticks out of the mesh by 3\.\d\d m along Z",)),
    "SM_NoGroup_A": ("SM_MinkaPost_A", "no-group", (r"raw FBX: LOD groups \[\], expected one called SM_NoGroup_A",)),
    "SM_OldGroup_A": ("SM_MinkaPost_A", "old-group", (r"raw FBX: LOD groups \['SM_OldGroup_A_LODGroup'\], expected one called SM_OldGroup_A",)),
    "SM_LostLevel_A": ("SM_MinkaPost_A", "lost-level", (r"raw FBX: the LOD group holds \['SM_LostLevel_A_LOD0', 'SM_LostLevel_A_LOD1'\]",)),
    "SM_Flipped_A": ("SM_MinkaPost_A", "flip", (r"hit back faces",)),
    "SM_BadSlot_A": ("SM_MinkaPost_A", "material", (r"MI_Nowhere, which is not in materials\.json",)),
    "SM_lowercase": ("SM_MinkaPost_A", "none", (r"breaks the naming rule",)),
    "SM_BlenderScale_A": ("SM_MinkaPost_A", "metres", (r"raw FBX: axes", r"raw FBX: node .* carries scale \[100\.0")),
    "SM_LodShrinks_A": ("SM_TreeCedar_C", "lod-shrinks", (r"LOD1 moves the outline by",)),
    "SM_LodLosesTop_A": ("SM_TreeCedar_C", "lod-thin", (r"LOD2 keeps only \d+% of the outline", r"triangles .* differ from the manifest")),
    "SM_NoRow_A": ("SM_MinkaPost_A", "no-row", (r"no row in LICENSES/assets\.csv",)),
    "SM_OldHash_A": ("SM_MinkaPost_A", "old-hash", (r"SHA-256 differs",)),
    "SM_NoLicence_A": ("SM_MinkaPost_A", "no-licence", (r"licence \(empty\)",)),
    "SM_NarrowGate_A": ("SM_TempleGate_A", "block", (r"leaves 0\.\d\d m of clear collision width",)),
    "SM_MinkaDoor_A": ("SM_MinkaDoor_A", "block", ()),        # its fault shows in the layout that uses it
}
# Two planks on two bones, made from scratch. name: (fault, texts)
RIGS = {
    "SK_Safe_A": ("none", ()),
    "SK_small_name": ("none", ()),
    "SK_NoLevels_A": ("no-group", (r"raw FBX: LOD groups \[\], expected one called SK_NoLevels_A",)),
    "SK_Bent_A": ("bent", (r"SK_Bent_A_LOD\d: plates of \['MI_LacquerBlack'\] would bend",)),
    "SK_bad-name": ("none", (r"breaks the naming rule",)),
}
OTHER = (r"FAIL T_MusketeerHead_D\.png: 2048 x 1024, but a new body gets 1024 at most", r"FAIL SM_MinkaDoor_A in layout Hut leaves 0\.\d\d m of clear collision width", r"FAIL T_Odd_D\.png: 100 x 64 is not a power of two", r"FAIL MI_\w+: texture T_Stone_N is missing",
         r"FAIL SK_Default_A: raw FBX: Null node SK_Default_A sits above the skeleton", r"FAIL SK_Default_A: raw FBX: node SK_Default_A carries scale \[100\.0",
         r"FAIL SK_Default_A: raw FBX: \d+ of \d+ skin clusters carry a scale", r"FAIL SK_Default_A\.fbx: the row must be CC0-1\.0 and name the MPFB data")


def make_broken(out):
    """Runs inside Blender: load the good FBX, add the fault, export again."""
    import bmesh
    import bpy
    from mathutils import Matrix
    sys.path.insert(0, str(ART / "scripts"))
    import hata_fbx

    def default_export(path):
        """What round 1 delivered: Blender's own defaults, data in metres."""
        bpy.context.scene.unit_settings.scale_length = 1.0
        bpy.ops.export_scene.fbx(filepath=str(path), object_types={"EMPTY", "ARMATURE", "MESH"}, mesh_smooth_type="FACE", use_triangles=True, colors_type="LINEAR",
                                 bake_anim=False, path_mode="STRIP", add_leaf_bones=False)

    for name, (source, fault, _) in FAULTS.items():
        bpy.ops.wm.read_factory_settings(use_empty=True)
        bpy.ops.wm.fbx_import(filepath=str(ART / "fbx" / f"{source}.fbx"), import_colors="LINEAR")
        meshes = [o for o in bpy.data.objects if o.type == "MESH"]
        for o in meshes:        # back to plain metres without transforms
            o.data.transform(o.matrix_world)
            o.parent = None
            o.matrix_world = Matrix()
        for o in [o for o in bpy.data.objects if o.type != "MESH"]:
            bpy.data.objects.remove(o)
        group = None
        if fault != "no-group":
            group = bpy.data.objects.new(name + "_LODGroup" * (fault == "old-group"), None)
            group["fbx_type"] = "LodGroup"
            bpy.context.scene.collection.objects.link(group)
        for o in meshes:
            o.name = o.name.replace(source, name)
            hull = o.name.startswith("UCX_")
            if not hull and not (fault == "lost-level" and o.name.endswith("_LOD2")):
                o.parent = group
            if fault == "hull-up" and hull:
                o.data.transform(Matrix.Translation((0, 0, 3)))
            if fault == "uv" and not hull:
                o.data.uv_layers.remove(o.data.uv_layers[0])
            if fault == "scale":
                o.data.transform(Matrix.Scale(1.5, 4))
            if fault == "material" and not hull:
                o.data.materials[0] = bpy.data.materials.new("MI_Nowhere")
            if fault == "lod-shrinks" and o.name.endswith("_LOD1"):
                o.data.transform(Matrix.Diagonal((0.8, 0.8, 0.92, 1.0)))
            if (fault == "hull" and hull) or (fault == "flip" and not hull) or (fault == "lod-thin" and o.name.endswith("_LOD2")):
                bm = bmesh.new()
                bm.from_mesh(o.data)
                if hull:
                    bmesh.ops.delete(bm, geom=bm.faces[:1], context="FACES_ONLY")
                elif fault == "flip":
                    bmesh.ops.reverse_faces(bm, faces=bm.faces[:])
                else:       # the middle of the crown is gone, the bounding box is not
                    bmesh.ops.delete(bm, geom=[f for f in bm.faces if 2.2 < f.calc_center_median().z < 8.6], context="FACES")
                bm.to_mesh(o.data)
                bm.free()
        if fault == "block":
            bm = bmesh.new()
            bmesh.ops.create_cube(bm, size=1.0, matrix=Matrix.Translation((1.45, 0, 1)) @ Matrix.Diagonal((0.5, 0.1, 2, 1)) if "Door" in name else
                                  Matrix.Translation((-0.25, 0.1, 1)) @ Matrix.Diagonal((1.0, 0.1, 2, 1)))
            me = bpy.data.meshes.new("block")
            bm.to_mesh(me)
            bpy.context.scene.collection.objects.link(bpy.data.objects.new(f"UCX_{name}_{sum(o.name.startswith('UCX_') for o in meshes) + 1:02d}", me))
        path = out / "SourceArt" / "fbx" / f"{name}.fbx"
        default_export(path) if fault == "metres" else hata_fbx.write(path, list(bpy.data.objects))

    for name, fault in (("SK_Default_A", "default"), *((name, fault) for name, (fault, _) in RIGS.items())):
        safe = fault != "default"
        bpy.ops.wm.read_factory_settings(use_empty=True)
        data = bpy.data.armatures.new("rig")
        rig = bpy.data.objects.new("Root" if safe else name, data)
        bpy.context.scene.collection.objects.link(rig)
        bpy.context.view_layer.objects.active = rig
        bpy.ops.object.mode_set(mode="EDIT")
        parent = None
        for bone, low, high in (("Root", 0.0, 0.1), ("pelvis", 0.87, 1.0), ("spine_01", 1.0, 1.1))[1 if safe else 0:]:
            b = data.edit_bones.new(bone)
            b.head, b.tail, b.parent = (0, 0, low), (0, 0, high), parent
            parent = b
        bpy.ops.object.mode_set(mode="OBJECT")
        group = bpy.data.objects.new(name, None)
        group["fbx_type"] = "LodGroup"
        skins = []
        for level in range(3 if safe else 1):
            bm = bmesh.new()
            for z in (0.9, 1.15):
                bmesh.ops.create_cube(bm, size=0.2, matrix=Matrix.Translation((0, 0, z)), calc_uvs=False)
            bmesh.ops.subdivide_edges(bm, edges=bm.edges[:], cuts=2 - level, use_grid_fill=True)
            me = bpy.data.meshes.new("skin")
            me.uv_layers.new(name="UVMap")
            bm.to_mesh(me)
            me.color_attributes.new("Mask", "BYTE_COLOR", "CORNER")
            me.materials.append(bpy.data.materials.get("MI_LacquerBlack") or bpy.data.materials.new("MI_LacquerBlack"))
            skin = bpy.data.objects.new(f"{name}_LOD{level}", me)
            bpy.context.scene.collection.objects.link(skin)
            for bone in ("pelvis", "spine_01"):
                skin.vertex_groups.new(name=bone)
            for v in me.vertices:
                upper = v.co.z > (1.1 if fault == "bent" else 1.02)
                skin.vertex_groups["spine_01" if upper else "pelvis"].add([v.index], 1.0, "REPLACE")
            skin.modifiers.new("Armature", "ARMATURE").object = rig
            skins.append(skin)
        path = out / "SourceArt" / "fbx" / f"{name}.fbx"
        if safe and fault != "no-group":
            bpy.context.scene.collection.objects.link(group)
            for skin in skins:
                skin.parent = group
        hata_fbx.write(path, [rig, *([group] if group.users_scene else []), *skins]) if safe else default_export(path)


def prepare(out):
    art = out / "SourceArt"
    for folder in ("fbx", "textures"):
        (art / folder).mkdir(parents=True)
    for p in (ART / "textures").iterdir():
        if p.name != "T_Stone_N.jpg":
            (art / "textures" / p.name).symlink_to(p)
    sys.path.insert(0, str(ROOT / "Tools" / "Art"))
    from test_fetch_cc0 import write_png
    write_png(art / "textures" / "T_Odd_D.png", 100, 64, 90)
    write_png(art / "textures" / "T_MusketeerHead_D.png", 2048, 1024, 90)
    shutil.copy(ART / "materials.json", art)
    manifest = json.loads((ART / "asset_manifest.json").read_text())
    table = {}
    for name, (source, fault, _) in FAULTS.items():
        table[name] = dict(manifest[source])
        if fault == "budget":
            table[name]["triangle_budget"] = 10
        if fault == "block":
            table[name]["collision_hulls"] += 1
    for name in ("SK_Default_A", *RIGS):
        table[name] = dict(manifest["SK_Sakichi_A"])
    (art / "asset_manifest.json").write_text(json.dumps(table))
    (art / "layouts.json").write_text(json.dumps(dict(layouts=dict(Hut=[["SM_MinkaPost_A", 0, 0, 0, 0], ["SM_MinkaDoor_A", 0, 0, 0, 0], ["SM_MinkaPost_A", 1.82, 0, 0, 90]]))))


def write_rows(out):
    """A correct row for every file, apart from the planted faults."""
    (out / "LICENSES").mkdir()
    with open(out / "LICENSES" / "assets.csv", "w", newline="") as handle:
        writer = csv.DictWriter(handle, FIELDS)
        writer.writeheader()
        for path in sorted(p for p in (out / "SourceArt").glob("*/*") if p.is_file()):
            fault = FAULTS.get(path.stem, (None, None, None))[1]
            if fault != "no-row":
                writer.writerow(dict(path=path.relative_to(out).as_posix(), source_url="here", author="me", licence="" if fault == "no-licence" else "Original",
                                     sha256="0" * 64 if fault == "old-hash" else sha256_file(path), date="2026-01-01"))


def main():
    from fetch_cc0 import find_blender
    out = Path(tempfile.mkdtemp(prefix="hata_art_test_"))
    try:
        prepare(out)
        subprocess.run([find_blender(), "-b", "--factory-startup", "--python-exit-code", "1", "--python", __file__, "--", str(out)], check=True, stdout=subprocess.DEVNULL)
        write_rows(out)
        run = subprocess.run([sys.executable, str(Path(__file__).with_name("validate_art.py")), "--root", str(out / "SourceArt")], capture_output=True, text=True)
        lines = [line for line in run.stdout.splitlines() if line.startswith("FAIL ")]
        partial = subprocess.run([sys.executable, str(Path(__file__).with_name("validate_art.py")), "--root", str(out / "SourceArt"), "MinkaDoor", "Nothing"], capture_output=True, text=True)
        problems = [] if run.returncode == 1 else [f"exit code {run.returncode}, expected 1: {run.stdout[-400:]} {run.stderr[-400:]}"]
        for want in (r"FAIL the filter Nothing matches no asset", r"FAIL SM_MinkaDoor_A in layout Hut leaves 0\.\d\d m of clear", r"1 of \d+ FBX files opened \(filtered\), 1 layouts"):
            if partial.returncode != 1 or not re.search(want, partial.stdout):
                problems.append(f"a filtered run must fail and print '{want}'")
        for name, (_, _, wanted) in FAULTS.items():
            mine = [line for line in lines if re.match(rf"FAIL {name}(:|\.fbx:)", line)]
            for line in mine:
                if not any(re.search(want, line) for want in wanted):
                    problems.append(f"{name} has no such fault, but was reported: {line}")
            for want in wanted:
                if not any(re.search(want, line) for line in mine):
                    problems.append(f"{name}: expected '{want}', got {mine}")
        problems += [f"expected '{want}'" for want in OTHER if not any(re.search(want, line) for line in lines)]
        # The planks lack most bones and the size of a person; only the faults of the file itself count here.
        about = re.compile(r"raw FBX|naming rule|plates of|LOD triangles")
        for name, (_, wanted) in RIGS.items():
            mine = [line for line in lines if line.startswith(f"FAIL {name}: ") and about.search(line)]
            problems += [f"{name} has no such fault, but was reported: {line}" for line in mine if not any(re.search(want, line) for want in wanted)]
            problems += [f"{name}: expected '{want}', got {mine}" for want in wanted if not any(re.search(want, line) for line in mine)]
        faults = sum(len(f[2]) for f in FAULTS.values()) + sum(len(r[1]) for r in RIGS.values()) + len(OTHER) + 3
        print("\n".join(["FAIL " + p for p in problems]) or f"OK: {faults} expected reports for planted faults, none for the intact copies")
        return 1 if problems else 0
    finally:
        shutil.rmtree(out)


if __name__ == "__main__":
    if "--" in sys.argv:
        make_broken(Path(sys.argv[sys.argv.index("--") + 1]))
    else:
        sys.exit(main())
