"""Builds the maps of all chapters and the hub from SourceArt/rooms/.

  python3 Tools/Editor/build_rooms.py [room ...]
      works out every room without the engine and writes the result to Intermediate/HataRooms/
  python3 Tools/Editor/build_rooms.py --shots <folder> [--only game,wide] [room ...]
      writes <folder>/shots.json for the picture run: UnrealEditor Hatanashi.uproject -game -windowed -HataRoomShots=<folder>/shots.json
  UnrealEditor-Cmd <full path>/Hatanashi.uproject -run=pythonscript -script="<full path>/Tools/Editor/build_rooms.py [--kit] [--also Lime,Quarry] [room ...]" -unattended -nullrhi
      builds the maps. Shared meshes, textures and materials are made again only when their source changed, or all of them with --kit.
      --also imports the meshes with these words in their names as well, though no room uses them yet, and makes their materials that fade:
      so a new kit is in Git once, and two people who build rooms from it do not both add it.
      Only the line "HATA_ROOMS PASS" means success.

Needs the textures and the character of Tools/Editor/import_assets.py. Everything it makes lies under /Game/Hata/Maps/, except the
parameter collection /Game/Hata/Materials/MPC_HataView, which the camera writes and the surfaces that fade read.
"""
import hashlib
import json
import math
import re
import subprocess
import sys
import zlib
from pathlib import Path

try:
    import unreal
except ImportError:
    unreal = None

ROOT = Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT / "SourceArt" / "rooms" / "scripts"), str(ROOT / "Tools" / "Editor")]
sys.dont_write_bytecode = True
import import_anim
import people_assets
import room_plan
from import_assets import NODES as SURFACE_NODES, make_plan, name_repair, Importer

BAKED = ROOT / "Intermediate" / "HataRooms"
KIT = "/Game/Hata/Maps/Kit/"
PEOPLE = "/Game/Hata/Characters/"
VIEW = "/Game/Hata/Materials/MPC_HataView"
VIEW_SPOTS = ("PlayerSpot", "LockedSpot")          # chest in world centimetres; W is 1 when it counts, else 0
COVER = "HataCover"                                # on components that hold nothing but covers: the core stops shots there, the engine must not (ARCHITECTURE.md 11.1). And on rails, which stop a man and no shot


def shots(folder, only, names):
    """Writes the list for UHataRoomProbe. Unreal wants centimetres."""
    folder.mkdir(parents=True, exist_ok=True)
    out, library = [], room_plan.Library()
    for path in room_plan.chosen_files(names):
        room = room_plan.load(path)
        for shot in room_plan.Plan(room, library).shots():
            if not only or shot["name"] in only:
                out.append(dict(shot, map=room["map"], eye=[v * 100 for v in shot["eye"]], bodies=[[b[0] * 100, b[1] * 100, b[2] * 100, b[3]] for b in shot["bodies"]]))
    (folder / "shots.json").write_text(json.dumps(out))
    print("%d pictures: %s" % (len(out), folder / "shots.json"))


# --- Unreal half ------------------------------------------------------------------------------------------------------------

def world(x, y, z):
    return unreal.Vector(x * 100, y * 100, z * 100)


class Graph:
    """Writes one material as a list of nodes. A source is a node or (node, output name)."""

    def __init__(self, path, **properties):
        self.edit = unreal.MaterialEditingLibrary
        self.material = obtain(path, unreal.Material, unreal.MaterialFactoryNew())
        while self.edit.get_num_material_expressions(self.material):          # one call skips every other node, because it deletes from the list it walks
            self.edit.delete_all_material_expressions(self.material)
        for name, value in properties.items():
            self.material.set_editor_property(name, value)
        self.count = 0

    def node(self, name, **properties):
        self.count += 1
        node = self.edit.create_material_expression(self.material, getattr(unreal, "MaterialExpression" + name), -1800 + 300 * (self.count // 14), 130 * (self.count % 14))
        for key, value in properties.items():
            node.set_editor_property(key, value)
        return node

    def link(self, source, node, pin):
        origin, output = source if isinstance(source, tuple) else (source, "")
        if not self.edit.connect_material_expressions(origin, output, node, pin):
            raise RuntimeError("%s: cannot connect %s.%s" % (self.material.get_name(), node.get_name(), pin))
        return node

    def scalar(self, name, value):
        return self.node("ScalarParameter", parameter_name=name, default_value=float(value))

    def vector(self, name, value):
        value = list(value) + [0.0] * (4 - len(value))
        return (self.node("VectorParameter", parameter_name=name, default_value=unreal.LinearColor(*value)), "RGBA")

    def custom(self, code, size=3, **inputs):
        pins = []
        for name in inputs:
            pin = unreal.CustomInput()
            pin.set_editor_property("input_name", name)
            pins.append(pin)
        node = self.node("Custom", code=code, inputs=pins, output_type=getattr(unreal.CustomMaterialOutputType, "CMOT_FLOAT%d" % size))
        for name, source in inputs.items():
            self.link(source, node, name)
        return node

    def texture(self, name, asset, uv, kind="COLOR", cls="TextureSampleParameter2D", **more):
        node = self.node(cls, parameter_name=name, texture=asset, sampler_type=getattr(unreal.MaterialSamplerType, "SAMPLERTYPE_" + kind), **more)
        return self.link(uv, node, "UVs") if uv else node

    def output(self, name, source):
        origin, pin = source if isinstance(source, tuple) else (source, "")
        if not self.edit.connect_material_property(origin, pin, getattr(unreal.MaterialProperty, "MP_" + name)):
            raise RuntimeError("%s: cannot connect %s" % (self.material.get_name(), name))

    def finish(self, *usages):
        for usage in usages:
            self.edit.set_base_material_usage(self.material, getattr(unreal.MaterialUsage, "MATUSAGE_" + usage))
        errors = self.edit.recompile_material(self.material)
        if errors:
            raise RuntimeError("%s does not compile: %s" % (self.material.get_name(), "; ".join(map(str, errors))))
        return self.material


def obtain(path, cls, factory):
    assets = unreal.EditorAssetLibrary
    if assets.does_asset_exist(path):
        return assets.load_asset(path)
    folder, name = path.rsplit("/", 1)
    asset = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, cls, factory)
    if asset is None:
        raise RuntimeError("could not create " + path)
    return asset


def load(path):
    asset = unreal.EditorAssetLibrary.load_asset(path) if unreal.EditorAssetLibrary.does_asset_exist(path) else None
    if asset is None:
        raise RuntimeError("%s is missing" % path)
    return asset


def view_collection():
    """Made once and then left alone: the materials know its parameters by identifiers that a new one would not have."""
    made = obtain(VIEW, unreal.MaterialParameterCollection, unreal.MaterialParameterCollectionFactoryNew())
    if [str(p.get_editor_property("parameter_name")) for p in made.get_editor_property("vector_parameters")] != list(VIEW_SPOTS):
        spots = []
        for name in VIEW_SPOTS:
            spot = unreal.CollectionVectorParameter()
            spot.set_editor_property("parameter_name", name)
            spot.set_editor_property("default_value", unreal.LinearColor(0, 0, 0, 0))
            spots.append(spot)
        made.set_editor_property("vector_parameters", spots)
        if not unreal.EditorAssetLibrary.save_loaded_asset(made):
            raise RuntimeError("could not save " + VIEW)
    return made


WRAP = "SSM_WRAP_WORLD_GROUP_SETTINGS"
FORMAT = 1                    # raise it when finished meshes must be made again although their files did not change


class Materials:
    def __init__(self, shared):
        self.shared, self.edit = shared, unreal.MaterialEditingLibrary
        self.noise, self.done = load(KIT + "Textures/T_RoomNoise"), {}

    def texture(self, name):
        for folder in (KIT + "Textures/", "/Game/Hata/Textures/"):
            if unreal.EditorAssetLibrary.does_asset_exist(folder + name):
                return load(folder + name)
        raise RuntimeError("no texture is called " + name)

    def parents(self, again):
        """Writes a master material only when the lines that describe it changed, so that a build leaves the others as they are in Git."""
        for step, name, *more in ((self.surface, "Surface", "sieve"), (self.ground, "Ground"), (self.water, "Water"), (self.sky, "Sky"), (self.flame, "Flame"), (self.smoke, "Smoke"), (self.embers, "Embers"), (self.burning, "Burning")):
            self.parent(name, step, SURFACE_NODES if name == "Surface" else 0, step.__name__, "cards", *more, again=again)

    def parent(self, name, step, data, *methods, again=False):
        """Makes the master material M_Room<name> with step(), unless it was made from the same data and the same text of these methods."""
        text = Path(__file__).read_text(encoding="utf-8") if "__file__" in globals() else (ROOT / "Tools/Editor/build_rooms.py").read_text(encoding="utf-8")
        body = lambda name: re.search(r"\n    def %s\(.*?(?=\n    (?:def|#) )" % name, text, re.DOTALL).group()
        made = hashlib.sha256((repr((FORMAT, data)) + "".join(body(one) for one in methods)).encode()).hexdigest()
        path = KIT + "Materials/M_Room" + name
        if again or not unreal.EditorAssetLibrary.does_asset_exist(path) or unreal.EditorAssetLibrary.get_metadata_tag(load(path), "HataMadeFrom") != made:
            unreal.EditorAssetLibrary.set_metadata_tag(step(), "HataMadeFrom", made)

    def sieve(self, g, cut):
        """What stands between the camera and the player or his opponent turns into a sieve. Shadows, bounced light and reflections keep the whole thing."""
        view = view_collection()
        return g.custom("""#if LUMEN_CARD_CAPTURE || RAYHITGROUPSHADER
return Cut;
#else
if (GetShadowReplaceState()) return Cut;
float4 Spots[2] = { PlayerSpot, LockedSpot };
float Shut = 0;
for (int K = 0; K < 2; ++K)
{
	float3 Way = Spots[K].xyz - Eye;
	float Far = max(length(Way), 1);
	Way /= Far;
	float Along = dot(Here - Eye, Way);
	float3 Off = Here - Eye - Way * Along;
	Off.z *= 0.6;
	Shut = max(Shut, step(0.5, Spots[K].w) * smoothstep(80, 45, length(Off)) * smoothstep(Far - 40, Far - 80, Along));
}
float Grain = frac(52.9829189 * frac(dot(Parameters.SvPosition.xy + 5.588238 * ResolvedView.StateFrameIndexMod8, float2(0.06711056, 0.00583715))));
return Grain < 1 - 0.82 * Shut ? Cut : 0;
#endif""", 1, Cut=cut, Here=g.link(g.node("WorldPosition"), g.node("TruncateLWC"), ""), Eye=g.link(g.node("CameraPositionWS"), g.node("TruncateLWC"), ""),
                        **{name: g.node("CollectionParameter", collection=view, parameter_name=name) for name in VIEW_SPOTS})

    def surface(self):
        """The art kit's surface (same formulas as M_HataSurface) plus wind, variation between instances and Nanite."""
        g = Graph(KIT + "Materials/M_RoomSurface", max_world_position_offset_displacement=90.0)
        nodes = {"Mask": g.node("VertexColor")}
        for slot, sample, kind in (("D", "T_Stone_D", "COLOR"), ("N", "T_Stone_N", "NORMAL"), ("ORM", "T_Stone_ORM", "MASKS")):
            nodes[slot] = g.texture(slot, self.texture(sample), None, kind)
        for name, value in (("RoughnessScale", 1), ("NormalStrength", 1), ("ToneVariation", 0), ("Metallic", -1), ("WornAmount", 0), ("Translucency", 0), ("EmissionPower", 0),
                            ("HasColourMap", 1), ("HasSurfaceMap", 1)):
            nodes[name] = g.scalar(name, value)
        for name, value in (("Tint", (1, 1, 1)), ("WornColour", (0, 0, 0)), ("EmissionColour", (0, 0, 0)), ("DirtColour", (0.062, 0.047, 0.034)), ("MossColour", (0.05, 0.06, 0.022))):
            nodes[name] = g.vector(name, value)[0]
        channel = {}

        def pick(source):
            name, _, letter = source.partition(".")
            if not letter:
                return nodes[name]
            if name not in SURFACE_NODES:
                return (nodes[name], letter)
            if source not in channel:
                channel[source] = g.link(nodes[name], g.node("ComponentMask", **{c: c == letter.lower() for c in "rgba"}), "")
            return channel[source]

        for name, (code, inputs) in SURFACE_NODES.items():
            nodes[name] = g.custom(code, 3, **{key: pick(source) for key, source in inputs.items()})
        rand = g.node("PerInstanceRandom")
        varied = g.custom("float R = frac(Rand * 7.31), S = frac(Rand * 3.17);\nreturn Lit * lerp(1, 0.55 + 0.9 * R, Vary) * lerp(float3(1, 1, 1), lerp(float3(1.14, 0.98, 0.80), float3(0.90, 1.04, 1.02), S), Vary);",
                          3, Lit=nodes["Colour"], Rand=rand, Vary=g.scalar("Vary", 0.1))
        g.output("BASE_COLOR", varied)
        # Blades and leaves are lit like the field they form, not like single cards, so part of their normal points up.
        # The engine turns the normal of a back round, hence Side; without it half of all blades point down and are black.
        up = g.link(g.node("Constant3Vector", constant=unreal.LinearColor(0, 0, 1)), g.node("Transform", transform_source_type=unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_WORLD, transform_type=unreal.MaterialVectorCoordTransform.TRANSFORM_TANGENT), "")
        g.output("NORMAL", g.custom("return normalize(lerp(Bump, Up * Side, Soft));", 3, Bump=nodes["Bump"], Up=up, Side=g.node("TwoSidedSign"), Soft=g.scalar("Soft", 0)))
        g.output("AMBIENT_OCCLUSION", pick("Surface.R"))
        g.output("ROUGHNESS", pick("Surface.G"))
        g.output("METALLIC", pick("Surface.B"))
        g.output("EMISSIVE_COLOR", nodes["Glow"])
        g.output("SUBSURFACE_COLOR", g.custom("return Lit * Through;", 3, Lit=varied, Through=nodes["Translucency"]))
        sieve = self.sieve(g, (nodes["D"], "A"))
        fades = g.node("StaticSwitchParameter", parameter_name="Fades", default_value=False)
        g.link((nodes["D"], "A"), g.link(sieve, fades, "True"), "False")
        g.output("OPACITY_MASK", fades)
        # Wind: gusts travel over the field, every plant answers in its own time, and tops move more than feet.
        place = g.link(g.node("WorldPosition"), g.node("TruncateLWC"), "")
        local = g.node("LocalPosition", included_offsets=unreal.PositionIncludedOffsets.EXCLUDE_OFFSETS, local_origin=unreal.LocalPositionOrigin.INSTANCE)
        side = g.link(g.node("Constant3Vector", constant=unreal.LinearColor(0, 1, 0)), g.node("Transform", transform_source_type=unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_INSTANCE, transform_type=unreal.MaterialVectorCoordTransform.TRANSFORM_WORLD), "")
        g.output("WORLD_POSITION_OFFSET", g.custom("""if (WindSway <= 0) return float3(0, 0, 0);
float2 Way = float2(0.83, 0.56);
float H = saturate(Local.z / WindHeight);
float Wave = sin(dot(Place.xy, Way) * 0.0034 - T * 1.15) * 0.6 + sin(dot(Place.xy, float2(-Way.y, Way.x)) * 0.0051 + T * 0.53) * 0.4;
float Own = sin(T * (1.7 + Rand * 0.9) + Rand * 40.0);
float Leaf = sin(T * 5.3 + dot(Local, float3(0.061, 0.047, 0.033)) + Rand * 20.0);
float Bend = WindSway * H * H;
float3 Out = float3(Way * Bend * (0.55 + 0.75 * Wave + 0.28 * Own) + float2(-Way.y, Way.x) * Bend * 0.25 * Own + Leaf * WindFlutter * float2(0.7, 0.5), -0.20 * Bend * abs(Wave) + Leaf * WindFlutter * 0.4);
if (WindFlap <= 0) return Out;
// A banner: waves run through the cloth from where it is tied to its free edge, and grow when a gust passes.
float Free = WindReach > 0 ? saturate(abs(Local.x) / WindReach) : saturate((WindHeight - Local.z) / -WindReach);
float Run = WindReach > 0 ? abs(Local.x) * 0.072 + Local.z * 0.021 : (WindHeight - Local.z) * 0.024 + Local.x * 0.014;
float Ripple = sin(Run - T * (5.2 + Rand * 1.4) + Rand * 40.0) + 0.42 * sin(Run * 1.9 - T * 8.9 + Rand * 23.0);
return Out + Side * WindFlap * Free * (0.35 + 0.75 * Ripple) * (0.5 + 0.5 * Wave);""",
                                               3, Local=local, Place=place, T=g.node("Time"), Rand=rand, WindSway=g.scalar("WindSway", 0), WindHeight=g.scalar("WindHeight", 100), WindFlutter=g.scalar("WindFlutter", 0),
                                               WindFlap=g.scalar("WindFlap", 0), WindReach=g.scalar("WindReach", 50), Side=side))
        return g.finish("NANITE", "INSTANCED_STATIC_MESHES")

    def ground(self):
        """Four surfaces blended by the painted weights and the height in their textures, puddles, and forest colours far away, except where the forest was cleared."""
        g = Graph(KIT + "Materials/M_RoomGround")
        flat, rise, paint = g.node("TextureCoordinate", coordinate_index=0), g.node("TextureCoordinate", coordinate_index=1), g.node("VertexColor")
        normal = g.node("VertexNormalWS")
        # Seen from above, a texture is drawn out into streaks on a slope steeper than about 58 degrees; there it is laid on from the side.
        laid = g.custom("float3 A = abs(N) * float3(1, 1, 1.6), Q = float3(P, Rise.x);\nreturn A.z > max(A.x, A.y) ? Q.xy : A.x > A.y ? Q.yz : Q.xz;", 2, P=flat, Rise=rise, N=normal)
        patch = g.texture("Noise", self.noise, g.custom("return P * 0.083;", 2, P=flat), "LINEAR_COLOR", sampler_source=getattr(unreal.SamplerSourceMode, WRAP))
        broad = g.texture("NoiseBroad", self.noise, g.custom("return P.yx * 0.0137 + 0.31;", 2, P=flat), "LINEAR_COLOR", sampler_source=getattr(unreal.SamplerSourceMode, WRAP))
        layers = []
        for k, (surface, default) in enumerate((("Base", "MudWet"), ("A", "GrassWithered"), ("B", "GroundBurnt"), ("C", "Stone"))):
            tint = g.vector("Tint" + surface, (1, 1, 1, 0.5))         # A: tiles per metre
            look = g.vector("Look" + surface, (1, 1, 0, 0))           # R roughness, G normal strength
            if k < 3:
                uv = g.custom("return P * Tint.a;", 2, P=laid, Tint=tint)
            else:             # rock is projected along the main direction of the slope
                uv = g.custom("float3 A = abs(N) * float3(1, 1, 1.25); float3 Q = float3(P, Rise.x);\nreturn (A.z > max(A.x, A.y) ? Q.xy : A.x > A.y ? Q.yz : Q.xz) * float2(1, -1) * Tint.a;", 2, P=flat, Rise=rise, N=normal, Tint=tint)
            again = g.custom("return float2(UV.x * 0.80 - UV.y * 0.60, UV.x * 0.60 + UV.y * 0.80) * 0.37 + 0.21;", 2, UV=uv)
            wrap = dict(sampler_source=getattr(unreal.SamplerSourceMode, WRAP))
            layers.append(dict(D=g.texture("D" + surface, self.texture("T_%s_D" % default), uv, **wrap), D2=g.texture("D" + surface, self.texture("T_%s_D" % default), again, **wrap),
                               N=g.texture("N" + surface, self.texture("T_%s_N" % default), uv, "NORMAL", **wrap), O=g.texture("ORM" + surface, self.texture("T_%s_ORM" % default), uv, "MASKS", **wrap), tint=tint, look=look))
        weights = g.custom("""float4 W = float4(saturate(1 - Paint.r - Paint.g - Paint.b), Paint.rgb);
W = saturate(W + (Patch.g - 0.5) * 0.5 * W * (1 - W) * 4);
W *= 0.25 + float4(H0, H1, H2, H3);
W = max(W - (max(max(W.x, W.y), max(W.z, W.w)) - 0.22), 0);
return W / max(dot(W, 1), 0.0001);""", 4, Paint=paint, Patch=patch, **{"H%d" % k: (layer["O"], "R") for k, layer in enumerate(layers)})
        colours = [g.custom("return lerp(Near, Wide, 0.55 * smoothstep(0.35, 0.65, Patch.r)) * Tint.rgb;", 3, Near=l["D"], Wide=l["D2"], Patch=patch, Tint=l["tint"]) for l in layers]
        # Puddles stand where the paint is wet and the ground low.
        puddle = g.custom("return smoothstep(0.52, 0.80, Wet + (Patch.r - 0.5) * 0.9 - (dot(W, float4(H0, H1, H2, H3)) - 0.6) * 0.35) * step(0.01, Wet);", 1, Wet=(paint, "A"), Patch=patch, W=weights,
                          **{"H%d" % k: (layer["O"], "R") for k, layer in enumerate(layers)})
        away = g.custom("return smoothstep(From.x, From.y, length(P)) * saturate(1 - Rise.y);", 1, P=flat, Rise=rise, From=g.vector("ForestFrom", (26, 62, 0, 0)))
        distant = g.custom("return 0.85 * smoothstep(130, 420, length(P));", 1, P=flat)        # there the pattern would show its repeats
        huge = g.texture("Huge", self.noise, g.custom("return float2(P.x * 0.71 + P.y * 0.70, P.y * 0.71 - P.x * 0.70) * 0.0019 + 0.13;", 2, P=flat), "LINEAR_COLOR", sampler_source=getattr(unreal.SamplerSourceMode, WRAP))
        crowns = g.texture("Crowns", self.noise, g.custom("return P * 0.021;", 2, P=laid), "LINEAR_COLOR", sampler_source=getattr(unreal.SamplerSourceMode, WRAP))
        trees = g.texture("Trees", self.noise, g.custom("return float2(P.x + P.y, P.x - P.y) * 0.075;", 2, P=laid), "LINEAR_COLOR", sampler_source=getattr(unreal.SamplerSourceMode, WRAP))
        more = g.texture("More", self.noise, g.custom("return float2(P.x * 0.83 - P.y * 0.41, P.x * 0.38 + P.y * 0.91) * 0.047 + 0.4;", 2, P=laid), "LINEAR_COLOR", sampler_source=getattr(unreal.SamplerSourceMode, WRAP))
        # Those three come back every 13 to 48 m. From further away that draws rows of scales on a hill, so there every crown is a cell of its own, set by a hash:
        # XY which way its surface leans, Z its shade, W how much of the crowns there is instead of the textures.
        # Cells of one size with a sharp dark edge look like cobbles or the hide of a giraffe. "Loose" bends and frays the edges, lets the crowns differ in size and makes each a dome
        # that is lit from one side. The rooms of chapter 1 were finished without it and keep 0.
        crown = g.custom("""float Soft = smoothstep(90, 170, length(P)) * step(0.001, Away);
if (Soft <= 0) return 0;
float2 Q = Laid / lerp(5.2, 4.4, Loose);
Q += Loose * ((float2(Bend.r, More.r) - 0.5) * 2.2 + (float2(Trees.g, More.g) - 0.5) * 0.55);
float2 Whole = floor(Q), Lean = 0;
float First = 9, Second = 9, Shade = 0.5;
for (int Y = -1; Y <= 1; ++Y)
for (int X = -1; X <= 1; ++X)
{
	uint2 K = uint2(int2(Whole) + int2(X, Y) + 32768) * uint2(1597334673u, 3812015801u);
	uint H = (K.x ^ K.y) * 1597334673u;
	H ^= H >> 15;
	H *= 2246822519u;
	float2 Off = Q - Whole - float2(X, Y) - 0.1 - 0.8 * float2(H & 2047u, (H >> 11) & 2047u) / 2047.0;
	float Far = length(Off) * lerp(0.86, 0.66, Loose) + length(Off) * lerp(0.28, 0.80, Loose) * ((H >> 22) & 1023u) / 1023.0;
	if (Far < First) { Second = First; First = Far; Lean = Off; Shade = ((H >> 17) & 255u) / 255.0; }
	else Second = min(Second, Far);
}
float Old = (0.50 + 0.90 * Shade) * lerp(0.62, 1.0, smoothstep(0, 0.35, Second - First));
float Dome = saturate(1 - First * First * 1.5) * smoothstep(-0.10, 0.30, Second - First);
return float4(Lean * lerp(1, 5, Loose), lerp(Old, (0.80 + 0.36 * Shade) * lerp(0.42, 1.14, Dome) * lerp(0.72, 1.28, Trees.g), Loose), Soft);""", 4, P=flat, Laid=laid, Away=away, Bend=patch, More=more, Trees=trees,
                         Loose=g.scalar("Loose", 0))
        g.output("BASE_COLOR", g.custom("""float3 C = C0 * W.x + C1 * W.y + C2 * W.z + C3 * W.w * lerp(0.58, 1.12, smoothstep(0.25, 0.7, Patch.r));
C *= lerp(0.72, 1.24, Broad.r) * lerp(0.84, 1.12, Patch.b);
C *= lerp(1, 0.52, saturate(Wet * 1.3));
C = lerp(C, C * 0.7 + float3(0.008, 0.007, 0.006), Puddle);
float3 F = Forest.rgb * lerp(lerp((0.30 + 1.98 * Crowns.g * Crowns.r) * (0.62 + 0.76 * smoothstep(0.22, 0.80, Trees.b * 0.6 + More.r * 0.4)), Crown.z, Crown.w), 0.25 + 0.75 * Huge.r, Distant) * lerp(float3(1.25, 0.92, 0.62), float3(0.85, 1.02, 1), smoothstep(0.35, 0.6, lerp(Broad.g, Huge.g * 0.7 + 0.2, Distant)));
return lerp(C, F, Away * Forest.a);""", 3, C0=colours[0], C1=colours[1], C2=colours[2], C3=colours[3], W=weights, Broad=broad, Patch=patch, Wet=(paint, "A"), Puddle=puddle, Crowns=crowns, Trees=trees, More=more, Crown=crown, Away=away, Distant=distant, Huge=huge,
                                        Forest=g.vector("Forest", (0.045, 0.055, 0.028, 1.0))))
        g.output("ROUGHNESS", g.custom("""float R = saturate(dot(W, float4(R0 * L0.r, R1 * L1.r, R2 * L2.r, R3 * L3.r)));
return lerp(lerp(R, R * 0.62, saturate(Wet * 1.2)), 0.06, Puddle);""", 1, W=weights, Wet=(paint, "A"), Puddle=puddle, **{"R%d" % k: (l["O"], "G") for k, l in enumerate(layers)}, **{"L%d" % k: l["look"] for k, l in enumerate(layers)}))
        g.output("NORMAL", g.custom("""float2 N = N0.xy * W.x * L0.g + N1.xy * W.y * L1.g + N2.xy * W.z * L2.g + N3.xy * W.w * L3.g;
N = lerp(N, N * 0.05, Puddle);
N = lerp(N, lerp((float2(Trees.r, Trees.g) * 0.6 + More.gb * 0.4 - 0.5) * 2.4, Crown.xy * 0.12, Crown.w) * (1 - Distant), Away);
return normalize(float3(N, 1));""", 3, W=weights, Puddle=puddle, Away=away, Distant=distant, Trees=trees, More=more, Crown=crown, **{"N%d" % k: l["N"] for k, l in enumerate(layers)}, **{"L%d" % k: l["look"] for k, l in enumerate(layers)}))
        g.output("AMBIENT_OCCLUSION", g.custom("return lerp(dot(W, float4(H0, H1, H2, H3)), 1, Puddle);", 1, W=weights, Puddle=puddle, **{"H%d" % k: (l["O"], "R") for k, l in enumerate(layers)}))
        g.output("SPECULAR", g.custom("return lerp(0.35, 0.5, Puddle);", 1, Puddle=puddle))
        return g.finish("NANITE")

    def water(self):
        g = Graph(KIT + "Materials/M_RoomWater", shading_model=unreal.MaterialShadingModel.MSM_SINGLE_LAYER_WATER)
        uv, paint, time, speed = g.node("TextureCoordinate", coordinate_index=0), g.node("VertexColor"), g.node("Time"), g.scalar("Speed", 0.9)
        waves = self.texture("T_RoomWater_N")
        first = g.texture("Waves", waves, g.custom("return P * float2(0.42, 0.26) + float2(0.02 * sin(T * 0.4), -T * S * 0.26);", 2, P=uv, T=time, S=speed), "NORMAL")
        second = g.texture("WavesFine", waves, g.custom("return P.yx * float2(0.71, 0.93) + float2(-T * S * 0.55, 0.013 * T);", 2, P=uv, T=time, S=speed), "NORMAL")
        spume = g.texture("Spume", self.noise, g.custom("return P * float2(0.62, 0.23) + float2(0, -T * S * 0.23);", 2, P=uv, T=time, S=speed), "LINEAR_COLOR")
        foam = g.custom("""float Edge = saturate(Paint.r * 0.75 + Paint.g * 0.95);
float Web = Spume.b * 0.65 + Spume.g * 0.45;
return saturate(smoothstep(0.92, 1.25, Edge * 0.72 + Web * 0.75) * 0.75 + Foam * smoothstep(0.80, 0.98, Web) * 0.6);""", 1, Paint=(paint, ""), Spume=spume, Foam=g.scalar("Foam", 0.4))
        g.output("BASE_COLOR", g.custom("return FoamColour.rgb * F;", 3, FoamColour=g.vector("FoamColour", (0.62, 0.64, 0.62)), F=foam))
        g.output("ROUGHNESS", g.custom("return lerp(0.06, 0.65, F);", 1, F=foam))
        g.output("SPECULAR", g.scalar("Specular", 0.255))
        g.output("OPACITY", foam)
        g.output("NORMAL", g.custom("return normalize(float3((A.xy + B.xy) * Rough * (1 + 0.8 * Paint.g), 1));", 3, A=first, B=second, Rough=g.scalar("Rough", 0.55), Paint=(paint, "")))
        out = g.node("SingleLayerWaterMaterialOutput")
        g.link(g.custom("return V.rgb * 0.01;", 3, V=g.vector("Scatter", (0.030, 0.034, 0.024))), out, "ScatteringCoefficients")
        g.link(g.custom("return V.rgb * 0.01;", 3, V=g.vector("Absorb", (0.38, 0.25, 0.36))), out, "AbsorptionCoefficients")
        g.link(g.scalar("PhaseG", 0.2), out, "PhaseG")
        return g.finish()

    def sky(self):
        """Photographed clouds in real units, coloured from the horizon up, with the glow of the sun. The dome is what the sky light captures."""
        g = Graph(KIT + "Materials/M_RoomSky", shading_model=unreal.MaterialShadingModel.MSM_UNLIT, two_sided=True, is_sky=True)
        gap = g.link(g.node("WorldPosition"), g.node("Subtract"), "A")
        g.link(g.node("CameraPositionWS"), gap, "B")
        ray = g.link(gap, g.node("TruncateLWC"), "")
        way = g.custom("float3 D = normalize(Ray); D.z = max(D.z, Low + Fold * max(0, Low - D.z)); D = normalize(D);\nfloat S, C; sincos(Turn * 6.2832, S, C);\nreturn float3(D.x * C - D.y * S, D.x * S + D.y * C, D.z);", 3, Ray=ray, Turn=g.scalar("Turn", 0), Low=g.scalar("Low", 0.055), Fold=g.scalar("Fold", 0.25))
        photo = g.texture("Photo", load(KIT + "Textures/HDRI_OvercastDay"), way, "LINEAR_COLOR", "TextureSampleParameterCube")
        g.output("EMISSIVE_COLOR", g.custom("""float3 D = normalize(Ray);
float Up = saturate(D.z);
float3 Tint = lerp(Horizon.rgb, Zenith.rgb, pow(smoothstep(-0.02, 0.62, D.z), 0.55));
float Mean = 1.4;
float3 C = lerp(float3(Mean, Mean, Mean), Photo, Cover) * Nits * Tint;
float Near = saturate(dot(D, -SunWay.xyz));
C += Glow.rgb * (pow(Near, 6) * 0.16 + pow(Near, 40) * 0.45 + pow(Near, 700) * 1.6) * (0.35 + 0.65 * saturate(1.6 - 0.6 * Photo.g)) * smoothstep(-0.12, 0.05, D.z);
return min(C, Cap);""", 3, Ray=ray, Photo=photo, Horizon=g.vector("Horizon", (1, 1, 1)), Zenith=g.vector("Zenith", (1, 1, 1)), Glow=g.vector("Glow", (0, 0, 0)), SunWay=g.vector("SunWay", (0, 0, -1)),
                                            Nits=g.scalar("Nits", 1000), Cap=g.scalar("Cap", 20000), Cover=g.scalar("Cover", 1)))
        return g.finish()

    def cards(self, name, blend, **more):
        """Shared start of fire, smoke and sparks: an unlit card material and the inputs that place each card."""
        g = Graph(KIT + "Materials/" + name, shading_model=unreal.MaterialShadingModel.MSM_UNLIT, blend_mode=getattr(unreal.BlendMode, blend), two_sided=True, **more)
        local = g.node("LocalPosition", included_offsets=unreal.PositionIncludedOffsets.EXCLUDE_OFFSETS, local_origin=unreal.LocalPositionOrigin.PRIMITIVE)
        g.offset = g.link(local, g.node("Transform", transform_source_type=unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_LOCAL, transform_type=unreal.MaterialVectorCoordTransform.TRANSFORM_WORLD), "")
        gap = g.link(g.node("CameraPositionWS"), g.node("Subtract"), "A")
        g.link(g.node("ObjectPositionWS"), gap, "B")
        g.eye = g.link(gap, g.node("TruncateLWC"), "")
        g.uv, g.seed, g.paint, g.time = g.node("TextureCoordinate", coordinate_index=0), g.node("TextureCoordinate", coordinate_index=1), g.node("VertexColor"), g.node("Time")
        return g

    def flame(self):
        """Each card covers what is behind it as far as it is thick, instead of adding to it: five added cards are white wherever they overlap.
        The colour follows the heat, from a yellow-white core over orange tongues to dark red tips."""
        g = self.cards("M_RoomFlame", "BLEND_ALPHA_COMPOSITE")
        g.output("WORLD_POSITION_OFFSET", g.custom("""float3 To = normalize(float3(Eye.xy, 0.001)), Right = float3(-To.y, To.x, 0);
return Right * Off.x + To * Off.y + float3(0, 0, Off.z) - Off;""", 3, Off=g.offset, Eye=g.eye))
        lick = g.texture("Lick", self.noise, g.custom("return float2(UV.x * 0.42 + Seed.x * 7, UV.y * 0.36 + T * (0.55 + 0.25 * Seed.y) + Seed.y * 5);", 2, UV=g.uv, Seed=g.seed, T=g.time), "LINEAR_COLOR")
        fine = g.texture("Fine", self.noise, g.custom("return float2(UV.x * 0.95 - Seed.y * 3, UV.y * 0.7 + T * 1.05 + Seed.x * 9);", 2, UV=g.uv, Seed=g.seed, T=g.time), "LINEAR_COLOR")
        fire = g.custom("""float H = 1 - UV.y;
float X = (UV.x - 0.5) * 2 + (Lick.r - 0.5) * 1.5 * H + (Fine.g - 0.5) * 0.5 * H;
float Wide = 0.62 * pow(saturate(1 - H), 0.65) * smoothstep(-0.10, 0.22, H) + 0.02;
float Core = saturate(1 - abs(X) / Wide);
float Gone = H * 1.15 - 0.10 + (Lick.b - 0.55) * 0.9 + (Fine.r - 0.5) * 0.45;
float Thick = Core * 1.15 - saturate(Gone);
float Heat = saturate(Thick * 1.10 + (Fine.b - 0.5) * 0.40) * saturate(1.15 - 0.95 * H);
return float2(smoothstep(0.02, 0.42, Thick) * smoothstep(0.0, 0.07, H), Heat);""", 2, UV=g.uv, Lick=lick, Fine=fine)
        g.output("EMISSIVE_COLOR", g.custom("""float3 C = lerp(float3(0.045, 0.0032, 0.0004), float3(0.26, 0.052, 0.0045), smoothstep(0.02, 0.30, Fire.y));
C = lerp(C, float3(0.52, 0.185, 0.022), smoothstep(0.25, 0.58, Fire.y));
C = lerp(C, float3(0.88, 0.56, 0.17), smoothstep(0.55, 0.95, Fire.y));
return C * Fire.x * Nits * Balance.rgb;""", 3, Fire=fire, Nits=g.scalar("Nits", 60), Balance=g.vector("Balance", (1, 1, 1))))
        g.output("OPACITY", g.custom("return Fire.x * 0.78;", 1, Fire=fire))
        return g.finish()

    def smoke(self):
        g = self.cards("M_RoomSmoke", "BLEND_TRANSLUCENT")
        life = "float Age = frac(T * Speed + Seed.y + 0.03 * Seed.x);\n"        # the cards follow each other evenly, or a tall column falls apart into discs
        speed, spread = g.scalar("Speed", 0.05), g.vector("Drift", (3, 1, 9, 1.0))        # metres: sideways x and y, height, first size
        g.output("WORLD_POSITION_OFFSET", g.custom(life + """float3 To = normalize(Eye), Right = normalize(cross(float3(0, 0, 1), To)), Up = cross(To, Right);
float3 Path = float3(Drift.xy * pow(Age, 1.35), Drift.z * pow(Age, 0.85)) * 100;
float2 Own = float2(Seed.x, frac(Seed.y * 17.3));
Path.xy += (Own - 0.5) * Drift.w * 60 * (0.4 + 2.2 * Age);
float Size = Drift.w * (0.85 + Grow * Age) * 100;
float S, C; sincos((Own.y - 0.5) * 2.5 * Age + Seed.x * 6.28, S, C);
float2 Q = UV - 0.5; Q = float2(Q.x * C - Q.y * S, Q.x * S + Q.y * C);
return Path + (Right * Q.x - Up * Q.y) * Size - Off;""", 3, Off=g.offset, Eye=g.eye, UV=g.uv, Seed=g.seed, Part=g.paint, T=g.time, Speed=speed, Drift=spread, Grow=g.scalar("Grow", 2.6)))
        cloud = g.texture("Cloud", self.noise, g.custom("return UV * 0.6 + Seed * 7 + float2(0.006, 0.012) * T;", 2, UV=g.uv, Seed=g.seed, T=g.time), "LINEAR_COLOR")
        puff = g.custom(life + """float Body = smoothstep(0, 0.85, 1 - length(UV - 0.5) * 2);
return Body * smoothstep(0.10, 0.75, Cloud.r + 0.45 * Body - 0.15) * smoothstep(0, 0.10, Age) * pow(1 - Age, 1.2) * Amount;""", 1, UV=g.uv, Cloud=cloud, T=g.time, Speed=speed, Part=g.paint, Seed=g.seed, Amount=g.scalar("Amount", 0.35))
        fade = g.node("DepthFade", fade_distance_default=160.0)
        g.output("OPACITY", g.link(puff, fade, "Opacity"))
        g.output("EMISSIVE_COLOR", g.custom(life + "return lerp(Dark.rgb, Lit.rgb, saturate(0.25 + 0.75 * (1 - UV.y) * Cloud.b + 0.35 * Age)) + 0.6 * Fire.rgb * pow(1 - Age, 14);", 3, T=g.time, Speed=speed, Part=g.paint, Seed=g.seed, UV=g.uv, Cloud=cloud,
                                            Dark=g.vector("Dark", (60, 55, 50)), Lit=g.vector("Lit", (300, 260, 230)), Fire=g.vector("Fire", (0, 0, 0))))
        return g.finish()

    def embers(self):
        g = self.cards("M_RoomEmbers", "BLEND_ADDITIVE")
        life = "float Age = frac(T * Speed * (0.7 + 0.6 * Seed.y) + Seed.x * 13.7);\n"
        speed, spread = g.scalar("Speed", 0.22), g.vector("Drift", (1.2, 0.4, 5, 1.2))    # metres: sideways x and y, height, width at the start
        g.output("WORLD_POSITION_OFFSET", g.custom(life + """float3 To = normalize(Eye), Right = normalize(cross(float3(0, 0, 1), To)), Up = cross(To, Right);
float A = Seed.x * 47, B = Seed.y * 31;
float3 Path = float3(Drift.xy * Age * Age, Drift.z * pow(Age, 0.8) * (0.4 + 0.6 * Seed.y)) * 100;
Path.xy += float2(sin(A) , cos(A)) * sqrt(Seed.y) * Drift.w * 50 + float2(sin(T * 2.1 + B), cos(T * 1.7 + A)) * 22 * Age;
return Path + (Right * (UV.x - 0.5) - Up * (UV.y - 0.5)) * (1.4 + 1.6 * Seed.y) - Off;""", 3, Off=g.offset, Eye=g.eye, UV=g.uv, Seed=g.seed, T=g.time, Speed=speed, Drift=spread))
        g.output("EMISSIVE_COLOR", g.custom(life + "return float3(1, 0.30, 0.05) * Nits * saturate(1 - length(UV - 0.5) * 2) * saturate(length(Eye) * 0.005 - 0.5) * pow(1 - Age, 1.5) * (0.6 + 0.4 * sin(T * 9 + Seed.x * 50));", 3, UV=g.uv, Eye=g.eye, Seed=g.seed, T=g.time, Speed=speed,
                                            Nits=g.scalar("Nits", 80)))
        return g.finish()

    def burning(self):
        """Straw that a fire eats from one spot outwards ("Burnt" runs from 0 to 1): it browns, a red edge creeps through it, and what is behind that is black and sinks together."""
        g = Graph(KIT + "Materials/M_RoomBurning", two_sided=True, shading_model=unreal.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE)
        local = g.node("LocalPosition", included_offsets=unreal.PositionIncludedOffsets.EXCLUDE_OFFSETS, local_origin=unreal.LocalPositionOrigin.PRIMITIVE)
        cloud = g.texture("Cloud", self.noise, g.custom("return P.xy * 0.011 + P.z * float2(0.007, -0.009);", 2, P=local), "LINEAR_COLOR")
        front = g.custom("return Burnt * 1.45 - length((P - Start.xyz) * float3(1, 1, 0.55)) / Start.w - (Cloud.r - 0.5) * 0.55 - (Cloud.b - 0.5) * 0.22;", 1, P=local, Cloud=cloud,
                         Burnt=g.scalar("Burnt", 0), Start=g.vector("Start", (22, 20, 25, 95)))
        paint, colour, bump, orm = g.node("VertexColor"), g.texture("D", self.texture("T_ThatchCut_D"), None), g.texture("N", self.texture("T_ThatchCut_N"), None, "NORMAL"), g.texture("ORM", self.texture("T_ThatchCut_ORM"), None, "MASKS")
        dry = g.custom("return D * Tint.rgb * lerp(0.70, 1.30, Paint.r);", 3, D=colour, Tint=g.vector("Tint", (2.05, 1.72, 0.98)), Paint=paint)
        shown = g.custom("""float Edge = Burnt > 0 ? Front : -1;
float3 C = lerp(Dry, Dry * float3(0.42, 0.25, 0.13), smoothstep(-0.26, -0.02, Edge));
C = lerp(C, float3(0.010, 0.009, 0.008), smoothstep(-0.03, 0.05, Edge));
return lerp(C, float3(0.16, 0.15, 0.14), smoothstep(0.35, 0.95, Edge) * smoothstep(0.60, 0.75, Cloud.g) * 0.25);""", 3, Dry=dry, Front=front, Cloud=cloud, Burnt=g.scalar("Burnt", 0))
        g.output("BASE_COLOR", shown)
        g.output("NORMAL", bump)
        g.output("ROUGHNESS", g.link(orm, g.node("ComponentMask", r=False, g=True, b=False, a=False), ""))
        g.output("AMBIENT_OCCLUSION", g.link(orm, g.node("ComponentMask", r=True, g=False, b=False, a=False), ""))
        g.output("SUBSURFACE_COLOR", g.custom("return C * 0.35 * step(Front, 0);", 3, C=shown, Front=front))
        g.output("EMISSIVE_COLOR", g.custom("""if (Burnt <= 0) return float3(0, 0, 0);
float Line = exp(-pow((Front - 0.03) / 0.030, 2)) + 0.45 * smoothstep(0.02, 0.10, Front) * smoothstep(0.55, 0.05, Front) * smoothstep(0.60, 0.72, Cloud.b + 0.10 * sin(T * 1.7 + 40 * Cloud.r));
float Breath = 0.75 + 0.25 * sin(T * 3.1 + 30 * Cloud.g);
return float3(1.0, 0.17, 0.018) * Line * Breath * Nits;""", 3, Front=front, Cloud=cloud, T=g.node("Time"), Burnt=g.scalar("Burnt", 0), Nits=g.scalar("Nits", 20)))
        g.output("WORLD_POSITION_OFFSET", g.custom("return float3(0, 0, -0.42 * max(P.z, 0) * smoothstep(0.05, 0.75, Front) * step(0.001, Burnt));", 3, P=local, Front=front, Burnt=g.scalar("Burnt", 0)))
        return g.finish("NANITE")

    def person(self, name, textures):
        """One kind of material of people_assets.py once more, with the sieve: for a man who can stand between the camera and a fighter. He looks the same, only that he does not blink and no ward glows on him."""
        kind, nodes, skin = people_assets.KINDS[name], {}, {}
        if name == "skin":
            skin["subsurface_profile"] = load(people_assets.PROFILE)
        if kind["shading_model"]:
            skin["shading_model"] = getattr(unreal.MaterialShadingModel, kind["shading_model"])
        g = Graph(KIT + "Materials/M_RoomPerson" + name.title(), use_material_attributes=True, blend_mode=unreal.BlendMode.BLEND_MASKED, opacity_mask_clip_value=0.40, two_sided=kind["two_sided"], **skin)

        def find(source):
            base, _, channel = source.partition(".")
            if base not in nodes:
                if base == "UV":
                    nodes[base] = g.node("TextureCoordinate")
                elif base == "Mask":
                    nodes[base] = g.custom(people_assets.MASK, 3, RG=g.node("TextureCoordinate", coordinate_index=1), B=g.node("TextureCoordinate", coordinate_index=2))
                elif base in kind["scalars"]:
                    nodes[base] = g.scalar(base, kind["scalars"][base])
                elif base in kind["vectors"]:
                    nodes[base] = g.vector(base, kind["vectors"][base])[0]
                elif base in kind["slots"]:
                    nodes[base] = g.texture(base, textures[base], find(kind["at"][base]) if base in kind["at"] else None, {"D": "COLOR", "N": "NORMAL", "ORM": "MASKS"}[kind["slots"][base]])
                else:
                    size, code, inputs = kind["nodes"][base]
                    nodes[base] = g.custom(code, int(size[-1]), **{key: find(wanted) for key, wanted in inputs.items()})
            return (nodes[base], channel) if channel else nodes[base]

        gather = g.node("MakeMaterialAttributes")
        for target, source in kind["outputs"].items():
            if source not in ("Ward", "Face") and target != "OpacityMask":
                g.link(find(source), gather, target)
        g.link(self.sieve(g, find(kind["outputs"]["OpacityMask"]) if "OpacityMask" in kind["outputs"] else g.node("Constant", r=1.0)), gather, "OpacityMask")
        g.output("MATERIAL_ATTRIBUTES", gather)
        return g.finish("NANITE", "SKELETAL_MESH")

    # Instances ---------------------------------------------------------------------------------------------------------------
    def gives_way(self, worn, held, ours=()):
        """For the materials that a man wears and those of the pieces in his hands: each as it is -> its copy that lets the camera see through (AHataRoomPerson::GivesWay)."""
        art, made = "/Game/Hata/Materials/", {}
        for name in worn:
            item, copy = self.cast[name], "MI_RoomPerson_%s_Fade" % name[3:]
            if copy not in self.done:
                kind, textures = item["kind"], {slot: load(path) for slot, path in item["textures"].items()}
                self.parent("Person" + kind.title(), lambda: self.person(kind, textures), (people_assets.KINDS[kind], people_assets.MASK), "person", "sieve")
                self.done[copy] = self.instance(copy, "M_RoomPerson" + kind.title(), item["scalars"], item["vectors"], textures, **({"two_sided": True} if item["two_sided"] else {}))
            made[load(art + name)] = self.done[copy]
        made.update({load(art + name): self.named(name, None, True) for name in held})
        made.update({self.named(name): self.named(name, None, True) for name in ours})        # a mesh of a room kit wears the materials of the rooms
        return made

    def instance(self, name, parent, scalars=(), vectors=(), textures=(), folder="Materials/", fades=False, **overrides):
        look = hashlib.sha256(repr((parent, sorted(dict(scalars).items()), sorted((k, list(v)) for k, v in dict(vectors).items()), sorted((k, v.get_path_name()) for k, v in dict(textures).items()),
                                    fades, sorted((k, str(v)) for k, v in overrides.items()))).encode()).hexdigest()
        made = obtain(KIT + folder + name, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        if unreal.EditorAssetLibrary.get_metadata_tag(made, "HataMadeFrom") == look:
            return made
        self.edit.clear_all_material_instance_parameters(made)
        self.edit.set_material_instance_parent(made, load(KIT + "Materials/" + parent))
        for key, value in dict(scalars).items():
            self.edit.set_material_instance_scalar_parameter_value(made, key, float(value))
        for key, value in dict(vectors).items():
            self.edit.set_material_instance_vector_parameter_value(made, key, unreal.LinearColor(*(list(value) + [0.0] * (4 - len(value)))))
        for key, value in dict(textures).items():
            self.edit.set_material_instance_texture_parameter_value(made, key, value)
        if fades:
            self.edit.set_material_instance_static_switch_parameter_value(made, "Fades", True)
        base = unreal.MaterialInstanceBasePropertyOverrides()
        for key, value in overrides.items():
            base.set_editor_property("override_" + key, True)
            base.set_editor_property(key, value)
        made.set_editor_property("base_property_overrides", base)
        self.edit.update_material_instance(made)
        unreal.EditorAssetLibrary.set_metadata_tag(made, "HataMadeFrom", look)
        return made

    def surfaces(self):
        """One instance for every material that a kit, a mesh of a room or a room file asks for, with the numbers of SourceArt/materials.json."""
        self.cast = {item["path"].rsplit("/", 1)[1]: item for item in make_plan(ROOT)["materials"]}
        art = {name: item for name, item in self.cast.items() if "Sakichi" not in name}
        source = json.loads((ROOT / "SourceArt" / "materials.json").read_text(encoding="utf-8"))["materials"]
        self.known = {}
        for name, item in art.items():
            self.known[name] = dict(source[name], slots={slot: path.rsplit("/", 1)[1] for slot, path in item["textures"].items()})
        # A kit may take a material "from" another kit that is read after it, so whoever has to wait goes to the end of the line.
        line, waited = list(self.shared["materials"].items()), 0
        while line:
            name, entry = line.pop(0)
            if "from" in entry and entry["from"] not in self.known:
                waited += 1
                if waited > len(line):
                    raise RuntimeError("the material %s is made from %s, which nobody describes" % (name, entry["from"]))
                line.append((name, entry))
                continue
            waited = 0
            base = dict(self.known[entry["from"]]) if "from" in entry else dict(slots=entry["textures"], roughness_scale=1.0)
            self.known[name] = dict(base, **{k: v for k, v in entry.items() if k not in ("from", "textures")})
        asked = room_plan.materials_in_use()
        for name in sorted(asked & self.known.keys()):
            self.surface_instance("MI_Room_" + name[3:], self.known[name])
        # A changed material must reach its copies too, whether or not their mesh is imported or their room is built this time.
        for mesh in [None] + list(self.shared["wind"]):
            for name in self.known:
                for fades in (False, True):
                    if (mesh or fades) and unreal.EditorAssetLibrary.does_asset_exist(KIT + "Materials/" + self.called(name, mesh, fades)):
                        self.named(name, mesh, fades)

    def surface_instance(self, name, m, wind=None, fades=False):
        slots, glow = m["slots"], m.get("emission", [0, 0, 0, 0])
        scalars = {"RoughnessScale": m["roughness_scale"], "NormalStrength": m["normal_strength"] if "N" in slots else 0, "ToneVariation": m["tone_variation"], "Metallic": m.get("metallic", -1.0),
                   "WornAmount": 1.0 if "worn" in m else 0.0, "Translucency": m.get("translucent", 0.0), "EmissionPower": glow[3], "HasColourMap": float("D" in slots),
                   "HasSurfaceMap": float("ORM" in slots), "Vary": m.get("vary", 0.12)}
        if wind:
            scalars.update(WindSway=wind[0], WindHeight=wind[1], WindFlutter=0.9 if m.get("alpha") else 0.0)
            if m.get("translucent"):
                scalars.update(Soft=wind[2], Translucency=wind[3])
            if len(wind) > 4 and (wind[5] > 0 or m.get("two_sided")):          # a pole that carries its cloth on a crossbar does not flap with it
                scalars.update(WindFlap=wind[4], WindReach=wind[5])
        overrides = {}
        if m.get("two_sided"):
            overrides["two_sided"] = True
        if m.get("alpha") or fades:
            overrides["blend_mode"] = unreal.BlendMode.BLEND_MASKED
        if m.get("translucent"):
            overrides["shading_model"] = unreal.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE
        return self.instance(name, "M_RoomSurface", scalars, {"Tint": m["tint"], "WornColour": m.get("worn", [0, 0, 0]), "EmissionColour": glow[:3]}, {slot: self.texture(t) for slot, t in slots.items()}, fades=fades, **overrides)

    def called(self, name, mesh=None, fades=False):
        """What named() calls the material. The copies of B and C bear their letter, because each may have a wind of its own."""
        plant = mesh[3:-2].replace("Room", "") + mesh[-1].replace("A", "") + "_" if mesh in self.shared["wind"] else ""
        return "MI_Room_%s%s%s" % (plant, name[3:], "_Fade" if fades else "")

    def named(self, name, mesh=None, fades=False):
        """The room material for an art material name. Plants that move get a copy with their own wind, and things in the fighting area one that lets the camera see through."""
        wind = self.shared["wind"].get(mesh)
        made = self.called(name, mesh, fades)
        if not wind and not fades:
            return load(KIT + "Materials/" + made)
        if made not in self.done:
            self.done[made] = self.surface_instance(made, self.known[name], wind, fades)
        return self.done[made]

    def ground_instance(self, room, folder):
        spec, vectors, textures = room["ground"], {}, {}
        for slot, name in zip(("Base", "A", "B", "C"), spec["layers"]):
            s = self.shared["surfaces"][name]
            vectors["Tint" + slot] = list(s["tint"]) + [1 / s["tile"]]
            vectors["Look" + slot] = [s["rough"], s["normal"], 0, 0]
            for kind in ("D", "N", "ORM"):
                textures[kind + slot] = self.texture("T_%s_%s" % (s["texture"], kind))
        vectors["ForestFrom"] = spec.get("forest_from", [26, 62]) + [0, 0]
        vectors["Forest"] = spec.get("forest", [0.045, 0.055, 0.028]) + [spec.get("forest_amount", 1.0)]
        return self.instance("MI_Ground_" + room["id"].replace("room_", ""), "M_RoomGround", {"Loose": spec["loose"]} if "loose" in spec else {}, vectors, textures, folder)


class Kit:
    """Shared meshes and textures of the rooms."""

    def __init__(self, shared, again):
        self.shared, self.again, self.assets, self.library = shared, again, unreal.EditorAssetLibrary, room_plan.Library()
        self.manager = unreal.InterchangeManager.get_interchange_manager_scripted()
        unreal.SystemLibrary.execute_console_command(None, "Interchange.FeatureFlags.Import.FBX 1")

    def textures(self):
        files = sorted((ROOT / "SourceArt" / "rooms" / "textures").glob("T_*")) + sorted((ROOT / "SourceArt" / "hdri").glob("*.hdr"))
        made = {path: hashlib.sha256(path.read_bytes()).hexdigest() for path in files}
        if not self.again:
            tag = lambda place: self.assets.get_metadata_tag(load(place), "HataMadeFrom") if self.assets.does_asset_exist(place) else ""
            files = [path for path in files if tag(KIT + "Textures/" + path.stem) != made[path]]
        tasks = []
        for path in files:
            task = unreal.AssetImportTask()
            for name, value in (("filename", str(path)), ("destination_path", KIT + "Textures"), ("destination_name", path.stem), ("automated", True), ("replace_existing", True), ("save", False)):
                task.set_editor_property(name, value)
            tasks.append(task)
        unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
        kinds = {"D": ("TC_DEFAULT", True, "TEXTUREGROUP_WORLD"), "N": ("TC_NORMALMAP", False, "TEXTUREGROUP_WORLD_NORMAL_MAP"), "ORM": ("TC_MASKS", False, "TEXTUREGROUP_WORLD"), "RoomNoise": ("TC_DEFAULT", False, "TEXTUREGROUP_WORLD")}
        for path in files:
            texture = load(KIT + "Textures/" + path.stem)
            self.assets.set_metadata_tag(texture, "HataMadeFrom", made[path])
            if path.suffix == ".hdr":
                if not isinstance(texture, unreal.TextureCube):
                    raise RuntimeError("%s was imported as %s, not as a cube map" % (path.name, texture.get_class().get_name()))
                texture.set_editor_property("max_texture_size", 1024)
                continue
            compression, srgb, group = kinds[path.stem.rsplit("_", 1)[1]]
            for name, value in (("compression_settings", getattr(unreal.TextureCompressionSettings, compression)), ("lod_group", getattr(unreal.TextureGroup, group)), ("srgb", srgb)):
                texture.set_editor_property(name, value)
            if path.stem.endswith("Leaf_D"):            # keeps thin leaves from vanishing in the distance
                texture.set_editor_property("do_scale_mips_for_alpha_coverage", True)
                texture.set_editor_property("alpha_coverage_thresholds", unreal.Vector4(0, 0, 0, 0.33))

    def pipeline(self):
        """The importer's own settings, minus levels of detail: these copies use Nanite."""
        pipeline = Importer.mesh_pipeline(None, dict(skeletal=False))
        pipeline.get_editor_property("common_meshes_properties").set_editor_property("import_lods", False)
        pipeline.get_editor_property("mesh_pipeline").set_editor_property("distance_field_resolution_scale", 0.0)
        pipeline.get_editor_property("material_pipeline").set_editor_property("import_materials", False)
        return pipeline

    def bring(self, path, folder, pipelines):
        parameters = unreal.ImportAssetParameters()
        for name, value in (("is_automated", True), ("replace_existing", True), ("override_pipelines", [unreal.SoftObjectPath(p.get_path_name()) for p in pipelines])):
            parameters.set_editor_property(name, value)
        if self.assets.does_asset_exist(folder + path.stem):
            unreal.HataRoomKit.cheapen_mesh(load(folder + path.stem))
        source = unreal.InterchangeManager.create_source_data(str(path))
        if not self.manager.can_translate_source_data(source):
            raise RuntimeError("Interchange cannot read %s" % path)
        self.manager.import_asset(folder.rstrip("/"), source, parameters)
        mesh = load(folder + path.stem)
        mesh.get_editor_property("asset_import_data").set_pipelines([pipelines[-1]])
        return mesh

    def source(self, name):
        entry = self.library.meshes[name]
        path = ROOT / "SourceArt" / ("rooms/fbx" if entry["kit"] else "fbx") / (name + ".fbx")
        return path, hashlib.sha256(path.read_bytes() + str(FORMAT).encode()).hexdigest()

    def stale(self, name, materials):
        """Whether a mesh must be imported: its file is another one, or its slots ask for other materials than it has."""
        place = KIT + "Meshes/" + name
        if self.again or not self.assets.does_asset_exist(place) or self.assets.get_metadata_tag(load(place), "HataMadeFrom") != self.source(name)[1]:
            return True
        return any(slot.get_editor_property("material_interface") != look for slot, look in zip(load(place).get_editor_property("static_materials"), self.looks(load(place), materials, name)))

    def looks(self, mesh, materials, name):
        return [materials.named(str(slot.get_editor_property("imported_material_slot_name")).split(".")[0], name) for slot in mesh.get_editor_property("static_materials")]

    def meshes(self, materials, names):
        repair = name_repair()
        for name in names:
            entry = self.library.meshes[name]
            path, made = self.source(name)
            mesh = self.bring(path, KIT + "Meshes/", [repair, self.pipeline()])
            looks = self.looks(mesh, materials, name)
            leafy = any(self.shared["wind"].get(name) or "Leaf" in m or "Grass" in m for m in entry["materials"])
            if not unreal.HataRoomKit.set_nanite(mesh, looks, True, leafy, 1.0 if entry["size"][0] < 30 and not leafy else 0.35):
                raise RuntimeError("Nanite could not be set on " + name)
            found = [slot.get_editor_property("material_interface") for slot in mesh.get_editor_property("static_materials")]
            if not all(m and m.get_path_name().startswith(KIT) for m in found):
                raise RuntimeError("%s has slots without a room material" % name)
            box = mesh.get_bounding_box()
            size = box.get_editor_property("max") - box.get_editor_property("min")
            if any(abs(a - b * 100) > max(1.0, b) for a, b in zip((size.x, size.y, size.z), entry["size"])):
                raise RuntimeError("%s is %s cm instead of %s m" % (name, size, entry["size"]))
            hulls = len(mesh.get_editor_property("body_setup").get_editor_property("agg_geom").get_editor_property("convex_elems"))
            if hulls != entry["hulls"]:
                raise RuntimeError("%s has %d collision hulls instead of %d" % (name, hulls, entry["hulls"]))
            self.assets.set_metadata_tag(mesh, "HataMadeFrom", made)

    def plain(self, path, folder, materials, nanite, walkable, field, extra):
        """Imports one generated .glb and finishes it. A mesh made from the same file with the same settings stays as it is."""
        made = hashlib.sha256(path.read_bytes() + repr((FORMAT, [m.get_path_name() for m in materials], nanite, walkable, field, extra)).encode()).hexdigest()
        if not self.again and self.assets.does_asset_exist(folder + path.stem):
            mesh = load(folder + path.stem)
            if self.assets.get_metadata_tag(mesh, "HataMadeFrom") == made and all(mesh.get_material(k) == m for k, m in enumerate(materials)):
                return mesh
        mesh = self.bring(path, folder, [self.pipeline()])
        if not unreal.HataRoomKit.finish_mesh(mesh, materials, nanite, walkable, field, extra):
            raise RuntimeError("could not finish " + path.stem)
        self.assets.set_metadata_tag(mesh, "HataMadeFrom", made)
        return mesh


class Builder:
    def __init__(self, shared, materials, kit):
        self.shared, self.materials, self.kit = shared, materials, kit
        self.actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
        self.cube = load("/Engine/BasicShapes/Cube")

    def spawn(self, cls, at=(0, 0, 0), pitch=0.0, yaw=0.0, label=None):
        actor = self.actors.spawn_actor_from_class(cls, unreal.Vector(*at), unreal.Rotator(roll=0.0, pitch=pitch, yaw=yaw))
        if actor is None:
            raise RuntimeError("could not spawn %s" % cls)
        if label:
            actor.set_actor_label(label)
        return actor

    def build(self, name):
        plan = json.loads((BAKED / name / "plan.json").read_text())
        short = name.replace("room_", "")
        folder = KIT + "Rooms/" + short + "/"
        ground = self.materials.ground_instance(plan, "Rooms/" + short + "/")
        meshes = {}
        for part in plan["meshes"]:
            path, wet = BAKED / name / ("SM_%s_%s.glb" % (short, part)), part.startswith("water")
            look = self.water(plan["water"][int(part[5:])], short, part) if wet else ground
            meshes[part] = self.kit.plain(path, folder, [look], not wet, not wet, 0.0 if part == "far" else 0.7, 0.0)
        # The map is built in the light of the first step of its dawn, if it has one.
        light = self.lighting(room_plan.at_dawn(plan["light"], "dawn_1") if "dawn_1" in plan["light"] else plan["light"], short)
        unreal.EditorAssetLibrary.save_directory(KIT.rstrip("/"), only_if_is_dirty=True, recursive=True)      # a new map drops what is not on disk

        level = unreal.EditorLoadingAndSavingUtils.new_blank_map(False)
        for part, mesh in meshes.items():
            actor = self.spawn(unreal.StaticMeshActor, label="Ground_" + part)
            body = actor.static_mesh_component
            body.set_static_mesh(mesh)
            body.set_collision_profile_name("NoCollision" if part.startswith("water") else "BlockAll")
            if part == "far":
                body.set_editor_property("affect_distance_field_lighting", False)
                body.set_editor_property("cast_shadow", bool(plan["light"].get("far_shadow", False)))
            if part.startswith("water"):
                body.set_editor_property("cast_shadow", False)
            actor.set_editor_property("tags", ["HataWater" if part.startswith("water") else "HataGround"])
        self.scatter([p for p in plan["parts"] if "burns" not in p and "swings" not in p])
        self.walls(plan["walls"])
        self.marks(plan["markers"])
        self.light_up(light, plan)
        self.effects(plan["effects"], light, short)
        self.march(plan.get("march", []))
        self.people(plan["people"])
        self.burns([p for p in plan["parts"] if "burns" in p], light, short)
        self.leaves([p for p in plan["parts"] if "swings" in p])
        if not unreal.EditorLoadingAndSavingUtils.save_map(level, plan["map"]):
            raise RuntimeError("could not save " + plan["map"])
        unreal.log("HATA_ROOMS built %s with %d parts" % (plan["map"], len(plan["parts"])))

    def water(self, item, short, part):
        look = dict(item.get("look", {}))
        return self.materials.instance("MI_%s_%s" % (short, part), "M_RoomWater", {k: v for k, v in look.items() if not isinstance(v, list)}, {k: v for k, v in look.items() if isinstance(v, list)}, {}, "Rooms/" + short + "/")

    def scatter(self, parts):
        holders = {}
        for number, ((group, mesh, solid, shadow, cull, slender, fades, cover, rail, mats), items) in enumerate(room_plan.grouped(parts).items()):
            if group not in holders:
                holders[group] = self.spawn(unreal.HataRoomScatter, label="Scatter_" + group)
                for name, chapter in zip(("from_chapter", "until_chapter"), items[0].get("chapters", ())):
                    holders[group].set_editor_property(name, chapter)
                for name, flags in zip(("needs", "blocks"), items[0].get("story", ())):
                    holders[group].set_editor_property(name, flags)
            asset, change = load(KIT + "Meshes/" + mesh), json.loads(mats)
            looks = []
            if change or fades:
                for slot in asset.get_editor_property("static_materials"):
                    own = str(slot.get_editor_property("imported_material_slot_name")).split(".")[0]
                    looks.append(self.materials.named(change.get(own, own), mesh, fades) if own in change or fades else None)
            where = [unreal.Transform(location=world(*p["at"]), rotation=unreal.Rotator(roll=p["rot"][2], pitch=p["rot"][0], yaw=p["rot"][1]), scale=unreal.Vector(*p["s"])) for p in items]
            made = holders[group].add_group("%s_%d" % (mesh, number), asset, where, looks, "BlockAll" if solid else "NoCollision", cull, shadow, True)
            if made is None or made.get_instance_count() != len(items):
                raise RuntimeError("%s was not placed" % mesh)
            if mesh in self.shared["lumen"]["without"]:
                made.set_editor_property("affect_dynamic_indirect_lighting", False)
            if cover or rail:
                made.set_editor_property("component_tags", [COVER])
            if slender:       # the camera slides past posts and stems instead of jumping forward
                made.set_collision_response_to_channel(unreal.CollisionChannel.ECC_CAMERA, unreal.CollisionResponseType.ECR_IGNORE)

    def walls(self, walls):
        holder = self.spawn(unreal.HataRoomScatter, label="Boundary")
        holder.set_editor_property("tags", ["HataBoundary"])
        where = [unreal.Transform(location=world(x, y, z), rotation=unreal.Rotator(roll=0, pitch=0, yaw=yaw), scale=unreal.Vector(l, t, h)) for x, y, z, yaw, l, t, h in walls]
        holder.add_group("Walls", self.cube, where, [], "BlockAll", 0.0, False, False)

    def marks(self, markers):
        kinds = {"PlayerStart": "PLAYER_START", "EnemySpawn": "ENEMY_SPAWN", "Door": "DOOR", "Clue": "CLUE", "Npc": "NPC", "Reward": "REWARD", "Post": "POST", "Listen": "LISTEN", "Look": "LOOK", "Cover": "COVER", "Point": "POINT"}
        for kind, name, order, radius, x, y, z, yaw in markers:
            marker = self.spawn(unreal.HataMarker, (x * 100, y * 100, z * 100), yaw=yaw, label="%s_%s" % (kind, name or order))
            # The enum and the actor would share one Python name, so the enum is taken from the property.
            for key, value in (("kind", getattr(type(marker.get_editor_property("kind")), kinds[kind])), ("id", name), ("order", order), ("radius", radius * 100.0)):
                marker.set_editor_property(key, value)

    def march(self, files):
        spec = self.shared["march"]
        for number, item in enumerate(files):
            column = self.spawn(unreal.HataRoomMarch, label="March_%d" % number)
            column.set_editor_property("way", [unreal.Vector(x * 100, y * 100, z * 100) for x, y, z in item["way"]])
            column.set_editor_property("speed", spec["speed"] * 100.0)
            column.set_editor_property("stride_seconds", spec["stride"])
            column.set_editor_property("leaves", item.get("leaves", False))
            for what in ("needs", "blocks"):
                column.set_editor_property(what, item.get(what, []))
            for k, (who, starts) in enumerate(zip(item["who"], item["starts"])):
                if starts:
                    column.add_file([load(KIT + "Meshes/" + mesh) for mesh in march_poses(who, self.kit.library)], [s * 100 for s in starts], (0.37 * k + 0.21 * number) % 1.0, item.get("shadow", True))

    def people(self, people):
        own, worn = room_plan.room_clips(), json.loads((ROOT / "SourceArt" / "asset_manifest.json").read_text(encoding="utf-8"))
        for number, p in enumerate(people):
            tall = 85.0 * p["s"]                            # his root is the middle of his trunk
            person = self.spawn(unreal.HataRoomPerson, (p["at"][0] * 100, p["at"][1] * 100, p["at"][2] * 100 + tall), yaw=p["face"], label="Person_%d_%s" % (number, p["who"]))
            person.set_actor_scale3d(unreal.Vector(p["s"], p["s"], p["s"]))
            person.body.set_editor_property("skeletal_mesh_asset", load(PEOPLE + "SK_" + p["who"]))
            person.set_editor_property("seed", number * 1.7 + 0.4)
            if p["does"] in own:
                person.set_editor_property("loop", load(KIT + "Anim/A_room_" + p["does"]))
            else:
                person.set_editor_property("does", p["does"])
            for what in ("alarm", "needs", "blocks"):
                if p[what]:
                    person.set_editor_property(what, p[what])
            for what in ("holds", "left"):
                if p[what]:
                    person.set_editor_property(what, load(KIT + "Meshes/" + p[what]))
            clip = lambda name: load(KIT + "Anim/A_room_" + name if name in own else "/Game/Hata/Anim/A_" + name)
            person.set_editor_property("returns", p["returns"])
            if p["then"]:
                then = p["then"]
                person.set_editor_property("there", unreal.Transform(location=(then["at"][0] * 100, then["at"][1] * 100, then["at"][2] * 100 + tall), rotation=unreal.Rotator(roll=0, pitch=0, yaw=then["face"])))
                for key, value in (("moment", then["when"]), ("not_before", then["hidden"]), ("there_trunk", then["post"] * 100.0), ("pushes", bool(then["pushes"]))):
                    person.set_editor_property(key, value)
                if then["does"] != p["does"]:
                    person.set_editor_property("there_loop", clip(then["does"]))
                if then["pushes"]:
                    person.set_editor_property("steps", clip(then["pushes"]))
            if p["fades"]:
                of = self.kit.library.meshes
                held = {m for piece in room_plan.pieces(p["does"]) for m in of[piece]["materials"]}
                ours = [m for what in ("holds", "left") if p[what] for m in of[p[what]]["materials"]]
                person.set_editor_property("gives_way", self.materials.gives_way(worn["SK_" + p["who"]]["materials"], sorted(held), ours))
            if p["post"]:
                person.trunk.set_capsule_size(p["post"] * 100 / p["s"], 85.0)
            else:
                person.trunk.set_collision_profile_name("NoCollision")

    def leaves(self, parts):
        """The leaves of gates that open while one looks. Each is an actor of its own, with the mesh as its root: its pivot is its hinge."""
        for number, p in enumerate(parts):
            leaf = self.spawn(unreal.HataRoomLeaf, [v * 100 for v in p["at"]], yaw=p["rot"][1], label="Leaf_%d" % number)
            leaf.set_actor_scale3d(unreal.Vector(*p["s"]))
            leaf.leaf.set_static_mesh(load(KIT + "Meshes/" + p["mesh"]))
            for key, value in (("moment", p["swings"]["when"]), ("opens", float(p["swings"]["by"])), ("seconds", float(p["swings"]["seconds"]))):
                leaf.set_editor_property(key, value)

    def burns(self, parts, light, short):
        """Straw for the fires that are lit while the room is fought over. It waits for the news about its point; until then only the straw is there."""
        if not parts:
            return
        folder, scale, sky = "Rooms/" + short + "/", 2.0 ** (light["ev"] - 3.0), light["fog"]["luminance"]
        make = self.materials.instance
        flame = make("MI_BurnsFlame_" + short, "M_RoomFlame", {"Nits": 0.8 * light.get("flame", 30.0) * scale}, {"Balance": [v * w for v, w in zip(light.get("flame_tint", [1, 1, 1]), (1.0, 0.76, 0.45))]}, {}, folder)
        smoke = make("MI_BurnsSmoke_" + short, "M_RoomSmoke", {"Amount": 0.0, "Speed": 0.13, "Grow": 2.2}, {"Dark": [v * 0.03 for v in sky], "Lit": [v * scale for v in (0.62, 0.36, 0.20)], "Fire": [v * scale for v in (5.0, 1.3, 0.22)], "Drift": [1.0, 0.4, 5.2, 0.62]}, {}, folder)
        embers = make("MI_BurnsEmbers_" + short, "M_RoomEmbers", {"Nits": 42 * scale, "Speed": 0.32}, {"Drift": [0.6, 0.2, 2.6, 0.7]}, {}, folder)
        straw = make("MI_Burns_" + short, "M_RoomBurning", {"Nits": 26 * scale}, {}, {}, folder)
        for number, p in enumerate(parts):
            blaze = self.spawn(unreal.HataRoomBlaze, [v * 100 for v in p["at"]], yaw=p["rot"][1], label="Burns_%d" % number)
            blaze.set_actor_scale3d(unreal.Vector(*p["s"]))
            mesh = load(KIT + "Meshes/" + p["mesh"])
            blaze.straw.set_static_mesh(mesh)
            for slot, own in enumerate(mesh.get_editor_property("static_materials")):
                if str(own.get_editor_property("imported_material_slot_name")).startswith("MI_StrawGold"):
                    if slot:
                        raise RuntimeError("%s: the straw must be its first material" % p["mesh"])
                    blaze.straw.set_material(slot, straw)
            for part in (blaze.first_flames, blaze.next_flames, blaze.last_flames):
                part.set_static_mesh(load(KIT + "Meshes/SM_RoomFx_Flame"))
                part.set_material(0, flame)
            for part, kind, look in ((blaze.smoke, "Smoke", smoke), (blaze.embers, "Embers", embers)):
                part.set_static_mesh(load(KIT + "Meshes/SM_RoomFx_" + kind))
                part.set_material(0, look)
            burns = p["burns"]
            for key, value in (("point", unreal.Vector(burns["point"][0] * 100, burns["point"][1] * 100, p["at"][2] * 100)), ("lumens", float(burns["lumens"])), ("size", float(burns["size"])),
                               ("smoke_amount", float(burns["smoke"])), ("seed", number * 1.7 + 0.3)):
                blaze.set_editor_property(key, value)

    # Light -------------------------------------------------------------------------------------------------------------------
    def merged(self, spec):
        """The preset with the room's own changes."""
        light = json.loads(json.dumps(self.shared["light"][spec["preset"]]))
        for key, value in spec.items():
            if isinstance(value, dict) and isinstance(light.get(key), dict):
                light[key].update(value)
            else:
                light[key] = value
        return light

    def dawn(self, spec, seen):
        """The steps from night to morning as an actor that glides from one to the next. `seen` are the actors that it changes."""
        steps = []
        for step in room_plan.dawn_steps(spec):
            light, made = self.merged(room_plan.at_dawn(spec, step)), unreal.HataRoomLight()
            sky, sun, fog = light.get("sky") or {}, light.get("sun") or {}, light["fog"]
            colour = lambda values: unreal.LinearColor(*(values or [0.0, 0.0, 0.0]))
            for key, value in (("sky_nits", sky.get("nits", 0.0)), ("sky_cap", sky.get("cap", 0.0)), ("sky_horizon", colour(sky.get("horizon"))), ("sky_zenith", colour(sky.get("zenith"))), ("sky_glow", colour(sky.get("glow"))),
                               ("sky_scale", light.get("sky_scale", 1.0)), ("sun_lux", sun.get("lux", 0.0)), ("sun_temperature", sun.get("temperature", 6500.0)), ("sun_pitch", sun.get("pitch", -30.0)), ("sun_yaw", sun.get("yaw", 0.0)),
                               ("fog_density", fog["density"]), ("fog_luminance", colour(fog["luminance"])), ("fog_glow", colour(fog["glow"])), ("exposure", light["ev"]), ("warmth", light["warmth"]), ("lamps", light.get("lamps", 1.0))):
                made.set_editor_property(key, float(value) if isinstance(value, (int, float)) else value)
            steps.append(made)
        actor = self.spawn(unreal.HataRoomDawn, label="Dawn")
        actor.set_editor_property("steps", steps)
        for key, other in seen.items():
            actor.set_editor_property(key, other)
        unreal.log("HATA_ROOMS a dawn of %d steps" % len(steps))

    def lighting(self, spec, short):
        """The merged light, and the sky material for it."""
        light = self.merged(spec)
        sky, sun = light.get("sky"), light.get("sun")
        if sky:
            way = unreal.MathLibrary.get_forward_vector(unreal.Rotator(roll=0, pitch=sun["pitch"], yaw=sun["yaw"]))
            light["dome"] = self.materials.instance("MI_Sky_" + short, "M_RoomSky", {"Nits": sky["nits"], "Cap": sky["cap"], "Turn": sky["turn"], "Cover": sky["cover"], **({"Low": sky["low"], "Fold": 1.0} if "low" in sky else {})},
                                                    {"Horizon": sky["horizon"], "Zenith": sky["zenith"], "Glow": sky["glow"], "SunWay": [way.x, way.y, way.z]},
                                                    {"Photo": load(KIT + "Textures/HDRI_" + sky["hdri"])}, "Rooms/" + short + "/")
        return light

    def light_up(self, light, plan):
        seen = {}                                # what a dawn changes later on
        if light.get("sky"):
            dome = seen["dome"] = self.spawn(unreal.StaticMeshActor, label="Sky")
            dome.set_actor_scale3d(unreal.Vector(2600, 2600, 2600))
            body = dome.static_mesh_component
            body.set_static_mesh(load("/Engine/BasicShapes/Sphere"))
            body.set_material(0, light["dome"])
            body.set_collision_profile_name("NoCollision")
            for key in ("cast_shadow", "affect_dynamic_indirect_lighting", "affect_distance_field_lighting"):
                body.set_editor_property(key, False)
            seen["sky_light"] = self.spawn(unreal.HataRoomSky, (0, 0, 800), label="SkyLight")
            sky = seen["sky_light"].light_component
            sky.set_mobility(unreal.ComponentMobility.MOVABLE)
            for key, value in (("real_time_capture", True), ("source_type", unreal.SkyLightSourceType.SLS_CAPTURED_SCENE), ("sky_distance_threshold", 60000.0), ("intensity", light.get("sky_scale", 1.0)),
                               ("lower_hemisphere_is_black", True), ("cubemap_resolution", 128)):
                sky.set_editor_property(key, value)
        sun = light.get("sun")
        if sun:
            seen["sun"] = self.spawn(unreal.DirectionalLight, (0, 0, 1000), sun["pitch"], sun["yaw"], "Sun")
            lamp = seen["sun"].light_component
            lamp.set_mobility(unreal.ComponentMobility.MOVABLE)
            for key, value in (("intensity", sun["lux"]), ("use_temperature", True), ("temperature", sun["temperature"]), ("light_source_angle", sun["angle"]), ("dynamic_shadow_distance_movable_light", 12000.0),
                               ("atmosphere_sun_light", False), ("contact_shadow_length", 0.0)):
                lamp.set_editor_property(key, value)
        air = light["fog"]
        seen["fog"] = self.spawn(unreal.ExponentialHeightFog, (0, 0, air.get("z", 0.0) * 100), label="Fog")
        fog = seen["fog"].component
        for key, value in (("fog_density", air["density"]), ("fog_height_falloff", air["falloff"]), ("fog_inscattering_luminance", unreal.LinearColor(*air["luminance"])), ("fog_max_opacity", air["max"]),
                           ("start_distance", air["start"] * 100.0), ("directional_inscattering_luminance", unreal.LinearColor(*air["glow"])), ("directional_inscattering_exponent", air.get("tight", 7.0)),
                           ("directional_inscattering_start_distance", 1500.0)):
            fog.set_editor_property(key, value)
        if "low" in air:                         # a second layer that fills the valleys and leaves the room clear
            low = unreal.ExponentialHeightFogData()
            for key, value in (("fog_density", air["low"]["density"]), ("fog_height_falloff", air["low"]["falloff"]), ("fog_height_offset", air["low"]["z"] * 100.0)):
                low.set_editor_property(key, float(value))
            fog.set_editor_property("second_fog_data", low)
        if air.get("volumetric"):
            for key, value in (("enable_volumetric_fog", True), ("volumetric_fog_extinction_scale", float(air["volumetric"])), ("volumetric_fog_scattering_distribution", 0.4), ("volumetric_fog_distance", 5000.0)):
                fog.set_editor_property(key, value)
        look = seen["look"] = self.spawn(unreal.PostProcessVolume, label="Look")
        look.set_editor_property("unbound", True)
        settings = look.get_editor_property("settings")
        for key, value in (("auto_exposure_method", unreal.AutoExposureMethod.AEM_HISTOGRAM), ("auto_exposure_min_brightness", light["ev"] - light.get("ev_range", 0.25)),
                           ("auto_exposure_max_brightness", light["ev"] + light.get("ev_range", 0.25)), ("auto_exposure_bias", 0.0), ("bloom_intensity", light["bloom"]), ("motion_blur_amount", 0.25),
                           ("vignette_intensity", 0.32), ("white_temp", float(light["warmth"])), ("color_saturation", unreal.Vector4(1, 1, 1, light["saturation"])), ("color_contrast", unreal.Vector4(1, 1, 1, light["contrast"])),
                           ("lumen_scene_lighting_quality", 0.75), ("lumen_final_gather_quality", light.get("gather", 0.75)), ("lumen_reflection_quality", 0.5), ("lumen_max_roughness_to_trace_reflections", 0.32),
                           ("lumen_scene_view_distance", 12000.0), ("lumen_max_trace_distance", 12000.0), ("ambient_occlusion_intensity", 0.5),
                           # Wood next to a fire must not burn out, and a face in front of it must not turn black.
                           ("local_exposure_highlight_contrast_scale", 0.6), ("local_exposure_shadow_contrast_scale", 0.75)):
            settings.set_editor_property("override_" + key, True)
            settings.set_editor_property(key, value)
        look.set_editor_property("settings", settings)
        if "dawn_1" in plan["light"]:
            self.dawn(plan["light"], seen)

    def card(self, kind, at, look, size=(1, 1, 1), label=None, extra=None):
        actor = self.spawn(unreal.StaticMeshActor, [v * 100 for v in at], label=label)
        body = actor.static_mesh_component
        body.set_mobility(unreal.ComponentMobility.MOVABLE)
        body.set_static_mesh(load(KIT + "Meshes/SM_RoomFx_" + kind))
        body.set_material(0, look)
        body.set_collision_profile_name("NoCollision")
        for key in ("cast_shadow", "affect_dynamic_indirect_lighting", "affect_distance_field_lighting"):
            body.set_editor_property(key, False)
        actor.set_actor_scale3d(unreal.Vector(*size))
        return actor

    def effects(self, effects, light, short):
        folder, scale = "Rooms/" + short + "/", 2.0 ** (light["ev"] - 3.0)       # flames stay equally bright on the picture at every exposure
        flame = self.materials.instance("MI_Flame_" + short, "M_RoomFlame", {"Nits": light.get("flame", 30.0) * scale}, {"Balance": light.get("flame_tint", [1, 1, 1])}, {}, folder) if effects["fires"] else None
        for number, f in enumerate(effects["fires"]):
            fire = self.spawn(unreal.HataRoomFire, [v * 100 for v in f["at"]], label="Fire_%d" % number)
            size = f.get("size", 1.0)
            fire.flames.set_static_mesh(load(KIT + "Meshes/SM_RoomFx_Flame"))
            fire.flames.set_material(0, flame)
            fire.flames.set_world_scale3d(unreal.Vector(size * f.get("wide", 1.0), size, size))
            fire.set_editor_property("seed", number * 1.7)
            lamp = fire.light
            lit = f.get("lumens", 0) > 0
            for key, value in (("intensity", float(f.get("lumens", 0))), ("attenuation_radius", f.get("reach", 14.0) * 100), ("source_radius", f.get("source", 0.18 * size) * 100.0), ("cast_shadows", bool(f.get("shadow", True))), ("visible", lit), ("temperature", f.get("temperature", 1950.0)),
                               ("volumetric_scattering_intensity", 0.6), ("affects_world", lit), ("indirect_lighting_intensity", f.get("bounce", 1.0))):
                lamp.set_editor_property(key, value)
            lamp.set_relative_location(unreal.Vector(0, 0, f.get("lift", 0.75 * size) * 100), False, False)
        for number, s in enumerate(effects["smoke"]):
            sky = light["fog"]["luminance"]
            shade = s.get("shade", 0.35)
            look = self.materials.instance("MI_Smoke_%s_%d" % (short, number), "M_RoomSmoke", {"Amount": s.get("amount", 0.35), "Speed": s.get("speed", 0.05), "Grow": s.get("grow", 2.6)},
                                           {"Dark": [v * shade * 0.4 for v in sky], "Lit": [v * (shade + 0.35) for v in sky], "Fire": [v * s.get("fire", 0.0) * scale for v in (6.0, 1.6, 0.3)], "Drift": s["drift"] + [s["tall"], s.get("size", 1.5)]}, {}, folder)
            self.card("Smoke", s["at"], look, label="Smoke_%d" % number)
        for number, s in enumerate(effects["embers"]):
            look = self.materials.instance("MI_Embers_%s_%d" % (short, number), "M_RoomEmbers", {"Nits": 42 * scale, "Speed": s.get("speed", 0.2)}, {"Drift": s.get("drift", [1.2, 0.4]) + [s.get("tall", 5.0), s.get("size", 1.2)]}, {}, folder)
            self.card("Embers", s["at"], look, label="Embers_%d" % number)
        for number, m in enumerate(effects["mist"]):          # banks of mist lie flat and move slowly
            look = self.materials.instance("MI_Mist_%s_%d" % (short, number), "M_RoomSmoke", {"Amount": m.get("amount", 0.22), "Speed": m.get("speed", 0.012), "Grow": m.get("grow", 0.8)},
                                           {"Dark": [v * 0.8 for v in light["fog"]["luminance"]], "Lit": [v * 1.0 for v in light["fog"]["luminance"]], "Drift": m.get("drift", [14, 3]) + [m.get("tall", 0.6), m.get("size", 9.0)]}, {}, folder)
            self.card("Smoke", m["at"], look, label="Mist_%d" % number)
        for number, l in enumerate(effects["lamps"]):
            sheet = "wide" in l                             # shines down only; the tag tells it from the panes, which grow with the day while the lamps go down
            actor = self.spawn(unreal.RectLight, [v * 100 for v in l["at"]], -90.0, 0.0, "Lamp_%d" % number) if sheet else self.spawn(unreal.PointLight, [v * 100 for v in l["at"]], label="Lamp_%d" % number)
            lamp = actor.rect_light_component if sheet else actor.point_light_component
            if sheet:
                actor.set_editor_property("tags", ["Lamp"])
            lamp.set_mobility(unreal.ComponentMobility.MOVABLE)
            for key, value in (("intensity_units", unreal.LightUnits.LUMENS), ("intensity", float(l["lumens"])), ("attenuation_radius", l.get("reach", 10.0) * 100), ("use_temperature", True), ("temperature", l.get("temperature", 2100.0)),
                               *((("source_width", l["wide"][1] * 100.0), ("source_height", l["wide"][0] * 100.0), ("barn_door_angle", 88.0), ("barn_door_length", 0.0), ("specular_scale", 0.0)) if sheet else (("source_radius", l.get("source", 0.08) * 100),)),
                               ("cast_shadows", l.get("shadow", True)), ("indirect_lighting_intensity", l.get("bounce", 1.0))):
                lamp.set_editor_property(key, value)
        for number, p in enumerate(effects["panes"]):         # a wall of paper gives the light of the sky to the whole room; Lumen lets none through it
            pane = self.spawn(unreal.RectLight, [v * 100 for v in p["at"]], p.get("pitch", 0.0), p["yaw"], "Pane_%d" % number).rect_light_component
            pane.set_mobility(unreal.ComponentMobility.MOVABLE)
            width, height = p["size"]
            above = (light.get("sky") or {}).get("horizon", [1.0, 1.0, 1.0])
            pane.set_light_color(unreal.LinearColor(*[v / max(above) * paper for v, paper in zip(above, (1.0, 0.94, 0.82))]))
            for key, value in (("intensity_units", unreal.LightUnits.CANDELAS), ("intensity", p.get("share", 0.3) * (light.get("sky") or {}).get("nits", 0.0) * width * height), ("attenuation_radius", p.get("reach", 20.0) * 100),
                               ("source_width", width * 100), ("source_height", height * 100), ("barn_door_angle", 88.0), ("barn_door_length", 0.0), ("cast_shadows", p.get("shadow", True)), ("specular_scale", p.get("shine", 0.4))):
                pane.set_editor_property(key, value)


def people_loops(again):
    """The loops of SourceArt/rooms/anim as sequences in the kit, imported and read back like the clips of the fighters."""
    source = ROOT / "SourceArt" / "rooms" / "anim"
    pack, text = (source / "rooms.clips").read_bytes(), (source / "clips.json").read_text(encoding="utf-8")
    data, made = json.loads(text), hashlib.sha256(pack + text.encode()).hexdigest()
    places = [KIT + "Anim/A_" + name for name in data["clips"]]
    assets = unreal.EditorAssetLibrary
    if not again and all(assets.does_asset_exist(place) and assets.get_metadata_tag(load(place), "HataMadeFrom") == made for place in places):
        return
    import_anim.FOLDER, import_anim.plan = (KIT + "Anim"), lambda root: (data, {"rooms": zlib.decompress(pack)}, [])
    problems = import_anim.run(ROOT)
    if problems:
        raise RuntimeError("; ".join(problems[:5]))
    for place in places:
        assets.set_metadata_tag(load(place), "HataMadeFrom", made)
        assets.save_asset(place, only_if_is_dirty=False)


def march_poses(who, library):
    return sorted(m for m in library.meshes if m.startswith("SM_RoomMarch%s_" % who))


def used_meshes(names):
    used, library = set(), room_plan.Library()
    for name in names:
        plan = json.loads((BAKED / name / "plan.json").read_text())
        used |= {p["mesh"] for p in plan["parts"]} | {p[what] for p in plan["people"] for what in ("holds", "left") if p[what]}
        used |= {mesh for item in plan.get("march", []) for who in item["who"] for mesh in march_poses(who, library)}
    return sorted(used)


def build(arguments):
    also = arguments[arguments.index("--also") + 1] if "--also" in arguments else ""
    names = [a for a in arguments if not a.startswith("--") and a != also]
    python = unreal.get_interpreter_executable_path()
    subprocess.run([python, str(ROOT / "SourceArt" / "rooms" / "scripts" / "room_plan.py"), str(BAKED)] + names, check=True)
    shared = room_plan.read_shared()
    rooms = [room_plan.load(p)["id"] for p in room_plan.chosen_files(names)]
    assets, kit = unreal.EditorAssetLibrary, Kit(shared, "--kit" in arguments)
    kit.textures()
    view_collection()
    materials = Materials(shared)
    materials.parents("--kit" in arguments)
    materials.surfaces()
    extra = [m for m, entry in kit.library.meshes.items() if entry["kit"] and any(word in m for word in also.split(",") if word)]
    for name in sorted({look for m in extra for look in kit.library.meshes[m]["materials"]}):
        materials.named(name, None, True)
    wanted = [m for m in sorted(set(used_meshes(rooms)) | set(extra)) if kit.stale(m, materials)]
    unreal.log("HATA_ROOMS importing %d meshes" % len(wanted))
    kit.meshes(materials, wanted)
    for kind, parent in (("Flame", "M_RoomFlame"), ("Smoke", "M_RoomSmoke"), ("Embers", "M_RoomEmbers")):
        kit.plain(BAKED / ("SM_RoomFx_%s.glb" % kind), KIT + "Meshes/", [load(KIT + "Materials/" + parent)], False, False, 0.0, {"Flame": 60.0}.get(kind, 1500.0))
    people_loops("--kit" in arguments)
    builder = Builder(shared, materials, kit)
    for name in rooms:
        builder.build(name)
    if not assets.save_directory("/Game/Hata/Maps", only_if_is_dirty=True, recursive=True):
        raise RuntimeError("could not save the maps")
    unreal.log("HATA_ROOMS PASS %d maps" % len(rooms))


def main():
    arguments = sys.argv[1:]
    if unreal:
        try:
            build(arguments)
        except Exception as error:
            unreal.log_error("HATA_ROOMS FAIL %s" % error)
            raise
        return
    names = [a for a in arguments if not a.startswith("--")]
    if "--shots" in arguments:
        folder = Path(arguments[arguments.index("--shots") + 1]).resolve()
        only = arguments[arguments.index("--only") + 1].split(",") if "--only" in arguments else []
        shots(folder, only, [n for n in names if n not in (str(arguments[arguments.index("--shots") + 1]), ",".join(only))])
        return
    room_plan.bake_all(BAKED, names)


if __name__ == "__main__":
    main()
