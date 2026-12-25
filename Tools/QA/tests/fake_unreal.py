"""A stand-in for Unreal's Python module, for running the scripts in Tools/Editor without the engine.

It accepts only the names in unreal_5_8_names.json, which were found on Epic's Python API pages for 5.8. A test that passes
with it shows that a script runs through and uses documented names. It does not show what the real calls do.
A script that needs a new name: look it up under https://dev.epicgames.com/documentation/en-us/unreal-engine/python-api/
with application_version=5.8, then add it to the list.
"""
import json
from pathlib import Path

NAMES = json.loads(Path(__file__).with_name("unreal_5_8_names.json").read_text(encoding="utf-8"))["classes"]
# Members that every object has. They come from the base class and are not repeated on the pages.
OBJECT = {"get_editor_property", "set_editor_property", "get_name", "get_path_name"}


class Struct:
    def __init__(self, fields, values, named):
        self.__dict__.update(dict.fromkeys(fields, 0.0), **dict(zip(fields, values), **named))


STRUCTS = {"Vector": ("x", "y", "z"), "Vector4": ("x", "y", "z", "w"), "LinearColor": ("r", "g", "b", "a"), "Rotator": ("roll", "pitch", "yaw"), "PerPlatformFloat": ("default",)}


class Thing:
    """An instance of any class. Behaviour comes from FakeUnreal methods called <Class>_<member>."""

    def __init__(self, module, kind, **values):
        self.__dict__.update(module=module, kind=kind, values=values)

    def get_editor_property(self, name):
        self.module.need(self.kind, name)
        if name not in self.values:
            self.values[name] = Thing(self.module, NAMES[self.kind][name]) if NAMES[self.kind][name] else None
        return self.values[name]

    def set_editor_property(self, name, value):
        self.module.need(self.kind, name)
        if self.kind == "Texture2D" and name == "srgb" and str(self.values["compression_settings"]).endswith("TC_NORMALMAP"):
            value = False                        # as in 5.8.4, without any message
        self.values[name] = value

    def get_name(self):
        return self.values.get("asset_path", self.kind).rsplit("/", 1)[-1]

    def get_path_name(self):
        return self.values.get("asset_path", "/Engine/Transient." + self.kind)

    def __getattr__(self, name):
        self.module.need(self.kind, name)
        if NAMES[self.kind][name]:
            return self.get_editor_property(name)
        behaviour = getattr(FakeUnreal, "%s_%s" % (self.kind, name), None)
        return (lambda *a, **k: behaviour(self.module, self, *a, **k)) if behaviour else (lambda *a, **k: True)


class Class:
    def __init__(self, module, kind):
        self.module, self.kind = module, kind

    def __call__(self, *values, **named):
        return Struct(STRUCTS[self.kind], values, named) if self.kind in STRUCTS else Thing(self.module, self.kind)

    def __getattr__(self, name):
        if name.isupper():
            self.module.need(self.kind, name)
            return "%s.%s" % (self.kind, name)
        return getattr(Thing(self.module, self.kind), name)


class FakeUnreal:
    def __init__(self, measure=None):
        """measure(path) returns what an imported mesh looks like, with the keys of import_assets.check_mesh."""
        self.assets, self.logs, self.actors, self.maps, self.links, self.measure = {}, [], [], {}, [], measure
        self.python_pipelines = {}
        self.worlds, self.stuck = {}, set()      # saved maps; those loaded like any other asset, which cannot be replaced
        self.imported, self.broken = [], set()   # names of imported files; names of files whose import fails without a message

    def __getattr__(self, name):
        if name not in NAMES:
            raise AttributeError("unreal.%s is not in unreal_5_8_names.json" % name)
        return Class(self, name)

    def need(self, kind, name):
        if name not in NAMES[kind] and name not in OBJECT:
            raise AttributeError("%s.%s is not in unreal_5_8_names.json" % (kind, name))

    # Functions of the module itself
    def log(self, text):
        self.logs.append(text)

    log_error = log

    def load_asset(self, path):
        return Thing(self, "StaticMesh", asset_path=path)

    def get_editor_subsystem(self, wanted):
        return Thing(self, wanted.kind)

    def uclass(self):
        return lambda new_class: new_class

    def ufunction(self, override):
        return lambda function: function

    @property
    def InterchangePythonPipelineBase(self):
        module = self

        class Base:
            def __init__(self):
                module.python_pipelines[self.get_path_name()] = self

            def get_path_name(self):
                return "/Engine/Transient." + type(self).__name__
        return Base

    # Assets
    def add(self, kind, path, **values):
        self.assets[path] = Thing(self, kind, asset_path=path, **values)
        return self.assets[path]

    def EditorAssetLibrary_does_asset_exist(self, _, path):
        return path in self.assets or path in self.worlds

    def EditorAssetLibrary_load_asset(self, _, path):
        if path in self.worlds:
            self.stuck.add(path)
            return self.worlds[path]
        return self.assets[path]

    def EditorAssetLibrary_delete_asset(self, _, path):
        return self.assets.pop(path, None) is not None

    def EditorAssetLibrary_get_metadata_tag(self, _, asset, tag):
        return asset.__dict__.get("tags", {}).get(tag, "")

    def EditorAssetLibrary_set_metadata_tag(self, _, asset, tag, value):
        asset.__dict__.setdefault("tags", {})[tag] = value

    def AssetToolsHelpers_get_asset_tools(self, _):
        return Thing(self, "AssetTools")

    def AssetTools_create_asset(self, _, name, folder, asset_class, factory):
        return self.add(asset_class.kind, folder + "/" + name)

    def AssetTools_import_asset_tasks(self, _, tasks):
        for task in tasks:
            source = Path(task.values["filename"])
            path = task.values["destination_path"] + "/" + source.stem
            if source.name in self.broken:
                continue
            self.imported.append(source.name)
            task.values["imported_object_paths"] = [path]
            if source.suffix == ".wav":
                self.add("SoundWave", path)
            else:                                # the worst case: Unreal took the picture for a normal map
                self.add("Texture2D", path, compression_settings="TextureCompressionSettings.TC_NORMALMAP", srgb=False)

    # Materials
    def MaterialEditingLibrary_create_material_expression(self, _, material, expression, x, y):
        return Thing(self, expression.kind)

    def MaterialEditingLibrary_connect_material_expressions(self, _, source, output, target, name):
        self.links.append((source, output, target, name))
        return target.kind != "MaterialExpressionCustom" or name in [i.values["input_name"] for i in target.values["inputs"]]

    def MaterialEditingLibrary_recompile_material(self, _, material):
        return []

    def MaterialEditingLibrary_set_material_instance_scalar_parameter_value(self, _, instance, name, value):
        instance.values.setdefault("scalars", {})[name] = value

    def MaterialEditingLibrary_get_material_instance_scalar_parameter_value(self, _, instance, name):
        return instance.values["scalars"][name]

    # Meshes
    def InterchangeManager_get_interchange_manager_scripted(self, _):
        return Thing(self, "InterchangeManager")

    def InterchangeManager_create_source_data(self, _, path):
        return path

    def SoftObjectPath(self, path):
        return path

    def InterchangeManager_import_asset(self, _, folder, source, parameters):
        name = Path(source).stem
        if Path(source).name in self.broken:
            return None
        self.imported.append(Path(source).name)
        found = self.measure(folder + "/" + name)
        # Like 5.8.4: hulls called UCX_<name>_NN are only recognised when the LOD group is called <name>.
        group = Thing(self, "InterchangeSceneNode", label=name + "_LODGroup")
        for path in parameters.values["override_pipelines"]:
            if path in self.python_pipelines:
                self.python_pipelines[path].scripted_execute_pipeline(Thing(self, "InterchangeBaseNodeContainer", node=group), [source], folder)
        if group.values["label"] != name and found["hulls"]:
            found = dict(found, hulls=0)
        slots = [Thing(self, "StaticMaterial", material_interface=self.assets["/Game/Hata/Materials/" + m]) for m in found["materials"]]
        record = Thing(self, "InterchangeAssetImportData", pipelines=list(parameters.values["override_pipelines"]))
        body = Thing(self, "BodySetup", agg_geom=Thing(self, "KAggregateGeom", convex_elems=[None] * (found["hulls"] or 0)))
        self.add("SkeletalMesh" if name.startswith("SK_") else "StaticMesh", folder + "/" + name, found=found, asset_import_data=record, body_setup=body, static_materials=slots, materials=slots)
        return [folder + "/" + name]

    def InterchangeAssetImportData_set_pipelines(self, record, pipelines):
        record.values["pipelines"] = [pipeline.get_path_name() for pipeline in pipelines]

    def InterchangeBaseNodeContainer_get_nodes(self, container, wanted):
        return ["group"] if wanted.kind == "InterchangeSceneNode" else []

    def InterchangeBaseNodeContainer_get_node(self, container, uid):
        return container.values["node"]

    def InterchangeSceneNode_get_display_label(self, node):
        return node.values["label"]

    def InterchangeSceneNode_set_display_label(self, node, label):
        node.values["label"] = label
        return True

    def StaticMesh_get_bounding_box(self, mesh):
        found = mesh.values["found"]
        high = [low + size for low, size in zip(found["min_cm"], found["size_cm"])]
        return Thing(self, "Box", min=self.Vector(*found["min_cm"]), max=self.Vector(*high))

    def StaticMesh_get_num_lods(self, mesh):
        return len(mesh.values["found"]["triangles"])

    def StaticMesh_get_num_triangles(self, mesh, lod):
        return mesh.values["found"]["triangles"][lod]

    def SkeletalMesh_get_imported_bounds(self, mesh):
        found = mesh.values["found"]
        half = [size / 2 for size in found["size_cm"]]
        return Thing(self, "BoxSphereBounds", box_extent=self.Vector(*half), origin=self.Vector(*[low + h for low, h in zip(found["min_cm"], half)]))

    def SkeletalMeshEditorSubsystem_get_lod_count(self, _, mesh):
        return len(mesh.values["found"]["triangles"])

    def SkeletalMeshEditorSubsystem_get_num_sections(self, _, mesh, lod):
        return len(mesh.values["materials"])

    def SkeletalMeshEditorSubsystem_get_num_verts(self, _, mesh, lod):
        return mesh.values["found"]["triangles"][lod]

    def SkeletalMeshEditorSubsystem_get_lod_material_slot(self, _, mesh, lod, section):
        return section

    def SkeletalMeshEditorSubsystem_set_section_cast_shadow(self, _, mesh, lod, section, cast):
        mesh.values.setdefault("shadows", {})[lod, section] = cast
        return True

    def SkeletonModifier_set_skeletal_mesh(self, reader, mesh):
        reader.values["mesh"] = mesh
        return True

    def SkeletonModifier_get_all_bone_names(self, reader):
        return ["bone_%d" % i for i in range(reader.values["mesh"].values["found"]["bones"])]

    def SkeletonModifier_get_bone_transform(self, reader, name, global_):
        scale = dict(reader.values["mesh"].values["found"].get("scaled_bones", [])).get(name, 1.0)
        return Thing(self, "Transform", scale3d=self.Vector(scale, scale, scale))

    # Levels
    def EditorLoadingAndSavingUtils_new_blank_map(self, _, save_existing):
        self.actors = []
        return Thing(self, "World")

    def EditorLoadingAndSavingUtils_load_map(self, _, path):
        return self.worlds[path]

    def EditorLoadingAndSavingUtils_save_map(self, _, world, path):
        if path in self.stuck:
            return False
        self.maps[path], self.worlds[path] = self.actors, world
        return True

    def EditorActorSubsystem_spawn_actor_from_class(self, _, actor_class, location, rotation):
        self.actors.append((actor_class.kind, location, rotation))
        return Thing(self, actor_class.kind)
