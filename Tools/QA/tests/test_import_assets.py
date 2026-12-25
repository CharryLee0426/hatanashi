import copy
import json
import runpy
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

ROOT = Path(__file__).resolve().parents[3]
sys.path[:0] = [str(ROOT / "Tools/Editor"), str(Path(__file__).resolve().parent)]

import fake_unreal  # noqa: E402
import import_assets  # noqa: E402
import people_assets  # noqa: E402

COLOURS = {"dirt_colour": [0.1, 0.1, 0.1], "moss_colour": [0.1, 0.2, 0.1], "normal_format": "DirectX"}
WOOD = {"textures": {"D": "T_Wood_D", "N": "T_Wood_N", "ORM": "T_Wood_ORM"}, "tint": [1, 0.9, 0.8], "roughness_scale": 1.1, "normal_strength": 0.7, "tone_variation": 0.2}
MESH = {"category": "Props", "content_path": "/Game/Hata/Props/SM_Crate", "materials": ["MI_Wood"], "triangles": [1000, 400], "size_m": [1, 2, 3], "min_m": [-0.5, -0.5, 0],
        "collision_hulls": 1}
HERO = dict(MESH, content_path="/Game/Hata/Characters/SK_Hero", collision_hulls=0, bones=3)


class SourceTree(unittest.TestCase):
    """A small, valid source tree; every test breaks or extends one thing in it."""

    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.root = Path(folder.name)
        self.materials = dict(copy.deepcopy(COLOURS), parent="M_HataSurface", materials={"MI_Wood": copy.deepcopy(WOOD)})
        self.manifest = {"SM_Crate": copy.deepcopy(MESH), "SK_Hero": copy.deepcopy(HERO)}
        self.layouts = {"layouts": {"Hut": [["SM_Crate", 1, 2, 3, 90]]}}
        self.cues = {"cues": {"Bell": {"count": 2}, "Wind": {"count": 1, "loop": True}}}
        for name in ("textures/T_Wood_D.jpg", "textures/T_Wood_N.png", "textures/T_Wood_ORM.jpg", "fbx/SM_Crate.fbx", "fbx/SK_Hero.fbx"):
            self.put("SourceArt/" + name)
        for name in ("S_Bell_01.wav", "S_Bell_02.wav", "S_Wind_01.wav"):
            self.put("SourceAudio/" + name)

    def put(self, name, content=b"binary"):
        path = self.root / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(content)
        return path

    def plan(self):
        for name, data in (("SourceArt/materials", self.materials), ("SourceArt/asset_manifest", self.manifest), ("SourceArt/layouts", self.layouts),
                           ("SourceAudio/audio_events", self.cues)):
            if data is not None:
                self.put(name + ".json", json.dumps(data).encode())
        return import_assets.make_plan(self.root)

    def errors(self):
        with self.assertRaises(import_assets.PlanError) as caught:
            self.plan()
        return str(caught.exception).split("\n")


class PlanTest(SourceTree):
    def test_every_kind_lands_where_section_3_says(self):
        plan = self.plan()
        self.assertEqual([t["path"] for t in plan["textures"]], ["/Game/Hata/Textures/T_Wood_" + s for s in ("D", "N", "ORM")])
        self.assertEqual(plan["parent"]["path"], "/Game/Hata/Materials/M_HataSurface")
        self.assertEqual([m["path"] for m in plan["materials"]], ["/Game/Hata/Materials/MI_Wood"])
        self.assertEqual([(m["path"], m["skeletal"]) for m in plan["meshes"]], [("/Game/Hata/Characters/SK_Hero", True), ("/Game/Hata/Props/SM_Crate", False)])
        self.assertEqual([(s["path"], s["loop"]) for s in plan["sounds"]],
                         [("/Game/Hata/Audio/S_Bell_01", False), ("/Game/Hata/Audio/S_Bell_02", False), ("/Game/Hata/Audio/S_Wind_01", True)])
        self.assertEqual(plan["layouts"][0]["path"], "/Game/Hata/Layouts/L_Hut")

    def test_blender_metres_become_unreal_centimetres_with_y_mirrored(self):
        plan = self.plan()
        actor = plan["layouts"][0]["actors"][0]
        self.assertEqual((actor["location_cm"], actor["yaw"]), ((100, -200, 300), -90))
        # Y runs from -0.5 m to 1.5 m in Blender, so from -150 cm to 50 cm in Unreal.
        self.assertEqual(plan["meshes"][1]["expect"]["min_cm"], [-50, -150, 0])

    def test_extra_fields_are_reported_but_never_an_error(self):
        self.manifest["note"] = "about the file"
        self.manifest["SM_Crate"]["passage"] = [1, 2]
        self.materials["materials"]["MI_Wood"]["wetness"] = 0.5
        self.layouts["version"] = 2
        self.cues["cues"]["Bell"]["bus"] = "SFX"
        notes = "\n".join(self.plan()["notes"])
        for field in ("note (1)", "passage (1)", "wetness (1)", "version (1)", "bus (1)"):
            self.assertIn(field, notes)

    def test_all_missing_fields_are_named_at_once(self):
        del self.manifest["SM_Crate"]["content_path"], self.manifest["SK_Hero"]["triangles"]
        del self.materials["materials"]["MI_Wood"]["tint"], self.cues["cues"]["Bell"]["count"]
        errors = self.errors()
        for expected in ("SourceArt/asset_manifest.json: SM_Crate: required field 'content_path' is missing",
                         "SourceArt/asset_manifest.json: SK_Hero: required field 'triangles' is missing",
                         "SourceArt/materials.json: MI_Wood: required field 'tint' is missing",
                         "SourceAudio/audio_events.json: Bell: required field 'count' is missing"):
            self.assertIn(expected, errors)

    def test_missing_shared_field_or_file(self):
        del self.materials["parent"]
        self.manifest = None
        errors = self.errors()
        self.assertIn("SourceArt/materials.json: required field 'parent' is missing", errors)
        self.assertIn("SourceArt/asset_manifest.json: missing", errors)

    def test_wrong_types(self):
        self.materials["materials"]["MI_Wood"]["tint"] = [1, 1]
        self.manifest["SM_Crate"]["materials"] = "MI_Wood"
        errors = self.errors()
        self.assertIn("SourceArt/materials.json: MI_Wood: field 'tint' must be three numbers", errors)
        self.assertIn("SourceArt/asset_manifest.json: SM_Crate: field 'materials' must be a list of material names", errors)

    def test_missing_source_files(self):
        for name in ("SourceArt/fbx/SM_Crate.fbx", "SourceArt/textures/T_Wood_N.png", "SourceAudio/S_Bell_02.wav"):
            (self.root / name).unlink()
        text = "\n".join(self.errors())
        for expected in ("SourceArt/fbx/SM_Crate.fbx: missing", "SourceArt/textures/T_Wood_N.*: missing", "SourceAudio/S_Bell_02: missing, needed by cue Bell"):
            self.assertIn(expected, text)

    def test_lfs_pointers_are_not_imported(self):
        self.put("SourceArt/fbx/SM_Crate.fbx", b"version https://git-lfs.github.com/spec/v1\noid sha256:0\nsize 1\n")
        self.assertEqual(self.errors(), ["SourceArt/fbx/SM_Crate.fbx: still a Git LFS pointer; run: git lfs pull"])

    def test_unknown_references_and_wrong_places(self):
        self.manifest["SM_Crate"]["materials"] = ["MI_Gold"]
        self.manifest["SK_Hero"]["content_path"] = "/Game/Elsewhere/SK_Hero"
        self.manifest["A_Run"] = {}
        self.layouts["layouts"]["Hut"].append(["SM_Nothing", 0, 0, 0, 0])
        text = "\n".join(self.errors())
        for expected in ("SM_Crate: not in materials.json: MI_Gold", "SK_Hero: content_path must be /Game/Hata/<Category>/SK_Hero", "A_Run: the importer has no rule for A_ assets yet",
                         "Hut[1]: SM_Nothing is not a static mesh"):
            self.assertIn(expected, text)

    def test_no_sound_folder_is_a_note(self):
        self.cues = None
        for path in (self.root / "SourceAudio").iterdir():
            path.unlink()
        (self.root / "SourceAudio").rmdir()
        plan = self.plan()
        self.assertEqual(plan["sounds"], [])
        self.assertIn("SourceAudio/ is not there yet, so no sound is imported", plan["notes"])

    def test_unused_files_are_listed(self):
        self.put("SourceArt/hdri/HDRI_Night.hdr")
        self.assertIn("SourceArt/hdri/HDRI_Night.hdr: not imported, nothing refers to it", self.plan()["notes"])

    def test_special_materials(self):
        self.materials["normal_format"] = "OpenGL"
        self.materials["materials"].update({
            "MI_Hair": {"textures": {}, "tint": [0, 0, 0], "roughness_scale": 0.5, "normal_strength": 1, "tone_variation": 0, "anisotropic": 0.7},
            "MI_Paper": dict(copy.deepcopy(WOOD), alpha=True, translucent=0.4, two_sided=True),
            "MI_Ember": dict(copy.deepcopy(WOOD), emission=[1, 0.3, 0.1, 8], worn=[0.2, 0.2, 0.2], metallic=1)})
        plan = self.plan()
        found = {m["path"].rsplit("/", 1)[1]: m for m in plan["materials"]}
        hair = found["MI_Hair"]["scalars"]
        self.assertEqual((hair["HasColourMap"], hair["HasSurfaceMap"], hair["NormalStrength"], hair["Anisotropy"]), (0, 0, 0, 0.7))
        self.assertEqual((found["MI_Paper"]["blend_mode"], found["MI_Paper"]["shading_model"], found["MI_Paper"]["two_sided"]), ("BLEND_MASKED", "MSM_TWO_SIDED_FOLIAGE", True))
        self.assertEqual((found["MI_Ember"]["scalars"]["EmissionPower"], found["MI_Ember"]["scalars"]["WornAmount"], found["MI_Ember"]["scalars"]["Metallic"]), (8, 1, 1))
        self.assertEqual([t["flip_green"] for t in plan["textures"]], [False, True, False])

    def test_a_clear_shell_only_reflects(self):
        self.materials["materials"]["MI_Cornea"] = dict(WOOD, textures={}, clear=True)
        found = {m["path"].rsplit("/", 1)[1]: m for m in self.plan()["materials"]}
        self.assertEqual((found["MI_Cornea"]["blend_mode"], found["MI_Cornea"]["scalars"]["Opacity"], found["MI_Cornea"]["vectors"]["Tint"]), ("BLEND_ALPHA_COMPOSITE", 0, [0, 0, 0]))
        self.assertEqual((found["MI_Wood"]["blend_mode"], found["MI_Wood"]["scalars"]["Opacity"]), (None, 1))

    def test_material_graph_is_closed(self):
        """Every input of the parent material exists, is used in the code, and every parameter an instance sets exists."""
        graph = import_assets
        sources = set(graph.SLOTS) | set(graph.SCALARS) | set(graph.VECTORS) | {"Mask"}
        for name, (code, inputs) in graph.NODES.items():
            for key, source in inputs.items():
                self.assertIn(source.partition(".")[0], sources, name)
                self.assertRegex(code, r"\b%s\b" % key)
            sources.add(name)
        for source in graph.OUTPUTS.values():
            self.assertIn(source.partition(".")[0], sources)
        material = self.plan()["materials"][0]
        self.assertEqual(set(material["scalars"]), set(graph.SCALARS))
        self.assertLessEqual(set(material["vectors"]), set(graph.VECTORS))

    def test_the_real_source_files(self):
        manifest = json.loads((ROOT / "SourceArt/asset_manifest.json").read_text(encoding="utf-8"))
        planner, errors = import_assets.Planner(ROOT), []
        try:
            planner.run()
        except import_assets.PlanError as error:
            errors = [line for line in str(error).split("\n") if "still a Git LFS pointer" not in line]     # GitHub checks out without LFS content
        self.assertEqual([], errors)
        self.assertEqual(len(planner.plan["meshes"]), sum(name.startswith(("SM_", "SK_")) for name in manifest))


class CheckMeshTest(unittest.TestCase):
    expect = {"min_cm": [-50, -150, 0], "size_cm": [100, 200, 300], "triangles": [1000, 400], "hulls": 1, "bones": 3, "materials": ["MI_Wood"]}

    def problems(self, **changes):
        return import_assets.check_mesh(self.expect, dict(self.expect, **changes))

    def test_equal(self):
        self.assertEqual(self.problems(triangles=[995, None], hulls=None, bones=None), [])

    def test_differences(self):
        for changes, expected in (({"size_cm": [10000, 20000, 30000]}, "size along X is 10000.0 cm instead of 100.0 cm"), ({"min_cm": [-50, -50, 0]}, "lower edge along Y"),
                                  ({"triangles": [1000]}, "1 LODs instead of 2"), ({"triangles": [1000, 1000]}, "LOD 1 has 1000 triangles"), ({"hulls": 0}, "0 collision hulls instead of 1"),
                                  ({"bones": 4}, "4 bones instead of 3"), ({"materials": ["(empty)"]}, "materials are (empty)"),
                                  ({"scaled_bones": [("root", 100.0), ("hand", 100.0)]}, "2 bones are scaled, the first is root with 100.000 instead of 1")):
            self.assertIn(expected, "\n".join(self.problems(**changes)), changes)


class UnrealHalfTest(SourceTree):
    """Runs the Unreal half against a stand-in: it uses documented names and wires what the plan says. Not proof that it works in the engine."""

    def run_import(self, engine=None, **changed):
        plan = self.plan()
        measured = {item["path"]: dict(item["expect"], **changed) for item in plan["meshes"]}
        if engine is None:
            engine = fake_unreal.FakeUnreal()
            if any(item.get("kind") == "flag" for item in plan["materials"]):
                engine.add("Material", people_assets.VIEW)          # the parameters of the view, which build_rooms.py makes
        engine.measure = measured.get
        with mock.patch.object(import_assets, "unreal", engine), mock.patch.object(people_assets, "unreal", engine):
            import_assets.Importer(plan).run()
        return plan, engine

    def test_creates_everything_in_the_plan(self):
        plan, engine = self.run_import()
        expected = {plan["parent"]["path"], "/Game/Hata/Characters/LS_People"} | {item["path"] for kind in ("textures", "materials", "sounds", "meshes") for item in plan[kind]}
        self.assertEqual(set(engine.assets), expected)
        self.assertEqual(list(engine.maps), ["/Game/Hata/Layouts/L_Hut"])
        kind, location, rotation = engine.maps["/Game/Hata/Layouts/L_Hut"][0]
        self.assertEqual((kind, location.x, location.y, location.z, rotation.yaw), ("StaticMeshActor", 100, -200, 300, -90))
        self.assertTrue(engine.assets["/Game/Hata/Audio/S_Wind_01"].values["looping"])
        self.assertEqual({"D": True, "N": False, "ORM": False}, {s: engine.assets["/Game/Hata/Textures/T_Wood_" + s].values["srgb"] for s in ("D", "N", "ORM")})

    def dress(self):
        """Gives the hero one material of every kind that people_assets.py knows."""
        for kind in people_assets.KINDS:
            self.materials["materials"]["MI_" + kind.title()] = dict(copy.deepcopy(WOOD), kind=kind, **({"detail": "Wood"} if "DetailN" in people_assets.KINDS[kind]["slots"] else {}))
        self.manifest["SK_Hero"]["materials"] = ["MI_" + kind.title() for kind in people_assets.KINDS]

    def test_people_get_parents_of_their_own(self):
        self.dress()
        plan, engine = self.run_import()
        for kind, spec in people_assets.KINDS.items():
            instance = engine.assets["/Game/Hata/Materials/MI_" + kind.title()]
            self.assertEqual(set(spec["scalars"]), set(instance.values["scalars"]), kind)
            self.assertIn(spec["parent"], engine.assets)
            for name, (_, code, inputs) in spec["nodes"].items():
                for key in inputs:
                    if key != "Unused":
                        self.assertRegex(code, r"\b%s\b" % key, "%s.%s" % (kind, name))
        self.assertTrue(engine.assets["/Game/Hata/Textures/T_Wood_D"].values["do_scale_mips_for_alpha_coverage"])
        before = dict(engine.assets)
        self.run_import(engine)
        self.assertEqual(before, engine.assets)

    def test_a_body_is_cheap_to_draw_and_keeps_its_levels(self):
        self.dress()
        _, engine = self.run_import()
        hero = engine.assets["/Game/Hata/Characters/SK_Hero"]
        slots = [slot.values["material_interface"].get_name() for slot in hero.values["materials"]]
        self.assertEqual({(lod, slots.index(name)) for lod in (0, 1) for name in ("MI_Eye", "MI_Lash")}, set(hero.values["shadows"]))
        self.assertTrue(hero.values["nanite_settings"].values["enabled"])
        groups = hero.values["lod_settings"].values["lod_groups"]
        self.assertEqual([limit for limit, _ in people_assets.MESH["levels"]["LS_People"]], [g.values["screen_size"].default for g in groups])
        self.assertEqual({1.0}, {g.values["reduction_settings"].values["num_of_triangles_percentage"] for g in groups})

    def test_what_people_carry_is_cheap_to_draw_too(self):
        _, engine = self.run_import()
        self.assertNotIn("nanite_settings", engine.assets["/Game/Hata/Props/SM_Crate"].values)
        with mock.patch.dict(people_assets.HELD, meshes=("SM_Crate",)):
            engine.imported.clear()
            self.run_import(engine)
        self.assertEqual(["SM_Crate.fbx"], engine.imported)
        self.assertTrue(engine.assets["/Game/Hata/Props/SM_Crate"].values["nanite_settings"].values["enabled"])
        for name in people_assets.HELD["meshes"]:
            self.assertTrue((ROOT / "SourceArt/fbx" / (name + ".fbx")).is_file(), name)

    def test_the_ward_glows_on_everything_a_body_wears(self):
        for kind, spec in people_assets.KINDS.items():
            wanted = None if kind in ("hair", "lash", "flag") else "Lead" if kind == "edge" else "Ward"        # on cards the glow would fill the gaps, and nobody wears a flag
            self.assertEqual(wanted, spec["outputs"].get("EmissiveColor"), kind)
        for name in people_assets.WARD_INPUTS:
            self.assertRegex(people_assets.WARD, r"\b%s\b" % name)
        self.assertGreaterEqual(people_assets.LEAD_AT, 12)              # 0-3 are the ward, 4-11 the face and the head

    def test_lids_and_lips_move_everything_that_sits_on_them(self):
        for kind, spec in people_assets.KINDS.items():
            wanted = "Face" if kind in ("skin", "lash", "hair") else "World:Wind" if kind == "flag" else None
            self.assertEqual(wanted, spec["outputs"].get("WorldPositionOffset"), kind)
        for name in people_assets.FACE_INPUTS:
            self.assertRegex(people_assets.FACE, r"\b%s\b" % name)
        driver = (ROOT / "Source/Hatanashi/Private/HataFighterVisual.cpp").read_text(encoding="utf-8")
        for number in ("4", "8"):                       # the places that the materials read, see face() in people_assets.py
            self.assertIn("SetCustomPrimitiveDataVector4(%s," % number, driver)

    def test_the_flag_is_the_same_sieve_as_a_room(self):
        """A cloth of the rooms and one of the people open for the same two places by the same formula."""
        rooms = (ROOT / "Tools/Editor/build_rooms.py").read_text(encoding="utf-8")
        code = rooms.split("def sieve(", 1)[1].split('return g.custom("""', 1)[1].split('""", 1, Cut=cut', 1)[0]
        self.assertEqual(people_assets.SIEVE + people_assets.SIEVE_GRAIN, code)
        cut = people_assets.KINDS["flag"]["nodes"]["Cut"][1]
        self.assertTrue(cut.endswith(people_assets.SIEVE_GRAIN) and people_assets.SIEVE in cut)
        self.assertEqual(4, len(people_assets.KINDS["flag"]["vectors"]["Seen"]))
        self.assertEqual(0, people_assets.KINDS["flag"]["vectors"]["Seen"][3])                 # nobody but the game names a third place
        game = "".join((ROOT / "Source/Hatanashi/Private" / name).read_text(encoding="utf-8") for name in ("HataFxCloth.cpp", "HataFxRed.cpp"))
        for name in ("Full", "Free", "Seen", "Sway"):
            self.assertTrue('TEXT("%s")' % name in game, name)

    def test_the_hole_that_is_counted_is_the_hole_that_is_seen(self):
        """The shape of a man in the material and in HataFx::Opens, which -HataClothCount and the tests go by."""
        counted = (ROOT / "Source/Hatanashi/Private/HataFxCloth.cpp").read_text(encoding="utf-8").split("float HataFx::Opens(", 1)[1].split("\n}\n", 1)[0]
        for material, engine in (("smoothstep(1.38, 1.0,", "SmoothStep(1.0, 1.38,"), ("Aside / 38", "/ 38.0"), ("76 : 118", "76.0 : 118.0"), ("0.25, 1)", "0.25, 1.0)"),
                                 ("Far + 14, Far - 8", "Far - 8.0, Far + 14.0"), ("Far - 40, Far - 80", "Far - 80.0, Far - 40.0"), ("150, 70", "70.0, 150.0")):
            self.assertIn(material, people_assets.SIEVE_MORE)
            self.assertIn(engine, counted)

    def test_only_a_cloth_with_two_arms_is_barred(self):
        kind = people_assets.KINDS["flag"]
        self.assertEqual(0, kind["scalars"]["Barred"])
        shared = {"dirt_colour": [0.0, 0.0, 0.0]}
        for name, barred in (("MI_ClothBanner", 0.0), ("MI_ClothBannerBlack", 1.0), ("MI_InkBanner", 1.0)):
            item = {"path": "/Game/Hata/Materials/" + name, "textures": {}, "scalars": {}, "vectors": {}, "two_sided": True}
            self.assertEqual(barred, people_assets.adapt(item, {"kind": "flag"}, shared)["scalars"]["Barred"], name)
        used = (ROOT / "SourceArt/scripts/assets_keep.py").read_text(encoding="utf-8")
        for name in kind["barred"]:
            self.assertIn('"%s"' % name[3:], used)

    def test_only_what_changed_is_made_again(self):
        _, engine = self.run_import()
        everything, before = sorted(engine.imported), dict(engine.assets)
        self.assertEqual(8, len(everything))
        engine.imported.clear()
        engine.maps.clear()
        self.run_import(engine)
        self.assertEqual(([], before, {}), (engine.imported, engine.assets, engine.maps))
        self.put("SourceArt/textures/T_Wood_D.jpg", b"another picture")
        self.put("SourceArt/fbx/SM_Crate.fbx", b"another crate")
        self.materials["materials"]["MI_Wood"]["roughness_scale"] = 0.3
        self.layouts["layouts"]["Hut"][0][4] = 45
        self.run_import(engine)
        self.assertEqual(-45, engine.maps["/Game/Hata/Layouts/L_Hut"][0][2].yaw)
        self.assertEqual(["SM_Crate.fbx", "T_Wood_D.jpg"], sorted(engine.imported))
        self.assertEqual(0.3, engine.assets["/Game/Hata/Materials/MI_Wood"].values["scalars"]["RoughnessScale"])

    def test_a_failed_import_never_passes_for_the_asset_from_last_time(self):
        for name in ("textures/T_Wood_D.jpg", "fbx/SM_Crate.fbx"):
            _, engine = self.run_import()
            source = self.put("SourceArt/" + name, b"changed, but Unreal cannot read it")
            engine.broken.add(source.name)
            with self.assertRaisesRegex(RuntimeError, source.name + " was not imported"):
                self.run_import(engine)

    def test_what_did_not_match_is_tried_again(self):
        engine = fake_unreal.FakeUnreal()
        with self.assertRaises(RuntimeError):
            self.run_import(engine, hulls=0)
        engine.imported.clear()
        self.run_import(engine)
        self.assertIn("SM_Crate.fbx", engine.imported)

    def test_hulls_are_found_whatever_the_lod_group_is_called(self):
        self.assertEqual(["SM_Crate", "SM_Crate", "SM_Crate_LOD1"], [import_assets.plain_name(n) for n in ("SM_Crate_LODGroup", "SM_Crate", "SM_Crate_LOD1")])
        with mock.patch.object(import_assets, "plain_name", lambda name: name), self.assertRaisesRegex(RuntimeError, "SM_Crate: 0 collision hulls instead of 1"):
            self.run_import()

    def test_assets_remember_no_pipeline_that_ends_with_the_script(self):
        _, engine = self.run_import()
        self.assertTrue(engine.python_pipelines)
        for path in ("/Game/Hata/Props/SM_Crate", "/Game/Hata/Characters/SK_Hero"):
            self.assertEqual(["/Engine/Transient.InterchangeGenericAssetsPipeline"], engine.assets[path].values["asset_import_data"].values["pipelines"])

    def test_characters_share_the_skeleton_of_the_player(self):
        self.manifest["SK_A"] = dict(HERO, content_path="/Game/Hata/Characters/SK_A")
        self.manifest["SK_Sakichi_A"] = dict(HERO, content_path="/Game/Hata/Characters/SK_Sakichi_A")
        for name in ("SK_A", "SK_Sakichi_A"):
            self.put("SourceArt/fbx/%s.fbx" % name)
        with self.assertRaisesRegex(RuntimeError, "SK_A: uses .* instead of the shared skeleton"):      # the stand-in gives every mesh a new skeleton
            self.run_import()

    def test_differences_fail_the_import(self):
        with self.assertRaisesRegex(RuntimeError, "SM_Crate: 0 collision hulls instead of 1"):
            self.run_import(hulls=0)
        with self.assertRaisesRegex(RuntimeError, "SK_Hero: 1 bones are scaled, the first is bone_0 with 100.000"):
            self.run_import(scaled_bones=[("bone_0", 100.0)])

    def test_boot_map_script_uses_documented_names(self):
        engine = fake_unreal.FakeUnreal()
        with mock.patch.dict(sys.modules, unreal=engine):
            runpy.run_path(str(ROOT / "Tools/Editor/create_boot_map.py"))
        self.assertEqual(engine.logs[-1], "HATA_BOOT_MAP SAVED /Game/Hata/Maps/L_Boot")

    def test_the_stand_in_refuses_unknown_names(self):
        engine = fake_unreal.FakeUnreal()
        with self.assertRaises(AttributeError):
            engine.NoSuchClass
        with self.assertRaises(AttributeError):
            engine.StaticMesh().no_such_member


if __name__ == "__main__":
    unittest.main()
