"""What people need beyond the common import: parent materials for everything on a body, and what their meshes cost to draw.
import_assets.py uses this file.

A material of SourceArt/materials.json with a field "kind" becomes an instance of one of the parents below instead of
M_HataSurface. The textures have the same slots; "detail" names a second, tiling pair of N and ORM for what one sees up close.

  skin   scatters light with its own profile, pores and fine lines break up the highlight, blood shows in thin places
  eye    one opaque surface: the iris is moved behind the cornea in the material, lids keep the sky off it (red of the mask)
  hair   cards of the strand sheet with the hair shading model; edges are dithered over time instead of cut
  lash   a cut-out in one dark tone
  cloth  no plastic highlight: fibres catch light at the edges, creases and faded patches break up the weave
  gear   lacquer, iron, leather, straw, wood: looks like M_HataSurface
  flag   cloth on a pole: light comes through and the wind moves it; the only kind that is not for bodies

Why gear is not simply M_HataSurface: 5.8.4 leaves the vertex colour out when it builds a skinned mesh for Nanite
(SkeletalMeshBuilder.cpp, "TODO: Nanite-Skinning"), and reads white instead. The masks of bodies are therefore also stored as
texture coordinates, and only the materials here read them from there.

finish_mesh() sets what a body costs: Nanite, at which size on the screen each level of detail takes over, and which parts
throw a shadow. MESH holds the values; a change of them imports the meshes again. finish_prop() does the same for what people
carry and wear as pieces of their own (HELD).

Everything here has to work with Nanite: a body or a spear outside of it is drawn again for every fire with a shadow, and in the
yard of the boss that was 3.4 of 22 ms. Nanite draws no overlay material and hides no section of a skinned mesh in 5.8.4. So the
glow of a ward is part of the materials (WARD), switched on by numbers that the game sets on the component, and the boss's mask
is a mesh of its own. Nor does Nanite know shape keys, and the skeleton has no bones in the face: lids and mouths are moved by
the materials of skin, lashes and hair (FACE), along ways that travel with the mesh.

Status: ran with 5.8.4 on macOS. Never on Windows.
"""
import json
import re
from pathlib import Path

try:
    import unreal
except ImportError:
    unreal = None

FOLDER = "/Game/Hata/Materials/"
PROFILE = FOLDER + "SP_HataSkin"

# Light travels 1 cm in red, far less in green and blue; the two lobes of the highlight are the oily film and the skin below it.
SKIN_PROFILE = {"enable_burley": True, "enable_mean_free_path": True, "surface_albedo": (0.80, 0.42, 0.33), "mean_free_path_color": (1.0, 0.30, 0.18), "mean_free_path_distance": 0.20,
                "world_unit_scale": 0.1, "roughness0": 0.70, "roughness1": 1.25, "lobe_mix": 0.80, "tint": (1.0, 1.0, 1.0), "transmission_tint_color": (0.05, 0.016, 0.011),
                "extinction_scale": 1.0, "normal_scale": 0.08, "scattering_distribution": 0.93, "ior": 1.45}

MESH = {
    # With Nanite every view, and so every shadow, draws only the triangles that it can show. False brings back the three levels.
    # At run time r.SkinnedMesh.RenderNanite 0 does the same without an import.
    "nanite": True,
    # Kilobytes of a body that stay in memory. With the engine's 0 only its coarsest page does, and whoever comes into the picture
    # with a cut has a broken face for the first two or three frames. This is more than any of them needs, so all of it stays.
    "resident": 65536,
    "shape": "PRESERVE_AREA",           # what is left of a tuft of hair in the distance grows wider instead of thinner
    # Below which size on the screen each level is used (diameter of the ball around the body, as a share of the height of the
    # picture), and the slack that keeps it from flickering. The camera of the fights (76 degrees across, 16:9) sees a grown man
    # at 0.42 from 4.7 m and at 0.16 from 12.2 m. Bodies as dense as Sakichi change earlier: his second level has as many
    # triangles as the first of anybody else; 0.80 is at 2.5 m, 0.30 at 6.5 m.
    "levels": {"LS_People": ((1.0, 0.0), (0.42, 0.02), (0.16, 0.01)), "LS_PeopleDense": ((1.0, 0.0), (0.80, 0.03), (0.30, 0.02))},
    "dense": 100000,        # vertices of the first level
    # Their shadow falls into the eye socket or on the skin right below them, where the ambient term already has it.
    "no_shadow": r"MI_\w*(Eye|Lash|Brow\w*)",
}

# Pieces that hang on a body or lie in a hand. Without Nanite they cost more shadow than the bodies did.
HELD = {
    "meshes": ("SM_Arrow_A", "SM_AshigaruSpear_A", "SM_BambooSpear_A", "SM_Bow_A", "SM_Bow_B", "SM_DoOkegawa_A", "SM_GonzoMask_A", "SM_GonzoMask_B", "SM_GonzoMask_C", "SM_GonzoSpear_A",
               "SM_Jingasa_A", "SM_Katana_A", "SM_KatanaSaya_A", "SM_Quiver_A", "SM_Sickle_A",
               "SM_BambooBundle_A", "SM_FirePot_A", "SM_Hayago_A", "SM_Ozutsu_A", "SM_Ramrod_A", "SM_Tanzutsu_A", "SM_Teppo_A",
               "SM_Naginata_A", "SM_DrumStick_A", "SM_JinDaiko_A", "SM_HigakiSpear_A", "SM_Saihai_A", "SM_RedHat_A", "SM_WhiteCord_A", "SM_SakichiBanner_A", "SM_SakichiBannerDown_A",
               "SM_Sasumata_A", "SM_Nawa_A", "SM_NawaLoop_A", "SM_Brush_A", "SM_BannerRolled_A",
               "SM_GenkeiSpear_A", "SM_GenkeiBanner_A", "SM_GenkeiBannerDown_A", "SM_NameRoll_A", "SM_Clapper_A", "SM_NamePage_A", "SM_NamePage_B", "SM_Plug_A", "SM_BoatPole_A", "SM_Rabbit_A", "SM_Crutch_A",
               "SM_ThickCoatShoulders_A", "SM_ThickCoatCover_A", "SM_ThickCoatFolded_A", "SM_RedCloak_A", "SM_RedCover_A", "SM_RedBlanket_A",
               "SM_Mound_Bowl_A", "SM_Mound_Sickle_A", "SM_Mound_Sandal_A", "SM_Mound_Comb_A", "SM_Mound_Coin_A", "SM_Mound_Flute_A"),
    "shape": "PRESERVE_AREA",           # strings, tassels and shafts keep their width in the distance
    # What is drawn without Nanite is the whole piece, so that r.Nanite 0 shows it as it was modelled.
    "fallback": ("PERCENT_TRIANGLES", 1.0),
    # As for the bodies: nobody comes into the picture with a whole face and a coarse mask or spear.
    "resident": 65536,
}

# The glow of a ward (AHataFxDirector::FollowBoons). The game writes its colour and strength into the first four numbers of a
# component; they are 0 everywhere else. Brightness is that of the screen, so that it reads the same at noon and at night.
WARD = """if (Strength < 0.002) return 0;
float Rim = pow(1 - saturate(dot(normalize(Parameters.WorldNormal), Parameters.CameraVector)), 2.2);
float Band = 0.6 + 0.4 * sin(Where.z * 0.35 - View.GameTime * 7);
return Colour * (Rim * 2.0 + 0.10 * Band) * Strength;"""
WARD_INPUTS = ("Colour", "Strength", "Where")

# Blinking and talking (UHataFighterVisual::Face). Where lids and lips go is stored in the coordinates that hold the masks of
# other materials, see pack_masks() in build_character.py: centimetres in the space of the unposed body. The game says how far
# they are on that way and how the head is turned (Turn, a quaternion from that space to the world). It lets the component ask
# for this offset only while somebody near the camera blinks or talks.
FACE = """if (Pose.x + Pose.y < 0.002) return 0;
float3 Way = float3(RG.x, RG.y, B.y);
float Lid = LidsHere * step(0.5, B.x);
float T = lerp(Pose.y, Pose.x, Lid);
float3 Move = Way * T + float3(0, 1, 0) * (length(Way) * 0.40 * T * (1 - T) * Lid);      // half closed, a lid is still round over the ball
float3 Side = 2 * cross(Turn.xyz, Move);
return Move + Turn.w * Side + cross(Turn.xyz, Side);"""
FACE_INPUTS = ("RG", "B", "Pose", "Turn", "LidsHere")

MASK = "return float3(RG.x, RG.y, B.x);"            # from the second and third layer of coordinates, see pack_masks() in build_character.py
DIRTY = """float Splash = saturate(Mask.r * 2.2 - 0.62) * min(Mask.r * 6, 0.9);
"""
IRIS = 0.2025           # radius of the iris in the eye sheet, as IRIS / 2 in SourceArt/scripts/character_head.py

# Name of a node: (type, HLSL, {input: source}). Sources: "UV", "Mask" (R dirt, G moss, B tone, as in SourceArt/scripts/hata_mesh.py),
# a texture slot with an optional channel, a parameter or another node. "at" names the node that gives a texture its coordinates.
KINDS = {
    "skin": {
        "parent": FOLDER + "M_HataSkin", "shading_model": "MSM_SUBSURFACE_PROFILE", "blend_mode": None, "two_sided": False,
        "slots": {"D": "D", "N": "N", "ORM": "ORM", "DetailN": "N", "DetailORM": "ORM"}, "at": {"DetailN": "DetailUV", "DetailORM": "DetailUV"},
        "scalars": {"RoughnessScale": 1.0, "NormalStrength": 1.0, "DetailTiling": 26.0, "DetailStrength": 1.0, "Specular": 0.36},
        "vectors": {"Tint": (1.0, 1.0, 1.0)},
        "nodes": {
            "DetailUV": ("FLOAT2", "return UV * DetailTiling;", {"UV": "UV", "DetailTiling": "DetailTiling"}),
            "Colour": ("FLOAT3", """float Pit = lerp(1, Pore.r, 0.45 * DetailStrength);
return Texel * Tint * lerp(float3(1.0, 0.80, 0.76), 1, Pit);""", {"Texel": "D", "Tint": "Tint", "Pore": "DetailORM", "DetailStrength": "DetailStrength"}),
            "Rough": ("FLOAT1", "return clamp(Packed.g * RoughnessScale + (Pore.g - 0.5) * 0.34 * DetailStrength, 0.24, 1);",
                      {"Packed": "ORM", "RoughnessScale": "RoughnessScale", "Pore": "DetailORM", "DetailStrength": "DetailStrength"}),
            # A pore or a nostril has no highlight, nor has the scalp under the hair, which is painted almost black.
            "Shine": ("FLOAT1", """float Bare = smoothstep(0.015, 0.09, dot(Texel, 0.3333));
return Specular * lerp(1, Pore.r, 0.7 * DetailStrength) * smoothstep(0.02, 0.55, Packed.r) * Bare;""",
                      {"Texel": "D", "Packed": "ORM", "Specular": "Specular", "Pore": "DetailORM", "DetailStrength": "DetailStrength"}),
            "Bump": ("FLOAT3", """float2 Fine = Pore.xy * 0.75 * DetailStrength;
return normalize(float3(Texel.xy * NormalStrength + Fine, max(Texel.z, 0.05)));""", {"Texel": "N", "NormalStrength": "NormalStrength", "Pore": "DetailN", "DetailStrength": "DetailStrength"}),
            "Scatter": ("FLOAT1", "return 0.92;", {"Unused": "Specular"}),
        },
        "outputs": {"BaseColor": "Colour", "Normal": "Bump", "Roughness": "Rough", "Specular": "Shine", "AmbientOcclusion": "ORM.R", "Opacity": "Scatter", "EmissiveColor": "Ward", "WorldPositionOffset": "Face"},
    },
    "eye": {
        "parent": FOLDER + "M_HataEye", "shading_model": None, "blend_mode": None, "two_sided": False,
        "slots": {"D": "D"}, "at": {"D": "Behind"},
        "scalars": {"RoughnessScale": 1.0, "CorneaRoughness": 0.045, "WhiteRoughness": 0.17, "Refraction": 1.376},
        "vectors": {"Tint": (1.0, 1.0, 1.0)},
        "nodes": {
            # The iris is a dish behind a drop of clear water: the line of sight bends at the surface and meets it further on.
            "Behind": ("FLOAT2", """float2 P = UV - 0.5;
float R = length(P) / %(iris)s;
float3 Eye = mul(Parameters.TangentToWorld, Parameters.CameraVector);
float Depth = lerp(0.018, 0.125, saturate(1 - R * R));
float2 Shift = Eye.xy / max(Eye.z, 0.4) * Depth / Refraction;
float2 Q = P - Shift * (1 - smoothstep(0.92, 1.06, R));
return 0.5 + Q;""" % {"iris": IRIS}, {"UV": "UV", "Refraction": "Refraction"}),
            "Colour": ("FLOAT3", """float R = length(UV - 0.5) / %(iris)s;
float3 C = Texel * Tint;
C *= lerp(1.0, 0.62, saturate(1.6 - R * 1.25) * smoothstep(1.02, 0.85, R));
return C * lerp(float3(0.20, 0.13, 0.11), 1, smoothstep(0.0, 0.62, Lid));""" % {"iris": IRIS}, {"UV": "UV", "Texel": "D", "Tint": "Tint", "Lid": "Open"}),
            "Open": ("FLOAT1", "return Mask.r;", {"Mask": "Mask"}),
            "Rough": ("FLOAT1", "return RoughnessScale * lerp(CorneaRoughness, WhiteRoughness, smoothstep(0.95, 1.25, length(UV - 0.5) / %(iris)s));" % {"iris": IRIS},
                      {"UV": "UV", "RoughnessScale": "RoughnessScale", "CorneaRoughness": "CorneaRoughness", "WhiteRoughness": "WhiteRoughness"}),
            "Shine": ("FLOAT1", "return 0.40 * smoothstep(0.05, 0.60, Lid);", {"Lid": "Open"}),
        },
        "outputs": {"BaseColor": "Colour", "Roughness": "Rough", "Specular": "Shine", "AmbientOcclusion": "Open", "EmissiveColor": "Ward"},
    },
    "hair": {
        "parent": FOLDER + "M_HataHair", "shading_model": "MSM_HAIR", "blend_mode": "BLEND_MASKED", "two_sided": True,
        "slots": {"D": "D"}, "at": {},
        "scalars": {"RoughnessScale": 1.0, "ToneVariation": 0.4, "HasColourMap": 1.0, "Specular": 0.38, "Scatter": 0.0, "Backlit": 0.08, "Softness": 0.42},
        "vectors": {"Tint": (0.03, 0.02, 0.015)},
        "nodes": {
            "Colour": ("FLOAT3", """float Along = HasColourMap > 0.5 ? 1 - UV.y : 1;
float Strand = lerp(1, lerp(0.45, 1.25, Texel.r), HasColourMap);
return 0.8 * Tint * Strand * lerp(1 - ToneVariation, 1 + ToneVariation, Mask.b) * lerp(0.55, 1, smoothstep(0, 0.22, Along));""",
                       {"UV": "UV", "Texel": "D", "Tint": "Tint", "Mask": "Mask", "ToneVariation": "ToneVariation", "HasColourMap": "HasColourMap"}),
            "Rough": ("FLOAT1", "return clamp(0.47 * RoughnessScale * lerp(1.25, 0.80, Texel.r), 0.2, 1);", {"Texel": "D", "RoughnessScale": "RoughnessScale"}),
            # Lower layers of cards carry a low tone: they lie in the shade of those above.
            "Shade": ("FLOAT1", "return lerp(0.35, 1, smoothstep(0.0, 0.55, Mask.b));", {"Mask": "Mask"}),
            "Shine": ("FLOAT1", "return Specular * lerp(0.35, 1, smoothstep(0.0, 0.55, Mask.b));", {"Specular": "Specular", "Mask": "Mask"}),
            # The strand runs along V. No two locks lie quite the same way, or a fire lights the whole head like one sheet of cloth.
            "Way": ("FLOAT3", "return normalize(float3((Texel.r - 0.5) * 0.35, 1, (Mask.b - 0.5) * 0.9));", {"Texel": "D", "Mask": "Mask"}),
            "Cut": ("FLOAT1", """float Noise = InterleavedGradientNoise(Parameters.SvPosition.xy, View.StateFrameIndexMod8);
return lerp(1, Alpha + (Noise - 0.5) * Softness, HasColourMap);""", {"Alpha": "D.A", "Softness": "Softness", "HasColourMap": "HasColourMap"}),
        },
        "outputs": {"BaseColor": "Colour", "Normal": "Way", "Roughness": "Rough", "Specular": "Shine", "Metallic": "Scatter", "ClearCoat": "Backlit",
                    "AmbientOcclusion": "Shade", "OpacityMask": "Cut", "WorldPositionOffset": "Face"},
    },
    "lash": {
        "parent": FOLDER + "M_HataLash", "shading_model": None, "blend_mode": "BLEND_MASKED", "two_sided": True, "slots": {"D": "D"}, "at": {},
        "scalars": {"RoughnessScale": 0.6}, "vectors": {"Tint": (0.05, 0.04, 0.04)},
        "nodes": {"Shine": ("FLOAT1", "return 0.2;", {"Unused": "RoughnessScale"})},
        "outputs": {"BaseColor": "Tint", "Roughness": "RoughnessScale", "Specular": "Shine", "OpacityMask": "D.A", "WorldPositionOffset": "Face"},
    },
    "cloth": {
        "parent": FOLDER + "M_HataCloth", "shading_model": "MSM_CLOTH", "blend_mode": None, "two_sided": True,
        "slots": {"D": "D", "N": "N", "ORM": "ORM", "DetailN": "N", "DetailORM": "ORM"}, "at": {"DetailN": "DetailUV", "DetailORM": "DetailUV"},
        "scalars": {"RoughnessScale": 1.0, "NormalStrength": 1.0, "ToneVariation": 0.3, "DetailTiling": 0.6, "DetailStrength": 1.0, "Fuzz": 0.42, "Faded": 0.30},
        "vectors": {"Tint": (1.0, 1.0, 1.0), "DirtColour": (0.06, 0.05, 0.03)},
        "nodes": {
            "DetailUV": ("FLOAT2", "return UV * DetailTiling;", {"UV": "UV", "DetailTiling": "DetailTiling"}),
            "Colour": ("FLOAT3", DIRTY + """float3 Clean = Texel * Tint * lerp(1 - ToneVariation, 1 + ToneVariation, Mask.b);
float Lost = (Worn.g - 0.5) * 2 * Faded;                     // dye that sun and washing have taken, dirt that has stayed
Clean = lerp(Clean, dot(Clean, float3(0.3, 0.6, 0.1)), saturate(Lost) * 0.55) * (1 + 0.8 * Lost);
return lerp(Clean, DirtColour, Splash) * lerp(1, lerp(0.25, 1, Packed.r), 0.7) * lerp(1, Worn.r, DetailStrength);""",
                       {"Texel": "D", "Tint": "Tint", "Mask": "Mask", "ToneVariation": "ToneVariation", "DirtColour": "DirtColour", "Packed": "ORM", "Worn": "DetailORM", "Faded": "Faded",
                        "DetailStrength": "DetailStrength"}),
            "Rough": ("FLOAT1", "return clamp(Packed.g * RoughnessScale + 0.12, 0.72, 1);", {"Packed": "ORM", "RoughnessScale": "RoughnessScale"}),
            "Bump": ("FLOAT3", "return normalize(float3(Texel.xy * NormalStrength + Crease.xy * DetailStrength, max(Texel.z, 0.05)));",
                     {"Texel": "N", "NormalStrength": "NormalStrength", "Crease": "DetailN", "DetailStrength": "DetailStrength"}),
            "Fibre": ("FLOAT3", "return saturate(lerp(dot(Lit, float3(0.3, 0.6, 0.1)), Lit, 0.7) * 0.55 + 0.004);", {"Lit": "Colour"}),
            "Shine": ("FLOAT1", "return 0.22 * Packed.r;", {"Packed": "ORM"}),
        },
        "outputs": {"BaseColor": "Colour", "Normal": "Bump", "Roughness": "Rough", "Specular": "Shine", "AmbientOcclusion": "ORM.R",
                    "SubsurfaceColor": "Fibre", "ClearCoat": "Fuzz", "EmissiveColor": "Ward"},
    },
    "gear": {
        "parent": FOLDER + "M_HataGear", "shading_model": None, "blend_mode": None, "two_sided": False, "slots": {"D": "D", "N": "N", "ORM": "ORM"}, "at": {},
        "scalars": {"RoughnessScale": 1.0, "NormalStrength": 1.0, "ToneVariation": 0.0, "Metallic": -1.0, "WornAmount": 0.0, "HasColourMap": 1.0, "HasSurfaceMap": 1.0},
        "vectors": {"Tint": (1.0, 1.0, 1.0), "DirtColour": (0.06, 0.05, 0.03), "WornColour": (0.0, 0.0, 0.0)},
        "nodes": {
            "Shade": ("FLOAT1", "return lerp(1, Packed.r, HasSurfaceMap);", {"Packed": "ORM", "HasSurfaceMap": "HasSurfaceMap"}),
            "Colour": ("FLOAT3", DIRTY + """float3 Clean = lerp(float3(1, 1, 1), Texel, HasColourMap) * Tint * lerp(1, 2 * Mask.b, ToneVariation);
float3 Soiled = lerp(Clean, DirtColour, Splash * HasSurfaceMap);
float3 Chipped = lerp(Clean, WornColour, saturate(Mask.r * HasSurfaceMap * 7 - 4.2));
return lerp(Soiled, Chipped, WornAmount) * lerp(1, lerp(0.25, 1, Occlusion), 0.7);""",
                       {"Texel": "D", "HasColourMap": "HasColourMap", "Tint": "Tint", "Mask": "Mask", "ToneVariation": "ToneVariation", "HasSurfaceMap": "HasSurfaceMap",
                        "DirtColour": "DirtColour", "WornColour": "WornColour", "WornAmount": "WornAmount", "Occlusion": "Shade"}),
            "Rough": ("FLOAT1", "return saturate(lerp(1, Packed.g, HasSurfaceMap) * RoughnessScale);", {"Packed": "ORM", "HasSurfaceMap": "HasSurfaceMap", "RoughnessScale": "RoughnessScale"}),
            "Metal": ("FLOAT1", "return Metallic < 0 ? Packed.b * HasSurfaceMap : Metallic;", {"Packed": "ORM", "HasSurfaceMap": "HasSurfaceMap", "Metallic": "Metallic"}),
            "Bump": ("FLOAT3", "return normalize(float3(Texel.xy * NormalStrength, max(Texel.z, 0.001)));", {"Texel": "N", "NormalStrength": "NormalStrength"}),
        },
        "outputs": {"BaseColor": "Colour", "Normal": "Bump", "Roughness": "Rough", "Metallic": "Metal", "AmbientOcclusion": "Shade", "EmissiveColor": "Ward"},
    },
}


# The last centimetres of a sleeve that tell whose blow comes next (twin_lead and duelist_lead in Docs/DESIGN.md). Cloth like any other until
# the game raises number 12 of the component from 0 to 1.
LEAD = """if (Level < 0.002) return 0;
float Rim = pow(1 - saturate(abs(dot(normalize(Parameters.WorldNormal), Parameters.CameraVector))), 1.5);
return Colour * (0.55 + 0.9 * Rim) * saturate(Level);"""
LEAD_AT, LEAD_COLOUR = 12, (0.62, 0.78, 1.0)
KINDS["edge"] = {**KINDS["cloth"], "parent": FOLDER + "M_HataEdge", "vectors": {**KINDS["cloth"]["vectors"], "LeadColour": LEAD_COLOUR},
                 "outputs": {**KINDS["cloth"]["outputs"], "EmissiveColor": "Lead"}}


# The flag that Sakichi plants, and the black one of Genkei. Light comes through it, and it moves in the wind: tied to the pole and to the bar
# above it, free at the lower outer corner. A static mesh, so its masks are vertex colours. `Local` is in centimetres, X away from the pole.
# "Full" says whether the wind is in it: at 1 it bellies out like a sail, its free corner flies and quick waves run off its edge; at 0 it
# hangs down in folds, narrow and almost still. The game moves it (AHataFxDirector::FollowCloth): full is the cloth of a banner that helps.
# "Barred" is for a cloth that a second arm holds at its foot, Genkei's: it cannot leave its two arms, so it is a taut belly at 1 and a flat, still cloth at 0.
# "Free": the ties at its side have been cut. It hangs from the bar alone and streams out from under it, clear of the pole: a shape that neither 1 nor 0 has.
# "Laid" takes it off its pole and lays it over the dead man at the end of chapter 4 (UHataFlow::CoversHim): cosine and sine of the slope on which the
# mesh was put, its scale, and how many metres above the ground it lies on his head; 0 for every cloth that hangs.
SAIL = """float Out = saturate((P.x - 2.6) / Width), Down = saturate((Top - P.z) / Height);
float Gust = 0.80 + 0.20 * sin(T * 0.43) * sin(T * 0.29 + 1.7), Hold = Out * sqrt(Down);
float Run = 0.60 * sin(Out * 6.2 - T * 10.5 + Down * 4.3) + 0.40 * sin(Out * 11.0 - T * 17.3 - Down * 3.1);
float3 Blown = float3(Width * Out * (0.20 * sin(3.1416 * Down) - 0.03 * Down) + 0.32 * Sway * Hold * Run,
	Hold * (0.50 * Width * Gust + Sway * Run * (0.35 + 0.65 * Out)), Out * Out * Down * (0.78 * Width * Gust + 0.45 * Sway * Run));
float Limp = pow(Down, 0.6) * smoothstep(0, 0.2, Out);
float Breath = sin(T * 0.9 + Down * 1.2) + 0.5 * sin(T * 1.7 - Out * 2.0);
float3 Slack = float3(-0.74 * Width * Out * pow(Down, 0.42), Limp * (0.13 * Width * sin(Out * 19.0 + 0.9 * sin(Down * 2.6)) + 0.08 * Sway * Breath), -0.06 * Width * Out * Down);
float Belly = sin(3.1416 * Down);
float3 Taut = Belly * float3(-0.12 * Width * Out, Out * (0.66 * Width * Gust + 0.5 * Sway * Run), 0), Flat = float3(0, Belly * (0.02 * Width * sin(Out * 12.0) + 0.05 * Sway * Breath * Out), 0);
float Flap = 0.65 * sin(Down * 6.4 - T * 10.5 + Out * 1.3) + 0.35 * sin(Down * 11.5 - T * 17.0 - Out * 2.0);
float3 Flown = Down * float3(0.35 * Sway * Flap, 0.36 * Height * Gust + Sway * Flap, 0.09 * Height);
Move = lerp(lerp(lerp(Slack, Blown, Full), lerp(Flat, Taut, Full), Barred), Flown, Free);
[branch] if (Laid.w > 0.1)
{
	// Over a man who sits: up his back, over his head, down before his face to his knees and to the ground. Metres before the top of his head; shares of its height.
	const float2 Path[11] = { float2(-0.42, 0.60), float2(-0.24, 0.78), float2(-0.10, 0.87), float2(0, 1), float2(0.12, 0.92), float2(0.20, 0.66), float2(0.30, 0.55), float2(0.50, 0.42), float2(0.62, 0.20), float2(0.70, 0.02), float2(1.30, 0.015) };
	float Row = Down * Height * 0.01 * Laid.z, U = 1.4 * (P.x - 2.6 - 0.5 * Width) * 0.01 * Laid.z, Side = abs(U);
	float2 To = float2(0, 0);
	for (int J = -1; J <= 1; ++J)
	{
		float Left = max(Row + 0.06 * J, 0);
		float2 Here1 = Path[10];
		for (int I = 0; I < 10; ++I)
		{
			float Long = length(Path[I + 1] - Path[I]);
			if (Left <= Long) { Here1 = lerp(Path[I], Path[I + 1], Left / Long); break; }
			Left -= Long;
		}
		To += Here1 / 3;
	}
	float Head = exp(-pow((Row - 0.57) / 0.17, 2)), Low = smoothstep(0.55, 0.15, To.y);
	float Holds = lerp(0.21, 0.085, Head), Over = max(Side - Holds, 0);
	float Pleat = (0.010 + 0.05 * Over) * sin(U * 34 + 3 * Row) * (1 - 0.7 * Head) + 0.008 * sin(U * 71 - 9 * Row);
	float X = sign(U) * (min(Side, Holds) + 0.45 * Over), Z = max(To.y * Laid.w - 0.85 * Over * (1 - Low), 0.012 + 0.5 * abs(Pleat));
	float2 V = float2(To.x + Pleat * (1 - 0.6 * Low), Z + 0.4 * Pleat - Laid.w);
	Move = float3(2.6 + 0.5 * Width + X * 100 / Laid.z, (-Laid.y * V.x - Laid.x * V.y) * 100 / Laid.z, Top - 14 / Laid.z + (-Laid.x * V.x + Laid.y * V.y) * 100 / Laid.z) - P;
}
"""
# The cloth between the camera and him, or the man he has locked on to, turns into a sieve: the words of sieve() in build_rooms.py, which does the same for
# the things of a room, and Tools/QA/tests/test_import_assets.py sees to it that they stay the same. What a cloth does besides is SIEVE_MORE: its hole has the
# shape of the man, it is thinner there (19 of 20 dots go, or white cloth on dark armour looks like wire netting), a cloth close before the camera opens as a
# whole, and the game may name a third place that has to be seen (Seen), which opens and closes softly. Opens() in HataFxCloth.cpp counts by the same numbers.
SIEVE = """#if LUMEN_CARD_CAPTURE || RAYHITGROUPSHADER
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
"""
SIEVE_MORE = """// A wall opens wide. A cloth says by its shape whether it helps, so it opens only where somebody is behind it: he as he is seen from here, a hand's breadth round him.
// And for himself as far as he stands, for it can hang against him; the one he looks at is behind it or he is not.
float4 Men[3] = { PlayerSpot, LockedSpot, Seen };
float Narrow = 0, Own = 0, Him = 0;
for (int M = 0; M < 3; ++M)
{
	float3 To = Men[M].xyz - Eye;
	float Far = max(length(To), 1);
	To /= Far;
	float Along = dot(Here - Eye, To);
	float3 Right = normalize(cross(To, float3(0, 0, 1)) + float3(0, 0.0001, 0)), Off = Here - Eye - To * Along;
	float Aside = dot(Off, Right), Above = dot(Off, cross(Right, To));
	float Shape = smoothstep(1.38, 1.0, length(float2(Aside / 38, Above / (Above > 0 ? 76 : 118))) / clamp(Along / Far, 0.25, 1));
	if (M < 2) Narrow = max(Narrow, Shape);
	if (M == 0) Him = step(0.5, Men[M].w) * Shape * smoothstep(Far + 14, Far - 8, Along);
	if (M == 2) Own = saturate(Men[M].w) * Shape * smoothstep(Far - 40, Far - 80, Along);
}
// Its hem stays, two fingers wide, but for where it would lie across himself like a belt: that line alone still tells a full cloth from a slack one. Where the folds are deep the mesh is narrower and shorter, as hanging() in assets_red.py has made it.
float Down = (Top - Local.z) / Height, Out = (Local.x - 2.6) / Width / (0.985 - 0.985 * lerp(0.125, 0.0525, Barred) * smoothstep(0.02, 0.85, Down));
float Hem = max(smoothstep(0.935, 0.95, Out), smoothstep(0.972, 0.978, Down + 0.032 * Out * Out));
Shut = max(Him, max(min(Shut, Narrow), Own) * (1 - 0.9 * Hem));
Shut = 1.16 * max(Shut, step(0.5, PlayerSpot.w) * smoothstep(150, 70, length(Here - Eye)));
"""
SIEVE_GRAIN = """float Grain = frac(52.9829189 * frac(dot(Parameters.SvPosition.xy + 5.588238 * ResolvedView.StateFrameIndexMod8, float2(0.06711056, 0.00583715))));
return Grain < 1 - 0.82 * Shut ? Cut : 0;
#endif"""
VIEW = "/Game/Hata/Materials/MPC_HataView"           # made by build_rooms.py, written by AHataCharacter::TellMaterials
FULL = 0.55                                         # of a cloth that nobody asks: in his hand, in a camp, in a talk
KINDS["flag"] = {
    "parent": FOLDER + "M_HataFlag", "shading_model": "MSM_TWO_SIDED_FOLIAGE", "blend_mode": "BLEND_MASKED", "two_sided": True, "slots": {"D": "D", "N": "N", "ORM": "ORM"}, "at": {}, "mask": "colour",
    "scalars": {"RoughnessScale": 1.0, "NormalStrength": 1.0, "ToneVariation": 0.0, "Translucency": 0.0, "Sway": 9.0, "Full": FULL, "Barred": 0.0, "Free": 0.0, "Width": 55.0, "Top": 264.0, "Height": 160.0},
    "barred": ("MI_ClothBannerBlack", "MI_InkBanner"),        # SM_GenkeiBanner_A, assets_keep.py
    "vectors": {"Tint": (1.0, 1.0, 1.0), "DirtColour": (0.06, 0.05, 0.03), "Seen": (0.0, 0.0, 0.0, 0.0), "Laid": (0.0, 0.0, 0.0, 0.0)},
    "reach": 90.0,                                  # centimetres that the wind can move a point: what is farther off does not have to be looked at again for the shadows
    "nodes": {
        # In the shade of a fold it is darker, on both sides and in every light: under a grey sky a white cloth would show none of them.
        "Colour": ("FLOAT3", DIRTY + """return lerp(Texel * Tint * lerp(1, 2 * Mask.b, ToneVariation), DirtColour, Splash) * lerp(1, lerp(0.25, 1, Packed.r), 0.7) * (1 - (Laid.w > 0.1 ? 0 : 0.52) * smoothstep(0.20, 0.90, 1 - abs(Fold.y)));""",
                   {"Texel": "D", "Tint": "Tint", "Mask": "Mask", "ToneVariation": "ToneVariation", "DirtColour": "DirtColour", "Packed": "ORM", "Fold": "Fold", "Laid": "Laid.RGBA"}),
        "Rough": ("FLOAT1", "return saturate(Packed.g * RoughnessScale);", {"Packed": "ORM", "RoughnessScale": "RoughnessScale"}),
        # The engine moves the points and leaves the normals as they were, so a fold that the wind makes would have no shade. Which way the cloth looks comes from three looks at the same formula.
        "Fold": ("FLOAT3", """float3 Goes[3];
float3 Step[3] = { float3(0, 0, 0), float3(1, 0, 0), float3(0, 0, 1) };
for (int K = 0; K < 3; ++K)
{
	float3 P = Local + Step[K], Move;
	""" + SAIL + """	Goes[K] = P + Move;
}
return normalize(cross(Goes[2] - Goes[0], Goes[1] - Goes[0]));""",
                 {"Local": "Local", "T": "Time", "Sway": "Sway", "Full": "Full", "Barred": "Barred", "Free": "Free", "Laid": "Laid.RGBA", "Width": "Width", "Top": "Top", "Height": "Height"}),
        "Bump": ("FLOAT3", """float3 Across = TransformLocalVectorToWorld(Parameters, float3(0, 1, 0)), Up = Parameters.TangentToWorld[2];
float Side = dot(Across, Up) < 0 ? -1 : 1;
float3 Bent = mul(Parameters.TangentToWorld, normalize(Up + Side * (TransformLocalVectorToWorld(Parameters, Fold) - Across)));
return normalize(float3(Bent.xy + Texel.xy * NormalStrength, max(Bent.z * Texel.z, 0.05)));""", {"Texel": "N", "NormalStrength": "NormalStrength", "Fold": "Fold"}),
        "Through": ("FLOAT3", "return Lit * Translucency;", {"Lit": "Colour", "Translucency": "Translucency"}),
        "Wind": ("FLOAT3", "float3 P = Local, Move;\n" + SAIL + "return Move;",
                 {"Local": "Local", "T": "Time", "Sway": "Sway", "Full": "Full", "Barred": "Barred", "Free": "Free", "Laid": "Laid.RGBA", "Width": "Width", "Top": "Top", "Height": "Height"}),
        "Cut": ("FLOAT1", "float Cut = 1;\n" + SIEVE + SIEVE_MORE + SIEVE_GRAIN, {"Here": "Here", "Eye": "Eye", "PlayerSpot": "View:PlayerSpot", "LockedSpot": "View:LockedSpot", "Seen": "Seen.RGBA", "Local": "Local", "Barred": "Barred", "Width": "Width", "Top": "Top", "Height": "Height"}),
    },
    "outputs": {"BaseColor": "Colour", "Normal": "Bump", "Roughness": "Rough", "AmbientOcclusion": "ORM.R", "SubsurfaceColor": "Through", "WorldPositionOffset": "World:Wind", "OpacityMask": "Cut"},
}


def ward(graph, add, connect):
    """The nodes of the glow. `add` makes a node, `connect` checks that a connection was made."""
    glow = add(unreal.MaterialExpressionCustom, code=WARD, description="Ward", output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT3, inputs=pins(WARD_INPUTS))
    look = add(unreal.MaterialExpressionVectorParameter, parameter_name="Ward", default_value=unreal.LinearColor(0.0, 0.0, 0.0, 0.0), use_custom_primitive_data=True, primitive_data_index=0)
    where = add(unreal.MaterialExpressionWorldPosition, world_position_shader_offset=unreal.WorldPositionIncludedOffsets.WPT_CAMERA_RELATIVE)
    for node, output, pin in ((look, "", "Colour"), (look, "A", "Strength"), (where, "", "Where")):
        connect(graph.connect_material_expressions(node, output, glow, pin), "%s of the ward" % pin)
    screen = add(unreal.MaterialExpressionEyeAdaptationInverse)
    connect(graph.connect_material_expressions(glow, "", screen, ""), "the ward")
    return screen


def lead(graph, add, connect, colour, glow):
    """The light of a sleeve, on top of the glow of a ward."""
    light = add(unreal.MaterialExpressionCustom, code=LEAD, description="Lead", output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT3, inputs=pins(("Colour", "Level")))
    level = add(unreal.MaterialExpressionScalarParameter, parameter_name="LeadLevel", default_value=0.0, use_custom_primitive_data=True, primitive_data_index=LEAD_AT)
    screen, both = add(unreal.MaterialExpressionEyeAdaptationInverse), add(unreal.MaterialExpressionAdd)
    for node, target, pin in ((colour, light, "Colour"), (level, light, "Level"), (light, screen, ""), (screen, both, "A"), (glow, both, "B")):
        connect(graph.connect_material_expressions(node, "", target, pin), "%s of the sleeve light" % (pin or "brightness"))
    return both


def face(graph, add, connect, lids):
    """The node that moves lids and mouth. `lids`: whether anything of this material belongs to the lids (a beard does not)."""
    move = add(unreal.MaterialExpressionCustom, code=FACE, description="Face", output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT3, inputs=pins(FACE_INPUTS))
    for pin, layer in (("RG", 1), ("B", 2)):
        connect(graph.connect_material_expressions(add(unreal.MaterialExpressionTextureCoordinate, coordinate_index=layer), "", move, pin), "%s of the face" % pin)
    for pin, index in (("Pose", 4), ("Turn", 8)):
        # The plain output of a vector parameter has three numbers, the turn needs its fourth.
        number = add(unreal.MaterialExpressionVectorParameter, parameter_name="Face" + pin, default_value=unreal.LinearColor(0.0, 0.0, 0.0, 0.0), use_custom_primitive_data=True, primitive_data_index=index)
        connect(graph.connect_material_expressions(number, "RGBA", move, pin), "%s of the face" % pin)
    connect(graph.connect_material_expressions(add(unreal.MaterialExpressionConstant, r=1.0 if lids else 0.0), "", move, "LidsHere"), "the lids of the face")
    return move


def pins(names):
    declared = []
    for name in names:
        entry = unreal.CustomInput()
        entry.set_editor_property("input_name", name)
        declared.append(entry)
    return declared


def adapt(item, fields, shared):
    """Turns the plan of a common material instance into one for the parent of its kind."""
    kind = KINDS[fields["kind"]]
    known = item["scalars"]
    for field, scalar in (("detail_tiling", "DetailTiling"), ("scatter", "Scatter")):
        if field in fields:
            known[scalar] = fields[field]
    if item["path"].rpartition("/")[2] in kind.get("barred", ()):
        known["Barred"] = 1.0
    colours = {**item["vectors"], "DirtColour": shared["dirt_colour"]}
    item.update(kind=fields["kind"], scalars={k: known.get(k, v) for k, v in kind["scalars"].items()}, vectors={k: colours.get(k, v) for k, v in kind["vectors"].items()},
                # What the parent is already is not overridden: an instance without a cut-out is cheaper than a masked one.
                shading_model=None, two_sided=item["two_sided"] and not kind["two_sided"], blend_mode="BLEND_OPAQUE" if fields["kind"] == "hair" and "D" not in item["textures"] else None)
    return item


def skin_profile(importer, digest):
    made_from = digest(None, SKIN_PROFILE)
    profile = importer.current(PROFILE, made_from)
    if profile is None:
        profile = importer.create(PROFILE, unreal.SubsurfaceProfile, unreal.SubsurfaceProfileFactory())
        settings = profile.get_editor_property("settings")
        for name, value in SKIN_PROFILE.items():
            settings.set_editor_property(name, unreal.LinearColor(*value, 1.0) if isinstance(value, tuple) else value)
        profile.set_editor_property("settings", settings)
        importer.mark(profile, made_from)
    return profile, made_from


def parent(importer, name, textures, slots, digest):
    """Returns the parent of a kind and what it was made from. `textures` are the defaults of its texture parameters."""
    kind = KINDS[name]
    profile, profile_made_from = skin_profile(importer, digest) if name == "skin" else (None, None)
    made_from = digest(None, kind, MASK, textures, profile_made_from, WARD, FACE, *([LEAD, LEAD_AT] if name == "edge" else []))
    material = importer.current(kind["parent"], made_from)
    if material:
        return material, made_from
    # As in import_assets.py: emptying a material that was loaded from disk stops the editor.
    if importer.assets.does_asset_exist(kind["parent"]) and not importer.assets.delete_asset(kind["parent"]):
        raise RuntimeError("could not replace " + kind["parent"])
    material = importer.create(kind["parent"], unreal.Material, unreal.MaterialFactoryNew())
    graph, nodes, rows = importer.graph, {}, [0, 0, 0, 0]

    def add(expression_class, column, **properties):
        node = graph.create_material_expression(material, expression_class, -1300 + 420 * column, 190 * rows[column])
        rows[column] += 1
        for key, value in properties.items():
            node.set_editor_property(key, value)
        return node

    def find(source):
        """Makes a node when it is first asked for. Returns (node, output name)."""
        base, _, channel = source.partition(".")
        if base not in nodes:
            if base == "UV":
                nodes[base] = add(unreal.MaterialExpressionTextureCoordinate, 0)
            elif base == "Local":                   # where the point lies in the mesh before the wind moves it
                nodes[base] = add(unreal.MaterialExpressionLocalPosition, 0, included_offsets=unreal.PositionIncludedOffsets.EXCLUDE_OFFSETS, local_origin=unreal.LocalPositionOrigin.INSTANCE)
            elif base == "Time":
                nodes[base] = add(unreal.MaterialExpressionTime, 0)
            elif base in ("Here", "Eye"):           # where the point is and where the camera is, both in the world
                nodes[base] = add(unreal.MaterialExpressionTruncateLWC, 2)
                connect(add(unreal.MaterialExpressionWorldPosition if base == "Here" else unreal.MaterialExpressionCameraPositionWS, 0), "", nodes[base], "")
            elif base.startswith("View:"):
                nodes[base] = add(unreal.MaterialExpressionCollectionParameter, 0, collection=importer.load(VIEW), parameter_name=base.partition(":")[2])
            elif base.startswith("World:"):         # a direction of the mesh, turned with it
                nodes[base] = add(unreal.MaterialExpressionTransform, 3, transform_source_type=unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_LOCAL,
                                  transform_type=unreal.MaterialVectorCoordTransform.TRANSFORM_WORLD)
                link(base.partition(":")[2], nodes[base], "")
            elif base == "Mask" and kind.get("mask") == "colour":
                nodes[base] = add(unreal.MaterialExpressionVertexColor, 0)
            elif base == "Ward":
                nodes[base] = ward(graph, lambda expression_class, **properties: add(expression_class, 3, **properties), importer.connect)
            elif base == "Lead":
                nodes[base] = lead(graph, lambda expression_class, **properties: add(expression_class, 3, **properties), importer.connect, find("LeadColour")[0], find("Ward")[0])
            elif base == "Face":
                nodes[base] = face(graph, lambda expression_class, **properties: add(expression_class, 3, **properties), importer.connect, name != "hair")
            elif base == "Mask":
                nodes[base] = custom(base, "FLOAT3", MASK, ("RG", "B"))
                for key, layer in (("RG", 1), ("B", 2)):
                    connect(add(unreal.MaterialExpressionTextureCoordinate, 0, coordinate_index=layer), "", nodes[base], key)
            elif base in kind["scalars"]:
                nodes[base] = add(unreal.MaterialExpressionScalarParameter, 0, parameter_name=base, default_value=kind["scalars"][base])
            elif base in kind["vectors"]:
                nodes[base] = add(unreal.MaterialExpressionVectorParameter, 0, parameter_name=base, default_value=unreal.LinearColor(*kind["vectors"][base]))
            elif base in kind["slots"]:
                nodes[base] = add(unreal.MaterialExpressionTextureSampleParameter2D, 1, parameter_name=base, texture=importer.load(textures[base]),
                                  sampler_type=getattr(unreal.MaterialSamplerType, slots[kind["slots"][base]][1]))
                if base in kind["at"]:
                    link(kind["at"][base], nodes[base], "UVs")
            else:
                size, code, inputs = kind["nodes"][base]
                nodes[base] = custom(base, size, code, inputs)
                for key, wanted in inputs.items():
                    link(wanted, nodes[base], key)
        return nodes[base], channel

    def custom(title, size, code, inputs):
        return add(unreal.MaterialExpressionCustom, 2, code=code, description=title, output_type=getattr(unreal.CustomMaterialOutputType, "CMOT_" + size), inputs=pins(inputs))

    def connect(node, output, target, pin):
        importer.connect(graph.connect_material_expressions(node, output, target, pin), "%s of %s" % (pin, name))

    def link(source, target, pin):
        connect(*find(source), target, pin)

    if kind["shading_model"]:
        material.set_editor_property("shading_model", getattr(unreal.MaterialShadingModel, kind["shading_model"]))
    if kind["blend_mode"]:
        material.set_editor_property("blend_mode", getattr(unreal.BlendMode, kind["blend_mode"]))
        material.set_editor_property("opacity_mask_clip_value", 0.40)
    material.set_editor_property("two_sided", kind["two_sided"])
    if "reach" in kind:
        material.set_editor_property("max_world_position_offset_displacement", kind["reach"])
    if profile:
        material.set_editor_property("subsurface_profile", profile)
    # Python cannot reach the custom input of cloth and hair (the amount of fibres, the light from behind). The node that gathers
    # all inputs has it under the name that it has for clear coat.
    material.set_editor_property("use_material_attributes", True)
    gather = add(unreal.MaterialExpressionMakeMaterialAttributes, 3)
    for target, source in kind["outputs"].items():
        link(source, gather, target)
    importer.connect(graph.connect_material_property(gather, "", unreal.MaterialProperty.MP_MATERIAL_ATTRIBUTES), "all inputs of " + name)
    for usage in ("MATUSAGE_SKELETAL_MESH", "MATUSAGE_NANITE"):
        graph.set_base_material_usage(material, getattr(unreal.MaterialUsage, usage))
    errors = graph.recompile_material(material)
    if errors:
        raise RuntimeError("%s does not compile: %s" % (kind["parent"], "; ".join(map(str, errors))))
    importer.mark(material, made_from)
    return material, made_from


def levels_asset(importer, name, digest):
    path, levels = "/Game/Hata/Characters/" + name, MESH["levels"][name]
    made_from = digest(None, levels, "whole")
    asset = importer.current(path, made_from)
    if asset is None:
        factory = unreal.DataAssetFactory()
        factory.set_editor_property("data_asset_class", unreal.SkeletalMeshLODSettings)
        asset = importer.create(path, unreal.SkeletalMeshLODSettings, factory)
        groups = []
        for size, slack in levels:
            group = unreal.SkeletalMeshLODGroupSettings()
            group.set_editor_property("screen_size", unreal.PerPlatformFloat(size))
            group.set_editor_property("lod_hysteresis", slack)
            # Without this the engine thins every level to half of its triangles, the first one too: that is the default of a group.
            whole = group.get_editor_property("reduction_settings")
            whole.set_editor_property("num_of_triangles_percentage", 1.0)
            whole.set_editor_property("num_of_vert_percentage", 1.0)
            group.set_editor_property("reduction_settings", whole)
            groups.append(group)
        asset.set_editor_property("lod_groups", groups)
        importer.mark(asset, made_from)
    return asset


def finish_mesh(importer, mesh, digest):
    editor = unreal.get_editor_subsystem(unreal.SkeletalMeshEditorSubsystem)
    names = [slot.get_editor_property("material_interface").get_name() for slot in mesh.get_editor_property("materials")]
    for level in range(editor.get_lod_count(mesh)):
        for section in range(editor.get_num_sections(mesh, level)):
            if re.fullmatch(MESH["no_shadow"], names[editor.get_lod_material_slot(mesh, level, section)]):
                editor.set_section_cast_shadow(mesh, level, section, False)
    mesh.set_editor_property("lod_settings", levels_asset(importer, "LS_PeopleDense" if editor.get_num_verts(mesh, 0) > MESH["dense"] else "LS_People", digest))
    nanite = mesh.get_editor_property("nanite_settings")
    nanite.set_editor_property("enabled", MESH["nanite"])
    nanite.set_editor_property("shape_preservation", getattr(unreal.NaniteShapePreservation, MESH["shape"]))
    nanite.set_editor_property("target_minimum_residency_in_kb", MESH["resident"])
    mesh.set_editor_property("nanite_settings", nanite)


def finish_prop(mesh):
    nanite = mesh.get_editor_property("nanite_settings")
    target, share = HELD["fallback"]
    nanite.set_editor_property("enabled", True)
    nanite.set_editor_property("shape_preservation", getattr(unreal.NaniteShapePreservation, HELD["shape"]))
    nanite.set_editor_property("fallback_target", getattr(unreal.NaniteFallbackTarget, target))
    nanite.set_editor_property("fallback_percent_triangles", share)
    nanite.set_editor_property("target_minimum_residency_in_kb", HELD["resident"])
    mesh.set_editor_property("nanite_settings", nanite)
    # Muzzle, butt and pan of a gun, as assets_guns.py has set them. Y turns around on the way into the engine.
    row = json.loads((Path(__file__).resolve().parents[2] / "SourceArt" / "asset_manifest.json").read_text(encoding="utf-8")).get(mesh.get_name(), {})
    for label, mark in row.get("sockets", {}).items():
        old = mesh.find_socket(label)
        if old:
            mesh.remove_socket(old)
        socket = unreal.new_object(unreal.StaticMeshSocket, mesh)
        (x, y, z), (dx, dy, dz) = mark["at_m"], mark["way"]
        socket.set_editor_property("socket_name", label)
        socket.set_editor_property("relative_location", unreal.Vector(100 * x, -100 * y, 100 * z))
        socket.set_editor_property("relative_rotation", unreal.MathLibrary.make_rot_from_x(unreal.Vector(dx, -dy, dz)))
        mesh.add_socket(socket)
