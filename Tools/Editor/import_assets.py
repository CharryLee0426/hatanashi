"""Imports SourceArt/ and SourceAudio/ into Content/Hata, named and sorted as Docs/ARCHITECTURE.md section 3 asks.

  python3 Tools/Editor/import_assets.py
      checks the source files and prints the plan; needs no engine and changes nothing
  UnrealEditor-Cmd <full path>/Hatanashi.uproject -run=pythonscript -script=<full path>/Tools/Editor/import_assets.py -unattended
      does the import; it can be repeated, and leaves alone what was made from the same source. Only the line "HATA_IMPORT PASS" means success.
      After a change of the parent material run Tools/Editor/build_rooms.py again, because its own instances lose their parent.

Status: Tools/QA/tests/test_import_assets.py covers the planning half and runs the Unreal half against a stand-in. The Unreal
half ran for real on 2026-12-21 with 5.8.4 on macOS; what came of it is in Docs/QA.md. It has never run on Windows, and nobody
has judged the look of the materials in the engine.
"""
import hashlib
import json
import re
import sys
from pathlib import Path

try:
    import unreal
except ImportError:
    unreal = None
sys.path.insert(0, str(Path(__file__).resolve().parent))
import people_assets  # noqa: E402

CONTENT = "/Game/Hata/"
PLAYER_MESH = "SK_Sakichi_A"
IMPORT_VERSION = 1                               # raise it after a change to mesh_pipeline(), so that every mesh is imported again
SOURCE_TAG = "HataSource"                       # on every imported asset: what it was made from. import_fx.py uses the same tag for sounds.
IMAGE_SUFFIXES = (".jpg", ".png", ".tga")
SOUND_SUFFIXES = (".wav", ".ogg", ".flac")


class PlanError(Exception):
    """Holds every problem that was found, one per line."""


# --- Planning half: plain Python, no engine ---------------------------------------------------------------------------

def is_number(value):
    return isinstance(value, (int, float)) and not isinstance(value, bool)


def numbers(count):
    return lambda value: isinstance(value, list) and len(value) == count and all(map(is_number, value))


def is_text(value):
    return isinstance(value, str) and bool(value)


def text_list(value):
    return isinstance(value, list) and bool(value) and all(map(is_text, value))


# Field: (check, what it must be, required). A field that is not listed is counted and reported, but never an error.
ASSET = {
    "content_path": (is_text, "a content path", True),
    "materials": (text_list, "a list of material names", True),
    "triangles": (lambda v: isinstance(v, list) and bool(v) and all(map(is_number, v)), "one number per LOD", True),
    "size_m": (numbers(3), "three numbers", True),
    "min_m": (numbers(3), "three numbers", True),
    "collision_hulls": (is_number, "a number", True),
    "bones": (is_number, "a number", False),
}
MATERIALS = {
    "parent": (is_text, "a material name", True),
    "dirt_colour": (numbers(3), "three numbers", True),
    "moss_colour": (numbers(3), "three numbers", True),
    "normal_format": (lambda v: v in ("DirectX", "OpenGL"), "DirectX or OpenGL", True),
    "materials": (lambda v: isinstance(v, dict) and bool(v), "an object with at least one material", True),
}
MATERIAL = {
    "textures": (lambda v: isinstance(v, dict) and all(map(is_text, v.values())), "an object of texture names", True),
    "tint": (numbers(3), "three numbers", True),
    "roughness_scale": (is_number, "a number", True),
    "normal_strength": (is_number, "a number", True),
    "tone_variation": (is_number, "a number", True),
    "two_sided": (lambda v: isinstance(v, bool), "true or false", False),
    "alpha": (lambda v: isinstance(v, bool), "true or false", False),
    "metallic": (is_number, "a number", False),
    "worn": (numbers(3), "three numbers", False),
    "translucent": (is_number, "a number", False),
    "subsurface": (is_number, "a number", False),
    "anisotropic": (is_number, "a number", False),
    "emission": (numbers(4), "four numbers", False),
    "clear": (lambda v: isinstance(v, bool), "true or false", False),
    # The next four are for people, see people_assets.py.
    "kind": (lambda v: v in people_assets.KINDS, "one of " + ", ".join(people_assets.KINDS), False),
    "detail": (is_text, "a texture name without T_ and suffix", False),
    "detail_tiling": (is_number, "a number", False),
    "scatter": (is_number, "a number", False),
}
LAYOUTS = {"layouts": (lambda v: isinstance(v, dict), "an object of layouts", True)}
AUDIO = {"cues": (lambda v: isinstance(v, dict), "an object of cues", True)}
CUE = {"count": (lambda v: is_number(v) and v >= 1, "a number of at least 1", True), "loop": (lambda v: isinstance(v, bool), "true or false", False)}

# Slot of a texture: (compression, sampler type, sRGB, texture group). The names are Unreal enum members.
SLOTS = {"D": ("TC_DEFAULT", "SAMPLERTYPE_COLOR", True, "TEXTUREGROUP_WORLD"), "N": ("TC_NORMALMAP", "SAMPLERTYPE_NORMAL", False, "TEXTUREGROUP_WORLD_NORMAL_MAP"),
         "ORM": ("TC_MASKS", "SAMPLERTYPE_MASKS", False, "TEXTUREGROUP_WORLD")}

# The parent material M_HataSurface. It follows setup() in SourceArt/scripts/hata_materials.py, with two known gaps: the
# procedural grain that breaks up dirt and chips is left out, and "subsurface" only picks the shading model.
SCALARS = {"RoughnessScale": 1.0, "NormalStrength": 1.0, "ToneVariation": 0.0, "Metallic": -1.0, "WornAmount": 0.0, "Translucency": 0.0,
           "Anisotropy": 0.0, "EmissionPower": 0.0, "HasColourMap": 1.0, "HasSurfaceMap": 1.0, "Opacity": 1.0}
VECTORS = {"Tint": (1.0, 1.0, 1.0), "WornColour": (0.0, 0.0, 0.0), "EmissionColour": (0.0, 0.0, 0.0), "DirtColour": None, "MossColour": None}
# Name: (HLSL, {input: source}). A source is a texture slot, a parameter, "Mask" (the vertex colour) or another node, and
# may end in ".R", ".G", ".B" or ".A" for one channel. Every node returns three values.
NODES = {
    "Surface": ("""float3 Orm = lerp(float3(1, 1, 0), Packed, HasSurfaceMap);
return float3(Orm.r, saturate(Orm.g * RoughnessScale), Metallic < 0 ? Orm.b : Metallic);""",
                {"Packed": "ORM", "HasSurfaceMap": "HasSurfaceMap", "RoughnessScale": "RoughnessScale", "Metallic": "Metallic"}),
    "Colour": ("""float3 Clean = lerp(float3(1, 1, 1), Texel, HasColourMap) * Tint * lerp(1, 2 * Mask.b, ToneVariation);
float Dirt = Mask.r * HasSurfaceMap;
float Splash = saturate(Dirt * 2.2 - 0.62) * min(Dirt * 6, 0.9);
float3 Soiled = lerp(lerp(Clean, DirtColour, Splash), MossColour, Mask.g * HasSurfaceMap * 0.85);
float3 Chipped = lerp(Clean, WornColour, saturate(Dirt * 7 - 4.2));
return lerp(Soiled, Chipped, WornAmount) * lerp(1, lerp(0.25, 1, Occlusion), 0.7);""",
               {"Texel": "D", "HasColourMap": "HasColourMap", "Tint": "Tint", "Mask": "Mask", "ToneVariation": "ToneVariation", "HasSurfaceMap": "HasSurfaceMap",
                "DirtColour": "DirtColour", "MossColour": "MossColour", "WornColour": "WornColour", "WornAmount": "WornAmount", "Occlusion": "Surface.R"}),
    "Bump": ("return normalize(float3(Texel.xy * NormalStrength, max(Texel.z, 0.001)));", {"Texel": "N", "NormalStrength": "NormalStrength"}),
    "Glow": ("return EmissionColour * EmissionPower * Rough * Rough;", {"EmissionColour": "EmissionColour", "EmissionPower": "EmissionPower", "Rough": "ORM.G"}),
    "Through": ("return Lit * Translucency;", {"Lit": "Colour", "Translucency": "Translucency"}),
}
OUTPUTS = {"MP_BASE_COLOR": "Colour", "MP_NORMAL": "Bump", "MP_AMBIENT_OCCLUSION": "Surface.R", "MP_ROUGHNESS": "Surface.G", "MP_METALLIC": "Surface.B",
           "MP_EMISSIVE_COLOR": "Glow", "MP_SUBSURFACE_COLOR": "Through", "MP_ANISOTROPY": "Anisotropy", "MP_OPACITY_MASK": "D.A", "MP_OPACITY": "Opacity"}


class Planner:
    def __init__(self, root):
        self.root, self.errors, self.notes, self.unused = Path(root), [], [], {}
        self.plan = {"parent": None, "textures": [], "materials": [], "sounds": [], "meshes": [], "layouts": [], "notes": self.notes}

    def load(self, name):
        try:
            data = json.loads((self.root / name).read_text(encoding="utf-8"))
        except OSError:
            self.errors.append("%s: missing" % name)
        except ValueError as error:
            self.errors.append("%s: %s" % (name, error))
        else:
            if isinstance(data, dict):
                return data
            self.errors.append("%s: must hold one JSON object" % name)
        return None

    def read(self, table, data, file, where=""):
        """Returns the listed fields when all required ones are present and well formed, otherwise None."""
        place = "%s: %s" % (file, where + ": " if where else "")
        if not isinstance(data, dict):
            self.errors.append(place + "must be an object")
            return None
        good, found = True, {}
        for field, (check, wanted, required) in table.items():
            if field not in data:
                if required:
                    self.errors.append("%srequired field '%s' is missing" % (place, field))
                    good = False
            elif not check(data[field]):
                self.errors.append("%sfield '%s' must be %s" % (place, field, wanted))
                good = False
            else:
                found[field] = data[field]
        for field in data:
            if field not in table:
                counts = self.unused.setdefault(file, {})
                counts[field] = counts.get(field, 0) + 1
        return found if good else None

    def source(self, path, needed_by):
        """Checks that a file is there and is not a Git LFS pointer."""
        name = path.relative_to(self.root).as_posix()
        if not path.is_file():
            self.errors.append("%s: missing, needed by %s" % (name, needed_by))
        else:
            with open(str(path), "rb") as handle:
                if handle.read(40).startswith(b"version https://git-lfs"):
                    self.errors.append("%s: still a Git LFS pointer; run: git lfs pull" % name)
        return path

    def plan_materials(self):
        file = "SourceArt/materials.json"
        data = self.load(file)
        shared = self.read(MATERIALS, data, file) if data is not None else None
        if shared is None:
            return
        textures, complete = {}, None
        for name, entry in sorted(shared["materials"].items()):
            if not name.startswith("MI_"):
                self.errors.append("%s: %s: a material instance must start with MI_" % (file, name))
            fields = self.read(MATERIAL, entry, file, name)
            if fields is None:
                continue
            slots = {}
            detail = [("Detail" + slot, "T_%s_%s" % (fields["detail"], slot)) for slot in ("N", "ORM")] if "detail" in fields else []
            for place, texture in sorted(fields["textures"].items()) + detail:
                slot = place.removeprefix("Detail")
                if slot not in SLOTS:
                    self.notes.append("%s: %s: texture slot '%s' is not used by the importer" % (file, name, slot))
                    continue
                if not re.fullmatch(r"T_\w+_" + slot, texture):
                    self.errors.append("%s: %s: texture %s must be named T_<name>_%s" % (file, name, texture, slot))
                    continue
                slots[place] = CONTENT + "Textures/" + texture
                if texture not in textures:
                    base = self.root / "SourceArt/textures" / texture
                    found = [base.with_name(texture + s) for s in IMAGE_SUFFIXES if base.with_name(texture + s).is_file()]
                    if len(found) > 1:
                        self.errors.append("SourceArt/textures/%s: exists as %s; keep one" % (texture, " and ".join(f.suffix for f in found)))
                    textures[texture] = {"path": slots[place], "slot": slot, "source": self.source(found[0] if found else base.with_name(texture + ".*"), name),
                                         "flip_green": slot == "N" and shared["normal_format"] == "OpenGL"}
                if slot == "D" and fields.get("kind") == "hair":
                    textures[texture]["coverage"] = 0.40        # otherwise hair grows thin with the distance
            if fields.get("alpha") and "D" not in slots:
                self.errors.append("%s: %s: alpha needs a D texture" % (file, name))
            if complete is None and all(slot in slots for slot in SLOTS):
                complete = {slot: slots[slot] for slot in SLOTS}
            emission = fields.get("emission", [0.0, 0.0, 0.0, 0.0])
            self.plan["materials"].append({
                "path": CONTENT + "Materials/" + name,
                "textures": slots,
                "scalars": {
                    "RoughnessScale": fields["roughness_scale"], "NormalStrength": fields["normal_strength"] if "N" in slots else 0.0,
                    "ToneVariation": fields["tone_variation"], "Metallic": fields.get("metallic", -1.0), "WornAmount": 1.0 if "worn" in fields else 0.0,
                    "Translucency": fields.get("translucent", 0.0), "Anisotropy": fields.get("anisotropic", 0.0), "EmissionPower": emission[3],
                    "HasColourMap": 1.0 if "D" in slots else 0.0, "HasSurfaceMap": 1.0 if "ORM" in slots else 0.0, "Opacity": 0.0 if fields.get("clear") else 1.0},
                # A clear shell adds its reflections and nothing else: no diffuse colour, and all of what lies behind it.
                "vectors": {"Tint": [0.0, 0.0, 0.0] if fields.get("clear") else fields["tint"], "WornColour": fields.get("worn", [0.0, 0.0, 0.0]), "EmissionColour": emission[:3]},
                "two_sided": fields.get("two_sided", False),
                "blend_mode": "BLEND_ALPHA_COMPOSITE" if fields.get("clear") else "BLEND_MASKED" if fields.get("alpha") else None,
                "shading_model": "MSM_SUBSURFACE_PROFILE" if "subsurface" in fields else "MSM_TWO_SIDED_FOLIAGE" if fields.get("translucent") else None})
            if "kind" in fields:
                people_assets.adapt(self.plan["materials"][-1], fields, shared)
            elif "subsurface" in fields:
                self.notes.append("%s: %s: 'subsurface' only picks the shading model; its distance needs a SubsurfaceProfile asset" % (file, name))
        if complete is None and not self.errors:
            self.errors.append("%s: no material has all of %s, which %s needs as defaults" % (file, ", ".join(SLOTS), shared["parent"]))
        if not shared["parent"].startswith("M_"):
            self.errors.append("%s: the parent %s must start with M_" % (file, shared["parent"]))
        self.plan["textures"] = [textures[name] for name in sorted(textures)]
        self.plan["parent"] = {"path": CONTENT + "Materials/" + shared["parent"], "textures": complete,
                               "vectors": dict(VECTORS, DirtColour=tuple(shared["dirt_colour"]), MossColour=tuple(shared["moss_colour"]))}

    def plan_meshes(self):
        file = "SourceArt/asset_manifest.json"
        known = {item["path"].rsplit("/", 1)[1]: item["path"] for item in self.plan["materials"]}
        for name, entry in sorted((self.load(file) or {}).items()):
            prefix = re.match(r"[A-Z]+_", name)
            if not prefix:
                self.unused.setdefault(file, {})[name] = 1           # a field about the whole file, not an asset
                continue
            if prefix.group() not in ("SM_", "SK_"):
                self.errors.append("%s: %s: the importer has no rule for %s assets yet" % (file, name, prefix.group()))
                continue
            fields = self.read(ASSET, entry, file, name)
            if fields is None:
                continue
            if not re.fullmatch(CONTENT + r"[A-Z]\w*/" + name, fields["content_path"]):
                self.errors.append("%s: %s: content_path must be %s<Category>/%s, not %s" % (file, name, CONTENT, name, fields["content_path"]))
            missing = [m for m in fields["materials"] if m not in known]
            if missing and self.plan["parent"]:
                self.errors.append("%s: %s: not in materials.json: %s" % (file, name, ", ".join(missing)))
            low, size = fields["min_m"], fields["size_m"]
            self.plan["meshes"].append({
                "path": fields["content_path"], "skeletal": prefix.group() == "SK_", "source": self.source(self.root / "SourceArt/fbx" / (name + ".fbx"), name),
                "expect": {
                    # Blender's Y axis points the other way in Unreal, so the smallest Y comes from the largest one.
                    "min_cm": [low[0] * 100, -(low[1] + size[1]) * 100, low[2] * 100], "size_cm": [s * 100 for s in size],
                    "triangles": fields["triangles"], "hulls": fields["collision_hulls"], "bones": fields.get("bones"), "materials": sorted(set(fields["materials"]))}})

    def plan_layouts(self):
        file = "SourceArt/layouts.json"
        data = self.load(file)
        table = self.read(LAYOUTS, data, file) if data is not None else None
        meshes = {item["path"].rsplit("/", 1)[1]: item["path"] for item in self.plan["meshes"] if not item["skeletal"]}
        for name, parts in sorted((table or {"layouts": {}})["layouts"].items()):
            actors = []
            if not re.fullmatch(r"[A-Z]\w*", name) or not isinstance(parts, list) or not parts:
                self.errors.append("%s: %s: needs a name that starts with a capital letter and a list of parts" % (file, name))
                continue
            for index, part in enumerate(parts):
                if not (isinstance(part, list) and len(part) >= 5 and is_text(part[0]) and all(map(is_number, part[1:5]))):
                    self.errors.append("%s: %s[%d]: must be [asset, x, y, z, yaw]" % (file, name, index))
                elif part[0] not in meshes:
                    self.errors.append("%s: %s[%d]: %s is not a static mesh of asset_manifest.json" % (file, name, index, part[0]))
                else:
                    if len(part) > 5:
                        self.notes.append("%s: %s[%d]: only the first five values are used" % (file, name, index))
                    x, y, z, yaw = part[1:5]
                    actors.append({"mesh": meshes[part[0]], "location_cm": (x * 100, -y * 100, z * 100), "yaw": -yaw, "label": "%s_%03d" % (part[0], index)})
            # Small levels that a chapter map can place as level instances; section 3 has no prefix for prefabs.
            self.plan["layouts"].append({"path": CONTENT + "Layouts/L_" + name, "actors": actors})

    def plan_sounds(self):
        folder, file = self.root / "SourceAudio", "SourceAudio/audio_events.json"
        files = {p.stem: p for p in sorted(folder.rglob("*")) if p.suffix.lower() in SOUND_SUFFIXES}
        if not folder.is_dir():
            self.notes.append("SourceAudio/ is not there yet, so no sound is imported")
            return
        looping, expected = set(), set()
        data = self.load(file)
        table = self.read(AUDIO, data, file) if data is not None else None
        for cue, entry in sorted((table or {"cues": {}})["cues"].items()):
            fields = self.read(CUE, entry, file, cue)
            for number in range(1, int(fields["count"]) + 1) if fields else ():
                name = "S_%s_%02d" % (cue, number)
                expected.add(name)
                if name not in files:
                    self.errors.append("SourceAudio/%s: missing, needed by cue %s" % (name, cue))
                if fields.get("loop"):
                    looping.add(name)
        for name, path in files.items():
            if not name.startswith("S_"):
                self.errors.append("%s: a sound must start with S_" % path.relative_to(self.root).as_posix())
            elif table and name not in expected:
                self.notes.append("%s: no cue uses it" % path.relative_to(self.root).as_posix())
            self.plan["sounds"].append({"path": CONTENT + "Audio/" + name, "source": self.source(path, "itself"), "loop": name in looping})

    def list_leftovers(self):
        used = {item["source"] for kind in ("textures", "meshes") for item in self.plan[kind]}
        for path in sorted((self.root / "SourceArt").glob("*/*")):
            if path.parent.name in ("fbx", "textures", "hdri") and path.is_file() and path not in used:
                self.notes.append("%s: not imported, nothing refers to it" % path.relative_to(self.root).as_posix())
        for file, fields in sorted(self.unused.items()):
            self.notes.append("%s: fields that the importer does not use: %s" % (file, ", ".join("%s (%d)" % item for item in sorted(fields.items()))))

    def run(self):
        self.plan_materials()
        self.plan_meshes()
        self.plan_layouts()
        self.plan_sounds()
        self.list_leftovers()
        paths = [item["path"].lower() for kind in ("textures", "materials", "sounds", "meshes", "layouts") for item in self.plan[kind]]
        self.errors += ["%s: two source files would create this asset" % path for path in sorted(set(paths)) if paths.count(path) > 1]
        if self.errors:
            raise PlanError("\n".join(self.errors))
        return self.plan


def make_plan(root):
    """Returns everything that has to be imported, in plain data, or raises PlanError with every problem at once."""
    return Planner(root).run()


def check_mesh(expect, measured):
    """Compares an imported mesh with the manifest. Both hold the same keys; a value that is None is not compared."""
    problems = []
    for axis, name in enumerate("XYZ"):
        slack = max(0.5, expect["size_cm"][axis] * 0.01)
        for key, what in (("size_cm", "size"), ("min_cm", "lower edge")):
            if abs(measured[key][axis] - expect[key][axis]) > slack:
                problems.append("%s along %s is %.1f cm instead of %.1f cm" % (what, name, measured[key][axis], expect[key][axis]))
    if len(measured["triangles"]) != len(expect["triangles"]):
        problems.append("%d LODs instead of %d" % (len(measured["triangles"]), len(expect["triangles"])))
    for lod, (found, wanted) in enumerate(zip(measured["triangles"], expect["triangles"])):
        if found is not None and abs(found - wanted) > wanted * 0.02:        # the importer may drop degenerate triangles
            problems.append("LOD %d has %d triangles instead of %d" % (lod, found, wanted))
    for key, what in (("hulls", "collision hulls"), ("bones", "bones")):
        if None not in (expect[key], measured[key]) and expect[key] != measured[key]:
            problems.append("%d %s instead of %d" % (measured[key], what, expect[key]))
    if measured["materials"] != expect["materials"]:
        problems.append("materials are %s instead of %s" % (", ".join(measured["materials"]) or "none", ", ".join(expect["materials"])))
    scaled = measured.get("scaled_bones")
    if scaled:                                   # one wrong parent scales every bone below it, so name only the first
        problems.append("%d bones are scaled, the first is %s with %.3f instead of 1" % ((len(scaled),) + scaled[0]))
    return problems


def digest(source, *settings):
    """Changes when the file or anything the importer does with it changes. Without settings it is the plain SHA-256 of the file."""
    found = hashlib.sha256(Path(source).read_bytes() if source else b"")
    if settings:
        found.update(json.dumps(settings, sort_keys=True, default=str).encode("utf-8"))
    return found.hexdigest()


def plain_name(node_name):
    suffix = "_LODGroup"
    return node_name[:-len(suffix)] if node_name.endswith(suffix) else node_name


def describe(plan):
    lines = ["%-10s %d" % (kind, len(plan[kind])) for kind in ("textures", "materials", "meshes", "sounds", "layouts")]
    for kind in ("textures", "materials", "meshes", "sounds", "layouts"):
        lines += ["  " + item["path"] for item in plan[kind]]
    return "\n".join(lines + ["note: " + note for note in plan["notes"]])


# --- Unreal half: run on macOS only, see the status above -------------------------------------------------------------

def name_repair():
    """Unreal looks for the mesh of a hull UCX_<name>_NN under the name of the LOD group, which our files call <name>_LODGroup.
    Without this step it bakes every hull into the visible mesh. It changes nothing once the files use the plain name."""
    @unreal.uclass()
    class HataNameRepair(unreal.InterchangePythonPipelineBase):
        @unreal.ufunction(override=True)
        def scripted_execute_pipeline(self, base_node_container, source_datas, content_base_path):
            for uid in base_node_container.get_nodes(unreal.InterchangeSceneNode):
                node = base_node_container.get_node(uid)
                node.set_display_label(plain_name(node.get_display_label()))
    return HataNameRepair()


class Importer:
    def __init__(self, plan):
        self.plan, self.problems = plan, []
        self.assets = unreal.EditorAssetLibrary
        self.tools = unreal.AssetToolsHelpers.get_asset_tools()
        self.graph = unreal.MaterialEditingLibrary

    def load(self, path):
        asset = self.assets.load_asset(path) if self.assets.does_asset_exist(path) else None
        if asset is None:
            raise RuntimeError("%s does not exist after its import" % path)
        return asset

    def create(self, path, asset_class, factory):
        """Reuses an existing asset, so that everything that points to it stays connected."""
        if self.assets.does_asset_exist(path):
            return self.assets.load_asset(path)
        folder, name = path.rsplit("/", 1)
        asset = self.tools.create_asset(name, folder, asset_class, factory)
        if asset is None:
            raise RuntimeError("could not create " + path)
        return asset

    def current(self, path, made_from):
        """The asset, if it was made from exactly this. Otherwise None, and it has to be made again."""
        asset = self.assets.load_asset(path) if self.assets.does_asset_exist(path) else None
        return asset if asset and self.assets.get_metadata_tag(asset, SOURCE_TAG) == made_from else None

    def mark(self, asset, made_from):
        """The last step of every import, so that one that was cut short is repeated."""
        self.assets.set_metadata_tag(asset, SOURCE_TAG, made_from)

    def import_file(self, item):
        """For textures and sounds. Interchange ignores destination_name, but the files already have the right names."""
        task = unreal.AssetImportTask()
        for name, value in (("filename", str(item["source"])), ("destination_path", item["path"].rsplit("/", 1)[0]), ("destination_name", item["path"].rsplit("/", 1)[1]),
                            ("automated", True), ("replace_existing", True), ("save", False)):
            task.set_editor_property(name, value)
        self.tools.import_asset_tasks([task])
        if not task.get_editor_property("imported_object_paths"):        # without this an older asset would pass for the new one
            raise RuntimeError("%s was not imported" % item["source"])
        return self.load(item["path"])

    def textures(self):
        for item in self.plan["textures"]:
            made_from = digest(item["source"], SLOTS[item["slot"]], item["flip_green"], *([item["coverage"]] if "coverage" in item else []))
            if self.current(item["path"], made_from):
                continue
            texture = self.import_file(item)
            # All of it is set by hand: Unreal guesses normal maps from the pixels and takes T_LinenIndigo_D for one.
            # The compression comes first, because a normal map silently refuses sRGB.
            compression, _, srgb, group = SLOTS[item["slot"]]
            wanted = (("compression_settings", getattr(unreal.TextureCompressionSettings, compression)), ("lod_group", getattr(unreal.TextureGroup, group)),
                      ("srgb", srgb), ("flip_green_channel", item["flip_green"]))
            for name, value in wanted:
                texture.set_editor_property(name, value)
            refused = ["%s: %s was not stored" % (item["path"], name) for name, value in wanted if texture.get_editor_property(name) != value]
            self.problems += refused
            if "coverage" in item:
                texture.set_editor_property("do_scale_mips_for_alpha_coverage", True)
                texture.set_editor_property("alpha_coverage_thresholds", unreal.Vector4(0.0, 0.0, 0.0, item["coverage"]))
            if not refused:
                self.mark(texture, made_from)

    def sounds(self):
        for item in self.plan["sounds"]:
            made_from = digest(item["source"])
            sound = self.current(item["path"], made_from)
            if sound is None:
                sound = self.import_file(item)
                self.mark(sound, made_from)
            if sound.get_editor_property("looping") != item["loop"]:
                sound.set_editor_property("looping", item["loop"])

    def parent_material(self):
        spec = self.plan["parent"]
        made_from = digest(None, spec, SLOTS, SCALARS, NODES, OUTPUTS, people_assets.WARD)
        material = self.current(spec["path"], made_from)
        if material:
            return material, made_from
        # Emptying a material that was loaded from disk stops 5.8.4 with an assertion (!IsRooted), so start with a new one.
        if self.assets.does_asset_exist(spec["path"]) and not self.assets.delete_asset(spec["path"]):
            raise RuntimeError("could not replace " + spec["path"])
        material = self.create(spec["path"], unreal.Material, unreal.MaterialFactoryNew())

        def add(expression_class, column, row, **properties):
            node = self.graph.create_material_expression(material, expression_class, -1200 + 400 * column, 160 * row)
            for name, value in properties.items():
                node.set_editor_property(name, value)
            return node

        nodes = {"Mask": add(unreal.MaterialExpressionVertexColor, 0, 0)}
        for row, (slot, (_, sampler, _, _)) in enumerate(SLOTS.items(), 1):
            nodes[slot] = add(unreal.MaterialExpressionTextureSampleParameter2D, 0, row, parameter_name=slot, texture=self.load(spec["textures"][slot]),
                              sampler_type=getattr(unreal.MaterialSamplerType, sampler))
        for row, (name, value) in enumerate(SCALARS.items(), 5):
            nodes[name] = add(unreal.MaterialExpressionScalarParameter, 0, row, parameter_name=name, default_value=value)
        for row, (name, value) in enumerate(spec["vectors"].items(), 16):
            nodes[name] = add(unreal.MaterialExpressionVectorParameter, 0, row, parameter_name=name, default_value=unreal.LinearColor(*value))

        def pick(source):
            """Returns (node, output name). A custom node has one output, so a channel of it needs a mask node."""
            name, _, channel = source.partition(".")
            if not channel or name not in NODES:
                return nodes[name], channel
            if source not in nodes:
                nodes[source] = add(unreal.MaterialExpressionComponentMask, 2, len(nodes) % 20, **{c: c == channel.lower() for c in "rgba"})
                self.connect(self.graph.connect_material_expressions(nodes[name], "", nodes[source], ""), source)
            return nodes[source], ""

        for row, (name, (code, inputs)) in enumerate(NODES.items()):
            declared = []
            for key in inputs:
                entry = unreal.CustomInput()
                entry.set_editor_property("input_name", key)
                declared.append(entry)
            nodes[name] = add(unreal.MaterialExpressionCustom, 1, 3 * row, code=code, description=name, output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT3, inputs=declared)
            for key, source in inputs.items():
                node, output = pick(source)
                self.connect(self.graph.connect_material_expressions(node, output, nodes[name], key), "%s.%s" % (name, key))
        for target, source in OUTPUTS.items():
            node, output = pick(source)
            if target == "MP_EMISSIVE_COLOR":       # weapons and hats glow with the one who carries them
                ward = people_assets.ward(self.graph, lambda expression_class, **properties: add(expression_class, 3, len(nodes) % 20, **properties), self.connect)
                both = add(unreal.MaterialExpressionAdd, 3, 2)
                for part, pin in (((node, output), "A"), ((ward, ""), "B")):
                    self.connect(self.graph.connect_material_expressions(*part, both, pin), target)
                node, output = both, ""
            self.connect(self.graph.connect_material_property(node, output, getattr(unreal.MaterialProperty, target)), target)
        for usage in ("MATUSAGE_SKELETAL_MESH", "MATUSAGE_NANITE"):
            self.graph.set_base_material_usage(material, getattr(unreal.MaterialUsage, usage))
        # Only read by the clear instances: without it a translucent surface gets no highlight.
        material.set_editor_property("translucency_lighting_mode", unreal.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)
        errors = self.graph.recompile_material(material)
        if errors:
            raise RuntimeError("%s does not compile: %s" % (spec["path"], "; ".join(map(str, errors))))
        self.mark(material, made_from)
        return material, made_from

    @staticmethod
    def connect(worked, what):
        if not worked:
            raise RuntimeError("could not connect %s in the parent material" % what)

    def materials(self):
        parents = {None: self.parent_material()}
        for item in self.plan["materials"]:
            kind = item.get("kind")
            if kind not in parents:             # the first instance of a kind lends its textures to the parent as defaults
                parents[kind] = people_assets.parent(self, kind, item["textures"], SLOTS, digest)
            parent, parent_made_from = parents[kind]
            made_from = digest(None, item, parent_made_from)
            if self.current(item["path"], made_from):
                continue
            instance = self.create(item["path"], unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
            self.graph.clear_all_material_instance_parameters(instance)
            self.graph.set_material_instance_parent(instance, parent)
            for name, value in item["scalars"].items():
                self.graph.set_material_instance_scalar_parameter_value(instance, name, value)
            for name, value in item["vectors"].items():
                self.graph.set_material_instance_vector_parameter_value(instance, name, unreal.LinearColor(*value))
            for name, path in item["textures"].items():
                self.graph.set_material_instance_texture_parameter_value(instance, name, self.load(path))
            overrides = unreal.MaterialInstanceBasePropertyOverrides()
            for name, value in (("two_sided", item["two_sided"] or None),
                                ("blend_mode", item["blend_mode"] and getattr(unreal.BlendMode, item["blend_mode"])),
                                ("shading_model", item["shading_model"] and getattr(unreal.MaterialShadingModel, item["shading_model"]))):
                if value is not None:
                    overrides.set_editor_property("override_" + name, True)
                    overrides.set_editor_property(name, value)
            instance.set_editor_property("base_property_overrides", overrides)
            self.graph.update_material_instance(instance)
            # Read one value back: the setters' return values are not documented.
            if abs(self.graph.get_material_instance_scalar_parameter_value(instance, "RoughnessScale") - item["scalars"]["RoughnessScale"]) > 1e-4:
                self.problems.append("%s: its parameters were not stored" % item["path"])
            else:
                self.mark(instance, made_from)

    def mesh_pipeline(self, item, skeleton=None):
        pipeline = unreal.InterchangeGenericAssetsPipeline()
        if skeleton:
            pipeline.get_editor_property("common_skeletal_meshes_and_animations_properties").set_editor_property("skeleton", skeleton)
        shared, mesh = pipeline.get_editor_property("common_meshes_properties"), pipeline.get_editor_property("mesh_pipeline")
        material = pipeline.get_editor_property("material_pipeline")
        for target, values in (
                (pipeline, {"use_source_name_for_asset": True, "asset_type_sub_folders": False, "scene_name_sub_folder": False}),
                (shared, {"bake_meshes": True, "import_lods": True, "recompute_normals": False,
                          "force_all_mesh_as_type": unreal.InterchangeForceMeshType.IFMT_NONE if item["skeletal"] else unreal.InterchangeForceMeshType.IFMT_STATIC_MESH,
                          "vertex_color_import_option": unreal.InterchangeVertexColorImportOption.IVCIO_REPLACE}),
                (mesh, {"import_static_meshes": not item["skeletal"], "import_skeletal_meshes": item["skeletal"], "build_nanite": False,
                        "combine_static_meshes_behavior": unreal.InterchangeCombineStaticMeshesBehavior.ALL,
                        "combine_skeletal_meshes_behavior": unreal.InterchangeCombineSkeletalMeshesBehavior.BY_SKELETON,
                        "collision": True, "import_collision_according_to_mesh_name": True, "one_convex_hull_per_ucx": True,
                        "fallback_collision_type": unreal.InterchangeMeshCollision.NONE,
                        "create_physics_asset": item["skeletal"]}),
                # The meshes name their materials MI_..., and those instances exist by now.
                (material, {"import_materials": True, "create_new_materials": False, "reuse_existing_materials": True,
                            "search_location": unreal.InterchangeMaterialSearchLocation.ALL_ASSETS}),
                (material.get_editor_property("texture_pipeline"), {"import_textures": False}),
                (pipeline.get_editor_property("animation_pipeline"), {"import_animations": False})):
            for name, value in values.items():
                target.set_editor_property(name, value)
        return pipeline

    def import_mesh(self, manager, item, repair, skeleton):
        source = unreal.InterchangeManager.create_source_data(str(item["source"]))
        if not manager.can_translate_source_data(source):
            raise RuntimeError("Interchange cannot read %s" % item["source"])
        pipeline = self.mesh_pipeline(item, skeleton if item["skeletal"] else None)
        parameters = unreal.ImportAssetParameters()
        parameters.set_editor_property("is_automated", True)
        parameters.set_editor_property("replace_existing", True)
        parameters.set_editor_property("override_pipelines", [unreal.SoftObjectPath(step.get_path_name()) for step in ([] if item["skeletal"] else [repair]) + [pipeline]])
        if not manager.import_asset(item["path"].rsplit("/", 1)[0], source, parameters):
            raise RuntimeError("%s was not imported" % item["source"])
        mesh = self.load(item["path"])
        # Every asset remembers its pipelines. The repair exists only while this script runs, so the next import would trip over it.
        mesh.get_editor_property("asset_import_data").set_pipelines([pipeline])
        return mesh

    def meshes(self):
        # Epic's page still lists FBX through Interchange as a feature flag, so ask for it instead of relying on the default.
        unreal.SystemLibrary.execute_console_command(None, "Interchange.FeatureFlags.Import.FBX 1")
        manager = unreal.InterchangeManager.get_interchange_manager_scripted()
        repair, skeleton = name_repair(), None
        # Every character uses the bones of the player, so that one set of animations drives them all. The retargeting modes of the
        # skeleton stay on their default: FHataAnimBody keeps the bones of each body and scales the hips itself.
        for item in sorted(self.plan["meshes"], key=lambda item: item["path"].rsplit("/", 1)[1] != PLAYER_MESH):
            held = item["path"].rsplit("/", 1)[1] in people_assets.HELD["meshes"]
            looks = [people_assets.MESH] if item["skeletal"] else [people_assets.HELD["shape"], people_assets.HELD["fallback"], people_assets.HELD["resident"]] if held else []
            made_from = digest(item["source"], item["expect"]["materials"], IMPORT_VERSION, *looks)
            mesh = self.current(item["path"], made_from)
            fresh = mesh is None
            if fresh:
                mesh = self.import_mesh(manager, item, repair, skeleton)
                if item["skeletal"]:
                    people_assets.finish_mesh(self, mesh, digest)
                elif held:
                    people_assets.finish_prop(mesh)
            measured = self.measure_skeletal(mesh) if item["skeletal"] else self.measure_static(mesh)
            wrong = ["%s: %s" % (item["path"], problem) for problem in check_mesh(item["expect"], measured)]
            self.problems += wrong
            if fresh and not wrong:
                self.mark(mesh, made_from)
            if item["path"].endswith("/" + PLAYER_MESH):
                skeleton = mesh.get_editor_property("skeleton")
            elif item["skeletal"] and skeleton and mesh.get_editor_property("skeleton") != skeleton:
                self.problems.append("%s: uses %s instead of the shared skeleton" % (item["path"], mesh.get_editor_property("skeleton")))

    @staticmethod
    def slot_materials(slots):
        """The materials that are really assigned, not the names of the slots."""
        used = [slot.get_editor_property("material_interface") for slot in slots]
        return sorted({material.get_name() if material else "(empty)" for material in used})

    def measure_static(self, mesh):
        box = mesh.get_bounding_box()
        low, high = box.get_editor_property("min"), box.get_editor_property("max")
        body = mesh.get_editor_property("body_setup")        # StaticMeshEditorSubsystem could count too, but a commandlet has none
        return {"min_cm": [low.x, low.y, low.z], "size_cm": [high.x - low.x, high.y - low.y, high.z - low.z],
                "triangles": [mesh.get_num_triangles(lod) for lod in range(mesh.get_num_lods())], "bones": None,
                "hulls": len(body.get_editor_property("agg_geom").get_editor_property("convex_elems")) if body else 0,
                "materials": self.slot_materials(mesh.get_editor_property("static_materials"))}

    def measure_skeletal(self, mesh):
        bounds = mesh.get_imported_bounds()
        middle, half = bounds.get_editor_property("origin"), bounds.get_editor_property("box_extent")
        reader = unreal.SkeletonModifier()
        if not reader.set_skeletal_mesh(mesh):
            raise RuntimeError("cannot read the bones of %s" % mesh.get_name())
        # Blender's default export leaves a scale of 100 on or above the root bone, which breaks animation and physics.
        names, scaled = reader.get_all_bone_names(), []
        for name in names:
            scale = reader.get_bone_transform(name, True).get_editor_property("scale3d")
            worst = max((scale.x, scale.y, scale.z), key=lambda value: abs(value - 1.0))
            if abs(worst - 1.0) > 0.001:
                scaled.append((str(name), worst))
        lods = unreal.get_editor_subsystem(unreal.SkeletalMeshEditorSubsystem).get_lod_count(mesh)
        return {"min_cm": [middle.x - half.x, middle.y - half.y, middle.z - half.z], "size_cm": [2 * half.x, 2 * half.y, 2 * half.z],
                "triangles": [None] * lods, "bones": len(names), "hulls": None, "scaled_bones": scaled,
                "materials": self.slot_materials(mesh.get_editor_property("materials"))}

    def layouts(self):
        actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
        for item in self.plan["layouts"]:
            made_from, maps = digest(None, item), unreal.EditorLoadingAndSavingUtils
            # Not current(): a map that was loaded like any other asset stays in memory, and the new one could not take its place.
            if self.assets.does_asset_exist(item["path"]) and self.assets.get_metadata_tag(maps.load_map(item["path"]), SOURCE_TAG) == made_from:
                continue
            world = maps.new_blank_map(False)
            for part in item["actors"]:
                actor = actors.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(*part["location_cm"]), unreal.Rotator(roll=0.0, pitch=0.0, yaw=part["yaw"]))
                if actor is None:
                    raise RuntimeError("could not place %s in %s" % (part["label"], item["path"]))
                actor.set_actor_label(part["label"])
                actor.static_mesh_component.set_static_mesh(self.load(part["mesh"]))
            self.mark(world, made_from)
            if not maps.save_map(world, item["path"]):
                raise RuntimeError("could not save " + item["path"])

    def run(self):
        for step in (self.textures, self.materials, self.sounds, self.meshes):
            unreal.log("HATA_IMPORT step " + step.__name__)
            step()
        # Saved before the layouts, because opening a new map may drop assets that are not on disk yet.
        if not self.assets.save_directory(CONTENT.rstrip("/"), only_if_is_dirty=True, recursive=True):
            raise RuntimeError("could not save " + CONTENT)
        self.layouts()
        if self.problems:
            raise RuntimeError("the import finished, but differs from the source files:\n" + "\n".join(self.problems))


def main():
    root = Path(__file__).resolve().parents[2]
    try:
        plan = make_plan(root)
        print(describe(plan))
        if unreal:
            Importer(plan).run()
            unreal.log("HATA_IMPORT PASS")
    except (PlanError, RuntimeError) as error:
        if unreal:
            unreal.log_error("HATA_IMPORT FAIL %s" % error)
            raise                                # the commandlet reports failure only for a script that raises
        print("cannot import:\n%s" % error)
        return 1
    return 0


if __name__ == "__main__":
    result = main()
    if not unreal:
        sys.exit(result)
